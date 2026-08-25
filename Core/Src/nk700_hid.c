/*
 * nk700_hid.c
 *
 * Inicialização do modo de operação USB a partir do pino MODE_PIN.
 *
 *  Created on: Aug 25, 2026
 *      Author: fmaes
 */

#include "main.h"
#include "nk700_hid.h"
#include "gpio.h"

#include "usb_device.h"
#include "usbd_core.h"
#include "usbd_composite.h"
#include "usbd_nk700_hid.h"

#include "rhemabal.h"
#include "leds.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

extern USBD_HandleTypeDef hUsbDevice;
extern TBal Bal;

/* Variável global de modo */
usb_mode_t g_usb_mode = USB_MODE_CDC_MSC;

/**
 * Inicializa o modo de operação USB a partir do nível do pino MODE_PIN (PB10)
 *
 * MODE_PIN baixo (0) → USB_MODE_HID_NK700
 * MODE_PIN alto  (1) → USB_MODE_CDC_MSC (padrão, pull-up interno)
 *
 * Precisa ser chamada:
 *  - Após  MX_GPIO_Init()   (GPIO já está configurado)
 *  - Antes MX_USB_DEVICE_Init() (descritores precisam ser escolhidos)
 */
void nk700_hid_init(void)
{
	/* MODE_PIN é entrada com pull-up interno (configurado no CubeMX)
	 * LL_GPIO_IsInputPinSet() retorna 1 se alto, 0 se baixo
	 */
	if (LL_GPIO_IsInputPinSet(MODE_PIN_GPIO_Port, MODE_PIN_Pin))
	{
		/* Pino em alto → modo padrão (pull-up interno garante isso quando solto) */
		g_usb_mode = USB_MODE_CDC_MSC;
	}
	else
	{
		/* Pino em baixo → modo HID NK700 */
		g_usb_mode = USB_MODE_HID_NK700;
	}
}

/**
 * Inicializa a pilha USB conforme o modo.
 *
 * No modo padrão apenas delega para MX_USB_DEVICE_Init(), que segue exatamente
 * como o CubeMX gerou. No modo HID monta a pilha à mão, registrando a classe
 * autônoma em vez do composite — é assim que a enumeração acaba com uma única
 * interface, como manda o clone estrito.
 */
void nk700_usb_device_init(void)
{
	if (g_usb_mode != USB_MODE_HID_NK700)
	{
		MX_USB_DEVICE_Init();
		return;
	}

	/* USBD_COMPOSITE_Mount_Class() precisa rodar mesmo sem o composite ser
	 * registrado: é ela quem atribui os números de endpoint que
	 * USBD_LL_Init() usa para dimensionar as FIFOs de transmissão. Sem essa
	 * chamada as variáveis ficariam em zero e o dimensionamento sobrescreveria
	 * a FIFO do EP0. Os descritores que ela monta são simplesmente ignorados.
	 *
	 * Efeito colateral aproveitado: o EP1 IN (0x81), que o MSC receberia,
	 * recebe 128 bytes de FIFO — folgado para os 64 bytes do relatório HID. */
	USBD_COMPOSITE_Mount_Class();

	/* Nenhuma falha aqui chama Error_Handler(): ele desabilita interrupções e
	 * entra em laço infinito, o que deixaria a placa morta e só recuperável por
	 * regravação. Como o modo HID é o caminho novo, qualquer falha dele cai de
	 * volta para o modo normal, que é o caminho já validado. */
#if (USBD_USE_HS == 1)
	if (USBD_Init(&hUsbDevice, &USBD_NK700_Desc, DEVICE_HS) == USBD_OK)
#else
	if (USBD_Init(&hUsbDevice, &USBD_NK700_Desc, DEVICE_FS) == USBD_OK)
#endif
	{
		if (USBD_RegisterClass(&hUsbDevice, &USBD_NK700_HID) == USBD_OK)
		{
			if (USBD_Start(&hUsbDevice) == USBD_OK)
			{
				return;   /* modo HID no ar */
			}
		}
	}

	/* Falhou em algum ponto: desfaz o que subiu e volta para CDC+MSC.
	 * g_usb_mode passa a refletir o modo realmente ativo — é dele que o resto
	 * do firmware decide para onde mandar a saída. */
	(void)USBD_DeInit(&hUsbDevice);
	g_usb_mode = USB_MODE_CDC_MSC;
	MX_USB_DEVICE_Init();
}

/* =========================================================================
 * Fase 2 — transmissão espontânea (PLANO_EMULACAO_NK700.md §4, §5, §8, §9)
 * ========================================================================= */

#define NK700_CR                       0x0DU

/* §8.3 — eixo parado: período fixo do heartbeat G0.0 */
#define NK700_G_STOPPED_PERIOD_MS      2192U

/* Abaixo disso o eixo é tratado como parado, para decidir se o heartbeat G
 * deve sair (nk700_hid_task() só manda G quando o eixo está parado). */
#define NK700_RPM_STOPPED_THRESHOLD    0.5f

/* Timeout defensivo de espera pelo endpoint IN livre em nk700_hid_on_bal_data()
 * — ver comentário lá. Cobre o pior caso de um frame G em voo (até 1
 * bInterval, 10 ms) mais folga; nunca trava o laço principal indefinidamente. */
#define NK700_FULL_FRAME_TX_TIMEOUT_MS 15U

static uint32_t s_next_g_tick = 0;
static uint8_t  s_bal_auto_started = 0;

/* ---- formatação dos campos (§5) --------------------------------------- */

/* A, C — 2 casas decimais se < 100, 1 casa decimal se >= 100 */
static void nk700_fmt_amplitude(char *out, float v)
{
	if (v < 0.0f) v = 0.0f;
	if (v < 100.0f)
	{
		sprintf(out, "%.2f", v);
	}
	else
	{
		sprintf(out, "%.1f", v);
	}
}

/* B, D — inteiro, sem zeros a esquerda, sem sinal, 0-360 (360 nao normaliza) */
static void nk700_fmt_phase(char *out, float v)
{
	int iv = (int)lroundf(v);
	if (iv < 0) iv = 0;
	sprintf(out, "%d", iv);
}

/* E, G — sempre 1 casa decimal, inclusive 0.0 */
static void nk700_fmt_rpm(char *out, float v)
{
	if (v < 0.0f) v = 0.0f;
	sprintf(out, "%.1f", v);
}

/* Anexa "<tag><valor>0x0D" em buf a partir de pos, devolve o novo pos.
 * O 0x0D é ao mesmo tempo separador e terminador (§4), igual nos 448 frames
 * analisados. */
static int nk700_append_field(char *buf, int pos, char tag, const char *val)
{
	buf[pos++] = tag;
	size_t n = strlen(val);
	memcpy(&buf[pos], val, n);
	pos += (int)n;
	buf[pos++] = (char)NK700_CR;
	return pos;
}

/* ---- montagem dos frames (§4) ------------------------------------------ */

/* Frame completo: A..B..C..D..E..S, 64 bytes, cauda zerada (§7) */
static void nk700_build_full_frame(uint8_t *frame,
                                    float ampliA, float faseA,
                                    float ampliC, float faseC,
                                    float rpmE)
{
	char val[16];
	int pos = 0;

	memset(frame, 0, NK700_HID_REPORT_SIZE);

	nk700_fmt_amplitude(val, ampliA);
	pos = nk700_append_field((char *)frame, pos, 'A', val);

	nk700_fmt_phase(val, faseA);
	pos = nk700_append_field((char *)frame, pos, 'B', val);

	nk700_fmt_amplitude(val, ampliC);
	pos = nk700_append_field((char *)frame, pos, 'C', val);

	nk700_fmt_phase(val, faseC);
	pos = nk700_append_field((char *)frame, pos, 'D', val);

	nk700_fmt_rpm(val, rpmE);
	pos = nk700_append_field((char *)frame, pos, 'E', val);

	/* Bloco S constante (§6) — "S7HO" + 0x01 0x01 0x08 + CR, literal */
	frame[pos++] = 'S';
	frame[pos++] = '7';
	frame[pos++] = 'H';
	frame[pos++] = 'O';
	frame[pos++] = 0x01;
	frame[pos++] = 0x01;
	frame[pos++] = 0x08;
	frame[pos++] = (uint8_t)NK700_CR;
}

/* Frame de tacômetro parado: G0.0, 64 bytes, resto zerado (§4.2, §8.3).
 * Única forma de frame G que este firmware emite — ver nk700_hid_task(). */
static void nk700_build_g0_frame(uint8_t *frame)
{
	memset(frame, 0, NK700_HID_REPORT_SIZE);
	(void)nk700_append_field((char *)frame, 0, 'G', "0.0");
}

/* ---- API pública desta fase --------------------------------------------- */

/*
 * nk700_hid_task() — chamada do TimerTask() a cada 10 ms.
 *
 * Responsabilidade única: iniciar o balanceamento (auto-start) e manter o
 * heartbeat G0.0 enquanto o eixo estiver parado. Mais nada — com o eixo
 * girando, esta função não manda absolutamente nada; quem carrega o RPM
 * nesse caso é o frame completo, por evento, em nk700_hid_on_bal_data().
 *
 * Se o endpoint estiver ocupado no instante do heartbeat (ex.: um frame
 * completo em voo), este tick de G é simplesmente descartado: o próximo sai
 * no próximo intervalo agendado. Perder um heartbeat ocasional é inofensivo.
 */
void nk700_hid_task(void)
{
	if (g_usb_mode != USB_MODE_HID_NK700)
	{
		return;
	}
	if (hUsbDevice.dev_state != USBD_STATE_CONFIGURED)
	{
		return;
	}

	/* Auto-start: em modo HID nao existe canal de comando (§11.1 — o software
	 * oficial nunca escreve no endpoint OUT), entao o firmware precisa se
	 * colocar sozinho na condicao de "rodando" assim que a USB estiver
	 * configurada. Emula literalmente o comando HBT;100 passando pelo mesmo
	 * caminho (ExecCmd -> ExecHardware -> ExecBal) que um comando externo
	 * usaria — nao ha logica de start duplicada em lugar nenhum. */
	if (!s_bal_auto_started)
	{
		s_bal_auto_started = 1;
		ExecCmd((uint8_t *)"HBT;100");
		s_next_g_tick = uwTick;   /* primeiro G0.0 sai imediatamente, se ja parado */
	}

	/* Eixo girando: nada a mandar aqui. Nao atualiza s_next_g_tick, entao,
	 * quando o eixo parar de novo, o primeiro G0.0 sai na proxima checagem
	 * (sem esperar o periodo inteiro de 2192ms). */
	if (Bal.RPM.RPMCalc >= NK700_RPM_STOPPED_THRESHOLD)
	{
		return;
	}

	if ((int32_t)(uwTick - s_next_g_tick) < 0)
	{
		return;
	}

	uint8_t frame[NK700_HID_REPORT_SIZE];
	nk700_build_g0_frame(frame);
	(void)USBD_NK700_HID_SendReport(frame);   /* sem retentativa: e so heartbeat */

	s_next_g_tick = uwTick + NK700_G_STOPPED_PERIOD_MS;
}

/*
 * nk700_hid_on_bal_data() — chamada do desvio em SendBalDados() quando um
 * resultado de medicao fica pronto (evento, nao tempo).
 *
 * Dona exclusiva da entrega do frame completo: se o endpoint estiver ocupado
 * (por exemplo um G0.0 em voo), espera aqui mesmo, com um teto de tempo curto
 * ligado a uwTick — nunca um laco infinito. Nao usa nem preenche nenhum
 * estado compartilhado com nk700_hid_task().
 */
void nk700_hid_on_bal_data(uint8_t i)
{
	(void)i;

	if (hUsbDevice.dev_state != USBD_STATE_CONFIGURED)
	{
		return;
	}

	/* Le apenas os resultados ja calculados por RunBalanco() — nenhum calculo
	 * novo, so formatacao e transporte (PLANO_IMPLEMENTACAO_HID.md, regra
	 * geral do documento). O campo E usa Bal.RPMMedia, a mesma RPM calculada
	 * junto com a amplitude/fase desta medicao — mesma fonte que o campo
	 * "HBG:" do protocolo original (Core/Src/balance.c, ramo i==1 de
	 * SendBalDados()). */
	uint8_t frame[NK700_HID_REPORT_SIZE];
	nk700_build_full_frame(frame,
	                        Bal.AmpliValidoSmt[CANAL1], Bal.FaseValidaSmt[CANAL1],
	                        Bal.AmpliValidoSmt[CANAL2], Bal.FaseValidaSmt[CANAL2],
	                        Bal.RPMMedia);

	uint32_t deadline = uwTick + NK700_FULL_FRAME_TX_TIMEOUT_MS;
	while (USBD_NK700_HID_SendReport(frame) != USBD_OK)
	{
		if ((int32_t)(uwTick - deadline) >= 0)
		{
			return;   /* desiste: melhor perder um frame do que travar o loop principal */
		}
	}
	PiscaComm();
}

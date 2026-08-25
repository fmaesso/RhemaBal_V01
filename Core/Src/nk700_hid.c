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

/* §8.3 — eixo parado: período fixo */
#define NK700_G_STOPPED_PERIOD_MS      2192U

/* §8.2 — eixo girando: a cada N revoluções. Constante ajustável: a
 * especificação só confirmou N=2 a 434 RPM (§11.2). */
#define NK700_G_REV_DIVISOR            2U

/* Abaixo disso o eixo é tratado como parado, para não dividir por ~0 */
#define NK700_RPM_STOPPED_THRESHOLD    0.5f

/* Última RPM efetivamente colocada num frame G — é o valor que o campo E
 * do frame completo deve espelhar (§9: "o campo E espelha o último valor de
 * RPM emitido em G"). Fica em uma variável própria deste módulo porque não é
 * um dado de cálculo do balanceamento: é estado do protocolo HID. */
static float    s_last_g_rpm = 0.0f;
static uint32_t s_next_g_tick = 0;
static uint8_t  s_bal_auto_started = 0;

/* Frame que não coube na janela anterior (endpoint IN ocupado) fica aqui até
 * a próxima chamada de nk700_hid_task() conseguir reenviá-lo. Um frame
 * completo (evento) sempre tem prioridade sobre um frame G (heartbeat
 * periódico): ver nk700_hid_send_full()/nk700_hid_send_g() abaixo. */
static uint8_t  s_pending_frame[NK700_HID_REPORT_SIZE];
static uint8_t  s_frame_pending = 0;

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

/* Frame de tacômetro: G<rpm>, 64 bytes, resto zerado (§4.2) */
static void nk700_build_g_frame(uint8_t *frame, float rpm)
{
	char val[16];

	memset(frame, 0, NK700_HID_REPORT_SIZE);
	nk700_fmt_rpm(val, rpm);
	(void)nk700_append_field((char *)frame, 0, 'G', val);
}

/* ---- transmissão com retentativa --------------------------------------- */

/* Frame completo: evento, sempre assume a pendência caso o endpoint esteja
 * ocupado — nunca se perde um resultado de medição por causa de um frame G
 * atravessado. */
static void nk700_hid_send_full(const uint8_t *frame)
{
	if (USBD_NK700_HID_SendReport((uint8_t *)frame) != USBD_OK)
	{
		memcpy(s_pending_frame, frame, NK700_HID_REPORT_SIZE);
		s_frame_pending = 1;
	}
}

/* Frame G: heartbeat periódico, não tem por que atropelar um frame completo
 * que já esteja esperando vez. */
static void nk700_hid_send_g(const uint8_t *frame)
{
	if (s_frame_pending)
	{
		return;
	}
	if (USBD_NK700_HID_SendReport((uint8_t *)frame) != USBD_OK)
	{
		memcpy(s_pending_frame, frame, NK700_HID_REPORT_SIZE);
		s_frame_pending = 1;
	}
}

/* ---- API pública desta fase --------------------------------------------- */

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

	/* Reenvia o que ficou pendente antes de considerar qualquer coisa nova */
	if (s_frame_pending)
	{
		if (USBD_NK700_HID_SendReport(s_pending_frame) == USBD_OK)
		{
			s_frame_pending = 0;
		}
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
		s_next_g_tick = uwTick;   /* primeiro G sai imediatamente */
	}

	/* Cadencia do frame G, por tempo (§8.2 eixo girando / §8.3 eixo parado) */
	if ((int32_t)(uwTick - s_next_g_tick) >= 0)
	{
		float rpm = Bal.RPM.RPMCalc;
		uint32_t period_ms;

		if (rpm < NK700_RPM_STOPPED_THRESHOLD)
		{
			rpm = 0.0f;
			period_ms = NK700_G_STOPPED_PERIOD_MS;
		}
		else
		{
			/* tempo de 1 revolucao = 60000/RPM ms; de N revolucoes = N vezes isso.
			 * Com N=2 (NK700_G_REV_DIVISOR) da exatamente 120000/RPM (§8.2). */
			period_ms = (uint32_t)((60000.0f * NK700_G_REV_DIVISOR) / rpm);
			if (period_ms < 1U)
			{
				period_ms = 1U;
			}
		}

		uint8_t frame[NK700_HID_REPORT_SIZE];
		nk700_build_g_frame(frame, rpm);
		nk700_hid_send_g(frame);

		s_last_g_rpm = rpm;
		s_next_g_tick = uwTick + period_ms;
	}
}

void nk700_hid_on_bal_data(uint8_t i)
{
	(void)i;

	if (hUsbDevice.dev_state != USBD_STATE_CONFIGURED)
	{
		return;
	}

	/* Le apenas os resultados ja calculados por RunBalanco() — nenhum calculo
	 * novo, so formatacao e transporte (PLANO_IMPLEMENTACAO_HID.md, regra
	 * geral do documento). O campo E espelha o ultimo RPM emitido em G, nao
	 * Bal.RPMMedia (§9). */
	uint8_t frame[NK700_HID_REPORT_SIZE];
	nk700_build_full_frame(frame,
	                        Bal.AmpliValidoSmt[CANAL1], Bal.FaseValidaSmt[CANAL1],
	                        Bal.AmpliValidoSmt[CANAL2], Bal.FaseValidaSmt[CANAL2],
	                        s_last_g_rpm);

	nk700_hid_send_full(frame);
	PiscaComm();
}

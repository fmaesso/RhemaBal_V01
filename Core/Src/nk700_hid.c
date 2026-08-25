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

extern USBD_HandleTypeDef hUsbDevice;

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

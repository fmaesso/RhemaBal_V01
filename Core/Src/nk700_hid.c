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

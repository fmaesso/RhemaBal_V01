/*
 * nk700_hid.h
 *
 * Modo de operação USB: HID NK700 vs CDC+MSC padrão.
 * Lido do pino MODE_PIN (PB10) no boot.
 *
 * MODE_PIN baixo (0)  → modo HID (clone estrito NK700)
 * MODE_PIN alto  (1)  → modo CDC+MSC (padrão, pull-up interno)
 *
 *  Created on: Aug 25, 2026
 *      Author: fmaes
 */

#ifndef INC_NK700_HID_H_
#define INC_NK700_HID_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * Modo de operação USB
 */
typedef enum {
	USB_MODE_CDC_MSC = 0,  /* Padrão: CDC ACM + MSC */
	USB_MODE_HID_NK700 = 1 /* Clone estrito NK700 */
} usb_mode_t;

/**
 * Variável global de modo, lida do MODE_PIN no boot
 */
extern usb_mode_t g_usb_mode;

/**
 * Inicializa o modo a partir do pino MODE_PIN
 * Deve ser chamada após MX_GPIO_Init() e antes de MX_USB_DEVICE_Init()
 */
void nk700_hid_init(void);

/**
 * Inicializa a pilha USB conforme o modo lido por nk700_hid_init():
 *
 *  - USB_MODE_CDC_MSC   → delega para MX_USB_DEVICE_Init() (composite intocado)
 *  - USB_MODE_HID_NK700 → registra a classe HID autônoma, interface única
 *
 * Substitui a chamada direta a MX_USB_DEVICE_Init() em main.c. Existe para que
 * nenhum arquivo gerado pelo CubeMX precise ser modificado.
 */
void nk700_usb_device_init(void);

#ifdef __cplusplus
}
#endif

#endif /* INC_NK700_HID_H_ */

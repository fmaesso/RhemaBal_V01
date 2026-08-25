/*
 * usbd_nk700_hid.h
 *
 * Classe USB HID autônoma — clone estrito do Teknikao NK700.
 *
 * Interface única (bNumInterfaces = 1, bDeviceClass = 0x00), vendor-defined
 * usage page 0xFF00 / usage 0x01, relatórios IN e OUT de 64 bytes sem Report ID.
 *
 * Esta classe NÃO passa pelo composite do AL94: ela é registrada diretamente em
 * USBD_RegisterClass() quando MODE_PIN está em baixo, de modo que a enumeração
 * expõe apenas a interface HID. No modo normal o composite CDC+MSC segue
 * intocado.
 *
 * Referência: PLANO_EMULACAO_NK700.md §1, §2, §3
 *
 *  Created on: Aug 25, 2026
 *      Author: fmaes
 */

#ifndef INC_USBD_NK700_HID_H_
#define INC_USBD_NK700_HID_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "usbd_ioreq.h"

/* Endpoints — §2 do plano de emulação */
#define NK700_HID_IN_EP                 0x81U
#define NK700_HID_OUT_EP                0x01U
#define NK700_HID_EP_SIZE               0x40U   /* 64 bytes */
#define NK700_HID_BINTERVAL             0x0AU

/* Tamanho do relatório — todo frame do protocolo tem exatamente 64 bytes (§4) */
#define NK700_HID_REPORT_SIZE           64U

/* Descritores */
#define NK700_HID_CONFIG_DESC_SIZ       41U
#define NK700_HID_DESC_SIZ              9U
#define NK700_HID_REPORT_DESC_SIZE      32U   /* confirmado por leitura direta do
                                                  aparelho original em 25/08/2026 —
                                                  substitui os 36 bytes do §3, que
                                                  vieram de uma captura contaminada */

/* Requisições HID */
#define NK700_HID_DESCRIPTOR_TYPE       0x21U
#define NK700_HID_REPORT_DESC_TYPE      0x22U

#define NK700_HID_REQ_SET_PROTOCOL      0x0BU
#define NK700_HID_REQ_GET_PROTOCOL      0x03U
#define NK700_HID_REQ_SET_IDLE          0x0AU
#define NK700_HID_REQ_GET_IDLE          0x02U
#define NK700_HID_REQ_SET_REPORT        0x09U
#define NK700_HID_REQ_GET_REPORT        0x01U

typedef enum
{
	NK700_HID_IDLE = 0U,
	NK700_HID_BUSY
} NK700_HID_StateTypeDef;

typedef struct
{
	uint8_t                 RxBuffer[NK700_HID_REPORT_SIZE];
	uint32_t                Protocol;
	uint32_t                IdleState;
	uint32_t                AltSetting;
	NK700_HID_StateTypeDef  state;
} USBD_NK700_HID_HandleTypeDef;

/* Classe a registrar em USBD_RegisterClass() */
extern USBD_ClassTypeDef USBD_NK700_HID;

/* Descritores de dispositivo do clone (VID 0x04D8 / PID 0xF1A5) */
extern USBD_DescriptorsTypeDef USBD_NK700_Desc;

/**
 * Envia um relatório de 64 bytes pelo endpoint IN.
 *
 * @param  report  ponteiro para o buffer (NK700_HID_REPORT_SIZE bytes)
 * @retval USBD_OK em caso de sucesso, USBD_BUSY se a transferência anterior
 *         ainda não terminou, USBD_FAIL se o dispositivo não está configurado.
 */
uint8_t USBD_NK700_HID_SendReport(uint8_t *report);

#ifdef __cplusplus
}
#endif

#endif /* INC_USBD_NK700_HID_H_ */

/*
 * usbd_nk700_hid.c
 *
 * Classe USB HID autônoma — clone estrito do Teknikao NK700.
 * Ver usbd_nk700_hid.h e PLANO_EMULACAO_NK700.md §1, §2, §3.
 *
 *  Created on: Aug 25, 2026
 *      Author: fmaes
 */

#include "usbd_nk700_hid.h"
#include "usbd_ctlreq.h"
#include "usbd_core.h"
#include <string.h>

/* Strings do clone — ASCII, sem acento (§1) */
#define NK700_MANUFACTURER_STRING   "Teknikao"
#define NK700_PRODUCT_STRING        "Balanceador NK700"
#define NK700_LANGID_STRING         1033

/* VID/PID do aparelho original (§1) */
#define NK700_VID                   0x04D8U   /* Microchip Technology */
#define NK700_PID                   0xF1A5U

/* Confirmados por leitura direta do descritor do aparelho original (Device
 * Tree Viewer) em 25/08/2026 — não são mais chute do §11.5. */
#define NK700_BCD_DEVICE            0x0100U
#define NK700_BCD_HID               0x0100U
#define NK700_COUNTRY_CODE          0x00U

/* O aparelho original DECLARA wDescriptorLength = 0x0020 (32) no HID
 * descriptor, mesmo o Report Descriptor real tendo 36 bytes (§3) — é uma
 * inconsistência do firmware original, não um erro de leitura: confirmada
 * duas vezes por captura independente (Device Tree Viewer). É esse campo
 * declarado que o driver HID do Windows usa para decidir quantos bytes pedir
 * no GET_DESCRIPTOR(REPORT) durante a enumeração — por isso replicamos o
 * valor declarado (32), não o tamanho real do buffer (36). O handler abaixo
 * já limita a resposta a MIN(NK700_HID_REPORT_DESC_SIZE, req->wLength), então
 * uma leitura padrão do Windows (wLength=32) recebe exatamente 32 bytes, e
 * uma leitura bruta com wLength maior ainda recebe os 36 bytes completos —
 * replicando o mesmo comportamento observado no aparelho original. */
#define NK700_HID_DECLARED_REPORT_LEN 0x0020U

/* Handle estático: evita malloc no caminho de enumeração */
static USBD_NK700_HID_HandleTypeDef NK700_HID_Handle;

extern uint8_t USBD_StrDesc[USBD_MAX_STR_DESC_SIZ];

/* ---------------------------------------------------------------------------
 * Callbacks da classe
 * ------------------------------------------------------------------------- */
static uint8_t USBD_NK700_HID_Init(USBD_HandleTypeDef *pdev, uint8_t cfgidx);
static uint8_t USBD_NK700_HID_DeInit(USBD_HandleTypeDef *pdev, uint8_t cfgidx);
static uint8_t USBD_NK700_HID_Setup(USBD_HandleTypeDef *pdev, USBD_SetupReqTypedef *req);
static uint8_t USBD_NK700_HID_DataIn(USBD_HandleTypeDef *pdev, uint8_t epnum);
static uint8_t USBD_NK700_HID_DataOut(USBD_HandleTypeDef *pdev, uint8_t epnum);
static uint8_t USBD_NK700_HID_EP0_RxReady(USBD_HandleTypeDef *pdev);
static uint8_t *USBD_NK700_HID_GetFSCfgDesc(uint16_t *length);
static uint8_t *USBD_NK700_HID_GetHSCfgDesc(uint16_t *length);
static uint8_t *USBD_NK700_HID_GetOtherSpeedCfgDesc(uint16_t *length);
static uint8_t *USBD_NK700_HID_GetDeviceQualifierDesc(uint16_t *length);

/* ---------------------------------------------------------------------------
 * Report descriptor — 36 bytes, byte a byte conforme §3
 *
 * 06 00 FF  Usage Page (Vendor-Defined 0xFF00)
 * 09 01     Usage (0x01)
 * A1 01     Collection (Application)
 * 19 01     Usage Minimum (1)
 * 29 08     Usage Maximum (8)
 * 15 80     Logical Minimum (-128)
 * 25 7F     Logical Maximum (127)
 * 75 08     Report Size (8)
 * 95 40     Report Count (64)
 * 81 02     Input (Data, Var, Abs)
 * 19 01 ... 91 02   idem para Output
 * C0        End Collection
 * ------------------------------------------------------------------------- */
__ALIGN_BEGIN static uint8_t NK700_HID_ReportDesc[NK700_HID_REPORT_DESC_SIZE] __ALIGN_END =
{
	0x06, 0x00, 0xFF,
	0x09, 0x01,
	0xA1, 0x01,
	0x19, 0x01,
	0x29, 0x08,
	0x15, 0x80,
	0x25, 0x7F,
	0x75, 0x08,
	0x95, 0x40,
	0x81, 0x02,
	0x19, 0x01,
	0x29, 0x08,
	0x15, 0x80,
	0x25, 0x7F,
	0x75, 0x08,
	0x95, 0x40,
	0x91, 0x02,
	0xC0
};

/* ---------------------------------------------------------------------------
 * Configuration descriptor — 41 bytes: 9 config + 9 interface + 9 HID + 7+7 EP
 * ------------------------------------------------------------------------- */
__ALIGN_BEGIN static uint8_t NK700_HID_CfgDesc[NK700_HID_CONFIG_DESC_SIZ] __ALIGN_END =
{
	/* Configuration descriptor */
	0x09,                               /* bLength */
	USB_DESC_TYPE_CONFIGURATION,        /* bDescriptorType */
	LOBYTE(NK700_HID_CONFIG_DESC_SIZ),  /* wTotalLength */
	HIBYTE(NK700_HID_CONFIG_DESC_SIZ),
	0x01,                               /* bNumInterfaces — clone estrito: só HID */
	0x01,                               /* bConfigurationValue */
	0x00,                               /* iConfiguration */
	0x80,                               /* bmAttributes — bus powered (§1) */
	0x32,                               /* bMaxPower — 100 mA (§1) */

	/* Interface descriptor (§2) */
	0x09,                               /* bLength */
	USB_DESC_TYPE_INTERFACE,            /* bDescriptorType */
	0x00,                               /* bInterfaceNumber */
	0x00,                               /* bAlternateSetting */
	0x02,                               /* bNumEndpoints */
	0x03,                               /* bInterfaceClass — HID */
	0x00,                               /* bInterfaceSubClass — nenhum (não é boot) */
	0x00,                               /* bInterfaceProtocol — nenhum */
	0x00,                               /* iInterface */

	/* HID descriptor */
	0x09,                               /* bLength */
	NK700_HID_DESCRIPTOR_TYPE,          /* bDescriptorType — 0x21 */
	LOBYTE(NK700_BCD_HID),              /* bcdHID */
	HIBYTE(NK700_BCD_HID),
	NK700_COUNTRY_CODE,                 /* bCountryCode */
	0x01,                               /* bNumDescriptors */
	NK700_HID_REPORT_DESC_TYPE,             /* bDescriptorType — 0x22 */
	LOBYTE(NK700_HID_DECLARED_REPORT_LEN),  /* wDescriptorLength — 32 declarado, ver comentário acima */
	HIBYTE(NK700_HID_DECLARED_REPORT_LEN),

	/* Endpoint IN (§2) */
	0x07,                               /* bLength */
	USB_DESC_TYPE_ENDPOINT,             /* bDescriptorType */
	NK700_HID_IN_EP,                    /* bEndpointAddress — 0x81 */
	0x03,                               /* bmAttributes — Interrupt */
	LOBYTE(NK700_HID_EP_SIZE),          /* wMaxPacketSize — 64 */
	HIBYTE(NK700_HID_EP_SIZE),
	NK700_HID_BINTERVAL,                /* bInterval — 0x0A */

	/* Endpoint OUT (§2)
	 * Precisa existir no descritor, mas o firmware não lê nada dele: a captura
	 * de barramento provou que o software oficial nunca escreve (§11.1). */
	0x07,                               /* bLength */
	USB_DESC_TYPE_ENDPOINT,             /* bDescriptorType */
	NK700_HID_OUT_EP,                   /* bEndpointAddress — 0x01 */
	0x03,                               /* bmAttributes — Interrupt */
	LOBYTE(NK700_HID_EP_SIZE),          /* wMaxPacketSize — 64 */
	HIBYTE(NK700_HID_EP_SIZE),
	NK700_HID_BINTERVAL                 /* bInterval — 0x0A */
};

/* Ponteiro para o bloco HID dentro do config descriptor, usado no
 * GET_DESCRIPTOR de interface (offset 18 = 9 config + 9 interface) */
#define NK700_HID_DESC_OFFSET   18U

/* O clone só é fiel se estes tamanhos não mudarem: 36 bytes de report
 * descriptor (§3) e 41 de configuration descriptor. Travados aqui para que
 * qualquer edição futura quebre a compilação em vez da enumeração. */
_Static_assert(sizeof(NK700_HID_ReportDesc) == 36,
               "Report descriptor deve ter 36 bytes (PLANO_EMULACAO_NK700.md §3)");
_Static_assert(sizeof(NK700_HID_CfgDesc) == 41,
               "Configuration descriptor deve ter 41 bytes (9+9+9+7+7)");

__ALIGN_BEGIN static uint8_t NK700_HID_DeviceQualifierDesc[USB_LEN_DEV_QUALIFIER_DESC] __ALIGN_END =
{
	USB_LEN_DEV_QUALIFIER_DESC,
	USB_DESC_TYPE_DEVICE_QUALIFIER,
	0x00, 0x02,
	0x00,
	0x00,
	0x00,
	0x40,
	0x01,
	0x00
};

USBD_ClassTypeDef USBD_NK700_HID =
{
	USBD_NK700_HID_Init,
	USBD_NK700_HID_DeInit,
	USBD_NK700_HID_Setup,
	NULL,                                  /* EP0_TxSent */
	USBD_NK700_HID_EP0_RxReady,
	USBD_NK700_HID_DataIn,
	USBD_NK700_HID_DataOut,
	NULL,                                  /* SOF */
	NULL,                                  /* IsoINIncomplete */
	NULL,                                  /* IsoOUTIncomplete */
	USBD_NK700_HID_GetHSCfgDesc,
	USBD_NK700_HID_GetFSCfgDesc,
	USBD_NK700_HID_GetOtherSpeedCfgDesc,
	USBD_NK700_HID_GetDeviceQualifierDesc,
};

/* ---------------------------------------------------------------------------
 * Implementação dos callbacks
 * ------------------------------------------------------------------------- */

static uint8_t USBD_NK700_HID_Init(USBD_HandleTypeDef *pdev, uint8_t cfgidx)
{
	UNUSED(cfgidx);

	USBD_LL_OpenEP(pdev, NK700_HID_IN_EP, USBD_EP_TYPE_INTR, NK700_HID_EP_SIZE);
	pdev->ep_in[NK700_HID_IN_EP & 0xFU].is_used = 1U;

	USBD_LL_OpenEP(pdev, NK700_HID_OUT_EP, USBD_EP_TYPE_INTR, NK700_HID_EP_SIZE);
	pdev->ep_out[NK700_HID_OUT_EP & 0xFU].is_used = 1U;

	pdev->pClassData_HID_Custom = (void *)&NK700_HID_Handle;

	memset(&NK700_HID_Handle, 0, sizeof(NK700_HID_Handle));
	NK700_HID_Handle.state = NK700_HID_IDLE;

	/* Arma a recepção. O conteúdo é descartado (§11.1), mas manter o endpoint
	 * armado evita que o host receba NAK indefinidamente caso escreva algo. */
	USBD_LL_PrepareReceive(pdev, NK700_HID_OUT_EP,
	                       NK700_HID_Handle.RxBuffer, NK700_HID_REPORT_SIZE);

	return (uint8_t)USBD_OK;
}

static uint8_t USBD_NK700_HID_DeInit(USBD_HandleTypeDef *pdev, uint8_t cfgidx)
{
	UNUSED(cfgidx);

	USBD_LL_CloseEP(pdev, NK700_HID_IN_EP);
	pdev->ep_in[NK700_HID_IN_EP & 0xFU].is_used = 0U;

	USBD_LL_CloseEP(pdev, NK700_HID_OUT_EP);
	pdev->ep_out[NK700_HID_OUT_EP & 0xFU].is_used = 0U;

	pdev->pClassData_HID_Custom = NULL;

	return (uint8_t)USBD_OK;
}

static uint8_t USBD_NK700_HID_Setup(USBD_HandleTypeDef *pdev, USBD_SetupReqTypedef *req)
{
	USBD_NK700_HID_HandleTypeDef *hhid = (USBD_NK700_HID_HandleTypeDef *)pdev->pClassData_HID_Custom;
	USBD_StatusTypeDef ret = USBD_OK;
	uint16_t len;
	uint8_t *pbuf;
	uint16_t status_info = 0U;

	if (hhid == NULL)
	{
		return (uint8_t)USBD_FAIL;
	}

	switch (req->bmRequest & USB_REQ_TYPE_MASK)
	{
		case USB_REQ_TYPE_CLASS:
			switch (req->bRequest)
			{
				case NK700_HID_REQ_SET_PROTOCOL:
					hhid->Protocol = (uint8_t)(req->wValue);
					break;

				case NK700_HID_REQ_GET_PROTOCOL:
					(void)USBD_CtlSendData(pdev, (uint8_t *)&hhid->Protocol, 1U);
					break;

				case NK700_HID_REQ_SET_IDLE:
					hhid->IdleState = (uint8_t)(req->wValue >> 8);
					break;

				case NK700_HID_REQ_GET_IDLE:
					(void)USBD_CtlSendData(pdev, (uint8_t *)&hhid->IdleState, 1U);
					break;

				case NK700_HID_REQ_SET_REPORT:
					/* Aceito e descartado: o software oficial não envia nada (§11.1),
					 * mas responder é mais seguro que dar STALL. */
					(void)USBD_CtlPrepareRx(pdev, hhid->RxBuffer,
					                        MIN(req->wLength, NK700_HID_REPORT_SIZE));
					break;

				default:
					USBD_CtlError(pdev, req);
					ret = USBD_FAIL;
					break;
			}
			break;

		case USB_REQ_TYPE_STANDARD:
			switch (req->bRequest)
			{
				case USB_REQ_GET_STATUS:
					if (pdev->dev_state == USBD_STATE_CONFIGURED)
					{
						(void)USBD_CtlSendData(pdev, (uint8_t *)&status_info, 2U);
					}
					else
					{
						USBD_CtlError(pdev, req);
						ret = USBD_FAIL;
					}
					break;

				case USB_REQ_GET_DESCRIPTOR:
					if ((req->wValue >> 8) == NK700_HID_REPORT_DESC_TYPE)
					{
						len  = MIN(NK700_HID_REPORT_DESC_SIZE, req->wLength);
						pbuf = NK700_HID_ReportDesc;
					}
					else if ((req->wValue >> 8) == NK700_HID_DESCRIPTOR_TYPE)
					{
						len  = MIN(NK700_HID_DESC_SIZ, req->wLength);
						pbuf = &NK700_HID_CfgDesc[NK700_HID_DESC_OFFSET];
					}
					else
					{
						USBD_CtlError(pdev, req);
						ret = USBD_FAIL;
						break;
					}
					(void)USBD_CtlSendData(pdev, pbuf, len);
					break;

				case USB_REQ_GET_INTERFACE:
					if (pdev->dev_state == USBD_STATE_CONFIGURED)
					{
						(void)USBD_CtlSendData(pdev, (uint8_t *)&hhid->AltSetting, 1U);
					}
					else
					{
						USBD_CtlError(pdev, req);
						ret = USBD_FAIL;
					}
					break;

				case USB_REQ_SET_INTERFACE:
					if (pdev->dev_state == USBD_STATE_CONFIGURED)
					{
						hhid->AltSetting = (uint8_t)(req->wValue);
					}
					else
					{
						USBD_CtlError(pdev, req);
						ret = USBD_FAIL;
					}
					break;

				case USB_REQ_CLEAR_FEATURE:
					break;

				default:
					USBD_CtlError(pdev, req);
					ret = USBD_FAIL;
					break;
			}
			break;

		default:
			USBD_CtlError(pdev, req);
			ret = USBD_FAIL;
			break;
	}

	return (uint8_t)ret;
}

static uint8_t USBD_NK700_HID_DataIn(USBD_HandleTypeDef *pdev, uint8_t epnum)
{
	UNUSED(epnum);

	USBD_NK700_HID_HandleTypeDef *hhid = (USBD_NK700_HID_HandleTypeDef *)pdev->pClassData_HID_Custom;

	if (hhid != NULL)
	{
		hhid->state = NK700_HID_IDLE;
	}

	return (uint8_t)USBD_OK;
}

static uint8_t USBD_NK700_HID_DataOut(USBD_HandleTypeDef *pdev, uint8_t epnum)
{
	UNUSED(epnum);

	USBD_NK700_HID_HandleTypeDef *hhid = (USBD_NK700_HID_HandleTypeDef *)pdev->pClassData_HID_Custom;

	if (hhid == NULL)
	{
		return (uint8_t)USBD_FAIL;
	}

	/* Conteúdo descartado por projeto (§11.1). Só rearma a recepção. */
	USBD_LL_PrepareReceive(pdev, NK700_HID_OUT_EP,
	                       hhid->RxBuffer, NK700_HID_REPORT_SIZE);

	return (uint8_t)USBD_OK;
}

static uint8_t USBD_NK700_HID_EP0_RxReady(USBD_HandleTypeDef *pdev)
{
	UNUSED(pdev);
	/* SET_REPORT recebido pelo EP0 — descartado (§11.1) */
	return (uint8_t)USBD_OK;
}

static uint8_t *USBD_NK700_HID_GetFSCfgDesc(uint16_t *length)
{
	*length = (uint16_t)sizeof(NK700_HID_CfgDesc);
	return NK700_HID_CfgDesc;
}

static uint8_t *USBD_NK700_HID_GetHSCfgDesc(uint16_t *length)
{
	*length = (uint16_t)sizeof(NK700_HID_CfgDesc);
	return NK700_HID_CfgDesc;
}

static uint8_t *USBD_NK700_HID_GetOtherSpeedCfgDesc(uint16_t *length)
{
	*length = (uint16_t)sizeof(NK700_HID_CfgDesc);
	return NK700_HID_CfgDesc;
}

static uint8_t *USBD_NK700_HID_GetDeviceQualifierDesc(uint16_t *length)
{
	*length = (uint16_t)sizeof(NK700_HID_DeviceQualifierDesc);
	return NK700_HID_DeviceQualifierDesc;
}

/* ---------------------------------------------------------------------------
 * API de transmissão
 * ------------------------------------------------------------------------- */

uint8_t USBD_NK700_HID_SendReport(uint8_t *report)
{
	extern USBD_HandleTypeDef hUsbDevice;

	USBD_NK700_HID_HandleTypeDef *hhid =
		(USBD_NK700_HID_HandleTypeDef *)hUsbDevice.pClassData_HID_Custom;

	if (hUsbDevice.dev_state != USBD_STATE_CONFIGURED)
	{
		return (uint8_t)USBD_FAIL;
	}

	if (hhid == NULL)
	{
		return (uint8_t)USBD_FAIL;
	}

	if (hhid->state != NK700_HID_IDLE)
	{
		return (uint8_t)USBD_BUSY;
	}

	hhid->state = NK700_HID_BUSY;
	USBD_LL_Transmit(&hUsbDevice, NK700_HID_IN_EP, report, NK700_HID_REPORT_SIZE);

	return (uint8_t)USBD_OK;
}

/* ---------------------------------------------------------------------------
 * Descritores de dispositivo do clone (§1)
 *
 * Conjunto próprio, separado do USBD_Desc do composite — assim o usbd_desc.c
 * gerado pelo CubeMX não precisa ser tocado.
 * ------------------------------------------------------------------------- */

__ALIGN_BEGIN static uint8_t NK700_DeviceDesc[USB_LEN_DEV_DESC] __ALIGN_END =
{
	0x12,                        /* bLength */
	USB_DESC_TYPE_DEVICE,        /* bDescriptorType */
	0x10, 0x01,                  /* bcdUSB — 0x0110, USB 1.1 full speed (§1) */
	0x00,                        /* bDeviceClass — definida na interface (§1) */
	0x00,                        /* bDeviceSubClass */
	0x00,                        /* bDeviceProtocol */
	USB_MAX_EP0_SIZE,            /* bMaxPacketSize0 */
	LOBYTE(NK700_VID),           /* idVendor — 0x04D8 */
	HIBYTE(NK700_VID),
	LOBYTE(NK700_PID),           /* idProduct — 0xF1A5 */
	HIBYTE(NK700_PID),
	LOBYTE(NK700_BCD_DEVICE),    /* bcdDevice — não capturado (§11.5) */
	HIBYTE(NK700_BCD_DEVICE),
	0x01,                        /* iManufacturer */
	0x02,                        /* iProduct */
	0x00,                        /* iSerialNumber — sem número de série (§1) */
	0x01                         /* bNumConfigurations */
};

__ALIGN_BEGIN static uint8_t NK700_LangIDDesc[USB_LEN_LANGID_STR_DESC] __ALIGN_END =
{
	USB_LEN_LANGID_STR_DESC,
	USB_DESC_TYPE_STRING,
	LOBYTE(NK700_LANGID_STRING),
	HIBYTE(NK700_LANGID_STRING)
};

static uint8_t *NK700_DeviceDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
	UNUSED(speed);
	*length = (uint16_t)sizeof(NK700_DeviceDesc);
	return NK700_DeviceDesc;
}

static uint8_t *NK700_LangIDStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
	UNUSED(speed);
	*length = (uint16_t)sizeof(NK700_LangIDDesc);
	return NK700_LangIDDesc;
}

static uint8_t *NK700_ManufacturerStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
	UNUSED(speed);
	USBD_GetString((uint8_t *)NK700_MANUFACTURER_STRING, USBD_StrDesc, length);
	return USBD_StrDesc;
}

static uint8_t *NK700_ProductStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
	UNUSED(speed);
	USBD_GetString((uint8_t *)NK700_PRODUCT_STRING, USBD_StrDesc, length);
	return USBD_StrDesc;
}

static uint8_t *NK700_SerialStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
	UNUSED(speed);
	/* iSerialNumber = 0 no device descriptor, então o host nunca pede esta
	 * string. Devolve vazio por segurança — não inventar um número (§1). */
	*length = 0U;
	return NULL;
}

static uint8_t *NK700_ConfigStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
	UNUSED(speed);
	*length = 0U;
	return NULL;
}

static uint8_t *NK700_InterfaceStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
	UNUSED(speed);
	*length = 0U;
	return NULL;
}

USBD_DescriptorsTypeDef USBD_NK700_Desc =
{
	NK700_DeviceDescriptor,
	NK700_LangIDStrDescriptor,
	NK700_ManufacturerStrDescriptor,
	NK700_ProductStrDescriptor,
	NK700_SerialStrDescriptor,
	NK700_ConfigStrDescriptor,
	NK700_InterfaceStrDescriptor
};

/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : usbd_storage_if.c
  * @version        : v1.0_Cube
  * @brief          : Memory management layer.
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2020 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under Ultimate Liberty license
  * SLA0044, the "License"; You may not use this file except in compliance with
  * the License. You may obtain a copy of the License at:
  *                             www.st.com/SLA0044
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "usbd_msc_if.h"

/* USER CODE BEGIN INCLUDE */
#include "FATFS_SD.h"
#include "memW25.h"

//#include "W25Q.h"
#include "main.h"
#include "rhemabal.h"
//#define MSC_CTRL

/* USER CODE END INCLUDE */

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PV */
//#define MSC_RAM

#define STORAGE_LUN_NBR                  1


/* Private variables ---------------------------------------------------------*/
#ifdef MSC_RAM

#define STORAGE_BLK_SIZ                  4096	//512
#define STORAGE_BLK_NBR                  64 * 1024 / STORAGE_BLK_SIZ
uint8_t MSC_Storage[32*1024];

#endif

extern TBal Bal;
/* USER CODE END PV */

/** @addtogroup STM32_USB_OTG_DEVICE_LIBRARY
  * @brief Usb device.
  * @{
  */

/** @defgroup USBD_STORAGE
  * @brief Usb mass storage device module
  * @{
  */

/** @defgroup USBD_STORAGE_Private_TypesDefinitions
  * @brief Private types.
  * @{
  */

/* USER CODE BEGIN PRIVATE_TYPES */

/* USER CODE END PRIVATE_TYPES */

/**
  * @}
  */

/** @defgroup USBD_STORAGE_Private_Defines
  * @brief Private defines.
  * @{
  */

//

#define MEM_FLASH
/* USER CODE BEGIN PRIVATE_DEFINES */
#ifdef MEM_FLASH

#define NOR_SECTOR_SIZE 4096
#define USB_SECTOR_SIZE 512
#define NOR_TOTAL_SIZE (128 * 1024 * 1024 / 8) // 128Mbits em bytes

extern uint8_t ReadFlashBuf[NOR_SECTOR_SIZE];
//extern uint8_t WriteFlashBuf[NOR_SECTOR_SIZE];

uint32_t BlocoReadAtual = -1;
uint32_t OffSetReadAtual = -1;
uint32_t BlocoWriteAtual = -1;
uint32_t OffSetWriteAtual = -1;

#endif

/* USER CODE END PRIVATE_DEFINES */

/**
  * @}
  */

/** @defgroup USBD_STORAGE_Private_Macros
  * @brief Private macros.
  * @{
  */

/* USER CODE BEGIN PRIVATE_MACRO */

/* USER CODE END PRIVATE_MACRO */

/**
  * @}
  */

/** @defgroup USBD_STORAGE_Private_Variables
  * @brief Private variables.
  * @{
  */

/* USER CODE BEGIN INQUIRY_DATA */
/** USB Mass storage Standard Inquiry Data. */
const int8_t STORAGE_Inquirydata[] = {/* 36 */
  
  /* LUN 0 */
  0x00,
  0x80,
  0x02,
  0x02,
  (STANDARD_INQUIRY_DATA_LEN - 5),
  0x00,
  0x00,	
  0x00,
  'S', 'T', 'M', ' ', ' ', ' ', ' ', ' ', /* Manufacturer : 8 bytes */
  'P', 'r', 'o', 'd', 'u', 'c', 't', ' ', /* Product      : 16 Bytes */
  ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',
  '0', '.', '0' ,'1'                      /* Version      : 4 Bytes */
}; 
/* USER CODE END INQUIRY_DATA */

/* USER CODE BEGIN PRIVATE_VARIABLES */

/* USER CODE END PRIVATE_VARIABLES */

/**
  * @}
  */

/** @defgroup USBD_STORAGE_Exported_Variables
  * @brief Public variables.
  * @{
  */

extern USBD_HandleTypeDef hUsbDevice;

/* USER CODE BEGIN EXPORTED_VARIABLES */

/* USER CODE END EXPORTED_VARIABLES */

/**
  * @}
  */

/** @defgroup USBD_STORAGE_Private_FunctionPrototypes
  * @brief Private functions declaration.
  * @{
  */

static int8_t STORAGE_Init(uint8_t lun);
static int8_t STORAGE_GetCapacity(uint8_t lun, uint32_t *block_num, uint16_t *block_size);
static int8_t STORAGE_IsReady(uint8_t lun);
static int8_t STORAGE_IsWriteProtected(uint8_t lun);
static int8_t STORAGE_Read(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len);
static int8_t STORAGE_Write(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len);
static int8_t STORAGE_GetMaxLun(void);

void w25q_write_sector_usb(uint32_t sector, const uint8_t *buffer);
void w25q_read_sector_usb(uint32_t sector, uint8_t *buffer);

/* USER CODE BEGIN PRIVATE_FUNCTIONS_DECLARATION */

/* USER CODE END PRIVATE_FUNCTIONS_DECLARATION */

/**
  * @}
  */

USBD_StorageTypeDef USBD_Storage_Interface_fops =
{
  STORAGE_Init,
  STORAGE_GetCapacity,
  STORAGE_IsReady,
  STORAGE_IsWriteProtected,
  STORAGE_Read,
  STORAGE_Write,
  STORAGE_GetMaxLun,
  (int8_t *)STORAGE_Inquirydata
};

/* Private functions ---------------------------------------------------------*/
/**
  * @brief  Initializes over USB FS IP
  * @param  lun:
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t STORAGE_Init(uint8_t lun)
{
  /* USER CODE BEGIN 2 */
#ifdef MSC_RAM
#else
//	int8_t ret = -1;
//	ret = BSP_SD_Init();
//	res = SD_disk_initialize(0);
	return 0;
#endif
//  return ret;// (USBD_OK);  return (USBD_OK);
  /* USER CODE END 2 */
}

/**
  * @brief  .
  * @param  lun: .
  * @param  block_num: .
  * @param  block_size: .
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t STORAGE_GetCapacity(uint8_t lun, uint32_t *block_num, uint16_t *block_size)
{
  /* USER CODE BEGIN 3 */
	int8_t ret = -1;
#ifdef MSC_CTRL
	if (Bal.Rodando) {
	    return (int8_t)USBD_BUSY; // Not ready
	}
#endif

#ifdef MSC_CTRL


#endif

#ifdef MSC_RAM
	*block_num  = STORAGE_BLK_NBR;
	*block_size = STORAGE_BLK_SIZ;
	ret = 0;
#else
#ifdef MEM_FLASH
	*block_num  = W25Q.SectorCnt;	//pW25Q->sectorCount * 8;
	*block_size = 512;	 //pW25Q->sectorSize; NOR_SECTOR_SIZE;
	ret = 0;
#else

	uint8_t buf[512];
	ret = SD_disk_read(lun, buf, 0, 1);
	uint32_t QBlocks;
	QBlocks = buf[0x1cd] << 24 | buf[0x1cc] << 16 | buf[0x1cb] << 8 | buf[0x1ca];
	*block_num = QBlocks;
	*block_size = 512;	//info.LogBlockSize;
#endif
#endif
	return ret;
  /* USER CODE END 3 */
}

/**
  * @brief  .
  * @param  lun: .
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t STORAGE_IsReady(uint8_t lun)
{
  /* USER CODE BEGIN 4 */
#ifdef MSC_CTRL
	if (Bal.Rodando) {
	    return (int8_t)USBD_BUSY; // Not ready
	}
#endif
  return (USBD_OK);
  /* USER CODE END 4 */
}

/**
  * @brief  .
  * @param  lun: .
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t STORAGE_IsWriteProtected(uint8_t lun)
{
  /* USER CODE BEGIN 5 */
#ifdef MSC_CTRL
	if (Bal.Rodando) {
		return (int8_t)USBD_BUSY; // Not ready
	}
#endif
	return (USBD_OK);
  /* USER CODE END 5 */
}

/**
  * @brief  .
  * @param  lun: .
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t STORAGE_Read(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len)
{
  /* USER CODE BEGIN 6 */
	int8_t ret = -1;
#ifdef MSC_RAM
	uint32_t bytecount = blk_len * STORAGE_BLK_SIZ;
	uint32_t mem_address = blk_addr * STORAGE_BLK_SIZ;

	memcpy(buf, mem_address, bytecount);
	return (USBD_OK);
#else
#ifdef MEM_FLASH
#ifdef MSC_CTRL
	if (Bal.Rodando) {
	    return (int8_t)USBD_BUSY; // Not ready
	}
#endif
	  ret = 0;
#ifdef TAM_512
	  uint32_t w25blk = blk_addr / (4096 / 512);
	  uint32_t resto = blk_addr - (8 * w25blk);
	  uint32_t offset = resto * 512;
	  SPIF_ReadSector(pW25Q, w25blk, buf, 512, offset);
#endif

#ifdef TAM_4096
	  SPIF_ReadSector(pW25Q, blk_addr, buf, (blk_len * 4096), 0);
#endif

#else
	  ret = SD_disk_read(0, buf, blk_addr, blk_len);
#endif
#endif
    return ret;

  /* USER CODE END 6 */
}

/**
  * @brief  .
  * @param  lun: .
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
int8_t STORAGE_Write(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len)
{
  /* USER CODE BEGIN 7 */
	int8_t ret = -1;
#ifdef MSC_RAM
	uint32_t bytecount = blk_len * STORAGE_BLK_SIZ;
	uint32_t mem_address = blk_addr * STORAGE_BLK_SIZ;

	memcpy(mem_address, buf, bytecount);
//	for(uint32_t i=0; i<bytecount; i++){
//		MSC_Storage[mem_address+i] = buf[i];
//	}
	return (USBD_OK);

#else
#ifdef MEM_FLASH
#ifdef MSC_CTRL
	if (Bal.Rodando) {
	    return (int8_t)USBD_BUSY; // Not ready
	}
#endif

	ret = 0;
#ifdef TAM_512
	uint32_t w25blk = blk_addr / (4096 / 512);
	SPIF_ReadSector(pW25Q, w25blk, ReadFlashBuf, 4096, 0);
	uint32_t resto = blk_addr - (8 * w25blk);
	uint32_t offset = resto * 512;
	memcpy(&ReadFlashBuf[offset], buf, (blk_len * 512));
	SPIF_EraseSector(pW25Q, w25blk);
	SPIF_WriteSector(pW25Q, w25blk, ReadFlashBuf, SPIF_SECTOR_SIZE, 0);
#endif

#ifdef TAM_4096
		uint32_t w25blk = blk_addr / (4096 / 512);
		SPIF_ReadSector(pW25Q, w25blk, ReadFlashBuf, 4096, 0);
		uint32_t resto = blk_addr - (8 * w25blk);
		uint32_t offset = resto * 512;
		memcpy(&ReadFlashBuf[offset], buf, (blk_len * 512));
		SPIF_EraseSector(pW25Q, w25blk);
		SPIF_WriteSector(pW25Q, w25blk, ReadFlashBuf, SPIF_SECTOR_SIZE, 0);
#endif

#else
	  ret = SD_disk_read(0, buf, blk_addr, blk_len);
#endif
#endif
	  return ret;
  /* USER CODE END 7 */
}

/**
  * @brief  .
  * @param  None
  * @retval .
  */
int8_t STORAGE_GetMaxLun(void)
{
  /* USER CODE BEGIN 8 */
  return (STORAGE_LUN_NBR - 1);

  /* USER CODE END 8 */
}

/* USER CODE BEGIN PRIVATE_FUNCTIONS_IMPLEMENTATION */

/* USER CODE END PRIVATE_FUNCTIONS_IMPLEMENTATION */

/**
  * @}
  */

/**
  * @}
  */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/

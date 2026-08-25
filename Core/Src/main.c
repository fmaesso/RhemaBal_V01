/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "crc.h"
#include "dac.h"
#include "dma.h"
#include "fatfs.h"
#include "i2c.h"
#include "rtc.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "usb_otg.h"
#include "usb_device.h"
#include "usbd_cdc_acm_if.h"
#include "nk700_hid.h"
#include "utils.h"
#include "rhemabal.h"
#include "user_diskio.h"
#include "memW25.h"
#include "Tmp75.h"
#include "fasectl.h"
#include "balance.h"
#include "fault_log.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define USB_ONLY
#ifdef USB_ONLY
#define WRITE_PROTOTYPE int _write(int file, char *ptr, int len)
#else
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#endif
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

// .nocache(NOLOAD) :
// {
//    . = ALIGN(32);
//	*.(nocache)
// } >DTCMRAM
//

uint32_t cb_cnt = 0;

TTimers Timers;
FIL fil;
FATFS FatFs;
TUSBCMD UsbCmd;
//TSigCal SigCal __attribute__((section(".RAM")));
TSigCal SigCal;
TBal Bal;
TAmpliCanal AmpliCanal[2];
TLed Led[4];
TSPI_Speed SPI_Speed;
TErro Erro;
uint8_t DebugLevel = 0;

uint8_t CharRec[2];

//volatile uint16_t ADCBuffer[MAX_ADC_BUFFER];

//volatile __attribute__((section(".DTCMRAM_Section"), aligned(4))) adc_type ADCBuffer[MAX_ADC_BUFFER];
volatile __attribute__((section(".DTCMRAM_Section"), aligned(4))) adc_type ADCBuffer[MAX_ADC_BUFFER];

volatile __attribute__((section(".USB_RAM_Section"), aligned(4))) uint8_t USB_Buffer[4096];

//volatile __attribute__((section(".ITCMRAM_Section"), aligned(4))) adc_type TempADCBuffer[MAX_ADC_BUFFER / 2];
//



uint8_t ReadFlashBuf[SPIF_SECTOR_SIZE];

extern USBD_HandleTypeDef hUsbDevice;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
static void MPU_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define MAX_PACKET_SIZE 512	//4096

//void SendDataInChunks(uint8_t *data, uint32_t data_length) {
//    uint32_t bytes_sent = 0;
//    uint32_t chunk_size;
//    int e = 0;
//    while (bytes_sent < data_length) {
//        // Define o tamanho do próximo pacote a ser enviado
//        chunk_size = (data_length - bytes_sent) > MAX_PACKET_SIZE ? MAX_PACKET_SIZE : (data_length - bytes_sent);
//
//        // Envia o pacote usando a função USB CDC
//        if (CDC_Transmit(0, &data[bytes_sent], chunk_size) == USBD_OK) {
//            bytes_sent += chunk_size; // Atualiza a quantidade enviada
//            HAL_Delay(1);  // Pequeno atraso para evitar congestionamento
//            if(e > 1){
//            	e--;
//            }
//        } else {
//            // Se a transmissão falhar, pode-se tentar novamente ou implementar um timeout
//            HAL_Delay(5);
//            e++;
//        }
//    }
//
//}

void SetSPISpeed(SPI_HandleTypeDef *hspi, uint8_t spd){
	uint8_t e = 0;
	if(READ_BIT(hspi->Instance->CR1, SPI_CR1_SPE)){
		e = 1;
		__HAL_SPI_DISABLE(hspi);
	}
	MODIFY_REG(hspi->Instance->CFG1, SPI_CFG1_MBR_Msk, (spd << SPI_CFG1_MBR_Pos));
	if(e){
		SET_BIT(hspi->Instance->CR1, SPI_CR1_SPE);
	}
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){
	if(htim->Instance == htim5.Instance){
		TIM5_Run();
	}
}

static uint32_t ResetReason_ReadAndClear(void)
{
  uint32_t rsr = RCC->RSR;
  RCC->RSR |= RCC_RSR_RMVF;   // limpa flags (write 1)
  __DSB(); __ISB();
  return rsr;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
	//https://rhema-ui-dsyu3qo6.manus.space/

	//C:\Users\ferna\Infineon\Tools\mtb-gcc-arm-eabi\14.2.1\gcc\bin>arm-none-eabi-addr2line -e C:\Users\ferna\git\repository\RhemaBal_V01A\Debug/RhemaBal_V01A.elf -a -f 0x0800A255

//	arm-none-eabi-objcopy -O binary -S --only-section=.isr_vector --only-section=.text --only-section=.rodata --only-section=.ARM.extab --only-section=.ARM.exidx --only-section=.data "${BuildArtifactFileName}" "FIRMWARE.bin"

  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

  /* Enable the CPU Cache */

  /* Enable I-Cache---------------------------------------------------------*/
  SCB_EnableICache();

  /* Enable D-Cache---------------------------------------------------------*/
  SCB_EnableDCache();

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */
  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_BKPRAM_CLK_ENABLE();
      // Wait until backup regulator is initialized
//  RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR, ENABLE);
//  PWR_BackupAccessCmd(ENABLE);
//  RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_BKPSRAM, ENABLE);
//  PWR_BackupRegulatorCmd(ENABLE);

//  BKPSRAM_Init();

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* Configure the peripherals common clocks */
  PeriphCommonClock_Config();

  /* USER CODE BEGIN SysInit */
  SPI_Speed.Tipo = SPI_SPEED_MEM;
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2C1_Init();
  MX_SPI6_Init();
  MX_UART9_Init();
  MX_ADC1_Init();
  MX_TIM4_Init();
  MX_SPI4_Init();
  MX_CRC_Init();
  MX_DAC1_Init();
  MX_TIM6_Init();
  MX_TIM3_Init();
  MX_TIM1_Init();
  MX_TIM5_Init();
  MX_UART4_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */
//  MX_RTC_Init();

  //USER_initialize(0);
  MX_FATFS_Init();

  ExecFiles((uint8_t *)"M");

  HAL_UART_Receive_IT(&huart4, CharRec, 1);

  InitBal();
  Tmp75_Init();

  HAL_ADCEx_Calibration_Start(&hadc1, ADC_CALIB_OFFSET, ADC_SINGLE_ENDED);

  /* Fase 0: Ler MODE_PIN e decidir modo USB antes da enumeração */
  nk700_hid_init();

  MX_USB_OTG_HS_PCD_Init();
  /* Fase 1: monta a pilha USB conforme o modo — composite CDC+MSC no modo
   * padrão, ou HID de interface única no modo NK700 */
  nk700_usb_device_init();
//  NVIC_SetPriority(OTG_HS_IRQn, 3);
  StartStopBal(0);
  NVIC_SetPriority(OTG_HS_IRQn, 6);
  NVIC_SetPriority(TIM5_IRQn, 0);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  while (1)
  {
	  if(Bal.Run == WAVE_OK_TO_BALANCE){
		  if(Bal.RodandoModo == 1){
			  RunBalanco();
			  if(Bal.SendReq == 1){
				  SendBalDados(1);
				  Bal.SendReq = 0;
			  }
			  Bal.Run = STOP_GET_WAVE;
		  }else{
			  RunBalanco();
			  if(Bal.BalSend == SEND_DATA_BAL){
				  SendBalDados(0);
			  }
			  Bal.Run = STOP_GET_WAVE;
		  }
	  }
	  if(UsbCmd.Ok){
		  UsbCmd.Ok = 0;
		  ExecCmd(UsbCmd.Cmd);
	  }
	  TimerTask();
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 30;
  RCC_OscInitStruct.PLL.PLLP = 1;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_3;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_SPI6|RCC_PERIPHCLK_ADC
                              |RCC_PERIPHCLK_SPI4;
  PeriphClkInitStruct.PLL2.PLL2M = 1;
  PeriphClkInitStruct.PLL2.PLL2N = 12;
  PeriphClkInitStruct.PLL2.PLL2P = 2;
  PeriphClkInitStruct.PLL2.PLL2Q = 1;
  PeriphClkInitStruct.PLL2.PLL2R = 2;
  PeriphClkInitStruct.PLL2.PLL2RGE = RCC_PLL2VCIRANGE_3;
  PeriphClkInitStruct.PLL2.PLL2VCOSEL = RCC_PLL2VCOWIDE;
  PeriphClkInitStruct.PLL2.PLL2FRACN = 0;
  PeriphClkInitStruct.Spi45ClockSelection = RCC_SPI45CLKSOURCE_PLL2;
  PeriphClkInitStruct.AdcClockSelection = RCC_ADCCLKSOURCE_PLL2;
  PeriphClkInitStruct.Spi6ClockSelection = RCC_SPI6CLKSOURCE_PLL2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* Em modo HID não existe interface CDC: os endpoints do CDC nunca são abertos,
 * mas dev_state fica CONFIGURED assim mesmo. Sem este teste o printf chamaria
 * CDC_Transmit() sobre um endpoint fechado (maxpacket == 0), escrevendo lixo
 * nos registradores do OTG. Em modo HID toda a saída vai para a UART4. */
#define USB_CDC_DISPONIVEL() \
	((g_usb_mode == USB_MODE_CDC_MSC) && (hUsbDevice.dev_state == USBD_STATE_CONFIGURED))

#ifdef USB_ONLY
WRITE_PROTOTYPE{
	if (USB_CDC_DISPONIVEL())
	{
		if (CDC_Transmit(0, (uint8_t*)ptr, len) != USBD_OK);
	}else{
		HAL_UART_Transmit(&huart4, (uint8_t *)ptr, len, 0xFFFF);
	}
	return len;
}
#else
PUTCHAR_PROTOTYPE{
	if (USB_CDC_DISPONIVEL()){
		while (CDC_Transmit(0, (uint8_t *)&ch, 1) != USBD_OK);
	}else{
		HAL_UART_Transmit(&huart4, (uint8_t *)&ch, 1, 0xFFFF);
	}
//	PiscaComm();
	return 1;
}
#endif

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
	HAL_UART_Receive_IT(&huart4, CharRec, 1);
	if(CharRec[0] == '\r'){
		UsbCmd.Ok = 1;
	}else{
		UsbCmd.Cmd[UsbCmd.Quant] = CharRec[0];
		UsbCmd.Quant++;
		if(UsbCmd.Quant == 256){
			UsbCmd.Quant = 0;
		}
	}
}

#ifdef DAC_LL

/**
  * @brief  DMA transfer error callback
  * @note   This function is executed when the transfer error interrupt
  *         is generated during DMA transfer
  * @retval None
  */
void DacDmaTransferError_Callback()
{
//  /* Error detected during DMA transfer */
//  LED_Blinking(LED_BLINK_ERROR);
}

/**
  * @brief  DAC underrun interruption callback
  * @note   This function is executed when DAC channel underrun error occurs.
  * @retval None
  */
void DacUnderrunError_Callback(void)
{
  /* Note: Disable DAC interruption that caused this error before entering in */
  /*       infinite loop below.                                               */

  /* Disable interruption DAC channel1 underrun */
  LL_DAC_DisableIT_DMAUDR1(DAC1);

//  /* Error from ADC */
//  LED_Blinking(LED_BLINK_ERROR);
}

#endif

/* USER CODE END 4 */

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Number = MPU_REGION_NUMBER1;
  MPU_InitStruct.Size = MPU_REGION_SIZE_32B;
  MPU_InitStruct.SubRegionDisable = 0x0;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_NOT_SHAREABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

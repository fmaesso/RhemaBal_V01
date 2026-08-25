/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32h7xx_hal.h"

#include "stm32h7xx_ll_tim.h"
#include "stm32h7xx_ll_system.h"
#include "stm32h7xx_ll_gpio.h"
#include "stm32h7xx_ll_exti.h"
#include "stm32h7xx_ll_bus.h"
#include "stm32h7xx_ll_cortex.h"
#include "stm32h7xx_ll_rcc.h"
#include "stm32h7xx_ll_utils.h"
#include "stm32h7xx_ll_pwr.h"
#include "stm32h7xx_ll_dma.h"
#include "stm32h7xx_ll_hsem.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdbool.h"
#include <stdio.h>
#include "arm_math.h"
//#include "W25Q.h"
#include "memW25.h"

//#include "stm32h7xx_ll_dma.h"
//#include "stm32h7xx_ll_tim.h"
//

#include "stm32h7xx_ll_bus.h"
#include "stm32h7xx_ll_rcc.h"
#include "stm32h7xx_ll_system.h"
#include "stm32h7xx_ll_utils.h"
#include "stm32h7xx_ll_gpio.h"
#include "stm32h7xx_ll_exti.h"
#include "stm32h7xx_ll_dma.h"
#include "stm32h7xx_ll_tim.h"
//#include "stm32h7xx_ll_dac.h"
#include "stm32h7xx_ll_pwr.h"
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
typedef struct{
//	short Buffer[5000];
	uint8_t *pSend;
	int Quant;
	uint8_t Cmd[256];
	uint8_t Ok;
	uint8_t *Ptr;
	uint8_t TXOk;
}TUSBCMD;

extern TUSBCMD UsbCmd;

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */
//void SetSPISpeed(SPI_HandleTypeDef *hspi, uint32_t spd);

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define FLSH_CS_Pin LL_GPIO_PIN_3
#define FLSH_CS_GPIO_Port GPIOE
#define ADC_CS_Pin LL_GPIO_PIN_4
#define ADC_CS_GPIO_Port GPIOC
#define ADC_RVS_Pin LL_GPIO_PIN_5
#define ADC_RVS_GPIO_Port GPIOC
#define ADC_ALM_Pin LL_GPIO_PIN_0
#define ADC_ALM_GPIO_Port GPIOB
#define ADC_RST_Pin LL_GPIO_PIN_1
#define ADC_RST_GPIO_Port GPIOB
#define C1G2_Pin LL_GPIO_PIN_2
#define C1G2_GPIO_Port GPIOB
#define C1G1_Pin LL_GPIO_PIN_7
#define C1G1_GPIO_Port GPIOE
#define C1G4_Pin LL_GPIO_PIN_8
#define C1G4_GPIO_Port GPIOE
#define C1G3_Pin LL_GPIO_PIN_9
#define C1G3_GPIO_Port GPIOE
#define C2G2_Pin LL_GPIO_PIN_10
#define C2G2_GPIO_Port GPIOE
#define C2G1_Pin LL_GPIO_PIN_11
#define C2G1_GPIO_Port GPIOE
#define C2G4_Pin LL_GPIO_PIN_12
#define C2G4_GPIO_Port GPIOE
#define C2G3_Pin LL_GPIO_PIN_13
#define C2G3_GPIO_Port GPIOE
#define PGA_CS_Pin LL_GPIO_PIN_14
#define PGA_CS_GPIO_Port GPIOE
#define CHS_CS_Pin LL_GPIO_PIN_15
#define CHS_CS_GPIO_Port GPIOE
#define MODE_PIN_Pin LL_GPIO_PIN_10
#define MODE_PIN_GPIO_Port GPIOB
#define PGA_ENB_Pin LL_GPIO_PIN_11
#define PGA_ENB_GPIO_Port GPIOB
#define FASE_SIM_Pin LL_GPIO_PIN_15
#define FASE_SIM_GPIO_Port GPIOB
#define FASE_INT_Pin LL_GPIO_PIN_8
#define FASE_INT_GPIO_Port GPIOD
#define FASE_INT_EXTI_IRQn EXTI9_5_IRQn
#define LED_RED_Pin LL_GPIO_PIN_9
#define LED_RED_GPIO_Port GPIOD
#define LED_YELLOW_Pin LL_GPIO_PIN_10
#define LED_YELLOW_GPIO_Port GPIOD
#define LED_BLUE_Pin LL_GPIO_PIN_11
#define LED_BLUE_GPIO_Port GPIOD
#define DSP_LED_PWM_Pin LL_GPIO_PIN_12
#define DSP_LED_PWM_GPIO_Port GPIOD
#define DSP_CS_Pin LL_GPIO_PIN_15
#define DSP_CS_GPIO_Port GPIOA
#define DSP_RS_Pin LL_GPIO_PIN_0
#define DSP_RS_GPIO_Port GPIOD
#define DSP_RST_Pin LL_GPIO_PIN_1
#define DSP_RST_GPIO_Port GPIOD
#define BUTT3_Pin LL_GPIO_PIN_3
#define BUTT3_GPIO_Port GPIOD
#define BUTT2_Pin LL_GPIO_PIN_4
#define BUTT2_GPIO_Port GPIOD
#define BUTT1_Pin LL_GPIO_PIN_5
#define BUTT1_GPIO_Port GPIOD
#define BALANCA_A0_Pin LL_GPIO_PIN_6
#define BALANCA_A0_GPIO_Port GPIOD
#define BALANCA_SCK_Pin LL_GPIO_PIN_7
#define BALANCA_SCK_GPIO_Port GPIOD
#define BALANCA_MISO_Pin LL_GPIO_PIN_4
#define BALANCA_MISO_GPIO_Port GPIOB
#define BALANCA_SPEED_Pin LL_GPIO_PIN_8
#define BALANCA_SPEED_GPIO_Port GPIOB
#define BALANCA_PWD_Pin LL_GPIO_PIN_9
#define BALANCA_PWD_GPIO_Port GPIOB
#define BALANCA_G1_Pin LL_GPIO_PIN_0
#define BALANCA_G1_GPIO_Port GPIOE
#define BALANCA_G0_Pin LL_GPIO_PIN_1
#define BALANCA_G0_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */
#define FAT_DRV1

#define PGA_CS_ON					PGA_CS_GPIO_Port->ODR &= ~PGA_CS_Pin
#define PGA_CS_OFF					PGA_CS_GPIO_Port->ODR |= PGA_CS_Pin

#define PGA_ENB_OFF					PGA_ENB_GPIO_Port->ODR &= ~PGA_ENB_Pin
#define PGA_ENB_ON					PGA_ENB_GPIO_Port->ODR |= PGA_ENB_Pin


#define ADC_CS_ON					ADC_CS_GPIO_Port->ODR &= ~ADC_CS_Pin
#define ADC_CS_OFF					ADC_CS_GPIO_Port->ODR |= ADC_CS_Pin

#define POT_CS_ON					CHS_CS_GPIO_Port->ODR &= ~CHS_CS_Pin
#define POT_CS_OFF					CHS_CS_GPIO_Port->ODR |= CHS_CS_Pin

#define DAC_PIN_ON					GPIOA->ODR |= LL_GPIO_PIN_4
#define DAC_PIN_OFF					GPIOA->ODR &= ~LL_GPIO_PIN_4

#define A1B0_0						C1G1_GPIO_Port->ODR &= ~C1G1_Pin
#define A1B0_1						C1G1_GPIO_Port->ODR |= C1G1_Pin

#define A1B1_0						C1G2_GPIO_Port->ODR &= ~C1G2_Pin
#define A1B1_1						C1G2_GPIO_Port->ODR |= C1G2_Pin

#define A1B2_0						C1G3_GPIO_Port->ODR &= ~C1G3_Pin
#define A1B2_1						C1G3_GPIO_Port->ODR |= C1G3_Pin

#define A1B3_0						C1G4_GPIO_Port->ODR &= ~C1G4_Pin
#define A1B3_1						C1G4_GPIO_Port->ODR |= C1G4_Pin

#define A2B0_0						C2G1_GPIO_Port->ODR &= ~C2G1_Pin
#define A2B0_1						C2G1_GPIO_Port->ODR |= C2G1_Pin

#define A2B1_0						C2G2_GPIO_Port->ODR &= ~C2G2_Pin
#define A2B1_1						C2G2_GPIO_Port->ODR |= C2G2_Pin

#define A2B2_0						C2G3_GPIO_Port->ODR &= ~C2G3_Pin
#define A2B2_1						C2G3_GPIO_Port->ODR |= C2G3_Pin

#define A2B3_0						C2G4_GPIO_Port->ODR &= ~C2G4_Pin
#define A2B3_1						C2G4_GPIO_Port->ODR |= C2G4_Pin

#define LED_FREQ_OFF				LED_FREQ_GPIO_Port->ODR |= LED_FREQ_Pin
#define LED_FREQ_ON					LED_FREQ_GPIO_Port->ODR &= ~LED_FREQ_Pin

#define LED_COMM_OFF				LED_COMM_GPIO_Port->ODR |= LED_COMM_Pin
#define LED_COMM_ON					LED_COMM_GPIO_Port->ODR &= ~LED_COMM_Pin

#define LED_RUN_OFF					LED_RUN_GPIO_Port->ODR |= LED_RUN_Pin
#define LED_RUN_ON					LED_RUN_GPIO_Port->ODR &= ~LED_RUN_Pin

#define TIM_PWM						TIM4
#define TIM_RPM						TIM3
#define TIM_DAC						TIM6
#define TIM_ADC						TIM5

#define MAX_ADC_BUFFER				25000
#define ADC_BUFFER_PNT				0

#define adc_type					int16_t
//#define adc_type					uint16_t



#define bal_filter_type				double
//#define filter_type				float
//#define bal_filter_type			float
#define dsp_type					float32_t

#define INT_DIR_FALLING				0
#define INT_DIR_RISING				1

#define EXEC_BAL_FUNC				2
#define EXEC_SEND_WAVE				1

#define NO_CHANGE_CHANNEL			0
#define CHANGE_CHANNEL				1
#define SWAP_CHANNEL				2

#define STOP_GET_WAVE				0
#define RUN_GET_WAVE				1
#define WAIT_RPM_STABLE				2
#define WAVE_OK_TO_SEND				3
#define WAVE_SEND_PARAMS			4			//sinaliza envio de dados gerais do grafico
#define WAVE_SEND_DATA				5			//sinaliza envio de dados para grafico
#define WAIT_NEXT_FASE				6


#define SEND_DATA_BAL				0
#define WAIT_TO_SEND_DATA_BAL		1

#define WAVE_OK_TO_BALANCE			5

#define RPM_ESTAVEL					2		//3
#define MAX_AMOSTRAS_GRAU			10
#define MAX_VOLTAS					16

extern uint8_t DebugLevel;
//void DacDmaTransferError_Callback(void);
//void DacUnderrunError_Callback(void);

void SetSPISpeed(SPI_HandleTypeDef *hspi, uint8_t spd);
void SendDataInChunks(uint8_t *data, uint32_t data_length);

/*
 * QDG = Quantidade de amostras por grau
 * frequencia de amostragem =   1 / ((1 / (RPM / 60)) / (QV * 360))
 * 							= (RPM / 60) * QDG * 360
 *
 */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */

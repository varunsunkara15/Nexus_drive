/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#include "stm32g4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define VPH_A_Pin GPIO_PIN_0
#define VPH_A_GPIO_Port GPIOC
#define VPH_B_Pin GPIO_PIN_1
#define VPH_B_GPIO_Port GPIOC
#define VPH_C_Pin GPIO_PIN_2
#define VPH_C_GPIO_Port GPIOC
#define CURR_B_Pin GPIO_PIN_3
#define CURR_B_GPIO_Port GPIOC
#define CURR_A_Pin GPIO_PIN_0
#define CURR_A_GPIO_Port GPIOA
#define VBUS_FAST_Pin GPIO_PIN_1
#define VBUS_FAST_GPIO_Port GPIOA
#define VBUS_Pin GPIO_PIN_2
#define VBUS_GPIO_Port GPIOA
#define SPI1_MISO_Pin GPIO_PIN_6
#define SPI1_MISO_GPIO_Port GPIOA
#define PWM_AL_Pin GPIO_PIN_7
#define PWM_AL_GPIO_Port GPIOA
#define GATE_EN_Pin GPIO_PIN_4
#define GATE_EN_GPIO_Port GPIOC
#define BRAKE_PWM_Pin GPIO_PIN_0
#define BRAKE_PWM_GPIO_Port GPIOB
#define PWM_CL_Pin GPIO_PIN_1
#define PWM_CL_GPIO_Port GPIOB
#define TEMP_FET_HS_Pin GPIO_PIN_8
#define TEMP_FET_HS_GPIO_Port GPIOE
#define CURR_C_Pin GPIO_PIN_9
#define CURR_C_GPIO_Port GPIOE
#define PWM_BL_Pin GPIO_PIN_10
#define PWM_BL_GPIO_Port GPIOE
#define TEMP_MOTOR_Pin GPIO_PIN_11
#define TEMP_MOTOR_GPIO_Port GPIOE
#define DRV_SCLK_Pin GPIO_PIN_12
#define DRV_SCLK_GPIO_Port GPIOE
#define DRV_SDO_Pin GPIO_PIN_13
#define DRV_SDO_GPIO_Port GPIOE
#define DRV_SDI_Pin GPIO_PIN_14
#define DRV_SDI_GPIO_Port GPIOE
#define USART3_RX_Pin GPIO_PIN_15
#define USART3_RX_GPIO_Port GPIOE
#define USART3_TX_Pin GPIO_PIN_10
#define USART3_TX_GPIO_Port GPIOB
#define BT_STATUS1_Pin GPIO_PIN_11
#define BT_STATUS1_GPIO_Port GPIOB
#define DRV_nFAULT_Pin GPIO_PIN_12
#define DRV_nFAULT_GPIO_Port GPIOB
#define SPI2_SCK_Pin GPIO_PIN_13
#define SPI2_SCK_GPIO_Port GPIOB
#define SPI2_MISO_Pin GPIO_PIN_14
#define SPI2_MISO_GPIO_Port GPIOB
#define SPI2_MOSI_Pin GPIO_PIN_15
#define SPI2_MOSI_GPIO_Port GPIOB
#define TEMP_FET_LS_Pin GPIO_PIN_8
#define TEMP_FET_LS_GPIO_Port GPIOD
#define BT_STATUS2_Pin GPIO_PIN_9
#define BT_STATUS2_GPIO_Port GPIOD
#define DRV_nCS_Pin GPIO_PIN_10
#define DRV_nCS_GPIO_Port GPIOD
#define ENC1_CS_Pin GPIO_PIN_6
#define ENC1_CS_GPIO_Port GPIOC
#define ENC2_CS_Pin GPIO_PIN_7
#define ENC2_CS_GPIO_Port GPIOC
#define ENC3_CS_Pin GPIO_PIN_8
#define ENC3_CS_GPIO_Port GPIOC
#define CAN_STB_Pin GPIO_PIN_9
#define CAN_STB_GPIO_Port GPIOC
#define PWM_AH_Pin GPIO_PIN_8
#define PWM_AH_GPIO_Port GPIOA
#define PWM_BH_Pin GPIO_PIN_9
#define PWM_BH_GPIO_Port GPIOA
#define PWM_CH_Pin GPIO_PIN_10
#define PWM_CH_GPIO_Port GPIOA
#define CAN_RX_Pin GPIO_PIN_11
#define CAN_RX_GPIO_Port GPIOA
#define CAN_TX_Pin GPIO_PIN_12
#define CAN_TX_GPIO_Port GPIOA
#define SWDIO_Pin GPIO_PIN_13
#define SWDIO_GPIO_Port GPIOA
#define SWCLK_Pin GPIO_PIN_14
#define SWCLK_GPIO_Port GPIOA
#define BT_MODE_Pin GPIO_PIN_15
#define BT_MODE_GPIO_Port GPIOA
#define SPI3_SCK_Pin GPIO_PIN_10
#define SPI3_SCK_GPIO_Port GPIOC
#define SPI3_MISO_Pin GPIO_PIN_11
#define SPI3_MISO_GPIO_Port GPIOC
#define SPI3_MOSI_Pin GPIO_PIN_12
#define SPI3_MOSI_GPIO_Port GPIOC
#define BT_RX_IND_Pin GPIO_PIN_2
#define BT_RX_IND_GPIO_Port GPIOD
#define SPI1_SCK_Pin GPIO_PIN_3
#define SPI1_SCK_GPIO_Port GPIOB
#define BT_RST_N_Pin GPIO_PIN_4
#define BT_RST_N_GPIO_Port GPIOB
#define SPI1_MOSI_Pin GPIO_PIN_5
#define SPI1_MOSI_GPIO_Port GPIOB
#define LED_R_Pin GPIO_PIN_6
#define LED_R_GPIO_Port GPIOB
#define LED_G_Pin GPIO_PIN_7
#define LED_G_GPIO_Port GPIOB
#define LED_B_Pin GPIO_PIN_9
#define LED_B_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */

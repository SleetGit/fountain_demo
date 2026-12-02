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
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* 这里不放各模块的头文件：谁用谁在 .c 里包含，避免改一个模块头就全工程重编。
 * main.h 只保留 CubeMX 生成的内容（HAL + 引脚宏）。 */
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

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define LED_STATUS_Pin GPIO_PIN_13
#define LED_STATUS_GPIO_Port GPIOC
#define VOLT_ADC_Pin GPIO_PIN_0
#define VOLT_ADC_GPIO_Port GPIOA
#define BT_TX_Pin GPIO_PIN_2
#define BT_TX_GPIO_Port GPIOA
#define BT_RX_Pin GPIO_PIN_3
#define BT_RX_GPIO_Port GPIOA
#define TB6612_PWMA_Pin GPIO_PIN_6
#define TB6612_PWMA_GPIO_Port GPIOA
#define DS1302_CE_Pin GPIO_PIN_0
#define DS1302_CE_GPIO_Port GPIOB
#define DS1302_SCLK_Pin GPIO_PIN_1
#define DS1302_SCLK_GPIO_Port GPIOB
#define DS1302_DAT_Pin GPIO_PIN_10
#define DS1302_DAT_GPIO_Port GPIOB
#define TB6612_AIN1_Pin GPIO_PIN_11
#define TB6612_AIN1_GPIO_Port GPIOB
#define TB6612_AIN2_Pin GPIO_PIN_12
#define TB6612_AIN2_GPIO_Port GPIOB
#define TB6612_STBY_Pin GPIO_PIN_13
#define TB6612_STBY_GPIO_Port GPIOB
#define WS2812_DIN_Pin GPIO_PIN_8
#define WS2812_DIN_GPIO_Port GPIOA
#define KEY_COL1_Pin GPIO_PIN_9
#define KEY_COL1_GPIO_Port GPIOA
#define KEY_COL2_Pin GPIO_PIN_10
#define KEY_COL2_GPIO_Port GPIOA
#define KEY_COL3_Pin GPIO_PIN_11
#define KEY_COL3_GPIO_Port GPIOA
#define KEY_COL4_Pin GPIO_PIN_12
#define KEY_COL4_GPIO_Port GPIOA
#define KEY_ROW1_Pin GPIO_PIN_3
#define KEY_ROW1_GPIO_Port GPIOB
#define KEY_ROW2_Pin GPIO_PIN_4
#define KEY_ROW2_GPIO_Port GPIOB
#define KEY_ROW3_Pin GPIO_PIN_5
#define KEY_ROW3_GPIO_Port GPIOB
#define OLED_SCL_Pin GPIO_PIN_6
#define OLED_SCL_GPIO_Port GPIOB
#define OLED_SDA_Pin GPIO_PIN_7
#define OLED_SDA_GPIO_Port GPIOB
#define KEY_ROW4_Pin GPIO_PIN_8
#define KEY_ROW4_GPIO_Port GPIOB
#define LIGHT_IN_Pin GPIO_PIN_9
#define LIGHT_IN_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */

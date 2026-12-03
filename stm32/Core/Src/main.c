/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "adc.h"
#include "i2c.h"
#include "ltdc.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"
#include "fmc.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "uart_debug.h"
#include "spi_flash.h"
#include "eeprom.h"
#include "uart_esp.h"
#include "app_config.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* 按键事件类型 */
typedef enum
{
  KEY_EVENT_NONE = 0,
  KEY_EVENT_KEY1,     /* KEY1 被按下（PA0）  */
  KEY_EVENT_KEY2      /* KEY2 被按下（PC13） */
} KeyEvent_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* 按键消抖时间（毫秒） */
#define KEY_DEBOUNCE_MS        20U

/* 调试开关：
   1 = 诊断模式：LED 直接跟随按键电平（按住就亮，松开就灭，蓝灯 0.5s 心跳）
   0 = 正式模式：短按切换 LED 亮灭（带 20ms 消抖）
   确认按键正常后把这里改成 0 即可。 */
#define KEY_LED_DIAG_MODE      1

/* 野火挑战者板的 RGB LED 为共阳极接法：引脚输出低电平 = 点亮，高电平 = 熄灭 */
#define LED_R_ON()   HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, GPIO_PIN_RESET)
#define LED_R_OFF()  HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, GPIO_PIN_SET)
#define LED_G_ON()   HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_RESET)
#define LED_G_OFF()  HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_SET)
#define LED_B_ON()   HAL_GPIO_WritePin(LED_B_GPIO_Port, LED_B_Pin, GPIO_PIN_RESET)
#define LED_B_OFF()  HAL_GPIO_WritePin(LED_B_GPIO_Port, LED_B_Pin, GPIO_PIN_SET)

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

#include "usart.h"
#include <stdint.h>

/* printf/scanf 重定向到 USART1 (CH340 下载口) */
int __io_putchar(int ch)
{
  /* 直接写寄存器，绕开 HAL，排除 HAL 层问题 */
  while (!(USART1->SR & USART_SR_TXE)) { }  /* 等待发送寄存器空 */
  USART1->DR = (uint8_t)ch;
  return ch;
}
int __io_getchar(void)
{
  uint8_t ch = 0;
  HAL_UART_Receive(&huart1, &ch, 1, HAL_MAX_DELAY);
  return (int)ch;
}

#if (KEY_LED_DIAG_MODE == 0)
/**
  * @brief  按键扫描（带 20ms 软件消抖）
  * @note   野火挑战者板的按键：松开时读到的电平为低，按下时为高；
  *         本函数只在“按下的那一瞬间”返回一次事件，按住不放不会重复触发。
  * @retval KeyEvent_t 当前按键事件
  */
static KeyEvent_t Key_Scan(void)
{
  static uint8_t key1_prev = GPIO_PIN_RESET;  /* 上一次采样电平：RESET = 松开 */
  static uint8_t key2_prev = GPIO_PIN_RESET;
  KeyEvent_t event = KEY_EVENT_NONE;

  uint8_t key1_now = HAL_GPIO_ReadPin(KEY1_GPIO_Port, KEY1_Pin);
  uint8_t key2_now = HAL_GPIO_ReadPin(KEY2_GPIO_Port, KEY2_Pin);

  /* KEY1：检测到“松开 -> 按下”的上升沿后延时复检，滤除抖动 */
  if ((key1_prev == GPIO_PIN_RESET) && (key1_now == GPIO_PIN_SET))
  {
    HAL_Delay(KEY_DEBOUNCE_MS);
    key1_now = HAL_GPIO_ReadPin(KEY1_GPIO_Port, KEY1_Pin);
    if (key1_now == GPIO_PIN_SET)
    {
      event = KEY_EVENT_KEY1;
    }
  }
  /* KEY2：同样的处理，两个键同时按下时以 KEY2 为准 */
  else if ((key2_prev == GPIO_PIN_RESET) && (key2_now == GPIO_PIN_SET))
  {
    HAL_Delay(KEY_DEBOUNCE_MS);
    key2_now = HAL_GPIO_ReadPin(KEY2_GPIO_Port, KEY2_Pin);
    if (key2_now == GPIO_PIN_SET)
    {
      event = KEY_EVENT_KEY2;
    }
  }

  key1_prev = key1_now;
  key2_prev = key2_now;

  return event;
}
#endif /* KEY_LED_DIAG_MODE == 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART1_UART_Init();
  MX_I2C1_Init();
  MX_SPI5_Init();
  MX_ADC1_Init();
  MX_TIM3_Init();
  MX_FMC_Init();
  MX_LTDC_Init();
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */

  /* 上电立刻关蜂鸣器：CubeMX 默认把 PC6 拉低，低电平触发会一直响 */
  HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);

  /* 修复 SysTick：HAL_Init() 时 SystemCoreClock 还是默认 16MHz，
     SystemClock_Config() 之后变成 180MHz，但 SysTick 没有重配。
     重新调用 HAL_InitTick 让它用正确的 180MHz 算重载值。*/
  HAL_InitTick(TICK_INT_PRIORITY);

  UART_Debug_Init();
  UART_ESP_Init();

  /* 远程控制（中断接收 + 任务）在 MX_FREERTOS_Init 里启动 */

  /* ----------------------------------------------------------------
     把两个按键重新配置成“内部下拉输入”。
     野火挑战者板的按键电路：未按下时引脚被拉到 GND（低电平），
     按下时接通 3.3V（高电平）。所以用下拉输入，按下读到高。
     这段放在 USER CODE 里，CubeMX 重新生成代码也不会被覆盖。
     ---------------------------------------------------------------- */
  {
    GPIO_InitTypeDef key_init = {0};

    key_init.Mode  = GPIO_MODE_INPUT;
    key_init.Pull  = GPIO_PULLDOWN;
    key_init.Speed = GPIO_SPEED_FREQ_LOW;

    key_init.Pin = KEY1_Pin;
    HAL_GPIO_Init(KEY1_GPIO_Port, &key_init);

    key_init.Pin = KEY2_Pin;
    HAL_GPIO_Init(KEY2_GPIO_Port, &key_init);
  }

  /* 上电先把三颗 LED 全部熄灭（共阳极，写高电平为灭） */
  LED_R_OFF();
  LED_G_OFF();
  LED_B_OFF();

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

#if KEY_LED_DIAG_MODE
    /* ================= 诊断模式 =================
       不做消抖、不做边沿判断，LED 直接跟随按键引脚电平
       （野火挑战者板：未按下 = 低电平，按下 = 高电平）：
         红灯 = KEY1（PA0）按下就亮，松开就灭
         绿灯 = KEY2（PC13）按下就亮，松开就灭
         蓝灯 = 0.5s 心跳，证明程序在正常跑
       现象判断：
         - 按住 KEY1 红灯亮、松开灭  -> 按键和引脚都正常，把 KEY_LED_DIAG_MODE 改成 0
         - 红灯完全不随按键变化       -> 按键不在 PA0 上，或自检闪烁都没看到（没烧录）
       ========================================= */
    HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin,
                      (HAL_GPIO_ReadPin(KEY1_GPIO_Port, KEY1_Pin) == GPIO_PIN_SET)
                        ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin,
                      (HAL_GPIO_ReadPin(KEY2_GPIO_Port, KEY2_Pin) == GPIO_PIN_SET)
                        ? GPIO_PIN_RESET : GPIO_PIN_SET);

    {
      static uint32_t tick_heartbeat = 0;
      if ((HAL_GetTick() - tick_heartbeat) >= 500U)
      {
        tick_heartbeat = HAL_GetTick();
        HAL_GPIO_TogglePin(LED_B_GPIO_Port, LED_B_Pin);
      }
    }

    HAL_Delay(10);
#else
    /* ================= 正式模式 ================= */
    /* 每轮循环扫描一次按键，无按键按下时 Key_Scan 立即返回 NONE */
    switch (Key_Scan())
    {
      case KEY_EVENT_KEY1:                        /* KEY1 短按：红灯亮 / 灭 */
        HAL_GPIO_TogglePin(LED_R_GPIO_Port, LED_R_Pin);
        break;

      case KEY_EVENT_KEY2:                        /* KEY2 短按：绿灯亮 / 灭 */
        HAL_GPIO_TogglePin(LED_G_GPIO_Port, LED_G_Pin);
        break;

      default:
        break;
    }
#endif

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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 360;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 8;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Activate the Over-Drive mode
  */
  if (HAL_PWREx_EnableOverDrive() != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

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

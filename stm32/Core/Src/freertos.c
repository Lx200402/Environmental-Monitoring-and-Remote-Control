/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "adc.h"
#include "tim.h"
#include "usart.h"
#include "actuator.h"
#include "dht11.h"
#include "ap3216c.h"
#include "remote_cmd.h"
#include "settings.h"
#include "app_config.h"
#include "sdram.h"
#include "display.h"
#include "app_data.h"
#include "lvgl.h"
#include "lv_port_disp.h"
#include "ui.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for test02 */
osThreadId_t test02Handle;
const osThreadAttr_t test02_attributes = {
  .name = "test02",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for myTask03 */
osThreadId_t myTask03Handle;
const osThreadAttr_t myTask03_attributes = {
  .name = "myTask03",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal1,
};
/* Definitions for keyTask */
osThreadId_t keyTaskHandle;
const osThreadAttr_t keyTask_attributes = {
  .name = "keyTask",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void StartTask02(void *argument);
void StartTask03(void *argument);
void StartTask04(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */
  /* 调度器启动前创建共享数据互斥量与显示就绪信号量 */
  app_data_init();
  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of test02 */
  test02Handle = osThreadNew(StartTask02, NULL, &test02_attributes);

  /* creation of myTask03 */
  myTask03Handle = osThreadNew(StartTask03, NULL, &myTask03_attributes);

  /* creation of keyTask */
  keyTaskHandle = osThreadNew(StartTask04, NULL, &keyTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */

  /* 远程控制：接收任务 + 命令任务 + 心跳任务（USART3） */
  Remote_Start();

  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_StartTask02 */
/**
* @brief Function implementing the test02 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask02 */
void StartTask02(void *argument)
{
  /* USER CODE BEGIN StartTask02 */

  /* ================================================================
     ADC + PWM 外设验证任务
     - ADC1: PC5(IN15) 电池分压 / PC1(IN11) 光敏分压，每 1s 读一次打印
     - TIM3 CH1 (PA6) 舵机：500 -> 2500 -> 500 us 缓慢扫描
     - TIM3 CH2 (PA7) 风扇：占空比 0 -> 1000 -> 0 渐变
     验证通过后这段测试代码会被正式业务逻辑替换
     ================================================================ */
  uint32_t adc_raw[2] = {0, 0};
  uint16_t servo_pulse = 1500;     /* 舵机脉宽 us，500~2500（自动模式停 90°） */
  uint16_t fan_duty    = 0;        /* 风扇 CCR，0~19999 */

  /* 自动模式的阈值状态机（带迟滞，避免在阈值附近来回抖） */
  uint8_t heat_on  = 0U;           /* 温度低于下限 → 继电器（加热） */
  uint8_t dehum_on = 0U;           /* 湿度高于上限 → 继电器（除湿） */
  uint8_t lamp_on  = 0U;           /* 光照低于下限 → 继电器（补光） */

  /* 启动 PWM 输出 */
  HAL_StatusTypeDef pwm_st1 = HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
  HAL_StatusTypeDef pwm_st2 = HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);

  /* 把定时器和引脚的真实状态打出来，用来确认 PA7 到底有没有在输出 */
  {
    printf("[PWM] start ch1=%d ch2=%d | CR1=0x%04X CCER=0x%04X PSC=%lu ARR=%lu CCR1=%lu CCR2=%lu\r\n",
           (int)pwm_st1, (int)pwm_st2,
           (unsigned)htim3.Instance->CR1,
           (unsigned)htim3.Instance->CCER,
           (unsigned long)htim3.Instance->PSC,
           (unsigned long)htim3.Instance->ARR,
           (unsigned long)htim3.Instance->CCR1,
           (unsigned long)htim3.Instance->CCR2);
    printf("[PWM] GPIOA MODER=0x%08lX (PA6/PA7 应为 0xA = AF)\r\n",
           (unsigned long)GPIOA->MODER);
  }

  /* DHT11 初始化 */
  DHT11_Init();

  /* 光照来源：USE_AP3216C=1 时用板载 AP3216C；默认 0，用外部光敏模块接 PC1 */
#if USE_AP3216C
  uint8_t als_ok = AP3216C_Init();
#else
  uint8_t als_ok = 0U;
  printf("[LIGHT] external module on PC1 (ADC1_IN11)\r\n");
#endif
  /* 下一���采样时刻；DHT11 上电后要 1s 才稳定，首次读取放到 1s 后 */
  uint32_t next_dht_tick;
  uint8_t  dht_fail_cnt = 0;
  next_dht_tick = HAL_GetTick() + 1000U;

  for(;;)
  {
    /* ---- ADC 读取：扫描模式，两个 rank 依次转换 ---- */
    /* 记录 Poll 返回值：0=OK 3=TIMEOUT，用于区分“引脚为 0V”和“转换没完成” */
    HAL_StatusTypeDef adc_st1, adc_st2;
    adc_raw[0] = 0;
    adc_raw[1] = 0;
    HAL_ADC_Start(&hadc1);
    adc_st1 = HAL_ADC_PollForConversion(&hadc1, 20);
    if (adc_st1 == HAL_OK)
    {
      adc_raw[0] = HAL_ADC_GetValue(&hadc1);   /* Rank1 = IN15 = PC5 电池分压 */
    }
    adc_st2 = HAL_ADC_PollForConversion(&hadc1, 20);
    if (adc_st2 == HAL_OK)
    {
      adc_raw[1] = HAL_ADC_GetValue(&hadc1);   /* Rank2 = IN11 = PC1 光敏 */
    }
    HAL_ADC_Stop(&hadc1);

    /* 12bit 满量程 4095 对应 3.3V，先算成引脚毫伏（整数，避免 float printf）
       电池：引脚电压 × 分压比 = 实际电压（分压比在 app_config.h 里配）
       光照：0~3.3V 线性映射成 0~100%，模块"越亮电压越低"时把 LIGHT_ADC_INVERT 改 1 */
    uint32_t pin_bat_mv   = (uint32_t)adc_raw[0] * 3300U / 4095U;
    uint32_t pin_light_raw = (uint32_t)adc_raw[1] * 3300U / 4095U;

    /* 光敏这一路是悬空/高阻时噪声很大（几 mV ~ 几十 mV 乱跳），
       取最近 4 次平均，显示和判定都稳一些 */
    static uint32_t light_hist[4] = {0, 0, 0, 0};
    static uint8_t  light_idx = 0;
    light_hist[light_idx] = pin_light_raw;
    light_idx = (uint8_t)((light_idx + 1U) & 3U);
    uint32_t pin_light_mv = (light_hist[0] + light_hist[1] + light_hist[2] + light_hist[3]) / 4U;

    uint32_t bat_mv       = pin_bat_mv * (uint32_t)(BAT_ADC_R_TOP_K + BAT_ADC_R_BOT_K) /
                            (uint32_t)BAT_ADC_R_BOT_K;

    /* 光照：优先用板载 AP3216C（I2C1，直接出 lux）；
       没有这个传感器时才退回外部光敏 ADC（PC1）的区间映射 */
    uint32_t light_lux = 0;
    uint32_t light_pct;
    uint8_t  light_src = 0;

    if (als_ok)
    {
      light_lux = AP3216C_ReadLux();
      /* 0~1000 lux 线性映射到 0~100%，供阈值联动使用 */
      light_pct = light_lux / 10U;
      if (light_pct > 100U)
      {
        light_pct = 100U;
      }
      light_src = 1U;
    }
    else
    {
      /* 电压区间 -> 0~100%，方向由 LIGHT_ADC_INVERT 决定
         （你的模块是"越亮电压越低"，INVERT=1） */
      int32_t light_span = (int32_t)LIGHT_MV_MAX - (int32_t)LIGHT_MV_MIN;
      int32_t light_rel  = (int32_t)pin_light_mv - (int32_t)LIGHT_MV_MIN;
      if (light_span <= 0) light_span = 1;
      if (light_rel < 0) light_rel = 0;
      if (light_rel > light_span) light_rel = light_span;
      light_pct = (uint32_t)(light_rel * 100 / light_span);
#if LIGHT_ADC_INVERT
      light_pct = 100U - light_pct;
#endif
      light_src = 0U;
    }

    /* ---- 每 2s 读一次 DHT11（DHT11 采样周期 >= 1s） ----
       失败时只把下次采样时间推后 1s，不在任务里 osDelay 重试，
       否则传感器掉线时会把舵机/风扇的 PWM 刷新一起卡住 2s。 */
    if ((int32_t)(HAL_GetTick() - next_dht_tick) >= 0)
    {
      uint8_t h_i = 0, h_d = 0, t_i = 0, t_d = 0;
      HAL_StatusTypeDef dht_st = DHT11_Read(&h_i, &h_d, &t_i, &t_d);

      /* 数值合理性：湿度 0~100%、温度 0~80℃（覆盖 DHT22 量程）、小数位 0~9。
         驱动已把 DHT11 / DHT22 两种格式统一成“整数 + 一位小数”。 */
      if (dht_st == HAL_OK && h_i <= 100 && h_d <= 9 && t_i <= 80 && t_d <= 9)
      {
        dht_fail_cnt = 0;
        app_data_lock();
        g_app_data.temp_int = t_i; g_app_data.temp_dec = t_d;
        g_app_data.humi_int = h_i; g_app_data.humi_dec = h_d;
        g_app_data.dht11_ok = 1;
        app_data_unlock();
        next_dht_tick = HAL_GetTick() + 2000U;
      }
      else
      {
        /* 偶发丢帧先重试（1s 后）；连续 3 次失败才判离线。
           数值保留，避免界面在 0 值和上次值之间来回跳。 */
        if (dht_fail_cnt < 3U) dht_fail_cnt++;
        if (dht_fail_cnt >= 3U)
        {
          app_data_lock();
          g_app_data.dht11_ok = 0;
          app_data_unlock();
        }
        printf("[DHT] Read failed (stage=%u idle=%u low=%u cnt=%u raw=%02X %02X %02X %02X %02X)\r\n",
               (unsigned)dht11_fail_stage, (unsigned)dht11_idle_level,
               (unsigned)dht11_low_readback, (unsigned)dht_fail_cnt,
               (unsigned)dht11_raw[0], (unsigned)dht11_raw[1], (unsigned)dht11_raw[2],
               (unsigned)dht11_raw[3], (unsigned)dht11_raw[4]);
        next_dht_tick = HAL_GetTick() + 1000U;
      }
    }

    /* ---- 取当前数据（DHT 刚更新过就用最新的） ---- */
    uint8_t manual_mode, dht_ok;
    uint8_t t_i, t_d, h_i, h_d;
    app_data_lock();
    manual_mode = g_app_data.manual;
    dht_ok      = g_app_data.dht11_ok;
    t_i         = g_app_data.temp_int;
    t_d         = g_app_data.temp_dec;
    h_i         = g_app_data.humi_int;
    h_d         = g_app_data.humi_dec;
    app_data_unlock();

    /* ================================================================
       阈值联动 / 手动跟随
       自动模式：
         温度 > 上限   → 风扇按温差线性提速（40%~100%），报警
         温度 < 下限   → 继电器吸合（加热），报警
         湿度 > 上限   → 风扇至少 50% 通风 + 继电器吸合（除湿）
         湿度 < 下限   → 报警
         光照 < 下限   → 继电器吸合（补光），报警
         舵机停在 90°
       手动模式：完全跟随界面下发的舵机/风扇/继电器
       ================================================================ */
    uint8_t relay = 0U;
    uint8_t alarm = 0U;

    /* 光照传感器是否真的接上了：
       板载 AP3216C 读到了就是有效；走外部 ADC 时，引脚电压长期接近 0
       说明那一路是悬空的，不能拿它去做阈值判断，否则会一直误报"光照不足"。 */
    const uint8_t light_valid = (uint8_t)((light_src != 0U) || (pin_light_mv >= 100U));

    if (manual_mode)
    {
      app_data_lock();
      servo_pulse = g_app_data.servo_pulse;
      fan_duty    = g_app_data.fan_duty;
      relay       = g_app_data.relay_on;
      app_data_unlock();
    }
    else
    {
      int32_t t10 = (int32_t)t_i * 10 + (int32_t)t_d;   /* 0.1℃ */
      int32_t h10 = (int32_t)h_i * 10 + (int32_t)h_d;   /* 0.1%  */

      /* 阈值来自 Settings（默认值取自 app_config.h，可被远程 0x03 命令修改） */
      const Thresholds *th = Settings_Get();
      const int32_t th_t_hi = (int32_t)(th->temp_high * 10.0f);
      const int32_t th_t_lo = (int32_t)(th->temp_low  * 10.0f);
      const int32_t th_h_hi = (int32_t)(th->humi_high * 10.0f);
      const int32_t th_h_lo = (int32_t)(th->humi_low  * 10.0f);
      const int32_t th_l_lo = (int32_t)(th->light_low);

      /* 风扇：温度超上限后按温差提速，40% 起步，每 0.1℃ 加 1.2% */
      fan_duty = 0U;
      if (dht_ok && (t10 > th_t_hi))
      {
        int32_t over = t10 - th_t_hi;
        if (over > 100) over = 100;                     /* 最多到 +10℃ */
        fan_duty = (uint16_t)(8000 + over * 120);       /* 8000~20000 */
      }
      /* 湿度超上限：风扇至少 50% 帮助通风 */
      if (dht_ok && (h10 > th_h_hi) && (fan_duty < 10000U))
      {
        fan_duty = 10000U;
      }

      /* 加热 / 除湿 / 补光：各自带迟滞，避免阈值附近反复开关 */
      if (dht_ok)
      {
        if (t10 < th_t_lo)                                          heat_on = 1U;
        else if (t10 > th_t_lo + TH_HYST_TEMP_X10)                  heat_on = 0U;

        if (h10 > th_h_hi)                                          dehum_on = 1U;
        else if (h10 < th_h_hi - TH_HYST_HUMI_X10)                  dehum_on = 0U;
      }
      if (light_valid)
      {
        if (light_pct < (uint32_t)th_l_lo)                              lamp_on = 1U;
        else if (light_pct > (uint32_t)(th_l_lo + TH_HYST_LIGHT_PCT))   lamp_on = 0U;
      }
      else
      {
        lamp_on = 0U;   /* 没接光照传感器：不做补光，也不参与报警 */
      }

      relay = (uint8_t)((heat_on || dehum_on || lamp_on) ? 1U : 0U);

      /* 报警：任一参数越界（传感器离线时不报，避免误报） */
      if (dht_ok)
      {
        if ((t10 > th_t_hi) || (t10 < th_t_lo) ||
            (h10 > th_h_hi) || (h10 < th_h_lo))
        {
          alarm = 1U;
        }
      }
      if (light_valid && (light_pct < (uint32_t)th_l_lo))
      {
        alarm = 1U;
      }

      servo_pulse = 1500U;   /* 自动模式下舵机停中位 */
    }

    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, servo_pulse);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, fan_duty);

    /* 风扇档位变化时，回读 PA7 的实际电平占比：
       引脚真的在输出 PWM 的话，这个比例应该接近 CCR2/ARR。
       不接任何东西读 IDR 也有效（推挽复用输出时 IDR 反映引脚真实电平）。 */
    static uint16_t s_last_fan_dbg = 0xFFFFU;
    if (fan_duty != s_last_fan_dbg)
    {
      s_last_fan_dbg = fan_duty;

      uint32_t hi = 0;
      for (uint32_t i = 0; i < 100U; i++)
      {
        if ((GPIOA->IDR & GPIO_PIN_7) != 0U)
        {
          hi++;
        }
        HAL_Delay(1);   /* 100 次 x 1ms = 100ms，覆盖 50Hz 的 5 个周期 */
      }

      printf("[PWM] FAN=%u CCR2=%lu CR1=0x%04X CCER=0x%04X MODER=0x%08lX -> PA7 high=%lu%%\r\n",
             (unsigned)fan_duty,
             (unsigned long)TIM3->CCR2,
             (unsigned)TIM3->CR1,
             (unsigned)TIM3->CCER,
             (unsigned long)GPIOA->MODER,
             (unsigned long)hi);
    }

    /* 状态行每 5 秒打一次，避免刷屏；需要时改这个间隔即可 */
    static uint32_t last_print_tick = 0;
    if ((HAL_GetTick() - last_print_tick) >= 5000U)
    {
      last_print_tick = HAL_GetTick();
      printf("[CTRL] %s T=%d.%dC H=%d.%d%% L=%lu%s/%lu%% BAT=%lu.%02luV | FAN=%4u RELAY=%u%s\r\n",
             manual_mode ? "MANUAL" : "AUTO",
             t_i, t_d, h_i, h_d,
             light_src ? (unsigned long)light_lux : (unsigned long)pin_light_mv,
             light_src ? "lx" : "mV",
             (unsigned long)light_pct,
             (unsigned long)(bat_mv / 1000U), (unsigned long)((bat_mv % 1000U) / 10U),
             fan_duty, relay,
             alarm ? " ALARM" : "");
    }

    /* 写入共享数据区，供 LVGL 桌面显示 */
    app_data_lock();
    g_app_data.bat_mv      = bat_mv;
    g_app_data.light_mv    = pin_light_mv;
    g_app_data.light_pct   = (uint8_t)light_pct;
    g_app_data.light_lux   = light_lux;
    g_app_data.light_src   = light_src;

    /* 执行器只在"自动模式"下由本任务写回，而且写之前再确认一次当前仍是自动。
       否则刚通过远程/按键切到手动、甚至刚下发的继电器命令，
       可能被本轮自动逻辑算出来的 0 覆盖掉（之前 relay 不生效就是这个原因）。 */
    if ((manual_mode == 0U) && (g_app_data.manual == 0U))
    {
        g_app_data.servo_pulse = servo_pulse;
        g_app_data.fan_duty    = fan_duty;
        g_app_data.relay_on    = relay;
        g_app_data.alarm       = alarm;
    }
    else if (g_app_data.manual != 0U)
    {
        g_app_data.alarm = 0U;   /* 手动模式不报警 */
    }
    app_data_unlock();

    /* 每 2 秒把状态打包成二进制帧发给上位机/ESP（远程端会继续转发给手机） */
    static uint32_t last_report_tick = 0;
    if ((HAL_GetTick() - last_report_tick) >= 2000U)
    {
      last_report_tick = HAL_GetTick();
      Remote_SendStatus();
    }

    /* 手动模式跑快一点，按键操作及时生效；自动模式 1 秒一步足够 */
    osDelay(manual_mode ? 100 : 1000);
  }
  /* USER CODE END StartTask02 */
}

/* USER CODE BEGIN Header_StartTask03 */
/**
* @brief Function implementing the myTask03 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask03 */
void StartTask03(void *argument)
{
  /* USER CODE BEGIN StartTask03 */

  /* ================================================================
     SDRAM 初始化 + 自检
     - SDRAM_Init(): 发送初始化命令序列（CLK→PALL→AUTOREFRESH→LOAD_MODE）+ 刷新率
     - SDRAM_SelfTest(): 前 1KB 8bit/16bit 读写比对
     - 结果通过串口打印 [SDRAM] PASS / FAIL
     ================================================================ */
  if (SDRAM_Init() == HAL_OK)
  {
    SDRAM_SelfTest();
    printf("[BOOT] SDRAM ok\r\n");
  }
  else
  {
    printf("[BOOT] SDRAM FAIL\r\n");
  }

  /* ================================================================
     LTDC 显示初始化（Layer0，RGB565，帧缓冲在 SDRAM）
     不再刷彩条：UI 紧接着就会整屏绘制，彩条只会让开机闪一下
     ================================================================ */
  Display_Init();

  /* ================================================================
     显示硬件就绪，通知 UI 任务开始绘制
     ================================================================ */
  app_data_signal_display_ready();

  /* ================================================================
     执行器输出任务（蜂鸣器 PC6 + 继电器 PF8）
     - 启动时蜂鸣器响 2 声（说明任务已运行）
     - 之后跟随 g_app_data.relay_on（自动模式由阈值联动算出，手动模式由界面下发），
       只在状态变化时动作，避免继电器反复吸合
     - 报警（alarm 上升沿）时蜂鸣器响两声提示
     ================================================================ */
  Actuator_Init();
  Buzzer_Beep(1, 60);   /* 开机短鸣一声，确认蜂鸣器在线 */

  uint8_t last_cmd   = 0xFF;
  uint8_t last_alarm = 0U;
  for(;;)
  {
    uint8_t cmd, alarm, manual_mode;
    app_data_lock();
    cmd         = g_app_data.relay_on;
    alarm       = g_app_data.alarm;
    manual_mode = g_app_data.manual;
    app_data_unlock();

    if (cmd != last_cmd)
    {
      if (cmd) Relay_On(); else Relay_Off();
      printf("[ACT] Relay = %s (%s)\r\n", cmd ? "ON" : "OFF", manual_mode ? "manual" : "auto");
      last_cmd = cmd;
    }

    /* 报警上升沿提示一声；同时把报警状态打到串口便于排查 */
    if ((alarm != 0U) && (last_alarm == 0U))
    {
      Buzzer_Beep(2, 80);
      printf("[ACT] ALARM on\r\n");
    }
    else if ((alarm == 0U) && (last_alarm != 0U))
    {
      printf("[ACT] ALARM cleared\r\n");
    }
    last_alarm = alarm;

    osDelay(100);
  }
  /* USER CODE END StartTask03 */
}

/* USER CODE BEGIN Header_StartTask04 */
/**
* @brief Function implementing the keyTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask04 */
void StartTask04(void *argument)
{
  /* USER CODE BEGIN StartTask04 */

  /* ================================================================
     显示任务：等显示硬件就绪 -> 初始化 LVGL + AiDoGUI 界面 -> 驱动渲染
     ================================================================ */
  app_data_wait_display_ready();

  lv_init();
  lv_port_disp_init();
  aidogui_init();

  for(;;)
  {
    uint32_t idle = lv_timer_handler();
    osDelay(idle < 5 ? 5 : (idle > 20 ? 20 : idle));
  }
  /* USER CODE END StartTask04 */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */


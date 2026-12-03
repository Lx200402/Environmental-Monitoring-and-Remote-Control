/**
 * @file app_data.h
 * 全局传感器/执行器数据共享区。
 * 传感器任务写、LVGL 任务读，用互斥量保护。
 */
#ifndef APP_DATA_H
#define APP_DATA_H

#include "main.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <stdint.h>

typedef struct
{
    /* DHT11 温湿度 */
    uint8_t  temp_int;     /* 温度整数部分 (℃) */
    uint8_t  temp_dec;     /* 温度小数部分 */
    uint8_t  humi_int;     /* 湿度整数部分 (%) */
    uint8_t  humi_dec;     /* 湿度小数部分 */
    uint8_t  dht11_ok;     /* 1=最近一次读取成功 */

    /* ADC */
    uint32_t bat_mv;       /* 电池电压 mV（已按分压比换算成实际电压） */
    uint32_t light_mv;     /* 光敏分压点引脚电压 mV（诊断用） */
    uint8_t  light_pct;    /* 光照强度 0~100%（阈值联动用） */
    uint32_t light_lux;    /* 板载 AP3216C 读到的照度（lux） */
    uint8_t  light_src;    /* 1=板载 AP3216C，0=外部 ADC（PC4） */

    /* 执行器 */
    uint8_t  relay_on;     /* 继电器 1=吸合 */
    uint16_t servo_pulse;  /* 舵机 PWM 脉宽 us (500~2500) */
    uint16_t fan_duty;     /* 风扇 PWM 比较值 (0~19999) */
    uint8_t  manual;       /* 0=自动（阈值联动）, 1=手动（界面控制） */
    uint8_t  alarm;        /* 1=有参数越界（自动模式） */

    /* 系统 */
    uint32_t uptime_s;     /* 上电时长秒 */
    uint8_t  link_online;  /* 1=上位机/ESP 在线（心跳正常） */
} app_data_t;

extern app_data_t          g_app_data;
extern SemaphoreHandle_t   g_app_data_mutex;

void app_data_init(void);          /* 创建互斥量，在调度器启动前调用 */

void app_data_lock(void);          /* 获取互斥量（死等） */
void app_data_unlock(void);        /* 释放互斥量 */

/* 显示就绪信号量：StartTask03 完成 Display_Init 后置位，LVGL 任务等待它 */
void app_data_signal_display_ready(void);
void app_data_wait_display_ready(void);

#endif /* APP_DATA_H */

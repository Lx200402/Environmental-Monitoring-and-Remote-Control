/**
 * @file app_data.c
 * 全局共享数据 + 互斥量 + 显示就绪信号量实现
 */
#include "app_data.h"
#include <stdio.h>

app_data_t        g_app_data;
SemaphoreHandle_t g_app_data_mutex;

static SemaphoreHandle_t s_disp_ready;

void app_data_init(void)
{
    g_app_data_mutex   = xSemaphoreCreateMutex();
    s_disp_ready       = xSemaphoreCreateBinary();
}

void app_data_lock(void)
{
    xSemaphoreTake(g_app_data_mutex, portMAX_DELAY);
}

void app_data_unlock(void)
{
    xSemaphoreGive(g_app_data_mutex);
}

void app_data_signal_display_ready(void)
{
    xSemaphoreGive(s_disp_ready);
}

void app_data_wait_display_ready(void)
{
    xSemaphoreTake(s_disp_ready, portMAX_DELAY);
}

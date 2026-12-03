/**
 * @file remote_cmd.c
 * 远程控制任务层
 *
 *  接收任务（高优先级）：阻塞等 ISR 通知 → 解析帧 → 入命令队列
 *  命令任务（较高）    ：阻塞等队列 → 执行命令 → 回一帧当前状态
 *  心跳任务（低）      ：每 500ms 检查一次心跳
 *
 * 这样 ISR 里只搬字节，解析和执行都在任务里，互不阻塞。
 */
#include "remote_cmd.h"
#include "remote_link.h"
#include "frame_codec.h"
#include "heartbeat.h"
#include "settings.h"
#include "app_data.h"
#include "actuator.h"
#include "usart.h"

#include "cmsis_os.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include <string.h>

static QueueHandle_t s_cmd_queue = NULL;

/* ---------------- 状态上报 ---------------- */
void Remote_SendStatus(void)
{
    app_data_t d;
    app_data_lock();
    d = g_app_data;
    app_data_unlock();

    Sensors_Data_Wire w;
    memset(&w, 0, sizeof(w));
    w.temperature = (float)d.temp_int + ((float)d.temp_dec * 0.1f);
    w.humidity    = (float)d.humi_int + ((float)d.humi_dec * 0.1f);
    w.light       = (uint16_t)d.light_pct;
    w.battery_v   = (float)d.bat_mv / 1000.0f;
    /* soil_humidity / mq2_raw / lux 本板没有，保持 0 */

    (void)RemoteLink_SendSensor(&w);
}

/* ---------------- 命令执行 ---------------- */
static void remote_execute(const UART_Command *cmd)
{
    switch (cmd->command_id)
    {
    case CMD_RELAY:
        if (cmd->length >= 1U)
        {
            app_data_lock();
            g_app_data.relay_on = (cmd->payload[0] != 0U) ? 1U : 0U;
            g_app_data.manual   = 1U;
            app_data_unlock();
        }
        break;

    case CMD_BUZZER_BEEP:
        {
            uint16_t ms = 200U;
            if (cmd->length >= 2U)
            {
                ms = (uint16_t)(cmd->payload[0] | ((uint16_t)cmd->payload[1] << 8));
            }
            if (ms > 1000U) ms = 1000U;
            Buzzer_Beep(1U, ms);
        }
        break;

    case CMD_SET_THRESHOLDS:
        if (cmd->length >= sizeof(Thresholds))
        {
            Thresholds th;
            memcpy(&th, cmd->payload, sizeof(th));
            Settings_Set(&th);
        }
        break;

    case CMD_GET_THRESHOLDS:
        {
            Thresholds th = *Settings_Get();
            app_data_lock();
            th.auto_en = (g_app_data.manual == 0U) ? 1U : 0U;
            app_data_unlock();
            (void)RemoteLink_SendCommand(CMD_TH_REPLY, (const uint8_t *)&th, (uint8_t)sizeof(th));
        }
        break;

    case CMD_AUTO_EN:
        if (cmd->length >= 1U)
        {
            uint8_t en = (cmd->payload[0] != 0U) ? 1U : 0U;
            app_data_lock();
            g_app_data.manual = (en != 0U) ? 0U : 1U;   /* 1=自动 -> manual=0 */
            app_data_unlock();
            Settings_Get()->auto_en = en;
        }
        break;

    case CMD_FAN_SET:
        if (cmd->length >= 2U)
        {
            uint16_t duty = (uint16_t)(cmd->payload[0] | ((uint16_t)cmd->payload[1] << 8));
            if (duty > 19999U) duty = 19999U;
            app_data_lock();
            g_app_data.fan_duty = duty;
            g_app_data.manual   = 1U;
            app_data_unlock();
        }
        break;

    case CMD_SERVO_SET:
        if (cmd->length >= 2U)
        {
            uint16_t us = (uint16_t)(cmd->payload[0] | ((uint16_t)cmd->payload[1] << 8));
            if (us < 500U)  us = 500U;
            if (us > 2500U) us = 2500U;
            app_data_lock();
            g_app_data.servo_pulse = us;
            g_app_data.manual      = 1U;
            app_data_unlock();
        }
        break;

    case CMD_HEARTBEAT:
        /* 心跳只喂狗，不回复（避免两条心跳互相触发） */
        return;

    default:
        return;
    }

    /* 执行完立刻回一帧状态，界面/App 能马上看到结果 */
    Remote_SendStatus();
}

/* ---------------- 任务 ---------------- */
static void RemoteRecvTask(void *argument)
{
    (void)argument;

    /* 句柄由 remote_link 自己管理（USART2 / PD5,PD6） */
    RemoteLink_Init(NULL, xTaskGetCurrentTaskHandle());

    for (;;)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        UART_Command cmd;
        while (RemoteLink_PopCommand(&cmd) == 0)
        {
            Heartbeat_Feed();                       /* 收到任何命令都算在线 */
            (void)xQueueSend(s_cmd_queue, &cmd, 0U);
        }
    }
}

static void RemoteCmdTask(void *argument)
{
    (void)argument;

    for (;;)
    {
        UART_Command cmd;
        if (xQueueReceive(s_cmd_queue, &cmd, portMAX_DELAY) == pdPASS)
        {
            remote_execute(&cmd);
        }
    }
}

static void RemoteHeartbeatTask(void *argument)
{
    (void)argument;

    for (;;)
    {
        Heartbeat_Task();
        osDelay(500U);
    }
}

/* ---------------- 启动 ---------------- */
void Remote_Start(void)
{
    Settings_Init();
    Heartbeat_Init();

    s_cmd_queue = xQueueCreate(10U, sizeof(UART_Command));

    static const osThreadAttr_t recv_attr = {
        .name       = "remoteRecv",
        .stack_size = 256U * 4U,
        .priority   = (osPriority_t)osPriorityHigh,
    };
    static const osThreadAttr_t cmd_attr = {
        .name       = "remoteCmd",
        .stack_size = 256U * 4U,
        .priority   = (osPriority_t)osPriorityAboveNormal,
    };
    static const osThreadAttr_t hb_attr = {
        .name       = "remoteHb",
        .stack_size = 128U * 4U,
        .priority   = (osPriority_t)osPriorityLow,
    };

    (void)osThreadNew(RemoteRecvTask, NULL, &recv_attr);
    (void)osThreadNew(RemoteCmdTask, NULL, &cmd_attr);
    (void)osThreadNew(RemoteHeartbeatTask, NULL, &hb_attr);
}

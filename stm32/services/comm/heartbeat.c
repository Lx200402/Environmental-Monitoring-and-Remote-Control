/**
 * @file heartbeat.c
 * 心跳实现：定时发 0x10，超时判离线，状态变化时写进 app_data 供界面显示。
 */
#include "heartbeat.h"
#include "remote_link.h"
#include "frame_codec.h"
#include "app_data.h"
#include "stm32f4xx_hal.h"

static eLinkState s_state     = LINK_OFFLINE;
static uint32_t   s_last_recv = 0U;
static uint32_t   s_last_send = 0U;

static void hb_set(eLinkState st)
{
    if (st != s_state)
    {
        s_state = st;
        app_data_lock();
        g_app_data.link_online = (st == LINK_ONLINE) ? 1U : 0U;
        app_data_unlock();
    }
}

void Heartbeat_Init(void)
{
    s_state     = LINK_PENDING;
    s_last_recv = HAL_GetTick();
    s_last_send = 0U;
}

eLinkState Heartbeat_GetState(void)
{
    return s_state;
}

uint8_t Heartbeat_IsOnline(void)
{
    return (s_state == LINK_ONLINE) ? 1U : 0U;
}

void Heartbeat_Feed(void)
{
    s_last_recv = HAL_GetTick();
    hb_set(LINK_ONLINE);
}

void Heartbeat_Task(void)
{
    uint32_t now = HAL_GetTick();

    /* 超时判离线（PENDING 也参与，上电后没人应答就算离线） */
    if ((s_state != LINK_OFFLINE) &&
        ((uint32_t)(now - s_last_recv) >= HEARTBEAT_TIMEOUT_MS))
    {
        hb_set(LINK_OFFLINE);
    }

    /* 定时发心跳；在线状态下先降为 PENDING，等对方任意一帧再回 ONLINE */
    if ((uint32_t)(now - s_last_send) >= HEARTBEAT_INTERVAL_MS)
    {
        s_last_send = now;
        (void)RemoteLink_SendCommand(CMD_HEARTBEAT, NULL, 0U);

        if (s_state == LINK_ONLINE)
        {
            hb_set(LINK_PENDING);
        }
    }
}

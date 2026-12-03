#include "key.h"
#include "main.h"

#define KEY_POLL_MS      20U   /* 采样周期 */
#define KEY_DEBOUNCE_MS  30U   /* 电平稳定多久才认账 */
#define KEY_LONG_MS      800U  /* 长按阈值 */

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;
    uint8_t idle;         /* 空闲电平，初始化时采样（0/1） */
    uint8_t last_raw;     /* 上一次原始采样 */
    uint8_t stable;       /* 去抖后的稳定电平 */
    uint32_t change_tick; /* 原始电平最近一次变化时刻 */
    uint32_t press_tick;  /* 按下时刻 */
    uint8_t long_sent;    /* 长按事件已上报，避免重复 */
} key_dev_t;

static key_dev_t s_keys[2];

static uint8_t key_read(const key_dev_t *k)
{
    return (HAL_GPIO_ReadPin(k->port, k->pin) == GPIO_PIN_SET) ? 1U : 0U;
}

void key_init(void)
{
    uint32_t now = HAL_GetTick();

    s_keys[0].port = KEY1_GPIO_Port;
    s_keys[0].pin = KEY1_Pin;
    s_keys[1].port = KEY2_GPIO_Port;
    s_keys[1].pin = KEY2_Pin;

    for (uint8_t i = 0; i < 2U; i++)
    {
        uint8_t level = key_read(&s_keys[i]);
        s_keys[i].idle = level;
        s_keys[i].last_raw = level;
        s_keys[i].stable = level;
        s_keys[i].change_tick = now;
        s_keys[i].press_tick = now;
        s_keys[i].long_sent = 0U;
    }
}

key_event_t key_poll(void)
{
    static uint32_t last_poll = 0U;
    uint32_t now = HAL_GetTick();
    key_event_t ev = KEY_EV_NONE;

    if ((now - last_poll) < KEY_POLL_MS)
    {
        return KEY_EV_NONE;
    }
    last_poll = now;

    for (uint8_t i = 0; i < 2U; i++)
    {
        key_dev_t *k = &s_keys[i];
        uint8_t raw = key_read(k);

        /* 原始电平变化，重新计时去抖 */
        if (raw != k->last_raw)
        {
            k->last_raw = raw;
            k->change_tick = now;
        }

        /* 稳定超过去抖时间才更新状态 */
        if ((raw != k->stable) && ((now - k->change_tick) >= KEY_DEBOUNCE_MS))
        {
            k->stable = raw;

            if (raw != k->idle) /* 按下 */
            {
                k->press_tick = now;
                k->long_sent = 0U;
            }
            else /* 松开 */
            {
                if ((k->long_sent == 0U) && ((now - k->press_tick) < KEY_LONG_MS))
                {
                    if (ev == KEY_EV_NONE)
                    {
                        ev = (i == 0U) ? KEY1_SHORT : KEY2_SHORT;
                    }
                }
                k->long_sent = 0U;
            }
        }

        /* 按住达到阈值，立即上报长按（不等松手） */
        if ((k->stable != k->idle) && (k->long_sent == 0U) &&
            ((now - k->press_tick) >= KEY_LONG_MS))
        {
            k->long_sent = 1U;
            if (ev == KEY_EV_NONE)
            {
                ev = (i == 0U) ? KEY1_LONG : KEY2_LONG;
            }
        }
    }

    return ev;
}

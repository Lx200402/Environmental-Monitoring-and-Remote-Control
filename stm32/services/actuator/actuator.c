#include "actuator.h"

/* 继电器状态记录（1 = 吸合） */
static uint8_t s_relay_state = 0;

/* ---- 内部：按极性翻译电平 ---- */
static inline GPIO_PinState Buz_Level(uint8_t on)
{
#if BUZZER_ACTIVE_HIGH
    return on ? GPIO_PIN_SET : GPIO_PIN_RESET;
#else
    return on ? GPIO_PIN_RESET : GPIO_PIN_SET;
#endif
}

static inline GPIO_PinState Relay_Level(uint8_t on)
{
#if RELAY_ACTIVE_HIGH
    return on ? GPIO_PIN_SET : GPIO_PIN_RESET;
#else
    return on ? GPIO_PIN_RESET : GPIO_PIN_SET;
#endif
}

void Actuator_Init(void)
{
    /* 上电默认：蜂鸣器不响、继电器断开 */
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, Buz_Level(0));
    HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin,  Relay_Level(0));
    s_relay_state = 0;
}

void Buzzer_On(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, Buz_Level(1));
}

void Buzzer_Off(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, Buz_Level(0));
}

void Buzzer_Beep(uint8_t times, uint32_t interval_ms)
{
    for (uint8_t i = 0; i < times; i++)
    {
        Buzzer_On();
        HAL_Delay(interval_ms);
        Buzzer_Off();
        HAL_Delay(interval_ms);
    }
}

void Relay_On(void)
{
    HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, Relay_Level(1));
    s_relay_state = 1;
}

void Relay_Off(void)
{
    HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, Relay_Level(0));
    s_relay_state = 0;
}

void Relay_Toggle(void)
{
    if (s_relay_state) Relay_Off();
    else               Relay_On();
}

uint8_t Relay_GetState(void)
{
    return s_relay_state;
}

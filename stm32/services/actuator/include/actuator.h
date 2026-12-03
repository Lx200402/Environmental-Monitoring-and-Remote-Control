#ifndef __ACTUATOR_H
#define __ACTUATOR_H

#include "main.h"

/* ================================================================
 * 执行器服务：蜂鸣器 (PC6) + 继电器 (PF8)
 * ================================================================
 * 极性说明（如现象相反只需改这里）：
 *   BUZZER_ACTIVE_HIGH = 1  -> 输出高电平蜂鸣器响（NPN/驱动管常用）
 *   BUZZER_ACTIVE_HIGH = 0  -> 输出低电平蜂鸣器响（PNP/直驱常用）
 *   RELAY_ACTIVE_HIGH  = 1  -> 输出高电平继电器吸合
 *   RELAY_ACTIVE_HIGH  = 0  -> 输出低电平继电器吸合（很多继电器模块是低触发）
 * ================================================================ */
#define BUZZER_ACTIVE_HIGH   0
#define RELAY_ACTIVE_HIGH    1

/* 初始化：按极性把蜂鸣器置为不响、继电器置为断开 */
void Actuator_Init(void);

/* 蜂鸣器 */
void Buzzer_On(void);
void Buzzer_Off(void);
/* 阻塞式蜂鸣：times 次，每次响 interval_ms 毫秒、停 interval_ms 毫秒 */
void Buzzer_Beep(uint8_t times, uint32_t interval_ms);

/* 继电器 */
void Relay_On(void);
void Relay_Off(void);
void Relay_Toggle(void);
/* 查询当前状态：1 = 吸合，0 = 断开 */
uint8_t Relay_GetState(void);

#endif /* __ACTUATOR_H */

#ifndef __KEY_H
#define __KEY_H

#include <stdint.h>

/* 板载两个用户按键：KEY1=PA0, KEY2=PC13
   空闲电平在 key_init 时采样，因此高低有效都能用 */
typedef enum
{
    KEY_EV_NONE = 0,
    KEY1_SHORT,
    KEY1_LONG,
    KEY2_SHORT,
    KEY2_LONG
} key_event_t;

void key_init(void);

/* 周期调用（建议 20ms），内部自带去抖与 800ms 长按判定 */
key_event_t key_poll(void);

#endif /* __KEY_H */

/**
 * @file lv_port_disp.h
 * LVGL 显示驱动端口：单缓冲，直接渲染到 LTDC 帧缓冲
 */
#ifndef LV_PORT_DISP_H
#define LV_PORT_DISP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void lv_port_disp_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LV_PORT_DISP_H */

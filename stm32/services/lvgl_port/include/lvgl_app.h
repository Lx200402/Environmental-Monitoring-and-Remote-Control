/**
 * @file lvgl_app.h
 * LVGL 数据桌面：初始化 + UI 构建。在 LVGL 任务中调用。
 */
#ifndef LVGL_APP_H
#define LVGL_APP_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化 LVGL 内核、显示驱动并构建数据桌面 UI（一次性调用） */
void lvgl_app_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LVGL_APP_H */

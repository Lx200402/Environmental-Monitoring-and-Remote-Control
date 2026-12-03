/**
 * @file settings.h
 * 运行时可改的阈值（默认值来自 app_config.h，远程可用 0x03 命令改）
 */
#ifndef SETTINGS_H
#define SETTINGS_H

#include "frame_codec.h"

void Settings_Init(void);
Thresholds *Settings_Get(void);
void Settings_Set(const Thresholds *t);

#endif /* SETTINGS_H */

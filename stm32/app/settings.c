/**
 * @file settings.c
 * 阈值设置：仅保存在 RAM 中。
 *
 * 说明：本板 I2C EEPROM 扫描不到，阈值掉电后丢失，
 *       下次上电回到 app_config.h 中定义的默认值。
 */
#include "settings.h"
#include "app_config.h"

#include <stddef.h>
#include <string.h>

static Thresholds s_th;

void Settings_Init(void)
{
    s_th.temp_high = (float)TH_TEMP_HIGH_X10 / 10.0f;
    s_th.temp_low  = (float)TH_TEMP_LOW_X10 / 10.0f;
    s_th.humi_high = (float)TH_HUMI_HIGH_X10 / 10.0f;
    s_th.humi_low  = (float)TH_HUMI_LOW_X10 / 10.0f;
    s_th.light_low = (float)TH_LIGHT_LOW_PCT;
    s_th.auto_en   = 1U;
    memset(s_th.reserved, 0, sizeof(s_th.reserved));
}

Thresholds *Settings_Get(void)
{
    return &s_th;
}

void Settings_Set(const Thresholds *t)
{
    if (t == NULL)
    {
        return;
    }

    s_th = *t;
}

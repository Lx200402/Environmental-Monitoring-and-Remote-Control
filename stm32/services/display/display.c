#include "display.h"
#include "ltdc.h"
#include "font_ascii.h"
#include <stdio.h>
#include <string.h>

extern LTDC_HandleTypeDef hltdc;

/* 帧缓冲指针（指向 SDRAM） */
static uint16_t *s_framebuf = (uint16_t *)LCD_FRAME_BUF;

/* ---------------- UI 布局参数 ---------------- */
#define UI_ROW_X        12
#define UI_LABEL_X      32
#define UI_VALUE_X      340
#define UI_ROW_Y0       58
#define UI_ROW_PITCH    56
#define UI_ROW_COUNT    7

static const char *const ui_labels[UI_ROW_COUNT] = {
    "TEMP", "HUMI", "BATTERY", "LIGHT", "RELAY", "SERVO", "FAN"
};

static const uint16_t ui_colors[UI_ROW_COUNT] = {
    COLOR_RED, COLOR_CYAN, COLOR_GREEN, COLOR_AMBER, COLOR_GREEN, COLOR_BLUE, COLOR_AMBER
};

void Display_Init(void)
{
    LTDC_LayerCfgTypeDef layer = {0};

    /* Layer0 配置：RGB565，全屏 800x480，帧缓冲在 SDRAM */
    layer.WindowX0 = 0;
    layer.WindowX1 = LCD_WIDTH;
    layer.WindowY0 = 0;
    layer.WindowY1 = LCD_HEIGHT;
    layer.PixelFormat       = LTDC_PIXEL_FORMAT_RGB565;
    layer.Alpha             = 255;
    layer.Alpha0            = 0;
    layer.BlendingFactor1   = LTDC_BLENDING_FACTOR1_PAxCA;
    layer.BlendingFactor2   = LTDC_BLENDING_FACTOR2_PAxCA;
    layer.FBStartAdress     = LCD_FRAME_BUF;
    layer.ImageWidth        = LCD_WIDTH;
    layer.ImageHeight       = LCD_HEIGHT;
    layer.Backcolor.Blue    = 0;
    layer.Backcolor.Green   = 0;
    layer.Backcolor.Red     = 0;

    if (HAL_LTDC_ConfigLayer(&hltdc, &layer, 0) != HAL_OK)
    {
        printf("[LCD] Layer0 config FAIL\r\n");
        return;
    }

    /* 立即重载 LTDC 配置 */
    HAL_LTDC_Reload(&hltdc, LTDC_RELOAD_IMMEDIATE);
}

void Display_Fill(uint16_t color)
{
    uint32_t total = (uint32_t)LCD_WIDTH * LCD_HEIGHT;
    for (uint32_t i = 0; i < total; i++)
    {
        s_framebuf[i] = color;
    }
}

void Display_ColorBars(void)
{
    static const uint16_t bars[8] = {
        COLOR_WHITE, COLOR_YELLOW, COLOR_CYAN, COLOR_GREEN,
        COLOR_MAGENTA, COLOR_RED, COLOR_BLUE, COLOR_BLACK
    };

    uint16_t bar_w = LCD_WIDTH / 8;

    for (uint16_t y = 0; y < LCD_HEIGHT; y++)
    {
        for (uint16_t x = 0; x < LCD_WIDTH; x++)
        {
            uint8_t bar_idx = x / bar_w;
            if (bar_idx >= 8) bar_idx = 7;
            s_framebuf[y * LCD_WIDTH + x] = bars[bar_idx];
        }
    }
}

/* ---------------- 基本绘图 ---------------- */

void Display_DrawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) return;
    s_framebuf[(uint32_t)y * LCD_WIDTH + x] = color;
}

void Display_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) return;
    if ((uint32_t)x + w > LCD_WIDTH)  w = (uint16_t)(LCD_WIDTH - x);
    if ((uint32_t)y + h > LCD_HEIGHT) h = (uint16_t)(LCD_HEIGHT - y);

    for (uint16_t row = 0; row < h; row++)
    {
        uint16_t *p = &s_framebuf[(uint32_t)(y + row) * LCD_WIDTH + x];
        for (uint16_t col = 0; col < w; col++)
        {
            p[col] = color;
        }
    }
}

void Display_DrawChar(uint16_t x, uint16_t y, char ch, uint8_t size,
                      uint16_t fc, uint16_t bc)
{
    if (ch < ' ' || ch > '~') return;

    const uint8_t *bmp;
    uint8_t bytes_per_col;

    if (size == 16)
    {
        bmp = font16[(uint8_t)ch - ' '];
        bytes_per_col = 2;
    }
    else if (size == 24)
    {
        bmp = font24[(uint8_t)ch - ' '];
        bytes_per_col = 3;
    }
    else
    {
        return;
    }

    uint16_t width = (uint16_t)(size / 2);

    for (uint16_t col = 0; col < width; col++)
    {
        for (uint16_t row = 0; row < size; row++)
        {
            uint8_t byte = bmp[col * bytes_per_col + (row >> 3)];
            uint16_t color = (byte & (0x80u >> (row & 7u))) ? fc : bc;
            Display_DrawPixel((uint16_t)(x + col), (uint16_t)(y + row), color);
        }
    }
}

void Display_DrawString(uint16_t x, uint16_t y, const char *str, uint8_t size,
                        uint16_t fc, uint16_t bc)
{
    uint16_t step = (uint16_t)(size / 2);

    while (*str)
    {
        Display_DrawChar(x, y, *str, size, fc, bc);
        x += step;
        str++;
    }
}

/* ---------------- 数据界面 ---------------- */

void Display_UI_Init(void)
{
    /* 背景 */
    Display_Fill(UI_BG);

    /* 顶部标题栏 */
    Display_FillRect(0, 0, LCD_WIDTH, 44, UI_HEADER_BG);
    Display_DrawString(16, 10, "ENV MONITOR SYSTEM", 24, UI_TEXT, UI_HEADER_BG);

    /* 各数据行：底色块 + 左侧色条 + 标签 */
    for (uint8_t i = 0; i < UI_ROW_COUNT; i++)
    {
        uint16_t y = (uint16_t)(UI_ROW_Y0 + i * UI_ROW_PITCH);

        Display_FillRect(UI_ROW_X, y, LCD_WIDTH - 2 * UI_ROW_X, 48, UI_ROW_BG);
        Display_FillRect(UI_ROW_X, y, 6, 48, ui_colors[i]);
        Display_DrawString(UI_LABEL_X, (uint16_t)(y + 12), ui_labels[i], 24,
                           UI_LABEL, UI_ROW_BG);
        Display_DrawString(UI_VALUE_X, (uint16_t)(y + 12), "--", 24,
                           ui_colors[i], UI_ROW_BG);
    }

    /* 底部提示 */
    Display_DrawString(16, 452, "DATA: SENSOR TASK -> SHARED MEMORY", 16,
                       UI_LABEL, UI_BG);
}

void Display_UI_Update(const app_data_t *d)
{
    char buf[32];

    /* 温度 */
    if (d->dht11_ok)
        snprintf(buf, sizeof(buf), "%u.%u C", d->temp_int, d->temp_dec);
    else
        snprintf(buf, sizeof(buf), "--");
    Display_FillRect(UI_VALUE_X, UI_ROW_Y0 + 12, 340, 24, UI_ROW_BG);
    Display_DrawString(UI_VALUE_X, UI_ROW_Y0 + 12, buf, 24, ui_colors[0], UI_ROW_BG);

    /* 湿度 */
    if (d->dht11_ok)
        snprintf(buf, sizeof(buf), "%u.%u %%", d->humi_int, d->humi_dec);
    else
        snprintf(buf, sizeof(buf), "--");
    Display_FillRect(UI_VALUE_X, UI_ROW_Y0 + UI_ROW_PITCH + 12, 340, 24, UI_ROW_BG);
    Display_DrawString(UI_VALUE_X, UI_ROW_Y0 + UI_ROW_PITCH + 12, buf, 24,
                       ui_colors[1], UI_ROW_BG);

    /* 电池电压 */
    snprintf(buf, sizeof(buf), "%lu.%02lu V",
             (unsigned long)(d->bat_mv / 1000),
             (unsigned long)((d->bat_mv % 1000) / 10));
    Display_FillRect(UI_VALUE_X, UI_ROW_Y0 + 2 * UI_ROW_PITCH + 12, 340, 24, UI_ROW_BG);
    Display_DrawString(UI_VALUE_X, UI_ROW_Y0 + 2 * UI_ROW_PITCH + 12, buf, 24,
                       ui_colors[2], UI_ROW_BG);

    /* 光照 */
    snprintf(buf, sizeof(buf), "%lu mV", (unsigned long)d->light_mv);
    Display_FillRect(UI_VALUE_X, UI_ROW_Y0 + 3 * UI_ROW_PITCH + 12, 340, 24, UI_ROW_BG);
    Display_DrawString(UI_VALUE_X, UI_ROW_Y0 + 3 * UI_ROW_PITCH + 12, buf, 24,
                       ui_colors[3], UI_ROW_BG);

    /* 继电器 */
    snprintf(buf, sizeof(buf), "%s", d->relay_on ? "ON" : "OFF");
    Display_FillRect(UI_VALUE_X, UI_ROW_Y0 + 4 * UI_ROW_PITCH + 12, 340, 24, UI_ROW_BG);
    Display_DrawString(UI_VALUE_X, UI_ROW_Y0 + 4 * UI_ROW_PITCH + 12, buf, 24,
                       d->relay_on ? COLOR_GREEN : COLOR_GREY, UI_ROW_BG);

    /* 舵机角度 (脉宽 500~2500 -> 0~180) */
    uint16_t angle = 0;
    if (d->servo_pulse >= 500)
        angle = (uint16_t)(((uint32_t)(d->servo_pulse - 500) * 180) / 2000);
    snprintf(buf, sizeof(buf), "%u deg", angle);
    Display_FillRect(UI_VALUE_X, UI_ROW_Y0 + 5 * UI_ROW_PITCH + 12, 340, 24, UI_ROW_BG);
    Display_DrawString(UI_VALUE_X, UI_ROW_Y0 + 5 * UI_ROW_PITCH + 12, buf, 24,
                       ui_colors[5], UI_ROW_BG);

    /* 风扇占空比 */
    uint16_t fan_pct = (uint16_t)(((uint32_t)d->fan_duty * 100) / 19999);
    snprintf(buf, sizeof(buf), "%u %%", fan_pct);
    Display_FillRect(UI_VALUE_X, UI_ROW_Y0 + 6 * UI_ROW_PITCH + 12, 340, 24, UI_ROW_BG);
    Display_DrawString(UI_VALUE_X, UI_ROW_Y0 + 6 * UI_ROW_PITCH + 12, buf, 24,
                       ui_colors[6], UI_ROW_BG);
}

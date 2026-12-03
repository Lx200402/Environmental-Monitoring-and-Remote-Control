#ifndef __DISPLAY_H
#define __DISPLAY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "app_data.h"

/* 5 寸屏参数 (800x480) */
#define LCD_WIDTH       800
#define LCD_HEIGHT      480

/* 帧缓冲放在 SDRAM Bank2 起始地址（RGB565 = 2 字节/像素，共 800*480*2 = 768000 字节） */
#define LCD_FRAME_BUF   ((uint32_t)0xD0000000)

/* RGB565 颜色定义 */
#define COLOR_RED       0xF800
#define COLOR_GREEN     0x07E0
#define COLOR_BLUE      0x001F
#define COLOR_WHITE     0xFFFF
#define COLOR_BLACK     0x0000
#define COLOR_YELLOW    0xFFE0
#define COLOR_CYAN      0x07FF
#define COLOR_MAGENTA   0xF81F
#define COLOR_GREY      0x8C94
#define COLOR_AMBER     0xFD20

/* UI 配色 */
#define UI_BG           0x10A3   /* #101418 深底 */
#define UI_HEADER_BG    0x0862   /* #0B0F14 顶栏 */
#define UI_ROW_BG       0x1926   /* #1E2530 行底 */
#define UI_TEXT         0xE75E   /* #E6EAF2 主文字 */
#define UI_LABEL        0x8C94   /* #8A93A6 次文字 */
#define UI_LINE         0x2124   /* 分隔线 */

/**
 * @brief  重新配置 LTDC Layer0（RGB565，帧缓冲在 SDRAM）
 * @note   必须在 MX_LTDC_Init() 与 SDRAM 初始化之后调用
 */
void Display_Init(void);

/**
 * @brief  全屏填充指定颜色（RGB565）
 */
void Display_Fill(uint16_t color);

/**
 * @brief  画 8 条竖彩色测试条（验证 RGB 接线顺序）
 */
void Display_ColorBars(void);

/* ---------- 基本绘图 ---------- */
void Display_DrawPixel(uint16_t x, uint16_t y, uint16_t color);
void Display_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/**
 * @brief  绘制单个 ASCII 字符
 * @param  size 字库字号：16(8x16) 或 24(12x24)
 */
void Display_DrawChar(uint16_t x, uint16_t y, char ch, uint8_t size,
                      uint16_t fc, uint16_t bc);

/**
 * @brief  绘制 ASCII 字符串
 */
void Display_DrawString(uint16_t x, uint16_t y, const char *str, uint8_t size,
                        uint16_t fc, uint16_t bc);

/* ---------- 数据界面 ---------- */
void Display_UI_Init(void);
void Display_UI_Update(const app_data_t *d);

#ifdef __cplusplus
}
#endif

#endif /* __DISPLAY_H */

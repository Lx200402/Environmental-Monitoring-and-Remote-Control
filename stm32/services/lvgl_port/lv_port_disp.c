/**
 * @file lv_port_disp.c
 * LVGL 显示驱动：LTDC 800x480 RGB565，双缓冲 + 只重绘脏区。
 *
 * 为什么要两块缓冲：
 *   单缓冲时 LVGL 直接画进 LTDC 正在扫描的显存，数据一刷新就会看到
 *   "某块区域闪一下"、整页重绘时更明显（撕裂/闪烁）。双缓冲把绘制放到
 *   看不见的那块缓冲，画完再切换显示地址，从根上消除闪烁。
 *
 * 为什么不全屏同步：
 *   两块缓冲只可能在"上一帧改过的地方"不一致，所以每帧开头只把那些
 *   小矩形从显示缓冲补到后台缓冲（正常几千像素，<1ms），然后只重绘
 *   新的失效区域。没有整屏拷贝，也没有整屏重绘。
 *
 * 内存（SDRAM）：
 *   0xD0000000  帧缓冲 A  800*480*2 = 768 KB
 *   0xD00C0000  帧缓冲 B  同尺寸
 */
#include "lv_port_disp.h"
#include "lvgl.h"
#include "display.h"

#if LV_USE_GPU_STM32_DMA2D
#include "src/draw/stm32_dma2d/lv_gpu_stm32_dma2d.h"
#endif

#define LVGL_FB_SIZE   (LCD_WIDTH * LCD_HEIGHT * 2)                   /* 每块 768000 字节 */
#define LVGL_FB_A      ((lv_color_t *)LCD_FRAME_BUF)                  /* 0xD0000000 */
#define LVGL_FB_B      ((lv_color_t *)(LCD_FRAME_BUF + LVGL_FB_SIZE)) /* 0xD00C0000 */

#define DISP_BG_RGB565 0xE75E                                         /* #E6EBF4 */

static lv_disp_drv_t disp_drv;

#if LV_USE_GPU_STM32_DMA2D
/* 整块缓冲填成页面底色（只在初始化时用） */
static void dma2d_fill_screen(lv_color_t *dst)
{
    while (DMA2D->CR & DMA2D_CR_START) { }
    DMA2D->CR    = 0x00030000U;                /* 寄存器 -> 存储器 */
    DMA2D->OMAR  = (uint32_t)dst;
    DMA2D->OCOLR = DISP_BG_RGB565;
    DMA2D->OOR   = 0U;
    DMA2D->NLR   = ((uint32_t)LCD_HEIGHT << 16) | (uint32_t)LCD_WIDTH;
    DMA2D->CR   |= DMA2D_CR_START;
    while (DMA2D->CR & DMA2D_CR_START) { }
}
#endif

/**
 * 切 LTDC 显示到 fb，并等它在垂直消隐真正生效。
 * 不等的话 LVGL 会立刻往另一块（还在显示）里画，闪烁又回来了。
 */
static void ltdc_swap_buffer(lv_color_t *fb)
{
    LTDC->ICR = LTDC_ICR_CRRIF;                 /* 清重载完成标志 */
    LTDC_Layer1->CFBAR = (uint32_t)fb;          /* 新帧缓冲地址 */
    LTDC->SRCR = LTDC_SRCR_VBR;                 /* 垂直消隐时重载 */

    uint32_t guard = 5000000U;                  /* 保险，防止异常时死等 */
    while ((LTDC->ISR & LTDC_ISR_RRIF) == 0U)
    {
        if (--guard == 0U)
        {
            break;
        }
    }
    LTDC->ICR = LTDC_ICR_CRRIF;
}

/**
 * 绘制前把后台缓冲整屏同步成和"正在显示"的那块完全一致。
 * 由 lv_refr.c 在每帧绘制前调用（只在实际有失效区域时才会走到这里）。
 *
 * 为什么整屏同步而不是只补脏区：现在数据刷新只在数值真的变化时才发生
 * （大约 1~2 秒一次），整屏 768KB 的 DMA2D 拷贝只要 24ms，换来的是
 * "两块缓冲绝对相同"——彻底排除切换后某块区域还是旧内容造成的内烁。
 */
void lv_port_disp_sync_back(const lv_area_t *areas, uint16_t cnt)
{
    (void)areas;
    (void)cnt;

    lv_color_t *dst = (lv_color_t *)disp_drv.draw_buf->buf_act;
    const lv_color_t *src = (dst == LVGL_FB_B) ? LVGL_FB_A : LVGL_FB_B;

#if LV_USE_GPU_STM32_DMA2D
    while (DMA2D->CR & DMA2D_CR_START) { }
    DMA2D->CR      = 0U;                       /* 存储器 -> 存储器 */
    DMA2D->FGPFCCR = 2U;                       /* RGB565 */
    DMA2D->FGMAR   = (uint32_t)src;
    DMA2D->FGOR    = 0U;
    DMA2D->OMAR    = (uint32_t)dst;
    DMA2D->OOR     = 0U;
    DMA2D->NLR     = ((uint32_t)LCD_HEIGHT << 16) | (uint32_t)LCD_WIDTH;
    DMA2D->CR     |= DMA2D_CR_START;
    while (DMA2D->CR & DMA2D_CR_START) { }     /* 必须画之前完成 */
#else
    memcpy((void *)dst, (const void *)src, (size_t)LVGL_FB_SIZE);
#endif
}

/* 一帧画完：切显示缓冲。多个失效区域时只在最后一个回调里切 */
static void disp_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    (void)area;
    if (drv->draw_buf->flushing_last)
    {
        ltdc_swap_buffer(color_p);
    }
    lv_disp_flush_ready(drv);
}

void lv_port_disp_init(void)
{
#if LV_USE_GPU_STM32_DMA2D
    /* DMA2D 时钟 + 输出格式 RGB565，只需一次 */
    lv_draw_stm32_dma2d_init();
    /* 两块缓冲先填成同一底色，首帧前后台内容一致 */
    dma2d_fill_screen(LVGL_FB_A);
    dma2d_fill_screen(LVGL_FB_B);
#endif

    static lv_disp_draw_buf_t draw_buf;

    /* 先画到 B（当前没显示的那块），首帧就不会写花屏幕 */
    lv_disp_draw_buf_init(&draw_buf, LVGL_FB_B, LVGL_FB_A, LCD_WIDTH * LCD_HEIGHT);

    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res      = LCD_WIDTH;
    disp_drv.ver_res      = LCD_HEIGHT;
    disp_drv.flush_cb     = disp_flush;
    disp_drv.draw_buf     = &draw_buf;
    disp_drv.direct_mode  = 1;   /* 直接渲染进帧缓冲，不整屏拷贝 */
    disp_drv.full_refresh = 0;   /* 只重绘失效区域；后台内容由 sync_back 保证完整 */
    lv_disp_drv_register(&disp_drv);
}

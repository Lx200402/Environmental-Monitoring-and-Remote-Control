/**
 * @file lvgl_app.c
 * LVGL 数据桌面 UI：
 *   - 顶部标题栏 + 实时时钟
 *   - 4 张数据卡片（温度/湿度/电压/光照）
 *   - 3 张执行器卡片（继电器/舵机/风扇，含 LED 与进度条）
 *   - 底部温度历史曲线
 *   数据来源：g_app_data（传感器任务写入，本任务读取）
 */
#include "lvgl_app.h"
#include "lvgl.h"
#include "lv_port_disp.h"
#include "app_data.h"
#include "main.h"
#include <stdio.h>

/* ---------- UI 控件句柄 ---------- */
static struct
{
    lv_obj_t *temp_val;
    lv_obj_t *humi_val;
    lv_obj_t *bat_val;
    lv_obj_t *light_val;

    lv_obj_t *relay_val;
    lv_obj_t *relay_led;

    lv_obj_t *servo_val;
    lv_obj_t *servo_bar;

    lv_obj_t *fan_val;
    lv_obj_t *fan_bar;

    lv_obj_t *clock;
    lv_obj_t *chart;
    lv_chart_series_t *temp_ser;
} ui;

/* ---------- 通用：创建一张卡片面板 ---------- */
static lv_obj_t *create_card(lv_obj_t *parent, int x, int y, int w, int h,
                             const char *title)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x1E2530), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *t = lv_label_create(card);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_font(t, &lv_font_my_cn_16, 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0x8A93A6), 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 12, 8);

    return card;
}

/* 创建居中的大数值标签 */
static lv_obj_t *create_value(lv_obj_t *card, const char *init, lv_color_t color)
{
    lv_obj_t *v = lv_label_create(card);
    lv_label_set_text(v, init);
    lv_obj_set_style_text_font(v, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(v, color, 0);
    lv_obj_align(v, LV_ALIGN_CENTER, 0, 6);
    return v;
}

/* 创建卡片底部居中的单位标签 */
static lv_obj_t *create_unit(lv_obj_t *card, const char *txt)
{
    lv_obj_t *u = lv_label_create(card);
    lv_label_set_text(u, txt);
    lv_obj_set_style_text_font(u, &lv_font_my_cn_16, 0);
    lv_obj_set_style_text_color(u, lv_color_hex(0x8A93A6), 0);
    lv_obj_align(u, LV_ALIGN_BOTTOM_MID, 0, -8);
    return u;
}

/* ---------- 构建整个桌面 ---------- */
static void build_desktop(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x101418), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    /* ===== 顶部标题栏 ===== */
    lv_obj_t *header = lv_obj_create(scr);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_size(header, 800, 36);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x0B0F14), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, "环境检测与远程操纵系统");
    lv_obj_set_style_text_font(title, &lv_font_my_cn_16, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xE6EAF2), 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 14, 0);

    ui.clock = lv_label_create(header);
    lv_label_set_text(ui.clock, "00:00:00");
    lv_obj_set_style_text_font(ui.clock, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(ui.clock, lv_palette_main(LV_PALETTE_CYAN), 0);
    lv_obj_align(ui.clock, LV_ALIGN_RIGHT_MID, -14, 0);

    /* ===== 第一行：温湿度 / 电压 / 光照 (4 张, 各 190x130) ===== */
    const int row1_y = 46, row1_h = 130, card1_w = 190, gap = 10;
    int x = 10;

    lv_obj_t *c;
    c = create_card(scr, x, row1_y, card1_w, row1_h, "温度");
    ui.temp_val = create_value(c, "--", lv_palette_main(LV_PALETTE_RED));
    create_unit(c, "C");
    x += card1_w + gap;

    c = create_card(scr, x, row1_y, card1_w, row1_h, "湿度");
    ui.humi_val = create_value(c, "--", lv_palette_main(LV_PALETTE_BLUE));
    create_unit(c, "%");
    x += card1_w + gap;

    c = create_card(scr, x, row1_y, card1_w, row1_h, "电池电压");
    ui.bat_val = create_value(c, "--", lv_palette_main(LV_PALETTE_GREEN));
    create_unit(c, "V");
    x += card1_w + gap;

    c = create_card(scr, x, row1_y, card1_w, row1_h, "光照");
    ui.light_val = create_value(c, "--", lv_palette_main(LV_PALETTE_AMBER));
    create_unit(c, "mV");

    /* ===== 第二行：继电器 / 舵机 / 风扇 (3 张, 各 253x140) ===== */
    const int row2_y = 186, row2_h = 140, card2_w = 253;
    x = 10;

    /* 继电器 */
    c = create_card(scr, x, row2_y, card2_w, row2_h, "继电器");
    ui.relay_led = lv_led_create(c);
    lv_led_set_color(ui.relay_led, lv_palette_main(LV_PALETTE_GREY));
    lv_obj_set_size(ui.relay_led, 36, 36);
    lv_obj_align(ui.relay_led, LV_ALIGN_CENTER, -50, 0);
    lv_led_off(ui.relay_led);
    ui.relay_val = lv_label_create(c);
    lv_label_set_text(ui.relay_val, "OFF");
    lv_obj_set_style_text_font(ui.relay_val, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(ui.relay_val, lv_color_hex(0x8A93A6), 0);
    lv_obj_align(ui.relay_val, LV_ALIGN_CENTER, 20, 0);
    x += card2_w + gap;

    /* 舵机 */
    c = create_card(scr, x, row2_y, card2_w, row2_h, "舵机角度");
    ui.servo_val = create_value(c, "--", lv_palette_main(LV_PALETTE_CYAN));
    create_unit(c, "deg");
    ui.servo_bar = lv_bar_create(c);
    lv_obj_set_size(ui.servo_bar, card2_w - 40, 10);
    lv_obj_align(ui.servo_bar, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_bar_set_range(ui.servo_bar, 0, 180);
    lv_bar_set_value(ui.servo_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(ui.servo_bar, lv_color_hex(0x0B0F14), LV_PART_MAIN);
    x += card2_w + gap;

    /* 风扇 */
    c = create_card(scr, x, row2_y, card2_w, row2_h, "风扇转速");
    ui.fan_val = create_value(c, "--", lv_palette_main(LV_PALETTE_ORANGE));
    create_unit(c, "%");
    ui.fan_bar = lv_bar_create(c);
    lv_obj_set_size(ui.fan_bar, card2_w - 40, 10);
    lv_obj_align(ui.fan_bar, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_bar_set_range(ui.fan_bar, 0, 100);
    lv_bar_set_value(ui.fan_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(ui.fan_bar, lv_color_hex(0x0B0F14), LV_PART_MAIN);

    /* ===== 底部温度历史曲线 ===== */
    ui.chart = lv_chart_create(scr);
    lv_obj_set_pos(ui.chart, 10, 336);
    lv_obj_set_size(ui.chart, 780, 134);
    lv_obj_set_style_radius(ui.chart, 12, 0);
    lv_obj_set_style_bg_color(ui.chart, lv_color_hex(0x1E2530), 0);
    lv_obj_set_style_border_width(ui.chart, 0, 0);
    lv_chart_set_type(ui.chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(ui.chart, 60);
    lv_chart_set_range(ui.chart, LV_CHART_AXIS_PRIMARY_Y, 0, 50);
    lv_chart_set_div_line_count(ui.chart, 4, 6);
    ui.temp_ser = lv_chart_add_series(ui.chart, lv_palette_main(LV_PALETTE_RED),
                                      LV_CHART_AXIS_PRIMARY_Y);
}

/* ---------- 时钟刷新（1s） ---------- */
static void clock_timer_cb(lv_timer_t *t)
{
    (void)t;
    uint32_t s = HAL_GetTick() / 1000;
    char buf[16];
    snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu",
             (unsigned long)(s / 3600),
             (unsigned long)((s % 3600) / 60),
             (unsigned long)(s % 60));
    lv_label_set_text(ui.clock, buf);
}

/* ---------- 数据刷新（1s） ---------- */
static void data_timer_cb(lv_timer_t *t)
{
    (void)t;
    char buf[32];
    app_data_t d;

    app_data_lock();
    d = g_app_data;
    app_data_unlock();

    /* 温度 */
    if (d.dht11_ok)
        snprintf(buf, sizeof(buf), "%d.%d", d.temp_int, d.temp_dec);
    else
        snprintf(buf, sizeof(buf), "--");
    lv_label_set_text(ui.temp_val, buf);

    /* 湿度 */
    if (d.dht11_ok)
        snprintf(buf, sizeof(buf), "%d.%d", d.humi_int, d.humi_dec);
    else
        snprintf(buf, sizeof(buf), "--");
    lv_label_set_text(ui.humi_val, buf);

    /* 电压 */
    snprintf(buf, sizeof(buf), "%lu.%02lu",
             (unsigned long)(d.bat_mv / 1000),
             (unsigned long)((d.bat_mv % 1000) / 10));
    lv_label_set_text(ui.bat_val, buf);

    /* 光照 */
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)d.light_mv);
    lv_label_set_text(ui.light_val, buf);

    /* 继电器 */
    if (d.relay_on)
    {
        lv_label_set_text(ui.relay_val, "ON");
        lv_obj_set_style_text_color(ui.relay_val, lv_palette_main(LV_PALETTE_GREEN), 0);
        lv_led_set_color(ui.relay_led, lv_palette_main(LV_PALETTE_GREEN));
        lv_led_on(ui.relay_led);
    }
    else
    {
        lv_label_set_text(ui.relay_val, "OFF");
        lv_obj_set_style_text_color(ui.relay_val, lv_color_hex(0x8A93A6), 0);
        lv_led_set_color(ui.relay_led, lv_palette_main(LV_PALETTE_GREY));
        lv_led_off(ui.relay_led);
    }

    /* 舵机角度 (脉宽 500~2500 -> 0~180) */
    uint16_t angle = 0;
    if (d.servo_pulse >= 500)
        angle = (uint16_t)(((uint32_t)(d.servo_pulse - 500) * 180) / 2000);
    snprintf(buf, sizeof(buf), "%u", angle);
    lv_label_set_text(ui.servo_val, buf);
    lv_bar_set_value(ui.servo_bar, angle, LV_ANIM_ON);

    /* 风扇百分比 */
    uint16_t fan_pct = (uint16_t)(((uint32_t)d.fan_duty * 100) / 19999);
    snprintf(buf, sizeof(buf), "%u", fan_pct);
    lv_label_set_text(ui.fan_val, buf);
    lv_bar_set_value(ui.fan_bar, fan_pct, LV_ANIM_ON);

    /* 温度曲线 */
    if (d.dht11_ok)
    {
        lv_chart_set_next_value(ui.chart, ui.temp_ser, d.temp_int);
        lv_chart_refresh(ui.chart);
    }
}

/* ---------- 对外入口 ---------- */
void lvgl_app_init(void)
{
    printf("[LVGL] lv_init...\r\n");
    lv_init();
    printf("[LVGL] lv_port_disp_init...\r\n");
    lv_port_disp_init();
    printf("[LVGL] build_desktop...\r\n");
    build_desktop();
    printf("[LVGL] create timers...\r\n");
    lv_timer_create(clock_timer_cb, 1000, NULL);
    lv_timer_create(data_timer_cb, 1000, NULL);
    printf("[LVGL] all init steps done\r\n");
}

#include "custom.h"
#include "../ui.h"
#include "app_data.h"
#include "app_config.h"
#include "key.h"
#include "lv_port_disp.h"
#include <stdio.h>

/* ============================================================
   业务层：页面路由 + 按键导航 + 传感器数据绑定
   按键：KEY1 短按=下一个焦点，KEY2 短按=确认进入，KEY2 长按=返回
   ============================================================ */

#define PAGE_HOME 0U
#define PAGE_ENV  1U
#define PAGE_VOLT 2U
#define PAGE_ACT  3U
#define PAGE_LIGHT 4U

#define HIST_N 12U

/* ---------- 切页动画 ----------
   MOVE_*：新旧两屏同时在动，每帧要把两块 800x480 都重绘，软件渲染下很吃力；
   OVER_*：旧屏不动，只画“滑进来的新屏”，每帧绘制量约减半。
   把 UI_PAGE_ANIM_MS 设为 0 则完全不播动画（瞬时切换，只重绘一次，最快）。 */
#ifndef UI_PAGE_ANIM_MS
#define UI_PAGE_ANIM_MS   0
#endif
#ifndef UI_PAGE_ANIM_IN
#define UI_PAGE_ANIM_IN   (UI_PAGE_ANIM_MS ? LV_SCR_LOAD_ANIM_OVER_LEFT  : LV_SCR_LOAD_ANIM_NONE)
#endif
#ifndef UI_PAGE_ANIM_OUT
#define UI_PAGE_ANIM_OUT  (UI_PAGE_ANIM_MS ? LV_SCR_LOAD_ANIM_OVER_RIGHT : LV_SCR_LOAD_ANIM_NONE)
#endif

typedef enum
{
    ACT_NONE = 0,
    ACT_PAGE_ENV,
    ACT_PAGE_VOLT,
    ACT_PAGE_ACT,
    ACT_PAGE_LIGHT,
    ACT_BACK_HOME,
    ACT_RELAY,
    ACT_SERVO,
    ACT_FAN
} action_t;

typedef struct
{
    lv_obj_t *obj;
    action_t act;
} focus_item_t;

static lv_timer_t *s_key_timer = NULL;
static lv_timer_t *s_data_timer = NULL;

static uint8_t s_page = PAGE_HOME;
static uint8_t s_force_refresh = 1U;   /* 切页后强制刷一次，保证新页面不留旧值 */
static uint8_t s_light_unit_lx = 0U;   /* 0=初始化, 1=lx（板载）, 2=mV（外接模块） */
static uint8_t s_light_level   = 0xFF; /* 光照档位：0=低, 1=正常, 2=充足 */
static focus_item_t *s_items = NULL;
static uint8_t s_item_cnt = 0U;
static uint8_t s_focus = 0U;
static uint8_t s_home_focus = 0U; /* 返回主页时恢复的焦点 */

static focus_item_t s_home_items[5];
static focus_item_t s_env_items[1];
static focus_item_t s_volt_items[1];
static focus_item_t s_act_items[4];

/* ---------- 光照页（设计稿里没有，代码里单独建一页） ---------- */
static lv_obj_t       *s_light_root  = NULL;
static lv_obj_t       *s_light_value = NULL;
static lv_obj_t       *s_light_chart = NULL;
static lv_obj_t       *s_light_cap   = NULL;
static lv_chart_series_t *s_light_ser = NULL;
static uint32_t        s_light_hist[HIST_N];
static uint8_t         s_light_hist_pos = 0U;
static uint8_t         s_light_hist_cnt = 0U;

static int16_t s_temp_hist[HIST_N];
static int16_t s_humi_hist[HIST_N];
static int32_t s_volt_hist[HIST_N];
static uint8_t s_hist_pos = 0U;
static uint8_t s_hist_cnt = 0U;

/* ---------------- 焦点样式 ---------------- */
static void bg_solid(lv_obj_t *root, uint32_t hex)
{
    if (root == NULL)
    {
        return;
    }
    lv_obj_set_style_bg_color(root, lv_color_hex(hex), 0);
    lv_obj_set_style_bg_grad_color(root, lv_color_hex(hex), 0);
    /* 去掉设计稿的横向渐变：纯色填充比逐像素插值快，全屏重绘时差距明显 */
    lv_obj_set_style_bg_grad_dir(root, LV_GRAD_DIR_NONE, 0);
}

/* 换字体后行高变化时，把控件整体补一个垂直偏移，避免文字相对旁边的单位/标题上浮 */
static void nudge_y(lv_obj_t *obj, int32_t dy)
{
    if (obj != NULL)
    {
        lv_obj_set_y(obj, lv_obj_get_y(obj) + dy);
    }
}

static void focus_style_add(lv_obj_t *obj)
{
    if (obj == NULL)
    {
        return;
    }
    lv_obj_set_style_outline_width(obj, 3, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(obj, lv_color_hex(0xFFB300), LV_STATE_FOCUSED);
    lv_obj_set_style_outline_pad(obj, 3, LV_STATE_FOCUSED);
}

static void focus_clear_all(void)
{
    for (uint8_t i = 0U; i < s_item_cnt; i++)
    {
        if (s_items != NULL && s_items[i].obj != NULL)
        {
            lv_obj_clear_state(s_items[i].obj, LV_STATE_FOCUSED);
        }
    }
}

static void focus_set(uint8_t idx)
{
    if ((s_items == NULL) || (s_item_cnt == 0U))
    {
        return;
    }
    if (idx >= s_item_cnt)
    {
        idx = 0U;
    }
    for (uint8_t i = 0U; i < s_item_cnt; i++)
    {
        if (s_items[i].obj != NULL)
        {
            lv_obj_clear_state(s_items[i].obj, LV_STATE_FOCUSED);
        }
    }
    s_focus = idx;
    if (s_items[idx].obj != NULL)
    {
        lv_obj_add_state(s_items[idx].obj, LV_STATE_FOCUSED);
    }
}

/* ---------------- 执行器命令（进入手动模式） ---------------- */
static void act_toggle_relay(void)
{
    app_data_lock();
    g_app_data.manual = 1U;
    g_app_data.relay_on = g_app_data.relay_on ? 0U : 1U;
    app_data_unlock();
}

static void act_step_servo(void)
{
    app_data_lock();
    g_app_data.manual = 1U;
    uint16_t p = g_app_data.servo_pulse;
    if (p < 500U)
    {
        p = 500U;
    }
    p = (uint16_t)(p + 333U); /* 30° 一步（2000us 对应 180°） */
    if (p > 2500U)
    {
        p = 500U;
    }
    g_app_data.servo_pulse = p;
    app_data_unlock();
}

static void act_step_fan(void)
{
    app_data_lock();
    g_app_data.manual = 1U;

    /* 档位：0 -> 20% -> 40% -> 60% -> 80% -> 100% -> 0
       之前是 "+4000 后超过 19999 就归零"，导致 16000(80%) 再加一次
       直接回到 0，永远到不了 100%。改成先到顶再回绕。 */
    uint16_t d = g_app_data.fan_duty;
    if (d >= 19999U)
    {
        d = 0U;
    }
    else
    {
        d = (uint16_t)(d + 4000U);
        if (d > 19999U)
        {
            d = 19999U;
        }
    }

    g_app_data.fan_duty = d;
    app_data_unlock();
}

/* ---------------- 页面切换 ---------------- */
static void page_enter(uint8_t page)
{
    lv_obj_t **target = NULL;

    focus_clear_all();

    /* 离开主页时记住焦点位置 */
    if ((s_page == PAGE_HOME) && (page != PAGE_HOME))
    {
        s_home_focus = s_focus;
    }

    switch (page)
    {
    case PAGE_ENV:
        target = &aidogui_ui.screen2.root;
        s_items = s_env_items;
        s_item_cnt = 1U;
        break;
    case PAGE_VOLT:
        target = &aidogui_ui.screen3.root;
        s_items = s_volt_items;
        s_item_cnt = 1U;
        break;
    case PAGE_ACT:
        target = &aidogui_ui.actuator.root;
        s_items = s_act_items;
        s_item_cnt = 4U;
        break;
    case PAGE_LIGHT:
        target = &s_light_root;
        s_items = NULL;
        s_item_cnt = 0U;
        break;
    case PAGE_HOME:
    default:
        page = PAGE_HOME;
        target = &aidogui_ui.screen1.root;
        s_items = s_home_items;
        s_item_cnt = 5U;
        break;
    }

    if ((target == NULL) || (*target == NULL))
    {
        return;
    }

    s_page = page;
    s_focus = (page == PAGE_HOME) ? s_home_focus : 0U;

    /* 直接切活动屏幕，不经过 _ui_screen_change()：
       那条路走 lv_scr_load_anim()，会把旧屏挂到 disp->prev_scr 上等动画回调清掉，
       动画时长设 0 时这个清理不一定发生 —— prev_scr 一直留着，LVGL 每帧同时画
       新旧两个屏幕（就是你看到的"执行器控件叠在主页上"），而且它的
       ui_screen_transition_busy 也会卡死，导致后续切页全部被排队丢弃。
       用 lv_scr_load() 是立即切换：只有一个活动屏幕，没有 prev_scr。 */
    lv_scr_load(*target);

    /* 整屏作废，让 LVGL 把新页面完整画到后台缓冲，画完再整体翻页（不会闪） */
    if (lv_scr_act() != NULL)
    {
        lv_obj_invalidate(lv_scr_act());
    }

    focus_set(s_focus);

    /* 数据刷新只更新当前可见页，切页后立刻补一次，避免新页面先显示旧值。
       置强制标志，绕过"值没变就不刷"的判断。 */
    s_force_refresh = 1U;
    if (s_data_timer != NULL)
    {
        lv_timer_ready(s_data_timer);
    }
}

/* ---------------- 按键处理 ---------------- */
static void key_timer_cb(lv_timer_t *timer)
{
    (void)timer;

    key_event_t ev = key_poll();
    if (ev == KEY_EV_NONE)
    {
        return;
    }

    /* KEY1 长按：切换 自动（阈值联动）/ 手动 */
    if (ev == KEY1_LONG)
    {
        uint8_t m;
        app_data_lock();
        g_app_data.manual = (g_app_data.manual != 0U) ? 0U : 1U;
        m = g_app_data.manual;
        app_data_unlock();

        printf("[UI] mode -> %s\r\n", m ? "MANUAL" : "AUTO");
        s_force_refresh = 1U;
        if (s_data_timer != NULL)
        {
            lv_timer_ready(s_data_timer);
        }
        return;
    }

    if (ev == KEY1_SHORT)
    {
        if (s_item_cnt > 0U)
        {
            focus_set((uint8_t)((s_focus + 1U) % s_item_cnt));
        }
        return;
    }

    if (ev == KEY2_LONG)
    {
        if (s_page != PAGE_HOME)
        {
            page_enter(PAGE_HOME);
        }
        return;
    }

    if (ev == KEY2_SHORT)
    {
        if ((s_items == NULL) || (s_item_cnt == 0U))
        {
            return;
        }
        switch (s_items[s_focus].act)
        {
        case ACT_PAGE_ENV:  page_enter(PAGE_ENV);  break;
        case ACT_PAGE_VOLT: page_enter(PAGE_VOLT); break;
        case ACT_PAGE_ACT:  page_enter(PAGE_ACT);  break;
        case ACT_PAGE_LIGHT: page_enter(PAGE_LIGHT); break;
        case ACT_BACK_HOME: page_enter(PAGE_HOME); break;
        case ACT_RELAY:     act_toggle_relay();    break;
        case ACT_SERVO:     act_step_servo();      break;
        case ACT_FAN:       act_step_fan();        break;
        case ACT_NONE:
        default: break;
        }
    }
}

/* ---------------- 数据绑定 ---------------- */
static void hist_stats(int32_t *min, int32_t *max, int32_t *avg,
                       const int32_t *hist, uint8_t cnt)
{
    int32_t lo = hist[0];
    int32_t hi = hist[0];
    int32_t sum = 0;

    for (uint8_t i = 0U; i < cnt; i++)
    {
        if (hist[i] < lo) lo = hist[i];
        if (hist[i] > hi) hi = hist[i];
        sum += hist[i];
    }

    *min = lo;
    *max = hi;
    *avg = sum / (int32_t)cnt;
}

static void hist_convert(const int16_t *src, int32_t *dst, uint8_t cnt)
{
    for (uint8_t i = 0U; i < cnt; i++)
    {
        dst[i] = src[i];
    }
}

/* 上一次真正显示出去的数据。这个 300ms 定时器以前不管数值有没有变都会
   把所有标签重设一遍，而 lv_label_set_text 无论内容是否相同都会让那块区域
   失效重绘 —— 于是每秒 3 次把数字连卡片底重画一遍，看起来就是规律地闪。
   现在先比较，值没变就直接返回，一次重绘都不做。 */
static app_data_t s_shown;
static uint8_t    s_shown_valid   = 0;

static uint8_t ui_data_changed(const app_data_t *n, const app_data_t *o)
{
    if ((n->temp_int != o->temp_int) || (n->temp_dec != o->temp_dec)) return 1;
    if ((n->humi_int != o->humi_int) || (n->humi_dec != o->humi_dec)) return 1;
    if (n->dht11_ok != o->dht11_ok) return 1;
    if (n->relay_on != o->relay_on) return 1;
    if (n->servo_pulse != o->servo_pulse) return 1;
    if (n->fan_duty != o->fan_duty) return 1;
    if (n->light_pct != o->light_pct) return 1;
    if (n->light_lux != o->light_lux) return 1;
    if (n->light_src != o->light_src) return 1;

    /* 外接光敏看的是引脚电压：±10mV 死区，既跟得上明暗变化，又不会被 ADC 噪声每帧刷屏 */
    {
        int32_t dlmv = (int32_t)n->light_mv - (int32_t)o->light_mv;
        if ((dlmv > 10) || (dlmv < -10)) return 1;
    }
    if (n->alarm != o->alarm) return 1;
    if (n->manual != o->manual) return 1;

    /* 电压带 ±20mV 死区：ADC 噪声会导致每帧都"变"，否则又会每 300ms 刷一次 */
    int32_t dv = (int32_t)n->bat_mv - (int32_t)o->bat_mv;
    if ((dv > 20) || (dv < -20)) return 1;

    return 0;
}

static void ui_data_refresh_cb(lv_timer_t *timer)
{
    (void)timer;

    app_data_t d;
    int32_t tmin, tmax, tavg;
    int32_t hmin, hmax, havg;
    int32_t vmin, vmax, vavg;

    if (aidogui_ui.screen1.root == NULL)
    {
        return;
    }

    app_data_lock();
    d = g_app_data;
    app_data_unlock();

    /* 数值没变且不是刚切页：不重绘、也不重复记历史 */
    const uint8_t force = s_force_refresh;
    s_force_refresh = 0U;
    if ((force == 0U) && s_shown_valid && (ui_data_changed(&d, &s_shown) == 0U))
    {
        return;
    }
    s_shown       = d;
    s_shown_valid = 1U;

    /* 历史缓存：温度/湿度按 0.1 存，电压按 mV 存 */
    s_temp_hist[s_hist_pos] = (int16_t)((int16_t)d.temp_int * 10 + d.temp_dec);
    s_humi_hist[s_hist_pos] = (int16_t)((int16_t)d.humi_int * 10 + d.humi_dec);
    s_volt_hist[s_hist_pos] = (int32_t)d.bat_mv;
    s_hist_pos = (uint8_t)((s_hist_pos + 1U) % HIST_N);
    if (s_hist_cnt < HIST_N)
    {
        s_hist_cnt++;
    }

    /* 只更新“当前可见”的那一页：隐藏页面的标签也会产生失效区域，
       白白让 LVGL 去重绘（屏幕上看不见）。切页后由 page_enter 里的
       lv_timer_ready() 立刻补一次刷新，不会显示旧值。 */
    lv_obj_t *act_scr = lv_scr_act();
    const uint8_t on_home = (uint8_t)(act_scr == aidogui_ui.screen1.root);
    const uint8_t on_env  = (uint8_t)(act_scr == aidogui_ui.screen2.root);
    const uint8_t on_volt = (uint8_t)(act_scr == aidogui_ui.screen3.root);
    const uint8_t on_act  = (uint8_t)(act_scr == aidogui_ui.actuator.root);
    const uint8_t on_light = (uint8_t)((s_light_root != NULL) && (act_scr == s_light_root));

    /* ---------- 光照页 ---------- */
    if (on_light)
    {
        /* 大字显示亮度百分比（和主页一致，遮住 -> 变小）；
           卡片标题里带原始毫伏，标定时看它。 */
        lv_label_set_text_fmt(s_light_value, "%u", (unsigned)d.light_pct);
        if (s_light_cap != NULL)
        {
            lv_label_set_text_fmt(s_light_cap, "%lu mV · 最近 12 次采样",
                                  (unsigned long)d.light_mv);
        }

        s_light_hist[s_light_hist_pos] = d.light_pct;
        s_light_hist_pos = (uint8_t)((s_light_hist_pos + 1U) % HIST_N);
        if (s_light_hist_cnt < HIST_N)
        {
            s_light_hist_cnt++;
        }
        if ((s_light_ser != NULL) && (s_light_chart != NULL))
        {
            lv_chart_set_next_value(s_light_chart, s_light_ser, (lv_coord_t)d.light_pct);
        }
    }

    /* ---------- 主页 ---------- */
    if (on_home)
    {
        if (d.dht11_ok)
        {
            lv_label_set_text_fmt(aidogui_ui.screen1.temp_value, "%u.%u", d.temp_int, d.temp_dec);
            lv_label_set_text_fmt(aidogui_ui.screen1.humi_value, "%u.%u", d.humi_int, d.humi_dec);
        }
        else
        {
            lv_label_set_text(aidogui_ui.screen1.temp_value, "--");
            lv_label_set_text(aidogui_ui.screen1.humi_value, "--");
        }
        /* 光照：主页只显示 0~100% 的亮度（遮住 -> 变小，符合直觉）；
           原始毫伏放在光照详情页里看，标定时再用。 */
        const uint8_t light_ok = (uint8_t)((d.light_src != 0U) || (d.light_mv >= 100U));

        if (d.light_src)
        {
            /* 板载 AP3216C：直接显示照度 */
            lv_label_set_text_fmt(aidogui_ui.screen1.light_value, "%lu", (unsigned long)d.light_lux);
            if (s_light_unit_lx != 1U)
            {
                lv_label_set_text(aidogui_ui.screen1.light_unit, "lx");
                s_light_unit_lx = 1U;
            }
        }
        else if (light_ok)
        {
            lv_label_set_text_fmt(aidogui_ui.screen1.light_value, "%u", (unsigned)d.light_pct);
            if (s_light_unit_lx != 0U)
            {
                lv_label_set_text(aidogui_ui.screen1.light_unit, "%");
                s_light_unit_lx = 0U;
            }
        }
        else
        {
            /* 没接模块：别把悬空噪声当成亮度 */
            lv_label_set_text(aidogui_ui.screen1.light_value, "--");
            if (s_light_unit_lx != 0U)
            {
                lv_label_set_text(aidogui_ui.screen1.light_unit, "%");
                s_light_unit_lx = 0U;
            }
        }

        /* 光照卡底部说明：没接模块时也显示 --，接了再按亮度分档。
           注：设计字体是裁剪子集，没有「暗」字（U+6697），所以用「低」表达。 */
        {
            uint8_t lvl;
            if (!light_ok)
            {
                lvl = 3U;
            }
            else
            {
                lvl = (d.light_pct < 20U) ? 0U : ((d.light_pct < 60U) ? 1U : 2U);
            }

            if (lvl != s_light_level)
            {
                s_light_level = lvl;
                lv_label_set_text(aidogui_ui.screen1.light_footer,
                                  (lvl == 0U) ? "环境亮度 · 低"
                                  : (lvl == 1U) ? "环境亮度 · 正常"
                                  : (lvl == 2U) ? "环境亮度 · 充足"
                                                : "环境亮度 · --");
            }
        }

        lv_label_set_text_fmt(aidogui_ui.screen1.volt_value, "%lu.%02lu",
                              (unsigned long)(d.bat_mv / 1000U),
                              (unsigned long)((d.bat_mv % 1000U) / 10U));

        /* 状态文字用 ASCII：设计字体子集里没有「自/动/手/报/警」，中文会渲染成空白 */
        if (d.alarm)
        {
            lv_label_set_text(aidogui_ui.screen1.home_status, "ALARM");
        }
        else if (!d.dht11_ok)
        {
            lv_label_set_text(aidogui_ui.screen1.home_status, "--");
        }
        else
        {
            lv_label_set_text(aidogui_ui.screen1.home_status, d.manual ? "MAN" : "AUTO");
        }
    }

    /* ---------- 环境详情 ---------- */
    if (on_env)
    {
        if (d.dht11_ok)
        {
            lv_label_set_text_fmt(aidogui_ui.screen2.temp_panel_value, "%u.%u", d.temp_int, d.temp_dec);
            lv_label_set_text_fmt(aidogui_ui.screen2.humi_panel_value, "%u.%u", d.humi_int, d.humi_dec);
        }
        else
        {
            lv_label_set_text(aidogui_ui.screen2.temp_panel_value, "--");
            lv_label_set_text(aidogui_ui.screen2.humi_panel_value, "--");
        }
    }

    if (s_hist_cnt > 0U)
    {
        int32_t tmp[HIST_N];

        if (on_env)
        {
            hist_convert(s_temp_hist, tmp, s_hist_cnt);
            hist_stats(&tmin, &tmax, &tavg, tmp, s_hist_cnt);
            lv_label_set_text_fmt(aidogui_ui.screen2.temp_min, "%ld.%ld", (long)(tmin / 10), (long)(tmin % 10));
            lv_label_set_text_fmt(aidogui_ui.screen2.temp_max, "%ld.%ld", (long)(tmax / 10), (long)(tmax % 10));
            lv_label_set_text_fmt(aidogui_ui.screen2.temp_avg, "%ld.%ld", (long)(tavg / 10), (long)(tavg % 10));

            hist_convert(s_humi_hist, tmp, s_hist_cnt);
            hist_stats(&hmin, &hmax, &havg, tmp, s_hist_cnt);
            lv_label_set_text_fmt(aidogui_ui.screen2.humi_min, "%ld.%ld", (long)(hmin / 10), (long)(hmin % 10));
            lv_label_set_text_fmt(aidogui_ui.screen2.humi_max, "%ld.%ld", (long)(hmax / 10), (long)(hmax % 10));
            lv_label_set_text_fmt(aidogui_ui.screen2.humi_avg, "%ld.%ld", (long)(havg / 10), (long)(havg % 10));
        }

        if (on_volt)
        {
            hist_stats(&vmin, &vmax, &vavg, s_volt_hist, s_hist_cnt);
            lv_label_set_text_fmt(aidogui_ui.screen3.volt_min, "%ld.%02ld",
                                  (long)(vmin / 1000), (long)((vmin % 1000) / 10));
            lv_label_set_text_fmt(aidogui_ui.screen3.volt_max, "%ld.%02ld",
                                  (long)(vmax / 1000), (long)((vmax % 1000) / 10));
            lv_label_set_text_fmt(aidogui_ui.screen3.volt_avg, "%ld.%02ld",
                                  (long)(vavg / 1000), (long)((vavg % 1000) / 10));
        }
    }

    /* ---------- 电压详情 ---------- */
    if (on_volt)
    {
        lv_label_set_text_fmt(aidogui_ui.screen3.volt_now, "%lu.%02lu",
                              (unsigned long)(d.bat_mv / 1000U),
                              (unsigned long)((d.bat_mv % 1000U) / 10U));
    }

    if (on_env)
    {
        lv_chart_series_t *s_t = lv_chart_get_series_next(aidogui_ui.screen2.temp_chart, NULL);
        if (s_t != NULL)
        {
            lv_chart_set_next_value(aidogui_ui.screen2.temp_chart, s_t, (lv_coord_t)d.temp_int);
        }
        lv_chart_series_t *s_h = lv_chart_get_series_next(aidogui_ui.screen2.humi_chart, NULL);
        if (s_h != NULL)
        {
            lv_chart_set_next_value(aidogui_ui.screen2.humi_chart, s_h, (lv_coord_t)d.humi_int);
        }
    }
    if (on_volt)
    {
        lv_chart_series_t *s_v = lv_chart_get_series_next(aidogui_ui.screen3.BattChart, NULL);
        if (s_v != NULL)
        {
            lv_chart_set_next_value(aidogui_ui.screen3.BattChart, s_v, (lv_coord_t)d.bat_mv);
        }
    }

    /* ---------- 执行器页 ---------- */
    if (on_act)
    {
        lv_label_set_text(aidogui_ui.actuator.relay_state, d.relay_on ? "ON" : "OFF");
        if (d.relay_on)
        {
            lv_obj_add_state(aidogui_ui.actuator.RelaySwitch, LV_STATE_CHECKED);
        }
        else
        {
            lv_obj_clear_state(aidogui_ui.actuator.RelaySwitch, LV_STATE_CHECKED);
        }

        uint16_t angle = 0U;
        if (d.servo_pulse >= 500U)
        {
            angle = (uint16_t)(((uint32_t)(d.servo_pulse - 500U) * 180U) / 2000U);
        }
        if (angle > 180U)
        {
            angle = 180U;
        }
        lv_arc_set_value(aidogui_ui.actuator.ServoArc, (int16_t)angle);
        lv_label_set_text_fmt(aidogui_ui.actuator.servo_value, "%u", angle);

        uint16_t fan_pct = (uint16_t)(((uint32_t)d.fan_duty * 100U) / 19999U);
        if (fan_pct > 100U)
        {
            fan_pct = 100U;
        }
        lv_slider_set_value(aidogui_ui.actuator.FanSlider, (int16_t)fan_pct, LV_ANIM_OFF);
        lv_label_set_text_fmt(aidogui_ui.actuator.fan_value, "%u", fan_pct);
    }
}

/* ---------------- 光照页（设计稿只有 4 页，这里单独建一页） ---------------- */
static void light_page_init(void)
{
    if (s_light_root != NULL)
    {
        return;
    }

    s_light_root = lv_obj_create(NULL);
    lv_obj_clear_flag(s_light_root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_light_root, 800, 480);
    lv_obj_set_style_bg_color(s_light_root, lv_color_hex(0xE6EBF4), 0);
    lv_obj_set_style_bg_opa(s_light_root, 255, 0);
    lv_obj_set_style_border_width(s_light_root, 0, 0);
    lv_obj_set_style_radius(s_light_root, 0, 0);

    /* 标题：设计字体 16px 里有「光」「照」两个字 */
    lv_obj_t *title = lv_label_create(s_light_root);
    lv_label_set_text(title, "光照");
    lv_obj_set_style_text_font(title, &ui_font_ai_ai_font_763146584cf0710223441356_ttf_16, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0x2B3445), 0);
    lv_obj_set_pos(title, 32, 22);

    /* 当前值（百分比；毫伏在下面卡片标题里） */
    s_light_value = lv_label_create(s_light_root);
    lv_label_set_text(s_light_value, "--");
    lv_obj_set_style_text_font(s_light_value, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(s_light_value, lv_color_hex(0xE8590C), 0);
    lv_obj_set_pos(s_light_value, 620, 16);

    lv_obj_t *unit = lv_label_create(s_light_root);
    lv_label_set_text(unit, "%");
    lv_obj_set_style_text_font(unit, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(unit, lv_color_hex(0x6B7484), 0);
    lv_obj_set_pos(unit, 706, 40);

    /* 曲线卡片 */
    lv_obj_t *card = lv_obj_create(s_light_root);
    lv_obj_set_pos(card, 40, 96);
    lv_obj_set_size(card, 720, 344);
    lv_obj_set_style_bg_color(card, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(card, 255, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    s_light_cap = lv_label_create(card);
    lv_label_set_text(s_light_cap, "最近 12 次采样");
    lv_obj_set_style_text_font(s_light_cap, &ui_font_ai_ai_font_763146584cf0710223441356_ttf_14, 0);
    lv_obj_set_style_text_color(s_light_cap, lv_color_hex(0x6B7484), 0);
    lv_obj_set_pos(s_light_cap, 16, 10);

    s_light_chart = lv_chart_create(card);
    lv_obj_set_pos(s_light_chart, 16, 36);
    lv_obj_set_size(s_light_chart, 688, 292);
    lv_chart_set_type(s_light_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(s_light_chart, HIST_N);
    lv_chart_set_range(s_light_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_obj_set_style_line_width(s_light_chart, 2, LV_PART_ITEMS);
    s_light_ser = lv_chart_add_series(s_light_chart,
                                      lv_palette_main(LV_PALETTE_ORANGE),
                                      LV_CHART_AXIS_PRIMARY_Y);
}

void custom_init(aidogui_ui_t *ui)
{
    (void)ui;

    /* ---------- 主页焦点：4 张卡片 + 执行器入口 ---------- */
    s_home_items[0].obj = aidogui_ui.screen1.card_temp;
    s_home_items[0].act = ACT_PAGE_ENV;
    s_home_items[1].obj = aidogui_ui.screen1.card_humidity;
    s_home_items[1].act = ACT_PAGE_ENV;
    s_home_items[2].obj = aidogui_ui.screen1.card_light;
    s_home_items[2].act = ACT_PAGE_LIGHT;
    s_home_items[3].obj = aidogui_ui.screen1.card_voltage;
    s_home_items[3].act = ACT_PAGE_VOLT;
    s_home_items[4].obj = aidogui_ui.screen1.card_actuator;
    s_home_items[4].act = ACT_PAGE_ACT;

    s_env_items[0].obj = aidogui_ui.screen2.env_back;
    s_env_items[0].act = ACT_BACK_HOME;

    s_volt_items[0].obj = aidogui_ui.screen3.volt_back;
    s_volt_items[0].act = ACT_BACK_HOME;

    s_act_items[0].obj = aidogui_ui.actuator.act_back;
    s_act_items[0].act = ACT_BACK_HOME;
    s_act_items[1].obj = aidogui_ui.actuator.RelaySwitch;
    s_act_items[1].act = ACT_RELAY;
    s_act_items[2].obj = aidogui_ui.actuator.ServoArc;
    s_act_items[2].act = ACT_SERVO;
    s_act_items[3].obj = aidogui_ui.actuator.FanSlider;
    s_act_items[3].act = ACT_FAN;

    focus_style_add(aidogui_ui.screen1.card_temp);
    focus_style_add(aidogui_ui.screen1.card_humidity);
    focus_style_add(aidogui_ui.screen1.card_light);
    focus_style_add(aidogui_ui.screen1.card_voltage);
    focus_style_add(aidogui_ui.screen1.card_actuator);
    focus_style_add(aidogui_ui.screen2.env_back);
    focus_style_add(aidogui_ui.screen3.volt_back);
    focus_style_add(aidogui_ui.actuator.act_back);
    focus_style_add(aidogui_ui.actuator.RelaySwitch);
    focus_style_add(aidogui_ui.actuator.ServoArc);
    focus_style_add(aidogui_ui.actuator.FanSlider);

    key_init();

    /* ---------- 统一数值字号 ----------
       AiDoGUI 导出的 TTF 是按“设计里出现过的字符”裁剪的子集，数字不全：
       40px 只有 1~8（缺 0、9），24px 只有 0 和 6，20px 缺 4~7，16px 缺 0、9。
       缺字会回退到 14px 的默认字体，于是同一个数里 0/9 会明显变小、基线也错位，
       看起来就是“数字大小高低不一样”。
       所以所有“纯数字”标签统一改用完整字符集的 Montserrat，字号保持不变；
       中文标签仍用设计字体，不受影响。 */
    lv_obj_set_style_text_font(aidogui_ui.screen1.temp_value,  &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen1.humi_value,  &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen1.light_value, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen1.volt_value,  &lv_font_montserrat_40, 0);

    /* 光照卡原来标的是 "lx"（lux）。没有光敏器件的光照曲线，用 ADC 电压
       算不出真实 lux，这里改成百分比亮度，单位标签同步改成 "%"。 */
    if (aidogui_ui.screen1.light_unit != NULL)
    {
        lv_label_set_text(aidogui_ui.screen1.light_unit, "%");
    }

    /* 主页状态文字用 ASCII（AUTO / MAN / ALARM）：设计字体子集里没有「自/动/手/报/警」，
       用中文会渲染成空白并刷 LVGL 警告。换成完整字符集的 Montserrat。 */
    if (aidogui_ui.screen1.home_status != NULL)
    {
        lv_obj_set_style_text_font(aidogui_ui.screen1.home_status, &lv_font_montserrat_16, 0);
    }

    /* 环境页两个大数值、电压页当前值 */
    lv_obj_set_style_text_font(aidogui_ui.screen2.temp_panel_value, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen2.humi_panel_value, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen3.volt_now,         &lv_font_montserrat_40, 0);

    /* 环境页统计值（最小/平均/最大） */
    lv_obj_set_style_text_font(aidogui_ui.screen2.temp_min, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen2.temp_avg, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen2.temp_max, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen2.humi_min, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen2.humi_avg, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen2.humi_max, &lv_font_montserrat_16, 0);

    /* 电压页统计值 */
    lv_obj_set_style_text_font(aidogui_ui.screen3.volt_min, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen3.volt_avg, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_font(aidogui_ui.screen3.volt_max, &lv_font_montserrat_20, 0);

    /* 执行器页数值/状态 */
    lv_obj_set_style_text_font(aidogui_ui.actuator.relay_state, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_font(aidogui_ui.actuator.servo_value, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_font(aidogui_ui.actuator.fan_value,   &lv_font_montserrat_24, 0);

    /* Montserrat 行高更小（40px: 44 对设计字体 48；24/20px 差 2px），
       同样的 y 下文字会整体偏高，这里按差值补回去，
       保证数字和旁边的单位/标题仍然对齐。 */
    nudge_y(aidogui_ui.screen1.temp_value,   4);
    nudge_y(aidogui_ui.screen1.humi_value,   4);
    nudge_y(aidogui_ui.screen1.light_value,  4);
    nudge_y(aidogui_ui.screen1.volt_value,   4);
    nudge_y(aidogui_ui.screen2.temp_panel_value, 4);
    nudge_y(aidogui_ui.screen2.humi_panel_value, 4);
    nudge_y(aidogui_ui.screen3.volt_now,     4);
    nudge_y(aidogui_ui.actuator.relay_state, 2);
    nudge_y(aidogui_ui.actuator.servo_value, 2);
    nudge_y(aidogui_ui.actuator.fan_value,   2);
    nudge_y(aidogui_ui.screen3.volt_min,     2);
    nudge_y(aidogui_ui.screen3.volt_avg,     2);
    nudge_y(aidogui_ui.screen3.volt_max,     2);

    /* ---------- 背景去渐变：RGB565 下渐变更容易出现竖向条纹 ---------- */
    bg_solid(aidogui_ui.screen1.root, 0xE6EBF4);
    bg_solid(aidogui_ui.screen2.root, 0xE6EBF4);
    bg_solid(aidogui_ui.screen3.root, 0xE6EBF4);
    bg_solid(aidogui_ui.actuator.root, 0xE6EBF4);

    /* 设计稿没有光照页，代码里补一页（含光照曲线） */
    light_page_init();

    if (s_key_timer == NULL)
    {
        s_key_timer = lv_timer_create(key_timer_cb, 20, NULL);
    }
    if (s_data_timer == NULL)
    {
        s_data_timer = lv_timer_create(ui_data_refresh_cb, 300, NULL);
    }

    /* 初始停在主页第一张卡 */
    s_page = PAGE_HOME;
    s_items = s_home_items;
    s_item_cnt = 5U;
    s_focus = 0U;
    focus_set(0U);
}

// SPDX-License-Identifier: Apache-2.0
#include "ui.h"
#include "ui_common.h"
#include "platform.h"

#include <stdio.h>
#include <string.h>

#define SCREENSAVER_MS 60000

static lv_obj_t *s_scr_dash, *s_scr_setup;
static uint32_t s_status_seen, s_model_seen, s_layout_seen, s_toast_seen;
static bool s_on_dash;

static lv_obj_t *s_toast;
static lv_timer_t *s_toast_timer;

static lv_obj_t *s_saver, *s_saver_box, *s_saver_time, *s_saver_date, *s_saver_wx, *s_saver_info;
static bool s_saver_on;
static int s_saver_minute = -1;
static lv_timer_t *s_tick;

// ---------------------------------------------------------------------------
// toast

static void toast_hide(lv_timer_t *t)
{
    lv_obj_add_flag(s_toast, LV_OBJ_FLAG_HIDDEN);
    lv_timer_pause(t);
}

void ui_toast(const char *text)
{
    lv_label_set_text(lv_obj_get_child(s_toast, 0), text);
    lv_obj_remove_flag(s_toast, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_toast);
    lv_timer_reset(s_toast_timer);
    lv_timer_resume(s_toast_timer);
}

static void toast_create(void)
{
    s_toast = ui_box(lv_layer_top(), LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0x2C3340, 24);
    lv_obj_set_style_pad_hor(s_toast, 22, 0);
    lv_obj_set_style_pad_ver(s_toast, 14, 0);
    lv_obj_set_style_shadow_width(s_toast, 24, 0);
    lv_obj_set_style_shadow_opa(s_toast, LV_OPA_50, 0);
    lv_obj_align(s_toast, LV_ALIGN_BOTTOM_MID, 0, -36);
    lv_obj_t *l = ui_label(s_toast, &ui_f16, C_TEXT, "");
    lv_obj_set_style_max_width(l, 400, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_add_flag(s_toast, LV_OBJ_FLAG_HIDDEN);
    s_toast_timer = lv_timer_create(toast_hide, 2600, NULL);
    lv_timer_pause(s_toast_timer);
}

// ---------------------------------------------------------------------------
// screensaver

static void saver_refresh(void)
{
    struct tm tm;
    const bool valid = ui_localtime(&tm);
    char buf[96];
    if (valid) {
        snprintf(buf, sizeof(buf), "%02d:%02d", tm.tm_hour, tm.tm_min);
        ui_set_text(s_saver_time, buf);
        ui_fmt_date(&tm, buf, sizeof(buf));
        ui_set_text(s_saver_date, buf);
    } else {
        ui_set_text(s_saver_time, "--:--");
        ui_set_text(s_saver_date, "");
    }
    const entity_t *wx = ui_weather();
    if (wx) {
        char t[16];
        ui_fmt_temp(wx->current_temp, t, sizeof(t));
        snprintf(buf, sizeof(buf), "%s  %s  %s", ui_weather_icon(wx->state), t, T(ui_weather_text(wx->state)));
        ui_set_text(s_saver_wx, buf);
    }
    ui_hide(s_saver_wx, wx == NULL);
    ui_home_summary(buf, sizeof(buf));
    ui_set_text(s_saver_info, buf);

    // Drift a little every minute: no static pixels on an always-on screen.
    if (valid && tm.tm_min != s_saver_minute) {
        s_saver_minute = tm.tm_min;
        const int dx = (int)(tm.tm_min % 5) * 6 - 12;
        const int dy = (int)((tm.tm_min / 5) % 5) * 10 - 20;
        lv_obj_align(s_saver_box, LV_ALIGN_CENTER, dx, dy - 40);
    }
}

static void saver_clicked(lv_event_t *e) { ui_screensaver(false); }

static void saver_create(void)
{
    s_saver = ui_box(lv_layer_top(), SCR_W, SCR_H, 0x000000, 0);
    lv_obj_add_flag(s_saver, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_saver, saver_clicked, LV_EVENT_CLICKED, NULL);

    s_saver_box = lv_obj_create(s_saver);
    lv_obj_remove_style_all(s_saver_box);
    lv_obj_set_size(s_saver_box, 440, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s_saver_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_saver_box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(s_saver_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(s_saver_box, LV_ALIGN_CENTER, 0, -40);

    s_saver_time = ui_label(s_saver_box, &font_clock_150, C_TEXT, "--:--");
    lv_obj_set_style_margin_bottom(s_saver_time, -30, 0);
    s_saver_date = ui_label(s_saver_box, &ui_f24, C_MUTED, "");
    s_saver_wx = ui_label(s_saver_box, &ui_f28, C_TEXT, "");
    lv_obj_set_style_margin_top(s_saver_wx, 36, 0);
    // icon glyphs live in font_icons_24; chain the label font so icon + text mix
    static lv_font_t wx_font;
    wx_font = ui_f28;
    static lv_font_t icon_font;
    icon_font = font_icons_24;
    icon_font.fallback = ui_f28.fallback;
    wx_font.fallback = &icon_font;
    lv_obj_set_style_text_font(s_saver_wx, &wx_font, 0);
    s_saver_info = ui_label(s_saver_box, &ui_f20, C_MUTED, "");
    lv_obj_set_style_margin_top(s_saver_info, 14, 0);

    lv_obj_add_flag(s_saver, LV_OBJ_FLAG_HIDDEN);
}

void ui_screensaver(bool on)
{
    if (on == s_saver_on) {
        return;
    }
    s_saver_on = on;
    if (on) {
        detail_close();
        s_saver_minute = -1;
        saver_refresh();
        lv_obj_remove_flag(s_saver, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(s_saver);
        int dim = g_status.brightness / 4;
        platform_set_brightness(dim < 8 ? 8 : dim, false);
    } else {
        lv_obj_add_flag(s_saver, LV_OBJ_FLAG_HIDDEN);
        platform_set_brightness(g_status.brightness, false);
        lv_display_trigger_activity(NULL);
    }
}

// ---------------------------------------------------------------------------

static void tick(lv_timer_t *t)
{
    dash_tick();
    if (s_saver_on) {
        saver_refresh();
    } else if (s_on_dash && !settings_is_open() && lv_display_get_inactive_time(NULL) > SCREENSAVER_MS) {
        ui_screensaver(true);
    }
}

static void choose_screen(void)
{
    const bool dash = g_status.demo || g_status.ever_ready || g_status.ha == HA_READY;
    if (dash != s_on_dash || lv_screen_active() == NULL) {
        s_on_dash = dash;
        lv_screen_load(dash ? s_scr_dash : s_scr_setup);
    }
}

void ui_init(lv_display_t *disp, bool zh)
{
    (void)disp;
    g_zh = zh;
    ui_fonts_init();
    g_model = plat_calloc(1, sizeof(model_t));

    s_scr_dash = lv_obj_create(NULL);
    s_scr_setup = lv_obj_create(NULL);
    for (int i = 0; i < 2; ++i) {
        lv_obj_t *s = i ? s_scr_setup : s_scr_dash;
        lv_obj_set_style_bg_color(s, lv_color_hex(C_BG), 0);
        lv_obj_set_style_text_color(s, lv_color_hex(C_TEXT), 0);
        lv_obj_set_style_text_font(s, &ui_f16, 0);
        lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    }
    dash_create(s_scr_dash);
    setup_create(s_scr_setup);
    toast_create();
    saver_create();
    lv_screen_load(s_scr_setup);
    s_tick = lv_timer_create(tick, 1000, NULL);
    ui_update();
}

void ui_update(void)
{
    const bool st = status_copy_if_changed(&g_status, &s_status_seen);
    const bool md = model_copy_if_changed(g_model, &s_model_seen);
    if (st) {
        choose_screen();
        setup_update();
        settings_update();
        if (g_status.toast_seq != s_toast_seen) {
            s_toast_seen = g_status.toast_seq;
            if (g_status.toast[0]) {
                ui_toast(g_status.toast);
            }
        }
    }
    if (md) {
        if (g_model->layout_version != s_layout_seen) {
            s_layout_seen = g_model->layout_version;
            dash_rebuild();
        } else {
            dash_update();
        }
        if (detail_is_open()) {
            detail_update();
        }
        if (s_saver_on) {
            saver_refresh();
        }
    }
    if (st && !md) {
        dash_update();  // connection badge
    }
}

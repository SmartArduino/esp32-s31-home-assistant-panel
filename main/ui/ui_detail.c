// SPDX-License-Identifier: Apache-2.0
// Bottom sheet with the full controls of one entity.
#include "ui_common.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define SHEET_W   SCR_W
#define INNER_W   (SCR_W - 48)

static struct {
    lv_obj_t *backdrop, *sheet, *icon_bg, *icon, *title, *sub, *body;
    lv_obj_t *big, *big_sub, *slider, *slider_label, *toggle, *toggle_label, *play, *lock_btn, *lock_label;
    lv_obj_t *modes[7];
    char id[64];
    int domain;
    float pending_temp;
    lv_timer_t *temp_timer, *lock_timer;
    bool lock_armed;
} D;

static const entity_t *cur(void)
{
    const int i = model_find(g_model, D.id);
    return i >= 0 ? &g_model->ent[i] : NULL;
}

static const char *dom(void) { return model_domain_name((ent_domain_t)D.domain); }

bool detail_is_open(void) { return D.backdrop && !lv_obj_has_flag(D.backdrop, LV_OBJ_FLAG_HIDDEN); }

void detail_close(void)
{
    if (D.backdrop) {
        lv_obj_add_flag(D.backdrop, LV_OBJ_FLAG_HIDDEN);
    }
    if (D.temp_timer) {
        lv_timer_pause(D.temp_timer);
    }
    D.lock_armed = false;
}

static void backdrop_clicked(lv_event_t *e)
{
    if (lv_event_get_target(e) == D.backdrop) {
        detail_close();
    }
}

static void close_clicked(lv_event_t *e) { detail_close(); }

// ---------------------------------------------------------------------------
// building blocks

static lv_obj_t *row(lv_obj_t *parent, int gap)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, INNER_W, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, gap, 0);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    return r;
}

static lv_obj_t *round_button(lv_obj_t *parent, const char *icon, int size, uint32_t bg, uint32_t fg,
                              lv_event_cb_t cb, const char *arg)
{
    lv_obj_t *b = ui_box(parent, size, size, bg, LV_RADIUS_CIRCLE);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_transform_scale(b, 232, LV_STATE_PRESSED);
    lv_obj_set_style_transform_pivot_x(b, size / 2, 0);
    lv_obj_set_style_transform_pivot_y(b, size / 2, 0);
    lv_obj_center(ui_icon(b, icon, size >= 80, fg));
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)arg);
    return b;
}

static lv_obj_t *wide_button(lv_obj_t *parent, const char *icon, const char *text, uint32_t bg, uint32_t fg,
                             lv_event_cb_t cb, const char *arg)
{
    lv_obj_t *b = ui_button(parent, icon, text, bg, fg);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_height(b, 64);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)arg);
    return b;
}

static void service_clicked(lv_event_t *e)
{
    ui_call(dom(), (const char *)lv_event_get_user_data(e), D.id, NULL);
}

// ---------------------------------------------------------------------------
// light / cover / media sliders

static void slider_event(lv_event_t *e)
{
    const int v = (int)lv_slider_get_value(D.slider);
    char buf[48];
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        snprintf(buf, sizeof(buf), "%d%%", v);
        if (D.big && D.domain != DOM_MEDIA_PLAYER) {
            lv_label_set_text(D.big, buf);
        }
        if (D.slider_label) {
            lv_label_set_text(D.slider_label, buf);
        }
        return;
    }
    // released: send once
    if (D.domain == DOM_LIGHT) {
        snprintf(buf, sizeof(buf), "{\"brightness_pct\":%d}", v);
        ui_call("light", "turn_on", D.id, buf);
    } else if (D.domain == DOM_COVER) {
        snprintf(buf, sizeof(buf), "{\"position\":%d}", v);
        ui_call("cover", "set_cover_position", D.id, buf);
    } else if (D.domain == DOM_MEDIA_PLAYER) {
        snprintf(buf, sizeof(buf), "{\"volume_level\":%.2f}", v / 100.0);
        ui_call("media_player", "volume_set", D.id, buf);
    }
}

static void add_slider(uint32_t color, int min, int max, const char *icon)
{
    lv_obj_t *r = row(D.body, 14);
    if (icon) {
        ui_icon(r, icon, false, C_MUTED);
    }
    D.slider = ui_slider(r, icon ? INNER_W - 110 : INNER_W - 70, color);
    lv_obj_set_height(D.slider, 64);
    lv_slider_set_range(D.slider, min, max);
    lv_obj_add_event_cb(D.slider, slider_event, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(D.slider, slider_event, LV_EVENT_RELEASED, NULL);
    D.slider_label = ui_label(r, &ui_f20, C_TEXT, "");
    lv_obj_set_width(D.slider_label, 56);
    lv_obj_set_style_text_align(D.slider_label, LV_TEXT_ALIGN_RIGHT, 0);
}

// ---------------------------------------------------------------------------
// climate

static void temp_send(lv_timer_t *t)
{
    lv_timer_pause(t);
    char buf[48];
    snprintf(buf, sizeof(buf), "{\"temperature\":%.1f}", (double)D.pending_temp);
    ui_call("climate", "set_temperature", D.id, buf);
}

static void temp_step(lv_event_t *e)
{
    const entity_t *en = cur();
    if (!en) {
        return;
    }
    const float step = en->temp_step > 0 ? en->temp_step : 0.5f;
    if (isnan(D.pending_temp)) {
        D.pending_temp = isnan(en->target_temp) ? 21.0f : en->target_temp;
    }
    D.pending_temp += strcmp(lv_event_get_user_data(e), "+") == 0 ? step : -step;
    if (D.pending_temp < en->min_temp) D.pending_temp = en->min_temp;
    if (D.pending_temp > en->max_temp) D.pending_temp = en->max_temp;
    char buf[16];
    ui_fmt_temp(D.pending_temp, buf, sizeof(buf));
    lv_label_set_text(D.big, buf);
    // Wait for the taps to stop, then send one call.
    lv_timer_reset(D.temp_timer);
    lv_timer_resume(D.temp_timer);
}

static const char *const k_modes[] = {"off", "heat", "cool", "heat_cool", "auto", "dry", "fan_only"};
static const char *const k_mode_names[] = {"Off", "Heat", "Cool", "Heat/Cool", "Auto", "Dry", "Fan"};

static void mode_clicked(lv_event_t *e)
{
    char buf[48];
    snprintf(buf, sizeof(buf), "{\"hvac_mode\":\"%s\"}", (const char *)lv_event_get_user_data(e));
    ui_call("climate", "set_hvac_mode", D.id, buf);
}

static void build_climate(const entity_t *e)
{
    lv_obj_t *r = row(D.body, 28);
    round_button(r, ICON_MINUS, 76, C_SURFACE2, C_TEXT, temp_step, "-");
    D.big = ui_label(r, &ui_f48, C_TEXT, "");
    lv_obj_set_width(D.big, 170);
    lv_obj_set_style_text_align(D.big, LV_TEXT_ALIGN_CENTER, 0);
    round_button(r, ICON_PLUS, 76, C_SURFACE2, C_TEXT, temp_step, "+");
    D.big_sub = ui_label(D.body, &ui_f16, C_MUTED, "");
    lv_obj_set_width(D.big_sub, INNER_W);
    lv_obj_set_style_text_align(D.big_sub, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *m = row(D.body, 8);
    lv_obj_set_flex_flow(m, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(m, 8, 0);
    const uint16_t modes = e->hvac_modes ? e->hvac_modes : (HVAC_OFF | HVAC_HEAT);
    int shown = 0;
    for (int i = 0; i < 7 && shown < 4; ++i) {
        if (modes & (1u << i)) {
            D.modes[i] = ui_button(m, NULL, T(k_mode_names[i]), C_SURFACE2, C_TEXT);
            lv_obj_set_size(D.modes[i], (INNER_W - 24) / 4, 52);
            lv_obj_set_style_pad_hor(D.modes[i], 4, 0);
            lv_obj_set_style_text_font(lv_obj_get_child(D.modes[i], 0), &ui_f16, 0);
            lv_obj_add_event_cb(D.modes[i], mode_clicked, LV_EVENT_CLICKED, (void *)k_modes[i]);
            shown++;
        }
    }
}

// ---------------------------------------------------------------------------
// lock: two taps to unlock

static void lock_disarm(lv_timer_t *t)
{
    lv_timer_pause(t);
    D.lock_armed = false;
    detail_update();
}

static void lock_clicked(lv_event_t *e)
{
    const entity_t *en = cur();
    if (!en) {
        return;
    }
    if (strcmp(en->state, "locked") != 0) {
        ui_call("lock", "lock", D.id, NULL);
        return;
    }
    if (!D.lock_armed) {
        D.lock_armed = true;
        lv_timer_reset(D.lock_timer);
        lv_timer_resume(D.lock_timer);
        detail_update();
        return;
    }
    D.lock_armed = false;
    lv_timer_pause(D.lock_timer);
    ui_call("lock", "unlock", D.id, NULL);
    detail_update();
}

// ---------------------------------------------------------------------------

static void toggle_clicked(lv_event_t *e)
{
    const entity_t *en = cur();
    if (!en) {
        return;
    }
    if (D.domain == DOM_SCENE || D.domain == DOM_SCRIPT) {
        ui_call(dom(), "turn_on", D.id, NULL);
        char buf[96];
        snprintf(buf, sizeof(buf), T("%s activated"), en->name);
        ui_toast(buf);
    } else {
        ui_call(dom(), model_is_on(en) ? "turn_off" : "turn_on", D.id, NULL);
    }
}

static void build_toggle(void)
{
    lv_obj_t *r = row(D.body, 0);
    D.toggle = ui_button(r, ICON_POWER, "", C_SURFACE2, C_TEXT);
    lv_obj_set_size(D.toggle, INNER_W, 72);
    D.toggle_label = lv_obj_get_child(D.toggle, 1);
    lv_obj_add_event_cb(D.toggle, toggle_clicked, LV_EVENT_CLICKED, NULL);
}

static void build_body(const entity_t *e)
{
    lv_obj_clean(D.body);
    D.big = D.big_sub = D.slider = D.slider_label = D.toggle = D.toggle_label = D.play = NULL;
    D.lock_btn = D.lock_label = NULL;
    memset(D.modes, 0, sizeof(D.modes));
    D.pending_temp = NAN;

    switch (e->domain) {
    case DOM_LIGHT:
        D.big = ui_label(D.body, &ui_f48, C_TEXT, "");
        D.big_sub = ui_label(D.body, &ui_f16, C_MUTED, T("Brightness"));
        add_slider(C_LIGHT, 1, 100, ICON_SUN);
        build_toggle();
        break;
    case DOM_CLIMATE:
        build_climate(e);
        break;
    case DOM_COVER: {
        D.big = ui_label(D.body, &ui_f48, C_TEXT, "");
        D.big_sub = ui_label(D.body, &ui_f16, C_MUTED, "");
        if (e->features & 4) {
            add_slider(C_COVER, 0, 100, NULL);
        }
        lv_obj_t *r = row(D.body, 10);
        wide_button(r, ICON_UP, T("Open"), C_SURFACE2, C_TEXT, service_clicked, "open_cover");
        wide_button(r, ICON_STOP, T("Stop"), C_SURFACE2, C_TEXT, service_clicked, "stop_cover");
        wide_button(r, ICON_DOWN, T("Close"), C_SURFACE2, C_TEXT, service_clicked, "close_cover");
        break;
    }
    case DOM_MEDIA_PLAYER: {
        D.big = ui_label(D.body, &ui_f24, C_TEXT, "");
        lv_obj_set_width(D.big, INNER_W);
        lv_label_set_long_mode(D.big, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(D.big, LV_TEXT_ALIGN_CENTER, 0);
        D.big_sub = ui_label(D.body, &ui_f16, C_MUTED, "");
        lv_obj_t *r = row(D.body, 28);
        round_button(r, ICON_PREV, 68, C_SURFACE2, C_TEXT, service_clicked, "media_previous_track");
        D.play = round_button(r, ICON_PLAY, 92, C_MEDIA, C_BG, service_clicked, "media_play_pause");
        round_button(r, ICON_NEXT, 68, C_SURFACE2, C_TEXT, service_clicked, "media_next_track");
        add_slider(C_MEDIA, 0, 100, ICON_VOLUME);
        break;
    }
    case DOM_LOCK: {
        D.big = ui_label(D.body, &ui_f28, C_TEXT, "");
        lv_obj_t *r = row(D.body, 0);
        D.lock_btn = ui_button(r, ICON_UNLOCK, "", C_SURFACE2, C_TEXT);
        lv_obj_set_size(D.lock_btn, INNER_W, 72);
        D.lock_label = lv_obj_get_child(D.lock_btn, 1);
        lv_obj_add_event_cb(D.lock_btn, lock_clicked, LV_EVENT_CLICKED, NULL);
        break;
    }
    case DOM_VACUUM: {
        D.big = ui_label(D.body, &ui_f28, C_TEXT, "");
        lv_obj_t *r = row(D.body, 10);
        wide_button(r, ICON_PLAY, T("Start"), C_SURFACE2, C_TEXT, service_clicked, "start");
        wide_button(r, ICON_PAUSE, T("Pause"), C_SURFACE2, C_TEXT, service_clicked, "pause");
        wide_button(r, ICON_HOME, T("Dock"), C_SURFACE2, C_TEXT, service_clicked, "return_to_base");
        break;
    }
    case DOM_SENSOR:
    case DOM_BINARY_SENSOR:
        D.big = ui_label(D.body, &ui_f48, C_TEXT, "");
        D.big_sub = ui_label(D.body, &ui_f16, C_MUTED, "");
        break;
    default:  // switch, fan, input_boolean, scene, script
        build_toggle();
        break;
    }
    lv_obj_t *id = ui_label(D.body, &ui_f14, C_LINE, e->id);
    lv_obj_set_style_pad_top(id, 6, 0);
}

void detail_update(void)
{
    if (!detail_is_open()) {
        return;
    }
    const entity_t *e = cur();
    if (!e) {
        detail_close();
        return;
    }
    const uint32_t color = ui_entity_color(e);
    const bool active = ui_entity_active(e);
    char buf[96], t[16];

    lv_obj_set_style_bg_color(D.icon_bg, lv_color_hex(active ? color : C_SURFACE2), 0);
    lv_obj_set_style_text_color(D.icon, lv_color_hex(active ? C_BG : C_MUTED), 0);
    ui_set_text(D.icon, ui_entity_icon(e));
    ui_set_text(D.title, e->name);
    ui_entity_state(e, buf, sizeof(buf));
    if (e->area >= 0 && e->area < g_model->area_count) {
        char sub[128];
        snprintf(sub, sizeof(sub), "%s%s%s", g_model->area[e->area].name, buf[0] ? " \xc2\xb7 " : "", buf);
        ui_set_text(D.sub, sub);
    } else {
        ui_set_text(D.sub, buf);
    }

    const bool dragging = D.slider && lv_obj_has_state(D.slider, LV_STATE_PRESSED);
    switch (e->domain) {
    case DOM_LIGHT: {
        const bool on = model_is_on(e);
        const int pct = on && e->brightness >= 0 ? (int)lroundf(e->brightness / 2.55f) : 0;
        if (!dragging) {
            snprintf(buf, sizeof(buf), "%d%%", pct);
            ui_set_text(D.big, on ? buf : T("Off"));
            ui_set_text(D.slider_label, buf);
            lv_slider_set_value(D.slider, pct ? pct : 1, LV_ANIM_OFF);
        }
        ui_set_text(D.toggle_label, T(on ? "Turn off" : "Turn on"));
        lv_obj_set_style_bg_color(D.toggle, lv_color_hex(on ? C_SURFACE2 : C_LIGHT), 0);
        lv_obj_set_style_text_color(D.toggle, lv_color_hex(on ? C_TEXT : C_BG), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(D.toggle, 0), lv_color_hex(on ? C_TEXT : C_BG), 0);
        lv_obj_set_style_text_color(D.toggle_label, lv_color_hex(on ? C_TEXT : C_BG), 0);
        break;
    }
    case DOM_CLIMATE:
        if (!lv_timer_get_paused(D.temp_timer)) {
            break;  // user is still tapping +/-
        }
        D.pending_temp = NAN;
        ui_fmt_temp(e->target_temp, t, sizeof(t));
        ui_set_text(D.big, t);
        lv_obj_set_style_text_color(D.big, lv_color_hex(strcmp(e->state, "off") == 0 ? C_MUTED : color), 0);
        ui_fmt_temp(e->current_temp, t, sizeof(t));
        snprintf(buf, sizeof(buf), T("Now %s"), t);
        if (!isnan(e->humidity)) {
            char h[24];
            snprintf(h, sizeof(h), " \xc2\xb7 %d%%", (int)lroundf(e->humidity));
            strlcat(buf, h, sizeof(buf));
        }
        ui_set_text(D.big_sub, buf);
        for (int i = 0; i < 7; ++i) {
            if (D.modes[i]) {
                const bool sel = strcmp(e->state, k_modes[i]) == 0;
                lv_obj_set_style_bg_color(D.modes[i], lv_color_hex(sel ? color : C_SURFACE2), 0);
                lv_obj_set_style_text_color(lv_obj_get_child(D.modes[i], 0), lv_color_hex(sel ? C_BG : C_TEXT), 0);
            }
        }
        break;
    case DOM_COVER:
        if (!dragging) {
            const int pos = e->position >= 0 ? e->position : (model_is_on(e) ? 100 : 0);
            snprintf(buf, sizeof(buf), "%d%%", pos);
            ui_set_text(D.big, buf);
            if (D.slider) {
                ui_set_text(D.slider_label, buf);
                lv_slider_set_value(D.slider, pos, LV_ANIM_OFF);
            }
        }
        ui_entity_state(e, buf, sizeof(buf));
        ui_set_text(D.big_sub, buf);
        break;
    case DOM_MEDIA_PLAYER: {
        ui_set_text(D.big, e->media_title[0] ? e->media_title : e->name);
        ui_entity_state(e, buf, sizeof(buf));
        ui_set_text(D.big_sub, strcmp(e->state, "playing") == 0 ? T("Playing") : buf);
        ui_set_text(lv_obj_get_child(D.play, 0), strcmp(e->state, "playing") == 0 ? ICON_PAUSE : ICON_PLAY);
        if (!dragging && e->volume >= 0) {
            snprintf(buf, sizeof(buf), "%d%%", e->volume);
            ui_set_text(D.slider_label, buf);
            lv_slider_set_value(D.slider, e->volume, LV_ANIM_OFF);
        }
        break;
    }
    case DOM_LOCK: {
        const bool locked = strcmp(e->state, "locked") == 0;
        ui_entity_state(e, buf, sizeof(buf));
        ui_set_text(D.big, buf);
        lv_obj_set_style_text_color(D.big, lv_color_hex(locked ? C_OK : C_BAD), 0);
        const char *text = !locked ? T("Lock") : D.lock_armed ? T("Tap again to unlock") : T("Unlock");
        ui_set_text(D.lock_label, text);
        ui_set_text(lv_obj_get_child(D.lock_btn, 0), locked ? ICON_UNLOCK : ICON_LOCK);
        const uint32_t bg = D.lock_armed ? C_BAD : C_SURFACE2;
        lv_obj_set_style_bg_color(D.lock_btn, lv_color_hex(bg), 0);
        break;
    }
    case DOM_VACUUM:
        ui_entity_state(e, buf, sizeof(buf));
        ui_set_text(D.big, buf);
        break;
    case DOM_SENSOR:
    case DOM_BINARY_SENSOR:
        if (!ui_entity_value(e, buf, sizeof(buf))) {
            ui_entity_state(e, buf, sizeof(buf));
        }
        ui_set_text(D.big, buf);
        lv_obj_set_style_text_color(D.big, lv_color_hex(color), 0);
        ui_entity_state(e, buf, sizeof(buf));
        ui_set_text(D.big_sub, e->domain == DOM_SENSOR ? buf : "");
        break;
    default:
        if (D.toggle) {
            const bool action = e->domain == DOM_SCENE || e->domain == DOM_SCRIPT;
            const bool on = model_is_on(e);
            ui_set_text(D.toggle_label, action ? T("Activate") : T(on ? "Turn off" : "Turn on"));
            const bool hi = action || !on;
            lv_obj_set_style_bg_color(D.toggle, lv_color_hex(hi ? C_ACCENT : C_SURFACE2), 0);
        }
        break;
    }
}

static void create(void)
{
    D.backdrop = ui_box(lv_layer_top(), SCR_W, SCR_H, 0x000000, 0);
    lv_obj_set_style_bg_opa(D.backdrop, LV_OPA_60, 0);
    lv_obj_add_flag(D.backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(D.backdrop, backdrop_clicked, LV_EVENT_CLICKED, NULL);

    D.sheet = ui_box(D.backdrop, SHEET_W, LV_SIZE_CONTENT, C_SURFACE, 32);
    lv_obj_add_flag(D.sheet, LV_OBJ_FLAG_CLICKABLE);  // swallow clicks
    lv_obj_set_style_pad_all(D.sheet, 24, 0);
    lv_obj_set_style_pad_bottom(D.sheet, 24 + 32, 0);
    lv_obj_align(D.sheet, LV_ALIGN_BOTTOM_MID, 0, 32);  // hide the bottom radius
    lv_obj_set_flex_flow(D.sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(D.sheet, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(D.sheet, 18, 0);

    lv_obj_t *grab = ui_box(D.sheet, 44, 5, C_LINE, 3);
    lv_obj_set_style_margin_top(grab, -10, 0);

    lv_obj_t *head = lv_obj_create(D.sheet);
    lv_obj_remove_style_all(head);
    lv_obj_set_size(head, INNER_W, 60);
    D.icon_bg = ui_box(head, 56, 56, C_SURFACE2, LV_RADIUS_CIRCLE);
    lv_obj_align(D.icon_bg, LV_ALIGN_LEFT_MID, 0, 0);
    D.icon = ui_icon(D.icon_bg, ICON_HOME, false, C_MUTED);
    lv_obj_center(D.icon);
    D.title = ui_label(head, &ui_f24, C_TEXT, "");
    lv_obj_set_width(D.title, INNER_W - 140);
    lv_label_set_long_mode(D.title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(D.title, 72, 2);
    D.sub = ui_label(head, &ui_f16, C_MUTED, "");
    lv_obj_set_width(D.sub, INNER_W - 140);
    lv_label_set_long_mode(D.sub, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(D.sub, 72, 34);
    lv_obj_t *x = ui_box(head, 44, 44, C_SURFACE2, LV_RADIUS_CIRCLE);
    lv_obj_add_flag(x, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(x, 10);
    lv_obj_align(x, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_center(ui_icon(x, ICON_TIMES, false, C_MUTED));
    lv_obj_add_event_cb(x, close_clicked, LV_EVENT_CLICKED, NULL);

    D.body = lv_obj_create(D.sheet);
    lv_obj_remove_style_all(D.body);
    lv_obj_set_size(D.body, INNER_W, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(D.body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(D.body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(D.body, 16, 0);
    lv_obj_set_style_pad_top(D.body, 8, 0);
    lv_obj_remove_flag(D.body, LV_OBJ_FLAG_SCROLLABLE);

    D.temp_timer = lv_timer_create(temp_send, 700, NULL);
    lv_timer_pause(D.temp_timer);
    D.lock_timer = lv_timer_create(lock_disarm, 4000, NULL);
    lv_timer_pause(D.lock_timer);
    lv_obj_add_flag(D.backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void slide_cb(void *obj, int32_t v) { lv_obj_set_style_translate_y(obj, v, 0); }

void detail_open(const char *entity_id)
{
    if (!D.backdrop) {
        create();
    }
    const int i = model_find(g_model, entity_id);
    if (i < 0) {
        return;
    }
    strlcpy(D.id, entity_id, sizeof(D.id));
    D.domain = g_model->ent[i].domain;
    D.lock_armed = false;
    build_body(&g_model->ent[i]);
    lv_obj_remove_flag(D.backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(D.backdrop);
    detail_update();

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, D.sheet);
    lv_anim_set_exec_cb(&a, slide_cb);
    lv_anim_set_values(&a, 480, 0);
    lv_anim_set_duration(&a, 220);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

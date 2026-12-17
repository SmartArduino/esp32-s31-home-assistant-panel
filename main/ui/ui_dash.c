// SPDX-License-Identifier: Apache-2.0
// Dashboard: clock + weather header, room chips, scenes, and a tile per entity.
#include "ui.h"
#include "ui_common.h"

#include <stdio.h>
#include <string.h>

#define TILE_W  210
#define TILE_H  112
#define PAD     24
#define GAP     12
#define TOP     232

typedef struct {
    lv_obj_t *obj, *icon_bg, *icon, *value, *name, *state;
    int idx;                 // entity index in g_model at build time
    char id[64];
} tile_t;

static lv_obj_t *s_scr, *s_time, *s_date, *s_summary, *s_wx_icon, *s_wx_temp, *s_wx_text, *s_badge;
static lv_obj_t *s_chips, *s_content;
static tile_t *s_tiles;
static int s_tile_count;
static int s_filter = DASH_ALL;

// Tile order inside a room
static const uint8_t k_order[] = {
    DOM_LIGHT, DOM_CLIMATE, DOM_COVER, DOM_MEDIA_PLAYER, DOM_FAN, DOM_SWITCH, DOM_INPUT_BOOLEAN,
    DOM_LOCK, DOM_VACUUM, DOM_SENSOR, DOM_BINARY_SENSOR,
};

// ---------------------------------------------------------------------------
// tiles

static const entity_t *tile_entity(tile_t *t)
{
    if (t->idx >= 0 && t->idx < g_model->count && strcmp(g_model->ent[t->idx].id, t->id) == 0) {
        return &g_model->ent[t->idx];
    }
    t->idx = model_find(g_model, t->id);
    return t->idx >= 0 ? &g_model->ent[t->idx] : NULL;
}

static void tile_refresh(tile_t *t)
{
    const entity_t *e = tile_entity(t);
    if (!e) {
        return;
    }
    const uint32_t color = ui_entity_color(e);
    const bool active = ui_entity_active(e);
    const bool sensor = e->domain == DOM_SENSOR;
    char buf[64];

    if (sensor) {
        lv_obj_set_style_bg_color(t->obj, lv_color_hex(C_SURFACE), 0);
        lv_obj_set_style_bg_color(t->icon_bg, lv_color_mix(lv_color_hex(color), lv_color_hex(C_SURFACE), 60), 0);
        lv_obj_set_style_text_color(t->icon, lv_color_hex(color), 0);
    } else if (active) {
        lv_obj_set_style_bg_color(t->obj, lv_color_mix(lv_color_hex(color), lv_color_hex(C_SURFACE), 46), 0);
        lv_obj_set_style_bg_color(t->icon_bg, lv_color_hex(color), 0);
        lv_obj_set_style_text_color(t->icon, lv_color_hex(C_BG), 0);
    } else {
        lv_obj_set_style_bg_color(t->obj, lv_color_hex(C_SURFACE), 0);
        lv_obj_set_style_bg_color(t->icon_bg, lv_color_hex(C_SURFACE2), 0);
        lv_obj_set_style_text_color(t->icon, lv_color_hex(e->available ? C_MUTED : C_LINE), 0);
    }
    ui_set_text(t->icon, ui_entity_icon(e));
    ui_set_text(t->name, e->name);
    lv_obj_set_style_text_color(t->name, lv_color_hex(e->available ? C_TEXT : C_MUTED), 0);
    ui_entity_state(e, buf, sizeof(buf));
    ui_set_text(t->state, buf);
    if (ui_entity_value(e, buf, sizeof(buf))) {
        ui_set_text(t->value, buf);
        lv_obj_set_style_text_font(t->value, strlen(buf) > 6 ? &ui_f20 : &ui_f24, 0);
        ui_hide(t->value, false);
    } else {
        ui_hide(t->value, true);
    }
}

static void tile_event(lv_event_t *ev)
{
    tile_t *t = lv_event_get_user_data(ev);
    const entity_t *e = tile_entity(t);
    if (!e) {
        return;
    }
    if (lv_event_get_code(ev) == LV_EVENT_LONG_PRESSED || !ui_entity_tap(e)) {
        detail_open(t->id);
    }
}

static void tile_create(lv_obj_t *parent, int idx)
{
    tile_t *t = &s_tiles[s_tile_count++];
    memset(t, 0, sizeof(*t));
    t->idx = idx;
    strlcpy(t->id, g_model->ent[idx].id, sizeof(t->id));

    t->obj = ui_box(parent, TILE_W, TILE_H, C_SURFACE, 22);
    lv_obj_add_flag(t->obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_transform_scale(t->obj, 244, LV_STATE_PRESSED);
    lv_obj_set_style_transform_pivot_x(t->obj, TILE_W / 2, 0);
    lv_obj_set_style_transform_pivot_y(t->obj, TILE_H / 2, 0);
    lv_obj_add_event_cb(t->obj, tile_event, LV_EVENT_SHORT_CLICKED, t);
    lv_obj_add_event_cb(t->obj, tile_event, LV_EVENT_LONG_PRESSED, t);

    t->icon_bg = ui_box(t->obj, 44, 44, C_SURFACE2, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(t->icon_bg, 14, 14);
    t->icon = ui_icon(t->icon_bg, ICON_HOME, false, C_MUTED);
    lv_obj_center(t->icon);

    t->value = ui_label(t->obj, &ui_f24, C_TEXT, "");
    lv_obj_align(t->value, LV_ALIGN_TOP_RIGHT, -16, 22);

    t->name = ui_label(t->obj, &ui_f16, C_TEXT, "");
    lv_obj_set_width(t->name, TILE_W - 32);
    lv_label_set_long_mode(t->name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(t->name, 16, 64);

    t->state = ui_label(t->obj, &ui_f14, C_MUTED, "");
    lv_obj_set_width(t->state, TILE_W - 32);
    lv_label_set_long_mode(t->state, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(t->state, 16, 86);

    tile_refresh(t);
}

// ---------------------------------------------------------------------------
// content

static lv_obj_t *grid_create(lv_obj_t *parent)
{
    lv_obj_t *g = lv_obj_create(parent);
    lv_obj_remove_style_all(g);
    lv_obj_set_size(g, SCR_W - 2 * PAD, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(g, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(g, GAP, 0);
    lv_obj_set_style_pad_column(g, GAP, 0);
    lv_obj_remove_flag(g, LV_OBJ_FLAG_SCROLLABLE);
    return g;
}

static bool in_filter(const entity_t *e, int area)
{
    return e->shown && e->domain != DOM_SCENE && e->domain != DOM_SCRIPT && e->domain != DOM_WEATHER &&
           e->area == area;
}

static int add_area(int area, const char *title)
{
    int count = 0;
    for (int i = 0; i < g_model->count; ++i) {
        count += in_filter(&g_model->ent[i], area);
    }
    if (!count) {
        return 0;
    }
    if (title) {
        lv_obj_t *h = ui_label(s_content, &ui_f20, C_TEXT, title);
        lv_obj_set_style_pad_top(h, 10, 0);
    }
    lv_obj_t *grid = grid_create(s_content);
    for (size_t o = 0; o < sizeof(k_order); ++o) {
        for (int i = 0; i < g_model->count && s_tile_count < MODEL_MAX_ENTITIES; ++i) {
            const entity_t *e = &g_model->ent[i];
            if (e->domain == k_order[o] && in_filter(e, area)) {
                tile_create(grid, i);
            }
        }
    }
    return count;
}

static void scene_clicked(lv_event_t *ev)
{
    const int idx = (int)(intptr_t)lv_event_get_user_data(ev);
    if (idx < 0 || idx >= g_model->count) {
        return;
    }
    const entity_t *e = &g_model->ent[idx];
    ui_call(model_domain_name((ent_domain_t)e->domain), "turn_on", e->id, NULL);
    char buf[96];
    snprintf(buf, sizeof(buf), T("%s activated"), e->name);
    ui_toast(buf);
}

static void add_scenes(void)
{
    lv_obj_t *row = NULL;
    for (int i = 0; i < g_model->count; ++i) {
        const entity_t *e = &g_model->ent[i];
        if ((e->domain != DOM_SCENE && e->domain != DOM_SCRIPT) || !e->shown) {
            continue;
        }
        if (!row) {
            row = lv_obj_create(s_content);
            lv_obj_remove_style_all(row);
            lv_obj_set_size(row, SCR_W, 60);
            lv_obj_set_style_margin_left(row, -PAD, 0);
            lv_obj_set_style_pad_hor(row, PAD, 0);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(row, 10, 0);
            lv_obj_set_scroll_dir(row, LV_DIR_HOR);
            lv_obj_set_scrollbar_mode(row, LV_SCROLLBAR_MODE_OFF);
        }
        lv_obj_t *b = ui_button(row, e->domain == DOM_SCENE ? ICON_SCENE : ICON_SCRIPT, e->name, C_SURFACE, C_TEXT);
        lv_obj_set_height(b, 52);
        lv_obj_set_style_radius(b, 26, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(b, 0), lv_color_hex(C_ACCENT), 0);
        lv_obj_set_style_text_font(lv_obj_get_child(b, 1), &ui_f16, 0);
        lv_obj_add_flag(b, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
        lv_obj_add_event_cb(b, scene_clicked, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
}

static void build_content(void)
{
    lv_obj_clean(s_content);
    s_tile_count = 0;
    if (!g_model->count) {
        lv_obj_t *l = ui_label(s_content, &ui_f20, C_MUTED, T("No devices yet"));
        lv_obj_set_style_pad_top(l, 40, 0);
        return;
    }
    if (s_filter == DASH_ALL) {
        add_scenes();
        for (int a = 0; a < g_model->area_count; ++a) {
            add_area(a, g_model->area[a].name);
        }
        add_area(-1, T("Other"));
    } else {
        add_area(s_filter, NULL);
    }
    lv_obj_scroll_to_y(s_content, 0, LV_ANIM_OFF);
}

// ---------------------------------------------------------------------------
// chips

static void style_chips(void)
{
    const uint32_t n = lv_obj_get_child_count(s_chips);
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *c = lv_obj_get_child(s_chips, (int32_t)i);
        const bool sel = (int)(intptr_t)lv_obj_get_user_data(c) == s_filter;
        lv_obj_set_style_bg_color(c, lv_color_hex(sel ? C_TEXT : C_SURFACE), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(c, 0), lv_color_hex(sel ? C_BG : C_TEXT), 0);
    }
}

static void chip_clicked(lv_event_t *ev)
{
    dash_set_filter((int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(ev)));
}

static void add_chip(const char *text, int filter)
{
    lv_obj_t *c = ui_box(s_chips, LV_SIZE_CONTENT, 44, C_SURFACE, 22);
    lv_obj_set_style_pad_hor(c, 20, 0);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_set_user_data(c, (void *)(intptr_t)filter);
    lv_obj_t *l = ui_label(c, &ui_f16, C_TEXT, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(c, chip_clicked, LV_EVENT_CLICKED, NULL);
}

static int area_entities(int area)
{
    int n = 0;
    for (int i = 0; i < g_model->count; ++i) {
        n += in_filter(&g_model->ent[i], area);
    }
    return n;
}

static void build_chips(void)
{
    lv_obj_clean(s_chips);
    add_chip(T("Home"), DASH_ALL);
    bool filter_ok = s_filter == DASH_ALL;
    for (int a = 0; a < g_model->area_count; ++a) {
        if (area_entities(a)) {
            add_chip(g_model->area[a].name, a);
            filter_ok |= s_filter == a;
        }
    }
    if (area_entities(-1) && g_model->area_count) {
        add_chip(T("Other"), DASH_OTHER);
        filter_ok |= s_filter == DASH_OTHER;
    }
    if (!filter_ok) {
        s_filter = DASH_ALL;
    }
    style_chips();
}

void dash_set_filter(int filter)
{
    s_filter = filter;
    style_chips();
    build_content();
    const uint32_t n = lv_obj_get_child_count(s_chips);
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *c = lv_obj_get_child(s_chips, (int32_t)i);
        if ((int)(intptr_t)lv_obj_get_user_data(c) == filter) {
            lv_obj_scroll_to_view(c, LV_ANIM_ON);
        }
    }
}

void ui_dash_filter(int filter) { dash_set_filter(filter); }

// ---------------------------------------------------------------------------
// header

static void header_refresh(void)
{
    char buf[96];
    struct tm tm;
    if (ui_localtime(&tm)) {
        snprintf(buf, sizeof(buf), "%02d:%02d", tm.tm_hour, tm.tm_min);
        ui_set_text(s_time, buf);
        ui_fmt_date(&tm, buf, sizeof(buf));
        ui_set_text(s_date, buf);
    } else {
        ui_set_text(s_time, "--:--");
        ui_set_text(s_date, T("Waiting for network time"));
    }

    const entity_t *wx = ui_weather();
    if (wx) {
        ui_set_text(s_wx_icon, ui_weather_icon(wx->state));
        ui_fmt_temp(wx->current_temp, buf, sizeof(buf));
        ui_set_text(s_wx_temp, buf);
        ui_set_text(s_wx_text, T(ui_weather_text(wx->state)));
    }
    ui_hide(s_wx_icon, !wx);
    ui_hide(s_wx_temp, !wx);
    ui_hide(s_wx_text, !wx);

    ui_home_summary(buf, sizeof(buf));
    ui_set_text(s_summary, buf);

    // Connection badge once the dashboard is up but Home Assistant is gone.
    const bool problem = !g_status.demo && g_status.ha != HA_READY;
    if (g_status.demo) {
        ui_set_text(lv_obj_get_child(s_badge, 0), T("Demo"));
        lv_obj_set_style_bg_color(s_badge, lv_color_hex(0x2B3550), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(s_badge, 0), lv_color_hex(C_ACCENT), 0);
    } else if (problem) {
        ui_set_text(lv_obj_get_child(s_badge, 0), T("Reconnecting..."));
        lv_obj_set_style_bg_color(s_badge, lv_color_hex(0x40291E), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(s_badge, 0), lv_color_hex(C_HEAT), 0);
    }
    ui_hide(s_badge, !(g_status.demo || problem));
}

static void gear_clicked(lv_event_t *ev) { settings_open(); }

void dash_create(lv_obj_t *scr)
{
    s_scr = scr;
    s_tiles = lv_malloc(sizeof(tile_t) * MODEL_MAX_ENTITIES);

    s_time = ui_label(scr, &font_clock_96, C_TEXT, "--:--");
    lv_obj_set_pos(s_time, 18, -14);
    s_date = ui_label(scr, &ui_f20, C_MUTED, "");
    lv_obj_set_pos(s_date, PAD, 96);
    s_summary = ui_label(scr, &ui_f16, C_TEXT, "");
    lv_obj_set_pos(s_summary, PAD, 128);

    lv_obj_t *wx = lv_obj_create(scr);
    lv_obj_remove_style_all(wx);
    lv_obj_set_size(wx, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(wx, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(wx, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(wx, 12, 0);
    lv_obj_align(wx, LV_ALIGN_TOP_RIGHT, -PAD, 26);
    s_wx_icon = ui_icon(wx, ICON_CLOUD, true, C_LIGHT);
    s_wx_temp = ui_label(wx, &ui_f40, C_TEXT, "");
    s_wx_text = ui_label(scr, &ui_f16, C_MUTED, "");
    lv_obj_align(s_wx_text, LV_ALIGN_TOP_RIGHT, -PAD, 78);

    lv_obj_t *gear = ui_box(scr, 48, 48, C_SURFACE, LV_RADIUS_CIRCLE);
    lv_obj_add_flag(gear, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(gear, 10);
    lv_obj_align(gear, LV_ALIGN_TOP_RIGHT, -PAD, 112);
    lv_obj_center(ui_icon(gear, ICON_COG, false, C_MUTED));
    lv_obj_add_event_cb(gear, gear_clicked, LV_EVENT_CLICKED, NULL);

    s_badge = ui_box(scr, LV_SIZE_CONTENT, 30, C_SURFACE, 15);
    lv_obj_set_style_pad_hor(s_badge, 12, 0);
    lv_obj_center(ui_label(s_badge, &ui_f14, C_ACCENT, ""));
    lv_obj_align(s_badge, LV_ALIGN_TOP_RIGHT, -PAD - 60, 121);
    lv_obj_add_flag(s_badge, LV_OBJ_FLAG_HIDDEN);

    s_chips = lv_obj_create(scr);
    lv_obj_remove_style_all(s_chips);
    lv_obj_set_size(s_chips, SCR_W, 56);
    lv_obj_set_pos(s_chips, 0, 170);
    lv_obj_set_style_pad_hor(s_chips, PAD, 0);
    lv_obj_set_flex_flow(s_chips, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_chips, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_chips, 8, 0);
    lv_obj_set_scroll_dir(s_chips, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(s_chips, LV_SCROLLBAR_MODE_OFF);

    s_content = lv_obj_create(scr);
    lv_obj_remove_style_all(s_content);
    lv_obj_set_size(s_content, SCR_W, SCR_H - TOP);
    lv_obj_set_pos(s_content, 0, TOP);
    lv_obj_set_style_pad_hor(s_content, PAD, 0);
    lv_obj_set_style_pad_top(s_content, 4, 0);
    lv_obj_set_style_pad_bottom(s_content, 28, 0);
    lv_obj_set_style_pad_row(s_content, GAP, 0);
    lv_obj_set_flex_flow(s_content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_content, LV_SCROLLBAR_MODE_OFF);

    header_refresh();
}

void dash_rebuild(void)
{
    build_chips();
    build_content();
    header_refresh();
}

void dash_update(void)
{
    for (int i = 0; i < s_tile_count; ++i) {
        tile_refresh(&s_tiles[i]);
    }
    header_refresh();
}

void dash_tick(void) { header_refresh(); }

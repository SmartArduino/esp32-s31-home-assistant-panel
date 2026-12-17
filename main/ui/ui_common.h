// SPDX-License-Identifier: Apache-2.0
// Shared UI bits: palette, fonts, helpers and how each entity is presented.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <time.h>
#include "lvgl.h"
#include "model.h"
#include "status.h"
#include "icons.h"

#define SCR_W 480
#define SCR_H 854

#define C_BG       0x0E1116
#define C_SURFACE  0x171B22
#define C_SURFACE2 0x222833
#define C_LINE     0x2A303B
#define C_TEXT     0xEEF1F5
#define C_MUTED    0x8A93A3
#define C_ACCENT   0x4F8CFF
#define C_LIGHT    0xFFC145
#define C_HEAT     0xFF8A4C
#define C_COOL     0x4DB5FF
#define C_COVER    0x9B8CFF
#define C_MEDIA    0xFF6FAE
#define C_OK       0x3DD68C
#define C_BAD      0xFF5C5C

// Montserrat + typographic extras (°, ·, …) + GB2312 Chinese fallback
extern lv_font_t ui_f14, ui_f16, ui_f20, ui_f24, ui_f28, ui_f40, ui_f48;
LV_FONT_DECLARE(font_icons_24);
LV_FONT_DECLARE(font_icons_40);
LV_FONT_DECLARE(font_clock_96);
LV_FONT_DECLARE(font_clock_150);
void ui_fonts_init(void);

// Language: English strings are the keys, T() returns the Chinese text when g_zh is set
extern bool g_zh;
const char *T(const char *en);

// Snapshot the UI works from (copied in ui_update)
extern app_status_t g_status;
extern model_t *g_model;

lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *f, uint32_t color, const char *text);
lv_obj_t *ui_box(lv_obj_t *parent, int32_t w, int32_t h, uint32_t color, int32_t radius);
lv_obj_t *ui_icon(lv_obj_t *parent, const char *icon, bool big, uint32_t color);
lv_obj_t *ui_button(lv_obj_t *parent, const char *icon, const char *text, uint32_t bg, uint32_t fg);
lv_obj_t *ui_slider(lv_obj_t *parent, int32_t w, uint32_t color);
void ui_set_text(lv_obj_t *l, const char *text);
void ui_hide(lv_obj_t *o, bool hidden);

const char *ui_entity_icon(const entity_t *e);
uint32_t ui_entity_color(const entity_t *e);
bool ui_entity_active(const entity_t *e);
void ui_entity_state(const entity_t *e, char *buf, size_t n);
bool ui_entity_value(const entity_t *e, char *buf, size_t n);
void ui_fmt_temp(float t, char *buf, size_t n);
const char *ui_weather_icon(const char *condition);
const char *ui_weather_text(const char *condition);
const entity_t *ui_weather(void);
void ui_home_summary(char *buf, size_t n);
bool ui_localtime(struct tm *out);
void ui_fmt_date(const struct tm *tm, char *buf, size_t n);

/** Run the tap action for an entity; returns false if it needs the detail sheet. */
bool ui_entity_tap(const entity_t *e);
void ui_call(const char *domain, const char *service, const char *entity_id, const char *data_json);
void ui_toast(const char *text);

// dashboard (ui_dash.c)
void dash_create(lv_obj_t *scr);
void dash_rebuild(void);
void dash_update(void);
void dash_tick(void);
// entity detail sheet (ui_detail.c)
void detail_open(const char *entity_id);
void detail_update(void);
void detail_close(void);
bool detail_is_open(void);
// setup, connection and settings screens (ui_setup.c)
void setup_create(lv_obj_t *scr);
void setup_update(void);
void settings_open(void);
void settings_update(void);
bool settings_is_open(void);
// dashboard filter (ui_dash.c)
void dash_set_filter(int filter);

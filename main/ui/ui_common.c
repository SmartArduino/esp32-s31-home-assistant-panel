// SPDX-License-Identifier: Apache-2.0
#include "ui_common.h"
#include "platform.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

LV_FONT_DECLARE(font_noto_sc_16);
LV_FONT_DECLARE(font_noto_sc_22);
LV_FONT_DECLARE(font_extra_16);
LV_FONT_DECLARE(font_extra_20);
LV_FONT_DECLARE(font_extra_28);
LV_FONT_DECLARE(font_extra_40);

lv_font_t ui_f14, ui_f16, ui_f20, ui_f24, ui_f28, ui_f40, ui_f48;
static lv_font_t s_ex16, s_ex20, s_ex28, s_ex40, s_cjk22;

app_status_t g_status;
model_t *g_model;
bool g_zh;

void ui_fonts_init(void)
{
    s_ex16 = font_extra_16;
    s_ex20 = font_extra_20;
    s_ex28 = font_extra_28;
    s_ex40 = font_extra_40;
    // Large text: Montserrat -> extras -> 22 px Chinese subset -> 16 px GB2312
    s_cjk22 = font_noto_sc_22;
    s_cjk22.fallback = &font_noto_sc_16;
    s_ex16.fallback = &font_noto_sc_16;
    s_ex20.fallback = s_ex28.fallback = s_ex40.fallback = &s_cjk22;
    ui_f14 = lv_font_montserrat_14;
    ui_f14.fallback = &s_ex16;
    ui_f16 = lv_font_montserrat_16;
    ui_f16.fallback = &s_ex16;
    ui_f20 = lv_font_montserrat_20;
    ui_f20.fallback = &s_ex20;
    ui_f24 = lv_font_montserrat_24;
    ui_f24.fallback = &s_ex20;
    ui_f28 = lv_font_montserrat_28;
    ui_f28.fallback = &s_ex28;
    ui_f40 = lv_font_montserrat_40;
    ui_f40.fallback = &s_ex40;
    ui_f48 = lv_font_montserrat_48;
    ui_f48.fallback = &s_ex40;
}

// ---------------------------------------------------------------------------
// widgets

lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *f, uint32_t color, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, text ? text : "");
    return l;
}

lv_obj_t *ui_box(lv_obj_t *parent, int32_t w, int32_t h, uint32_t color, int32_t radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

lv_obj_t *ui_icon(lv_obj_t *parent, const char *icon, bool big, uint32_t color)
{
    return ui_label(parent, big ? &font_icons_40 : &font_icons_24, color, icon);
}

lv_obj_t *ui_button(lv_obj_t *parent, const char *icon, const char *text, uint32_t bg, uint32_t fg)
{
    lv_obj_t *b = ui_box(parent, LV_SIZE_CONTENT, 56, bg, 18);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_hor(b, 18, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 10, 0);
    lv_obj_set_style_transform_scale(b, 240, LV_STATE_PRESSED);
    lv_obj_set_style_transform_pivot_x(b, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(b, lv_pct(50), 0);
    lv_obj_set_style_opa(b, LV_OPA_40, LV_STATE_DISABLED);
    if (icon) {
        ui_icon(b, icon, false, fg);
    }
    if (text) {
        ui_label(b, &ui_f20, fg, text);
    }
    return b;
}

lv_obj_t *ui_slider(lv_obj_t *parent, int32_t w, uint32_t color)
{
    lv_obj_t *s = lv_slider_create(parent);
    lv_obj_set_size(s, w, 56);
    lv_obj_set_style_radius(s, 18, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s, lv_color_hex(C_SURFACE2), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(s, 18, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, lv_color_hex(color), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s, 0, LV_PART_KNOB);
    lv_obj_set_ext_click_area(s, 12);
    return s;
}

void ui_set_text(lv_obj_t *l, const char *text)
{
    const char *cur = lv_label_get_text(l);
    if (!cur || strcmp(cur, text) != 0) {
        lv_label_set_text(l, text);
    }
}

void ui_hide(lv_obj_t *o, bool hidden)
{
    if (hidden) {
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
}

// ---------------------------------------------------------------------------
// entity presentation

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

const char *ui_entity_icon(const entity_t *e)
{
    const char *c = e->device_class;
    const bool on = model_is_on(e) || is(e->state, "on");
    switch (e->domain) {
    case DOM_LIGHT:
        return ICON_BULB;
    case DOM_SWITCH:
        return is(c, "outlet") ? ICON_PLUG : ICON_POWER;
    case DOM_FAN:
        return ICON_FAN;
    case DOM_INPUT_BOOLEAN:
        return ICON_TOGGLE;
    case DOM_CLIMATE:
        return is(e->hvac_action, "heating") ? ICON_FIRE : is(e->hvac_action, "cooling") ? ICON_SNOW : ICON_THERMO;
    case DOM_COVER:
        if (is(c, "garage")) return ICON_CAR;
        if (is(c, "door") || is(c, "gate")) return on ? ICON_DOOR_OPEN : ICON_DOOR;
        if (is(c, "window")) return ICON_WINDOW;
        return ICON_BLINDS;
    case DOM_MEDIA_PLAYER:
        return is(c, "speaker") || is(c, "receiver") ? ICON_MUSIC : ICON_TV;
    case DOM_LOCK:
        return is(e->state, "locked") ? ICON_LOCK : ICON_UNLOCK;
    case DOM_VACUUM:
        return ICON_ROBOT;
    case DOM_SENSOR:
        if (is(c, "temperature")) return ICON_THERMO;
        if (is(c, "humidity")) return ICON_DROP;
        if (is(c, "power")) return ICON_BOLT;
        if (is(c, "energy") || is(c, "pressure")) return ICON_GAUGE;
        if (is(c, "illuminance")) return ICON_SUN;
        if (is(c, "carbon_dioxide")) return ICON_LEAF;
        if (c[0]) return ICON_FOG;
        return ICON_EYE;
    case DOM_BINARY_SENSOR:
        if (is(c, "door") || is(c, "garage_door") || is(c, "opening")) return on ? ICON_DOOR_OPEN : ICON_DOOR;
        if (is(c, "window")) return ICON_WINDOW;
        if (is(c, "motion") || is(c, "occupancy") || is(c, "presence")) return ICON_WALK;
        if (is(c, "moisture")) return ICON_WATER;
        if (is(c, "smoke") || is(c, "gas") || is(c, "carbon_monoxide")) return ICON_FIRE;
        return ICON_BELL;
    case DOM_SCENE:
        return ICON_SCENE;
    case DOM_SCRIPT:
        return ICON_SCRIPT;
    default:
        return ICON_HOME;
    }
}

uint32_t ui_entity_color(const entity_t *e)
{
    const char *c = e->device_class;
    switch (e->domain) {
    case DOM_LIGHT:
        return C_LIGHT;
    case DOM_CLIMATE:
        if (is(e->hvac_action, "cooling") || is(e->state, "cool")) return C_COOL;
        if (is(e->state, "off")) return C_MUTED;
        return C_HEAT;
    case DOM_COVER:
        return C_COVER;
    case DOM_MEDIA_PLAYER:
        return C_MEDIA;
    case DOM_LOCK:
        return is(e->state, "locked") ? C_OK : C_BAD;
    case DOM_VACUUM:
        return C_OK;
    case DOM_SENSOR:
        if (is(c, "temperature")) return C_HEAT;
        if (is(c, "humidity")) return C_COOL;
        if (is(c, "power") || is(c, "energy") || is(c, "illuminance")) return C_LIGHT;
        return C_OK;
    case DOM_BINARY_SENSOR:
        if (is(c, "smoke") || is(c, "gas") || is(c, "moisture") || is(c, "carbon_monoxide")) return C_BAD;
        return C_LIGHT;
    default:
        return C_ACCENT;
    }
}

bool ui_entity_active(const entity_t *e)
{
    if (!e->available) {
        return false;
    }
    if (e->domain == DOM_SENSOR) {
        return true;  // always shows its colour
    }
    if (e->domain == DOM_LOCK) {
        return true;  // green when locked, red when not
    }
    return model_is_on(e);
}

static void pretty(const char *s, char *buf, size_t n)
{
    strlcpy(buf, s, n);
    for (char *p = buf; *p; ++p) {
        if (*p == '_') {
            *p = ' ';
        }
    }
    if (buf[0] >= 'a' && buf[0] <= 'z') {
        buf[0] = (char)(buf[0] - 'a' + 'A');
    }
    const char *tr = T(buf);
    if (tr != buf) {
        strlcpy(buf, tr, n);
    }
}

void ui_fmt_temp(float t, char *buf, size_t n)
{
    if (isnan(t)) {
        strlcpy(buf, "--\xc2\xb0", n);
    } else if (fabsf(t - roundf(t)) < 0.05f) {
        snprintf(buf, n, "%d\xc2\xb0", (int)lroundf(t));
    } else {
        snprintf(buf, n, "%.1f\xc2\xb0", (double)t);
    }
}

static const char *sensor_label(const char *c)
{
    static const char *const map[][2] = {
        {"temperature", "Temperature"}, {"humidity", "Humidity"}, {"power", "Power"},
        {"energy", "Energy"}, {"illuminance", "Light level"}, {"carbon_dioxide", "CO2"},
        {"pm25", "PM2.5"}, {"pm10", "PM10"}, {"volatile_organic_compounds", "VOC"},
        {"aqi", "Air quality"}, {"pressure", "Pressure"},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); ++i) {
        if (is(c, map[i][0])) {
            return map[i][1];
        }
    }
    return "";
}

void ui_entity_state(const entity_t *e, char *buf, size_t n)
{
    const char *s = e->state;
    const char *c = e->device_class;
    char t[16];
    if (!e->available) {
        strlcpy(buf, T("Unavailable"), n);
        return;
    }
    switch (e->domain) {
    case DOM_COVER:
        if (is(s, "open") && e->position > 0 && e->position < 100) {
            snprintf(buf, n, T("Open \xc2\xb7 %d%%"), e->position);
        } else {
            pretty(s, buf, n);
        }
        return;
    case DOM_CLIMATE:
        ui_fmt_temp(e->target_temp, t, sizeof(t));
        if (is(s, "off")) {
            strlcpy(buf, T("Off"), n);
        } else if (is(e->hvac_action, "heating")) {
            snprintf(buf, n, T("Heating to %s"), t);
        } else if (is(e->hvac_action, "cooling")) {
            snprintf(buf, n, T("Cooling to %s"), t);
        } else {
            char mode[24];
            pretty(s, mode, sizeof(mode));
            snprintf(buf, n, "%s \xc2\xb7 %s", mode, t);  // mode is already translated
        }
        return;
    case DOM_MEDIA_PLAYER:
        if (is(s, "playing") && e->media_title[0]) {
            strlcpy(buf, e->media_title, n);
        } else {
            pretty(s, buf, n);
        }
        return;
    case DOM_SENSOR: {
        const char *label = sensor_label(c);
        strlcpy(buf, strcmp(T(label), e->name) == 0 || strcmp(label, e->name) == 0 ? "" : T(label), n);
        return;
    }
    case DOM_BINARY_SENSOR: {
        const bool on = is(s, "on");
        if (is(c, "door") || is(c, "window") || is(c, "opening") || is(c, "garage_door")) {
            strlcpy(buf, T(on ? "Open" : "Closed"), n);
        } else if (is(c, "moisture")) {
            strlcpy(buf, T(on ? "Wet" : "Dry"), n);
        } else {
            strlcpy(buf, T(on ? "Detected" : "Clear"), n);
        }
        return;
    }
    case DOM_SCENE:
        strlcpy(buf, T("Scene"), n);
        return;
    case DOM_SCRIPT:
        strlcpy(buf, T("Script"), n);
        return;
    default:
        pretty(s, buf, n);
        return;
    }
}

bool ui_entity_value(const entity_t *e, char *buf, size_t n)
{
    if (!e->available) {
        return false;
    }
    switch (e->domain) {
    case DOM_LIGHT:
        if (model_is_on(e) && e->brightness >= 0) {
            snprintf(buf, n, "%d%%", (int)lroundf(e->brightness / 2.55f));
            return true;
        }
        return false;
    case DOM_CLIMATE:
        ui_fmt_temp(e->current_temp, buf, n);
        return !isnan(e->current_temp);
    case DOM_SENSOR: {
        // Round long decimals: "21.649999" -> "21.6"
        char v[24];
        strlcpy(v, e->state, sizeof(v));
        char *dot = strchr(v, '.');
        if (dot && strlen(dot) > 2) {
            dot[2] = '\0';
        }
        if (is(e->unit, "\xc2\xb0" "C") || is(e->unit, "\xc2\xb0" "F")) {
            snprintf(buf, n, "%s\xc2\xb0", v);
        } else if (is(e->unit, "%")) {
            snprintf(buf, n, "%s%%", v);
        } else {
            snprintf(buf, n, "%s %s", v, e->unit);
        }
        return true;
    }
    case DOM_MEDIA_PLAYER:
        if (model_is_on(e) && e->volume >= 0) {
            snprintf(buf, n, "%d%%", e->volume);
            return true;
        }
        return false;
    default:
        return false;
    }
}

const char *ui_weather_icon(const char *c)
{
    if (is(c, "sunny")) return ICON_SUN;
    if (is(c, "clear-night")) return ICON_MOON;
    if (is(c, "partlycloudy")) return ICON_CLOUD_SUN;
    if (is(c, "cloudy")) return ICON_CLOUD;
    if (is(c, "fog")) return ICON_FOG;
    if (is(c, "lightning") || is(c, "lightning-rainy")) return ICON_BOLT;
    if (is(c, "snowy") || is(c, "snowy-rainy") || is(c, "hail")) return ICON_SNOW;
    if (is(c, "rainy") || is(c, "pouring")) return ICON_RAIN;
    if (is(c, "windy") || is(c, "windy-variant")) return ICON_FAN;
    return ICON_CLOUD;
}

const char *ui_weather_text(const char *c)
{
    static const char *const map[][2] = {
        {"sunny", "Sunny"}, {"clear-night", "Clear night"}, {"partlycloudy", "Partly cloudy"},
        {"cloudy", "Cloudy"}, {"fog", "Fog"}, {"lightning", "Thunder"}, {"lightning-rainy", "Storms"},
        {"snowy", "Snow"}, {"snowy-rainy", "Sleet"}, {"hail", "Hail"}, {"rainy", "Rain"},
        {"pouring", "Heavy rain"}, {"windy", "Windy"}, {"windy-variant", "Windy"}, {"exceptional", "Alert"},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); ++i) {
        if (is(c, map[i][0])) {
            return map[i][1];
        }
    }
    return c;
}

const entity_t *ui_weather(void)
{
    for (int i = 0; i < g_model->count; ++i) {
        if (g_model->ent[i].domain == DOM_WEATHER && g_model->ent[i].available) {
            return &g_model->ent[i];
        }
    }
    return NULL;
}

void ui_home_summary(char *buf, size_t n)
{
    int lights = 0;
    float inside = NAN;
    for (int i = 0; i < g_model->count; ++i) {
        const entity_t *e = &g_model->ent[i];
        if (e->domain == DOM_LIGHT && model_is_on(e)) {
            lights++;
        }
        if (isnan(inside) && e->available) {
            if (e->domain == DOM_CLIMATE && !isnan(e->current_temp)) {
                inside = e->current_temp;
            } else if (e->domain == DOM_SENSOR && is(e->device_class, "temperature")) {
                inside = strtof(e->state, NULL);
            }
        }
    }
    char t[16] = "";
    if (!isnan(inside)) {
        ui_fmt_temp(inside, t, sizeof(t));
    }
    char lights_text[48];
    if (lights) {
        snprintf(lights_text, sizeof(lights_text), T(lights > 1 ? "%d lights on" : "%d light on"), lights);
    } else {
        strlcpy(lights_text, T("All lights off"), sizeof(lights_text));
    }
    if (t[0]) {
        snprintf(buf, n, T("%s \xc2\xb7 %s inside"), lights_text, t);
    } else {
        strlcpy(buf, lights_text, n);
    }
}

bool ui_localtime(struct tm *out)
{
    time_t now = plat_time();
    localtime_r(&now, out);
    return out->tm_year >= 2024 - 1900;
}

void ui_fmt_date(const struct tm *tm, char *buf, size_t n)
{
    static const char *const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *const months[] = {"January", "February", "March", "April", "May", "June", "July",
                                         "August", "September", "October", "November", "December"};
    static const char *const days_zh[] = {"星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"};
    if (g_zh) {
        snprintf(buf, n, "%d月%d日 %s", tm->tm_mon + 1, tm->tm_mday, days_zh[tm->tm_wday % 7]);
    } else {
        snprintf(buf, n, "%s, %s %d", days[tm->tm_wday % 7], months[tm->tm_mon % 12], tm->tm_mday);
    }
}

// ---------------------------------------------------------------------------
// actions

void ui_call(const char *domain, const char *service, const char *entity_id, const char *data_json)
{
    platform_call_service(domain, service, entity_id, data_json);
}

bool ui_entity_tap(const entity_t *e)
{
    if (!e->available) {
        ui_toast(T("Unavailable"));
        return true;
    }
    const char *dom = model_domain_name((ent_domain_t)e->domain);
    switch (e->domain) {
    case DOM_LIGHT:
    case DOM_SWITCH:
    case DOM_FAN:
    case DOM_INPUT_BOOLEAN:
    case DOM_COVER:
        ui_call(dom, "toggle", e->id, NULL);
        return true;
    case DOM_MEDIA_PLAYER:
        ui_call(dom, "media_play_pause", e->id, NULL);
        return true;
    case DOM_SCENE:
    case DOM_SCRIPT:
        ui_call(dom, "turn_on", e->id, NULL);
        return true;
    default:
        return false;  // climate, lock, vacuum, sensors: open the detail sheet
    }
}

// SPDX-License-Identifier: Apache-2.0
// PC preview: runs the firmware's own UI, entity model and demo home
// (main/ui, main/ha) with LVGL on a desktop, taps through a scripted session
// and dumps every frame, so the screenshots and GIF in docs/ come from the
// real UI code, not a mockup.
//
//   preview <frames.raw> <stills.txt> <en|zh>
//
// Frames are raw RGB565 (480x854), one every STEP_MS of virtual time.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "demo.h"
#include "lvgl.h"
#include "model.h"
#include "platform.h"
#include "status.h"
#include "ui.h"
#include "ui_common.h"

#define W 480
#define H 854
#define STEP_MS 50

static int64_t s_now_ms;
static bool s_zh;

// ---------------------------------------------------------------------------
// platform

int64_t plat_now_ms(void) { return s_now_ms; }
// Thursday 17 December 2026, 19:42 (shown as local time: TZ is UTC in the preview)
time_t plat_time(void) { return (time_t)1797536520 + (time_t)(s_now_ms / 1000); }
int64_t esp_timer_get_time(void) { return s_now_ms * 1000; }
static uint32_t tick_cb(void) { return (uint32_t)s_now_ms; }

void platform_call_service(const char *domain, const char *service, const char *entity_id, const char *data_json)
{
    printf("%6lld ms  call %s.%s %s %s\n", (long long)s_now_ms, domain, service, entity_id ? entity_id : "",
           data_json ? data_json : "");
    demo_call(domain, service, entity_id, data_json);
}

void platform_set_brightness(int percent, bool persist) { (void)percent; (void)persist; }
void platform_set_demo(bool on) { printf("set demo %d\n", on); }
void platform_set_language(bool zh) { printf("set language zh=%d\n", zh); }
void platform_factory_reset(void) { printf("factory reset\n"); }

// ---------------------------------------------------------------------------
// touch: one gesture at a time, from (x0,y0) to (x1,y1)

static struct {
    int64_t start, dur;
    int32_t x0, y0, x1, y1;
} G = {.start = -1};

static void touch_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    const bool down = G.start >= 0 && s_now_ms >= G.start && s_now_ms < G.start + G.dur;
    if (down) {
        // move during the first 80 % of the gesture, then hold still
        int64_t t = (s_now_ms - G.start) * 1000 / (G.dur * 8 / 10 + 1);
        if (t > 1000) {
            t = 1000;
        }
        data->point.x = (int32_t)(G.x0 + (G.x1 - G.x0) * t / 1000);
        data->point.y = (int32_t)(G.y0 + (G.y1 - G.y0) * t / 1000);
    } else {
        data->point.x = G.x1;
        data->point.y = G.y1;
    }
    data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void gesture(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int dur)
{
    G.start = s_now_ms;
    G.dur = dur;
    G.x0 = x0;
    G.y0 = y0;
    G.x1 = x1;
    G.y1 = y1;
}

static bool visible(lv_obj_t *o)
{
    for (; o; o = lv_obj_get_parent(o)) {
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) {
            return false;
        }
    }
    return true;
}

static lv_obj_t *find_in(lv_obj_t *o, const char *text, const lv_obj_class_t *cls)
{
    if (visible(o)) {
        if (cls && lv_obj_check_type(o, cls)) {
            return o;
        }
        if (text && lv_obj_check_type(o, &lv_label_class) && strcmp(lv_label_get_text(o), text) == 0) {
            return o;
        }
    }
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *r = find_in(lv_obj_get_child(o, (int32_t)i), text, cls);
        if (r) {
            return r;
        }
    }
    return NULL;
}

static lv_obj_t *find(const char *text, const lv_obj_class_t *cls)
{
    lv_obj_t *o = find_in(lv_layer_top(), text, cls);
    if (!o) {
        o = find_in(lv_screen_active(), text, cls);
    }
    if (!o) {
        fprintf(stderr, "%lld ms: not found: %s\n", (long long)s_now_ms, text ? text : "(class)");
        exit(3);
    }
    return o;
}

static void center(lv_obj_t *o, int32_t *x, int32_t *y)
{
    while (o && !lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE)) {
        o = lv_obj_get_parent(o);
    }
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    *x = (a.x1 + a.x2) / 2;
    *y = (a.y1 + a.y2) / 2;
}

static void tap(const char *text)
{
    int32_t x, y;
    center(find(text, NULL), &x, &y);
    gesture(x, y, x, y, 150);
}

static void hold(const char *text)
{
    int32_t x, y;
    center(find(text, NULL), &x, &y);
    gesture(x, y, x, y, 700);
}

static void tap_xy(int32_t x, int32_t y) { gesture(x, y, x, y, 150); }

/** Drag the visible slider from `from` % to `to` % of its width. */
static void slide(int from, int to)
{
    lv_obj_t *s = find(NULL, &lv_slider_class);
    lv_area_t a;
    lv_obj_get_coords(s, &a);
    const int32_t w = a.x2 - a.x1, y = (a.y1 + a.y2) / 2;
    gesture(a.x1 + w * from / 100, y, a.x1 + w * to / 100, y, 700);
}

static const char *L(const char *en, const char *zh) { return s_zh ? zh : en; }

// ---------------------------------------------------------------------------
// script

static bool at(int64_t ms) { return s_now_ms == ms; }

static void set_status(void (*fn)(app_status_t *))
{
    app_status_t *st = status_begin();
    fn(st);
    status_commit();
}

static void st_setup(app_status_t *s)
{
    s->net = NET_SETUP_AP;
    strcpy(s->ap_ssid, "HomePanel-7A3F");
    strcpy(s->ap_pass, "k7mq2xhp");
    strcpy(s->ip, "192.168.4.1");
    s->brightness = 80;
}
static void st_wifi(app_status_t *s)
{
    s->configured = true;
    s->net = NET_CONNECTING;
    strcpy(s->ssid, "MyHome-5G");
    strcpy(s->ha_url, "http://homeassistant.local:8123");
}
static void st_ha(app_status_t *s)
{
    s->net = NET_CONNECTED;
    strcpy(s->ip, "192.168.1.86");
    s->rssi = -48;
    strcpy(s->setup_code, "4821");
    s->ha = HA_CONNECTING;
}
static void st_auth(app_status_t *s) { s->ha = HA_AUTHENTICATING; }
static void st_loading(app_status_t *s)
{
    s->ha = HA_LOADING;
    strcpy(s->ha_detail, "Reading areas and devices");
}
static void st_ready(app_status_t *s)
{
    s->ha = HA_READY;
    strcpy(s->ha_version, "2026.12.1");
}

typedef struct {
    int64_t ms;
    const char *name;
} still_t;

static const still_t k_stills_en[] = {
    {1500, "setup"},     {3200, "connecting"}, {6500, "dashboard"}, {10100, "light"},
    {13700, "climate"},  {16600, "room"},      {18200, "settings"}, {20600, "screensaver"},
};
static const still_t k_stills_zh[] = {
    {1500, "setup-zh"}, {3200, "connecting-zh"}, {6500, "dashboard-zh"}, {10100, "light-zh"},
    {13700, "climate-zh"}, {16600, "room-zh"}, {18200, "settings-zh"}, {20600, "screensaver-zh"},
};
#define END_MS 21500

static void script(void)
{
    if (at(0)) set_status(st_setup);
    if (at(2500)) set_status(st_wifi);
    if (at(3400)) set_status(st_ha);
    if (at(4000)) set_status(st_auth);
    if (at(4400)) set_status(st_loading);
    if (at(5000)) {
        demo_load(s_zh);
        set_status(st_ready);
    }
    if (at(7000)) tap(L("Floor Lamp", "落地灯"));
    if (at(8000)) hold(L("Ceiling Light", "吊灯"));
    if (at(9100)) slide(80, 42);
    if (at(10600)) tap_xy(240, 120);            // tap outside the sheet
    if (at(11300)) hold(L("Air Conditioner", "空调"));
    if (at(12300)) tap(ICON_PLUS);
    if (at(12700)) tap(ICON_PLUS);
    if (at(14300)) tap_xy(240, 120);
    if (at(15000)) tap(L("Bedroom", "卧室"));
    if (at(16900)) tap(L("Home", "全屋"));
    if (at(17300)) tap(ICON_COG);
    if (at(18800)) tap_xy(240, 20);
    if (at(19500)) ui_screensaver(true);
}

// ---------------------------------------------------------------------------

static uint16_t s_fb[W * H];

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px)
{
    (void)area;
    (void)px;
    lv_display_flush_ready(disp);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: preview <frames.raw> <stills.txt> <en|zh>\n");
        return 2;
    }
    s_zh = strcmp(argv[3], "zh") == 0;
    FILE *frames = fopen(argv[1], "wb");
    FILE *stills = fopen(argv[2], "w");
    if (!frames || !stills) {
        perror("open");
        return 1;
    }
    _putenv("TZ=UTC0");
    _tzset();

    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *disp = lv_display_create(W, H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, s_fb, NULL, sizeof(s_fb), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, touch_read);
    lv_indev_set_display(touch, disp);

    status_init();
    model_init();
    script();  // t = 0
    ui_init(disp, s_zh);

    const still_t *k = s_zh ? k_stills_zh : k_stills_en;
    const size_t nk = s_zh ? sizeof(k_stills_zh) / sizeof(k_stills_zh[0]) : sizeof(k_stills_en) / sizeof(k_stills_en[0]);
    int frame = 0;
    for (s_now_ms = 0; s_now_ms <= END_MS; s_now_ms += STEP_MS, ++frame) {
        if (s_now_ms) {
            script();
        }
        ui_update();
        lv_timer_handler();
        lv_refr_now(disp);
        fwrite(s_fb, sizeof(s_fb), 1, frames);
        for (size_t i = 0; i < nk; ++i) {
            if (at(k[i].ms)) {
                fprintf(stills, "%d %s\n", frame, k[i].name);
            }
        }
    }
    fclose(frames);
    fclose(stills);
    printf("%d frames, %d ms each\n", frame, STEP_MS);
    return 0;
}

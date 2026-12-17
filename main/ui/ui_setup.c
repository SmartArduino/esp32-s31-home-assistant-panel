// SPDX-License-Identifier: Apache-2.0
// First-run setup (QR codes), connection progress / errors, and the settings sheet.
#include "ui_common.h"
#include "platform.h"
#include "version.h"

#include <stdio.h>
#include <string.h>

#define INNER_W (SCR_W - 48)

static lv_obj_t *s_welcome, *s_wifi_qr, *s_url_qr, *s_ap_ssid, *s_ap_pass;
static lv_obj_t *s_conn, *s_conn_icon_bg, *s_conn_icon, *s_conn_spinner, *s_conn_title, *s_conn_detail, *s_conn_hint;

static struct {
    lv_obj_t *backdrop, *sheet, *bright, *bright_label, *wifi, *ha, *qr, *qr_title, *qr_text, *code, *demo, *lang;
    char qr_data[160];
} S;

// Wi-Fi QR payload: special characters in SSID / password are escaped with '\'.
static void wifi_qr_text(char *out, size_t n, const char *ssid, const char *pass)
{
    char es[80], ep[40];
    const char *src[2] = {ssid, pass};
    char *dst[2] = {es, ep};
    const size_t cap[2] = {sizeof(es), sizeof(ep)};
    for (int k = 0; k < 2; ++k) {
        size_t j = 0;
        for (const char *p = src[k]; *p && j + 2 < cap[k]; ++p) {
            if (strchr("\\;,:\"", *p)) {
                dst[k][j++] = '\\';
            }
            dst[k][j++] = *p;
        }
        dst[k][j] = '\0';
    }
    snprintf(out, n, "WIFI:T:WPA;S:%s;P:%s;;", es, ep);
}

static lv_obj_t *qr_create(lv_obj_t *parent, int size)
{
    lv_obj_t *q = lv_qrcode_create(parent);
    lv_qrcode_set_size(q, size);
    lv_qrcode_set_dark_color(q, lv_color_hex(0x0E1116));
    lv_qrcode_set_light_color(q, lv_color_hex(0xFFFFFF));
    lv_qrcode_set_quiet_zone(q, true);  // white margin that phone cameras need
    return q;
}

static void qr_set(lv_obj_t *q, const char *text)
{
    const char *old = lv_obj_get_user_data(q);
    if (old && strcmp(old, text) == 0) {
        return;
    }
    lv_free((void *)old);
    char *copy = lv_malloc(strlen(text) + 1);
    strcpy(copy, text);
    lv_obj_set_user_data(q, copy);
    lv_qrcode_update(q, text, (uint32_t)strlen(text));
}

static void demo_clicked(lv_event_t *e) { platform_set_demo(true); }

static lv_obj_t *card(lv_obj_t *parent, const char *step, const char *title)
{
    lv_obj_t *c = ui_box(parent, INNER_W, LV_SIZE_CONTENT, C_SURFACE, 24);
    lv_obj_set_style_pad_all(c, 20, 0);
    lv_obj_t *head = lv_obj_create(c);
    lv_obj_remove_style_all(head);
    lv_obj_set_size(head, LV_PCT(100), 36);
    lv_obj_t *num = ui_box(head, 32, 32, C_ACCENT, LV_RADIUS_CIRCLE);
    lv_obj_center(ui_label(num, &ui_f16, 0xFFFFFF, step));
    lv_obj_t *t = ui_label(head, &ui_f20, C_TEXT, title);
    lv_obj_align(t, LV_ALIGN_LEFT_MID, 44, 0);
    return c;
}

static lv_obj_t *kv(lv_obj_t *parent, const char *key, const lv_font_t *font, int y)
{
    lv_obj_t *k = ui_label(parent, &ui_f14, C_MUTED, key);
    lv_obj_set_pos(k, 196, y);
    lv_obj_t *v = ui_label(parent, font, C_TEXT, "");
    lv_obj_set_width(v, INNER_W - 40 - 196);
    lv_label_set_long_mode(v, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(v, 196, y + 20);
    return v;
}

static void welcome_create(lv_obj_t *scr)
{
    s_welcome = lv_obj_create(scr);
    lv_obj_remove_style_all(s_welcome);
    lv_obj_set_size(s_welcome, SCR_W, SCR_H);
    lv_obj_set_style_pad_all(s_welcome, 24, 0);
    lv_obj_set_style_pad_top(s_welcome, 40, 0);
    lv_obj_set_flex_flow(s_welcome, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_welcome, 16, 0);
    lv_obj_remove_flag(s_welcome, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *logo = ui_box(s_welcome, 64, 64, C_ACCENT, 20);
    lv_obj_center(ui_icon(logo, ICON_HOME, true, 0xFFFFFF));
    lv_obj_t *t = ui_label(s_welcome, &ui_f28, C_TEXT, T("Let's set up your Home Panel"));
    lv_obj_set_width(t, INNER_W);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_t *sub = ui_label(s_welcome, &ui_f16, C_MUTED, T("Grab your phone. It takes about a minute."));
    lv_obj_set_style_margin_bottom(sub, 8, 0);

    lv_obj_t *c1 = card(s_welcome, "1", T("Join the panel's Wi-Fi"));
    s_wifi_qr = qr_create(c1, 156);
    lv_obj_set_pos(s_wifi_qr, 0, 52);
    s_ap_ssid = kv(c1, T("Network"), &ui_f20, 60);
    s_ap_pass = kv(c1, T("Password"), &ui_f24, 122);

    lv_obj_t *c2 = card(s_welcome, "2", T("Open the setup page"));
    s_url_qr = qr_create(c2, 156);
    lv_obj_set_pos(s_url_qr, 0, 52);
    qr_set(s_url_qr, "http://192.168.4.1");
    lv_obj_t *url = kv(c2, T("Address"), &ui_f20, 60);
    lv_label_set_text(url, "192.168.4.1");
    lv_obj_t *hint = ui_label(c2, &ui_f14, C_MUTED, T("Enter your Wi-Fi and a Home Assistant access token."));
    lv_obj_set_width(hint, INNER_W - 40 - 196);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(hint, 196, 126);

    lv_obj_t *b = ui_button(s_welcome, ICON_PLAY, T("Just looking? Try the demo home"), C_SURFACE2, C_TEXT);
    lv_obj_set_size(b, INNER_W, 64);
    lv_obj_set_style_text_font(lv_obj_get_child(b, 1), &ui_f16, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(b, 0), lv_color_hex(C_ACCENT), 0);
    lv_obj_set_style_margin_top(b, 6, 0);
    lv_obj_add_event_cb(b, demo_clicked, LV_EVENT_CLICKED, NULL);
}

static void open_settings(lv_event_t *e) { settings_open(); }

static void conn_create(lv_obj_t *scr)
{
    s_conn = lv_obj_create(scr);
    lv_obj_remove_style_all(s_conn);
    lv_obj_set_size(s_conn, SCR_W, SCR_H);
    lv_obj_set_style_pad_hor(s_conn, 36, 0);
    lv_obj_set_flex_flow(s_conn, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_conn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(s_conn, 16, 0);
    lv_obj_remove_flag(s_conn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *holder = lv_obj_create(s_conn);
    lv_obj_remove_style_all(holder);
    lv_obj_set_size(holder, 132, 132);
    lv_obj_set_style_margin_bottom(holder, 12, 0);
    s_conn_spinner = lv_spinner_create(holder);
    lv_obj_set_size(s_conn_spinner, 132, 132);
    lv_spinner_set_anim_params(s_conn_spinner, 1200, 90);
    lv_obj_set_style_arc_width(s_conn_spinner, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_conn_spinner, lv_color_hex(C_SURFACE2), LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_conn_spinner, 6, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_conn_spinner, lv_color_hex(C_ACCENT), LV_PART_INDICATOR);
    s_conn_icon_bg = ui_box(holder, 96, 96, C_SURFACE, LV_RADIUS_CIRCLE);
    lv_obj_center(s_conn_icon_bg);
    s_conn_icon = ui_icon(s_conn_icon_bg, ICON_WIFI, true, C_ACCENT);
    lv_obj_center(s_conn_icon);

    s_conn_title = ui_label(s_conn, &ui_f28, C_TEXT, "");
    s_conn_detail = ui_label(s_conn, &ui_f16, C_MUTED, "");
    lv_obj_set_width(s_conn_detail, INNER_W);
    lv_obj_set_style_text_align(s_conn_detail, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_conn_detail, LV_LABEL_LONG_MODE_WRAP);
    s_conn_hint = ui_label(s_conn, &ui_f16, C_TEXT, "");
    lv_obj_set_width(s_conn_hint, INNER_W);
    lv_obj_set_style_text_align(s_conn_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_conn_hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_margin_top(s_conn_hint, 8, 0);

    lv_obj_t *r = lv_obj_create(s_conn);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, INNER_W, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 12, 0);
    lv_obj_set_style_margin_top(r, 28, 0);
    lv_obj_t *b1 = ui_button(r, ICON_COG, T("Settings"), C_SURFACE2, C_TEXT);
    lv_obj_add_event_cb(b1, open_settings, LV_EVENT_CLICKED, NULL);
    lv_obj_t *b2 = ui_button(r, ICON_PLAY, T("Demo"), C_SURFACE2, C_TEXT);
    lv_obj_add_event_cb(b2, demo_clicked, LV_EVENT_CLICKED, NULL);
}

void setup_create(lv_obj_t *scr)
{
    welcome_create(scr);
    conn_create(scr);
    setup_update();
}

void setup_update(void)
{
    const app_status_t *st = &g_status;
    const bool welcome = st->net == NET_SETUP_AP && !st->configured;
    ui_hide(s_welcome, !welcome);
    ui_hide(s_conn, welcome);
    if (welcome) {
        char q[160];
        wifi_qr_text(q, sizeof(q), st->ap_ssid, st->ap_pass);
        qr_set(s_wifi_qr, q);
        ui_set_text(s_ap_ssid, st->ap_ssid);
        ui_set_text(s_ap_pass, st->ap_pass);
        return;
    }

    const char *icon = ICON_WIFI, *title = "", *hint = "";
    char detail[160] = "";
    bool busy = true, bad = false;
    if (st->net == NET_OFF) {
        title = T("Starting");
    } else if (st->net != NET_CONNECTED) {
        title = T("Connecting to Wi-Fi");
        snprintf(detail, sizeof(detail), "%s", st->ssid);
        if (st->net == NET_FAILED) {
            hint = T("Still trying. Check that the router is on and the password is right.");
        }
    } else {
        icon = ICON_HOME;
        switch (st->ha) {
        case HA_AUTH_FAILED:
            icon = ICON_LOCK;
            title = T("Access token rejected");
            hint = T("Create a new long-lived access token in Home Assistant (Profile > Security) and enter it in Settings.");
            busy = false;
            bad = true;
            break;
        case HA_UNREACHABLE:
            icon = ICON_WARN;
            title = T("Can't reach Home Assistant");
            snprintf(detail, sizeof(detail), "%s", st->ha_url);
            if (st->ha_retry_s) {
                char r[48];
                snprintf(r, sizeof(r), T("\nRetrying in %d s"), st->ha_retry_s);
                strlcat(detail, r, sizeof(detail));
            }
            hint = T("Is the address right? Use the IP address if homeassistant.local doesn't work.");
            bad = true;
            break;
        case HA_AUTHENTICATING:
            title = T("Signing in");
            snprintf(detail, sizeof(detail), "%s", st->ha_url);
            break;
        case HA_LOADING:
            title = T("Loading your home");
            snprintf(detail, sizeof(detail), "%s", T(st->ha_detail));
            break;
        default:
            title = T("Connecting to Home Assistant");
            snprintf(detail, sizeof(detail), "%s", st->ha_url);
            break;
        }
    }
    ui_set_text(s_conn_icon, icon);
    lv_obj_set_style_text_color(s_conn_icon, lv_color_hex(bad ? C_BAD : C_ACCENT), 0);
    ui_hide(s_conn_spinner, !busy);
    ui_set_text(s_conn_title, title);
    ui_set_text(s_conn_detail, detail);
    ui_set_text(s_conn_hint, hint);
}

// ---------------------------------------------------------------------------
// settings sheet

static void settings_close(lv_event_t *e)
{
    if (!e || lv_event_get_target(e) == S.backdrop || lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_add_flag(S.backdrop, LV_OBJ_FLAG_HIDDEN);
    }
}

static void backdrop_clicked(lv_event_t *e)
{
    if (lv_event_get_target(e) == S.backdrop) {
        lv_obj_add_flag(S.backdrop, LV_OBJ_FLAG_HIDDEN);
    }
}

bool settings_is_open(void) { return S.backdrop && !lv_obj_has_flag(S.backdrop, LV_OBJ_FLAG_HIDDEN); }

static void bright_event(lv_event_t *e)
{
    const int v = (int)lv_slider_get_value(S.bright);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d%%", v);
    lv_label_set_text(S.bright_label, buf);
    platform_set_brightness(v, lv_event_get_code(e) == LV_EVENT_RELEASED);
}

static void demo_switch(lv_event_t *e) { platform_set_demo(lv_obj_has_state(S.demo, LV_STATE_CHECKED)); }

static void lang_switch(lv_event_t *e) { platform_set_language(lv_obj_has_state(S.lang, LV_STATE_CHECKED)); }

static void reset_event(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) {
        platform_factory_reset();
    } else {
        ui_toast(T("Hold for 2 seconds to erase all settings"));
    }
}

static lv_obj_t *section(const char *title)
{
    lv_obj_t *l = ui_label(S.sheet, &ui_f14, C_MUTED, title);
    lv_obj_set_style_pad_top(l, 8, 0);
    return l;
}

static lv_obj_t *info_row(const char *icon)
{
    lv_obj_t *r = ui_box(S.sheet, INNER_W, LV_SIZE_CONTENT, C_SURFACE2, 18);
    lv_obj_set_style_pad_all(r, 16, 0);
    lv_obj_t *i = ui_icon(r, icon, false, C_ACCENT);
    lv_obj_align(i, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *t = ui_label(r, &ui_f16, C_TEXT, "");
    lv_obj_set_width(t, INNER_W - 32 - 44);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_x(t, 44);
    return t;
}

static lv_obj_t *switch_row(const char *text, lv_event_cb_t cb)
{
    lv_obj_t *r = ui_box(S.sheet, INNER_W, 64, C_SURFACE2, 18);
    lv_obj_set_style_pad_hor(r, 16, 0);
    lv_obj_t *l = ui_label(r, &ui_f16, C_TEXT, text);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_set_size(sw, 64, 36);
    lv_obj_set_style_bg_color(sw, lv_color_hex(C_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_hex(C_ACCENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, NULL);
    return sw;
}

static void settings_create(void)
{
    S.backdrop = ui_box(lv_layer_top(), SCR_W, SCR_H, 0x000000, 0);
    lv_obj_set_style_bg_opa(S.backdrop, LV_OPA_60, 0);
    lv_obj_add_flag(S.backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(S.backdrop, backdrop_clicked, LV_EVENT_CLICKED, NULL);

    S.sheet = ui_box(S.backdrop, SCR_W, SCR_H - 56 + 32, C_SURFACE, 32);
    lv_obj_add_flag(S.sheet, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(S.sheet, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(S.sheet, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_pad_all(S.sheet, 24, 0);
    lv_obj_set_style_pad_bottom(S.sheet, 24 + 32, 0);
    lv_obj_align(S.sheet, LV_ALIGN_BOTTOM_MID, 0, 32);
    lv_obj_set_flex_flow(S.sheet, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(S.sheet, 10, 0);

    lv_obj_t *head = lv_obj_create(S.sheet);
    lv_obj_remove_style_all(head);
    lv_obj_set_size(head, INNER_W, 48);
    lv_obj_align(ui_label(head, &ui_f28, C_TEXT, T("Settings")), LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *x = ui_box(head, 44, 44, C_SURFACE2, LV_RADIUS_CIRCLE);
    lv_obj_add_flag(x, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(x, 10);
    lv_obj_align(x, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_center(ui_icon(x, ICON_TIMES, false, C_MUTED));
    lv_obj_add_event_cb(x, settings_close, LV_EVENT_CLICKED, NULL);

    section(T("SCREEN"));
    lv_obj_t *br = ui_box(S.sheet, INNER_W, 72, C_SURFACE2, 18);
    lv_obj_set_style_pad_hor(br, 16, 0);
    lv_obj_align(ui_icon(br, ICON_SUN, false, C_LIGHT), LV_ALIGN_LEFT_MID, 0, 0);
    S.bright = ui_slider(br, INNER_W - 32 - 44 - 64, C_LIGHT);
    lv_obj_set_height(S.bright, 40);
    lv_obj_set_style_bg_color(S.bright, lv_color_hex(C_LINE), LV_PART_MAIN);
    lv_slider_set_range(S.bright, 10, 100);
    lv_obj_align(S.bright, LV_ALIGN_LEFT_MID, 40, 0);
    lv_obj_add_event_cb(S.bright, bright_event, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(S.bright, bright_event, LV_EVENT_RELEASED, NULL);
    S.bright_label = ui_label(br, &ui_f16, C_TEXT, "");
    lv_obj_align(S.bright_label, LV_ALIGN_RIGHT_MID, 0, 0);
    S.lang = switch_row("中文界面 Chinese UI", lang_switch);
    S.demo = switch_row(T("Demo home"), demo_switch);

    section(T("CONNECTION"));
    S.wifi = info_row(ICON_WIFI);
    S.ha = info_row(ICON_HOME);

    section(T("CHANGE SETTINGS FROM YOUR PHONE"));
    lv_obj_t *qc = ui_box(S.sheet, INNER_W, LV_SIZE_CONTENT, C_SURFACE2, 18);
    lv_obj_set_style_pad_all(qc, 16, 0);
    S.qr = qr_create(qc, 132);
    S.qr_title = ui_label(qc, &ui_f16, C_TEXT, "");
    lv_obj_set_width(S.qr_title, INNER_W - 32 - 166);
    lv_label_set_long_mode(S.qr_title, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(S.qr_title, 166, 0);
    S.qr_text = ui_label(qc, &ui_f14, C_MUTED, "");
    lv_obj_set_width(S.qr_text, INNER_W - 32 - 166);
    lv_label_set_long_mode(S.qr_text, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(S.qr_text, 166, 48);
    S.code = ui_label(qc, &ui_f28, C_TEXT, "");
    lv_obj_set_pos(S.code, 166, 104);

    lv_obj_t *reset = ui_button(S.sheet, ICON_WARN, T("Hold to factory reset"), 0x3A2024, C_BAD);
    lv_obj_set_size(reset, INNER_W, 60);
    lv_obj_set_style_text_font(lv_obj_get_child(reset, 1), &ui_f16, 0);
    lv_obj_set_style_margin_top(reset, 12, 0);
    lv_obj_add_event_cb(reset, reset_event, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(reset, reset_event, LV_EVENT_LONG_PRESSED, NULL);

    lv_obj_t *ver = ui_label(S.sheet, &ui_f14, C_LINE, "");
    lv_obj_set_width(ver, INNER_W);
    lv_obj_set_style_text_align(ver, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(ver, "S31 Home Panel " PANEL_VERSION);

    lv_obj_add_flag(S.backdrop, LV_OBJ_FLAG_HIDDEN);
}

void settings_update(void)
{
    if (!settings_is_open()) {
        return;
    }
    const app_status_t *st = &g_status;
    char buf[200];

    if (!lv_obj_has_state(S.bright, LV_STATE_PRESSED)) {
        lv_slider_set_value(S.bright, st->brightness, LV_ANIM_OFF);
        snprintf(buf, sizeof(buf), "%d%%", st->brightness);
        ui_set_text(S.bright_label, buf);
    }
    lv_obj_set_state(S.demo, LV_STATE_CHECKED, st->demo);
    lv_obj_set_state(S.lang, LV_STATE_CHECKED, g_zh);

    switch (st->net) {
    case NET_CONNECTED:
        snprintf(buf, sizeof(buf), "%s\n%s \xc2\xb7 %d dBm", st->ssid, st->ip, st->rssi);
        break;
    case NET_SETUP_AP:
        snprintf(buf, sizeof(buf), "%s\n%s", T("Not set up"), st->ap_ssid);
        break;
    case NET_OFF:
        snprintf(buf, sizeof(buf), "%s", T("Off"));
        break;
    default:
        snprintf(buf, sizeof(buf), "%s\n%s", st->ssid, T("Connecting..."));
        break;
    }
    ui_set_text(S.wifi, buf);

    if (st->demo) {
        snprintf(buf, sizeof(buf), "%s\n%s", T("Demo home"), T("Not connected to Home Assistant"));
    } else if (st->ha == HA_READY) {
        snprintf(buf, sizeof(buf), "%s\nHome Assistant %s \xc2\xb7 %s", st->ha_url, st->ha_version, T("Connected"));
    } else {
        snprintf(buf, sizeof(buf), "%s\n%s", st->ha_url[0] ? st->ha_url : T("Not set up"), T(st->ha_detail));
    }
    ui_set_text(S.ha, buf);

    if (st->net == NET_SETUP_AP) {
        wifi_qr_text(S.qr_data, sizeof(S.qr_data), st->ap_ssid, st->ap_pass);
        qr_set(S.qr, S.qr_data);
        ui_set_text(S.qr_title, T("Join the panel's Wi-Fi"));
        snprintf(buf, sizeof(buf), "%s\n%s: %s\n%s", st->ap_ssid, T("Password"), st->ap_pass,
                 T("then open 192.168.4.1"));
        ui_set_text(S.qr_text, buf);
        ui_set_text(S.code, "");
    } else if (st->net == NET_CONNECTED) {
        snprintf(S.qr_data, sizeof(S.qr_data), "http://%s/", st->ip);
        qr_set(S.qr, S.qr_data);
        ui_set_text(S.qr_title, T("Scan on the same Wi-Fi"));
        snprintf(buf, sizeof(buf), "%s\n%s", S.qr_data, T("Code:"));
        ui_set_text(S.qr_text, buf);
        ui_set_text(S.code, st->setup_code);
    } else {
        ui_set_text(S.qr_title, T("Waiting for Wi-Fi"));
        ui_set_text(S.qr_text, "");
        ui_set_text(S.code, "");
    }
}

void settings_open(void)
{
    if (!S.backdrop) {
        settings_create();
    }
    lv_obj_remove_flag(S.backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(S.backdrop);
    lv_obj_scroll_to_y(S.sheet, 0, LV_ANIM_OFF);
    settings_update();
}

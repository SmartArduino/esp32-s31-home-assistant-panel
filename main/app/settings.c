// SPDX-License-Identifier: Apache-2.0
#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <nvs.h>
#include <sdkconfig.h>

#define NS "panel"

static void get_str(nvs_handle_t h, const char *key, char *dst, size_t n, const char *fallback)
{
    size_t len = n;
    if (nvs_get_str(h, key, dst, &len) != ESP_OK || !dst[0]) {
        strlcpy(dst, fallback, n);
    }
}

void settings_load(panel_settings_t *out)
{
    memset(out, 0, sizeof(*out));
    out->tz_minutes = CONFIG_PANEL_TZ_MINUTES;
    out->brightness = CONFIG_PANEL_BACKLIGHT_PERCENT;
#ifdef CONFIG_PANEL_LANGUAGE_CHINESE
    out->zh = true;
#endif

    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) {
        strlcpy(out->ssid, CONFIG_PANEL_WIFI_SSID, sizeof(out->ssid));
        strlcpy(out->pass, CONFIG_PANEL_WIFI_PASSWORD, sizeof(out->pass));
        strlcpy(out->ha_url, CONFIG_PANEL_HA_URL, sizeof(out->ha_url));
        strlcpy(out->token, CONFIG_PANEL_HA_TOKEN, sizeof(out->token));
        return;
    }
    get_str(h, "ssid", out->ssid, sizeof(out->ssid), CONFIG_PANEL_WIFI_SSID);
    get_str(h, "pass", out->pass, sizeof(out->pass), CONFIG_PANEL_WIFI_PASSWORD);
    get_str(h, "url", out->ha_url, sizeof(out->ha_url), CONFIG_PANEL_HA_URL);
    get_str(h, "token", out->token, sizeof(out->token), CONFIG_PANEL_HA_TOKEN);
    int32_t v;
    if (nvs_get_i32(h, "tz", &v) == ESP_OK) {
        out->tz_minutes = v;
    }
    if (nvs_get_i32(h, "bright", &v) == ESP_OK && v >= 10 && v <= 100) {
        out->brightness = v;
    }
    uint8_t demo = 0;
    if (nvs_get_u8(h, "demo", &demo) == ESP_OK) {
        out->demo = demo != 0;
    }
    uint8_t lang = 0;
    if (nvs_get_u8(h, "lang", &lang) == ESP_OK) {
        out->zh = lang == 1;
    }
    nvs_close(h);
}

esp_err_t settings_save(const panel_settings_t *s)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    nvs_set_str(h, "ssid", s->ssid);
    nvs_set_str(h, "pass", s->pass);
    nvs_set_str(h, "url", s->ha_url);
    nvs_set_str(h, "token", s->token);
    nvs_set_i32(h, "tz", s->tz_minutes);
    nvs_set_i32(h, "bright", s->brightness);
    nvs_set_u8(h, "demo", s->demo ? 1 : 0);
    nvs_set_u8(h, "lang", s->zh ? 1 : 0);
    err = nvs_commit(h);
    nvs_close(h);
    return err;
}

esp_err_t settings_erase(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    nvs_erase_all(h);
    err = nvs_commit(h);
    nvs_close(h);
    return err;
}

bool settings_configured(const panel_settings_t *s)
{
    return s->ssid[0] && s->ha_url[0] && s->token[0];
}

void settings_apply_timezone(int32_t tz_minutes)
{
    // POSIX TZ has the sign inverted: UTC+8 is "<+08>-8".
    char tz[32];
    const int32_t a = tz_minutes < 0 ? -tz_minutes : tz_minutes;
    const char sign = tz_minutes < 0 ? '-' : '+';
    const char posix = tz_minutes < 0 ? '+' : '-';
    if (a % 60) {
        snprintf(tz, sizeof(tz), "<%c%02ld%02ld>%c%ld:%02ld", sign, (long)(a / 60), (long)(a % 60), posix,
                 (long)(a / 60), (long)(a % 60));
    } else {
        snprintf(tz, sizeof(tz), "<%c%02ld>%c%ld", sign, (long)(a / 60), posix, (long)(a / 60));
    }
    setenv("TZ", tz, 1);
    tzset();
}

// SPDX-License-Identifier: Apache-2.0
// Persistent settings (NVS namespace "panel"), filled by the setup web page.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>

typedef struct {
    char ssid[33];
    char pass[65];
    char ha_url[128];      // e.g. http://homeassistant.local:8123
    char token[512];       // Home Assistant long-lived access token
    int32_t tz_minutes;    // local time = UTC + tz_minutes
    int32_t brightness;    // backlight percent, 10..100
    bool demo;             // show the built-in demo home
    bool zh;               // Chinese user interface
} panel_settings_t;

/** Load from NVS; empty fields fall back to the Kconfig defaults. */
void settings_load(panel_settings_t *out);
esp_err_t settings_save(const panel_settings_t *s);
esp_err_t settings_erase(void);
bool settings_configured(const panel_settings_t *s);
/** Set TZ for localtime() from a UTC offset in minutes. */
void settings_apply_timezone(int32_t tz_minutes);

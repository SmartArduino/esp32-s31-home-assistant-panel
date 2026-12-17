// SPDX-License-Identifier: Apache-2.0
// S31 Home Panel: a 5" touch control panel for Home Assistant on the
// DOIT ESPS31-DevKit (ESP32-S31, 480x854 touch LCD, Wi-Fi 6).
//
//   Wi-Fi  ->  Home Assistant WebSocket API  ->  entity model  ->  LVGL dashboard
//
// First boot opens a WPA2 setup hotspot; a QR code on the screen leads to a
// web page where you enter your Wi-Fi and a Home Assistant access token.
#include <string.h>
#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>

#include "demo.h"
#include "display.h"
#include "ha_client.h"
#include "model.h"
#include "platform.h"
#include "portal.h"
#include "settings.h"
#include "status.h"
#include "touch.h"
#include "ui.h"
#include "version.h"
#include "wifi.h"

static const char *TAG = "main";
static bool s_demo;
static bool s_zh;

// ---------------------------------------------------------------------------
// hooks used by the UI (always called from the UI task)

void platform_call_service(const char *domain, const char *service, const char *entity_id, const char *data_json)
{
    ESP_LOGI(TAG, "call %s.%s %s %s", domain, service, entity_id ? entity_id : "", data_json ? data_json : "");
    if (s_demo) {
        demo_call(domain, service, entity_id, data_json);
    } else {
        ha_client_call(domain, service, entity_id, data_json);
    }
}

void platform_set_brightness(int percent, bool persist)
{
    display_backlight_set((uint8_t)percent);
    if (persist) {
        panel_settings_t s;
        settings_load(&s);
        s.brightness = percent;
        settings_save(&s);
        app_status_t *st = status_begin();
        st->brightness = percent;
        status_commit();
    }
}

static void save_and_restart(panel_settings_t *s)
{
    settings_save(s);
    vTaskDelay(pdMS_TO_TICKS(150));
    esp_restart();
}

void platform_set_demo(bool on)
{
    panel_settings_t s;
    settings_load(&s);
    s.demo = on;
    save_and_restart(&s);
}

void platform_set_language(bool zh)
{
    panel_settings_t s;
    settings_load(&s);
    s.zh = zh;
    save_and_restart(&s);
}

void platform_factory_reset(void)
{
    ESP_LOGW(TAG, "factory reset");
    settings_erase();
    vTaskDelay(pdMS_TO_TICKS(150));
    esp_restart();
}

// ---------------------------------------------------------------------------

static void ui_task(void *arg)
{
    for (;;) {
        ui_update();
        uint32_t wait_ms = lv_timer_handler();
        if (wait_ms > 20) {
            wait_ms = 20;
        } else if (wait_ms < 2) {
            wait_ms = 2;
        }
        vTaskDelay(pdMS_TO_TICKS(wait_ms));
    }
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI(TAG, "S31 Home Panel %s", PANEL_VERSION);

    status_init();
    model_init();
    panel_settings_t s;
    settings_load(&s);
    settings_apply_timezone(s.tz_minutes);
    s_demo = s.demo;
    s_zh = s.zh;
    const bool configured = settings_configured(&s);

    app_status_t *st = status_begin();
    st->configured = configured;
    st->demo = s.demo;
    st->brightness = s.brightness;
    strlcpy(st->ha_url, s.ha_url, sizeof(st->ha_url));
    status_commit();

    lv_display_t *display = NULL;
    ESP_ERROR_CHECK(display_init(&display));
    ui_init(display, s.zh);
    display_show_first_frame(display);
    display_backlight_set((uint8_t)s.brightness);

    // Touch needs a running RGB scan: reads are placed in the panel's VFP.
    err = touch_init();
    if (err == ESP_OK) {
        touch_register_lvgl(display);
    } else {
        ESP_LOGW(TAG, "touch unavailable (%s); the UI still runs", esp_err_to_name(err));
    }

    if (s.demo) {
        demo_load(s.zh);
    }
    wifi_init();
    if (configured) {
        if (!s.demo) {
            ha_client_start(s.ha_url, s.token);
        }
        wifi_start_sta(s.ssid, s.pass);
        portal_start(false);
    } else {
        wifi_start_setup_ap();
        portal_start(true);
    }
    memset(&s, 0, sizeof(s));  // don't keep the token around on the stack

    // All LVGL calls happen in this task from here on.
    xTaskCreatePinnedToCore(ui_task, "ui", 16384, NULL, 4, NULL, 1);
    ESP_LOGI(TAG, "running (%s)", configured ? (s_demo ? "demo + Wi-Fi" : "Home Assistant") : "setup");
}

// SPDX-License-Identifier: Apache-2.0
#include "portal.h"
#include "settings.h"
#include "status.h"
#include "wifi.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include "cJSON.h"

static const char *TAG = "portal";
extern const char portal_html_start[] asm("_binary_portal_html_start");
extern const char portal_html_end[] asm("_binary_portal_html_end");

static bool s_setup_mode;
static char s_code[8];
static int s_wrong;

static void new_code(void)
{
    snprintf(s_code, sizeof(s_code), "%04u", (unsigned)(esp_random() % 10000));
    app_status_t *st = status_begin();
    strlcpy(st->setup_code, s_code, sizeof(st->setup_code));
    status_commit();
}

static esp_err_t send_json(httpd_req_t *req, cJSON *o)
{
    char *s = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    const esp_err_t err = httpd_resp_sendstr(req, s ? s : "{}");
    cJSON_free(s);
    return err;
}

static esp_err_t page_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, portal_html_start, portal_html_end - portal_html_start - 1);
}

static esp_err_t info_get(httpd_req_t *req)
{
    panel_settings_t s;
    settings_load(&s);
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "mode", s_setup_mode ? "setup" : "home");
    cJSON_AddBoolToObject(o, "need_code", !s_setup_mode);
    cJSON_AddStringToObject(o, "ssid", s.ssid);
    cJSON_AddStringToObject(o, "url", s.ha_url);
    cJSON_AddBoolToObject(o, "has_token", s.token[0] != '\0');
    cJSON_AddBoolToObject(o, "demo", s.demo);
    cJSON_AddStringToObject(o, "lang", s.zh ? "zh" : "en");
    cJSON_AddNumberToObject(o, "tz", s.tz_minutes);
    return send_json(req, o);
}

static esp_err_t scan_get(httpd_req_t *req)
{
    static wifi_ap_record_t recs[24];
    const int n = wifi_scan(recs, 24);
    cJSON *arr = cJSON_CreateArray();
    for (int i = 0; i < n; ++i) {
        if (!recs[i].ssid[0]) {
            continue;
        }
        bool dup = false;
        for (int j = 0; j < i; ++j) {
            dup |= strcmp((const char *)recs[i].ssid, (const char *)recs[j].ssid) == 0;
        }
        if (dup) {
            continue;
        }
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "ssid", (const char *)recs[i].ssid);
        cJSON_AddNumberToObject(o, "rssi", recs[i].rssi);
        cJSON_AddBoolToObject(o, "secure", recs[i].authmode != WIFI_AUTH_OPEN);
        cJSON_AddItemToArray(arr, o);
    }
    return send_json(req, arr);
}

static void restart_cb(void *arg) { esp_restart(); }

static void schedule_restart(void)
{
    static esp_timer_handle_t t;
    const esp_timer_create_args_t args = {.callback = restart_cb, .name = "restart"};
    if (!t && esp_timer_create(&args, &t) == ESP_OK) {
        esp_timer_start_once(t, 1500 * 1000);
    }
}

static const char *str_field(const cJSON *o, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

static void normalize_url(const char *in, char *out, size_t n)
{
    while (isspace((unsigned char)*in)) {
        in++;
    }
    if (strstr(in, "://")) {
        strlcpy(out, in, n);
    } else {
        snprintf(out, n, "http://%s", in);
    }
    size_t len = strlen(out);
    while (len && (out[len - 1] == '/' || isspace((unsigned char)out[len - 1]))) {
        out[--len] = '\0';
    }
}

static esp_err_t reply_error(httpd_req_t *req, const char *msg)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddBoolToObject(o, "ok", false);
    cJSON_AddStringToObject(o, "error", msg);
    return send_json(req, o);
}

static esp_err_t save_post(httpd_req_t *req)
{
    if (req->content_len <= 0 || req->content_len > 2048) {
        return reply_error(req, "bad request");
    }
    char body[2049];
    int got = 0;
    while (got < (int)req->content_len) {
        const int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r <= 0) {
            return reply_error(req, "read failed");
        }
        got += r;
    }
    body[got] = '\0';
    cJSON *in = cJSON_Parse(body);
    if (!in) {
        return reply_error(req, "bad json");
    }
    if (!s_setup_mode) {
        const char *code = str_field(in, "code");
        if (!code || strcmp(code, s_code) != 0) {
            cJSON_Delete(in);
            // A new code every 3 misses makes guessing the 4 digits hopeless.
            if (++s_wrong >= 3) {
                s_wrong = 0;
                new_code();
                return reply_error(req, "wrong code - a new code is now shown on the panel");
            }
            return reply_error(req, "wrong code");
        }
    }

    panel_settings_t s;
    settings_load(&s);
    const char *v;
    if ((v = str_field(in, "ssid")) && v[0]) {
        strlcpy(s.ssid, v, sizeof(s.ssid));
    }
    if ((v = str_field(in, "pass")) && v[0]) {  // empty: keep the stored password
        strlcpy(s.pass, v, sizeof(s.pass));
    }
    if ((v = str_field(in, "url")) && v[0]) {
        normalize_url(v, s.ha_url, sizeof(s.ha_url));
    }
    if ((v = str_field(in, "token")) && v[0]) {
        strlcpy(s.token, v, sizeof(s.token));
    }
    const cJSON *tz = cJSON_GetObjectItemCaseSensitive(in, "tz");
    if (cJSON_IsNumber(tz) && tz->valueint >= -720 && tz->valueint <= 840) {
        s.tz_minutes = tz->valueint;
    }
    s.demo = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(in, "demo"));
    if ((v = str_field(in, "lang"))) {
        s.zh = strcmp(v, "zh") == 0;
    }
    cJSON_Delete(in);

    if (!s.demo && !settings_configured(&s)) {
        return reply_error(req, "Wi-Fi, URL and token are required");
    }
    if (settings_save(&s) != ESP_OK) {
        return reply_error(req, "could not save");
    }
    ESP_LOGI(TAG, "settings saved, restarting");
    cJSON *o = cJSON_CreateObject();
    cJSON_AddBoolToObject(o, "ok", true);
    send_json(req, o);
    schedule_restart();
    return ESP_OK;
}

void portal_start(bool setup_mode)
{
    s_setup_mode = setup_mode;
    new_code();

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.lru_purge_enable = true;
    httpd_handle_t h;
    if (httpd_start(&h, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "http server failed");
        return;
    }
    const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page_get},
        {.uri = "/api/info", .method = HTTP_GET, .handler = info_get},
        {.uri = "/api/scan", .method = HTTP_GET, .handler = scan_get},
        {.uri = "/api/save", .method = HTTP_POST, .handler = save_post},
    };
    for (size_t i = 0; i < sizeof(uris) / sizeof(uris[0]); ++i) {
        httpd_register_uri_handler(h, &uris[i]);
    }
}

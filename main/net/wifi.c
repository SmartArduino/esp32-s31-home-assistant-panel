// SPDX-License-Identifier: Apache-2.0
#include "wifi.h"
#include "ha_client.h"
#include "status.h"

#include <stdio.h>
#include <string.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_netif_sntp.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "wifi";
static esp_netif_t *s_sta, *s_ap;
static int s_failures;
static bool s_sntp;
static bool s_sta_mode;
static esp_timer_handle_t s_retry;

static void retry_cb(void *arg) { esp_wifi_connect(); }

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_sta_mode) {
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (!s_sta_mode) {
            return;
        }
        ha_client_set_network(false);
        s_failures++;
        app_status_t *st = status_begin();
        if (st->net != NET_SETUP_AP) {
            st->net = s_failures >= 3 ? NET_FAILED : NET_CONNECTING;
            st->ip[0] = '\0';
        }
        status_commit();
        // 1 s, 2 s, 4 s ... up to 30 s between attempts, without blocking the event loop.
        const int delay_ms = s_failures < 6 ? (1000 << (s_failures - 1)) : 30000;
        esp_timer_stop(s_retry);
        esp_timer_start_once(s_retry, (uint64_t)(delay_ms > 30000 ? 30000 : delay_ms) * 1000);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *ev = data;
        s_failures = 0;
        wifi_ap_record_t ap = {0};
        esp_wifi_sta_get_ap_info(&ap);
        app_status_t *st = status_begin();
        st->net = NET_CONNECTED;
        snprintf(st->ip, sizeof(st->ip), IPSTR, IP2STR(&ev->ip_info.ip));
        st->rssi = ap.rssi;
        status_commit();
        ESP_LOGI(TAG, "got ip " IPSTR, IP2STR(&ev->ip_info.ip));
        if (!s_sntp) {
            s_sntp = true;
            esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
            esp_netif_sntp_init(&cfg);
        }
        ha_client_set_network(true);
    }
}

void wifi_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_sta = esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    esp_netif_set_hostname(s_sta, "home-panel");
    const esp_timer_create_args_t targs = {.callback = retry_cb, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&targs, &s_retry));
}

void wifi_start_sta(const char *ssid, const char *pass)
{
    wifi_config_t wc = {0};
    strlcpy((char *)wc.sta.ssid, ssid, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, pass, sizeof(wc.sta.password));
    wc.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    wc.sta.pmf_cfg.capable = true;
    wc.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;

    s_sta_mode = true;
    app_status_t *st = status_begin();
    st->net = NET_CONNECTING;
    strlcpy(st->ssid, ssid, sizeof(st->ssid));
    status_commit();

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
}

void wifi_start_setup_ap(void)
{
    // No look-alike characters, so the password is easy to type from the screen.
    static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
    char pass[9];
    for (int i = 0; i < 8; ++i) {
        pass[i] = alphabet[esp_random() % (sizeof(alphabet) - 1)];
    }
    pass[8] = '\0';
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    char ssid[33];
    snprintf(ssid, sizeof(ssid), "HomePanel-%02X%02X", mac[4], mac[5]);

    s_ap = esp_netif_create_default_wifi_ap();
    wifi_config_t wc = {0};
    strlcpy((char *)wc.ap.ssid, ssid, sizeof(wc.ap.ssid));
    wc.ap.ssid_len = (uint8_t)strlen(ssid);
    strlcpy((char *)wc.ap.password, pass, sizeof(wc.ap.password));
    wc.ap.authmode = WIFI_AUTH_WPA2_PSK;
    wc.ap.max_connection = 2;
    wc.ap.channel = 6;

    app_status_t *st = status_begin();
    st->net = NET_SETUP_AP;
    strlcpy(st->ap_ssid, ssid, sizeof(st->ap_ssid));
    strlcpy(st->ap_pass, pass, sizeof(st->ap_pass));
    strcpy(st->ip, "192.168.4.1");
    status_commit();

    // APSTA so the setup page can scan for networks.
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "setup AP %s", ssid);
}

int wifi_scan(wifi_ap_record_t *out, int max)
{
    wifi_scan_config_t sc = {.show_hidden = false};
    if (esp_wifi_scan_start(&sc, true) != ESP_OK) {
        return 0;
    }
    uint16_t n = (uint16_t)max;
    if (esp_wifi_scan_get_ap_records(&n, out) != ESP_OK) {
        return 0;
    }
    return n;
}

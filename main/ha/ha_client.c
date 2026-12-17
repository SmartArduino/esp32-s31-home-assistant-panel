// SPDX-License-Identifier: Apache-2.0
#include "ha_client.h"
#include "ha_proto.h"
#include "status.h"

#include <stdio.h>
#include <string.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_transport.h>
#include <esp_transport_ssl.h>
#include <esp_transport_tcp.h>
#include <esp_transport_ws.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include "cJSON.h"

static const char *TAG = "ha";

#define BIT_NET_UP   BIT0
#define READ_CHUNK   4096
#define MAX_MESSAGE  (4 * 1024 * 1024)

typedef struct {
    char domain[24];
    char service[32];
    char entity[64];
    char data[160];
} call_t;

static EventGroupHandle_t s_events;
static QueueHandle_t s_calls;
static char s_url[128];
static char s_token[512];
static char *s_buf;
static size_t s_cap;

static void *spiram_malloc(size_t size)
{
    void *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    return p ? p : malloc(size);
}

static void spiram_free(void *p) { heap_caps_free(p); }

static bool parse_url(const char *url, bool *tls, char *host, size_t host_len, int *port)
{
    const char *p = url;
    *tls = false;
    if (strncmp(p, "https://", 8) == 0 || strncmp(p, "wss://", 6) == 0) {
        *tls = true;
        p = strchr(p, '/') + 2;
    } else if (strncmp(p, "http://", 7) == 0 || strncmp(p, "ws://", 5) == 0) {
        p = strchr(p, '/') + 2;
    }
    size_t n = strcspn(p, ":/");
    if (n == 0 || n >= host_len) {
        return false;
    }
    memcpy(host, p, n);
    host[n] = '\0';
    *port = *tls ? 443 : 8123;
    if (p[n] == ':') {
        *port = atoi(p + n + 1);
    }
    return *port > 0 && *port < 65536;
}

static void ws_send(const char *json, size_t len, void *ctx)
{
    esp_transport_handle_t t = ctx;
    if (esp_transport_ws_send_raw(t, WS_TRANSPORT_OPCODES_TEXT | WS_TRANSPORT_OPCODES_FIN, json, (int)len,
                                  5000) < 0) {
        ESP_LOGW(TAG, "send failed");
    }
}

static bool ensure(size_t need)
{
    if (need <= s_cap) {
        return true;
    }
    if (need > MAX_MESSAGE) {
        return false;
    }
    size_t cap = s_cap ? s_cap : 16384;
    while (cap < need) {
        cap *= 2;
    }
    char *b = heap_caps_realloc(s_buf, cap, MALLOC_CAP_SPIRAM);
    if (!b) {
        return false;
    }
    s_buf = b;
    s_cap = cap;
    return true;
}

/** Read one complete message (all fragments). >0: length, 0: nothing, <0: error. */
static int read_message(esp_transport_handle_t t)
{
    size_t len = 0;
    for (;;) {
        if (!ensure(len + READ_CHUNK + 1)) {
            return -1;
        }
        int r = esp_transport_read(t, s_buf + len, READ_CHUNK, 5000);
        if (r < 0) {
            return -1;
        }
        const ws_transport_opcodes_t op = esp_transport_ws_get_read_opcode(t);
        const int payload = esp_transport_ws_get_read_payload_len(t);
        if (op == WS_TRANSPORT_OPCODES_CLOSE) {
            return -1;
        }
        if (r == 0 && payload <= 0) {
            if (len == 0) {
                return 0;  // timeout or a ping handled by the transport
            }
            continue;
        }
        size_t frame = (size_t)r;
        while ((int)frame < payload) {
            if (!ensure(len + (size_t)payload + 1)) {
                return -1;
            }
            r = esp_transport_read(t, s_buf + len + frame, payload - (int)frame, 5000);
            if (r <= 0) {
                return -1;
            }
            frame += (size_t)r;
        }
        len += frame;
        if (esp_transport_ws_get_fin_flag(t)) {
            s_buf[len] = '\0';
            return (int)len;
        }
    }
}

static void set_state(ha_state_t st, const char *detail, int retry_s)
{
    app_status_t *s = status_begin();
    s->ha = st;
    s->ha_retry_s = retry_s;
    if (detail) {
        strlcpy(s->ha_detail, detail, sizeof(s->ha_detail));
    }
    status_commit();
}

static void client_task(void *arg)
{
    int backoff_s = 2;
    for (;;) {
        xEventGroupWaitBits(s_events, BIT_NET_UP, pdFALSE, pdTRUE, portMAX_DELAY);

        bool tls = false;
        char host[96] = "";
        int port = 0;
        if (!parse_url(s_url, &tls, host, sizeof(host), &port)) {
            set_state(HA_UNREACHABLE, "Invalid Home Assistant URL", 0);
            vTaskDelay(portMAX_DELAY);
        }

        esp_transport_handle_t parent = tls ? esp_transport_ssl_init() : esp_transport_tcp_init();
        if (tls) {
            esp_transport_ssl_crt_bundle_attach(parent, esp_crt_bundle_attach);
        }
        esp_transport_handle_t ws = esp_transport_ws_init(parent);
        esp_transport_ws_set_path(ws, "/api/websocket");

        char detail[160];
        snprintf(detail, sizeof(detail), "%s:%d", host, port);
        set_state(HA_CONNECTING, detail, 0);
        ESP_LOGI(TAG, "connecting to %s://%s:%d", tls ? "wss" : "ws", host, port);

        bool auth_failed = false;
        if (esp_transport_connect(ws, host, port, 10000) == 0) {
            backoff_s = 2;
            ha_proto_start(ws_send, ws, s_token);
            for (;;) {
                call_t c;
                while (ha_proto_ready() && xQueueReceive(s_calls, &c, 0) == pdTRUE) {
                    ha_proto_call_service(c.domain, c.service, c.entity, c.data);
                }
                const int ready = esp_transport_poll_read(ws, 100);
                if (ready < 0) {
                    break;
                }
                if (ready > 0) {
                    const int n = read_message(ws);
                    if (n < 0) {
                        break;
                    }
                    if (n > 0 && !ha_proto_on_message(s_buf, (size_t)n)) {
                        auth_failed = true;
                        break;
                    }
                }
                if (!ha_proto_tick(esp_timer_get_time() / 1000)) {
                    ESP_LOGW(TAG, "no pong, reconnecting");
                    break;
                }
                if (!(xEventGroupGetBits(s_events) & BIT_NET_UP)) {
                    break;
                }
            }
            ha_proto_stop();
        }
        esp_transport_close(ws);
        esp_transport_destroy(ws);
        esp_transport_destroy(parent);

        if (auth_failed) {
            ESP_LOGE(TAG, "access token rejected; waiting for new settings");
            vTaskDelay(portMAX_DELAY);
        }
        snprintf(detail, sizeof(detail), "Can't reach %s:%d", host, port);
        set_state(HA_UNREACHABLE, detail, backoff_s);
        vTaskDelay(pdMS_TO_TICKS(backoff_s * 1000));
        backoff_s = backoff_s < 60 ? backoff_s * 2 : 60;
    }
}

void ha_client_start(const char *url, const char *token)
{
    strlcpy(s_url, url, sizeof(s_url));
    strlcpy(s_token, token, sizeof(s_token));
    cJSON_Hooks hooks = {.malloc_fn = spiram_malloc, .free_fn = spiram_free};
    cJSON_InitHooks(&hooks);  // registry dumps can be large: keep cJSON nodes in PSRAM
    s_events = xEventGroupCreate();
    s_calls = xQueueCreate(8, sizeof(call_t));
    xTaskCreatePinnedToCore(client_task, "ha", 8192, NULL, 5, NULL, 0);
}

void ha_client_set_network(bool up)
{
    if (!s_events) {
        return;
    }
    if (up) {
        xEventGroupSetBits(s_events, BIT_NET_UP);
    } else {
        xEventGroupClearBits(s_events, BIT_NET_UP);
    }
}

bool ha_client_call(const char *domain, const char *service, const char *entity_id, const char *data_json)
{
    if (!s_calls) {
        return false;
    }
    call_t c = {0};
    strlcpy(c.domain, domain, sizeof(c.domain));
    strlcpy(c.service, service, sizeof(c.service));
    strlcpy(c.entity, entity_id ? entity_id : "", sizeof(c.entity));
    strlcpy(c.data, data_json ? data_json : "", sizeof(c.data));
    if (xQueueSend(s_calls, &c, 0) != pdTRUE) {
        status_toast("Busy, try again");
        return false;
    }
    return true;
}

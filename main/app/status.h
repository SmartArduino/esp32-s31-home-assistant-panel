// SPDX-License-Identifier: Apache-2.0
// Connection status shared by the Wi-Fi, Home Assistant and UI tasks.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    NET_OFF = 0,
    NET_SETUP_AP,     // not configured: soft AP + setup page
    NET_CONNECTING,
    NET_CONNECTED,
    NET_FAILED,       // keeps retrying
} net_state_t;

typedef enum {
    HA_OFF = 0,
    HA_CONNECTING,
    HA_AUTHENTICATING,
    HA_LOADING,
    HA_READY,
    HA_AUTH_FAILED,
    HA_UNREACHABLE,
} ha_state_t;

typedef struct {
    bool configured;       // Wi-Fi + Home Assistant settings present
    bool demo;             // built-in demo home, no Home Assistant
    int brightness;        // backlight percent

    net_state_t net;
    char ssid[33];
    char ip[16];
    int rssi;
    char ap_ssid[33];      // setup access point
    char ap_pass[16];
    char setup_code[8];    // PIN the web page asks for once on the home network

    ha_state_t ha;
    char ha_url[128];
    char ha_version[24];
    char ha_detail[96];    // last error / progress text
    int ha_retry_s;        // seconds until the next attempt
    bool ever_ready;       // dashboard was shown at least once

    char toast[96];
    uint32_t toast_seq;

    uint32_t version;
} app_status_t;

void status_init(void);
app_status_t *status_begin(void);     // locks
void status_commit(void);             // bumps version, unlocks
void status_abort(void);              // unlocks without bumping
bool status_copy_if_changed(app_status_t *out, uint32_t *seen_version);
void status_toast(const char *fmt, ...);

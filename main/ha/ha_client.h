// SPDX-License-Identifier: Apache-2.0
// WebSocket connection to Home Assistant (ws:// or wss://) with reconnects.
#pragma once
#include <stdbool.h>

/** Start the client task. url: http(s)://host[:port], token: long-lived access token. */
void ha_client_start(const char *url, const char *token);
/** Tell the client whether Wi-Fi has an IP. */
void ha_client_set_network(bool up);
/** Queue a service call (safe from any task). data_json may be NULL. */
bool ha_client_call(const char *domain, const char *service, const char *entity_id, const char *data_json);

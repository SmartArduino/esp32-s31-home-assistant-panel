// SPDX-License-Identifier: Apache-2.0
// Home Assistant WebSocket API, transport-agnostic:
//   auth -> area / device / entity registries -> subscribe_entities -> live model
// https://developers.home-assistant.io/docs/api/websocket
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*ha_send_fn)(const char *json, size_t len, void *ctx);

/** Reset for a fresh connection. The token is copied. */
void ha_proto_start(ha_send_fn send, void *ctx, const char *token);
/** Feed one complete text message. Returns false if the connection should close. */
bool ha_proto_on_message(const char *json, size_t len);
/** Call every few hundred ms. Returns false if the server stopped answering pings. */
bool ha_proto_tick(int64_t now_ms);
/** Queue-free: call from the same task that feeds messages. data_json may be NULL. */
void ha_proto_call_service(const char *domain, const char *service, const char *entity_id,
                           const char *data_json);
bool ha_proto_ready(void);
void ha_proto_stop(void);

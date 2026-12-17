// SPDX-License-Identifier: Apache-2.0
// A built-in sample home so the panel can be tried without Home Assistant.
#pragma once
#include <stdbool.h>

/** Fill the model with the demo home (English or Chinese names). */
void demo_load(bool chinese);
/** Apply a service call locally, the way Home Assistant would. */
void demo_call(const char *domain, const char *service, const char *entity_id, const char *data_json);

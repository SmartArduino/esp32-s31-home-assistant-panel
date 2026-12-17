// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdbool.h>
#include <esp_wifi_types.h>

void wifi_init(void);
/** Join the home network (retries forever). */
void wifi_start_sta(const char *ssid, const char *pass);
/** Not configured yet: WPA2 access point "HomePanel-XXXX" with a random password. */
void wifi_start_setup_ap(void);
/** Blocking scan for the setup page. Returns the number of records written. */
int wifi_scan(wifi_ap_record_t *out, int max);

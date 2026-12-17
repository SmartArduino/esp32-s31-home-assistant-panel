// SPDX-License-Identifier: Apache-2.0
// Setup / settings web page (port 80). In setup-AP mode anyone on the panel's
// WPA2 access point may save; on the home network a 4-digit code shown on the
// panel is required.
#pragma once
#include <stdbool.h>

void portal_start(bool setup_mode);

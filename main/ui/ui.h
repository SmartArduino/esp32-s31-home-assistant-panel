// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdbool.h>
#include "lvgl.h"

/** Build every screen. zh: Chinese user interface. */
void ui_init(lv_display_t *disp, bool zh);
/** Pull new status / model snapshots into the UI. Call from the LVGL task before lv_timer_handler(). */
void ui_update(void);
/** Show or hide the clock screensaver (also dims the backlight). */
void ui_screensaver(bool on);
/** Dashboard room filter: DASH_ALL, DASH_OTHER or an area index. */
void ui_dash_filter(int filter);

#define DASH_ALL   (-2)
#define DASH_OTHER (-1)

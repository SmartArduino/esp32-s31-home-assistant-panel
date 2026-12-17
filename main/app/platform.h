// SPDX-License-Identifier: Apache-2.0
// Tiny portability layer so the UI, the model and the Home Assistant protocol
// code also build on a PC (tools/preview) without FreeRTOS.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

typedef SemaphoreHandle_t plat_lock_t;
static inline void plat_lock_init(plat_lock_t *l) { *l = xSemaphoreCreateRecursiveMutex(); }
static inline void plat_lock(plat_lock_t *l) { xSemaphoreTakeRecursive(*l, portMAX_DELAY); }
static inline void plat_unlock(plat_lock_t *l) { xSemaphoreGiveRecursive(*l); }
static inline void *plat_calloc(size_t n, size_t size)
{
    void *p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM);
    return p ? p : calloc(n, size);
}
static inline int64_t plat_now_ms(void) { return esp_timer_get_time() / 1000; }
static inline time_t plat_time(void) { return time(NULL); }
#else
typedef int plat_lock_t;
static inline void plat_lock_init(plat_lock_t *l) { *l = 0; }
static inline void plat_lock(plat_lock_t *l) { (void)l; }
static inline void plat_unlock(plat_lock_t *l) { (void)l; }
static inline void *plat_calloc(size_t n, size_t size) { return calloc(n, size); }
int64_t plat_now_ms(void);  // provided by the preview harness
time_t plat_time(void);     // fixed, so renders are reproducible
#endif

/* Hooks the UI calls; implemented by main.c on the device and by the preview. */
void platform_set_brightness(int percent, bool persist);
void platform_set_demo(bool on);      // persist and restart into / out of demo mode
void platform_set_language(bool zh);  // persist and restart with the other UI language
void platform_factory_reset(void);    // erase settings and restart
void platform_call_service(const char *domain, const char *service, const char *entity_id,
                           const char *data_json);

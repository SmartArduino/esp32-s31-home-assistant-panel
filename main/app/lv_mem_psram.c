// SPDX-License-Identifier: Apache-2.0
// LVGL allocator (CONFIG_LV_USE_CUSTOM_MALLOC): PSRAM first.
//
// A dashboard with a hundred entities makes thousands of small LVGL objects.
// With the default malloc they would all land in internal RAM, which Wi-Fi,
// TLS and the RGB panel need far more.
#include <stdlib.h>
#include <esp_heap_caps.h>
#include "lvgl.h"

#define CAPS_PSRAM (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define CAPS_ANY   (MALLOC_CAP_DEFAULT)

void lv_mem_init(void) {}
void lv_mem_deinit(void) {}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    (void)mem;
    (void)bytes;
    return NULL;
}

void lv_mem_remove_pool(lv_mem_pool_t pool) { (void)pool; }

void *lv_malloc_core(size_t size)
{
    void *p = heap_caps_malloc(size, CAPS_PSRAM);
    return p ? p : heap_caps_malloc(size, CAPS_ANY);
}

void *lv_realloc_core(void *p, size_t new_size)
{
    void *n = heap_caps_realloc(p, new_size, CAPS_PSRAM);
    return n ? n : heap_caps_realloc(p, new_size, CAPS_ANY);
}

void lv_free_core(void *p) { heap_caps_free(p); }

void lv_mem_monitor_core(lv_mem_monitor_t *mon)
{
    multi_heap_info_t info;
    heap_caps_get_info(&info, CAPS_PSRAM);
    mon->total_size = info.total_free_bytes + info.total_allocated_bytes;
    mon->free_size = info.total_free_bytes;
    mon->free_biggest_size = info.largest_free_block;
    mon->used_cnt = info.allocated_blocks;
    mon->free_cnt = info.free_blocks;
    mon->used_pct = mon->total_size ? (uint8_t)(100 - 100 * mon->free_size / mon->total_size) : 0;
    mon->frag_pct = 0;
}

lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }

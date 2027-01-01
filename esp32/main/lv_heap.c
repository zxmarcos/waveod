/*
 * The screen library's memory, all of it from PSRAM. Its objects and styles are many small blocks, which malloc
 * would take from the internal memory that Wi-Fi, USB and TLS need (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL).
 */
#include "lvgl.h"
#include "esp_heap_caps.h"
#include <string.h>

#define PSRAM   (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

void lv_mem_init(void)
{
}

void lv_mem_deinit(void)
{
}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    return NULL;                        /* the heap is the system's */
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
}

void *lv_malloc_core(size_t size)
{
    return heap_caps_malloc(size, PSRAM);
}

void *lv_realloc_core(void *p, size_t size)
{
    return heap_caps_realloc(p, size, PSRAM);
}

void lv_free_core(void *p)
{
    heap_caps_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon)
{
    memset(mon, 0, sizeof *mon);        /* the pedal task's log says what is free */
}

lv_result_t lv_mem_test_core(void)
{
    return LV_RESULT_OK;
}

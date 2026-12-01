#pragma once
// Allocatore LVGL nella PSRAM (8 MB) per lasciare la RAM interna a Wi-Fi/TLS.
#include <stddef.h>
#include <esp_heap_caps.h>
static inline void *lv_psram_malloc(size_t s) { return heap_caps_malloc(s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
static inline void lv_psram_free(void *p) { heap_caps_free(p); }
static inline void *lv_psram_realloc(void *p, size_t s) { return heap_caps_realloc(p, s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

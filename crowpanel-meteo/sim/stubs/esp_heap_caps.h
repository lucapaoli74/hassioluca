#pragma once
#include <stdlib.h>
#include <stddef.h>
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_INTERNAL (1 << 11)
static inline void *heap_caps_malloc(size_t s, unsigned c) { (void)c; return malloc(s); }
static inline void *heap_caps_calloc(size_t n, size_t s, unsigned c) { (void)c; return calloc(n, s); }
static inline void *heap_caps_realloc(void *p, size_t s, unsigned c) { (void)c; return realloc(p, s); }
static inline void heap_caps_free(void *p) { free(p); }
static inline size_t heap_caps_get_free_size(unsigned c) { return (c & MALLOC_CAP_SPIRAM) ? 7000000 : 180000; }

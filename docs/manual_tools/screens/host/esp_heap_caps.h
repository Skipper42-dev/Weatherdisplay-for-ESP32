#pragma once
#include "../mock/esp_heap_caps.h"
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_8BIT 0
#define heap_caps_free(p) free(p)
#define heap_caps_aligned_calloc(align, n, size, caps) calloc(n, size)
static inline size_t heap_caps_get_free_size(int) { return 0; }
static inline size_t heap_caps_get_largest_free_block(int) { return 0; }
static inline size_t heap_caps_get_minimum_free_size(int) { return 0; }

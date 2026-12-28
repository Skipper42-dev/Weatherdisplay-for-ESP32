#pragma once
#include "../mock/esp_heap_caps.h"
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_8BIT 0
#define heap_caps_free(p) free(p)
/*  A memory in pieces, for wx_shot.cpp: nothing larger than this is to be had. */
inline size_t host_heap_most = (size_t)-1;
#undef  heap_caps_malloc
#define heap_caps_malloc(n, caps) ((size_t)(n) > host_heap_most ? NULL : malloc(n))
#define heap_caps_aligned_calloc(align, n, size, caps) ((size_t)(n) * (size) > host_heap_most ? NULL : calloc(n, size))
static inline size_t heap_caps_get_free_size(int) { return host_heap_most; }
static inline size_t heap_caps_get_largest_free_block(int) { return 0; }
static inline size_t heap_caps_get_minimum_free_size(int) { return 0; }

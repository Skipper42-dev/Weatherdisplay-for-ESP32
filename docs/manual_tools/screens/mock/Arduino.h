/* Just enough of Arduino to compile the star map (src/sky.cpp and what it needs) and the
 * flights page (src/page_flights.cpp) on a PC. The clock is a variable: the *_shot.cpp
 * set the moment to draw. */
#pragma once
#include <algorithm>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include <vector>
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern uint32_t mock_now, mock_ms;
static inline uint32_t millis() { return mock_ms; }
static inline uint32_t micros() { return mock_ms * 1000u; }

/* Central European winter time, as most figures are set in December; a *_shot.cpp may
 * change it. */
inline int mock_zone = 3600;
static inline void mock_localtime(const time_t *t, struct tm *o) { time_t u = *t + mock_zone; *o = *gmtime(&u); }
#define localtime_r mock_localtime

/* FreeRTOS: one task, so every semaphore is free. */
typedef void *SemaphoreHandle_t;
#define pdTRUE 1
#define pdMS_TO_TICKS(ms) (ms)
static inline int  xSemaphoreTake(SemaphoreHandle_t, int) { return pdTRUE; }
static inline void xSemaphoreGive(SemaphoreHandle_t) {}
static inline SemaphoreHandle_t xSemaphoreCreateMutex() { static int m; return &m; }

static inline size_t mock_strlcpy(char *d, const char *s, size_t n)
{
  const size_t l = strlen(s);
  if (n) { const size_t c = std::min(l, n - 1); memcpy(d, s, c); d[c] = 0; }
  return l;
}
#define strlcpy mock_strlcpy
static inline size_t mock_strlcat(char *d, const char *s, size_t n)
{
  const size_t dl = strnlen(d, n);
  if (dl == n) return n + strlen(s);
  return dl + mock_strlcpy(d + dl, s, n - dl);
}
#define strlcat mock_strlcat

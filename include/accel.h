/*======================================================================================
 *  accel - rectangles filled and copied by the ESP32-P4's pixel engines
 *
 *  The P4 has a pixel processing accelerator (PPA) and a two-dimensional DMA. For large
 *  rectangles in PSRAM both beat the CPU, which moves them a cache line at a time. Measured
 *  on the CrowPanel P4, 23 Dec 2026, RGB565, in us:
 *
 *                      fill: PPA    CPU       copy: DMA    CPU
 *      1024 x 600           3 514  17 500          8 025  25 000
 *       200 x 100             206     784            386
 *       100 x  50             113     118            190
 *        40 x  20              89      20            130
 *
 *  Each function returns false when it has not done the job - no such engine (the S3
 *  boards), a buffer it cannot use, an error - and the caller then does it with the CPU.
 *
 *  Both wait for the end, and other tasks run meanwhile. One task at a time: setup(), then
 *  ui_task.
 *====================================================================================*/
#ifndef ACCEL_H
#define ACCEL_H

#include <stdint.h>
#ifdef ESP_PLATFORM
#include <sdkconfig.h>
#endif

#if defined(CONFIG_IDF_TARGET_ESP32P4)
  #define PANEL_ACCEL       1
#else
  #define PANEL_ACCEL       0
#endif

/*  From this many pixels on the engines are ahead of the CPU; for the painter (lv_paint.cpp). */
#define ACCEL_MIN_PX        6000

/*  Buffers have to start on a cache line, and so does every row in them. */
#define ACCEL_ALIGN         64

#if PANEL_ACCEL
/*  `w` x `h` pixels in RGB565 `c`, from column `x` of the row at `row`; `stride` in bytes. */
bool accel_fill(void *row, uint32_t stride, int x, int w, int h, uint16_t c);

/*  `w` x `h` RGB565 pixels from sx, sy in `src` to dx, dy in `dst`; strides in pixels. */
bool accel_copy(const uint16_t *src, int src_stride, int sx, int sy,
                uint16_t *dst, int dst_stride, int dx, int dy, int w, int h);
#else
static inline bool accel_fill(void *, uint32_t, int, int, int, uint16_t) { return false; }
static inline bool accel_copy(const uint16_t *, int, int, int, uint16_t *, int, int, int, int, int)
{ return false; }
#endif

#endif /* ACCEL_H */

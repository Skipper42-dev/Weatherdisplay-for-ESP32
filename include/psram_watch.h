/*======================================================================================
 *  psram_watch.h - a running PSRAM check for PSRAM at 120 MHz (rgb800c, rgb800e_120M)
 *
 *  Octal PSRAM at 120 MHz DDR is calibrated once, at boot. Espressif's warning: once
 *  the chip temperature has moved by roughly 20 degC from the boot temperature,
 *  PSRAM accesses can fail at random. ESP-IDF's own countermeasure (re-tuning from
 *  the temperature sensor, CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR)
 *  only starts for GigaDevice or Micron flash; the -7C's Macronix flash makes the
 *  start-up abort ("The flash model has not been verified support this feature").
 *
 *  So instead of guessing, this measures: every 30 s a 256 kB PSRAM block (four
 *  times the data cache, so the bytes really travel over the bus) is filled with a
 *  pseudo-random pattern, left alone for 100 ms and read back. On the CrowPanel, which
 *  has 8 MB rather than the 7C's 16, the block is 128 kB - twice the cache, so at least
 *  half of it still comes back over the bus: its 256 kB, held for good, left the lowest
 *  free PSRAM at 156 kB (20 Dec 2026). Errors are logged at
 *  once, together with the chip temperature and its distance from the boot value;
 *  a summary line comes every 10 minutes:
 *
 *      psram120: 20 checks, 0 errors, chip 44.1 degC (boot 31.0, seen 30.6..44.9)
 *
 *  Only built when the PSRAM runs at 120 MHz; otherwise psram_watch_begin() is empty.
 *====================================================================================*/
#pragma once
#include <Arduino.h>
#include <sdkconfig.h>
#include "logring.h"

/*  PSRAM_WATCH_FORCE builds the check at any PSRAM speed (compile test, or to see
 *  what the numbers look like at 80 MHz). */
#if defined(CONFIG_SPIRAM_SPEED_120M) || defined(PSRAM_WATCH_FORCE)
#include <esp_heap_caps.h>

#if defined(BOARD_CROWPANEL7)
#define PSRAM_WATCH_BYTES     (128u * 1024u)    /* 8 MB of PSRAM, see above */
#else
#define PSRAM_WATCH_BYTES     (256u * 1024u)
#endif
#define PSRAM_WATCH_PERIOD_MS 30000u
#define PSRAM_WATCH_REPORT    20u           /* checks between summary lines: 10 min */

static uint32_t *psram_watch_buf = nullptr;
static float     psram_watch_t_boot = 0, psram_watch_t_min = 1e9f, psram_watch_t_max = -1e9f;
/*  For chip_info() (main.cpp): single words, written by the check's task alone. */
static volatile float    psram_watch_t      = NAN;
static volatile uint32_t psram_watch_checks = 0, psram_watch_errors = 0;

static inline uint32_t psram_watch_next(uint32_t x)
{
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  return x;
}

static void psram_watch_task(void *)
{
  const size_t n = PSRAM_WATCH_BYTES / 4;
  uint32_t checks = 0, errors = 0, seed = 0x2545F491u;      /* the globals are for the readers */

  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(PSRAM_WATCH_PERIOD_MS));

    /*  write */
    uint32_t x = seed;
    for (size_t i = 0; i < n; i++) { x = psram_watch_next(x); psram_watch_buf[i] = x; }
    vTaskDelay(pdMS_TO_TICKS(100));

    /*  read back */
    uint32_t bad = 0, first_i = 0, first_exp = 0, first_got = 0;
    x = seed;
    for (size_t i = 0; i < n; i++) {
      x = psram_watch_next(x);
      const uint32_t got = psram_watch_buf[i];
      if (got != x) {
        if (!bad) { first_i = i; first_exp = x; first_got = got; }
        bad++;
      }
    }
    seed = psram_watch_next(seed ^ 0x9E3779B9u);
    checks++;

    const float t = temperatureRead();
    if (t < psram_watch_t_min) psram_watch_t_min = t;
    if (t > psram_watch_t_max) psram_watch_t_max = t;

    errors            += bad;
    psram_watch_t      = t;
    psram_watch_checks = checks;
    psram_watch_errors = errors;

    if (bad) {
      Log.printf("psram120: ERROR %u bad words in %u kB, first at %p: wrote %08X, read %08X; "
                 "chip %.1f degC, %+.1f from boot (%.1f)\n",
                 (unsigned)bad, (unsigned)(PSRAM_WATCH_BYTES / 1024),
                 (void *)&psram_watch_buf[first_i], (unsigned)first_exp, (unsigned)first_got,
                 t, t - psram_watch_t_boot, psram_watch_t_boot);
    }
    if (checks % PSRAM_WATCH_REPORT == 0 || checks == 1) {
      Log.printf("psram120: %u checks, %u errors, chip %.1f degC (boot %.1f, seen %.1f..%.1f)\n",
                 (unsigned)checks, (unsigned)errors, t, psram_watch_t_boot,
                 psram_watch_t_min, psram_watch_t_max);
    }
  }
}

static inline void psram_watch_begin(void)
{
  psram_watch_buf = (uint32_t *)heap_caps_malloc(PSRAM_WATCH_BYTES, MALLOC_CAP_SPIRAM);
  psram_watch_t_boot = temperatureRead();
  psram_watch_t_min = psram_watch_t_max = psram_watch_t_boot;
  psram_watch_t     = psram_watch_t_boot;
  if (!psram_watch_buf) {
    Log.printf("psram120: no %u kB of PSRAM for the running check\n", (unsigned)(PSRAM_WATCH_BYTES / 1024));
    return;
  }
  xTaskCreatePinnedToCore(psram_watch_task, "psramchk", 3072, nullptr, 1, nullptr, 0);
  Log.printf("psram120: running check every %u s on %u kB, chip %.1f degC at boot; "
             "Espressif's limit is about 20 degC of drift from that\n",
             (unsigned)(PSRAM_WATCH_PERIOD_MS / 1000), (unsigned)(PSRAM_WATCH_BYTES / 1024),
             psram_watch_t_boot);
}

#else
static inline void psram_watch_begin(void) { }
#endif

/*======================================================================================
 *  climate_log — indoor/outdoor history for the climate page
 *
 *  Two rings over the same data: 24 hours at 5-minute resolution for the detail
 *  view, and a full year at 1-hour resolution behind it. Each slot holds six values
 *  (temperature, humidity and pressure, indoors and out) stored as scaled int16
 *  rather than float, which halves both the RAM and the file and is still good to
 *  0.1 of a unit.
 *
 *  Samples are averages over the slot, not point readings, so a single spike while
 *  the window is open does not become the whole five minutes.
 *
 *  The hourly ring is persisted to a ring FILE on LittleFS, not to NVS. A year of
 *  hourly samples is 105 kB, which NVS has no business holding, and a file lets the
 *  commit write the twelve bytes that changed rather than rewriting a blob. The
 *  5-minute ring, 4 kB, is written whole, once an hour and before a restart that was
 *  asked for: the 24 h view loses nothing over an update and an hour at most over a power
 *  cut, for 24 writes a day instead of 288.
 *
 *  CO2, which only a device with an SCD4x measures, is a seventh value kept in an
 *  array of its own beside each ring, with a small file of its own, so that the
 *  six-value record and /climate.dat are the same on every device.
 *
 *  A gap — the device was off, or WiFi was down — is stored as explicit "no data"
 *  slots, so a chart breaks the trace there instead of drawing a straight line
 *  across the missing time.
 *====================================================================================*/
#ifndef CLIMATE_LOG_H
#define CLIMATE_LOG_H

#include <Arduino.h>
#include <math.h>

/*  The ring file. Public because the web server offers it for download;
 *  its header layout is documented in climate_log.cpp. */
#define CLIM_FILE      "/climate.dat"
#define CLIM_CO2_FILE  "/climate_co2.dat"
#define CLIM_FINE_FILE "/climate_24h.dat"

#define CLIM_FINE_N    288          /* 24 h at 5 min   -> 3.4 kB   */
#define CLIM_FINE_DT   300
#define CLIM_HOUR_N   8760          /* 365 d at 1 h    -> 105 kB   */
#define CLIM_HOUR_DT  3600

/*  Scaled-integer sentinel for "nothing was measured in this slot". INT16_MIN is
 *  safe: no plausible reading encodes to it. */
#define CLIM_NA        ((int16_t)(-32768))

typedef struct {
  int16_t t_in,  h_in,  p_in;       /* degC*10, %*10, (hPa-1000)*10 */
  int16_t t_out, h_out, p_out;
} clim_sample_t;

typedef struct {
  clim_sample_t *buf;
  uint16_t       n;                 /* capacity                              */
  uint16_t       count;             /* slots filled, <= n                    */
  uint16_t       head;              /* next slot to write                    */
  uint32_t       dt;                /* seconds per slot                      */
  uint32_t       last;              /* unix time of the newest slot          */
  int16_t       *co2;               /* ppm per slot, same indices as buf     */
} clim_ring_t;

/*----- scaling ----------------------------------------------------------------------*/

static inline int16_t clim_enc_t(float v)
{
  if (isnan(v) || v < -300.0f || v > 300.0f) return CLIM_NA;
  return (int16_t)lroundf(v * 10.0f);
}
static inline float clim_dec_t(int16_t v)
{
  return (v == CLIM_NA) ? NAN : (float)v / 10.0f;
}
static inline int16_t clim_enc_p(float hpa)
{
  if (isnan(hpa) || hpa < 700.0f || hpa > 1200.0f) return CLIM_NA;
  return (int16_t)lroundf((hpa - 1000.0f) * 10.0f);
}
static inline float clim_dec_p(int16_t v)
{
  return (v == CLIM_NA) ? NAN : 1000.0f + (float)v / 10.0f;
}

/*  CO2 in whole ppm. The sensor's range ends at 40000, of which an int16 holds
 *  32767 - more than any room reaches. */
static inline int16_t clim_enc_co2(float ppm)
{
  if (isnan(ppm) || ppm < 1.0f) return CLIM_NA;
  if (ppm > 32767.0f) ppm = 32767.0f;
  return (int16_t)lroundf(ppm);
}
static inline float clim_dec_co2(int16_t v)
{
  return (v == CLIM_NA) ? NAN : (float)v;
}

/*----- lifecycle --------------------------------------------------------------------*/

/*  Allocates both rings in PSRAM and reloads them from their files. Must be
 *  called AFTER LittleFS.begin(), or there is nowhere to read from. Returns false if
 *  the allocation failed, in which case clim_tick() is a no-op and the page says so
 *  rather than crashing. */
bool clim_begin(void);

/*  Call once a second with whatever is currently known; pass NAN for anything that
 *  is not. The module decides for itself when a slot is due, so there is no cadence
 *  to keep in step with. `now_unix` of 0 (clock not set yet) is ignored. */
void clim_tick(uint32_t now_unix,
               float t_in,  float h_in,  float p_in,
               float t_out, float h_out, float p_out,
               float co2_in = NAN);

/*  Throws the whole history away: both rings, the pending averages, and the file.
 *
 *  For recalibrating a sensor. The stored samples are raw int16 with no record of
 *  which correction was in force when each was written, so once the correction
 *  changes there is nothing honest to do with the old ones - a year of history at
 *  the wrong offset is worse than no history, because it looks like data. Clearing
 *  is the deliberate alternative to rewriting them.
 *
 *  Safe at any moment in the history's life: clim_tick() simply starts filling an
 *  empty ring again, and the pages that draw from it already handle count == 0
 *  because that is what a fresh device looks like.
 *
 *  NOT safe from any task. Nothing in this module locks, so call it from the task
 *  that calls clim_tick() and draws from the rings; the web handler hands
 *  the request over through clim_clear_req for that reason. */
void clim_reset(void);

/*  Writes the history files again, whole, from the rings in RAM. For the moment
 *  after a new filesystem image has been written over the old one (POST /update):
 *  the rings still hold the history, the files that held it are gone. Same caveat
 *  as clim_reset() about tasks - the web server calls it while ui_task is parked
 *  (ota_active). False if the history was never allocated or a write failed. */
bool clim_save_all(void);

/*  Writes the 5-minute ring alone; clim_tick() does it every hour. For the moment before
 *  a restart, and from the task that calls clim_tick() (clim_save_req). */
bool clim_save_fine(void);

/*----- reading ----------------------------------------------------------------------*/

const clim_ring_t *clim_fine(void);
const clim_ring_t *clim_hour(void);

/*  Sample `i` of the ring, oldest first: i = 0 is the oldest retained slot and
 *  i = count-1 the newest. Returns NULL for an out-of-range index. The slot's time
 *  is clim_time_of(r, i). */
const clim_sample_t *clim_get(const clim_ring_t *r, uint16_t i);
uint32_t             clim_time_of(const clim_ring_t *r, uint16_t i);

/*  The CO2 value of sample `i`, in ppm, or NAN where none was measured. */
float                clim_co2(const clim_ring_t *r, uint16_t i);

/*  How many trailing samples of `r` cover the last `seconds`, clamped to what the
 *  ring actually holds. Lets one ring serve several spans: the 7-day view is the
 *  last 168 samples of the same year-long hourly ring the 1-year view plots whole. */
uint16_t clim_span_samples(const clim_ring_t *r, uint32_t seconds);

/*  Change in pressure over the last `hours`, in hPa, from whichever of the two
 *  pressure channels has data. While the history is shorter than that, the change since
 *  it began; NAN with fewer than three samples. */
float clim_pressure_delta(float hours);

/*----- derived quantities -----------------------------------------------------------
 *  Magnus formula with the Sonntag coefficients over water. Good to about 0.1 K
 *  between -45 and +60 degC, which is the whole range this thing will ever see. */

float dew_point_c(float t_c, float rh_pct);

/*  Absolute humidity in g of water per m3 of air. This is the number that decides
 *  whether opening a window dries the room or wets it; relative humidity cannot
 *  answer that on its own because it moves with temperature. */
float abs_humidity_gm3(float t_c, float rh_pct);

#endif /* CLIMATE_LOG_H */

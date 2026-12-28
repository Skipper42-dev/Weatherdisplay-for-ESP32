/*======================================================================================
 *  outlook — do I need an umbrella, and what does the night bring?
 *
 *  Two answers, each worked out from the OpenWeather forecast that is there anyway and
 *  shown with a symbol on the weather page (outlook_ui.cpp):
 *
 *    rain   the next 12 hours, from the minute forecast where it reaches and from the
 *           hourly one after that
 *    cold   the night until 10 o'clock: slippery roads, frozen windscreens, frost. From
 *           15 o'clock on; by day only slippery roads, until 20 o'clock
 *
 *  The limits were tried on hourly weather of Hamburg, 2011-2022, against the days on
 *  which the DWD's observers saw hoar frost or glaze (docs/CONTEXT.md). A pane under a
 *  clear, calm sky gets colder than the air and frosts over when it falls below both
 *  0 degrees and the dew point; that finds 7 of 10 such mornings and is right in 7 of 10.
 *  Glaze is found in 3 to 4 of 10 cases only: no triangle is no all-clear.
 *
 *  No state of its own but the rain of the last hours, so it runs on a PC as it is.
 *====================================================================================*/
#ifndef OUTLOOK_H
#define OUTLOOK_H

#include <Arduino.h>
#include "main.h"

#define OL_AHEAD_S       (12UL * 3600UL)   /* how far the umbrella looks ahead           */
#define OL_STORM_S       (6UL * 3600UL)    /* ... and a thunderstorm                     */
#define OL_WET_MM        0.2f              /* an hour counts as wet from this, mm ...    */
#define OL_WET_POP       0.3f              /* ... and this probability                   */
#define OL_WET_MMH       0.1f              /* a minute, mm/h; as on the radar page       */
#define OL_SHOWER_GAP    10                /* dry minutes that end a shower              */

#define OL_NIGHT_FROM    15                /* the night is shown from this hour ...      */
#define OL_NIGHT_TO      10                /* ... and looked at until this one           */
#define OL_DAY_TO        20                /* by day, slippery roads until this one      */
#define OL_PANE_DROP     5.0f              /* a pane under a clear, calm sky: degrees below the air */
#define OL_PANE_WIND     8.0f              /* m/s from which the wind keeps it at the air's */
#define OL_SLIP_T        1.0f              /* rain or snow up to this is slippery        */
#define OL_SLIP_MM       0.1f              /* ... from this amount in an hour            */
#define OL_WET_ROAD_S    (6UL * 3600UL)    /* so long a road stays wet and can freeze    */
#define OL_WET_ROAD_MM   0.2f              /* ... after this much                        */

/*  By rising importance; a higher one wins. */
typedef enum { OL_RAIN_UNKNOWN = 0, OL_RAIN_NONE, OL_RAIN_LATER, OL_RAIN_SOON, OL_RAIN_NOW, OL_RAIN_STORM } ol_rain_t;
typedef enum { OL_COLD_NONE = 0, OL_COLD_FROST, OL_COLD_SCRAPE, OL_COLD_SLIPPERY, OL_COLD_ICE } ol_cold_t;

/*  What falls, from OpenWeather's condition code for the hour in which it does (now, or
 *  when it begins): 611..616 are sleet and rain with snow, the other 6xx snow. */
typedef enum { OL_FALL_RAIN = 0, OL_FALL_SLEET, OL_FALL_SNOW } ol_fall_t;

typedef struct outlook_t {
  uint8_t  rain;             /* ol_rain_t                                                */
  uint8_t  fall;             /* ol_fall_t                                                */
  uint16_t code;             /* ... and the code itself, 0 = dry                         */
  bool     here;             /* rain or thunderstorm is here already: rain_t is its end  */
  uint32_t rain_t;           /* when that changes: it begins or ends; 0 = not in sight   */
  uint8_t  cold;             /* ol_cold_t                                                */
  bool     night;            /* the night was looked at, not just the day                */
  uint32_t cold_t;           /* first slippery hour, 0 = none                            */
  float    t_min;            /* lowest temperature in the hours looked at, NAN = none    */
  uint32_t t_min_t;
} outlook_t;

/*  Remembers an hour's rain for the wet road, since the forecast begins with the hour
 *  now running. mm = 0 for a dry one. */
void outlook_note_hour(uint32_t dt, float mm);

bool outlook_wet(const ow_hour_t &h);

/*  What falls now, mm/h, 0 = dry: from the minutes if there are enough, else the hour. `min` and
 *  data_mux as for outlook_eval(). */
float outlook_rate(uint32_t now, const ow_hour_t *h, int n, const float *min, int min_n);

/*  `min` is the minute forecast from the current minute on (ow_minutes_now()). The caller
 *  holds data_mux if `h` is the live series. */
void outlook_eval(uint32_t now, float lat, float lon, const ow_hour_t *h, int n,
                  const float *min, int min_n, outlook_t *o);

#endif /* OUTLOOK_H */

/*======================================================================================
 *  airquality — OpenWeather air pollution and the DWD Pollenflug-Gefahrenindex
 *
 *  Both are fetch-and-parse only; nothing here draws. Call them from the network
 *  task and read the structs from the UI task.
 *
 *  Air pollution comes from the same OpenWeather key as the forecast, on the free
 *  2.5 Air Pollution endpoint: AQI 1..5 plus the component concentrations.
 *
 *  Pollen comes from opendata.dwd.de, needs no key, and is updated once a day
 *  around 11:00 local. The file covers the whole country, so the region has to be
 *  picked out of it. The region is a setting (cfg.pollen_region / cfg.pollen_part);
 *  the table of DWD ids is beside POLLEN_URL in airquality.cpp.
 *====================================================================================*/
#ifndef AIRQUALITY_H
#define AIRQUALITY_H

#include <Arduino.h>

/*----- air pollution ----------------------------------------------------------------*/

typedef struct {
  bool     valid;
  uint32_t dt;                      /* unix time of the reading   */
  int      aqi;                     /* 1 = good .. 5 = very poor; 0 = unknown */
  float    pm2_5, pm10, no2, o3, so2, co, nh3;   /* ug/m3 */
} air_t;

/*  Fills `out` from `url`, which must already have the coordinates and the API key
 *  substituted in. Returns false and writes a short reason into `err` on failure;
 *  `out` is left untouched so a failed refresh does not lose the last good values. */
bool air_fetch(const char *url, air_t *out, char *err, size_t errlen);

/*  OpenWeather's own 1..5 scale. Returns "" for 0. */
const char *air_aqi_label(int aqi);

/*  Reference concentration for the bar charts, in ug/m3: the EU annual limit value
 *  or the WHO 24-hour guideline, whichever is the one normally quoted. A bar at
 *  100% is therefore "at the limit", not "as bad as it gets". */
float air_reference(int which);           /* 0 pm2_5, 1 pm10, 2 no2, 3 o3 */

/*----- pollen -----------------------------------------------------------------------*/

#define POLLEN_TYPES   8

/*  Severity is DWD's index on a half-step scale, flattened to 0..6:
 *      0 none, 1 none-to-low, 2 low, 3 low-to-moderate,
 *      4 moderate, 5 moderate-to-high, 6 high.      -1 means no data. */
typedef struct {
  bool     valid;
  int8_t   today[POLLEN_TYPES];
  int8_t   tomorrow[POLLEN_TYPES];
  char     region[48];              /* as the file names it             */
  char     partregion[48];
  char     last_update[28];         /* the file's own timestamp string  */
} pollen_t;

/*  Display names in German, in order, with umlauts. The keys used inside the JSON are
 *  the ASCII forms and live in the .cpp. */
extern const char *const pollen_name[POLLEN_TYPES];

/*  The name to show: pollen_name[] in German, the English one otherwise.
 *  pollen_name[] itself stays German, because the Home Assistant ids are made
 *  from it and must not change with the language. */
const char *pollen_display_name(int i);

/*  Fetches the national file and extracts one region. `partregion` of -1 means
 *  "whatever the first entry for this region is", which is the right answer for
 *  the regions DWD does not subdivide and a sane default for the ones it does.
 *  The matched names are copied into `out` so the page can show which area the
 *  numbers actually describe. */
bool pollen_fetch(int region, int partregion, pollen_t *out, char *err, size_t errlen);

/*  Short label for a severity in the display's language, "gering-mittel" or
 *  "low-moderate". "" for -1. */
const char *pollen_label(int8_t severity);

#endif /* AIRQUALITY_H */

/*======================================================================================
 *  aurora — will the northern lights be visible tonight?
 *
 *  Three things have to come together: a strong geomagnetic storm, a dark sky and
 *  no clouds. The first comes from NOAA's Space Weather Prediction Center, the
 *  planetary Kp index in 3-hour slots - a week observed, the current slot
 *  estimated and three days predicted - in one small JSON file, no key needed:
 *
 *      https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json
 *
 *  Darkness is worked out here from the sun's position (nautical twilight, the sun
 *  12 degrees below the horizon), and the clouds come with the OpenWeather data.
 *
 *  Hamburg needs about Kp 6 for an aurora to show over the northern horizon; from
 *  Kp 5 it is possible on a good night away from city lights. Those are the two
 *  levels the start page tells apart by colour.
 *
 *  Fetch-and-parse like elbe.cpp: aurora_fetch() from net_task, everything else
 *  reads aurora_data under data_mux.
 *====================================================================================*/
#ifndef AURORA_H
#define AURORA_H

#include <Arduino.h>
#include <ArduinoJson.h>

#define AURORA_MAX_SLOTS   96          /* 10 days of 3-hour slots                */
#define AURORA_SLOT_S      (3 * 3600)
#define AURORA_KP_LIKELY   6.0f        /* Kp from which it is likely in Hamburg   */
#define AURORA_KP_POSSIBLE 5.0f        /* ... and from which it is possible       */
#define AURORA_TWILIGHT    (-12.0f)    /* sun elevation counted as dark, degrees  */
#define AURORA_OVERCAST    75.0f       /* % cloud cover from which it is hidden   */

typedef enum { AK_OBSERVED = 0, AK_ESTIMATED, AK_PREDICTED } aurora_kind_t;

typedef struct {
  uint32_t t;                          /* start of the slot, unix time            */
  float    kp;
  uint8_t  kind;                       /* aurora_kind_t                           */
} aurora_slot_t;

typedef struct {
  bool          valid;
  uint32_t      fetched;
  uint8_t       n;
  aurora_slot_t s[AURORA_MAX_SLOTS];
} aurora_t;

/*  What the page, the popup and MQTT show - all derived from aurora_data, the time
 *  and the location, by aurora_eval(). */
typedef struct aurora_view_t {
  bool     valid;
  bool     dark_now;
  uint32_t dark_from, dark_to;         /* tonight's dark window (from = now if dark) */
  float    kp_now;                     /* current slot, NAN if unknown            */
  uint8_t  kp_now_kind;
  float    kp_night;                   /* highest Kp in the dark window           */
  uint32_t kp_night_t;                 /* start of that slot                      */
  uint8_t  kp_night_kind;
  int8_t   level;                      /* 0 none, 1 possible, 2 likely; -1 unknown */
  float    clouds_now;                 /* %, NAN if unknown                       */
  float    clouds_night;               /* mean over the dark window, NAN if unknown */
  bool     visible_now;                /* dark, Kp >= possible, sky mostly clear  */
} aurora_view_t;

extern aurora_t *aurora_data;          /* PSRAM, allocated by aurora_begin()     */
extern char      aurora_msg[64];

bool   aurora_begin(void);
bool   aurora_fetch(SemaphoreHandle_t mux);

/*  Also for tests on a PC (AURORA_HOST_TEST). */
bool   aurora_parse(JsonDocument &doc, aurora_t *a, char *err, size_t errlen);
float  sun_elevation_deg(uint32_t t, float lat, float lon);

/*  The outlook, in two steps. First the dark hours of the night at the place, dark_*;
 *  that is several hundred sun positions in double precision, so data_mux is not to be
 *  held for it. Then what they bring. Cloud cover comes from the caller (current, and
 *  hourly values with their times) so that this file does not depend on the OpenWeather
 *  structures; here the caller holds data_mux. */
void   aurora_night(uint32_t now, float lat, float lon, aurora_view_t *v);
void   aurora_eval(const aurora_t *a, uint32_t now, float clouds_now, const uint32_t *hour_t,
                   const float *hour_clouds, int hours, aurora_view_t *v);

/*  "geschätzt" / "estimated" and so on, in the display language. */
const char *aurora_kind_name(uint8_t kind);
/*  The verdict for a level, in the display language. */
const char *aurora_level_name(int8_t level);
/*  NOAA G scale for a Kp value: "G1".."G5", or "" below storm level. */
const char *aurora_g_scale(float kp);

#endif /* AURORA_H */

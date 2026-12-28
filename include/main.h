#ifndef MAIN_H
#define MAIN_H

#include <Arduino.h>

/*----- how much of each OpenWeather series is kept ----------------------------------*/
#define OW_DAYS        4       /* forecast columns on the weather page           */
#define OW_HOURS      48       /* One Call 3.0 returns 48 hourly entries         */
#define OW_MINUTES    60       /* ... and 60 minutely ones, where it has them    */
#define OW_ALERTS      3       /* more than three warnings at once is a bad day  */

typedef struct
{
    float temperature;
    float humidity;
    float pressure;
} bme_var_t;

typedef struct {
  float    temperature;
  float    feels_like;
  float    humidity;
  float    pressure;
  float    dew_point;
  float    uvi;
  float    wind_speed;
  float    wind_gust;
  uint32_t wind_speed_bft;
  uint32_t wind_dir;
  uint32_t moon_phase;
  uint32_t sun_rise;
  uint32_t sun_set;
  uint32_t moon_rise;      /* the next moonrise / moonset, unix;  */
  uint32_t moon_set;       /* 0 when OpenWeather has none         */
  float    clouds;         /* % cloud cover, NAN if not sent      */
  uint32_t id;             /* condition code, 0 if not sent       */
  float    visibility;     /* m, at most 10000; NAN if not sent   */
} ow_var_t;

typedef struct {
  float    temp_min;
  float    temp_max;
  float    pressure;
  float    wind_speed;
  uint32_t wind_deg;
  float    wind_gust;
  float    rain;
  float    snow;
  float    pop;            /* 0..1, probability of precipitation */
  uint32_t sunrise;
  uint32_t sunset;
  uint32_t id;
  float    clouds;         /* % cloud cover                        */
} ow_forecast_t;

/*  One hour of the 48-hour series, for the chart on PAGE_HOURLY and what the
 *  weather page says of rain and frost (outlook.h). */
typedef struct {
  uint32_t dt;
  float    temp;
  float    pop;            /* 0..1                               */
  float    precip;         /* mm in that hour, rain plus snow    */
  uint32_t id;
  float    clouds;         /* % cloud cover, NAN if not sent     */
  float    dew_point;      /* NAN if not sent                    */
  float    wind_speed;     /* m/s, NAN if not sent               */
} ow_hour_t;

/*  One warning as OpenWeather relays it — for Germany these come from the DWD.
 *  The `description` field is deliberately not kept: it runs to several hundred
 *  characters, and the headline plus the window is what fits on a 480 px bar. */
typedef struct {
  char     event[64];
  char     sender[40];
  uint32_t start;
  uint32_t end;
} ow_alert_t;

/*  Pages, arranged as a plus. Left and right move along the row, which wraps, so
 *  they are a ring. Up and down only do anything on the weather page.
 *
 *          CLIMATE
 *             |
 *   WEATHER -- RADAR -- HOURLY -- ELBE -- FLIGHTS
 *      |   `---------------------------------------'   (the row wraps)
 *     AIR
 *
 *  The column hangs off WEATHER, not off the middle of the row. Every page but the
 *  weather page can be switched off on the status page (page_on() in settings.h);
 *  the row then closes over the gap.
 */
typedef enum {
  PAGE_WEATHER = 0,
  PAGE_RADAR   = 1,
  PAGE_HOURLY  = 2,
  PAGE_CLIMATE = 3,      /* above the weather page */
  PAGE_AIR     = 4,      /* below it               */
  PAGE_ELBE    = 5,      /* fourth in the row      */
  PAGE_FLIGHTS = 6,      /* fifth                  */
  PAGE_COUNT   = 7
} page_t;

#define PAGE_NONE   0xFF

/*  State of the cached radar animation. */
typedef enum {
  RADAR_EMPTY = 0,   /* nothing fetched yet                       */
  RADAR_OK,          /* at least one frame decoded and on screen  */
  RADAR_ERR          /* last attempt failed, radar_msg says why   */
} radar_state_t;

uint32_t calc_beaufort(float wind);
uint32_t moon_phase(int year, int month, int day, double hour);

#endif

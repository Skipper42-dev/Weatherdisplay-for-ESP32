/*======================================================================================
 *  elbe — water level and storm-surge forecast for one tide gauge, from the BSH
 *
 *  Source: the Federal Maritime and Hydrographic Agency's Water Level Forecast API
 *  (OGC API Features, no key, licence CC BY 4.0):
 *
 *      https://gdi.bsh.de/ldproxy/rest/services/WaterLevelForecast/
 *          collections/waterlevelforecastdata/items/<station>?f=json
 *
 *  One request gives everything the page needs: about 21 hours of measured water
 *  level and the BSH's automated model forecast for the next two and a half days,
 *  both in 15-minute steps, plus the gauge's mean high water, the height of
 *  its zero above NHN and the official warning level of its region.
 *
 *  The station is a setting (cfg.elbe_station, default "hamburg_st-pauli", the id
 *  the BSH uses in its own page addresses: wasserstand.bsh.de/<id>). An empty id
 *  switches the fetch off.
 *
 *  All heights here are centimetres above NHN, converted on arrival with the
 *  gauge zero the reply carries. The storm-surge classes are the BSH's for the
 *  North Sea coast: a high water 1.5 m above MHW is a storm surge, 2.5 m a severe
 *  one and 3.5 m a very severe one. At St. Pauli 1.5 m above MHW is the
 *  +3.65 m NHN that Hamburg quotes.
 *
 *  Fetch-and-parse only, like airquality.cpp: call elbe_fetch() from net_task and
 *  read a copy under data_mux from the UI.
 *====================================================================================*/
#ifndef ELBE_H
#define ELBE_H

#include <Arduino.h>
#include <ArduinoJson.h>

#define ELBE_MAX_PTS     400              /* 21 h + 63 h at 15 min is 336        */
#define ELBE_STEP_S      900
#define ELBE_NONE        INT16_MIN        /* no value at this step               */
#define ELBE_MAX_EXT     8                /* upcoming high and low waters kept   */

/*  Above MHW, in cm, from which a forecast high water counts as each class. */
#define ELBE_SURGE_1     150              /* Sturmflut                           */
#define ELBE_SURGE_2     250              /* schwere Sturmflut                   */
#define ELBE_SURGE_3     350              /* sehr schwere Sturmflut              */
/*  Not a BSH class, just where the page starts colouring a high water amber. */
#define ELBE_RAISED      100

typedef struct {
  uint32_t t;                             /* unix time                           */
  int16_t  cm;                            /* cm NHN                              */
  bool     high;                          /* high water (else low water)         */
} elbe_ext_t;

typedef struct {
  bool       valid;
  uint32_t   fetched;                     /* unix time of the last good fetch    */
  uint32_t   forecast_run;                /* when the BSH model run was made     */
  char       label[40];                   /* gauge name as the BSH writes it     */
  char       warning[40];                 /* official warning level, as sent     */
  int8_t     official_class;              /* 0..3 from `warning`                 */

  int16_t    mhw_cm;                      /* mean high water, cm NHN             */

  /*  The curve: step i is at t0 + i * ELBE_STEP_S. A step can carry a
   *  measurement, a forecast, both or neither. */
  uint32_t   t0;
  uint16_t   n;
  int16_t    meas[ELBE_MAX_PTS];
  int16_t    fc[ELBE_MAX_PTS];

  /*  Derived on arrival, so the page, MQTT and the web page all agree. */
  int16_t    now_cm;                      /* latest measurement, ELBE_NONE if none */
  uint32_t   now_t;
  int16_t    trend_cm;                    /* change over the last 30 minutes     */
  elbe_ext_t ext[ELBE_MAX_EXT];           /* coming high and low waters, in order */
  uint8_t    ext_n;
  int16_t    peak_cm;                     /* highest forecast high water         */
  uint32_t   peak_t;
  int8_t     surge_class;                 /* 0..3 for that peak, -1 unknown      */
} elbe_t;

/*  Live copy, written by net_task under data_mux; allocated in PSRAM by
 *  elbe_begin(). NULL before that. */
extern elbe_t *elbe_data;
extern char    elbe_msg[64];              /* why the last fetch failed, "" if ok */

/*  Allocates the buffers. Call once in setup(). */
bool elbe_begin(void);

/*  Fetches cfg.elbe_station into a staging copy and, on success, publishes it
 *  into elbe_data under the mutex. False with elbe_msg set on failure; the old
 *  data stay. */
bool elbe_fetch(SemaphoreHandle_t mux);

/*  The parse and the derived values on their own, for tests on a PC (ELBE_HOST_TEST). */
bool elbe_parse(JsonDocument &doc, elbe_t *e, char *err, size_t errlen);
void elbe_derive(elbe_t *e);

/*  The larger of the official and the forecast class, -1 when nothing is known. */
int8_t elbe_class(const elbe_t *e);

/*  Text for a class in the display language, e.g. "schwere Sturmflut".
 *  0 gives "keine Sturmflut". */
const char *elbe_class_name(int8_t c);

/*  cm NHN to metres, as the page prints them: "+2.31". */
void elbe_fmt_m(int16_t cm, char *buf, size_t len);

#endif /* ELBE_H */

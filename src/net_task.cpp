/*======================================================================================
 *  net_task — every fetch, on its own schedule
 *
 *  One loop that runs each source when it is due, plus MQTT on every pass. Results
 *  go into the shared blocks under data_mux and raise page_stale for the page that
 *  shows them; nothing here draws. A failed fetch is retried sooner than the
 *  regular period. The task watchdog is fed between fetches, since one request to a
 *  server that has stopped answering can take close to a minute.
 *====================================================================================*/
#include <Arduino.h>
#include "tasks.h"
#include "radar.h"
#include "settings.h"
#include "airquality.h"
#include "elbe.h"
#include "aurora.h"
#include "satellites.h"
#include "sat_pass.h"
#include "flights.h"
#include "nina.h"
#include "mqtt.h"
#include "logring.h"
#include "tls.h"
#include "key_check.h"
#include "wifi_watch.h"

/*----- periods --------------------------------------------------------------------------
 *  OpenWeather renews its model data about every ten minutes; asking more often
 *  fetches the same reply (and the free plan has 1,000 calls a day). The 60-minute
 *  rain forecast does not go stale in between: ow_minutes_now() moves it on. */
#define FORECAST_PERIOD_MS  (10UL * 60UL * 1000UL)
#define FORECAST_RETRY_MS   (60UL * 1000UL)

/*  AQI moves slowly. The pollen file is updated once a day around 11:00; three
 *  hours means a morning restart picks up the new one without waiting a day. */
#define AIR_PERIOD_MS       (30UL * 60UL * 1000UL)
#define AIR_RETRY_MS        (5UL  * 60UL * 1000UL)
#define POLLEN_PERIOD_MS    (3UL  * 60UL * 60UL * 1000UL)
#define POLLEN_RETRY_MS     (10UL * 60UL * 1000UL)

/*  The BSH publishes the curve in 15-minute steps. */
#define ELBE_PERIOD_MS      (15UL * 60UL * 1000UL)
#define ELBE_RETRY_MS       (5UL  * 60UL * 1000UL)

/*  NOAA re-estimates the current Kp slot every few minutes. */
#define AURORA_PERIOD_MS    (15UL * 60UL * 1000UL)
#define AURORA_RETRY_MS     (5UL  * 60UL * 1000UL)

/*  Satellite elements: checked hourly, fetched when a day old (sat_due()). */
#define SAT_CHECK_MS        (60UL * 60UL * 1000UL)

/*----- how old the data are, for the info window (info_ui.cpp) ----------------------------
 *  Late is what is older than two regular periods and five minutes: one failed fetch, or a
 *  slow radar cycle in front of it, does not count yet. */
#define LATE_MIN(ms)        ((uint16_t)(2 * (ms) / 60000UL + 5))
volatile uint32_t data_at[DATA_COUNT];
const uint16_t    data_late_min[DATA_COUNT] = {
  LATE_MIN(FORECAST_PERIOD_MS),
  LATE_MIN(RADAR_PERIOD_S * 1000UL),
  LATE_MIN(NINA_PERIOD_MS),
  LATE_MIN(AIR_PERIOD_MS),
  LATE_MIN(POLLEN_PERIOD_MS),
  LATE_MIN(ELBE_PERIOD_MS),
  LATE_MIN(AURORA_PERIOD_MS),
};

/*----- air quality and pollen: the live data, and the last fetch's error -------------------*/
char          air_url[256];
air_t         air_data;
pollen_t      pollen_data;
char          air_msg[80]    = "";
char          pollen_msg[96] = "";

/*  Raised by the web server and key_check.cpp when something that feeds a fetch has
 *  changed, so that it shows on the next pass rather than at the next regular fetch. */
volatile bool force_ow     = false;
volatile bool force_air    = false;
volatile bool force_radar  = false;
volatile bool force_pollen = false;
volatile bool force_elbe   = false;

/*  What only one page shows is only fetched while that page is switched on, and what is
 *  there when it is switched off is dropped: old values must not sit on the status page, in
 *  /metrics and in Home Assistant as if they were current. Judged by what is there and not
 *  by the moment of switching: a page can be switched on and off again within one pass, a
 *  radar cycle takes a minute. Switching it on again raises the force_* flag
 *  (web_settings_post()).
 *
 *  The hourly page has no fetch of its own - its values come with the one OpenWeather
 *  request the weather page needs, which uses them for the aurora outlook - and the climate
 *  page shows the sensor on the board. */
static void pages_follow(void)
{
  if (!page_on(PAGE_RADAR) && (radar_valid || radar_state != RADAR_EMPTY)) {
    radar_drop();
    data_at[DATA_RADAR] = 0;
  }

  const bool air  = !page_on(PAGE_AIR)  && (air_data.valid || pollen_data.valid || air_msg[0] || pollen_msg[0]);
  const bool elbe = !page_on(PAGE_ELBE) && ((elbe_data && elbe_data->valid) || elbe_msg[0]);
  if (!air && !elbe) return;
  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(1000)) != pdTRUE) return;           /* next pass */
  if (air) {
    air_data.valid    = false;
    pollen_data.valid = false;
    air_msg[0] = pollen_msg[0] = '\0';
    data_at[DATA_AIR]    = 0;
    data_at[DATA_POLLEN] = 0;
  }
  if (elbe) {
    if (elbe_data) elbe_data->valid = false;
    elbe_msg[0] = '\0';
    data_at[DATA_TIDE] = 0;
  }
  xSemaphoreGive(data_mux);
}

/*  New values for the air page. False if the lock was not to be had: then it counts as
 *  a failed fetch and is repeated soon, not at the next regular time. */
template <typename T> static bool commit(T *live, const T &t)
{
  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(1000)) != pdTRUE) return false;
  *live = t;
  xSemaphoreGive(data_mux);
  page_stale[PAGE_AIR] = true;
  return true;
}

void net_task(void *)
{
  uint32_t next_ow = millis(), next_air = next_ow, next_pollen = next_ow, next_elbe = next_ow,
           next_aurora = next_ow, next_sat = next_ow, next_radar = next_ow;
  /*  Everything once in the first pass but the radar: its first cycle takes the DWD's server
   *  up to some minutes, the others about a second each. It starts a little later, when
   *  Home Assistant has got its entities. */
  bool first = true;

  while (!init_done) vTaskDelay(pdMS_TO_TICKS(500));
  wdt_join();

  while (1) {
    uint32_t now = millis();

    rtc_net_ticks++;     /* heartbeat; see rtc_heartbeat_report() */
    wdt_feed();

    /*  First of all the network itself: joined again here if it has gone and the core has
     *  given it up. */
    wifi_watch();

    /*  Nothing is fetched while a firmware upload is being written; see
     *  ota_active in app.h. The schedule simply resumes, late, if the upload
     *  fails - a successful one ends in a restart. */
    if (ota_active) {
      net_parked = true;             /* between fetches: no file is open */
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }
    net_parked = false;

    /*  MQTT: connect, announce, publish what is due, take commands. Every pass,
     *  because it is also what keeps the session alive; it returns at once when
     *  there is nothing to do. */
    mqtt_loop();

    /*  A new key or password from the status page, tested before it is stored. */
    keyjob_poll();

    pages_follow();

    /*----- OpenWeather: current, daily, hourly, minutely, alerts ---------------*/
    if (force_ow || (int32_t)(now - next_ow) >= 0) {
      force_ow = false;
      bool ok = download_owdata();
      if (ok) data_fetched(DATA_WEATHER);
      next_ow = millis() + (ok ? FORECAST_PERIOD_MS : FORECAST_RETRY_MS);
      wdt_feed();
    }

    /*----- official warnings: every few minutes, if switched on -----------------*/
    nina_poll();

    /*----- air pollution -------------------------------------------------------*/
    if (page_on(PAGE_AIR) && (force_air || (int32_t)(millis() - next_air) >= 0)) {
      force_air = false;
      bool ok = false;

      if (air_url[0]) {
        /*  Seeded from the live copy, so the "leave the old values alone on a
         *  failure" promise holds even if air_fetch() bailed out halfway. */
        air_t t = air_data;
        ok = air_fetch(air_url, &t, air_msg, sizeof(air_msg)) && commit(&air_data, t);
      }
      else {
        strlcpy(air_msg, L("kein OpenWeather-Key", "no OpenWeather key"), sizeof(air_msg));
      }

      if (ok) data_fetched(DATA_AIR);
      next_air = millis() + (ok ? AIR_PERIOD_MS : AIR_RETRY_MS);
      wdt_feed();
      Log.printf("[air] %s  AQI %d  PM2.5 %.1f  PM10 %.1f  NO2 %.1f  O3 %.1f\n",
                    ok ? "ok" : air_msg, air_data.aqi, air_data.pm2_5,
                    air_data.pm10, air_data.no2, air_data.o3);
    }

    /*----- pollen --------------------------------------------------------------*/
    if (page_on(PAGE_AIR) && (force_pollen || (int32_t)(millis() - next_pollen) >= 0)) {
      force_pollen = false;
      pollen_t t = pollen_data;
      bool ok = pollen_fetch(cfg.pollen_region, cfg.pollen_part, &t, pollen_msg,
                             sizeof(pollen_msg)) && commit(&pollen_data, t);
      next_pollen = millis() + (ok ? POLLEN_PERIOD_MS : POLLEN_RETRY_MS);
      wdt_feed();
      if (ok) data_fetched(DATA_POLLEN);
      else    Log.printf("[pollen] %s\n", pollen_msg);
    }

    /*----- water level ---------------------------------------------------------*/
    if (page_on(PAGE_ELBE) && (force_elbe || (int32_t)(millis() - next_elbe) >= 0)) {
      force_elbe = false;
      bool ok = false;
      if (cfg.elbe_station[0]) {
        ok = elbe_fetch(data_mux);
        if (ok) { page_stale[PAGE_ELBE] = true; data_fetched(DATA_TIDE); }
        else    Log.printf("[elbe] %s\n", elbe_msg);
      }
      next_elbe = millis() + (ok ? ELBE_PERIOD_MS : ELBE_RETRY_MS);
      wdt_feed();
    }

    /*----- geomagnetic activity for the aurora outlook -------------------------*/
    if ((int32_t)(millis() - next_aurora) >= 0) {
      bool ok = aurora_fetch(data_mux);
      if (ok) { page_stale[PAGE_WEATHER] = true; data_fetched(DATA_AURORA); }
      else    Log.printf("[aurora] %s\n", aurora_msg);
      next_aurora = millis() + (ok ? AURORA_PERIOD_MS : AURORA_RETRY_MS);
      wdt_feed();
    }

    /*----- satellite elements: daily, or when the selection changed ------------*/
    if (force_tle || (int32_t)(millis() - next_sat) >= 0) {
      force_tle = false;
      next_sat  = millis() + SAT_CHECK_MS;
      if (sat_due()) {
        bool ok = sat_fetch(latitude, longitude);
        if (!ok) Log.printf("[sat] %s\n", sat_msg);
        next_sat = millis() + (ok ? SAT_CHECK_MS : SAT_RETRY_MS);
        wdt_feed();
      }
    }

    /*  The visible ISS passes, from those elements: one step of the search per pass
     *  of this loop, nothing at all most of the time. */
    sat_pass_poll((uint32_t)time(nullptr));

    /*  The aircraft, while their page is on the glass; nothing otherwise. */
    flights_poll();

    /*----- radar: every frame of the set, once a cycle ------------------------*/
    if (first) {
      first = false;
      next_radar = millis() + 1500;
    }
    else if (page_on(PAGE_RADAR) && (force_radar || (int32_t)(millis() - next_radar) >= 0)) {
      force_radar = false;
      bool ok    = net_radar_cycle();
      if (ok) data_fetched(DATA_RADAR);
      next_radar = millis() + (ok ? radar_wait_s((uint32_t)time(nullptr)) * 1000UL : RADAR_RETRY_MS);
    }
    radar_second_look();

    vTaskDelay(pdMS_TO_TICKS(25));
  }
}

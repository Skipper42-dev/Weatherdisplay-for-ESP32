/*======================================================================================
 *  openweather — the One Call 3.0 forecast, and the moon phase
 *
 *  net_task fetches and parses; the parse goes into staging copies and only a
 *  complete one is committed to the live blocks, under data_mux. The readers are
 *  the weather and hourly pages, the radar overlay, MQTT and the web server.
 *====================================================================================*/
#include <Arduino.h>
#include "net_get.h"
#include "psram_json.h"
#include "tasks.h"
#include "radar.h"
#include "outlook.h"
#include "logring.h"
#include "lv_port.h"

#define OW_BUF_MAX  (256 * 1024)         /* the One Call reply is about 35 kB */

char              ow_url[256];

/*  NAN is drawn as "--" until the first forecast is there. */
ow_var_t      ow_var = { .temperature = NAN, .feels_like = NAN, .humidity = NAN, .pressure = NAN,
                         .dew_point = NAN, .uvi = NAN, .wind_speed = NAN, .wind_gust = NAN,
                         .wind_speed_bft = 0, .wind_dir = 0, .moon_phase = 0,
                         .sun_rise = 0, .sun_set = 0, .moon_rise = 0, .moon_set = 0, .clouds = NAN };
ow_forecast_t ow_forecast[OW_DAYS];
ow_hour_t     ow_hour[OW_HOURS];
uint8_t       ow_hour_n = 0;
float         ow_minutely[OW_MINUTES];
static uint32_t ow_min_dt = 0;          /* unix time of ow_minutely[0]           */
uint8_t       ow_min_n  = 0;
ow_alert_t    ow_alert[OW_ALERTS];
uint8_t       ow_alert_n = 0;
bool          ow_have    = false;       /* at least one good fetch has landed    */
volatile bool ow_key_missing = true;    /* until urls_build() finds a key        */
volatile bool ow_fresh   = false;       /* net_task sets, ui_task clears          */

/*--------------------------------------------------------------------------------------
 *  Moon phase: the moon's elongation from the sun, as one of the 24 icons
 *------------------------------------------------------------------------------------*/

#ifndef PI
#define PI M_PI
#endif
#define RAD         (PI / 180.0)
#define SMALL_FLOAT (1e-12)

static double Julian(int year, int month, double day)
{
  int a, b = 0, c, e;
  if (month < 3) {
    year--;
    month += 12;
  }
  if (year > 1582 || (year == 1582 && month > 10) ||
      (year == 1582 && month == 10 && day > 15)) {
    a = year / 100;
    b = 2 - a + a / 4;
  }
  c = (int)(365.25 * year);
  e = (int)(30.6001 * (month + 1));
  return b + c + e + day + 1720994.5;
}

static double sun_position(double j)
{
  double n, x, e, l, dl, v;
  int i;

  n = 360 / 365.2422 * j;
  i = (int)(n / 360);
  n = n - i * 360.0;
  x = n - 3.762863;
  if (x < 0) x += 360;
  x *= RAD;
  e = x;
  do {
    dl = e - .016718 * sin(e) - x;
    e = e - dl / (1 - .016718 * cos(e));
  } while (fabs(dl) >= SMALL_FLOAT);
  v = 360 / PI * atan(1.01686011182 * tan(e / 2));
  l = v + 282.596403;
  i = (int)(l / 360);
  l = l - i * 360.0;
  return l;
}

static double moon_position(double j, double ls)
{
  double ms, l, mm, n, ev, sms, ae, ec;
  int i;

  ms = 0.985647332099 * j - 3.762863;
  if (ms < 0) ms += 360.0;
  l = 13.176396 * j + 64.975464;
  i = (int)(l / 360);
  l = l - i * 360.0;
  if (l < 0) l += 360.0;
  mm = l - 0.1114041 * j - 349.383063;
  i = (int)(mm / 360);
  mm -= i * 360.0;
  n = 151.950429 - 0.0529539 * j;
  i = (int)(n / 360);
  n -= i * 360.0;
  ev = 1.2739 * sin((2 * (l - ls) - mm) * RAD);
  sms = sin(ms * RAD);
  ae = 0.1858 * sms;
  mm += ev - ae - 0.37 * sms;
  ec = 6.2886 * sin(mm * RAD);
  l += ev + ec - ae + 0.214 * sin(2 * mm * RAD);
  l = 0.6583 * sin(2 * (l - ls) * RAD) + l;
  return l;
}

uint32_t moon_phase(int year, int month, int day, double hour)
{
  double j  = Julian(year, month, (double)day + hour / 24.0) - 2444238.5;
  double ls = sun_position(j);
  double lm = moon_position(j, ls);

  double t = lm - ls;
  if (t < 0) t += 360;

  return ((uint32_t)((t + 7.5) / 15) + 23) % 24;   /* icon index 0..23 */
}

void update_moon(void)
{
  const time_t now = time(NULL);
  struct tm    t;
  if (now < 1700000000) return;                              /* no NTP time yet */
  gmtime_r(&now, &t);                                        /* the moon knows no zones */
  ow_var.moon_phase = moon_phase(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                                 (double)t.tm_hour + t.tm_min / 60.0);
}

/*--------------------------------------------------------------------------------------
 *  Wind
 *------------------------------------------------------------------------------------*/

uint32_t calc_beaufort(float wind)
{
  if (isnan(wind))  return 0;          /* every comparison below is false for NAN */
  if (wind < 0.2)  return 0;
  if (wind < 1.5)  return 1;
  if (wind < 3.3)  return 2;
  if (wind < 5.4)  return 3;
  if (wind < 7.9)  return 4;
  if (wind < 10.7) return 5;
  if (wind < 13.8) return 6;
  if (wind < 17.1) return 7;
  if (wind < 20.7) return 8;
  if (wind < 24.4) return 9;
  if (wind < 28.4) return 10;
  if (wind < 32.6) return 11;
  return 12;
}

/*--------------------------------------------------------------------------------------
 *  The One Call fetch
 *------------------------------------------------------------------------------------*/

static void load_day(ow_forecast_t *d, JsonObject o)
{
  d->temp_min   = o["temp"]["min"];
  d->temp_max   = o["temp"]["max"];
  d->pressure   = o["pressure"];
  d->wind_speed = o["wind_speed"];
  d->wind_deg   = o["wind_deg"];
  d->wind_gust  = o["wind_gust"];
  d->rain       = o["rain"];
  d->snow       = o["snow"];
  d->pop        = o["pop"];
  d->sunrise    = o["sunrise"];
  d->sunset     = o["sunset"];
  d->id         = o["weather"][0]["id"];
  d->clouds     = o["clouds"] | 100.0f;
}

/*  Staging copies: only a complete parse is copied over the live data, so a reply
 *  cut off halfway cannot leave the chart showing part of two forecasts. Static
 *  because together they are about 2.4 kB. */
static ow_var_t      st_var;
static ow_forecast_t st_day[OW_DAYS];
static ow_hour_t     st_hour[OW_HOURS];
static float         st_min[OW_MINUTES];
static ow_alert_t    st_alert[OW_ALERTS];

/*--------------------------------------------------------------------------------------
 *  The 60-minute rain forecast, as it stands now
 *
 *  OpenWeather's minutely block starts at the minute of the fetch (ow_min_dt), and
 *  with a fetch every ten minutes it can be up to ten minutes old when it is shown.
 *  Read as it came, "in 23 min" would then mean "in 13". So every reader takes it
 *  through here, which drops the minutes that have passed since: entry 0 is always
 *  the current minute, and the forecast simply reaches less far ahead the older it
 *  gets. Once a whole hour has passed without a new fetch nothing is left, and the
 *  readers say nothing rather than something an hour out of date.
 *
 *  Without a set clock, or with a forecast that claims to start in the future,
 *  there is nothing sensible to subtract and the data is taken as it came.
 *------------------------------------------------------------------------------------*/
int ow_minutes_shift(void)
{
  time_t now = time(NULL);
  if (!ow_min_dt || now < 1700000000L || (uint32_t)now < ow_min_dt) return 0;
  uint32_t k = ((uint32_t)now - ow_min_dt) / 60U;
  return k > 255U ? 255 : (int)k;
}

int ow_minutes_now(float *out)
{
  int k = ow_minutes_shift();
  int n = (int)ow_min_n;
  if (n > OW_MINUTES) n = OW_MINUTES;
  n -= k;
  if (n < 0) n = 0;
  for (int i = 0; i < n; i++) out[i] = ow_minutely[i + k];
  return n;
}

/*  The moment entry 0 of ow_minutes_now() stands for: the start of the current
 *  minute of the forecast, in unix time. 0 when that cannot be said - no forecast
 *  yet, or no clock to age it against - and then nothing can be placed on the
 *  strip by its time. */
uint32_t ow_minutes_origin(void)
{
  time_t now = time(NULL);
  if (!ow_min_dt || now < 1700000000L || (uint32_t)now < ow_min_dt) return 0;
  return ow_min_dt + (uint32_t)ow_minutes_shift() * 60U;
}

/*  The next moonrise or moonset: today's if it is still ahead, otherwise
 *  tomorrow's. Unlike the sun's, the moon's times wander by about 50 minutes a day
 *  and often fall after midnight, so "the next one" is what is worth showing.
 *  OpenWeather sends 0 for a day without that event; then today's value stands. */
static uint32_t next_moon_event(JsonArray daily, const char *key)
{
  const uint32_t now = (uint32_t)time(NULL);
  for (int i = 0; i < 2; i++) {
    uint32_t t = daily[i][key] | 0UL;
    if (t > now) return t;
  }
  return daily[0][key] | 0UL;
}

/*  Of the reply - current, minutely, hourly, daily and alerts - the document keeps
 *  the fields listed here; for an array, one entry in the filter applies to every
 *  element. */
static void ow_filter(JsonDocument &filter)
{
  JsonObject filter_current    = filter["current"].to<JsonObject>();
  JsonObject filter_daily      = filter["daily"].add<JsonObject>();
  JsonObject filter_daily_temp = filter_daily["temp"].to<JsonObject>();
  JsonObject filter_hourly     = filter["hourly"].add<JsonObject>();
  JsonObject filter_minutely   = filter["minutely"].add<JsonObject>();
  JsonObject filter_alert      = filter["alerts"].add<JsonObject>();

  filter_current["sunrise"]        = true;
  filter_current["sunset"]         = true;
  filter_current["temp"]           = true;
  filter_current["feels_like"]     = true;
  filter_current["humidity"]       = true;
  filter_current["pressure"]       = true;
  filter_current["dew_point"]      = true;
  filter_current["uvi"]            = true;
  filter_current["wind_speed"]     = true;
  filter_current["wind_gust"]      = true;
  filter_current["wind_deg"]       = true;
  filter_current["clouds"]         = true;   /* the aurora outlook */
  filter_current["weather"][0]["id"] = true; /* the sky behind the arc, weather_sky.cpp */
  filter_current["visibility"]     = true;

  filter_daily_temp["min"]         = true;
  filter_daily_temp["max"]         = true;
  filter_daily["pressure"]         = true;
  filter_daily["wind_speed"]       = true;
  filter_daily["wind_deg"]         = true;
  filter_daily["wind_gust"]        = true;
  filter_daily["weather"][0]["id"] = true;
  filter_daily["rain"]             = true;
  filter_daily["snow"]             = true;
  filter_daily["pop"]              = true;
  filter_daily["clouds"]           = true;
  filter_daily["sunrise"]          = true;   /* the chart shades the nights */
  filter_daily["sunset"]           = true;
  filter_daily["moonrise"]         = true;   /* the moon's next times */
  filter_daily["moonset"]          = true;

  filter_hourly["dt"]              = true;
  filter_hourly["temp"]            = true;
  filter_hourly["pop"]             = true;
  /*  Hourly rain and snow are objects keyed by period ({"1h": 0.25}), not the
   *  bare numbers the daily entries use, so keep the whole sub-object. */
  filter_hourly["rain"]            = true;
  filter_hourly["snow"]            = true;
  filter_hourly["weather"][0]["id"] = true;
  filter_hourly["clouds"]          = true;
  filter_hourly["dew_point"]       = true;   /* frozen windscreens, outlook.h */
  filter_hourly["wind_speed"]      = true;

  filter_minutely["dt"]            = true;
  filter_minutely["precipitation"] = true;

  filter_alert["event"]            = true;
  filter_alert["sender_name"]      = true;
  filter_alert["start"]            = true;
  filter_alert["end"]              = true;
  /*  `description` is left out on purpose: several hundred characters of DWD
   *  prose per warning, and nothing on a 480 px panel can show it. */
}

bool download_owdata(void)
{
  if (!ow_url[0]) return false;          /* no key yet; urls_build() logged it once */

  NetReply r;
  char     err[64];
  if (!net_get({ "owm", OW_BUF_MAX, 12000 }, ow_url, r, err, sizeof(err))) {
    Log.printf("OW: %s\n", err);
    return false;
  }
  PSRAM_DOC(filter);
  PSRAM_DOC(doc);
  ow_filter(filter);
  DeserializationError des_status =
      deserializeJson(doc, (const char *)r.data, r.len, DeserializationOption::Filter(filter));
  r.drop();

  if (des_status != DeserializationError::Ok) {
    Log.printf("OW JSON error: %s\n", des_status.c_str());
    return false;
  }

  /*----- current ---------------------------------------------------------------*/
  JsonObject current    = doc["current"];
  st_var.temperature    = current["temp"]       | NAN;
  st_var.feels_like     = current["feels_like"] | NAN;
  st_var.humidity       = current["humidity"]   | NAN;
  st_var.pressure       = current["pressure"]   | NAN;
  st_var.dew_point      = current["dew_point"]  | NAN;
  st_var.uvi            = current["uvi"]        | NAN;
  st_var.wind_speed     = current["wind_speed"] | 0.0f;
  st_var.wind_gust      = current["wind_gust"]  | NAN;
  st_var.wind_speed_bft = calc_beaufort(st_var.wind_speed);
  st_var.wind_dir       = current["wind_deg"]   | 0;
  st_var.sun_rise       = current["sunrise"]    | 0UL;
  st_var.sun_set        = current["sunset"]     | 0UL;
  st_var.clouds         = current["clouds"]     | NAN;
  st_var.id             = current["weather"][0]["id"] | 0;
  st_var.visibility     = current["visibility"] | NAN;
  /*  The moon phase is computed here rather than fetched, so carry the live value
   *  across the commit instead of letting the staging copy blank it. A lone
   *  aligned uint32_t read, which this core does atomically. */
  st_var.moon_phase     = ow_var.moon_phase;

  /*----- daily -----------------------------------------------------------------*/
  JsonArray daily = doc["daily"];
  for (int i = 0; i < OW_DAYS; i++) load_day(&st_day[i], daily[i]);
  st_var.moon_rise      = next_moon_event(daily, "moonrise");
  st_var.moon_set       = next_moon_event(daily, "moonset");

  /*----- hourly, 48 entries ----------------------------------------------------*/
  uint8_t hn = 0;
  for (JsonObject o : doc["hourly"].as<JsonArray>()) {
    if (hn >= OW_HOURS) break;
    st_hour[hn].dt   = o["dt"]   | 0UL;
    st_hour[hn].temp = o["temp"] | NAN;
    st_hour[hn].pop  = o["pop"]  | 0.0f;
    st_hour[hn].precip = (o["rain"]["1h"] | 0.0f) + (o["snow"]["1h"] | 0.0f);
    st_hour[hn].id     = o["weather"][0]["id"] | 0;
    st_hour[hn].clouds = o["clouds"] | NAN;
    st_hour[hn].dew_point  = o["dew_point"]  | NAN;
    st_hour[hn].wind_speed = o["wind_speed"] | NAN;
    hn++;
  }

  /*----- minutely, 60 entries where OpenWeather has them -----------------------*/
  uint8_t  mn  = 0;
  uint32_t mdt = 0;
  for (JsonObject o : doc["minutely"].as<JsonArray>()) {
    if (mn >= OW_MINUTES) break;
    if (mn == 0) mdt = o["dt"] | 0UL;
    st_min[mn++] = o["precipitation"] | 0.0f;
  }

  /*----- alerts; in Germany these are the DWD's own warnings -------------------*/
  uint8_t an = 0;
  for (JsonObject o : doc["alerts"].as<JsonArray>()) {
    if (an >= OW_ALERTS) break;
    strlcpy(st_alert[an].event,  o["event"]       | "Warnung",
            sizeof(st_alert[an].event));
    strlcpy(st_alert[an].sender, o["sender_name"] | "",
            sizeof(st_alert[an].sender));
    st_alert[an].start = o["start"] | 0UL;
    st_alert[an].end   = o["end"]   | 0UL;
    an++;
  }

  /*----- commit ----------------------------------------------------------------*/
  bool committed = false;
  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
    committed = true;
    ow_var = st_var;
    memcpy(ow_forecast,  st_day,  sizeof(ow_forecast));
    memcpy(ow_hour,      st_hour, sizeof(ow_hour));
    memcpy(ow_minutely,  st_min,  sizeof(ow_minutely));
    memcpy(ow_alert,     st_alert, sizeof(ow_alert));
    ow_hour_n  = hn;
    ow_min_dt  = mdt;
    ow_min_n   = mn;
    ow_alert_n = an;
    ow_have    = true;
    if (hn) outlook_note_hour(ow_hour[0].dt, ow_hour[0].pop >= OL_WET_POP ? ow_hour[0].precip : 0.0f);
    xSemaphoreGive(data_mux);

    ow_fresh     = true;       /* ui_task redraws the weather page              */
    radar_rebake = true;       /* the radar page's bars are drawn from this data */
    page_stale[PAGE_HOURLY] = true;
  }
  else {
    Log.println("OW: commit timed out, keeping the previous data");
  }

  Log.printf("OW: %u hourly, %u minutely, %u alert(s), dram %lu/%lu low %lu psram %lu\n",
                (unsigned)hn, (unsigned)mn, (unsigned)an,
                (unsigned long)dram_free(), (unsigned long)dram_largest(),
                (unsigned long)dram_low(),
                (unsigned long)ESP.getFreePsram());

  /*  What the days' symbols and amounts are made from (wx_code()). */
  char days[96];
  int  dn = 0;
  for (int i = 0; i < 4; i++)
    dn += snprintf(days + dn, sizeof(days) - dn, "%s%lu %.2f mm %d%%", i ? ", " : "", (unsigned long)st_day[i].id,
                   min(999.0f, st_day[i].rain + st_day[i].snow), (int)lroundf(st_day[i].pop * 100));
  Log.printf("OW: days %s\n", days);

  /*  Stack headroom of both tasks, the unused bytes at the deepest point so far.
   *  Running out does not fail gracefully, so if either figure approaches 2 kB,
   *  raise that stack (UI_STACK, NET_STACK in tasks.h). */
  Log.printf("stack headroom: ui %u B, net %u B (of %u and %u)\n",
                (unsigned)(uxTaskGetStackHighWaterMark(ui_handle) * sizeof(StackType_t)),
                (unsigned)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t)),
                (unsigned)UI_STACK, (unsigned)NET_STACK);
  /*  PSRAM with the largest piece of it, at its lowest since boot - what the borrowers
   *  (radar round, water level, aircraft) leave on the 8 MB boards - and what LVGL holds
   *  of it, the image cache (lv_assets.cpp) included. Read without a lock: two counters
   *  of ui_task's. */
  Log.printf("psram: %lu free, largest %lu, lowest %lu; LVGL %u kB, of it images %u kB\n",
                (unsigned long)ESP.getFreePsram(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
                (unsigned long)psram_low(),
                (unsigned)(lvp_heap_used() / 1024), (unsigned)(lvp_img_cache_bytes() / 1024));
  return committed;
}

/*  Draws the weather page - its whole LVGL screen, with the windows over it - with the
 *  firmware's own code, painter and LVGL. All values are made up. Built by lv_host.py:
 *
 *      wx_shot <scene> <de|en> <out.ppm> [<kp.json>]
 *
 *  Scenes, April unless said otherwise, position Hamburg:
 *      day       14:37, rain from 17:00            night     22:45, the moon on the arc
 *      dark      01:10, no moon, frost to come     moonrise  the moon coming up
 *      dawn      a minute after sunrise            sleet     December, sleet and frost, -10.8
 *      co2       ... an SCD4x that advises airing  storm     July, thunderstorm
 *      warned    the band of an official warning   warnednight
 *      info      the info window                   empty     no forecast and no clock yet
 *      traces    codes and amounts that disagree   wetnight, showernight  rain before midnight
 *      drops, drops_limits, drops_kept, drops_one, drops_shower   the drops of a day's symbol and its amount
 *      rain      rain until 19:00                  scrape    December evening, clear and frosty
 *      ice       ... rain, then frost              kp        day, an aurora to come (kp.json)
 *      info_max  the info window with the longest texts it can get
 *      now_<weather>  the sky behind the arc (weather_sky.cpp), after four seconds of movement:
 *                clear clouds overcast wind dusk clearnight cloudynight, rain1 rain2 rain3,
 *                nightrain, storm drystorm flash, snow1 snow2 snow3 nightsnow, fog1 fog2 fog3
 *                nightfog, frost, warnedrain,
 *                gale newyear xmas halloween moonless
 *      now_<weather>+<guest>+<seconds>  ... with a guest (its id, guest_store.h) so long after it
 *                came; guest 0 = nobody, the sky so long after it was made
 *      outlook, outlook_scrape, outlook_ice, vent, sky, aurora: the windows opened by a tap */
#include <chrono>              /* before Arduino.h: <ctime> takes its time() away again */
#include <Arduino.h>
#include "ui.h"
#include "nina.h"
#include "aurora.h"
#include "mqtt.h"
#include "lv_ui.h"
#include "satellites.h"
#include "astro.h"
#include "climate_log.h"
#include "weather_sky.h"
#include "guest_store.h"
#include "test_build.h"

uint32_t mock_now, mock_ms = 1;
volatile bool ota_active = false;

/*----- what the page reads (app.h, tasks.h) -----------------------------------------------*/
settings_t        cfg = {};
SemaphoreHandle_t data_mux;
float             latitude = 53.55, longitude = 10.0;             /* the middle of Hamburg */
char              address[192] = "Rathausmarkt 1, 20095 Hamburg, Deutschland";
bme_var_t         bme_var = { 21.3f, 47.3f, 1005.2f };
bool              bme_ok = true, scd_ok = false, ow_have = true;
volatile float    in_co2 = NAN;
ow_var_t          ow_var;
ow_hour_t         ow_hour[OW_HOURS];
uint8_t           ow_hour_n = OW_HOURS;
ow_forecast_t     ow_forecast[OW_DAYS];
volatile bool     page_stale[PAGE_COUNT];
volatile uint8_t  page_current = PAGE_WEATHER, page_request = PAGE_WEATHER;
static float      minutes[OW_MINUTES];
int      ow_minutes_now(float *out) { memcpy(out, minutes, sizeof(minutes)); return OW_MINUTES; }
int      lvh_write_ppm(int b, const char *path);

/*----- modules that are not compiled here ---------------------------------------------------*/
volatile uint32_t nina_gen = 0;
bool nina_top(nina_item_t *, int *)      { return false; }
bool nina_get(uint32_t, nina_warn_t *)   { return false; }
void nina_close(uint32_t)                {}
const char *nina_severity(uint8_t)       { return ""; }
void nina_test(int what);
char  sat_msg[64];
void  sat_lock(void)   {}
void  sat_unlock(void) {}
int   sat_count(void)  { return 0; }
Sgp4 *sat_get(int)     { return nullptr; }
Sgp4 *sat_find(uint32_t) { return nullptr; }
uint32_t sat_generation(void) { return 1; }

/*----- the info window: src/info_ui.cpp with made-up values -----------------------------------*/
volatile uint32_t data_at[DATA_COUNT];
const uint16_t    data_late_min[DATA_COUNT] = { 25, 15, 11, 65, 365, 35, 35 };
static const char *fw_text = "3.9 (d159c0d)";
#define FW_TEXT    fw_text
#define BUILD_TIME "Dec 27 2026 15:10:00"
#define INFO_HOST_TEST
#include "../../../src/info_ui.cpp"
static bool info_max = false;
static void info_read(info_t *o)
{
  *o = {};
  strcpy(o->ssid, info_max ? "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW" : L("Heimnetz", "Home"));
  o->rssi = info_max ? -100 : -58;
  const uint8_t ip[2][4] = { { 192, 168, 0, 23 }, { 255, 255, 255, 255 } };
  memcpy(o->ip, ip[info_max], 4);
  o->mqtt_on = true;
  o->mqtt_up = !info_max;
  o->mqtt = info_max ? L("nicht verbunden: Benutzername oder Passwort falsch", "not connected: wrong user name or password")
                     : L("verbunden", "connected");
  o->up_s = info_max ? 366 * 86400 - 1 : 2 * 86400 + 11565;
  o->cpu  = "ESP32-S3";
  o->mhz.cpu = 240; o->mhz.flash = o->mhz.psram = 120;
  o->heap  = info_max ? 141600 : 42600;     o->heap_low    = info_max ? 123500 : 24100;
  o->psram = info_max ? 11800000 : 1330000; o->psram_total = 14695348;
  o->chip.t = info_max ? -10.5f : 41.6f;    o->chip.t_boot = info_max ? -11.5f : 22.6f;
  o->chip.checks = info_max ? 2000000 : 6145;
  o->chip.errors = info_max ? 4000000 : 0;
  static const int age[DATA_COUNT] = { 5, 1, 2, 17, 130, 70, 12 };                    /* minutes */
  for (int i = 0; i < DATA_COUNT; i++) { o->on[i] = !info_max || i != DATA_AIR; data_at[i] = mock_now - 60 * age[i]; }
  if (info_max) { fw_text = "10.12 (98f00db+)"; data_at[DATA_POLLEN] = 0; }
}

/*----- the scenes ------------------------------------------------------------------------------*/
static uint32_t utc(int y, int mo, int d)
{
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d;
  return (uint32_t)_mkgmtime(&t);
}

static void wet(int i, float mm, uint32_t id) { ow_hour[i].precip = mm; ow_hour[i].pop = 0.8f; ow_hour[i].id = id; }

static bool up(uint32_t t)
{
  astro_pos_t p;
  astro_body(BODY_MOON, t, latitude, longitude, &p);
  return p.alt > -0.833;
}

/*  Three hours of CO2 for the airing window: rising, a window opened for a few minutes, and
 *  rising again to 1340 ppm. */
static void co2_history(void)
{
  clim_begin();
  const uint32_t now = mock_now;
  for (int s = 190 * 60; s >= 0; s -= 10) {
    const float m = s / 60.0f;                              /* minutes ago */
    in_co2 = m > 140 ? 1180 - 4 * (m - 140) : m > 134 ? 420 + 760 * expf(-(140 - m) / 4) : 590 + 750 * (1 - m / 134);
    clim_tick(now - s, bme_var.temperature, bme_var.humidity, 1005, ow_var.temperature, ow_var.humidity, 1005, in_co2);
    vent_track_tick(now - s);
  }
  in_co2 = 1340;
}

static void scene(const std::string &n)
{
  const bool ny = n == "now_newyear", xm = n == "now_xmas", hw = n == "now_halloween";
  const bool frosty = n == "scrape" || n == "ice" || ny || xm;
  const bool winter = n == "sleet" || frosty, summer = n == "storm";
  const uint32_t day = ny ? utc(2027, 1, 1) : xm ? utc(2026, 12, 24) : hw ? utc(2028, 10, 31) : frosty ? utc(2026, 12, 12) : winter ? utc(2026, 12, 9) : summer ? utc(2027, 7, 14) : utc(2027, 4, 14);
  mock_zone = winter || hw ? 3600 : 7200;
  auto at = [&](int h, int m) { return day - mock_zone + h * 3600 + m * 60; };
  const uint32_t rise = hw ? at(7, 14) : ny || xm ? at(8, 36) : winter ? at(8, 24) : summer ? at(5, 5) : at(6, 22);
  const uint32_t set  = hw ? at(16, 52) : ny || xm ? at(16, 5) : winter ? at(16, 0) : summer ? at(21, 44) : at(20, 17);

  mock_now = n == "night" || n == "warnednight" ? at(22, 45) : frosty ? at(18, 20) : winter ? at(17, 20) : at(14, 37);
  if (n == "dawn") mock_now = rise + 60;
  if (n == "dark" || n == "moonrise" || n == "now_moonless") {           /* found, not written down: the first night that fits */
    mock_now = n != "moonrise" ? at(25, 10) : at(21, 0);
    while (n != "moonrise" ? up(mock_now) || (n != "dark" && up(mock_now + 7200)) : (up(mock_now) || !up(mock_now + 1500))) mock_now += 86400;
    if (n == "moonrise") mock_now += 1800;
  }
  const uint32_t shift = (mock_now - (day - mock_zone)) / 86400 * 86400;       /* today's sun, for a later day */

  for (int i = 0; i < OW_HOURS; i++) {
    const float h = (float)(((mock_now + mock_zone) / 3600 + i) % 24);
    const float t = 8 + 3 * cosf((h - 15) * 2 * (float)M_PI / 24) + (summer ? 14 : winter ? -14 : n == "dark" ? -7 : 0);
    ow_hour[i] = { mock_now / 3600 * 3600 + i * 3600, t, 0.1f, 0, 802, 20, t - 1.5f, 1.5f };
  }
  if (frosty) {
    static const float cold[24] = { 1.2f, .9f, .6f, .4f, .2f, -.1f, -.5f, -.9f, -1.2f, -1.5f, -1.7f, -1.9f, -2, -1.6f, -.6f, .6f, 1.5f, 2.3f, 2.9f, 3.1f, 2.9f, 2.4f, 2, 1.6f };
    for (int i = 0; i < OW_HOURS; i++) { ow_hour[i].temp = cold[i % 24]; ow_hour[i].dew_point = cold[i % 24] - 1.5f; }
    if (n == "ice") { for (float &m : minutes) m = 1; for (int i = 0; i < 10; i++) wet(i, 0.8f, 500); }
    else            { wet(22, 0.3f, 500); wet(23, 0.5f, 500); }
  }
  else if (n == "rain") { for (float &m : minutes) m = 1.5f; for (int i = 0; i < 5; i++) wet(i, 1.2f, 501); }
  else if (mock_now == at(14, 37) && !summer) { wet(3, 1.6f, 501); wet(4, 3.2f, 501); wet(5, 1.2f, 500); }
  if (n == "storm") { wet(4, 8.5f, 211); wet(5, 4, 201); wet(6, 1, 500); }
  if (n == "sleet") { wet(2, 1.2f, 616); wet(3, 2, 616); }

  ow_var = {};
  const bool april = !winter && !summer && n != "vent" && n != "night" && n != "warnednight" && n != "dark" && n != "moonrise" && n != "dawn";
  ow_var.temperature = frosty ? 1.2f : winter ? -10.8f : summer ? 24.6f : april ? 10.8f : 6.4f;
  ow_var.humidity    = 77;
  ow_var.wind_speed  = april ? 6.5f : frosty ? 1.2f : winter ? 26 : 2.4f;
  ow_var.wind_speed_bft = calc_beaufort(ow_var.wind_speed);
  ow_var.wind_dir    = winter ? 40 : n == "night" ? 290 : 247;
  ow_var.sun_rise    = rise + shift;
  ow_var.sun_set     = set + shift;
  /*  The moon as it is on that day. */
  for (uint32_t t = mock_now; t < mock_now + 2 * 86400 && (!ow_var.moon_rise || !ow_var.moon_set); t += 60) {
    if (!up(t) && up(t + 60) && !ow_var.moon_rise) ow_var.moon_rise = t + 60;
    if (up(t) && !up(t + 60) && !ow_var.moon_set)  ow_var.moon_set = t + 60;
  }
  struct tm lt;
  const time_t tt = mock_now;
  gmtime_s(&lt, &tt);
  ow_var.moon_phase = moon_phase(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour);
  ow_var.clouds     = 40;

  static const struct { float lo, hi, mm; uint32_t id; } D[3][4] = {
    { { 5, 11, 6, 501 }, { 5, 15, 1, 802 }, { 12, 17, 0, 800 }, { 10, 14, 4, 500 } },
    { { -14, -10, 3, 616 }, { -18, -11, 0, 800 }, { -2, 3, 12, 601 }, { 2, 6, 0.4f, 804 } },
    { { -2, 4, 0, 801 }, { -2, 3, 1, 500 }, { -1, 4, 0, 803 }, { 2, 6, 3, 500 } } };
  const int table = frosty ? 2 : winter;
  for (int i = 0; i < OW_DAYS; i++) {
    ow_forecast[i] = {};
    ow_forecast[i].temp_min = D[table][i % 4].lo; ow_forecast[i].temp_max = D[table][i % 4].hi;
    ow_forecast[i].rain     = D[table][i % 4].mm; ow_forecast[i].id       = D[table][i % 4].id;
    /*  In the storm a calm and the four points of the compass, up to force 12. */
    static const struct { float ms; uint16_t deg; } W[2][4] = { { { 6.5f, 247 }, { 3.9f, 315 }, { 2.4f, 135 }, { 9, 202 } },
                                                                { { 33, 0 }, { 26, 90 }, { 0.1f, 180 }, { 12, 270 } } };
    ow_forecast[i].wind_speed = W[summer][i % 4].ms; ow_forecast[i].wind_deg = W[summer][i % 4].deg;
    ow_forecast[i].sunrise  = rise + shift + i * (86400 - 130); ow_forecast[i].sunset = set + shift + i * (86400 + 110);
  }
  if (n == "traces") {               /* a little rain; none; some with a cloud's code; snow     */
    static const struct { float rain, snow; uint32_t id; float clouds; } T[4] = {
      { 0.3f, 0, 500, 90 }, { 0, 0, 500, 60 }, { 0.6f, 0, 802, 40 }, { 0, 0.2f, 804, 100 } };
    for (int i = 0; i < 4; i++) {
      ow_forecast[i].rain = T[i].rain; ow_forecast[i].snow = T[i].snow;
      ow_forecast[i].id = T[i].id;     ow_forecast[i].clouds = T[i].clouds;
    }
  }
  if (n.rfind("drops", 0) == 0) {    /* the drops of a day follow its amount: four days as they were, the limits, what keeps its own */
    static const struct { float rain, snow; uint32_t id; } T[5][4] = {
      { { 8.72f, 0, 501 }, { 4.41f, 0, 500 }, { 14.64f, 0, 501 }, { 3.4f, 0, 501 } },
      { { 4.45f, 0, 502 }, { 4.55f, 0, 500 }, { 19.45f, 0, 302 }, { 19.55f, 0, 500 } },
      { { 25, 0, 520 }, { 25, 0, 511 }, { 2, 0, 211 }, { 0, 1, 602 } },
      { { 0.3f, 0, 501 }, { 1.45f, 0, 502 }, { 1.55f, 0, 500 }, { 0.4f, 0, 804 } },
      { { 0.6f, 0, 522 }, { 3, 0, 521 }, { 12, 0, 520 }, { 22, 0, 531 } } };
    const auto &day = T[n == "drops_limits" ? 1 : n == "drops_kept" ? 2 : n == "drops_one" ? 3 : n == "drops_shower" ? 4 : 0];
    for (int i = 0; i < 4; i++) { ow_forecast[i].rain = day[i].rain; ow_forecast[i].snow = day[i].snow; ow_forecast[i].id = day[i].id; ow_forecast[i].clouds = 100; }
  }
  if (n.rfind("now_", 0) == 0) {
    static const struct { const char *name; uint32_t id; float mm, clouds, wind, t, far; int h, m; } N[] = {
      { "clear", 800, 0, 3, 3.5f, 22, 10000, 13, 40 },     { "clouds", 803, 0, 60, 4, 14, 10000, 13, 40 },
      { "overcast", 804, 0, 100, 4, 9, 10000, 12, 10 },    { "wind", 803, 0, 60, 15, 11, 10000, 11, 20 },
      { "dusk", 801, 0, 20, 2.5f, 13, 10000, 20, 5 },      { "clearnight", 800, 0, 2, 2.5f, 5, 10000, 22, 45 },
      { "cloudynight", 803, 0, 70, 5, 7, 10000, 23, 30 },  { "rain1", 500, 0.3f, 90, 4, 9, 9000, 13, 40 },
      { "rain2", 501, 2.5f, 100, 6, 9, 6000, 13, 40 },     { "rain3", 503, 15, 100, 9, 9, 2000, 13, 40 },
      { "nightrain", 501, 2.5f, 100, 6, 7, 6000, 23, 30 }, { "storm", 211, 6, 100, 9, 21, 5000, 17, 0 },
      { "flash", 211, 6, 100, 9, 21, 5000, 17, 0 },        { "drystorm", 211, 0, 90, 5, 24, 9000, 17, 0 },
      { "snow1", 600, 0.3f, 100, 3, -2, 4000, 13, 40 },    { "snow2", 601, 2.5f, 100, 4, -2, 1000, 13, 40 },
      { "snow3", 602, 15, 100, 6, -2, 300, 13, 40 },       { "fog1", 741, 0, 90, 1.5f, 3, 600, 8, 10 },
      { "fog2", 741, 0, 90, 1.5f, 3, 200, 8, 10 },         { "fog3", 741, 0, 90, 1, 3, 60, 8, 10 },
      { "warnedrain", 502, 8, 100, 12, 9, 3000, 13, 40 },  { "nightsnow", 601, 2.5f, 100, 4, -3, 1000, 21, 10 },
      { "nightfog", 741, 0, 90, 1.5f, 4, 200, 23, 0 },     { "frost", 801, 0, 20, 2.5f, -6, 10000, 12, 40 },
      { "moonless", 803, 0, 60, 4, 5, 10000, 0, 0 },       { "greynight", 804, 0, 100, 4, 7, 10000, 23, 40 },
      { "gale", 502, 6, 100, 22, 9, 3000, 16, 20 },        { "newyear", 800, 0, 4, 2.5f, 1, 10000, 0, 0 },
      { "xmas", 800, 0, 4, 2.5f, -1, 10000, 22, 15 },      { "halloween", 801, 0, 15, 3, 8, 10000, 23, 0 } };
    for (const auto &w : N) {
      if (n != std::string("now_") + w.name) continue;
      if (n != "now_moonless") mock_now = at(w.h, w.m);
      for (int i = 0; i < OW_HOURS; i++) ow_hour[i].dt = mock_now / 3600 * 3600 + i * 3600;
      for (float &m : minutes) m = w.mm;
      if (w.mm) for (int i = 0; i < 3; i++) wet(i, w.mm, w.id);
      ow_var.id = w.id;            ow_var.clouds = w.clouds;   ow_var.temperature = w.t;
      ow_var.visibility = w.far;   ow_var.wind_speed = w.wind; ow_var.wind_speed_bft = calc_beaufort(w.wind);
    }
  }
  if (n == "wetnight" || n == "showernight") { mock_now = at(21, 10); for (int i = 0; i < OW_HOURS; i++) ow_hour[i].dt = mock_now / 3600 * 3600 + i * 3600; wet(1, 0.4f, 500); wet(2, 1.3f, 501); wet(3, 9, 502);
    if (n[0] == 's') { wet(1, 0.6f, 521); wet(2, 0, 800); wet(3, 0, 800); } }
  if (n == "co2" || n == "vent") { scd_ok = true; in_co2 = 1070; }
  if (n == "vent") co2_history();
  if (n == "empty") { mock_now = 30; ow_var = {}; ow_var.temperature = ow_var.humidity = NAN; ow_have = false; ow_hour_n = 0; bme_var.temperature = bme_var.humidity = NAN; }
}

/*  As in src/openweather.cpp. */
uint32_t calc_beaufort(float w)
{
  static const float lim[] = { 0.2f, 1.5f, 3.3f, 5.4f, 7.9f, 10.7f, 13.8f, 17.1f, 20.7f, 24.4f, 28.4f, 32.6f };
  uint32_t b = 0;
  while (b < 12 && w >= lim[b]) b++;
  return b;
}
uint32_t moon_phase(int y, int mo, int d, double h)          /* near enough for a picture */
{
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d;
  const double age = fmod((_mkgmtime(&t) + h * 3600 - 947182440.0) / 86400, 29.530589);
  return ((uint32_t)((age / 29.530589 * 360 + 7.5) / 15) + 23) % 24;
}

/*  Made-up Kp values in NOAA's format, through the firmware's aurora_parse(). */
static void aurora_read(const char *path)
{
  static aurora_t a;
  static char     json[16384];
  char            err[64];
  FILE           *f = fopen(path, "rb");
  JsonDocument    doc;
  const size_t    n = f ? fread(json, 1, sizeof(json), f) : 0;
  if (f) fclose(f);
  if (!n || deserializeJson(doc, (const char *)json, n) || !aurora_parse(doc, &a, err, sizeof(err))) {
    fprintf(stderr, "bad Kp values\n");
    exit(3);
  }
  a.fetched   = mock_now - 12 * 60;
  aurora_data = &a;
}

int main(int argc, char **argv)
{
  if (argc < 4) { fprintf(stderr, "see the top of wx_shot.cpp\n"); return 2; }
  std::string n = argv[1];
  char        who[32] = "0";
  bool        later = false;
  float       age = 0;
  if (n.find('+') != std::string::npos) {
    sscanf(n.c_str() + n.find('+'), "+%24[^+]+%f", who, &age);
    n.resize(n.find('+'));
    later = true;
  }
  cfg.lang = strcmp(argv[2], "en") ? LANG_DE : LANG_EN;
  cfg.co2_warn = 1000; cfg.co2_alarm = 2000; cfg.altitude_m = 12;
  scene(n.rfind("outlook_", 0) == 0 ? n.substr(8) : n);
  if ((n == "kp" || n == "aurora") && argc > 4) aurora_read(argv[4]);
  lvp_begin();
  if (n.rfind("warned", 0) == 0 || n == "now_warnedrain") nina_test(1);
  info_max = n == "info_max";
  if (n.rfind("info", 0) == 0)    info_show();
  if (n.rfind("outlook", 0) == 0) outlook_show();
  if (n == "vent")    vent_show();
  if (n == "sky")     sky_show();
  if (n == "aurora")  aurora_show();
  /*  What a tap opens, on a grid of 20 px: one letter a window, "." for none. */
  if (n == "day" || n == "night" || n == "co2") {
    lvp_render(page_weather_lv(), 0);
    for (int y = 10; y < SCREEN_H; y += 40) {
      printf("%-6s", n.c_str());
      for (int x = 10; x < SCREEN_W; x += 20) putchar(".VOSAI"[page_weather_hit(x, y)]);
      putchar('\n');
    }
  }
  lvp_render(page_weather_lv(), 0);
#if PANEL_SKY
  /*  The sky moves for four seconds. Then it stands still, and what was made piece by piece has to
   *  agree with one made in one go. */
  if (n.rfind("now_", 0) == 0) {
    cfg.sky_anim = 1;
    cfg.sky_speed = 100;
    cfg.sky_guests = GUESTS_OFF;
    if (strcmp(who, "0")) {
      guest_store_begin();
      for (int i = 0; i < GUESTS_ALL; i++) { mock_ms += 33; guest_store_poll(); }
      cfg.sky_guests = GUESTS_OFTEN;
      page_weather_lv();                                       /* the planets                  */
      lvp_render(page_weather_lv(), 0);
      for (int i = 0; i < 9; i++) { mock_ms += 33; if (page_weather_lv_animate()) lvp_handler(); }
      wsky_guest(who);
      for (int i = 0; i < 80 && guests_now() == G_NONE; i++) { mock_ms += 33; guest_store_poll(); if (page_weather_lv_animate()) lvp_handler(); }
    }
    auto t0 = std::chrono::steady_clock::now();
    /*  So many minutes later, one after the other as on the display: what the dot, the sun or the moon leaves behind. */
    if (const char *on = getenv("WX_LATER")) {
      for (int k = 0; k < atoi(on); k++) {
        mock_now += 60;
        page_weather_lv_tick();
        for (int i = 0; i < 40; i++) { mock_ms += 33; if (page_weather_lv_animate()) lvp_handler(); }
        lvp_handler();
      }
      return lvh_write_ppm(0, argv[3]);
    }
    if (later) {
      const int step = SKY_LEAN ? 83 : 33;
      double most = 0, all = 0;
      int    n_all = 0, sh = 0;
      for (float t = 0; age < 0 ? guests_now() != G_NONE && t < 400 : t < age; t += step / 1000.0f) {
        const auto t1 = std::chrono::steady_clock::now();
        const shape_t *s;
        mock_ms += step;
        if (page_weather_lv_animate()) lvp_handler();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
        most = std::max(most, ms); all += ms; n_all++;
        sh = std::max(sh, guests_shapes(&s, NULL));
        if (age < 0 && guests_now() == G_NONE) printf("  %s %.0f s,", who, t);
      }
      printf("%-24s %6.2f ms a picture, at most %6.2f; %d shapes, %s\n", argv[1], n_all ? all / n_all : 0, most, sh, guests_name());
      if (age >= 0) return lvh_write_ppm(0, argv[3]);
    }
    const bool flash = n == "now_flash" || n == "now_drystorm";     /* stop in the middle of one */
    const int  steps = flash ? 77 : 120;
    for (int i = 0; i < steps; i++) { mock_ms += 33; if (page_weather_lv_animate()) lvp_handler(); }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / steps;
    if (flash) goto shown;
    cfg.sky_speed = 0;
    for (int i = 0; i < 9; i++) { mock_ms += 33; if (page_weather_lv_animate()) lvp_handler(); }
    auto differ = [&]() {
      std::vector<uint16_t> a((uint16_t *)ui_lv_buffer(0), (uint16_t *)ui_lv_buffer(0) + SCREEN_W * SCREEN_H);
      cfg.sky_anim = 0;
      cfg.lang ^= 1;                              /* a reason to draw all of it anew        */
      page_weather_lv();
      cfg.lang ^= 1;
      lvp_render(page_weather_lv(), 0);
      unsigned diff = 0;
      for (size_t i = 0; i < a.size(); i++) if (a[i] != ((uint16_t *)ui_lv_buffer(0))[i]) { diff++; if (getenv("WX_DIFF") && diff % 100 == 1) printf("  %d,%d", (int)(i % SCREEN_W), (int)(i / SCREEN_W)); }
      cfg.sky_anim = 1;
      return diff;
    };
    const unsigned once = differ();
    /*  ... and so has the clock a minute later; the sun may be some pixels behind. */
    page_weather_lv();
    if (getenv("HEAP_MOST")) host_heap_most = (size_t)atol(getenv("HEAP_MOST"));      /* no larger piece is free any more */
    mock_now += 60;
    page_weather_lv_tick();
    lvp_handler();
    const unsigned later = differ();
    printf("%-16s %s %6.2f ms a picture; made in one go %u px differ, a minute later %u\n", n.c_str(), argv[2], ms, once, later);
  }
shown:
#endif

  /*  The 1 Hz update a minute later has to give what a fresh drawing gives. */
  if (n == "day" || n == "night") {
    mock_now += 60;
    page_weather_lv_tick();
    lvp_handler();
    std::vector<uint16_t> tick((uint16_t *)ui_lv_buffer(0), (uint16_t *)ui_lv_buffer(0) + SCREEN_W * SCREEN_H);
    lvp_render(page_weather_lv(), 1);
    size_t diff = 0;
    for (size_t i = 0; i < tick.size(); i++) diff += tick[i] != ((uint16_t *)ui_lv_buffer(1))[i];
    printf("%s: a minute later %u px differ between update and fresh drawing\n", argv[1], (unsigned)diff);
    mock_now -= 60;
    lvp_render(page_weather_lv(), 0);
  }
  return lvh_write_ppm(0, argv[3]);
}

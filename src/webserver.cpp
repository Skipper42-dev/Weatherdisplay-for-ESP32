/*======================================================================================
 *  webserver — the status page, its JSON API, settings, and the firmware upload
 *
 *  Everything the display says about itself over HTTP is in this file; include/app.h
 *  is the whole of what it may see of the rest of the firmware.
 *
 *  The routes:
 *      GET  /                      the page, straight out of flash
 *      GET  /api/status            everything the display currently knows, as JSON
 *      GET  /api/warnings          the official warnings in force, with their texts
 *      GET  /api/history?span=...  the climate rings, decimated, chunked
 *      GET  /api/radar.bmp?scale=n the radar frame on show, as an image
 *      GET  /api/log               the serial output of the last hours; ?tail=n: its last n bytes
 *      GET  /api/settings          the runtime tunables
 *      GET  /api/mqtt              the broker settings, without the password
 *      GET  /api/wifi              the stored network and those in reach; ?scan=1: look again
 *      GET  /api/secrets           which keys are stored (never the keys), the eFuse
 *                                  state and the last key check
 *      GET  /metrics               Prometheus text exposition
 *      GET  /climate.dat           the raw ring file, to keep or plot elsewhere
 *
 *      POST /api/settings          change them; absent fields keep their value
 *      POST /api/settings/reset    back to the compiled-in defaults
 *      POST /api/mqtt              new broker settings; a new password is tested first
 *      POST /api/secrets           new keys / web password: queued for a test,
 *                                  stored only if it passes (key_check.h)
 *      POST /api/climate/clear     throw the climate history away
 *      POST /update                a new firmware or filesystem image, then a restart
 *      POST /api/restart           restart
 *      POST /api/location/forget   forget the stored position, then restart
 *      POST /api/wifi              another WiFi network, then restart into it
 *      POST /api/wifi/forget       forget the WiFi credentials, then restart
 *
 *  WHO MAY DO WHAT. The GETs are open and harmless; none of them ever returns a key
 *  or a password. The POSTs change the device, and one of them replaces its
 *  firmware, so all of them go through web_authorised(). That asks for nothing until
 *  a web password has been set on the page ("Zugangsdaten") - from then on the
 *  browser prompts for the user "admin" and that password, once. Without it, anything
 *  on the LAN that can reach port 80 can flash this device: fine on a home network
 *  you trust. It is HTTP Basic over plain http, so it keeps out the curious, not
 *  somebody who can read the network - and a key typed into the page crosses the
 *  LAN in the clear that one time.
 *
 *  A web page on the internet, open in a browser on the same LAN, cannot read anything
 *  here, but it could send a POST - and the browser would add the password it knows. Such
 *  a request says where it comes from, and is refused (foreign_page()).
 *
 *  The page is served once and then polls the API rather than reloading itself.
 *
 *  All of this runs in loop(), at priority 1 on core 1. It is the lowest-priority
 *  thing in the firmware by design: ui_task at 5 and net_task at 4 both preempt it,
 *  so a browser left open on the page cannot slow the display down. In exchange the
 *  GET handlers must not block — they take data_mux with a timeout and answer 503
 *  rather than wait, because a stalled handler would hold a core for its timeout.
 *====================================================================================*/
#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <LittleFS.h>
#include "esp_partition.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <time.h>
#include <limits>
#include <math.h>
#include <string.h>

#include "app.h"
#include "lv_port.h"            /* ui_glass(), lvp_word(): the picture of /api/screen.bmp */
#include "test_build.h"
#include "settings.h"
#include "time_zone.h"
#include "logring.h"
#include "location_cache.h"
#include "wifi_portal.h"
#include "wifi_watch.h"
#include "mqtt.h"
#include "i18n.h"
#include "elbe.h"
#include "satellites.h"
#include "nina.h"
#include "flights.h"
#include "guest_store.h"
#include "webui_page_gz.h"
#include "web_queue.h"
#include "secret_store.h"
#include "key_check.h"

static QueueWebServer web;

/*  Which board this image is for, at a place in the file that does not move: ESP-IDF
 *  keeps .rodata_custom_desc for such things, right behind its own description of the
 *  app. An update compares it, and so does the status page (fwBoard() in index.html). */
#define BOARD_MARK_AT   288                     /* bytes into firmware.bin */
#define BOARD_MARK_TAG  "S3T-BRD"

struct board_mark_t {
  char tag[8];
  char board[24];
};
extern const board_mark_t board_mark;
__attribute__((section(".rodata_custom_desc"), used))
const board_mark_t board_mark = { BOARD_MARK_TAG, PANEL_BOARD };

/*  "Authorization: Basic <base64 of admin:password>" checked against the stored
 *  hash (secret_store.h). The WebServer's own authenticate() wants the password in
 *  clear to compare with, and that is not kept anywhere. */
static int b64v(char c)
{
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

static bool basic_ok(void)
{
  String h = web.header("Authorization");
  if (!h.startsWith("Basic ")) return false;

  char     out[SEC_VALUE_MAX + 8];
  size_t   n = 0;
  uint32_t acc = 0;
  int      bits = 0;
  for (size_t i = 6; i < h.length(); i++) {
    int v = b64v(h[i]);
    if (v < 0) break;                       /* '=' padding, or the end */
    acc = (acc << 6) | (uint32_t)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (n >= sizeof(out) - 1) { sec_wipe(out, sizeof(out)); return false; }
      out[n++] = (char)((acc >> bits) & 0xFF);
    }
  }
  out[n] = 0;
  for (size_t i = 0; i < h.length(); i++) h[i] = 0;

  bool ok = n > 6 && !strncmp(out, "admin:", 6) && sec_webpw_check(out + 6);
  sec_wipe(out, sizeof(out));
  return ok;
}

/*  Whether another web page caused this request. Browsers put the origin of the page into
 *  every POST - "http://host", or "null" - and a script can neither change nor omit it.
 *  curl, Home Assistant and the like send none. Not covered: a foreign name that was made
 *  to point at this address (DNS rebinding). */
static bool foreign_page(void)
{
  const String o = web.header("Origin");
  if (!o.length()) return false;
  const int i = o.indexOf("://");
  if (i > 0 && o.substring(i + 3).equalsIgnoreCase(web.hostHeader())) return false;
  Log.printf("web: refused a POST from %s\n", o == "null" ? "a page without an address" : "another page");
  return true;
}

/*  True when the request may change the device: it does not come from a foreign page,
 *  and the password is there if one is set. If not, this has already answered - 403, or
 *  401 with the challenge that makes the browser ask - so the caller just returns. See the
 *  note at the top of this file for what this does and does not buy. */
static bool web_authorised(void)
{
  if (foreign_page()) {
    web.send(403, "application/json", "{\"error\":\"request from another web page\"}");
    return false;
  }
  if (!sec_webpw_isset()) return true;
  if (basic_ok()) return true;
  web.requestAuthentication(BASIC_AUTH, "Wetterdisplay");
  return false;
}

/*  A restart asked for by a handler, carried out by web_loop() once the reply has had
 *  time to leave. Restarting from inside the handler would cut the response off and
 *  the page would report a failure for something that worked. 0 means none pending. */
static uint32_t    restart_at  = 0;
static const char *restart_why = "";

void web_restart_in(uint32_t ms, const char *why)
{
  restart_why = why;
  restart_at  = millis() + ms;
  if (!restart_at) restart_at = 1;       /* 0 is "none", so never land on it */
}

#define WEBUI_HIST_MAX   480      /* points per series after decimation */
#define WEBUI_CHUNK     1024      /* flush the builder at about this size */

/*----- JSON assembly ----------------------------------------------------------------
 *  Hand-rolled rather than ArduinoJson: the documents here are write-only and
 *  mostly numbers, so a serialiser that has to build a tree first would cost more
 *  PSRAM and more code than appending to a String that has been reserved once.
 *
 *  Every helper leaves a trailing comma and js_end() removes it. Tracking "is this
 *  the first member" at each of the dozen nesting points is where hand-built JSON
 *  normally goes wrong. */

static void js_key(String &o, const char *key)
{
  o += '"'; o += key; o += "\":";
}

/*  NaN becomes null, not the "nan" that %f would print. nan is not valid JSON, so
 *  one missing sensor would make JSON.parse() throw on the whole document and the
 *  page would show nothing at all rather than five values and a dash. */
static void js_f(String &o, const char *key, float v, int dp)
{
  char b[24];

  js_key(o, key);
  if (isnan(v) || isinf(v)) o += "null";
  else { snprintf(b, sizeof(b), "%.*f", dp, (double)v); o += b; }
  o += ',';
}

static void js_i(String &o, const char *key, long v)
{
  js_key(o, key); o += v; o += ',';
}

static void js_b(String &o, const char *key, bool v)
{
  js_key(o, key); o += (v ? "true" : "false"); o += ',';
}

static void js_null(String &o, const char *key)
{
  js_key(o, key); o += "null,";
}

/*  The DWD's region names and the geocoded address can hold anything, so quotes,
 *  backslashes and control characters are escaped. UTF-8 passes through untouched,
 *  which is what the page wants for the umlauts. */
static void js_s(String &o, const char *key, const char *v)
{
  js_key(o, key);
  o += '"';
  for (const char *p = v ? v : ""; *p; p++) {
    char c = *p;
    if      (c == '"' || c == '\\')   { o += '\\'; o += c; }
    else if (c == '\n')                 o += "\\n";
    else if ((unsigned char)c < 0x20)   o += ' ';
    else                                o += c;
  }
  o += "\",";
}

/*  Closes an object or array and separates it from whatever comes next. */
static void js_end(String &o, char close)
{
  if (o.length() && o[o.length() - 1] == ',') o.remove(o.length() - 1);
  o += close;
  o += ',';
}

/*  Drops the separator js_end() left after the outermost brace. */
static void js_finish(String &o)
{
  if (o.length() && o[o.length() - 1] == ',') o.remove(o.length() - 1);
}

/*  The answer to keys and passwords just sent: whether they are being tried, as which job, or why not. */
static void web_send_job(bool q, uint32_t id, const char *err)
{
  String o;
  o.reserve(256);
  o = "{";
  js_b(o, "checking", q);
  js_i(o, "job", (long)id);
  js_s(o, "error", q ? "" : err);
  js_end(o, '}');
  js_finish(o);
  web.sendHeader("Cache-Control", "no-store");
  web.send(q ? 202 : 200, "application/json", o);
}

/*----- GET /api/status --------------------------------------------------------------*/

static void web_api_status(void)
{
  String o;
  char   hhmm[8] = "--:--";
  time_t now     = time(NULL);

  /*  Reserved once so the appends below never realloc, which is what keeps this
   *  short enough to do with data_mux held. */
  o.reserve(3584);

  if (now > 100000) {
    struct tm lt;
    localtime_r(&now, &lt);          /* a local tm: the global `timeinfo` belongs
                                      * to ui_task and must not be shared */
    snprintf(hhmm, sizeof(hhmm), "%02d:%02d", lt.tm_hour, lt.tm_min);
  }

  float td_in  = dew_point_c(bme_var.temperature, bme_var.humidity);
  float td_out = dew_point_c(ow_var.temperature,  ow_var.humidity);
  float ah_in  = abs_humidity_gm3(bme_var.temperature, bme_var.humidity);
  float ah_out = abs_humidity_gm3(ow_var.temperature,  ow_var.humidity);
  float dp3    = clim_pressure_delta(3.0f);

  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(400)) != pdTRUE) {
    web.sendHeader("Cache-Control", "no-store");
    web.send(503, "application/json", "{\"error\":\"busy\"}");
    return;
  }

  o = "{";
  js_i(o, "uptime_s",    (long)(millis() / 1000));
  /*  DRAM, not ESP.getFreeHeap(), which also counts IRAM nothing can use. */
  js_i(o, "heap",        (long)dram_free());
  js_i(o, "heap_low",    (long)dram_low());
  js_i(o, "psram",       (long)ESP.getFreePsram());
  js_i(o, "psram_total", (long)ESP.getPsramSize());
  js_i(o, "page",        (long)page_current);
  /*  Which firmware this is, so that after an upload the page can show that the
   *  new one is the one running. */
  js_s(o, "version",     FW_TEXT);
  js_s(o, "build",       BUILD_TIME);
  js_s(o, "panel",       PANEL_NAME);
  js_s(o, "board",       board_mark.board);
  js_s(o, "host",        PANEL_HOSTNAME ".local");
  js_s(o, "time",        hhmm);

  js_key(o, "location"); o += '{';
    js_s(o, "address", address);
    js_f(o, "lat", latitude,  5);
    js_f(o, "lon", longitude, 5);
  js_end(o, '}');

  js_key(o, "wifi"); o += '{';
    js_s(o, "ssid", WiFi.SSID().c_str());
    js_i(o, "rssi", (long)WiFi.RSSI());
    js_s(o, "ip",   WiFi.localIP().toString().c_str());
    char drop[80];
    wifi_last_drop(drop, sizeof(drop));
    js_i(o, "drops", (long)wifi_drops());
    js_s(o, "drop",  drop);
  js_end(o, '}');

  js_key(o, "in"); o += '{';
    js_b(o, "valid", bme_ok || scd_ok);
    js_s(o, "sensor", scd_ok ? scd4x_variant() : (bme_ok ? "BME280" : ""));
    js_f(o, "t",  bme_var.temperature, 1);
    js_f(o, "rh", bme_var.humidity,    1);
    js_f(o, "p",  bme_var.pressure,    1);
    js_b(o, "has_co2", scd_ok);
    js_f(o, "co2", in_co2, 0);
    js_i(o, "co2_level", co2_level(in_co2));
    js_i(o, "co2_warn",  cfg.co2_warn);
    js_i(o, "co2_alarm", cfg.co2_alarm);
    js_f(o, "td", td_in,  1);
    js_f(o, "ah", ah_in,  1);
  js_end(o, '}');

  js_key(o, "out"); o += '{';
    js_b(o, "valid", ow_have);
    js_f(o, "t",     ow_var.temperature, 1);
    js_f(o, "feels", ow_var.feels_like,  1);
    js_f(o, "rh",    ow_var.humidity,    0);
    js_f(o, "p",     ow_var.pressure,    0);
    js_f(o, "td",    td_out, 1);
    js_f(o, "ah",    ah_out, 1);
    js_f(o, "uvi",   ow_var.uvi, 1);
    js_f(o, "wind_ms", ow_var.wind_speed, 1);
    js_f(o, "gust_ms", ow_var.wind_gust,  1);
    if (ow_have) {
      js_i(o, "bft", (long)ow_var.wind_speed_bft);
      js_i(o, "dir", (long)ow_var.wind_dir);
      js_s(o, "dir_txt", compass_point(ow_var.wind_dir));
    }
    else {
      js_null(o, "bft");
      js_null(o, "dir");
      js_s(o, "dir_txt", "");
    }
  js_end(o, '}');

  js_f(o, "trend_3h", dp3, 1);
  js_s(o, "trend_txt", pressure_trend_text(dp3));
  {
    char vb[48];
    vent_t v = vent_eval(bme_var.temperature, bme_var.humidity,
                         ow_have ? ow_var.temperature : NAN,
                         ow_have ? ow_var.humidity    : NAN, in_co2);
    js_s(o, "vent", vent_text(v, vb, sizeof(vb)));
    js_b(o, "vent_now", vent_recommended(v));
  }
  js_i(o, "sunrise",    (long)ow_var.sun_rise);
  js_i(o, "sunset",     (long)ow_var.sun_set);
  js_i(o, "moon_phase", (long)ow_var.moon_phase);

  /*----- radar ------------------------------------------------------------------
   *  radar_valid and the flags are single words written by one task and read here,
   *  so they are read straight. radar_mux is deliberately NOT taken: loop() has no
   *  business waiting on the task that owns the frame images, and a frame count
   *  that is one out for one poll is of no consequence on a status page. */
  js_key(o, "radar"); o += '{';
    js_b(o, "off",       !page_on(PAGE_RADAR));
    js_i(o, "state",     (long)radar_state);
    js_i(o, "frames",    (long)radar_valid);
    js_i(o, "shown",     (long)radar_shown);
    js_i(o, "decode_ms", (long)radar_decode_ms);
    js_i(o, "lag_min",   (long)radar_lag_min);
    js_b(o, "stale",     radar_stale);
    js_b(o, "paused",    radar_paused);
    js_s(o, "msg",       radar_msg);

    /*  Same scan the radar page's nowcast strip does: -1 nothing in the hour,
     *  0 raining now, otherwise the minute the first 0.1 mm/h lands in. */
    float mins[OW_MINUTES];
    int   mins_n = ow_minutes_now(mins);
    if (mins_n >= 10) {
      int first = -1;
      for (int i = 0; i < mins_n; i++) {
        if (mins[i] >= 0.1f) { first = i; break; }
      }
      js_i(o, "next_rain_min", (long)first);
    }
    else js_null(o, "next_rain_min");
  js_end(o, '}');

  /*----- air pollution ----------------------------------------------------------*/
  js_key(o, "air"); o += '{';
    js_b(o, "off",   !page_on(PAGE_AIR));
    js_b(o, "valid", air_data.valid);
    js_i(o, "aqi",   (long)air_data.aqi);
    js_i(o, "dt",    (long)air_data.dt);
    js_f(o, "pm2_5", air_data.pm2_5, 1);
    js_f(o, "pm10",  air_data.pm10,  1);
    js_f(o, "no2",   air_data.no2,   1);
    js_f(o, "o3",    air_data.o3,    1);
    js_f(o, "so2",   air_data.so2,   1);
    js_f(o, "co",    air_data.co,    0);
    js_f(o, "nh3",   air_data.nh3,   1);
    js_s(o, "msg",   air_msg);
    /*  The bar references come from air_reference() rather than being repeated in
     *  the page's script, so the browser and the panel draw the same limits. */
    js_key(o, "ref"); o += '[';
      for (int i = 0; i < 4; i++) { o += String(air_reference(i), 0); o += ','; }
    js_end(o, ']');
  js_end(o, '}');

  /*----- pollen -----------------------------------------------------------------*/
  js_key(o, "pollen"); o += '{';
    js_b(o, "off",     !page_on(PAGE_AIR));
    js_b(o, "valid",   pollen_data.valid);
    js_s(o, "region",  pollen_data.region);
    js_s(o, "part",    pollen_data.partregion);
    js_s(o, "updated", pollen_data.last_update);
    js_s(o, "msg",     pollen_msg);

    js_key(o, "names"); o += '[';
      for (int i = 0; i < POLLEN_TYPES; i++) {
        o += '"'; o += pollen_display_name(i); o += "\",";
      }
    js_end(o, ']');

    js_key(o, "today"); o += '[';
      for (int i = 0; i < POLLEN_TYPES; i++) { o += (int)pollen_data.today[i]; o += ','; }
    js_end(o, ']');

    js_key(o, "tomorrow"); o += '[';
      for (int i = 0; i < POLLEN_TYPES; i++) { o += (int)pollen_data.tomorrow[i]; o += ','; }
    js_end(o, ']');
  js_end(o, '}');

  /*----- water level -------------------------------------------------------------
   *  Heights in metres above NHN, times in unix seconds; the page formats them. */
  js_key(o, "elbe"); o += '{';
    const elbe_t *e = elbe_data;
    const bool    ev = e && e->valid;
    js_b(o, "off",   !page_on(PAGE_ELBE));
    js_b(o, "valid", ev);
    js_s(o, "station", cfg.elbe_station);
    js_s(o, "msg",     elbe_msg);
    if (ev) {
      auto m = [](int16_t cm) { return (cm == ELBE_NONE) ? NAN : (float)cm / 100.0f; };
      js_s(o, "label",   e->label);
      js_f(o, "now",     m(e->now_cm), 2);
      js_i(o, "now_t",   (long)e->now_t);
      js_f(o, "trend",   (float)e->trend_cm / 100.0f, 2);
      js_f(o, "mhw",     m(e->mhw_cm), 2);
      js_f(o, "peak",    m(e->peak_cm), 2);
      js_i(o, "peak_t",  (long)e->peak_t);
      js_i(o, "cls",     (long)elbe_class(e));
      js_s(o, "cls_txt", elbe_class_name(elbe_class(e)));
      js_s(o, "warning", e->warning);
      js_i(o, "fetched", (long)e->fetched);
      js_key(o, "tides"); o += '[';
        for (int i = 0; i < e->ext_n && i < 4; i++) {
          o += '{';
          js_b(o, "hw", e->ext[i].high);
          js_i(o, "t",  (long)e->ext[i].t);
          js_f(o, "m",  m(e->ext[i].cm), 2);
          js_end(o, '}');
        }
      js_end(o, ']');
    }
  js_end(o, '}');

  /*----- warnings ---------------------------------------------------------------*/
  js_key(o, "alerts"); o += '[';
    for (int i = 0; i < ow_alert_n && i < OW_ALERTS; i++) {
      o += '{';
      char text[sizeof(ow_alert[i].event) + 32];
      js_s(o, "event",  alert_event_text(ow_alert[i].event, text, sizeof(text)));
      js_s(o, "sender", ow_alert[i].sender);
      js_i(o, "start",  (long)ow_alert[i].start);
      js_i(o, "end",    (long)ow_alert[i].end);
      js_end(o, '}');
    }
  js_end(o, ']');

  /*----- official warnings --------------------------------------------------------
   *  Only how many there are; the page fetches /api/warnings when `gen` changes. */
  js_key(o, "nina"); o += '{';
    nina_state_t ni;
    nina_state(&ni);
    js_b(o, "on",      cfg.nina_on);
    js_i(o, "n",       ni.n);
    js_i(o, "open",    ni.open);
    js_i(o, "gen",     (long)nina_gen);
    js_i(o, "checked", (long)ni.checked);
    js_s(o, "places",  ni.places);
    js_s(o, "msg",     ni.msg);
  js_end(o, '}');

  /*----- FlightAware, the aircraft page's third source of routes ----------------------*/
  js_key(o, "fa"); o += '{';
    uint8_t fa_used, fa_found;
    flights_aero_today(&fa_used, &fa_found);
    js_b(o, "key",   sec_has(SEC_AERO));
    js_i(o, "limit", cfg.fa_day);
    js_i(o, "today", fa_used);
    js_i(o, "found", fa_found);
  js_end(o, '}');

  js_end(o, '}');
  js_finish(o);

  xSemaphoreGive(data_mux);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
}

/*----- GET /api/warnings -----------------------------------------------------------
 *  The official warnings in force, with their texts: up to 6 kB each, so not part of
 *  /api/status, which the page asks for every few seconds. */
static void web_api_warnings(void)
{
  size_t n = 0;
  char  *j = nina_json(&n);
  web.sendHeader("Cache-Control", "no-store");
  if (!j) { web.send(503, "application/json", "[]"); return; }
  web.setContentLength(n);
  web.send(200, "application/json", "");
  for (size_t i = 0; i < n; i += 4096) web.sendContent(j + i, n - i < 4096 ? n - i : 4096);
  free(j);
}

/*----- GET /api/history ------------------------------------------------------------*/

/*  A comma at the end stays behind: js_end() takes it back if nothing follows. */
static void web_flush(String &o, bool force)
{
  if (force || o.length() >= WEBUI_CHUNK) {
    const bool comma = !force && o.endsWith(",");
    if (comma) o.remove(o.length() - 1);
    web.sendContent(o);
    o = comma ? "," : "";
  }
}

/*  One channel of the snapshot as a JSON array, nulls where the log has no data.
 *  The page draws a gap there rather than a straight line across a power cut,
 *  which is the whole reason the ring stores an explicit "nothing measured"
 *  instead of a zero. */
static void web_hist_series(String &o, const char *key,
                            const clim_sample_t *snap, uint16_t pts, int ch)
{
  char b[16];

  js_key(o, key);
  o += '[';
  for (uint16_t i = 0; i < pts; i++) {
    float v = clim_ch(&snap[i], ch);

    if (isnan(v)) o += "null";
    else { snprintf(b, sizeof(b), "%.1f", (double)v); o += b; }
    o += ',';
    web_flush(o, false);
  }
  js_end(o, ']');
}

/*  Chunked, because a year at 480 points across six channels is about 20 kB and
 *  there is no reason to hold all of it in heap at once. Transfer-Encoding:
 *  chunked is what CONTENT_LENGTH_UNKNOWN selects; sendContent("") ends it.
 *
 *  The window is copied out of the ring before any of it is sent, and the copy is
 *  what gets serialised. Two reasons, and data_mux is not one of them: the rings
 *  are written by clim_tick() in ui_task, which does not take data_mux, so taking
 *  it here would protect nothing. What the copy does buy is (a) the read of the
 *  ring is a tight loop of a few hundred slots rather than something interleaved
 *  with network writes, so the one slot clim_tick() could rewrite underneath it
 *  every five minutes is a vanishingly narrow target, and (b) nothing is held
 *  across a sendContent() that may block on a full TCP window.
 *
 *  5.7 kB of PSRAM at the worst decimation, for the length of one request. */
static void web_api_history(void)
{
  String             span = web.hasArg("span") ? web.arg("span") : String("24h");
  const clim_ring_t *r;
  uint16_t           n;

  if (span == "7d") {
    r = clim_hour();
    n = clim_span_samples(r, 7UL * 86400UL);
  }
  else if (span == "1y") {
    r = clim_hour();
    n = r ? r->count : 0;
  }
  else {
    span = "24h";
    r = clim_fine();
    n = r ? r->count : 0;
  }

  /*  clim_begin() can fail on a PSRAM problem, in which case there are no rings to
   *  read and the page should be told so rather than get an empty 200. */
  if (!r || !r->buf) {
    web.sendHeader("Cache-Control", "no-store");
    web.send(503, "application/json", "{\"error\":\"no history\"}");
    return;
  }

  uint16_t step = 1;
  while (n / step > WEBUI_HIST_MAX) step++;

  uint16_t pts   = (uint16_t)((n + step - 1) / step);
  uint16_t first = (uint16_t)(r->count - n);     /* oldest sample of the window */

  clim_sample_t *snap    = NULL;
  int16_t       *co2snap = NULL;
  uint32_t       t0      = 0;

  if (pts) {
    snap    = (clim_sample_t *)ps_malloc((size_t)pts * sizeof(clim_sample_t));
    co2snap = (int16_t *)ps_malloc((size_t)pts * sizeof(int16_t));
    if (!snap || !co2snap) {
      free(snap);
      free(co2snap);
      web.sendHeader("Cache-Control", "no-store");
      web.send(503, "application/json", "{\"error\":\"out of memory\"}");
      return;
    }
    t0 = clim_time_of(r, first);
    for (uint16_t i = 0; i < pts; i++) {
      const clim_sample_t *s = clim_get(r, (uint16_t)(first + i * step));
      if (s) snap[i] = *s;
      else   snap[i].t_in = snap[i].h_in = snap[i].p_in =
             snap[i].t_out = snap[i].h_out = snap[i].p_out = CLIM_NA;
      co2snap[i] = clim_enc_co2(clim_co2(r, (uint16_t)(first + i * step)));
    }
  }

  String o;
  o.reserve(WEBUI_CHUNK + 256);

  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "application/json", "");

  o  = "{";
  js_s(o, "span", span.c_str());
  js_i(o, "dt",    (long)(r->dt * step));
  js_i(o, "first", (long)t0);
  js_i(o, "last",  (long)r->last);
  js_i(o, "n",     (long)pts);

  web_hist_series(o, "t_in",  snap, pts, 0);
  web_hist_series(o, "h_in",  snap, pts, 1);
  web_hist_series(o, "p_in",  snap, pts, 2);
  web_hist_series(o, "t_out", snap, pts, 3);
  web_hist_series(o, "h_out", snap, pts, 4);
  web_hist_series(o, "p_out", snap, pts, 5);

  /*  CO2 lives beside the samples, not in them; see climate_log.h. */
  js_key(o, "co2");
  o += '[';
  for (uint16_t i = 0; i < pts; i++) {
    char b[16];
    if (co2snap[i] == CLIM_NA) o += "null";
    else { snprintf(b, sizeof(b), "%d", (int)co2snap[i]); o += b; }
    o += ',';
    web_flush(o, false);
  }
  js_end(o, ']');
  js_i(o, "co2_warn",  cfg.co2_warn);
  js_i(o, "co2_alarm", cfg.co2_alarm);

  js_end(o, '}');
  js_finish(o);
  web_flush(o, true);

  free(snap);
  free(co2snap);
  web.sendContent("");
}

/*----- GET /api/radar.bmp -----------------------------------------------------------
 *  The radar map as an image, so the browser can show what the panel is showing.
 *
 *  The frame itself, not the composed page: the decoded DWD map with the rain on
 *  it, without the crosshair, the footer or the warning bars, which are drawn into
 *  the page rather than into the frame. The status page shows all of that in its
 *  own cards, so the picture is better off without them — and taking the frame
 *  rather than the page is what lets this answer from any page at all.
 *
 *  A BMP, because there is no PNG encoder on board: PNGdec only decodes, and
 *  encoding needs deflate. A real deflate might save 30 % on a radar image, for a lot
 *  of flash and a second of CPU, to shave a quarter second off a LAN transfer.
 *  Browsers render BMP.
 *
 *  ?scale=n (1..8) samples every nth pixel, which is the lever that actually
 *  matters: it divides the size by n * n, and 2 is what the page asks for.
 *
 *  The pixels are read straight out of the frame, a batch of rows at a time, each
 *  batch under radar_mux. There is no copy of the whole frame: that would need one
 *  free PSRAM block of SCREEN_W x SCREEN_H bytes (375 kB at 800 x 480, 600 kB at
 *  1024 x 600), more than some boards have left after a radar cycle. A batch is a few
 *  kB, so the lock is held for well under a millisecond and the reads are far shorter
 *  than a burst the bounce-buffer refill would notice.
 *
 *  Between batches net_task may decode a new frame into the same slot - a refresh
 *  replaces the set in place, slot by slot. Each slot counts its overwrites
 *  (radar_frame_gen), so a changed count, the slot being the busy one, or it no
 *  longer being below radar_valid ends the response early rather than finishing it
 *  with another image's pixels. That costs a broken picture now and then, on a
 *  reload while exactly that frame is being replaced.                           */

/*  The channel order is known rather than inferred: png_pal_entry() builds r5 g6 b5
 *  from the PNG's R,G,B triplet, and the row loop below takes them apart again in
 *  that order. */

static void web_put32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

/*  Rows are padded to a 4-byte boundary — a BMP rule that costs nothing at the
 *  widths this serves (every one of them lands on 4 already) but which a reader
 *  is entitled to rely on. */
static size_t web_bmp_stride(int w)
{
  return (((size_t)w * 3) + 3) & ~(size_t)3;
}

/*  The 54-byte header: a 14-byte BITMAPFILEHEADER then a 40-byte
 *  BITMAPINFOHEADER, all little-endian. A positive height means the rows that
 *  follow run bottom to top, which is the original BMP convention and the one
 *  every reader handles without complaint. */
static void web_bmp_header(uint8_t *hdr, int w, int h)
{
  uint32_t datasz = (uint32_t)(web_bmp_stride(w) * (size_t)h);

  memset(hdr, 0, 54);
  hdr[0] = 'B'; hdr[1] = 'M';
  web_put32(hdr + 2,  54 + datasz);        /* total file size            */
  web_put32(hdr + 10, 54);                 /* offset to the pixel array  */
  web_put32(hdr + 14, 40);                 /* DIB header size            */
  web_put32(hdr + 18, (uint32_t)w);
  web_put32(hdr + 22, (uint32_t)h);
  hdr[26] = 1;                             /* colour planes, always 1    */
  hdr[28] = 24;                            /* bits per pixel             */
  web_put32(hdr + 34, datasz);
  web_put32(hdr + 38, 2835);               /* 72 dpi as pixels per metre */
  web_put32(hdr + 42, 2835);
}

/*  WEB_BMP_BATCH is how many bytes of rows go out per sendContent(). One call per
 *  row costs about 4.6 ms a row regardless of its width; batching roughly halves the
 *  time the response takes. */
#define WEB_BMP_BATCH   12288

/*  One output row of the BMP: source row `sy` of the frame, every `scale`th pixel,
 *  through the palette into B,G,R. The low bits are replicated from the high ones
 *  rather than zero-filled, which is what keeps white white: 0x1F << 3 is 0xF8, and
 *  a map full of 0xF8F8F8 instead of 0xFFFFFF reads as a visible grey cast in a
 *  browser next to the page's own background. */
static void web_bmp_row(uint8_t *o, const uint8_t *fpx, const uint16_t *pal,
                        int sy, int scale, int w, size_t pad)
{
  const uint8_t *src = fpx + (size_t)sy * SCREEN_W;

  for (int x = 0; x < w; x++) {
    const uint16_t c  = pal[src[(size_t)(x * scale)]];
    const uint8_t  r5 = (uint8_t)((c >> 11) & 0x1F);
    const uint8_t  g6 = (uint8_t)((c >>  5) & 0x3F);
    const uint8_t  b5 = (uint8_t)( c        & 0x1F);

    *o++ = (uint8_t)((b5 << 3) | (b5 >> 2));
    *o++ = (uint8_t)((g6 << 2) | (g6 >> 4));
    *o++ = (uint8_t)((r5 << 3) | (r5 >> 2));
  }
  for (size_t i = 0; i < pad; i++) *o++ = 0;
}

static void web_radar_bmp(void)
{
  const uint32_t t_enter = millis();

  if (radar_state == RADAR_EMPTY) {
    web.send(503, "text/plain", "no radar frame decoded yet\n");
    return;
  }

  int scale = web.hasArg("scale") ? (int)web.arg("scale").toInt() : 1;
  if (scale < 1) scale = 1;
  if (scale > 8) scale = 8;

  const int      w        = SCREEN_W / scale;
  const int      h        = SCREEN_H / scale;
  const size_t   rowbytes = web_bmp_stride(w);
  const size_t   pad      = rowbytes - (size_t)w * 3;
  const uint32_t datasz   = (uint32_t)(rowbytes * (size_t)h);

  /*  Rows go out in batches; see WEB_BMP_BATCH. The buffer is freed before this returns,
   *  but that can be the whole transfer later, many seconds over a weak WiFi: in DRAM it
   *  would lack exactly when a radar download wants memory for its TLS handshake. So
   *  PSRAM: sendContent() copies the bytes into lwIP's own buffers anyway, and 12 kB per
   *  call is nothing next to a radar decode. Behind the rows the frame's palette, too big
   *  for the 8 kB stack of the Arduino loop task. */
  uint8_t *bat = (uint8_t *)heap_caps_malloc(WEB_BMP_BATCH + 256 * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!bat) {
    web.send(503, "text/plain", "no memory for the rows\n");
    return;
  }
  const size_t brow = (size_t)WEB_BMP_BATCH / rowbytes;
  uint16_t    *pal  = (uint16_t *)(bat + WEB_BMP_BATCH);

  /*  Which frame, and its palette, fixed for the whole response. */
  int            k   = 0;
  uint32_t       gen = 0;
  const uint8_t *fpx = NULL;

  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) != pdTRUE) {
    free(bat);
    web.send(503, "text/plain", "radar busy, try again\n");
    return;
  }
  k = radar_shown;
  if (k < 0 || k >= radar_valid) k = 0;
  if (k == radar_busy) k = (k > 0) ? k - 1 : 1;
  if (k >= radar_valid) k = -1;
  gen = radar_frame_gen(k);
  const uint16_t *fpal = (k >= 0) ? radar_frame_palette(k) : NULL;
  fpx                  = (k >= 0) ? radar_frame_pixels(k)  : NULL;
  if (fpx && fpal) memcpy(pal, fpal, 256 * sizeof(uint16_t));
  xSemaphoreGive(radar_mux);

  if (!fpx || !fpal) {
    free(bat);
    web.send(503, "text/plain", "radar refreshing, no frame published\n");
    return;
  }

  uint8_t hdr[54];
  web_bmp_header(hdr, w, h);

  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(54 + datasz);
  web.send(200, "image/bmp", "");
  web.sendContent((const char *)hdr, sizeof(hdr));

  /*----- the pixels, bottom row first, one batch per lock ----------------------*/
  bool     cut   = false;
  uint32_t t_pix = 0;                    /* time spent building rows, lock held */
  int      y     = h - 1;

  while (y >= 0) {
    size_t n = 0;
    if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) != pdTRUE) {
      cut = true;
      break;
    }
    if (radar_frame_gen(k) != gen || k == radar_busy || k >= radar_valid) {
      xSemaphoreGive(radar_mux);
      cut = true;
      break;
    }
    const uint32_t t0 = millis();
    for (; n < brow && y >= 0; n++, y--)
      web_bmp_row(bat + n * rowbytes, fpx, pal, y * scale, scale, w, pad);
    t_pix += millis() - t0;
    xSemaphoreGive(radar_mux);

    web.sendContent((const char *)bat, n * rowbytes);
  }

  free(bat);

  /*  A cut response is shorter than its Content-Length; closing the connection
   *  is what tells the browser, which then shows a broken image. */
  if (cut) web.client().stop();

  Log.printf("web: radar.bmp scale %d -> %dx%d, %lu ms (rows %lu ms under the lock, "
             "%u rows per write)%s\n",
             scale, w, h, (unsigned long)(millis() - t_enter), (unsigned long)t_pix,
             (unsigned)brow, cut ? ", CUT: the frame was replaced meanwhile" : "");
}

/*----- GET /api/screen.bmp: what the glass shows ---------------------------------------
 *  A 24-bit BMP of the panel's picture (ui_glass(), ui.cpp), for checking a page on the
 *  hardware without standing in front of it. Read-only like /api/radar.bmp.
 *  The pixels are read while ui_task may draw, so a row can be caught half-way. Test
 *  builds also give one of the two page buffers, ?buf=0 or 1. */
static void web_screen_bmp(void)
{
  const uint32_t  t0       = millis();
  const uint16_t *px       = ui_glass();
#ifdef LVGL_TEST
  if (web.hasArg("buf")) {
    const long b = web.arg("buf").toInt();
    if (b < 0 || b > 1) { web.send(400, "text/plain", "buf=0 or 1\n"); return; }
    px = (const uint16_t *)ui_lv_buffer((int)b);
  }
#endif
  const size_t    rowbytes = web_bmp_stride(SCREEN_W);
  const uint32_t  datasz   = (uint32_t)(rowbytes * SCREEN_H);
  if (!px) {
    web.send(503, "text/plain", "no picture\n");
    return;
  }
  uint8_t *bat  = (uint8_t *)heap_caps_malloc(WEB_BMP_BATCH, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  size_t   brow = bat ? (size_t)WEB_BMP_BATCH / rowbytes : 0;
  if (!brow) {
    free(bat);
    web.send(503, "text/plain", "no memory for the rows\n");
    return;
  }
  uint8_t hdr[54];
  web_bmp_header(hdr, SCREEN_W, SCREEN_H);
  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(54 + datasz);
  web.send(200, "image/bmp", "");
  web.sendContent((const char *)hdr, sizeof(hdr));

  /*  Bottom row first; each word in the page buffers' order (lvp_word()), into B, G, R with the
   *  low bits filled from the high ones, so that white stays white. */
  for (int y = SCREEN_H - 1; y >= 0;) {
    size_t n = 0;
    for (; n < brow && y >= 0; n++, y--) {
      const uint16_t *src = px + (size_t)y * SCREEN_W;
      uint8_t        *o   = bat + n * rowbytes;
      for (int x = 0; x < SCREEN_W; x++) {
        const uint16_t c = lvp_word(src[x]);
        const uint8_t  r = (uint8_t)((c >> 11) & 0x1F), g = (uint8_t)((c >> 5) & 0x3F),
                       b = (uint8_t)(c & 0x1F);
        *o++ = (uint8_t)((b << 3) | (b >> 2));
        *o++ = (uint8_t)((g << 2) | (g >> 4));
        *o++ = (uint8_t)((r << 3) | (r >> 2));
      }
      for (size_t k = (size_t)SCREEN_W * 3; k < rowbytes; k++) *o++ = 0;
    }
    web.sendContent((const char *)bat, n * rowbytes);
  }
  free(bat);
  Log.printf("web: screen.bmp %dx%d in %lu ms\n", SCREEN_W, SCREEN_H,
             (unsigned long)(millis() - t0));
}

#ifdef LVGL_TEST
/*----- GET /api/lvtest: test sheets, pages and taps (lv_test.cpp) ------------------------
 *      ?sheet=N   test sheet N (1..6), 0 back to the pages
 *      ?page=N    page N (main.h's order), as Home Assistant would ask for it
 *      ?tap=X,Y   a tap at X, Y, as a finger would make it
 *      ?swipe=D   a swipe to the left, right, up or down (l, r, u, d)
 *      ?nina=V    a made-up warning for band and window (band, window, off), drawn only:
 *                 nina.cpp, MQTT and NVS never see it
 *      ?radar=V   the radar page's "stale" band or warnings window on or off (stale, alert)
 *      ?pop=V     the aurora or ventilation window, whether its symbol shows or not
 *      ?wifi=V    loses the network (drop, mute, radio): wifi_watch.h
 *      ?sky=N     a made-up weather for the sky (1..18), 0 the real one: weather_sky.cpp
 *      ?guest=ID  this guest of the sky again and again (guest_store.h), empty: as they come
 *      ?map=1     what lies where in the PSRAM, into the log
 *  so that every page, view and popup can be reached and photographed (/api/screen.bmp)
 *  without anyone at the panel. Test builds only ([env:rgb800c_lvgl]); changes no more than
 *  the picture, and the network for some seconds, so it asks for no password. */
static void web_lvtest(void)
{
  if (web.hasArg("sheet")) {
    const long n = web.arg("sheet").toInt();
    if (n < 0 || n > 6) { web.send(400, "text/plain", "sheet=0..6\n"); return; }
    lv_test_req = (int8_t)n;
  }
  else if (web.hasArg("swipe")) {
    const String d = web.arg("swipe");
    if      (d == "l") ui_test_swipe(-100, 0);       /* the finger's travel */
    else if (d == "r") ui_test_swipe(100, 0);
    else if (d == "u") ui_test_swipe(0, -100);
    else if (d == "d") ui_test_swipe(0, 100);
    else { web.send(400, "text/plain", "swipe=l, r, u or d\n"); return; }
  }
  else if (web.hasArg("nina")) {
    const String v = web.arg("nina");
    if      (v == "off")    lv_nina_req = 0;
    else if (v == "band")   lv_nina_req = 1;
    else if (v == "window") lv_nina_req = 2;
    else { web.send(400, "text/plain", "nina=off, band or window\n"); return; }
  }
  else if (web.hasArg("sky")) lv_sky_req = (int8_t)constrain(web.arg("sky").toInt(), 0L, 100L);
  else if (web.hasArg("guest")) { strlcpy(lv_guest_id, web.arg("guest").c_str(), 25); lv_guest_req = true; }
  else if (web.hasArg("map")) lvt_map();
  else if (web.hasArg("pop")) {
    const String v = web.arg("pop");
    if      (v == "aurora") lv_pop_req = 1;
    else if (v == "vent")   lv_pop_req = 2;
    else { web.send(400, "text/plain", "pop=aurora or vent\n"); return; }
  }
  else if (web.hasArg("radar")) {
    const String v = web.arg("radar");
    if      (v == "stale") lv_radar_req = 1;
    else if (v == "alert") lv_radar_req = 2;
    else { web.send(400, "text/plain", "radar=stale or alert\n"); return; }
  }
  else if (web.hasArg("wifi")) {
    const String v = web.arg("wifi");
    if      (v == "drop")  wifi_test(1);
    else if (v == "mute")  wifi_test(2);
    else if (v == "radio") wifi_test(3);
    else { web.send(400, "text/plain", "wifi=drop, mute or radio\n"); return; }
  }
  else if (web.hasArg("page")) {
    const long n = web.arg("page").toInt();
    if (n < 0 || n >= PAGE_COUNT) { web.send(400, "text/plain", "no such page\n"); return; }
    remote_page_req = (int8_t)n;
  }
  else if (web.hasArg("tap")) {
    const String t = web.arg("tap");
    const int    c = t.indexOf(',');
    const long   x = t.toInt(), y = (c > 0) ? t.substring(c + 1).toInt() : -1;
    if (c <= 0 || x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) {
      web.send(400, "text/plain", "tap=x,y on the screen\n");
      return;
    }
    ui_test_tap((int)x, (int)y);
  }
  else {
    web.send(400, "text/plain", "sheet=N, page=N, tap=x,y, swipe=D, nina=, radar=, pop=, sky=N, map=1 or wifi=\n");
    return;
  }
  web.send(200, "text/plain", "ok\n");
}
#endif

/*----- GET /metrics -----------------------------------------------------------------
 *  Prometheus text exposition, version 0.0.4. One metric per line as
 *  "name{labels} value", preceded by a HELP and a TYPE line. A scraper polls this
 *  every 15 to 60 seconds and keeps the history, which is the sane way to get
 *  years of trend out of a device that only holds one.
 *
 *  Scrape it with a job like
 *
 *      - job_name: wetterdisplay
 *        scrape_interval: 60s
 *        static_configs: [{ targets: ['<address of the display>:80'] }]
 *
 *  Note that this endpoint takes data_mux, so a scrape interval of a second or
 *  two would have a scraper contending with the display for it. A minute is
 *  plenty for quantities that move this slowly.                                  */

/*  HELP and TYPE belong to a metric FAMILY and must appear exactly once for it,
 *  before its samples. Prometheus rejects the whole scrape on a duplicate, so a
 *  family with several label sets — indoor and outdoor temperature, four gases —
 *  gets one m_head() and then one m_val() per series. */
static void m_head(String &o, const char *name, const char *help,
                   const char *type)
{
  o += "# HELP "; o += name; o += ' '; o += help; o += '\n';
  o += "# TYPE "; o += name; o += ' '; o += type; o += '\n';
}

/*  A missing reading is omitted rather than sent as 0: a gap in the series is the
 *  truth, where a zero would be plotted as a real measurement of zero. */
static void m_val(String &o, const char *name, const char *labels, float v)
{
  char b[32];

  if (isnan(v) || isinf(v)) return;

  o += name;
  if (labels && *labels) { o += '{'; o += labels; o += '}'; }
  snprintf(b, sizeof(b), " %.3f\n", (double)v);
  o += b;
}

static void web_metrics(void)
{
  String o;
  o.reserve(4096);

  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(400)) != pdTRUE) {
    web.send(503, "text/plain", "busy\n");
    return;
  }

  const bool out_ok = ow_have;

  m_head(o, "weather_temperature_celsius", "Air temperature", "gauge");
  m_val(o, "weather_temperature_celsius",
        scd_ok ? "location=\"indoor\",sensor=\"scd4x\""
               : "location=\"indoor\",sensor=\"bme280\"",
        bme_var.temperature);
  if (out_ok)
    m_val(o, "weather_temperature_celsius",
          "location=\"outdoor\",sensor=\"openweather\"", ow_var.temperature);

  m_head(o, "weather_humidity_percent", "Relative humidity", "gauge");
  m_val(o, "weather_humidity_percent", "location=\"indoor\"", bme_var.humidity);
  if (out_ok)
    m_val(o, "weather_humidity_percent", "location=\"outdoor\"", ow_var.humidity);

  m_head(o, "weather_pressure_hpa", "Barometric pressure", "gauge");
  m_val(o, "weather_pressure_hpa", "location=\"indoor\"", bme_var.pressure);
  if (out_ok)
    m_val(o, "weather_pressure_hpa", "location=\"outdoor\"", ow_var.pressure);

  if (scd_ok) {
    m_head(o, "weather_co2_ppm", "Indoor carbon dioxide", "gauge");
    m_val(o, "weather_co2_ppm", "location=\"indoor\"", in_co2);
  }

  m_head(o, "weather_dewpoint_celsius", "Dew point", "gauge");
  m_val(o, "weather_dewpoint_celsius", "location=\"indoor\"",
        dew_point_c(bme_var.temperature, bme_var.humidity));
  if (out_ok)
    m_val(o, "weather_dewpoint_celsius", "location=\"outdoor\"",
          dew_point_c(ow_var.temperature, ow_var.humidity));

  m_head(o, "weather_absolute_humidity_gm3",
         "Water vapour per cubic metre of air", "gauge");
  m_val(o, "weather_absolute_humidity_gm3", "location=\"indoor\"",
        abs_humidity_gm3(bme_var.temperature, bme_var.humidity));
  if (out_ok)
    m_val(o, "weather_absolute_humidity_gm3", "location=\"outdoor\"",
          abs_humidity_gm3(ow_var.temperature, ow_var.humidity));

  m_head(o, "weather_pressure_delta_3h_hpa",
         "Pressure change over the last three hours", "gauge");
  m_val(o, "weather_pressure_delta_3h_hpa", NULL, clim_pressure_delta(3.0f));

  if (out_ok) {
    m_head(o, "weather_wind_speed_mps", "Wind speed", "gauge");
    m_val(o, "weather_wind_speed_mps", "kind=\"sustained\"", ow_var.wind_speed);
    m_val(o, "weather_wind_speed_mps", "kind=\"gust\"", ow_var.wind_gust);

    m_head(o, "weather_wind_beaufort", "Wind force on the Beaufort scale", "gauge");
    m_val(o, "weather_wind_beaufort", NULL, (float)ow_var.wind_speed_bft);

    m_head(o, "weather_wind_direction_degrees", "Wind bearing", "gauge");
    m_val(o, "weather_wind_direction_degrees", NULL, (float)ow_var.wind_dir);

    m_head(o, "weather_uv_index", "UV index", "gauge");
    m_val(o, "weather_uv_index", NULL, ow_var.uvi);
  }

  m_head(o, "weather_alerts_active", "Severe-weather warnings in force", "gauge");
  m_val(o, "weather_alerts_active", NULL, (float)ow_alert_n);

  {
    nina_state_t ni;
    nina_state(&ni);
    if (cfg.nina_on && ni.checked) {
      m_head(o, "civil_warnings_active", "Official warnings of the population in force", "gauge");
      m_val(o, "civil_warnings_active", NULL, (float)ni.n);
      m_head(o, "civil_warning_severity", "The most severe of them: 1 minor to 4 extreme, 0 none", "gauge");
      m_val(o, "civil_warning_severity", NULL, (float)ni.sev);
    }
  }

  if (air_data.valid) {
    m_head(o, "air_quality_index", "OpenWeather AQI, 1 good to 5 very poor",
           "gauge");
    m_val(o, "air_quality_index", NULL, (float)air_data.aqi);

    m_head(o, "air_particulate_ugm3", "Particulate matter concentration", "gauge");
    m_val(o, "air_particulate_ugm3", "size=\"pm2_5\"", air_data.pm2_5);
    m_val(o, "air_particulate_ugm3", "size=\"pm10\"",  air_data.pm10);

    m_head(o, "air_gas_ugm3", "Trace gas concentration", "gauge");
    m_val(o, "air_gas_ugm3", "gas=\"no2\"", air_data.no2);
    m_val(o, "air_gas_ugm3", "gas=\"o3\"",  air_data.o3);
    m_val(o, "air_gas_ugm3", "gas=\"so2\"", air_data.so2);
    m_val(o, "air_gas_ugm3", "gas=\"co\"",  air_data.co);
    m_val(o, "air_gas_ugm3", "gas=\"nh3\"", air_data.nh3);
  }

  if (pollen_data.valid) {
    char lab[48];
    m_head(o, "pollen_index", "DWD pollen index, 0 none to 6 high", "gauge");
    for (int i = 0; i < POLLEN_TYPES; i++) {
      if (pollen_data.today[i] < 0) continue;
      snprintf(lab, sizeof(lab), "pollen=\"%s\"", pollen_name[i]);
      m_val(o, "pollen_index", lab, (float)pollen_data.today[i]);
    }
  }

  m_head(o, "radar_frames_published", "Decoded frames in the current loop",
         "gauge");
  m_val(o, "radar_frames_published", NULL, (float)radar_valid);

  m_head(o, "radar_decode_milliseconds", "Time to decode one frame", "gauge");
  m_val(o, "radar_decode_milliseconds", NULL, (float)radar_decode_ms);

  m_head(o, "radar_lag_minutes", "Age of the newest observation frame", "gauge");
  m_val(o, "radar_lag_minutes", NULL, (float)radar_lag_min);

  m_head(o, "radar_state", "0 empty, 1 ok, 2 error", "gauge");
  m_val(o, "radar_state", NULL, (float)radar_state);

  m_head(o, "esp_uptime_seconds", "Time since boot", "counter");
  m_val(o, "esp_uptime_seconds", NULL, (float)(millis() / 1000UL));

  m_head(o, "esp_heap_free_bytes", "Free internal DRAM, byte-addressable", "gauge");
  m_val(o, "esp_heap_free_bytes", NULL, (float)dram_free());

  m_head(o, "esp_heap_min_free_bytes", "Least free internal DRAM since boot", "gauge");
  m_val(o, "esp_heap_min_free_bytes", NULL, (float)dram_low());

  m_head(o, "esp_psram_free_bytes", "Free PSRAM", "gauge");
  m_val(o, "esp_psram_free_bytes", NULL, (float)ESP.getFreePsram());

  m_head(o, "esp_wifi_rssi_dbm", "WiFi signal strength", "gauge");
  m_val(o, "esp_wifi_rssi_dbm", NULL, (float)WiFi.RSSI());

  m_head(o, "esp_log_dropped_bytes", "Log bytes overwritten in the ring",
         "counter");
  m_val(o, "esp_log_dropped_bytes", NULL, (float)Log.dropped());

  xSemaphoreGive(data_mux);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "text/plain; version=0.0.4; charset=utf-8", o);
}

/*----- GET /api/log -----------------------------------------------------------------*/

/*  The ring, oldest first, as plain text; with ?tail=n only its last n bytes, which is
 *  what the status page asks for every five seconds - the whole ring is up to 768 kB.
 *  X-Log-Size says how much there is. The first partial line is dropped so the dump
 *  does not start mid-sentence — unless it begins at the genuine start of the log,
 *  with nothing overwritten and nothing left out.                                 */
static void web_log(void)
{
  const uint8_t *p0, *p1;
  size_t         n0, n1;

  Log.spans(&p0, &n0, &p1, &n1);

  const size_t all  = n0 + n1;
  const long   tail = web.hasArg("tail") ? web.arg("tail").toInt() : 0;
  size_t       skip = tail > 0 && (size_t)tail < all ? all - (size_t)tail : 0;
  const bool   cut  = skip || Log.dropped();

  if (skip >= n0) { skip -= n0; p0 = p1; n0 = n1; n1 = 0; }     /* all of it in span 1 */
  p0 += skip;
  n0 -= skip;

  if (cut && n0) {                      /* the partial line may reach into span 1 */
    const uint8_t *nl = (const uint8_t *)memchr(p0, '\n', n0);
    if (nl) { n0 -= (size_t)(nl + 1 - p0); p0 = nl + 1; }
    else if (n1 && (nl = (const uint8_t *)memchr(p1, '\n', n1))) {
      n0  = 0;
      n1 -= (size_t)(nl + 1 - p1);
      p1  = nl + 1;
    }
  }

  web.sendHeader("X-Log-Size", String((unsigned long)all));
  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(n0 + n1);
  web.send(200, "text/plain; charset=utf-8", "");
  if (n0) web.sendContent((const char *)p0, n0);
  if (n1) web.sendContent((const char *)p1, n1);
}

/*----- /api/settings ----------------------------------------------------------------*/

/*  The pages that can be switched off, as their checkboxes are called. */
static const struct { const char *arg; uint8_t page; } PAGE_ARG[] = {
  { "page_radar",   PAGE_RADAR   }, { "page_hourly",  PAGE_HOURLY  },
  { "page_elbe",    PAGE_ELBE    }, { "page_flights", PAGE_FLIGHTS },
  { "page_climate", PAGE_CLIMATE }, { "page_air",     PAGE_AIR     },
};
static_assert(sizeof(PAGE_ARG) / sizeof(PAGE_ARG[0]) == PAGE_COUNT - 1, "a checkbox for every page but the weather page");

static void web_settings_get(void)
{
  String o;
  o.reserve(512);

  o = "{";
  js_i(o, "pollen_region",  cfg.pollen_region);
  js_i(o, "pollen_part",    cfg.pollen_part);
  js_f(o, "radar_m_per_px", cfg.radar_m_per_px, 0);
  js_i(o, "radar_step_min", cfg.radar_step_min);
  js_i(o, "radar_span_min", cfg.radar_span_min);
  js_i(o, "radar_frame_ms", cfg.radar_frame_ms);
  js_i(o, "radar_hold_ms",  cfg.radar_hold_ms);
  js_i(o, "hourly_smooth",  cfg.hourly_smooth);
#if PANEL_SKY                                /* without them the page hides the two fields */
  js_i(o, "sky_anim",       cfg.sky_anim);
  js_i(o, "sky_speed",      cfg.sky_speed);
  js_i(o, "sky_guests",     cfg.sky_guests);
#endif
  js_i(o, "lang",           cfg.lang);
#if SCREEN_MIRROR
  js_i(o, "mirror",         cfg.mirror);
#endif
  {
    char hm[8];
    js_i(o, "night_on", cfg.night_on);
    snprintf(hm, sizeof(hm), "%02u:%02u", (unsigned)(cfg.night_start / 60), (unsigned)(cfg.night_start % 60));
    js_s(o, "night_start", hm);
    snprintf(hm, sizeof(hm), "%02u:%02u", (unsigned)(cfg.night_end / 60), (unsigned)(cfg.night_end % 60));
    js_s(o, "night_end", hm);
    js_i(o, "night_wake_min", cfg.night_wake_min);
  }
  /*  Three decimals: a humidity gain worth setting at all is something like 1.085,
   *  and two would quantise it to a visible step. */
  js_f(o, "bme_t_gain",     cfg.bme_t_gain, 3);
  js_f(o, "bme_t_off",      cfg.bme_t_off,  2);
  js_f(o, "bme_h_gain",     cfg.bme_h_gain, 3);
  js_f(o, "bme_h_off",      cfg.bme_h_off,  2);
  js_f(o, "bme_p_gain",     cfg.bme_p_gain, 3);
  js_f(o, "bme_p_off",      cfg.bme_p_off,  2);
  js_i(o, "co2_warn",       cfg.co2_warn);
  js_i(o, "co2_alarm",      cfg.co2_alarm);
  js_i(o, "altitude_m",     cfg.altitude_m);
  js_f(o, "scd_t_off",      cfg.scd_t_off,  1);
  js_s(o, "elbe_station",   cfg.elbe_station);
  js_f(o, "star_mag",       cfg.star_mag, 1);
  js_i(o, "sat_set",        cfg.sat_set);
  js_s(o, "sat_extra",      cfg.sat_extra);
  js_s(o, "tz",             cfg.tz);
  {
    char         hm[8];
    struct tm    lt;
    const time_t now = time(NULL);
    localtime_r(&now, &lt);
    snprintf(hm, sizeof(hm), "%02d:%02d", lt.tm_hour, lt.tm_min);
    js_s(o, "tz_clock",     hm);                /* what the display's clock shows */
  }
  for (const auto &p : PAGE_ARG) js_i(o, p.arg, page_on(p.page) ? 1 : 0);
  js_i(o, "nina_on",        cfg.nina_on);
  js_i(o, "nina_night",     cfg.nina_night);
  js_i(o, "fa_day",         cfg.fa_day);
  js_i(o, "radar_frames",   settings_frames());
  js_i(o, "radar_frames_max", settings_frames_max());
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
}

/*  "23:00" (what an <input type="time"> sends) or a plain number of minutes, into
 *  minutes after midnight. Anything unreadable is -1, and the caller keeps the
 *  value it had. */
static int hm_minutes(const String &v)
{
  const char *s = v.c_str();
  int h = 0, m = 0;
  if (sscanf(s, "%d:%d", &h, &m) == 2) {
    if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
  }
  if (*s >= '0' && *s <= '9') {
    long n = atol(s);
    return (n >= 0 && n < 24 * 60) ? (int)n : -1;
  }
  return -1;
}

/*  One field of the form; anything absent keeps its value. Whole numbers are held to
 *  what their type can take, so that 70000 arrives as "too much" and not wrapped round
 *  to some small number. What is sensible is settings_clamp()'s business. */
template <typename T> static void arg_int(const char *name, T *v)
{
  if (!web.hasArg(name)) return;
  const long n = web.arg(name).toInt();
  const long lo = std::numeric_limits<T>::min(), hi = std::numeric_limits<T>::max();
  *v = (T)(n < lo ? lo : n > hi ? hi : n);
}

static void arg_float(const char *name, float *v)
{
  if (web.hasArg(name)) *v = web.arg(name).toFloat();
}

static void arg_time(const char *name, uint16_t *v)
{
  const int m = web.hasArg(name) ? hm_minutes(web.arg(name)) : -1;
  if (m >= 0) *v = (uint16_t)m;
}

/*  Zero-filled past the end: settings_apply() compares whole structs. */
template <size_t N> static void arg_text(const char *name, char (&v)[N])
{
  if (!web.hasArg(name)) return;
  memset(v, 0, N);
  strlcpy(v, web.arg(name).c_str(), N);
}

/*  What has to happen now that the settings are no longer `was`: fetch again what they
 *  feed, draw again what they show, tell Home Assistant. Frame times, night mode and the
 *  like are read where they are used and need nothing. */
static void settings_follow(const settings_t &was)
{
  const bool lang  = cfg.lang != was.lang;
  const bool pages = cfg.pages_off != was.pages_off;
  const bool zone  = strcmp(cfg.tz, was.tz) != 0;
  /*  A page that has come back; net_task drops what belongs to one that has gone
   *  (pages_follow()). */
  const uint8_t back = (uint8_t)(was.pages_off & ~cfg.pages_off);

  if ((back & (1u << PAGE_RADAR)) || cfg.radar_m_per_px != was.radar_m_per_px ||
      cfg.radar_step_min != was.radar_step_min || cfg.radar_span_min != was.radar_span_min)
    force_radar = true;
  if ((back & (1u << PAGE_AIR)) || cfg.pollen_region != was.pollen_region ||
      cfg.pollen_part != was.pollen_part)
    force_pollen = true;
  if (back & (1u << PAGE_AIR))
    force_air = true;
  if ((back & (1u << PAGE_ELBE)) || strcmp(cfg.elbe_station, was.elbe_station) != 0)
    force_elbe = true;
  if (cfg.sat_set != was.sat_set || strcmp(cfg.sat_extra, was.sat_extra) != 0)
    force_tle = true;

  /*  The log says how far from UTC, not where that is (logring.h). */
  if (zone) {
    char         off[8];
    struct tm    lt;
    const time_t now = time(NULL);
    tz_apply(cfg.tz);
    localtime_r(&now, &lt);
    strftime(off, sizeof(off), "%z", &lt);
    Log.printf("cfg: another time zone, UTC%s now\n", off);
  }

  /*  Every page carries text, times of day, and the marker that counts the pages. */
  if (lang || pages || zone) for (int i = 0; i < PAGE_COUNT; i++) page_stale[i] = true;
  if (lang || zone) radar_rebake = true;
  /*  Nobody may be left on a page that is no longer in the row. */
  if (!page_on(page_current)) remote_page_req = PAGE_WEATHER;

  if (cfg.hourly_smooth != was.hourly_smooth) page_stale[PAGE_HOURLY] = true;
  if (cfg.sky_anim != was.sky_anim || !cfg.sky_guests != !was.sky_guests) page_stale[PAGE_WEATHER] = true;
  /*  The sensor is not read here for an instant redraw: ui_task polls the same I2C bus
   *  for touches, and it reads the sensor once a second anyway. The weather page shows
   *  that by itself, the climate page has to be told. */
  if (cfg.bme_t_gain != was.bme_t_gain || cfg.bme_t_off != was.bme_t_off ||
      cfg.bme_h_gain != was.bme_h_gain || cfg.bme_h_off != was.bme_h_off ||
      cfg.bme_p_gain != was.bme_p_gain || cfg.bme_p_off != was.bme_p_off ||
      cfg.co2_warn   != was.co2_warn   || cfg.co2_alarm != was.co2_alarm)
    page_stale[PAGE_CLIMATE] = true;

  /*  The entities' names, the pages it can call up and the values there are. */
  if (lang || pages || cfg.nina_on != was.nina_on) mqtt_rediscover();
}

/*  The reply to a change: whether there was one, whether something is fetched again, and
 *  what settings_clamp() had to correct. */
static void settings_reply(bool changed, const char *adjusted)
{
  String o;
  o.reserve(256);
  o = "{";
  js_b(o, "changed", changed);
  js_b(o, "refetching", (force_radar  && page_on(PAGE_RADAR)) || (force_elbe && page_on(PAGE_ELBE)) ||
                        (force_pollen && page_on(PAGE_AIR)));
  js_s(o, "adjusted", adjusted);
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
}

/*  Values arrive as ordinary form arguments, so the form can send a single field without
 *  having to round-trip the rest. settings_apply() clamps, stores and reports what it had
 *  to change; nothing is ever rejected outright. */
static void web_settings_post(void)
{
  if (!web_authorised()) return;

  const settings_t was = cfg;
  settings_t       s   = cfg;
  char             err[128];

  arg_int  ("pollen_region",  &s.pollen_region);
  arg_int  ("pollen_part",    &s.pollen_part);
  arg_float("radar_m_per_px", &s.radar_m_per_px);
  arg_int  ("radar_step_min", &s.radar_step_min);
  arg_int  ("radar_span_min", &s.radar_span_min);
  arg_int  ("radar_frame_ms", &s.radar_frame_ms);
  arg_int  ("radar_hold_ms",  &s.radar_hold_ms);
  arg_int  ("hourly_smooth",  &s.hourly_smooth);
#if PANEL_SKY
  arg_int  ("sky_anim",       &s.sky_anim);
  arg_int  ("sky_speed",      &s.sky_speed);
  arg_int  ("sky_guests",     &s.sky_guests);
#endif
  arg_int  ("lang",           &s.lang);
  arg_int  ("mirror",         &s.mirror);
  arg_int  ("night_on",       &s.night_on);
  arg_time ("night_start",    &s.night_start);
  arg_time ("night_end",      &s.night_end);
  arg_int  ("night_wake_min", &s.night_wake_min);
  arg_float("bme_t_gain",     &s.bme_t_gain);
  arg_float("bme_t_off",      &s.bme_t_off);
  arg_float("bme_h_gain",     &s.bme_h_gain);
  arg_float("bme_h_off",      &s.bme_h_off);
  arg_float("bme_p_gain",     &s.bme_p_gain);
  arg_float("bme_p_off",      &s.bme_p_off);
  arg_int  ("co2_warn",       &s.co2_warn);
  arg_int  ("co2_alarm",      &s.co2_alarm);
  arg_int  ("altitude_m",     &s.altitude_m);
  arg_float("scd_t_off",      &s.scd_t_off);
  arg_text ("elbe_station",    s.elbe_station);
  arg_float("star_mag",       &s.star_mag);
  arg_int  ("sat_set",        &s.sat_set);
  arg_text ("sat_extra",       s.sat_extra);
  arg_text ("tz",              s.tz);
  arg_int  ("nina_on",        &s.nina_on);
  arg_int  ("nina_night",     &s.nina_night);
  arg_int  ("fa_day",         &s.fa_day);
  for (const auto &p : PAGE_ARG) {
    if (!web.hasArg(p.arg)) continue;
    if (web.arg(p.arg).toInt()) s.pages_off &= (uint8_t)~(1u << p.page);
    else                        s.pages_off |= (uint8_t)(1u << p.page);
  }

  const bool changed = settings_apply(&s, err, sizeof(err));
  if (changed) settings_follow(was);
  settings_reply(changed, err);
}

/*--------------------------------------------------------------------------------------
 *  MQTT: the broker settings and how the connection is doing
 *
 *  A separate pair of routes rather than more fields on /api/settings, because this
 *  is the one place a secret is involved. The password goes in and never comes out:
 *  the reply says only whether one is stored, and a POST that leaves the field empty
 *  keeps the stored one - otherwise saving the form to change the interval would
 *  wipe it.
 *------------------------------------------------------------------------------------*/
static void web_mqtt_get(void)
{
  mqtt_cfg_t c;
  String     o;

  mqtt_cfg_get(&c);
  o.reserve(384);
  o = "{";
  js_i(o, "enabled",    c.enabled ? 1 : 0);
  js_s(o, "host",       c.host);
  js_i(o, "port",       c.port);
  js_s(o, "user",       c.user);
  js_b(o, "pass_set",   c.pass[0] != 0);
  js_s(o, "base",       c.base);
  js_i(o, "interval_s", c.interval_s);
#if SCREEN_MIRROR                            /* without it the page hides the field */
  js_i(o, "mirror",     cfg.mirror);
#endif
  js_b(o, "connected",  mqtt_connected());
  js_s(o, "status",     mqtt_status_text());
  js_i(o, "sent",       (long)mqtt_sent());
  js_i(o, "entities",   mqtt_entity_count());
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
}

static void web_mqtt_post(void)
{
  if (!web_authorised()) return;

  mqtt_cfg_t c;
  char       err[128];
  bool       keep_pass = true;

  /*  In the same form, but a setting of the display: it does not need MQTT. */
  settings_t s = cfg;
  arg_int("mirror", &s.mirror);
  const bool mirror = settings_apply(&s, err, sizeof(err));

  mqtt_cfg_get(&c);
  if (web.hasArg("enabled"))    c.enabled = web.arg("enabled").toInt() != 0;
  if (web.hasArg("host"))       strlcpy(c.host, web.arg("host").c_str(), sizeof(c.host));
  if (web.hasArg("user"))       strlcpy(c.user, web.arg("user").c_str(), sizeof(c.user));
  if (web.hasArg("base"))       strlcpy(c.base, web.arg("base").c_str(), sizeof(c.base));
  if (web.hasArg("port")) {
    long v = web.arg("port").toInt();
    c.port = (uint16_t)(v < 0 || v > 65535 ? 0 : v);     /* 0 becomes the default */
  }
  if (web.hasArg("interval_s")) {
    long v = web.arg("interval_s").toInt();
    c.interval_s = (uint16_t)(v < 0 ? 0 : v > 65535 ? 65535 : v);
  }
  if (web.hasArg("pass") && web.arg("pass").length() > 0) {
    strlcpy(c.pass, web.arg("pass").c_str(), sizeof(c.pass));
    keep_pass = false;
  }

  /*  A new password is tried at the broker first, in net_task, and stored only if
   *  the broker takes it; the page follows the job on /api/secrets. */
  if (!keep_pass) {
    uint32_t id = 0;
    bool     q  = keyjob_submit_mqtt(&c, web.arg("burn") == "1", err, sizeof(err), &id);
    sec_wipe(c.pass, sizeof(c.pass));
    web_send_job(q, id, err);
    return;
  }

  bool changed = mqtt_cfg_set(&c, keep_pass, err, sizeof(err));
  String o;
  o.reserve(192);
  o = "{";
  js_b(o, "changed", changed || mirror);
  js_s(o, "adjusted", err);
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
}

static void web_settings_reset(void)
{
  if (!web_authorised()) return;

  const settings_t was = cfg;
  settings_forget();
  settings_follow(was);
  settings_reply(true, "");
}

/*  Clears the climate history. POST only, so a crawler or a prefetch cannot wipe a
 *  year of samples by following a link.
 *
 *  Deliberately not combined with saving the correction factors, even though that is
 *  when it is wanted: the two are separate decisions, and a device that threw away
 *  its history every time somebody nudged an offset would be unusable. */
static void web_climate_clear(void)
{
  if (!web_authorised()) return;

  /*  Handed to ui_task, which owns the rings, and waited for - so that the
   *  /api/history the page asks for next already sees them empty. ui_task takes
   *  it on its next 1 Hz tick; three seconds covers a tick that lands behind a
   *  page slide. Past that the request is still pending and still gets done. */
  clim_clear_req = true;
  for (int i = 0; i < 300 && clim_clear_req; i++) delay(10);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json",
           clim_clear_req ? "{\"cleared\":false,\"pending\":true}"
                          : "{\"cleared\":true}");
}

/*----- POST /update: a new firmware image, or a new filesystem image -------------
 *  One upload for both things PlatformIO builds for the device:
 *
 *    firmware.bin   (pio run)          -> the application slot that is not running
 *    littlefs.bin   (pio run -t buildfs) -> the data partition: icons, symbols, fonts
 *
 *  posted from the status page as an ordinary multipart form. What it is is read
 *  from its first bytes, so there is one button and no way to send a file to the
 *  wrong place: an app image starts with the ESP image magic 0xE9, a LittleFS image
 *  with its superblock - "littlefs" at byte 8, then the version, block size and
 *  block count. Anything else is turned away before a byte is written. A zip is turned
 *  away too: the page unpacks it and sends what is in it (web/index.html, fwUnzip()).
 *
 *  WebServer calls two functions for an upload: web_update_upload() once per chunk as
 *  the body arrives, and web_update_done() once at the end to send the reply. So the
 *  first cannot answer the browser and the second cannot see the data; the handful
 *  of statics below is how they talk. The kind is decided on the first chunk, so
 *  Update.begin() waits for it rather than running at UPLOAD_FILE_START.
 *
 *  THE FIRMWARE
 *    * Update.end() verifies the image's own checksum and refuses to switch to an
 *      image that fails it, so a truncated or corrupted upload leaves the running
 *      firmware in place.
 *    * The image must be for THIS board (board_mark). The builds are all for the same
 *      chip and all of them are valid images, but with another board's the panel stays
 *      dark, and between the 7C and the others the display may not start at all. An
 *      image without the mark is refused as well: a version from before there was one, or
 *      something else altogether. "?force=1" lets either through, for going back to an old
 *      version and for a board that runs the wrong firmware already; the page asks
 *      first.
 *
 *  THE FILESYSTEM IMAGE
 *    * One image serves every board: it holds each panel size's asset set.
 *    * Its block size must be 4096 and its block count must fill the partition
 *      exactly - an image built for another partition table is refused. The page
 *      cuts the image's empty tail (0xFF) off before sending it, which roughly
 *      halves the upload; LittleFS erases a block before it uses one, so what the
 *      untouched rest of the partition still holds is never read.
 *    * The filesystem also holds the climate history, /climate.dat and the CO2 file,
 *      which the image does not. The rings in RAM still have it, so once the image
 *      is written the filesystem is mounted again and both files are written back
 *      from RAM (clim_save_all()). The aircraft page's map, /flmap.bin, is held in
 *      PSRAM meanwhile and written back too (flights_map_hold()), and so are the
 *      user's own guests of the sky, /plugins (guest_store_hold()); the satellite
 *      elements are simply fetched again.
 *    * There is no checksum to verify. Instead the new filesystem must mount and
 *      contain the weather symbols. If it does not, or the upload breaks off
 *      half-way, the partition is formatted so that at least the history can be
 *      written back, and the display carries on with line icons and no symbols
 *      until a good image is uploaded - this page is in the firmware, not on the
 *      filesystem, so it is always there to do that.
 *    * Nothing may have a file open while the filesystem is unmounted and
 *      rewritten. ota_active stops ui_task and net_task at their next pass; the
 *      write starts only once both report themselves parked (app.h).
 *
 *  WHILE IT RUNS ota_active is set, which stops ui_task drawing and net_task
 *  fetching; see app.h. Either image is megabytes of flash writes; on an RGB panel
 *  whose code runs from flash the picture may tear meanwhile. It lasts some tens of
 *  seconds and ends in a restart.
 *----------------------------------------------------------------------------------*/
#define FS_PART_LABEL  "spiffs"             /* partitions_custom.csv; LittleFS mounts it */
#define FS_CHECK_FILE  "/weather/symb01.bin" /* in every image: the 480 x 320 set, in
                                               LVGL's format (tools/bmp_to_lvgl.py)  */

static bool   ota_seen    = false;   /* an upload arrived with this request      */
static bool   ota_ok      = false;   /* ... and was written and verified         */
static bool   ota_fs_down = false;   /* LittleFS is unmounted for the write      */
static size_t ota_bytes   = 0;
static char   ota_err[96] = "";      /* why not, in the page's language          */

static void ota_note(const char *why)
{
  if (!ota_err[0]) strlcpy(ota_err, why, sizeof(ota_err));
}

/*  What was in PSRAM while the filesystem was written: the map and the user's own guests go back into
 *  it. Without a filesystem they cannot, but their memory is free again. */
static void ota_fs_put_back(void)
{
  flights_map_put_back();
#if PANEL_SKY
  guest_store_put_back();
#endif
}

/*  After a filesystem upload that did not complete: whatever is in the partition
 *  now, get a mounted filesystem back and the history into it. */
static void ota_fs_recover(void)
{
  if (!ota_fs_down) return;
  ota_fs_down = false;
  if (LittleFS.begin(false)) {
    Log.println("ota: the filesystem still mounts");
  }
  else {
    Log.println("ota: the filesystem does not mount any more - formatting it");
    if (!LittleFS.begin(true)) {
      Log.println("ota: format failed, the filesystem stays unavailable");
      ota_fs_put_back();
      return;
    }
  }
  clim_save_all();
  ota_fs_put_back();
}

static void ota_fail(const char *why)
{
  ota_note(why);
  Log.printf("ota: FAILED after %u bytes - %s\n", (unsigned)ota_bytes, ota_err);
  Update.abort();
  ota_fs_recover();
  ota_kind   = OTA_NONE;
  ota_active = false;                /* the UI and the fetches resume */
}

static uint32_t le32(const uint8_t *p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/*  Whether the firmware image that starts with `b` may be written; if not, ota_err says
 *  why. */
static bool ota_board_ok(const uint8_t *b, size_t n)
{
  board_mark_t m = {};
  if (n >= BOARD_MARK_AT + sizeof(m)) memcpy(&m, b + BOARD_MARK_AT, sizeof(m));
  m.board[sizeof(m.board) - 1] = '\0';

  const bool known = !memcmp(m.tag, board_mark.tag, sizeof(m.tag));
  if (known && !strcmp(m.board, board_mark.board)) return true;
  if (web.arg("force").toInt()) {
    Log.printf("ota: image for \"%s\" on a %s, forced\n", known ? m.board : "?", board_mark.board);
    return true;
  }
  if (known) snprintf(ota_err, sizeof(ota_err), L("Firmware für %s, dieses Display ist %s",
                                                  "firmware for %s, this display is %s"),
                      m.board, board_mark.board);
  else ota_note(L("Firmware ohne Angabe, für welches Board sie ist",
                  "firmware does not say which board it is for"));
  return false;
}

/*  The first chunk decides. Returns false with ota_err set if it is neither image,
 *  a firmware for another board, or a filesystem image that does not fit this
 *  partition. */
static bool ota_detect(const uint8_t *b, size_t n)
{
  if (n >= 1 && b[0] == 0xE9) {
    ota_kind = OTA_APP;
    return ota_board_ok(b, n);
  }
  if (n >= 32 && memcmp(b + 8, "littlefs", 8) == 0) {
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                        ESP_PARTITION_SUBTYPE_ANY, FS_PART_LABEL);
    uint32_t bs = le32(b + 24), bc = le32(b + 28);
    if (!p) {
      ota_note(L("keine Datenpartition gefunden", "no data partition found"));
      return false;
    }
    if (bs != 4096 || (uint64_t)bs * bc != p->size) {
      Log.printf("ota: LittleFS image of %lu x %lu bytes, the partition is %lu\n",
                 (unsigned long)bc, (unsigned long)bs, (unsigned long)p->size);
      ota_note(L("Dateisystem-Abbild passt nicht zur Partition",
                 "filesystem image does not match the partition"));
      return false;
    }
    ota_kind = OTA_FS;
    return true;
  }
  ota_note(L("weder Firmware noch Dateisystem (firmware.bin oder littlefs.bin erwartet)",
             "neither firmware nor filesystem (firmware.bin or littlefs.bin expected)"));
  return false;
}

/*  Stops the display and the fetches; for a filesystem image also waits until both
 *  tasks are parked and unmounts it. Then opens the right target. */
static bool ota_start(void)
{
  ota_active = true;
  if (ota_kind == OTA_FS) {
    /*  ui_task parks within a tenth of a second; net_task at the end of the
     *  fetch it is in, which the radar cuts short for this (radar.cpp) - the
     *  others take seconds. Two minutes is the very worst case. */
    for (int i = 0; i < 1200 && !(ui_parked && net_parked); i++) delay(100);
    if (!(ui_parked && net_parked)) {
      ota_note(L("Display beschäftigt, bitte erneut versuchen", "display busy, please try again"));
      return false;
    }
    flights_map_hold();              /* the image has none; see flights.h */
#if PANEL_SKY
    guest_store_hold();              /* nor the user's own guests         */
#endif
    LittleFS.end();
    ota_fs_down = true;
    Log.println("ota: filesystem unmounted for the new image");
    return Update.begin(UPDATE_SIZE_UNKNOWN, U_SPIFFS, -1, LOW, FS_PART_LABEL);
  }
  delay(300);                        /* lets ui_task put its notice up first */
  return Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH);
}

/*  The filesystem image is written: mount it, check it, put the history back. */
static bool ota_fs_finish(void)
{
  ota_fs_down = false;
  if (!LittleFS.begin(false)) {
    ota_fs_down = true;              /* ota_fail() formats and writes the history */
    ota_note(L("neues Dateisystem lässt sich nicht einbinden", "new filesystem does not mount"));
    return false;
  }
  if (!LittleFS.exists(FS_CHECK_FILE)) {
    Log.printf("ota: the new filesystem has no %s\n", FS_CHECK_FILE);
    clim_save_all();                 /* it mounts, so the history can go back at least */
    ota_fs_put_back();
    ota_note(L("im neuen Dateisystem fehlen die Wettersymbole",
               "the new filesystem lacks the weather symbols"));
    return false;
  }
  if (!clim_save_all()) {
    Log.println("ota: the climate history could not be written back");
  }
  ota_fs_put_back();
  return true;
}

static void web_update_upload(void)
{
  HTTPUpload &up = web.upload();

  switch (up.status) {
    case UPLOAD_FILE_START:
      ota_seen    = true;
      ota_ok      = false;
      ota_bytes   = 0;
      ota_err[0]  = '\0';
      ota_kind    = OTA_NONE;

      /*  Checked here, before anything is written, and without sending the
       *  challenge: the reply belongs to web_update_done(), which sends it. */
      if (foreign_page() || (sec_webpw_isset() && !basic_ok())) {
        strlcpy(ota_err, L("nicht angemeldet", "not logged in"), sizeof(ota_err));
        break;
      }
      Log.printf("ota: upload of \"%s\" started\n", up.filename.c_str());
      break;

    case UPLOAD_FILE_WRITE:
      if (ota_err[0]) break;         /* already refused or failed: drain the rest */

      if (ota_bytes == 0) {
        if (!ota_detect(up.buf, up.currentSize)) {
          Log.printf("ota: refused - %s\n", ota_err);
          break;                     /* nothing started, nothing to undo */
        }
        Log.printf("ota: %s image\n", ota_kind == OTA_FS ? "filesystem" : "firmware");
        if (!ota_start()) {
          ota_fail(Update.errorString());
          break;
        }
      }
      if (Update.write(up.buf, up.currentSize) != up.currentSize) {
        ota_fail(Update.errorString());
        break;
      }
      ota_bytes += up.currentSize;
      break;

    case UPLOAD_FILE_END:
      if (ota_err[0]) break;
      if (ota_bytes == 0) {
        ota_note(L("leere Datei", "empty file"));
        break;
      }

      if (!Update.end(true)) {
        ota_fail(Update.errorString());
        break;
      }
      if (ota_kind == OTA_FS && !ota_fs_finish()) {
        ota_fail(ota_err);
        break;
      }
      ota_ok = true;
      Log.printf("ota: %u bytes of %s written and verified, restarting\n",
                 (unsigned)ota_bytes, ota_kind == OTA_FS ? "filesystem" : "firmware");
      break;

    case UPLOAD_FILE_ABORTED:
      if (ota_bytes) ota_fail(L("Upload abgebrochen", "upload aborted"));
      else           ota_note(L("Upload abgebrochen", "upload aborted"));
      break;

    default:
      break;
  }
}

static void web_update_done(void)
{
  /*  If the upload was refused for want of a password, this is what makes the
   *  browser ask for it; it then sends the whole request again. */
  if (!web_authorised()) {
    ota_seen = false;
    return;
  }

  if (!ota_seen) {
    ota_bytes = 0;
    strlcpy(ota_err, L("keine Datei empfangen", "no file received"), sizeof(ota_err));
  }

  String o;
  o.reserve(224);
  o = "{";
  js_b(o, "ok",    ota_seen && ota_ok);
  js_s(o, "kind",  ota_kind == OTA_FS ? "fs" : ota_kind == OTA_APP ? "app" : "");
  js_i(o, "bytes", (long)ota_bytes);
  js_s(o, "error", ota_err);
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send((ota_seen && ota_ok) ? 200 : 400, "application/json", o);

  if (ota_seen && ota_ok)
    web_restart_in(1500, ota_kind == OTA_FS ? "upload of a filesystem" : "upload of a firmware");
  else {
    ota_kind   = OTA_NONE;
    ota_active = false;
  }
  ota_seen = false;
}

#if PANEL_SKY
/*----- /api/guests: the guests of the sky (guest_store.h) -----------------------------
 *  GET  /api/guests             all of them, and why each does or does not come now
 *  GET  /api/guests/file?id=    the file of one
 *  POST /api/guests             one file, checked and kept: no image, no restart
 *  POST /api/guests/act         do = on, off, del or show, id = the guest
 *
 *  The page sends several files, or those in a zip, one after the other. */
static void web_not_found(void);

static char  *guest_buf = NULL;      /* GUEST_BYTES + 1, only while a file comes in */
static size_t guest_len = 0;         /* bytes that came, more than fit are counted  */

static void web_guests(void)
{
  String       o;
  int          unread, own;
  uint32_t     bytes;
  bool         shipped;
  guest_info_t g;
  static const char *const FROM[] = { "firmware", "image", "own" };

  guest_store_sum(&unread, &own, &bytes, &shipped);
  o.reserve(WEBUI_CHUNK + 768);
  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "application/json", "");

  o = "{";
  js_i(o, "unread",  unread);
  js_i(o, "own",     own);
  js_i(o, "own_max", GUESTS_OWN);
  js_i(o, "kb",      (long)((bytes + 1023) / 1024));
  js_i(o, "kb_max",  GUESTS_OWN_KB);
  js_b(o, "shipped", shipped);
  js_i(o, "bytes_max", GUEST_BYTES);
  js_key(o, "list"); o += '[';
  for (int i = 0; guest_info(i, &g); i++) {
    o += '{';
    js_s(o, "id",    g.id);
    js_s(o, "name",  g.name);
    js_s(o, "from",  FROM[g.from]);
    js_b(o, "on",    g.on);
    js_b(o, "hides", g.hides);
    js_i(o, "bytes", g.bytes);
    js_s(o, "error", g.error);
    js_s(o, "when",  g.when);
    js_end(o, '}');
    web_flush(o, false);
  }
  js_end(o, ']');
  js_end(o, '}');
  js_finish(o);
  web_flush(o, true);
  web.sendContent("");
}

static void web_guest_file(void)
{
  char     path[48];
  fs::File f;
  if (guest_path(web.arg("id").c_str(), path, sizeof(path))) f = LittleFS.open(path, "r");
  if (!f) { web_not_found(); return; }
  char name[72];
  snprintf(name, sizeof(name), "attachment; filename=\"%s\"", strrchr(path, '/') + 1);
  web.sendHeader("Cache-Control", "no-store");
  web.sendHeader("Content-Disposition", name);
  web.streamFile(f, "application/json");
  f.close();
}

static void guest_reply(bool ok, const char *id, const char *why)
{
  String o;
  o.reserve(320);
  o = "{";
  js_b(o, "ok",    ok);
  js_s(o, "id",    id);
  js_s(o, "error", why);
  js_end(o, '}');
  js_finish(o);
  web.sendHeader("Cache-Control", "no-store");
  web.send(ok ? 200 : 400, "application/json", o);
}

static void guest_buf_free(void)
{
  heap_caps_free(guest_buf);
  guest_buf = NULL;
  guest_len = 0;
}

static void web_guest_upload(void)
{
  HTTPUpload &up = web.upload();
  if (up.status == UPLOAD_FILE_START) {
    guest_buf_free();
    guest_buf = (char *)heap_caps_malloc(GUEST_BYTES + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  else if (up.status == UPLOAD_FILE_WRITE) {
    if (guest_buf && guest_len + up.currentSize <= GUEST_BYTES) memcpy(guest_buf + guest_len, up.buf, up.currentSize);
    guest_len += up.currentSize;
  }
  else if (up.status == UPLOAD_FILE_ABORTED) guest_buf_free();
}

static void web_guest_post(void)
{
  if (web_authorised()) {
    char id[GUEST_ID] = "", why[200] = "";
    bool ok = false;
    if (!guest_buf)                   strlcpy(why, L("keine Datei empfangen", "no file received"), sizeof(why));
    else if (guest_len > GUEST_BYTES) snprintf(why, sizeof(why), L("Datei zu groß: %u Byte, erlaubt sind %d", "file too large: %u bytes, at most %d"), (unsigned)guest_len, GUEST_BYTES);
    else {
      guest_buf[guest_len] = '\0';
      ok = guest_add(guest_buf, guest_len, id, why, sizeof(why));
    }
    guest_reply(ok, id, why);
  }
  guest_buf_free();
}

static void web_guest_act(void)
{
  if (!web_authorised()) return;
  const String id = web.arg("id");
  char         why[200];
  const bool   ok = guest_do(web.arg("do").c_str(), id.c_str(), why, sizeof(why));
  guest_reply(ok, id.c_str(), why);
}
#endif /* PANEL_SKY */

/*----- POST /api/restart, /api/location/forget, /api/wifi/forget --------------------
 *  All three end in a restart, and the last two only take effect through one: the
 *  position is measured in setup(), and the setup portal is raised from there when
 *  no credentials are stored. Each answers first and restarts a moment later, from
 *  web_loop(), so the page gets its reply. */
static void web_restart(void)
{
  if (!web_authorised()) return;

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", "{\"restarting\":true}");
  web_restart_in(800, "status page");
}

/*  The stored position is otherwise kept until the WiFi network changes or it is
 *  LOC_REFRESH_DAYS old. This is for the display that has moved to another room on
 *  the same network, or whose first fix was simply wrong. */
static void web_location_forget(void)
{
  if (!web_authorised()) return;

  loc_cache_forget();
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", "{\"forgotten\":true,\"restarting\":true}");
  web_restart_in(800, "position forgotten");
}

/*  After this the display comes back as the setup access point and waits there
 *  until somebody gives it a network, so the page that asked for it cannot follow.
 *  It says so before it asks. */
static void web_wifi_forget(void)
{
  if (!web_authorised()) return;

  wifi_forget_credentials();
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", "{\"forgotten\":true,\"restarting\":true}");
  web_restart_in(800, "WiFi network forgotten");
}

/*----- GET /api/wifi, POST /api/wifi ------------------------------------------------
 *  The network the display joins, changeable without the setup portal.
 *
 *  GET answers with what is stored and what the radio sees right now. The list of
 *  networks comes from a scan that runs in the background: the first request (or
 *  one with ?scan=1) starts it and answers "scanning", and the page asks again a
 *  few seconds later. A blocking scan would hold this task - and the radar
 *  download and MQTT with it - for two to four seconds.
 *
 *  POST stores the new network and restarts into it. The ESP32 cannot try a second
 *  network while it is joined to the first, so whether it works shows only after
 *  the restart; if it does not, the display goes back to the network it came from and
 *  `note` says why (wifi_store_credentials()). The password, as everywhere on this page,
 *  goes in and never out. */
#define WIFI_LIST_MS  60000UL          /* how long a list is good for */

static bool     wifi_scanning = false;
static uint32_t wifi_list_ms  = 0;     /* when the list there is was finished; 0 = none */

/*  From web_loop() too, so that the list does not keep its memory once the page is
 *  closed. */
static void wifi_list_poll(void)
{
  if (wifi_scanning && WiFi.scanComplete() != WIFI_SCAN_RUNNING) {
    wifi_scanning = false;
    wifi_list_ms  = stamp_ms();
  }
  if (wifi_list_ms && millis() - wifi_list_ms > WIFI_LIST_MS) {
    wifi_list_ms = 0;
    WiFi.scanDelete();
  }
}

static void web_wifi_get(void)
{
  String o;

  wifi_list_poll();
  if (!wifi_scanning && (!wifi_list_ms || web.hasArg("scan"))) {
    wifi_list_ms  = 0;
    wifi_scanning = true;
    WiFi.scanNetworks(true /* async */, false /* no hidden */);
  }
  const int n = wifi_scanning ? 0 : WiFi.scanComplete();        /* < 0: the scan failed */

  o.reserve(1024);
  o = "{";
  js_s(o, "ssid",     wifi_stored_ssid().c_str());
  js_b(o, "pass_set", wifi_stored_pass_set());
  js_s(o, "note",     wifi_last_note());
  js_s(o, "current",  WiFi.SSID().c_str());
  js_i(o, "rssi",     WiFi.RSSI());
  js_s(o, "ip",       WiFi.localIP().toString().c_str());
  js_s(o, "host",     PANEL_HOSTNAME ".local");
  js_b(o, "scanning", wifi_scanning);
  js_key(o, "networks");
  o += '[';
  if (n > 0) {
    /*  Each name once, at its strongest: a mesh or a repeater shows the same
     *  SSID several times. The driver returns them strongest first. */
    for (int i = 0, shown = 0; i < n && shown < WIFI_LIST_MAX; i++) {
      String s = WiFi.SSID(i);
      if (!s.length()) continue;
      bool dup = false;
      for (int k = 0; k < i && !dup; k++) dup = (WiFi.SSID(k) == s);
      if (dup) continue;
      o += '{';
      js_s(o, "ssid", s.c_str());
      js_i(o, "rssi", WiFi.RSSI(i));
      js_b(o, "open", WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
      js_end(o, '}');
      shown++;
    }
  }
  js_end(o, ']');
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
}

static void web_wifi_post(void)
{
  if (!web_authorised()) return;

  char   err[96] = "";
  String ssid = web.hasArg("ssid") ? web.arg("ssid") : String("");
  String pass = web.hasArg("pass") ? web.arg("pass") : String("");
  ssid.trim();

  /*  The password is kept encrypted, so a new one needs the eFuse key - written
   *  here only when the page has asked and been told yes (burn=1). */
  bool ok = true;
  if (pass.length() && !sec_ready()) {
    if (web.arg("burn") == "1") ok = sec_provision(err, sizeof(err));
    else {
      strlcpy(err, L("Sicherer Speicher noch nicht eingerichtet",
                     "Secure storage not set up yet"), sizeof(err));
      ok = false;
    }
  }
  if (ok) ok = wifi_store_credentials(ssid.c_str(), pass.c_str(), err, sizeof(err));
  for (size_t i = 0; i < pass.length(); i++) pass[i] = 0;

  String o;
  o.reserve(160);
  o = "{";
  js_b(o, "saved", ok);
  js_s(o, "error", err);
  js_b(o, "restarting", ok);
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
  if (ok) {
    Log.println("web: another WiFi network set, restarting into it");
    web_restart_in(1500, "new WiFi network");
  }
}

/*----- keys and passwords ------------------------------------------------------------
 *  GET says what is stored - as "set or not" and the last four characters of a key,
 *  never the key - and how the last check went. POST queues new values for
 *  key_check; an absent field is left alone, google_clear / aero_clear / webpw_clear
 *  remove. burn=1 only after the page's confirmation: it allows the eFuse key to be
 *  written, which happens only if every test of the job has passed. */
static void web_secrets_get(void)
{
  char     h[24], msg[320];
  uint32_t id;
  uint8_t  st;
  static const char *const names[] = { "idle", "queued", "checking", "ok", "error" };
  String   o;

  keyjob_status(&id, &st, msg, sizeof(msg));
  o.reserve(640);
  o = "{";
  js_b(o, "ready",   sec_ready());
  js_i(o, "block",   sec_block());
  js_i(o, "free",    sec_free_blocks());
  js_b(o, "virtual", sec_virtual());
  sec_hint(SEC_OW, h, sizeof(h));     js_s(o, "ow", h);
  sec_hint(SEC_GOOGLE, h, sizeof(h)); js_s(o, "google", h);
  sec_hint(SEC_AERO, h, sizeof(h));   js_s(o, "aero", h);
  js_b(o, "webpw",   sec_webpw_isset());
  js_b(o, "ow_missing", ow_key_missing);
  js_key(o, "job");
  o += '{';
  js_i(o, "id",    (long)id);
  js_s(o, "state", names[st < 5 ? st : 0]);
  js_s(o, "msg",   msg);
  js_end(o, '}');
  js_end(o, '}');
  js_finish(o);

  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", o);
}

static void web_secrets_post(void)
{
  if (!web_authorised()) return;

  char     err[160] = "";
  uint32_t id = 0;
  String   ow, google, aero, webpw;
  const char *pow = nullptr, *pgoogle = nullptr, *paero = nullptr, *pweb = nullptr;

  if (web.hasArg("ow") && web.arg("ow").length()) {
    ow = web.arg("ow"); ow.trim(); pow = ow.c_str();
  }
  if (web.arg("google_clear") == "1") pgoogle = "";
  else if (web.hasArg("google") && web.arg("google").length()) {
    google = web.arg("google"); google.trim(); pgoogle = google.c_str();
  }
  if (web.arg("aero_clear") == "1") paero = "";
  else if (web.hasArg("aero") && web.arg("aero").length()) {
    aero = web.arg("aero"); aero.trim(); paero = aero.c_str();
  }
  if (web.arg("webpw_clear") == "1") pweb = "";
  else if (web.hasArg("webpw") && web.arg("webpw").length()) {
    webpw = web.arg("webpw"); pweb = webpw.c_str();
  }

  bool q = keyjob_submit_keys(pow, pgoogle, paero, pweb, web.arg("burn") == "1",
                              err, sizeof(err), &id);
  for (size_t i = 0; i < ow.length(); i++)     ow[i] = 0;
  for (size_t i = 0; i < google.length(); i++) google[i] = 0;
  for (size_t i = 0; i < aero.length(); i++)   aero[i] = 0;
  for (size_t i = 0; i < webpw.length(); i++)  webpw[i] = 0;

  web_send_job(q, id, err);
}

/*----- the rest ---------------------------------------------------------------------*/

/*  The page is stored gzip-compressed (web/index.html, packed by
 *  tools/gzip_webui.py) and sent as it is; the browser unpacks it. send_P streams it
 *  straight out of flash; web.send() would copy it into a String first.
 *
 *  "no-cache" does not mean "do not cache": the browser keeps the page but asks
 *  each time whether it is still current, quoting the ETag it got. The answer is
 *  then a bodyless 304 instead of the page, which only changes with the firmware.
 *  The WebServer collects If-None-Match by default (next to Authorization). */
static void web_root(void)
{
  web.sendHeader("Cache-Control", "no-cache");
  web.sendHeader("ETag", WEBUI_PAGE_ETAG);
  if (web.header("If-None-Match") == WEBUI_PAGE_ETAG) {
    web.send(304);
    return;
  }
  web.sendHeader("Content-Encoding", "gzip");
  web.send_P(200, "text/html; charset=utf-8", (PGM_P)WEBUI_PAGE_GZ, WEBUI_PAGE_GZ_LEN);
}

/*  The raw ring file, so a year of readings can be pulled off and plotted
 *  elsewhere. Format: the 32-byte header, then clim_sample_t records — see
 *  climate_log.cpp, which is where the layout is documented. */
static void web_climate_file(void)
{
  fs::File f = LittleFS.open(CLIM_FILE, "r");

  if (!f) {
    web.send(404, "text/plain", "no history file yet\n");
    return;
  }
  web.sendHeader("Content-Disposition", "attachment; filename=\"climate.dat\"");
  web.streamFile(f, "application/octet-stream");
  f.close();
}

static void web_not_found(void)
{
  web.send(404, "text/plain", "not found\n");
}

void web_begin(void)
{
  web.on("/",               HTTP_GET,  web_root);
  web.on("/api/status",     HTTP_GET,  web_api_status);
  web.on("/api/warnings",   HTTP_GET,  web_api_warnings);
  web.on("/api/history",    HTTP_GET,  web_api_history);
  web.on("/api/radar.bmp",  HTTP_GET,  web_radar_bmp);
  web.on("/api/log",        HTTP_GET,  web_log);
  web.on("/api/settings",   HTTP_GET,  web_settings_get);
  web.on("/api/mqtt",       HTTP_GET,  web_mqtt_get);
  web.on("/api/wifi",       HTTP_GET,  web_wifi_get);
  web.on("/api/secrets",    HTTP_GET,  web_secrets_get);
  web.on("/metrics",        HTTP_GET,  web_metrics);
  web.on("/climate.dat",    HTTP_GET,  web_climate_file);
  web.on("/api/screen.bmp", HTTP_GET,  web_screen_bmp);
#ifdef LVGL_TEST
  web.on("/api/lvtest",     HTTP_GET,  web_lvtest);
#endif

  web.on("/api/settings",        HTTP_POST, web_settings_post);
  web.on("/api/mqtt",            HTTP_POST, web_mqtt_post);
  web.on("/api/settings/reset",  HTTP_POST, web_settings_reset);
  web.on("/api/climate/clear",   HTTP_POST, web_climate_clear);
  web.on("/api/restart",         HTTP_POST, web_restart);
  web.on("/api/location/forget", HTTP_POST, web_location_forget);
  web.on("/api/wifi/forget",     HTTP_POST, web_wifi_forget);
  web.on("/api/wifi",            HTTP_POST, web_wifi_post);
  web.on("/api/secrets",         HTTP_POST, web_secrets_post);
  /*  Two handlers: the second is called per chunk of the body, the first at the end. */
  web.on("/update",              HTTP_POST, web_update_done, web_update_upload);
#if PANEL_SKY
  guest_store_begin();
  web.on("/api/guests",          HTTP_GET,  web_guests);
  web.on("/api/guests/file",     HTTP_GET,  web_guest_file);
  web.on("/api/guests",          HTTP_POST, web_guest_post, web_guest_upload);
  web.on("/api/guests/act",      HTTP_POST, web_guest_act);
#endif

#if SCREEN_MIRROR
  mirror_begin(web, web_authorised);
#endif

  web.onNotFound(web_not_found);
  static const char *keep[] = { "Origin" };        /* Authorization is always kept */
  web.collectHeaders(keep, 1);
  web.begin_queued();

  /*  A name instead of an address that DHCP is free to change. One per panel type -
   *  PANEL_HOSTNAME, in panel_geom.h - so two displays on one network do not claim
   *  the same one. Not having it costs nothing but the name, so a failure is logged
   *  and otherwise ignored. */
  if (MDNS.begin(PANEL_HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
    Log.println("mdns: announced as " PANEL_HOSTNAME ".local");
  }
  else {
    Log.println("mdns: could not start - the display is reachable by address only");
  }

  Log.printf("web: changes %s\n",
             sec_webpw_isset() ? "ask for the web password (user admin)"
                               : "are open to the LAN (no web password set)");
}

void web_loop(void)
{
  web.handleClient();
  wifi_list_poll();
#if SCREEN_MIRROR
  mirror_poll();
#endif
#if PANEL_SKY
  guest_store_poll();
#endif

  if (restart_at && (int32_t)(millis() - restart_at) >= 0) {
    Log.printf("web: restarting on request (%s)\n", restart_why);
    /*  What the 24 h view has gained in this hour. ui_task owns the climate log; after an
     *  upload it is parked, and then this is the one that may write. */
    if (ui_parked) clim_save_fine();
    else {
      clim_save_req = true;
      for (int i = 0; i < 300 && clim_save_req; i++) delay(10);
    }
    delay(100);
    restart_now(restart_why);
  }
}

/*======================================================================================
 *  mqtt — see include/mqtt.h for what this is and why it runs where it does
 *
 *  PubSubClient rather than the ESP-IDF client: it is synchronous, so every byte of
 *  MQTT traffic is sent and received inside net_task, on the core and at the moments
 *  net_task chooses. The IDF client would bring a task of its own.
 *
 *  Three parts, in this order: the configuration and its storage, the messages
 *  (pure functions, tested on the host), and the connection that sends them.
 *====================================================================================*/
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include "secret_store.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <time.h>
#include <math.h>
#include <string.h>
#include <ctype.h>

#include "app.h"
#include "mqtt.h"
#include "settings.h"
#include "logring.h"
#include "i18n.h"
#include "airquality.h"
#include "elbe.h"
#include "aurora.h"
#include "nina.h"

#define MQTT_NVS_NS          "mqtt"
#define MQTT_DISCOVERY       "homeassistant"   /* Home Assistant's default prefix   */
/*  How long the session may be silent. The client looks at it only when it is polled, so a
 *  fetch can begin just before a ping is due and the silence is this time plus that fetch;
 *  the broker gives up after one and a half times this time. So a fetch may take half of
 *  it, and a radar frame has taken 52 s. The price: Home Assistant shows a display without
 *  power as unavailable after 3 minutes. */
#define MQTT_KEEPALIVE_S     120
#define MQTT_SOCKET_S        4        /* how long an unreachable broker may block    */
#define MQTT_RETRY_MS        30000UL  /* between two connection attempts             */
#define MQTT_DISCOVERY_BURST 6        /* entity announcements per pass of net_task   */

/*======================================================================================
 *  Configuration
 *====================================================================================*/

/*  `conf` is the configuration in force and is what every reader copies; cfg_gen
 *  counts its changes so that net_task notices one without comparing strings. */
static mqtt_cfg_t        conf;
static volatile uint32_t cfg_gen = 0;
static SemaphoreHandle_t cfg_mux = NULL;

/*  Identifies this display to Home Assistant and to the broker. Derived from the
 *  chip's MAC address, so it survives a re-flash and differs between two displays
 *  of the same size. */
static char dev_uid[16] = "wd_000000";

static void cfg_defaults(mqtt_cfg_t *c)
{
  memset(c, 0, sizeof(*c));
  c->enabled    = false;
  c->port       = 1883;
  c->interval_s = 60;
  strlcpy(c->base, PANEL_HOSTNAME, sizeof(c->base));
}

static void note(char *err, size_t errlen, const char *msg)
{
  if (!err || !errlen) return;
  if (err[0]) strlcat(err, ", ", errlen);
  strlcat(err, msg, errlen);
}

/*  Keeps the characters of `s` for which `ok` holds, in place. Returns whether any
 *  were dropped. */
static bool keep_chars(char *s, bool (*ok)(char))
{
  char *w = s;
  bool  dropped = false;
  for (const char *r = s; *r; r++) {
    if (ok(*r)) *w++ = *r;
    else dropped = true;
  }
  *w = 0;
  return dropped;
}

static bool host_char(char c)
{
  return isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_';
}

/*  A topic level may not contain the wildcards, and anything outside printable
 *  ASCII in a topic is asking for trouble with one client or another. */
static bool base_char(char c)
{
  return c > 0x20 && c < 0x7F && c != '#' && c != '+' && c != '"' && c != '\\';
}

static void cfg_clean(mqtt_cfg_t *c, char *err, size_t errlen)
{
  /*  Someone will paste "mqtt://192.168.178.20:1883". */
  char *h = c->host;
  if (!strncmp(h, "mqtt://", 7)) memmove(h, h + 7, strlen(h + 7) + 1);
  char *colon = strchr(h, ':');
  if (colon) {
    int p = atoi(colon + 1);
    if (p > 0 && p < 65536) c->port = (uint16_t)p;
    *colon = 0;
  }
  if (keep_chars(h, host_char)) note(err, errlen, L("Broker-Adresse bereinigt", "broker address cleaned up"));

  if (c->port == 0) c->port = 1883;

  if (keep_chars(c->base, base_char)) note(err, errlen, L("Topic bereinigt", "topic cleaned up"));
  while (c->base[0] == '/') memmove(c->base, c->base + 1, strlen(c->base));
  size_t n = strlen(c->base);
  while (n && c->base[n - 1] == '/') c->base[--n] = 0;
  if (!c->base[0]) strlcpy(c->base, PANEL_HOSTNAME, sizeof(c->base));

  if (c->interval_s < MQTT_INTERVAL_MIN_S) {
    c->interval_s = MQTT_INTERVAL_MIN_S;
    note(err, errlen, L("Intervall auf 10 s angehoben", "interval raised to 10 s"));
  }
  if (c->interval_s > MQTT_INTERVAL_MAX_S) {
    c->interval_s = MQTT_INTERVAL_MAX_S;
    note(err, errlen, L("Intervall auf 3600 s begrenzt", "interval limited to 3600 s"));
  }
}

void mqtt_begin(void)
{
  Preferences p;
  mqtt_cfg_t  c;

  if (!cfg_mux) cfg_mux = xSemaphoreCreateMutex();

  uint64_t mac = ESP.getEfuseMac();
  snprintf(dev_uid, sizeof(dev_uid), "wd_%06lx", (unsigned long)((mac >> 24) & 0xFFFFFFUL));

  cfg_defaults(&c);
  if (p.begin(MQTT_NVS_NS, true)) {
    c.enabled    = p.getBool("en", c.enabled);
    c.port       = p.getUShort("port", c.port);
    c.interval_s = p.getUShort("intv", c.interval_s);
    strlcpy(c.host, p.getString("host", c.host).c_str(), sizeof(c.host));
    strlcpy(c.user, p.getString("user", c.user).c_str(), sizeof(c.user));
    /*  The password from the encrypted store; a plain one only exists until
     *  sec_begin() has moved it there, i.e. before the eFuse key was written. */
    if (!sec_get(SEC_MQTT, c.pass, sizeof(c.pass)))
      strlcpy(c.pass, p.getString("pass", c.pass).c_str(), sizeof(c.pass));
    strlcpy(c.base, p.getString("base", c.base).c_str(), sizeof(c.base));
    p.end();
  }
  char err[96] = "";
  cfg_clean(&c, err, sizeof(err));
  conf = c;
  cfg_gen = cfg_gen + 1;

  if (conf.enabled) {
    Log.printf("mqtt: on, %s, port %u, topics under %s/, every %u s\n",
               conf.host[0] ? "a broker set" : "no broker set", (unsigned)conf.port,
               conf.base, (unsigned)conf.interval_s);
  }
  else {
    Log.printf("mqtt: off\n");
  }
}

void mqtt_cfg_get(mqtt_cfg_t *out)
{
  if (cfg_mux) xSemaphoreTake(cfg_mux, portMAX_DELAY);
  *out = conf;
  if (cfg_mux) xSemaphoreGive(cfg_mux);
}

bool mqtt_cfg_set(const mqtt_cfg_t *in, bool keep_pass, char *err, size_t errlen)
{
  mqtt_cfg_t c = *in;
  mqtt_cfg_t old;
  Preferences p;

  if (err && errlen) err[0] = 0;

  /*  Whatever the caller's buffers held past their terminators must not make two
   *  equal configurations compare unequal. */
  c.host[sizeof(c.host) - 1] = 0;
  c.user[sizeof(c.user) - 1] = 0;
  c.pass[sizeof(c.pass) - 1] = 0;
  c.base[sizeof(c.base) - 1] = 0;

  mqtt_cfg_get(&old);
  if (keep_pass) strlcpy(c.pass, old.pass, sizeof(c.pass));
  cfg_clean(&c, err, errlen);

  bool same = c.enabled == old.enabled && c.port == old.port &&
              c.interval_s == old.interval_s &&
              !strcmp(c.host, old.host) && !strcmp(c.user, old.user) &&
              !strcmp(c.pass, old.pass) && !strcmp(c.base, old.base);
  if (same) return false;

  if (cfg_mux) xSemaphoreTake(cfg_mux, portMAX_DELAY);
  conf = c;
  cfg_gen = cfg_gen + 1;
  if (cfg_mux) xSemaphoreGive(cfg_mux);

  if (p.begin(MQTT_NVS_NS, false)) {
    p.putBool("en", c.enabled);
    p.putUShort("port", c.port);
    p.putUShort("intv", c.interval_s);
    p.putString("host", c.host);
    p.putString("user", c.user);
    p.putString("base", c.base);
    /*  Never in plain text. key_check only gets here with a new password once the
     *  eFuse key exists; a password that did not change is left where it is. */
    if (strcmp(c.pass, old.pass)) {
      if (sec_put(SEC_MQTT, c.pass)) { if (p.isKey("pass")) p.remove("pass"); }
      else Log.println("mqtt: password not stored - no secure storage yet");
    }
    p.end();
  }
  Log.printf("mqtt: configuration changed - %s, %s, port %u, topics under %s/\n",
             c.enabled ? "on" : "off",
             !c.host[0] ? "no broker set" : strcmp(c.host, old.host) ? "another broker" : "the same broker",
             (unsigned)c.port, c.base);
  return true;
}

/*======================================================================================
 *  The messages
 *====================================================================================*/

/*----- a JSON object, written into a caller's buffer -------------------------------
 *  snprintf into fixed buffers rather than String: these are built every few
 *  seconds for as long as the display runs, and nothing here should be able to
 *  fragment the heap. An overflow is remembered, never written past. */
typedef struct {
  char  *p;
  size_t len, n;
  bool   ovf;
  bool   sep;        /* the next member needs a comma before it */
} jb_t;

static void jb_begin(jb_t *b, char *buf, size_t len)
{
  b->p = buf; b->len = len; b->n = 0; b->ovf = (len < 2); b->sep = false;
  if (len) buf[0] = 0;
}

static void jb_raw(jb_t *b, const char *s)
{
  size_t l = strlen(s);
  if (b->ovf || b->n + l + 1 > b->len) { b->ovf = true; return; }
  memcpy(b->p + b->n, s, l + 1);
  b->n += l;
}

/*  A string value with the two characters JSON needs escaped. Control characters
 *  become spaces; UTF-8 passes through untouched. */
static void jb_quoted(jb_t *b, const char *s)
{
  char t[8];
  jb_raw(b, "\"");
  for (; *s && !b->ovf; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { t[0] = '\\'; t[1] = (char)c; t[2] = 0; }
    else if (c < 0x20)         { t[0] = ' '; t[1] = 0; }
    else                       { t[0] = (char)c; t[1] = 0; }
    jb_raw(b, t);
  }
  jb_raw(b, "\"");
}

static void jb_key(jb_t *b, const char *k)
{
  if (b->sep) jb_raw(b, ",");
  b->sep = true;
  jb_quoted(b, k);
  jb_raw(b, ":");
}

static void jb_open(jb_t *b)   { jb_raw(b, "{"); b->sep = false; }
static void jb_close(jb_t *b)  { jb_raw(b, "}"); b->sep = true; }
static void jb_null(jb_t *b, const char *k) { jb_key(b, k); jb_raw(b, "null"); }

/*  NULL is null, so a caller can pass "no text" without a branch. */
static void jb_str(jb_t *b, const char *k, const char *v)
{
  jb_key(b, k);
  if (v) jb_quoted(b, v);
  else   jb_raw(b, "null");
}

/*  NaN and infinity are null: JSON has no spelling for them, and "not known" is
 *  what they mean here. */
static void jb_num(jb_t *b, const char *k, float v, int dp)
{
  char t[24];
  jb_key(b, k);
  if (isnan(v) || isinf(v)) { jb_raw(b, "null"); return; }
  snprintf(t, sizeof(t), "%.*f", dp, (double)v);
  jb_raw(b, t);
}

static void jb_int(jb_t *b, const char *k, long v)
{
  char t[16];
  jb_key(b, k);
  snprintf(t, sizeof(t), "%ld", v);
  jb_raw(b, t);
}

/*----- the entities -----------------------------------------------------------------*/
#define F_MEAS   0x01     /* a measurement: Home Assistant keeps statistics for it */
#define F_DIAG   0x02     /* listed under "Diagnose" on the device page           */
#define F_CONF   0x04     /* listed under "Konfiguration"                          */

typedef struct {
  const char *kind;       /* the Home Assistant platform                    */
  const char *id;         /* object id, and the key in the group's JSON     */
  const char *name;
  uint8_t     group;
  const char *unit;
  const char *devcla;     /* device_class                                   */
  const char *icon;
  uint8_t     flags;
} ent_t;

static const ent_t ENT[] = {
  /*----- indoor: the SCD4x or the BME280 --------------------------------------------*/
  { "sensor", "in_temperature",  "Innen Temperatur",       MQTT_G_INDOOR, "°C",    "temperature",          NULL, F_MEAS },
  { "sensor", "in_humidity",     "Innen Luftfeuchte",      MQTT_G_INDOOR, "%",     "humidity",             NULL, F_MEAS },
  { "sensor", "in_pressure",     "Innen Luftdruck",        MQTT_G_INDOOR, "hPa",   "atmospheric_pressure", NULL, F_MEAS },
  { "sensor", "in_co2",          "Innen CO2",              MQTT_G_INDOOR, "ppm",   "carbon_dioxide",       NULL, F_MEAS },
  { "sensor", "in_dew_point",    "Innen Taupunkt",         MQTT_G_INDOOR, "°C",    "temperature",          NULL, F_MEAS },
  { "sensor", "in_abs_humidity", "Innen absolute Feuchte", MQTT_G_INDOOR, "g/m³",  NULL, "mdi:water",             F_MEAS },
  { "sensor", "vent_advice",     "Lüftungsempfehlung",     MQTT_G_INDOOR, NULL,    NULL, "mdi:window-open-variant", 0 },

  /*----- outdoor: OpenWeather's current values ---------------------------------------*/
  { "sensor", "out_temperature",  "Außen Temperatur",          MQTT_G_OUTDOOR, "°C",  "temperature",          NULL, F_MEAS },
  { "sensor", "out_feels_like",   "Außen gefühlte Temperatur", MQTT_G_OUTDOOR, "°C",  "temperature",          NULL, F_MEAS },
  { "sensor", "out_humidity",     "Außen Luftfeuchte",         MQTT_G_OUTDOOR, "%",   "humidity",             NULL, F_MEAS },
  { "sensor", "out_pressure",     "Außen Luftdruck",           MQTT_G_OUTDOOR, "hPa", "atmospheric_pressure", NULL, F_MEAS },
  { "sensor", "out_dew_point",    "Außen Taupunkt",            MQTT_G_OUTDOOR, "°C",  "temperature",          NULL, F_MEAS },
  { "sensor", "out_abs_humidity", "Außen absolute Feuchte",    MQTT_G_OUTDOOR, "g/m³", NULL, "mdi:water",           F_MEAS },
  { "sensor", "wind_speed",       "Wind",                      MQTT_G_OUTDOOR, "m/s", "wind_speed",           NULL, F_MEAS },
  { "sensor", "wind_gust",        "Böen",                      MQTT_G_OUTDOOR, "m/s", "wind_speed",           NULL, F_MEAS },
  { "sensor", "wind_beaufort",    "Windstärke",                MQTT_G_OUTDOOR, "Bft", NULL, "mdi:weather-windy",    F_MEAS },
  { "sensor", "wind_bearing",     "Windrichtung Grad",         MQTT_G_OUTDOOR, "°",   NULL, "mdi:compass-outline",  F_MEAS },
  { "sensor", "wind_direction",   "Windrichtung",              MQTT_G_OUTDOOR, NULL,  NULL, "mdi:compass-outline",  0 },
  { "sensor", "uv_index",         "UV-Index",                  MQTT_G_OUTDOOR, "UV index", NULL, "mdi:weather-sunny", F_MEAS },
  { "sensor", "pressure_change_3h", "Luftdruckänderung 3 h",   MQTT_G_OUTDOOR, "hPa", NULL, "mdi:swap-vertical",    F_MEAS },
  { "sensor", "pressure_trend",   "Luftdrucktendenz",          MQTT_G_OUTDOOR, NULL,  NULL, "mdi:trending-up",      0 },

  /*----- air quality -----------------------------------------------------------------*/
  { "sensor", "aqi",      "Luftqualität Index", MQTT_G_AIR, NULL,     "aqi",              NULL, F_MEAS },
  { "sensor", "aqi_text", "Luftqualität",       MQTT_G_AIR, NULL,     NULL, "mdi:air-filter",   0 },
  { "sensor", "pm2_5",    "Feinstaub PM2.5",    MQTT_G_AIR, "µg/m³",  "pm25",             NULL, F_MEAS },
  { "sensor", "pm10",     "Feinstaub PM10",     MQTT_G_AIR, "µg/m³",  "pm10",             NULL, F_MEAS },
  { "sensor", "no2",      "Stickstoffdioxid",   MQTT_G_AIR, "µg/m³",  "nitrogen_dioxide", NULL, F_MEAS },
  { "sensor", "o3",       "Ozon",               MQTT_G_AIR, "µg/m³",  "ozone",            NULL, F_MEAS },

  /*----- rain at this spot, and official warnings ---------------------------------------*/
  { "sensor",        "rain_in_minutes", "Regen in",                     MQTT_G_RAIN, "min",  "duration",                NULL, F_MEAS },
  { "sensor",        "rain_now",        "Regen jetzt",                  MQTT_G_RAIN, "mm/h", "precipitation_intensity", NULL, F_MEAS },
  { "binary_sensor", "rain_next_hour",  "Regen in der nächsten Stunde", MQTT_G_RAIN, NULL,   NULL, "mdi:weather-pouring",     0 },
  { "binary_sensor", "weather_warning", "Wetterwarnung",                MQTT_G_RAIN, NULL,   "safety",                  NULL, 0 },
  { "sensor",        "warning_text",    "Wetterwarnung Text",           MQTT_G_RAIN, NULL,   NULL, "mdi:alert-outline",       0 },
  { "sensor",        "warning_until",   "Wetterwarnung bis",            MQTT_G_RAIN, NULL,   "timestamp",               NULL, 0 },
  { "binary_sensor", "civil_warning",       "Katastrophenwarnung",       MQTT_G_RAIN, NULL, "safety",                    NULL, 0 },
  { "sensor",        "civil_warning_text",  "Katastrophenwarnung Text",  MQTT_G_RAIN, NULL, NULL, "mdi:alert-octagon-outline",   0 },
  { "sensor",        "civil_warning_level", "Katastrophenwarnung Stufe", MQTT_G_RAIN, NULL, NULL, "mdi:alert-octagon-outline",   0 },

  /*----- water level at the tide gauge (BSH) ---------------------------------------------*/
  { "sensor",        "tide_level",           "Wasserstand",                  MQTT_G_TIDE, "m",  NULL,        "mdi:waves",            F_MEAS },
  { "sensor",        "tide_next_high",       "Nächstes Hochwasser",          MQTT_G_TIDE, NULL, "timestamp", NULL,                   0 },
  { "sensor",        "tide_next_high_level", "Nächstes Hochwasser Höhe",     MQTT_G_TIDE, "m",  NULL,        "mdi:waves-arrow-up",   0 },
  { "sensor",        "tide_next_low",        "Nächstes Niedrigwasser",       MQTT_G_TIDE, NULL, "timestamp", NULL,                   0 },
  { "sensor",        "tide_peak_level",      "Höchstes Hochwasser Prognose", MQTT_G_TIDE, "m",  NULL,        "mdi:waves-arrow-up",   0 },
  { "sensor",        "storm_surge",          "Sturmflut",                    MQTT_G_TIDE, NULL, NULL,        "mdi:home-flood",       0 },
  { "sensor",        "storm_surge_class",    "Sturmflutstufe",               MQTT_G_TIDE, NULL, NULL,        "mdi:home-flood",       F_MEAS },
  { "binary_sensor", "storm_surge_warning",  "Sturmflutwarnung",             MQTT_G_TIDE, NULL, "safety",    NULL,                   0 },

  /*----- aurora outlook (NOAA Kp, darkness, clouds) ---------------------------------------*/
  { "sensor",        "aurora_kp",            "Kp-Index",                     MQTT_G_AURORA, NULL, NULL,  "mdi:sun-wireless",     F_MEAS },
  { "sensor",        "aurora_kp_night",      "Kp-Index heute Nacht",         MQTT_G_AURORA, NULL, NULL,  "mdi:weather-night",    0 },
  { "sensor",        "aurora_outlook",       "Polarlicht-Aussicht",          MQTT_G_AURORA, NULL, NULL,  "mdi:weather-night",    0 },
  { "binary_sensor", "aurora_visible",       "Polarlicht möglich",           MQTT_G_AURORA, NULL, NULL,  "mdi:weather-night",    0 },

  /*----- the display itself ---------------------------------------------------------------*/
  { "sensor", "wifi_rssi", "WLAN-Signal", MQTT_G_DEVICE, "dBm", "signal_strength", NULL, F_MEAS | F_DIAG },
  { "sensor", "uptime",    "Laufzeit",    MQTT_G_DEVICE, "s",   "duration",        NULL, F_DIAG },
  { "sensor", "ip",        "IP-Adresse",  MQTT_G_DEVICE, NULL,  NULL, "mdi:ip-network", F_DIAG },

  /*----- what Home Assistant can do to it -------------------------------------------------*/
  { "select", "page",      "Seite",                  MQTT_G_DISPLAY, NULL, NULL, "mdi:monitor-dashboard", 0 },
  { "switch", "backlight", "Hintergrundbeleuchtung", MQTT_G_DISPLAY, NULL, NULL, "mdi:brightness-6",      0 },
  { "button", "restart",   "Neustart",               MQTT_G_DISPLAY, NULL, "restart", NULL,          F_CONF },
};
#define ENT_FIXED   ((int)(sizeof(ENT) / sizeof(ENT[0])))

/*  The same names in English, in the same order. Only the name changes with the
 *  language: the ids, and with them Home Assistant's entity ids and history, stay
 *  what they are. */
static const char *const ENT_NAME_EN[] = {
  "Indoor temperature", "Indoor humidity", "Indoor pressure", "Indoor CO2",
  "Indoor dew point", "Indoor absolute humidity", "Ventilation advice",
  "Outdoor temperature", "Outdoor feels-like temperature", "Outdoor humidity",
  "Outdoor pressure", "Outdoor dew point", "Outdoor absolute humidity",
  "Wind", "Gusts", "Wind force", "Wind bearing", "Wind direction", "UV index",
  "Pressure change 3 h", "Pressure trend",
  "Air quality index", "Air quality", "Particulates PM2.5", "Particulates PM10",
  "Nitrogen dioxide", "Ozone",
  "Rain in", "Rain now", "Rain in the next hour", "Weather warning",
  "Weather warning text", "Weather warning until",
  "Civil protection warning", "Civil protection warning text", "Civil protection warning level",
  "Water level", "Next high water", "Next high water level", "Next low water",
  "Highest forecast high water", "Storm surge", "Storm surge class",
  "Storm surge warning",
  "Kp index", "Kp index tonight", "Aurora outlook", "Aurora possible",
  "WiFi signal", "Uptime", "IP address",
  "Page", "Backlight", "Restart",
};
static_assert(sizeof(ENT_NAME_EN) / sizeof(ENT_NAME_EN[0]) == sizeof(ENT) / sizeof(ENT[0]),
              "ENT_NAME_EN needs one English name for each row of ENT");

/*  After the table come the pollen sensors, two for each kind, generated from
 *  pollen_name[] so that a kind added there appears here by itself. */
#define ENT_TOTAL   (ENT_FIXED + 2 * POLLEN_TYPES)

static const char *const GROUP_TOPIC[MQTT_G_COUNT] = {
  "indoor", "outdoor", "air", "pollen", "rain", "tide", "aurora", "device", "display"
};

/*  The pages by the name they have in the manual, indexed by PAGE_*. These are
 *  also the options of the "Seite" selector and the payloads of <base>/cmd/page. */
static const char *const PAGE_LABEL_DE[PAGE_COUNT] = {
  "Wetter", "Regenradar", "Stunden", "Raumklima", "Luft & Pollen", "Wasserstand",
  "Flugzeuge"
};
static const char *const PAGE_LABEL_EN[PAGE_COUNT] = {
  "Weather", "Rain radar", "Hourly", "Indoor climate", "Air & pollen", "Water level",
  "Aircraft"
};
/*  The selector offers and reports the names in the display's language; a command
 *  is accepted in either, so an automation keeps working across a change. */
#define PAGE_LABEL  L(PAGE_LABEL_DE, PAGE_LABEL_EN)

/*  Whether a group's or an entity's values are fetched at all. Those of a page that is
 *  switched off are not, and Home Assistant shows them as not available. */
static bool ent_active(const ent_t &e)
{
  if (e.group == MQTT_G_AIR || e.group == MQTT_G_POLLEN) return page_on(PAGE_AIR);
  if (e.group == MQTT_G_TIDE)                            return page_on(PAGE_ELBE);
  if (!strncmp(e.id, "civil_", 6))                       return cfg.nina_on;
  return true;
}

/*  "Gräser" -> "graeser": an identifier out of a German name. */
static void ascii_id(const char *s, char *out, size_t len)
{
  size_t n = 0;
  if (!len) return;
  for (; *s && n + 3 < len; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == 0xC3 && s[1]) {
      unsigned char d = (unsigned char)*++s;
      const char *r = (d == 0xA4 || d == 0x84) ? "ae" : (d == 0xB6 || d == 0x96) ? "oe"
                    : (d == 0xBC || d == 0x9C) ? "ue" : (d == 0x9F) ? "ss" : "";
      for (; *r; r++) out[n++] = *r;
    }
    else if (isalnum(c)) out[n++] = (char)tolower(c);
    else if (c < 0x80)   out[n++] = '_';
  }
  out[n] = 0;
}

/*  Entity i, table or generated, as an ent_t whose strings live in `scratch`. */
typedef struct { char id[40]; char name[56]; } ent_scratch_t;

static bool ent_get(int i, ent_t *e, ent_scratch_t *scratch)
{
  if (i < 0 || i >= ENT_TOTAL) return false;
  if (i < ENT_FIXED) {
    *e = ENT[i];
    if (cfg.lang == LANG_EN) e->name = ENT_NAME_EN[i];
    return true;
  }

  int  k        = i - ENT_FIXED;
  int  kind     = k % POLLEN_TYPES;
  bool tomorrow = k >= POLLEN_TYPES;
  char a[24];

  ascii_id(pollen_name[kind], a, sizeof(a));
  snprintf(scratch->id, sizeof(scratch->id), "pollen_%s_%s", a, tomorrow ? "tomorrow" : "today");
  snprintf(scratch->name, sizeof(scratch->name), "Pollen %s %s", pollen_display_name(kind),
           tomorrow ? L("morgen", "tomorrow") : L("heute", "today"));
  e->kind = "sensor"; e->id = scratch->id; e->name = scratch->name;
  e->group = MQTT_G_POLLEN; e->unit = NULL; e->devcla = NULL;
  e->icon = "mdi:flower-pollen"; e->flags = F_MEAS;
  return true;
}

int mqtt_entity_count(void) { return ENT_TOTAL; }

static bool topic_of(char *topic, size_t tlen, const char *base, const char *leaf)
{
  int n = snprintf(topic, tlen, "%s/%s", base, leaf);
  return n > 0 && (size_t)n < tlen;
}

/*--------------------------------------------------------------------------------------
 *  One entity's announcement. Home Assistant reads these from
 *  homeassistant/<kind>/<device>/<entity>/config, and they are published retained,
 *  so it finds them again after its own restart without the display being asked.
 *
 *  The keys are written out in full rather than in Home Assistant's abbreviations:
 *  a hundred bytes more per message, and nothing to look up when reading one.
 *------------------------------------------------------------------------------------*/
bool mqtt_discovery(int i, char *topic, size_t tlen, char *payload, size_t plen)
{
  ent_t         e;
  ent_scratch_t scratch;
  mqtt_cfg_t    c;
  jb_t          b;
  char          t[MQTT_TOPIC_MAX], v[96];

  if (!ent_get(i, &e, &scratch)) return false;
  mqtt_cfg_get(&c);

  int n = snprintf(topic, tlen, MQTT_DISCOVERY "/%s/%s/%s/config", e.kind, dev_uid, e.id);
  if (n <= 0 || (size_t)n >= tlen) return false;

  /*  The two entities only one of the sensors can fill: CO2 needs the SCD4x, and
   *  indoor pressure the BME280. The one this device cannot measure is announced
   *  with an EMPTY payload, which is how Home Assistant is told to remove an
   *  entity - so it does not sit there as "unknown" for ever, and it disappears
   *  from Home Assistant when the sensor is swapped. */
  if ((!strcmp(e.id, "in_co2") && !scd_ok) ||
      (!strcmp(e.id, "in_pressure") && scd_ok)) {
    if (plen) payload[0] = 0;
    return true;
  }

  jb_begin(&b, payload, plen);
  jb_open(&b);
  jb_str(&b, "name", e.name);
  snprintf(v, sizeof(v), "%s_%s", dev_uid, e.id);
  jb_str(&b, "unique_id", v);

  bool button = !strcmp(e.kind, "button");
  if (!button) {
    if (!topic_of(t, sizeof(t), c.base, GROUP_TOPIC[e.group])) return false;
    jb_str(&b, "state_topic", t);
    snprintf(v, sizeof(v), "{{ value_json.%s }}", e.id);
    jb_str(&b, "value_template", v);
  }
  if (button || !strcmp(e.kind, "select") || !strcmp(e.kind, "switch")) {
    snprintf(v, sizeof(v), "cmd/%s", e.id);
    if (!topic_of(t, sizeof(t), c.base, v)) return false;
    jb_str(&b, "command_topic", t);
  }
  if (!strcmp(e.kind, "select")) {
    jb_key(&b, "options");
    jb_raw(&b, "[");
    for (int k = 0; k < PAGE_COUNT; k++) {
      if (!page_on((uint8_t)k)) continue;
      if (k) jb_raw(&b, ",");               /* the weather page, 0, is always the first */
      jb_quoted(&b, PAGE_LABEL[k]);
    }
    jb_raw(&b, "]");
  }
  if (e.unit)   jb_str(&b, "unit_of_measurement", e.unit);
  if (e.devcla) jb_str(&b, "device_class", e.devcla);
  if (e.icon)   jb_str(&b, "icon", e.icon);
  if (e.flags & F_MEAS) jb_str(&b, "state_class", "measurement");
  if (e.flags & F_DIAG) jb_str(&b, "entity_category", "diagnostic");
  if (e.flags & F_CONF) jb_str(&b, "entity_category", "config");

  /*  Nothing is ever published on "<base>/off": Home Assistant takes an entity that waits
   *  for a word there as not available. */
  if (!topic_of(t, sizeof(t), c.base, ent_active(e) ? "status" : "off")) return false;
  jb_str(&b, "availability_topic", t);

  /*  The device every entity belongs to. Sent in full with each one, so that it
   *  does not matter which announcement Home Assistant happens to read first. */
  jb_key(&b, "device");
  jb_open(&b);
  jb_key(&b, "identifiers"); jb_raw(&b, "["); jb_quoted(&b, dev_uid); jb_raw(&b, "]");
  snprintf(v, sizeof(v), "Wetterdisplay %d", SCREEN_W);
  jb_str(&b, "name", v);
  jb_str(&b, "manufacturer", "Eigenbau");
  jb_str(&b, "model", PANEL_NAME);
  snprintf(v, sizeof(v), "%s, %s", FW_TEXT, BUILD_TIME);
  jb_str(&b, "sw_version", v);
  String ip = WiFi.localIP().toString();
  if (ip.length() >= 7) {            /* the link from the device page to the status page */
    snprintf(v, sizeof(v), "http://%s/", ip.c_str());
    jb_str(&b, "configuration_url", v);
  }
  jb_close(&b);
  jb_close(&b);
  return !b.ovf;
}

/*  A pollen level as the DWD's index, 0 to 3 in half steps; the display holds it
 *  doubled, and -1 for "not reported". */
static void jb_pollen(jb_t *b, const char *k, int8_t level)
{
  if (level < 0) jb_null(b, k);
  else           jb_num(b, k, (float)level * 0.5f, 1);
}

/*--------------------------------------------------------------------------------------
 *  One group's values, as the JSON object published on <base>/<group>.
 *
 *  Everything guarded by data_mux is copied out under the lock and formatted after
 *  it is released, the same discipline as the web handlers. A value that is not
 *  known is null, which Home Assistant shows as "unbekannt" rather than as a number
 *  that looks like weather.
 *------------------------------------------------------------------------------------*/
bool mqtt_state(int group, char *topic, size_t tlen, char *payload, size_t plen)
{
  mqtt_cfg_t c;
  jb_t       b;

  if (group < 0 || group >= MQTT_G_COUNT) return false;
  mqtt_cfg_get(&c);
  if (!topic_of(topic, tlen, c.base, GROUP_TOPIC[group])) return false;

  /*  The copies: about a kilobyte, on the stack of whichever task asked. */
  bme_var_t  in;
  ow_var_t   out;
  air_t      air;
  pollen_t   pol;
  float      minutely[OW_MINUTES];
  ow_alert_t alert;
  bool       in_ok, out_ok;
  uint8_t min_n, alert_n;

  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(400)) != pdTRUE) return false;
  in = bme_var;          in_ok  = bme_ok || scd_ok;
  const float co2 = in_co2;
  out = ow_var;          out_ok = ow_have;
  air = air_data;
  pol = pollen_data;
  min_n = (uint8_t)ow_minutes_now(minutely);    /* moved on to this minute */
  alert_n = ow_alert_n;
  memset(&alert, 0, sizeof(alert));
  if (alert_n) alert = ow_alert[0];
  /*  Only what the tide group sends, not the whole curve. */
  bool       tide_ok = false;
  int16_t    tide_now = ELBE_NONE, tide_peak = ELBE_NONE;
  int8_t     tide_cls = -1;
  elbe_ext_t tide_hw = { 0, ELBE_NONE, true }, tide_nw = { 0, ELBE_NONE, false };
  if (group == MQTT_G_TIDE && elbe_data && elbe_data->valid) {
    tide_ok   = true;
    tide_now  = elbe_data->now_cm;
    tide_peak = elbe_data->peak_cm;
    tide_cls  = elbe_class(elbe_data);
    for (int i = 0; i < elbe_data->ext_n; i++) {
      const elbe_ext_t &x = elbe_data->ext[i];
      if ( x.high && !tide_hw.t) tide_hw = x;
      if (!x.high && !tide_nw.t) tide_nw = x;
    }
  }
  xSemaphoreGive(data_mux);

  const float nan = NAN;
  jb_begin(&b, payload, plen);
  jb_open(&b);

  switch (group) {
    case MQTT_G_INDOOR: {
      float ah_in  = in_ok ? abs_humidity_gm3(in.temperature, in.humidity) : nan;
      jb_num(&b, "in_temperature",  in_ok ? in.temperature : nan, 1);
      jb_num(&b, "in_humidity",     in_ok ? in.humidity    : nan, 1);
      jb_num(&b, "in_pressure",     in_ok ? in.pressure    : nan, 1);
      jb_num(&b, "in_dew_point",    in_ok ? dew_point_c(in.temperature, in.humidity) : nan, 1);
      jb_num(&b, "in_abs_humidity", ah_in, 1);
      jb_num(&b, "in_co2",          co2, 0);
      {
        char   vb[48];
        vent_t v = vent_eval(in_ok ? in.temperature : nan, in_ok ? in.humidity : nan,
                             out_ok ? out.temperature : nan, out_ok ? out.humidity : nan, co2);
        jb_str(&b, "vent_advice", (v.level != VENT_NA) ? vent_text(v, vb, sizeof(vb)) : NULL);
      }
      break;
    }

    case MQTT_G_OUTDOOR: {
      float dp3 = clim_pressure_delta(3.0f);
      jb_num(&b, "out_temperature",  out_ok ? out.temperature : nan, 1);
      jb_num(&b, "out_feels_like",   out_ok ? out.feels_like  : nan, 1);
      jb_num(&b, "out_humidity",     out_ok ? out.humidity    : nan, 0);
      jb_num(&b, "out_pressure",     out_ok ? out.pressure    : nan, 0);
      jb_num(&b, "out_dew_point",    out_ok ? dew_point_c(out.temperature, out.humidity) : nan, 1);
      jb_num(&b, "out_abs_humidity", out_ok ? abs_humidity_gm3(out.temperature, out.humidity) : nan, 1);
      jb_num(&b, "wind_speed",       out_ok ? out.wind_speed  : nan, 1);
      jb_num(&b, "wind_gust",        out_ok ? out.wind_gust   : nan, 1);
      if (out_ok) {
        jb_int(&b, "wind_beaufort", (long)out.wind_speed_bft);
        jb_int(&b, "wind_bearing",  (long)out.wind_dir);
        jb_str(&b, "wind_direction", compass_point(out.wind_dir));
      }
      else {
        jb_null(&b, "wind_beaufort");
        jb_null(&b, "wind_bearing");
        jb_null(&b, "wind_direction");
      }
      jb_num(&b, "uv_index", out_ok ? out.uvi : nan, 1);
      jb_num(&b, "pressure_change_3h", dp3, 1);
      jb_str(&b, "pressure_trend", isnan(dp3) ? NULL : pressure_trend_text(dp3));
      break;
    }

    case MQTT_G_AIR:
      if (air.valid) {
        jb_int(&b, "aqi", (long)air.aqi);
        jb_str(&b, "aqi_text", air_aqi_label(air.aqi));
      }
      else {
        jb_null(&b, "aqi");
        jb_null(&b, "aqi_text");
      }
      jb_num(&b, "pm2_5", air.valid ? air.pm2_5 : nan, 1);
      jb_num(&b, "pm10",  air.valid ? air.pm10  : nan, 1);
      jb_num(&b, "no2",   air.valid ? air.no2   : nan, 1);
      jb_num(&b, "o3",    air.valid ? air.o3    : nan, 1);
      break;

    case MQTT_G_POLLEN:
      for (int day = 0; day < 2; day++) {
        for (int k = 0; k < POLLEN_TYPES; k++) {
          ent_t         e;
          ent_scratch_t scratch;
          ent_get(ENT_FIXED + day * POLLEN_TYPES + k, &e, &scratch);
          int8_t level = day ? pol.tomorrow[k] : pol.today[k];
          jb_pollen(&b, e.id, pol.valid ? level : (int8_t)-1);
        }
      }
      break;

    case MQTT_G_RAIN: {
      /*  The same reading of the minute forecast as the radar page's "in 23 min":
       *  the first minute with at least 0.1 mm/h, and no statement at all from a
       *  forecast too short to make one. */
      if (min_n >= 10) {
        int first = -1;
        for (int i = 0; i < min_n; i++) {
          if (minutely[i] >= 0.1f) { first = i; break; }
        }
        if (first >= 0) jb_int(&b, "rain_in_minutes", (long)first);
        else            jb_null(&b, "rain_in_minutes");
        jb_num(&b, "rain_now", minutely[0], 1);
        jb_str(&b, "rain_next_hour", first >= 0 ? "ON" : "OFF");
      }
      else {
        jb_null(&b, "rain_in_minutes");
        jb_null(&b, "rain_now");
        jb_null(&b, "rain_next_hour");
      }

      if (!out_ok) {
        jb_null(&b, "weather_warning");
        jb_null(&b, "warning_text");
        jb_null(&b, "warning_until");
      }
      else if (alert_n) {
        char      iso[32];
        time_t    end = (time_t)alert.end;
        struct tm g;
        gmtime_r(&end, &g);
        strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%S+00:00", &g);
        jb_str(&b, "weather_warning", "ON");
        char ev[sizeof(alert.event) + 32];
        jb_str(&b, "warning_text", alert_event_text(alert.event, ev, sizeof(ev)));
        jb_str(&b, "warning_until", iso);
      }
      else {
        jb_str(&b, "weather_warning", "OFF");
        jb_str(&b, "warning_text", L("keine", "none"));
        jb_null(&b, "warning_until");
      }

      /*  In force, whether closed on the display or not. */
      nina_state_t n;
      nina_state(&n);
      if (cfg.nina_on && n.checked) {
        jb_str(&b, "civil_warning",       n.n ? "ON" : "OFF");
        jb_str(&b, "civil_warning_text",  n.n ? n.title : L("keine", "none"));
        jb_str(&b, "civil_warning_level", n.n ? nina_severity(n.sev) : L("keine", "none"));
      }
      else {
        jb_null(&b, "civil_warning");
        jb_null(&b, "civil_warning_text");
        jb_null(&b, "civil_warning_level");
      }
      break;
    }

    case MQTT_G_TIDE: {
      auto m   = [](int16_t cm) { return (cm == ELBE_NONE) ? NAN : (float)cm / 100.0f; };
      auto iso = [](uint32_t t, char *o, size_t n) -> const char * {
        if (!t) return NULL;
        time_t    tt = (time_t)t;
        struct tm g;
        gmtime_r(&tt, &g);
        strftime(o, n, "%Y-%m-%dT%H:%M:%S+00:00", &g);
        return o;
      };
      char ih[32], il[32];
      jb_num(&b, "tide_level",           tide_ok ? m(tide_now)  : nan, 2);
      jb_str(&b, "tide_next_high",       tide_ok ? iso(tide_hw.t, ih, sizeof(ih)) : NULL);
      jb_num(&b, "tide_next_high_level", tide_ok ? m(tide_hw.cm) : nan, 2);
      jb_str(&b, "tide_next_low",        tide_ok ? iso(tide_nw.t, il, sizeof(il)) : NULL);
      jb_num(&b, "tide_peak_level",      tide_ok ? m(tide_peak) : nan, 2);
      if (tide_ok && tide_cls >= 0) {
        jb_str(&b, "storm_surge",         elbe_class_name(tide_cls));
        jb_int(&b, "storm_surge_class",   (long)tide_cls);
        jb_str(&b, "storm_surge_warning", tide_cls > 0 ? "ON" : "OFF");
      }
      else {
        jb_null(&b, "storm_surge");
        jb_null(&b, "storm_surge_class");
        jb_null(&b, "storm_surge_warning");
      }
      break;
    }

    case MQTT_G_AURORA: {
      /*  Computed outside data_mux: aurora_compute() takes it itself. */
      aurora_view_t v;
      const bool ok = aurora_compute(&v) && v.valid;
      jb_num(&b, "aurora_kp",       ok ? v.kp_now   : nan, 2);
      jb_num(&b, "aurora_kp_night", ok ? v.kp_night : nan, 2);
      jb_str(&b, "aurora_outlook",  ok ? aurora_level_name(v.level) : NULL);
      if (ok) jb_str(&b, "aurora_visible", v.visible_now ? "ON" : "OFF");
      else    jb_null(&b, "aurora_visible");
      break;
    }

    case MQTT_G_DEVICE: {
      String ip = WiFi.localIP().toString();
      jb_int(&b, "wifi_rssi", (long)WiFi.RSSI());
      jb_int(&b, "uptime",    (long)(millis() / 1000));
      jb_str(&b, "ip", ip.length() ? ip.c_str() : NULL);
      break;
    }

    case MQTT_G_DISPLAY: {
      uint8_t pg = page_current;
      jb_str(&b, "page", pg < PAGE_COUNT ? PAGE_LABEL[pg] : NULL);
      jb_str(&b, "backlight", backlight_on ? "ON" : "OFF");
      break;
    }
  }

  jb_close(&b);
  return !b.ovf;
}

/*======================================================================================
 *  The connection - net_task only
 *====================================================================================*/
static WiFiClient   mq_sock;
static PubSubClient mq(mq_sock);

static mqtt_cfg_t act;                  /* net_task's own copy; setServer() keeps a  */
static uint32_t   act_gen   = 0;        /* pointer into it, so it must not move      */
static bool       was_up    = false;
static uint32_t   next_try  = 0;
static int        disc_next = 0;        /* the next entity to announce; ENT_TOTAL = done */
static volatile bool disc_again = false;  /* set from another task: start over */
static uint32_t   due[MQTT_G_COUNT];
static uint8_t    shown_page = 0xFE;    /* what <base>/display last said             */
static int8_t     shown_bl   = -1;
static volatile uint32_t sent_n = 0;
static char       status[72] = "aus";

static char pk_topic[MQTT_TOPIC_MAX];
static char pk_payload[MQTT_PAYLOAD_MAX];

bool        mqtt_enabled(void)     { return act.enabled && act.host[0]; }
bool        mqtt_connected(void)   { return was_up; }
const char *mqtt_status_text(void) { return status; }
uint32_t    mqtt_sent(void)        { return sent_n; }

static const char *why(int state)
{
  switch (state) {
    case -4: return L("Broker antwortet nicht",            "broker does not answer");
    case -3: return L("Verbindung abgebrochen",            "connection lost");
    case -2: return L("Broker nicht erreichbar",           "broker unreachable");
    case -1: return L("getrennt",                          "disconnected");
    case  1: return L("Protokollversion abgelehnt",        "protocol version refused");
    case  2: return L("Kennung abgelehnt",                 "client id refused");
    case  3: return L("Broker nicht bereit",               "broker not ready");
    case  4: return L("Benutzername oder Passwort falsch", "wrong user name or password");
    case  5: return L("nicht berechtigt",                  "not authorised");
    default: return L("unbekannter Fehler",                "unknown error");
  }
}

bool mqtt_test(const mqtt_cfg_t *in, char *msg, size_t msglen)
{
  mqtt_cfg_t c = *in;
  char       adj[96] = "";
  char       id[24];

  cfg_clean(&c, adj, sizeof(adj));
  snprintf(id, sizeof(id), "%s_test", dev_uid);

  WiFiClient   sock;
  PubSubClient t(sock);
  t.setServer(c.host, c.port);
  t.setSocketTimeout(MQTT_SOCKET_S);
  bool ok = t.connect(id, c.user[0] ? c.user : NULL, c.user[0] ? c.pass : NULL);
  if (ok) {
    t.disconnect();
    snprintf(msg, msglen, L("Anmeldung am Broker %s:%u erfolgreich.",
                            "Login at broker %s:%u succeeded."), c.host, (unsigned)c.port);
  }
  else {
    snprintf(msg, msglen, L("Broker %s:%u: %s – nicht gespeichert.",
                            "Broker %s:%u: %s – not stored."),
             c.host, (unsigned)c.port, why(t.state()));
  }
  Log.printf("mqtt: test login, port %u: %s\n", (unsigned)c.port, ok ? "accepted" : "refused");
  sec_wipe(c.pass, sizeof(c.pass));
  return ok;
}

static bool pub(const char *topic, const char *payload, bool retained)
{
  if (!mq.publish(topic, payload, retained)) return false;
  sent_n = sent_n + 1;
  return true;
}

static bool ieq(const char *a, const char *b)
{
  for (; *a && *b; a++, b++) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
  }
  return *a == *b;
}

/*  A message on a topic we subscribed to. Runs inside mq.loop(), so in net_task;
 *  it only raises requests, and the tasks that own the display and the restart
 *  carry them out.
 *
 *  Nothing here can tell a retained message from a fresh one. Home Assistant sends
 *  its commands unretained; a "restart" someone published WITH the retain flag
 *  would restart the display every time it connects, and has to be cleared on the
 *  broker. */
static void on_message(char *topic, uint8_t *payload, unsigned int len)
{
  char   val[48];
  size_t n = len < sizeof(val) - 1 ? len : sizeof(val) - 1;
  memcpy(val, payload, n);
  val[n] = 0;

  /*  Home Assistant has just started: it wants every value again, now. */
  if (!strcmp(topic, MQTT_DISCOVERY "/status")) {
    if (ieq(val, "online")) {
      for (int g = 0; g < MQTT_G_COUNT; g++) due[g] = millis();
      shown_page = 0xFE;
    }
    return;
  }

  size_t bl = strlen(act.base);
  if (strncmp(topic, act.base, bl) || strncmp(topic + bl, "/cmd/", 5)) return;
  const char *cmd = topic + bl + 5;

  if (!strcmp(cmd, "page")) {
    for (int k = 0; k < PAGE_COUNT; k++) {
      if (ieq(val, PAGE_LABEL_DE[k]) || ieq(val, PAGE_LABEL_EN[k]) ||
          (val[0] == '0' + k && !val[1])) {
        if (!page_on((uint8_t)k)) { Log.printf("mqtt: page %s is switched off\n", PAGE_LABEL[k]); return; }
        remote_page_req = (int8_t)k;
        Log.printf("mqtt: page -> %s\n", PAGE_LABEL[k]);
        return;
      }
    }
    Log.printf("mqtt: unknown page \"%s\"\n", val);
  }
  else if (!strcmp(cmd, "backlight")) {
    bool on  = ieq(val, "ON")  || ieq(val, "1") || ieq(val, "true");
    bool off = ieq(val, "OFF") || ieq(val, "0") || ieq(val, "false");
    if (on || off) {
      backlight_req = on ? 1 : 0;
      Log.printf("mqtt: backlight -> %s\n", on ? "on" : "off");
    }
  }
  else if (!strcmp(cmd, "restart")) {
    Log.printf("mqtt: restart requested\n");
    web_restart_in(800, "Home Assistant");
  }
}

static void go_down(const char *text)
{
  if (was_up) Log.printf("mqtt: %s\n", text);
  was_up = false;
  strlcpy(status, text, sizeof(status));
}

void mqtt_rediscover(void) { disc_again = true; }

void mqtt_poll(void)
{
  if (was_up) mq.loop();
}

void mqtt_loop(void)
{
  uint32_t now = millis();

  /*----- a new configuration: drop the session and start over ---------------------*/
  if (act_gen != cfg_gen) {
    if (mq.connected()) {
      char t[MQTT_TOPIC_MAX];
      if (topic_of(t, sizeof(t), act.base, "status")) mq.publish(t, "offline", true);
      mq.disconnect();
    }
    was_up  = false;
    act_gen = cfg_gen;          /* first: a change during the copy is caught next pass */
    mqtt_cfg_get(&act);
    mq.setBufferSize(MQTT_PACKET_MAX);
    mq.setKeepAlive(MQTT_KEEPALIVE_S);
    mq.setSocketTimeout(MQTT_SOCKET_S);
    mq.setCallback(on_message);
    mq.setServer(act.host, act.port);
    next_try = now;
    strlcpy(status, !act.enabled ? L("aus", "off")
                    : !act.host[0] ? L("kein Broker eingetragen", "no broker set")
                                   : L("verbinde ...", "connecting ..."), sizeof(status));
  }

  if (!act.enabled || !act.host[0]) return;
  if (WiFi.status() != WL_CONNECTED) {
    if (was_up) {
      /*  The socket as well: it can outlive a short loss of the WiFi, and then nobody
       *  would notice that the session is there again. */
      mq_sock.stop();
      go_down(L("WLAN getrennt", "WiFi disconnected"));
    }
    return;
  }

  /*----- connect ---------------------------------------------------------------------*/
  if (!mq.connected()) {
    if (was_up) {
      char t[72];
      snprintf(t, sizeof(t), L("getrennt: %s", "disconnected: %s"), why(mq.state()));
      go_down(t);
      next_try = now + 2000;     /* once quickly, then at the usual interval */
    }
    if ((int32_t)(now - next_try) < 0) return;
    next_try = now + MQTT_RETRY_MS;

    char will[MQTT_TOPIC_MAX];
    if (!topic_of(will, sizeof(will), act.base, "status")) return;

    bool ok = mq.connect(dev_uid, act.user[0] ? act.user : NULL, act.user[0] ? act.pass : NULL,
                         will, 1, true, "offline");
    if (!ok) {
      char t[72];
      snprintf(t, sizeof(t), L("nicht verbunden: %s", "not connected: %s"), why(mq.state()));
      if (strcmp(t, status)) Log.printf("mqtt: port %u - %s\n", (unsigned)act.port, t);
      strlcpy(status, t, sizeof(status));
      return;
    }

    was_up = true;
    strlcpy(status, L("verbunden", "connected"), sizeof(status));
    Log.printf("mqtt: connected, port %u\n", (unsigned)act.port);

    pub(will, "online", true);
    char t[MQTT_TOPIC_MAX];
    if (topic_of(t, sizeof(t), act.base, "cmd/#")) mq.subscribe(t);
    mq.subscribe(MQTT_DISCOVERY "/status");

    /*  Announce everything again and publish every group once: the broker may be a
     *  new one, and the firmware may be a new one with different entities. */
    disc_next  = 0;
    shown_page = 0xFE;
    now = millis();
    for (int g = 0; g < MQTT_G_COUNT; g++) due[g] = now;
  }

  mq.loop();

  /*----- discovery, a few entities per pass -----------------------------------------*/
  if (disc_again) { disc_again = false; disc_next = 0; }
  if (disc_next < ENT_TOTAL) {
    for (int k = 0; k < MQTT_DISCOVERY_BURST && disc_next < ENT_TOTAL; k++) {
      if (mqtt_discovery(disc_next, pk_topic, sizeof(pk_topic), pk_payload, sizeof(pk_payload))) {
        if (!pub(pk_topic, pk_payload, true)) return;      /* retried from here next pass */
      }
      else {
        Log.printf("mqtt: announcement %d does not fit, skipped\n", disc_next);
      }
      disc_next++;
    }
    if (disc_next >= ENT_TOTAL) Log.printf("mqtt: %d entities announced\n", ENT_TOTAL);
    return;                      /* values only once Home Assistant knows the entities */
  }

  /*----- the page or the backlight changed: say so at once ----------------------------*/
  if (shown_page != page_current || shown_bl != (backlight_on ? 1 : 0)) {
    due[MQTT_G_DISPLAY] = now;
  }

  /*  So does an official warning, coming or going. */
  static uint32_t warn_gen = 0;
  if (warn_gen != nina_gen) {
    warn_gen = nina_gen;
    due[MQTT_G_RAIN] = now;
  }

  /*----- one group per pass, whichever is due -----------------------------------------*/
  for (int g = 0; g < MQTT_G_COUNT; g++) {
    if ((int32_t)(now - due[g]) < 0) continue;
    if (mqtt_state(g, pk_topic, sizeof(pk_topic), pk_payload, sizeof(pk_payload))) {
      if (!pub(pk_topic, pk_payload, false)) return;
      if (g == MQTT_G_DISPLAY) {
        shown_page = page_current;
        shown_bl   = backlight_on ? 1 : 0;
      }
      due[g] = now + (uint32_t)act.interval_s * 1000UL;
    }
    else {
      due[g] = now + 2000;       /* the data was busy; try again shortly */
    }
    break;
  }
}

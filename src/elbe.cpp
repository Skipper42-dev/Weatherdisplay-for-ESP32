/*======================================================================================
 *  elbe — see include/elbe.h
 *====================================================================================*/
#include "elbe.h"
#include "settings.h"

#ifndef ELBE_HOST_TEST
#include "logring.h"
#include "net_get.h"
#include <esp_heap_caps.h>
#endif

#include "iso_time.h"
#include "psram_json.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

#define ELBE_URL_FMT \
  "https://gdi.bsh.de/ldproxy/rest/services/WaterLevelForecast/collections/" \
  "waterlevelforecastdata/items/%s?f=json"

elbe_t *elbe_data = nullptr;
char    elbe_msg[64];

#ifndef ELBE_HOST_TEST
static elbe_t *elbe_stage = nullptr;
#endif

/*--------------------------------------------------------------------------------------
 *  Small helpers
 *------------------------------------------------------------------------------------*/

static int16_t to_cm(float pnp, float zero)
{
  if (isnan(pnp) || isnan(zero)) return ELBE_NONE;
  float c = roundf(pnp + zero);
  if (c < -2000.0f || c > 2000.0f) return ELBE_NONE;
  return (int16_t)c;
}

static int8_t class_of_text(const char *w)
{
  if (!w || !*w) return 0;
  char l[48];
  size_t i = 0;
  for (; w[i] && i < sizeof(l) - 1; i++) l[i] = (char)tolower((unsigned char)w[i]);
  l[i] = '\0';
  if (strstr(l, "sehr schwere")) return 3;
  if (strstr(l, "schwere"))      return 2;
  if (strstr(l, "sturmflut"))    return 1;
  return 0;
}

static int8_t class_of_dev(int dev_cm)
{
  if (dev_cm >= ELBE_SURGE_3) return 3;
  if (dev_cm >= ELBE_SURGE_2) return 2;
  if (dev_cm >= ELBE_SURGE_1) return 1;
  return 0;
}

/*--------------------------------------------------------------------------------------
 *  Derived values: the latest reading, its trend, the coming tides
 *------------------------------------------------------------------------------------*/

/*  Measured where there is a measurement, forecast elsewhere: the curve as the
 *  BSH page draws it. */
static int16_t at(const elbe_t *e, int i)
{
  if (i < 0 || i >= e->n) return ELBE_NONE;
  return (e->meas[i] != ELBE_NONE) ? e->meas[i] : e->fc[i];
}

void elbe_derive(elbe_t *e)
{
  e->now_cm = ELBE_NONE; e->now_t = 0; e->trend_cm = 0;
  e->ext_n = 0; e->peak_cm = ELBE_NONE; e->peak_t = 0; e->surge_class = -1;

  int last = -1;
  for (int i = e->n - 1; i >= 0; i--) {
    if (e->meas[i] != ELBE_NONE) { last = i; break; }
  }
  if (last >= 0) {
    e->now_cm = e->meas[last];
    e->now_t  = e->t0 + (uint32_t)last * ELBE_STEP_S;
    if (last >= 2 && e->meas[last - 2] != ELBE_NONE)
      e->trend_cm = (int16_t)(e->meas[last] - e->meas[last - 2]);
  }

  /*  High and low waters: a value that is the highest (lowest) within two hours
   *  either side. The tide's turning points are four to seven hours apart at
   *  St. Pauli, so two hours finds every one and never two of the same; a plateau
   *  counts once, at its first step, because the step before must be strictly
   *  lower (higher). Only those after the latest measurement are kept - the
   *  page shows what is coming. */
  const int W = 8;
  int start = (last >= 0) ? last + 1 : 0;
  for (int i = (start > W ? start : W); i + W < e->n && e->ext_n < ELBE_MAX_EXT; i++) {
    int16_t v = at(e, i);
    if (v == ELBE_NONE || at(e, i - 1) == ELBE_NONE) continue;

    bool is_max = v > at(e, i - 1), is_min = v < at(e, i - 1), ok = true;
    for (int k = i - W; k <= i + W && ok; k++) {
      int16_t w = at(e, k);
      if (w == ELBE_NONE) { ok = false; break; }
      if (w > v) is_max = false;
      if (w < v) is_min = false;
    }
    if (!ok || (!is_max && !is_min)) continue;

    /*  High and low water must alternate. Two of a kind in a row is a wobble on
     *  a flat stretch (a Baltic gauge, or a forecast with the surge held up), so
     *  keep the more extreme of the two; and a turn of less than 30 cm against
     *  the previous one is not a tide either. */
    if (e->ext_n) {
      elbe_ext_t &p = e->ext[e->ext_n - 1];
      if (p.high == is_max) {
        if (is_max ? v > p.cm : v < p.cm) { p.t = e->t0 + (uint32_t)i * ELBE_STEP_S; p.cm = v; }
        continue;
      }
      if (abs(v - p.cm) < 30) continue;
    }

    elbe_ext_t &x = e->ext[e->ext_n++];
    x.t = e->t0 + (uint32_t)i * ELBE_STEP_S;
    x.cm = v;
    x.high = is_max;
  }

  for (int k = 0; k < e->ext_n; k++) {
    if (e->ext[k].high && (e->peak_cm == ELBE_NONE || e->ext[k].cm > e->peak_cm)) {
      e->peak_cm = e->ext[k].cm;
      e->peak_t  = e->ext[k].t;
    }
  }

  if (e->peak_cm != ELBE_NONE && e->mhw_cm != ELBE_NONE)
    e->surge_class = class_of_dev(e->peak_cm - e->mhw_cm);
}

/*--------------------------------------------------------------------------------------
 *  Parse
 *------------------------------------------------------------------------------------*/

bool elbe_parse(JsonDocument &doc, elbe_t *e, char *err, size_t errlen)
{
  JsonObjectConst p = doc["properties"];
  JsonArrayConst  c = p["curve"];
  if (p.isNull() || c.isNull() || c.size() == 0) {
    snprintf(err, errlen, "no curve in the reply");
    return false;
  }

  /*  The API sends its numbers as strings: json_num(). */
  const float zero = json_num(p["gaugezero_relative_to_nhn"]);
  if (isnan(zero)) {
    snprintf(err, errlen, "no gauge zero in the reply");
    return false;
  }

  memset(e, 0, sizeof(*e));
  strlcpy(e->label,   p["gauge_label"] | "", sizeof(e->label));
  strlcpy(e->warning, p["official_warning_level_region"] | "", sizeof(e->warning));
  e->official_class = class_of_text(e->warning);
  e->mhw_cm = to_cm(json_num(p["mean_high_water"]), zero);
  e->forecast_run = iso_time(p["automated_curveforecast_timestamp"] | (const char *)nullptr);

  for (int i = 0; i < ELBE_MAX_PTS; i++) e->meas[i] = e->fc[i] = ELBE_NONE;

  /*  The curve should already be in 15-minute order, but each value is placed by
   *  its own time stamp, so a gap or a doubled step cannot shift the rest. */
  for (JsonObjectConst o : c) {
    uint32_t t = iso_time(o["timestamp"] | (const char *)nullptr);
    if (!t) continue;
    if (!e->t0) e->t0 = t;
    if (t < e->t0) continue;
    uint32_t i = (t - e->t0 + ELBE_STEP_S / 2) / ELBE_STEP_S;
    if (i >= ELBE_MAX_PTS) continue;
    int16_t m = to_cm(json_num(o["measurement"]), zero);
    int16_t f = to_cm(json_num(o["automated_curve_forecast"]), zero);
    if (m != ELBE_NONE) e->meas[i] = m;
    if (f != ELBE_NONE) e->fc[i]   = f;
    if (i + 1 > e->n) e->n = (uint16_t)(i + 1);
  }
  if (e->n < 8) {
    snprintf(err, errlen, "only %u values in the reply", (unsigned)e->n);
    return false;
  }

  elbe_derive(e);
  e->valid = true;
  return true;
}

/*--------------------------------------------------------------------------------------
 *  Public helpers
 *------------------------------------------------------------------------------------*/

int8_t elbe_class(const elbe_t *e)
{
  if (!e || !e->valid) return -1;
  int8_t c = e->surge_class;
  if (e->official_class > c) c = e->official_class;
  return c;
}

const char *elbe_class_name(int8_t c)
{
  switch (c) {
    case 0:  return L("keine Sturmflut",        "no storm surge");
    case 1:  return L("Sturmflut",              "storm surge");
    case 2:  return L("schwere Sturmflut",      "severe storm surge");
    case 3:  return L("sehr schwere Sturmflut", "very severe storm surge");
    default: return "--";
  }
}

void elbe_fmt_m(int16_t cm, char *buf, size_t len)
{
  if (cm == ELBE_NONE) { snprintf(buf, len, "--"); return; }
  int a = cm < 0 ? -cm : cm;
  snprintf(buf, len, "%c%d.%02d", cm < 0 ? '-' : '+', a / 100, a % 100);
}

/*--------------------------------------------------------------------------------------
 *  Fetch
 *------------------------------------------------------------------------------------*/

#ifndef ELBE_HOST_TEST

/*  The whole reply is collected before it is parsed, in PSRAM, given back straight after.
 *  106 kB for 400 steps at the end of 2026; there is room for a longer one. */
#define ELBE_BUF_MAX   (192 * 1024)
#define ELBE_LIKELY    (120 * 1024)

bool elbe_begin(void)
{
  if (elbe_data) return true;
  elbe_data  = (elbe_t *)heap_caps_calloc(1, sizeof(elbe_t), MALLOC_CAP_SPIRAM);
  elbe_stage = (elbe_t *)heap_caps_calloc(1, sizeof(elbe_t), MALLOC_CAP_SPIRAM);
  if (!elbe_data || !elbe_stage) {
    Log.println("elbe: no PSRAM for the buffers");
    return false;
  }
  return true;
}

bool elbe_fetch(SemaphoreHandle_t mux)
{
  if (!elbe_data || !elbe_stage) {
    snprintf(elbe_msg, sizeof(elbe_msg), "no buffers");
    return false;
  }
  if (!cfg.elbe_station[0]) {
    snprintf(elbe_msg, sizeof(elbe_msg), L("kein Pegel eingestellt", "no gauge set"));
    return false;
  }
  char url[200], err[64];
  snprintf(url, sizeof(url), ELBE_URL_FMT, cfg.elbe_station);

  /*  The whole body first, not a streamed parse: the BSH server sends this reply in a
   *  way the streaming parser takes for its end ("IncompleteInput"), and with the body in
   *  hand a failure can at least say how much arrived. */
  NetReply r;
  NetGet   g = { "elbe", ELBE_BUF_MAX, 10000, "application/geo+json, application/json" };
  g.likely = ELBE_LIKELY;
  if (!net_get(g, url, r, err, sizeof(err))) {
    if (r.code == 404)
      snprintf(elbe_msg, sizeof(elbe_msg), L("Pegel \"%s\" unbekannt", "gauge \"%s\" unknown"),
               cfg.elbe_station);
    else
      strlcpy(elbe_msg, err, sizeof(elbe_msg));
    return false;
  }

  PSRAM_DOC(filter);
  JsonObject   fp = filter["properties"].to<JsonObject>();
  fp["gauge_label"]                       = true;
  fp["official_warning_level_region"]     = true;
  fp["gaugezero_relative_to_nhn"]         = true;
  fp["mean_high_water"]                   = true;
  fp["automated_curveforecast_timestamp"] = true;
  JsonObject fc = fp["curve"].add<JsonObject>();
  fc["timestamp"]                = true;
  fc["measurement"]              = true;
  fc["automated_curve_forecast"] = true;

  PSRAM_DOC(doc);
  DeserializationError de =
      deserializeJson(doc, (const char *)r.data, r.len, DeserializationOption::Filter(filter));

  if (de != DeserializationError::Ok) {
    snprintf(elbe_msg, sizeof(elbe_msg), "JSON: %s (%u bytes)", de.c_str(), (unsigned)r.len);
    /*  The start and the end of what arrived, so the log shows what it was. */
    char head[81], tail[81];
    snprintf(head, sizeof(head), "%.80s", r.data);
    snprintf(tail, sizeof(tail), "%.80s", r.data + (r.len > 80 ? r.len - 80 : 0));
    for (char *c = head; *c; c++) if (*c < ' ') *c = ' ';
    for (char *c = tail; *c; c++) if (*c < ' ') *c = ' ';
    Log.printf("[elbe] %s\n  start: %s\n  end:   %s\n", elbe_msg, head, tail);
    return false;
  }
  r.drop();

  if (!elbe_parse(doc, elbe_stage, err, sizeof(err))) {
    strlcpy(elbe_msg, err, sizeof(elbe_msg));
    return false;
  }
  elbe_stage->fetched = (uint32_t)time(nullptr);

  if (xSemaphoreTake(mux, pdMS_TO_TICKS(500)) != pdTRUE) {
    snprintf(elbe_msg, sizeof(elbe_msg), "busy");
    return false;
  }
  memcpy(elbe_data, elbe_stage, sizeof(elbe_t));
  xSemaphoreGive(mux);

  elbe_msg[0] = '\0';
  char nb[12];
  elbe_fmt_m(elbe_stage->now_cm, nb, sizeof(nb));
  Log.printf("[elbe] %s %s m NHN, %u steps, %u tides ahead, class %d (BSH: %s)\n",
             elbe_stage->label, nb, (unsigned)elbe_stage->n,
             (unsigned)elbe_stage->ext_n, (int)elbe_class(elbe_stage),
             elbe_stage->warning);
  return true;
}

#endif /* ELBE_HOST_TEST */

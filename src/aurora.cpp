/*======================================================================================
 *  aurora — see include/aurora.h
 *====================================================================================*/
#include "aurora.h"
#include "settings.h"

#ifndef AURORA_HOST_TEST
#include "logring.h"
#include "net_get.h"
#include <esp_heap_caps.h>
#endif

#include "iso_time.h"
#include "psram_json.h"

#include <math.h>
#include <string.h>
#include <stdlib.h>

#define AURORA_URL \
  "https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json"

aurora_t *aurora_data = nullptr;
char      aurora_msg[64];

#ifndef AURORA_HOST_TEST
static aurora_t *aurora_stage = nullptr;
#endif

/*--------------------------------------------------------------------------------------
 *  Helpers
 *------------------------------------------------------------------------------------*/
static uint8_t kind_of(const char *k)
{
  if (!k) return AK_PREDICTED;
  if (!strcmp(k, "observed"))  return AK_OBSERVED;
  if (!strcmp(k, "estimated")) return AK_ESTIMATED;
  return AK_PREDICTED;
}

/*--------------------------------------------------------------------------------------
 *  The sun
 *
 *  The low-precision formulae of the Astronomical Almanac: good to about 0.01
 *  degree in declination, which is plenty for deciding whether it is dark.
 *------------------------------------------------------------------------------------*/
float sun_elevation_deg(uint32_t t, float lat, float lon)
{
  const double rad = M_PI / 180.0;
  const double d   = (double)t / 86400.0 - 10957.5;          /* days since J2000.0 */
  const double g   = fmod(357.529 + 0.98560028 * d, 360.0) * rad;
  const double q   = fmod(280.459 + 0.98564736 * d, 360.0);
  const double L   = (q + 1.915 * sin(g) + 0.020 * sin(2 * g)) * rad;
  const double e   = (23.439 - 0.00000036 * d) * rad;
  const double ra  = atan2(cos(e) * sin(L), cos(L));
  const double dec = asin(sin(e) * sin(L));
  const double gmst = fmod(18.697374558 + 24.06570982441908 * d, 24.0);
  const double ha  = (gmst * 15.0 + lon) * rad - ra;
  const double la  = lat * rad;
  return (float)(asin(sin(la) * sin(dec) + cos(la) * cos(dec) * cos(ha)) / rad);
}

/*--------------------------------------------------------------------------------------
 *  Parse
 *------------------------------------------------------------------------------------*/
bool aurora_parse(JsonDocument &doc, aurora_t *a, char *err, size_t errlen)
{
  JsonArrayConst rows = doc.as<JsonArrayConst>();
  if (rows.isNull() || rows.size() == 0) {
    snprintf(err, errlen, "no rows in the reply");
    return false;
  }
  memset(a, 0, sizeof(*a));

  for (JsonVariantConst r : rows) {
    const char *tt = nullptr, *kd = nullptr;
    float kp = NAN;
    if (r.is<JsonObjectConst>()) {                 /* the format since March 2026 */
      tt = r["time_tag"] | (const char *)nullptr;
      kp = json_num(r["kp"]);                      /* quoted before March 2026   */
      kd = r["observed"] | (const char *)nullptr;
    }
    else if (r.is<JsonArrayConst>()) {             /* the older array of arrays   */
      tt = r[0] | (const char *)nullptr;
      kp = json_num(r[1]);                           /* NAN for the header row      */
      kd = r[2] | (const char *)nullptr;
    }
    uint32_t t = iso_time(tt);
    if (!t || isnan(kp) || kp < 0.0f || kp > 9.5f) continue;

    /*  Keep the newest AURORA_MAX_SLOTS: drop the oldest observed slot when full. */
    if (a->n == AURORA_MAX_SLOTS) {
      memmove(&a->s[0], &a->s[1], sizeof(a->s[0]) * (AURORA_MAX_SLOTS - 1));
      a->n--;
    }
    a->s[a->n].t    = t;
    a->s[a->n].kp   = kp;
    a->s[a->n].kind = kind_of(kd);
    a->n++;
  }
  if (a->n < 2) {
    snprintf(err, errlen, "only %u usable rows", (unsigned)a->n);
    return false;
  }
  a->valid = true;
  return true;
}

/*--------------------------------------------------------------------------------------
 *  Evaluate
 *------------------------------------------------------------------------------------*/
void aurora_night(uint32_t now, float lat, float lon, aurora_view_t *v)
{
  memset(v, 0, sizeof(*v));
  if (now < 1600000000UL) return;

  /*  In five-minute steps. */
  const uint32_t step = 300;
  v->dark_now = sun_elevation_deg(now, lat, lon) < AURORA_TWILIGHT;
  uint32_t t = now;
  if (!v->dark_now) {
    while (t < now + 30UL * 3600UL && sun_elevation_deg(t, lat, lon) >= AURORA_TWILIGHT) t += step;
  }
  v->dark_from = t;
  while (t < v->dark_from + 24UL * 3600UL && sun_elevation_deg(t, lat, lon) < AURORA_TWILIGHT) t += step;
  v->dark_to = t;
  /*  Around midsummer Hamburg's sun hardly gets 12 degrees down; no window then. */
  if (v->dark_to <= v->dark_from) v->dark_to = v->dark_from;
}

void aurora_eval(const aurora_t *a, uint32_t now, float clouds_now, const uint32_t *hour_t,
                 const float *hour_clouds, int hours, aurora_view_t *v)
{
  v->kp_now = v->kp_night = NAN;
  v->clouds_now = clouds_now;
  v->clouds_night = NAN;
  v->level = -1;
  if (!a || !a->valid || !v->dark_from) return;

  /*----- Kp now and the highest Kp in the window --------------------------------*/
  for (int i = 0; i < a->n; i++) {
    const aurora_slot_t &s = a->s[i];
    if (s.t <= now && now < s.t + AURORA_SLOT_S) {
      v->kp_now = s.kp; v->kp_now_kind = s.kind;
    }
    if (s.t < v->dark_to && s.t + AURORA_SLOT_S > v->dark_from) {
      if (isnan(v->kp_night) || s.kp > v->kp_night) {
        v->kp_night = s.kp; v->kp_night_t = s.t; v->kp_night_kind = s.kind;
      }
    }
  }
  /*  No slot for this very moment (an old file): the latest measured one. */
  if (isnan(v->kp_now)) {
    for (int i = a->n - 1; i >= 0; i--) {
      if (a->s[i].kind != AK_PREDICTED && a->s[i].t <= now) {
        v->kp_now = a->s[i].kp; v->kp_now_kind = a->s[i].kind; break;
      }
    }
  }

  const float k = isnan(v->kp_night) ? (v->dark_now ? v->kp_now : NAN) : v->kp_night;
  if (isnan(k))                       v->level = 0;
  else if (k >= AURORA_KP_LIKELY)     v->level = 2;
  else if (k >= AURORA_KP_POSSIBLE)   v->level = 1;
  else                                v->level = 0;

  /*----- clouds over the window -------------------------------------------------*/
  float sum = 0; int cnt = 0;
  for (int i = 0; i < hours; i++) {
    if (isnan(hour_clouds[i])) continue;
    if (hour_t[i] + 3600 > v->dark_from && hour_t[i] < v->dark_to) { sum += hour_clouds[i]; cnt++; }
  }
  if (cnt) v->clouds_night = sum / cnt;

  v->visible_now = v->dark_now && !isnan(v->kp_now) && v->kp_now >= AURORA_KP_POSSIBLE &&
                   !(clouds_now >= AURORA_OVERCAST);
  v->valid = true;
}

const char *aurora_kind_name(uint8_t kind)
{
  switch (kind) {
    case AK_OBSERVED:  return L("gemessen", "observed");
    case AK_ESTIMATED: return L("geschätzt", "estimated");
    default:           return L("vorhergesagt", "predicted");
  }
}

const char *aurora_level_name(int8_t level)
{
  switch (level) {
    case 2:  return L("gute Chancen", "good chances");
    case 1:  return L("möglich", "possible");
    case 0:  return L("nicht zu erwarten", "not expected");
    default: return "--";
  }
}

const char *aurora_g_scale(float kp)
{
  if (isnan(kp) || kp < 5.0f) return "";
  if (kp >= 9.0f) return "G5";
  if (kp >= 8.0f) return "G4";
  if (kp >= 7.0f) return "G3";
  if (kp >= 6.0f) return "G2";
  return "G1";
}

/*--------------------------------------------------------------------------------------
 *  Fetch
 *------------------------------------------------------------------------------------*/
#ifndef AURORA_HOST_TEST

/*  The file is about 8 kB; collected whole and then parsed, as for the BSH reply,
 *  so a server that sends it chunked or keeps the connection open costs nothing. */
#define AURORA_BUF_MAX (48 * 1024)

bool aurora_begin(void)
{
  if (aurora_data) return true;
  aurora_data  = (aurora_t *)heap_caps_calloc(1, sizeof(aurora_t), MALLOC_CAP_SPIRAM);
  aurora_stage = (aurora_t *)heap_caps_calloc(1, sizeof(aurora_t), MALLOC_CAP_SPIRAM);
  return aurora_data && aurora_stage;
}

bool aurora_fetch(SemaphoreHandle_t mux)
{
  if (!aurora_data || !aurora_stage) { snprintf(aurora_msg, sizeof(aurora_msg), "no buffers"); return false; }

  NetReply r;
  if (!net_get({ "aurora", AURORA_BUF_MAX, 10000 }, AURORA_URL, r, aurora_msg, sizeof(aurora_msg))) return false;
  PSRAM_DOC(doc);
  DeserializationError de = deserializeJson(doc, (const char *)r.data, r.len);
  r.drop();
  if (de != DeserializationError::Ok) {
    snprintf(aurora_msg, sizeof(aurora_msg), "JSON: %s", de.c_str());
    return false;
  }
  char err[64] = "";
  if (!aurora_parse(doc, aurora_stage, err, sizeof(err))) {
    strlcpy(aurora_msg, err, sizeof(aurora_msg));
    return false;
  }
  aurora_stage->fetched = (uint32_t)time(nullptr);

  if (xSemaphoreTake(mux, pdMS_TO_TICKS(500)) != pdTRUE) { snprintf(aurora_msg, sizeof(aurora_msg), "busy"); return false; }
  memcpy(aurora_data, aurora_stage, sizeof(aurora_t));
  xSemaphoreGive(mux);
  aurora_msg[0] = '\0';

  float kmax = 0;
  for (int i = 0; i < aurora_stage->n; i++)
    if (aurora_stage->s[i].kind == AK_PREDICTED && aurora_stage->s[i].kp > kmax) kmax = aurora_stage->s[i].kp;
  Log.printf("[aurora] %u slots, highest predicted Kp %.2f\n", (unsigned)aurora_stage->n, kmax);
  return true;
}

#endif /* AURORA_HOST_TEST */

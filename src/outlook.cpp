/*======================================================================================
 *  outlook — the rules behind the two symbols of rain and frost; see outlook.h
 *====================================================================================*/
#include <Arduino.h>
#include "outlook.h"
#include "aurora.h"                        /* sun_elevation_deg() */

#define OL_MIN_MINUTES   10                /* a shorter minute forecast says nothing */

/*  The rain of the hours that have gone by, newest over oldest. */
static struct { uint32_t dt; float mm; } ol_past[8];

void outlook_note_hour(uint32_t dt, float mm)
{
  int at = 0;
  for (int i = 0; i < 8; i++) {
    if (ol_past[i].dt == dt) { at = i; break; }
    if (ol_past[i].dt < ol_past[at].dt) at = i;
  }
  ol_past[at].dt = dt;
  ol_past[at].mm = mm;
}

bool outlook_wet(const ow_hour_t &h)
{
  return h.precip >= OL_WET_MM && h.pop >= OL_WET_POP;
}

static bool is_storm(const ow_hour_t &h)
{
  return h.id >= 200 && h.id < 300 && h.pop >= OL_WET_POP;
}

static uint8_t fall_of(uint32_t id)
{
  if (id >= 611 && id <= 616) return OL_FALL_SLEET;
  return id >= 600 && id < 700 ? OL_FALL_SNOW : OL_FALL_RAIN;
}

/*  The hour `t` falls into, or -1. */
static int hour_at(const ow_hour_t *h, int n, uint32_t t)
{
  for (int i = 0; i < n; i++)
    if (h[i].dt <= t && t < h[i].dt + 3600) return i;
  return -1;
}

float outlook_rate(uint32_t now, const ow_hour_t *h, int n, const float *m, int mn)
{
  if (mn >= OL_MIN_MINUTES) {
    const float most = max(m[0], max(m[1], m[2]));
    return most >= OL_WET_MMH ? most : 0;
  }
  const int cur = hour_at(h, n, now);
  return cur >= 0 && outlook_wet(h[cur]) ? h[cur].precip : 0;
}

/*  From `from` on, the first moment at which the hours are wet (or dry); 0 if that does
 *  not come before `until`. Of the hour `from` falls into, the part before it is known
 *  from the minutes already; the rest counts if it is half an hour or more. */
static uint32_t hours_turn(const ow_hour_t *h, int n, uint32_t from, uint32_t until, bool wet)
{
  for (int i = 0; i < n && h[i].dt < until; i++) {
    const uint32_t end = h[i].dt + 3600;
    if (end <= from || outlook_wet(h[i]) != wet) continue;
    if (h[i].dt >= from)    return h[i].dt;
    if (end - from >= 1800) return (from + 299) / 300 * 300;
  }
  return 0;
}

static void eval_rain(uint32_t now, const ow_hour_t *h, int n, const float *m, int mn, outlook_t *o)
{
  const uint32_t until = now + OL_AHEAD_S, m0 = now / 60 * 60;
  const int      cur   = hour_at(h, n, now);
  uint32_t       from  = now;                  /* nothing is known before it */
  bool           wet;

  if (mn >= OL_MIN_MINUTES) {
    wet  = outlook_rate(now, h, n, m, mn) > 0;
    from = m0 + (uint32_t)mn * 60;
    if (wet) {
      for (int i = 0, dry = 0; i < mn; i++) {
        dry = m[i] >= OL_WET_MMH ? 0 : dry + 1;
        if (dry == OL_SHOWER_GAP) { o->rain_t = m0 + (uint32_t)(i + 1 - dry) * 60; break; }
      }
    }
    else {
      for (int i = 0; i < mn; i++)
        if (m[i] >= OL_WET_MMH) { o->rain_t = m0 + (uint32_t)i * 60; break; }
    }
  }
  else {
    if (cur < 0) return;                       /* neither minutes nor hours */
    wet = outlook_wet(h[cur]);
  }

  if (!o->rain_t) o->rain_t = hours_turn(h, n, from, until, !wet);
  if (wet)                                   o->rain = OL_RAIN_NOW;
  else if (o->rain_t)                        o->rain = o->rain_t < now + 3600 ? OL_RAIN_SOON : OL_RAIN_LATER;
  else if (n && h[n - 1].dt + 3600 >= until) o->rain = OL_RAIN_NONE;
  else                                       return;         /* the forecast does not reach that far */

  const int at = wet ? cur : hour_at(h, n, o->rain_t);
  o->here = wet;
  o->code = at >= 0 ? (uint16_t)h[at].id : 0;
  o->fall = fall_of(o->code);
  if (o->rain == OL_RAIN_NONE) o->rain_t = hours_turn(h, n, until, UINT32_MAX, true);

  for (int i = 0; i < n && h[i].dt < now + OL_STORM_S; i++) {
    if (h[i].dt + 3600 <= now || !is_storm(h[i])) continue;
    o->rain   = OL_RAIN_STORM;
    o->code   = (uint16_t)h[i].id;
    o->fall   = OL_FALL_RAIN;
    o->rain_t = h[i].dt;
    o->here   = h[i].dt <= now;
    if (o->here) {                             /* when it has gone */
      while (i < n && is_storm(h[i])) i++;
      o->rain_t = i < n ? h[i].dt : 0;
    }
    break;
  }
}

/*  Rain and snow of the hours before h[i] that keep the road wet. */
static float wet_road(const ow_hour_t *h, int i)
{
  const uint32_t t = h[i].dt;
  float mm = 0;
  for (int k = 0; k < i; k++)
    if (h[k].dt + OL_WET_ROAD_S >= t && h[k].pop >= OL_WET_POP) mm += h[k].precip;
  for (const auto &p : ol_past)
    if (p.dt && p.dt < h[0].dt && p.dt + OL_WET_ROAD_S >= t) mm += p.mm;
  return mm;
}

/*  Does a pane frost over in this hour? By day the sun keeps it as warm as the air. */
static bool pane_freezes(const ow_hour_t &h, float lat, float lon)
{
  if (isnan(h.clouds) || isnan(h.wind_speed) || isnan(h.dew_point)) return false;
  const float calm = h.wind_speed < OL_PANE_WIND ? 1.0f - h.wind_speed / OL_PANE_WIND : 0.0f;
  float pane = h.temp - OL_PANE_DROP * (1.0f - h.clouds / 100.0f) * calm;
  if (pane > 0 || pane > h.dew_point) return false;
  if (pane < h.temp && sun_elevation_deg(h.dt + 1800, lat, lon) > 0) pane = h.temp;
  return pane <= 0 && pane <= h.dew_point;
}

static int local_hour(uint32_t t)
{
  struct tm lt;
  time_t    tt = (time_t)t;
  localtime_r(&tt, &lt);
  return lt.tm_hour;
}

static void eval_cold(uint32_t now, float lat, float lon, const ow_hour_t *h, int n, outlook_t *o)
{
  const int hour = local_hour(now);
  o->night = hour >= OL_NIGHT_FROM || hour < OL_NIGHT_TO;
  const int stop = o->night ? OL_NIGHT_TO : OL_DAY_TO;
  bool      ice  = false;

  for (int i = 0; i < n; i++) {
    const ow_hour_t &x = h[i];
    if (x.dt + 3600 <= now || isnan(x.temp)) continue;
    if (local_hour(x.dt) == stop || x.dt > now + 24UL * 3600UL) break;

    if (isnan(o->t_min) || x.temp < o->t_min) { o->t_min = x.temp; o->t_min_t = x.dt; }

    uint8_t c = OL_COLD_NONE;
    if (x.id == 511 && x.pop >= OL_WET_POP)                                             c = OL_COLD_ICE;
    else if (x.temp <= OL_SLIP_T && x.precip >= OL_SLIP_MM && x.pop >= OL_WET_POP)      c = OL_COLD_SLIPPERY;
    else if (x.temp <= 0 && wet_road(h, i) >= OL_WET_ROAD_MM)                           c = OL_COLD_SLIPPERY;
    else if (o->night && pane_freezes(x, lat, lon))                                     c = OL_COLD_SCRAPE;
    else if (o->night && x.temp <= 0)                                                   c = OL_COLD_FROST;

    /*  The time goes with the symbol: freezing rain before any other slippery hour. */
    if (c == OL_COLD_ICE && !ice)                        { ice = true; o->cold_t = x.dt; }
    else if (c == OL_COLD_SLIPPERY && !o->cold_t)        o->cold_t = x.dt;
    if (c > o->cold) o->cold = c;
  }
}

void outlook_eval(uint32_t now, float lat, float lon, const ow_hour_t *h, int n,
                  const float *min, int min_n, outlook_t *o)
{
  memset(o, 0, sizeof(*o));
  o->t_min = NAN;
  eval_rain(now, h, n, min, min_n, o);
  eval_cold(now, lat, lon, h, n, o);
}

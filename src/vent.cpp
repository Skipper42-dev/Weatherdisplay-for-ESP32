/*======================================================================================
 *  vent — ventilation advice, airing detection and the ventilation window
 *
 *  vent_eval() is the advice itself and is also used by the web server and MQTT;
 *  everything else here runs on ui_task. The window opens from a tap on the
 *  indoor readings of the weather page while the window symbol shows, and stays until the next tap.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "climate_log.h"

/*  While the window is open it is redrawn this often, so that the readings and the
 *  airing progress keep moving. */
#define VENT_REFRESH_MS     (10UL * 1000UL)

volatile bool vent_open = false;

/*  The CO2 band against the two limits of the settings. */
int co2_level(float ppm)
{
  if (isnan(ppm))                  return -1;
  if (ppm >= (float)cfg.co2_alarm) return 2;
  if (ppm >= (float)cfg.co2_warn)  return 1;
  return 0;
}

/*  How long to air: the usual "Stosslueften" guidance goes from five minutes in
 *  midwinter to 25 in summer, because the colder the air outside, the faster it
 *  replaces the air inside. The outdoor temperature is the better handle on that
 *  than the calendar. */
static uint8_t vent_minutes(float t_out)
{
  if (isnan(t_out))  return 10;
  if (t_out <  0.0f) return 5;
  if (t_out < 10.0f) return 10;
  if (t_out < 15.0f) return 15;
  if (t_out < 20.0f) return 20;
  return 25;
}

/*  CO2 first: stale air is a reason to open the window whatever that does to the
 *  humidity. Below the CO2 limits - or without a CO2 sensor - the humidity decides,
 *  and only when the room needs something: drying above VENT_RH_HIGH, short bursts
 *  below VENT_RH_LOW. The comparison is in absolute humidity, because that is what
 *  says whether the air outside is drier; cold air at 90 % holds far less water
 *  than warm air at 50 %. The 0.5 g/m3 dead band keeps the verdict from flickering
 *  within measurement noise. */
vent_t vent_eval(float t_in, float rh_in, float t_out, float rh_out, float co2)
{
  vent_t v = { VENT_NA, 0 };
  const uint8_t m = vent_minutes(t_out);

  switch (co2_level(co2)) {
    case 2: v.level = VENT_CO2_ALARM; v.minutes = m; return v;
    case 1: v.level = VENT_CO2_WARN;  v.minutes = m; return v;
    default: break;
  }

  const float ah_in  = abs_humidity_gm3(t_in,  rh_in);
  const float ah_out = abs_humidity_gm3(t_out, rh_out);
  if (isnan(ah_in) || isnan(ah_out)) return v;

  if (rh_in > VENT_RH_HIGH) {
    if (ah_out < ah_in - 0.5f) { v.level = VENT_DRY; v.minutes = m; }
    else if (ah_out > ah_in + 0.5f) v.level = VENT_HUMIDIFIES;
    else                            v.level = VENT_NONE;
  }
  else if (rh_in < VENT_RH_LOW && ah_out < ah_in - 0.5f) {
    v.level = VENT_ROOM_DRY;
  }
  else {
    v.level = VENT_NONE;
  }
  return v;
}

/*  The advice for what the sensors read now. */
vent_t vent_now(void)
{
  return vent_eval(bme_var.temperature, bme_var.humidity,
                   ow_have ? ow_var.temperature : NAN,
                   ow_have ? ow_var.humidity    : NAN, in_co2);
}

const char *vent_text(const vent_t &v, char *buf, size_t len)
{
  const char *t;
  switch (v.level) {
    case VENT_CO2_ALARM:  t = L("Lüften! CO2 hoch",  "Air out! CO2 high"); break;
    case VENT_CO2_WARN:   t = L("Lüften, CO2",       "Air out, CO2");      break;
    case VENT_DRY:        t = L("Lüften trocknet",   "Airing dries");      break;
    case VENT_HUMIDIFIES: t = L("Lüften befeuchtet", "Airing humidifies"); break;
    case VENT_ROOM_DRY:   t = L("Kurz lüften: trocken", "Air briefly: dry"); break;
    case VENT_NONE:       t = L("Kein Lüftbedarf",   "No need to air");    break;
    default:              t = "--";                                        break;
  }
  if (v.minutes) snprintf(buf, len, "%s · %u min", t, (unsigned)v.minutes);
  else           snprintf(buf, len, "%s", t);
  return buf;
}

/*  One colour scheme for the advice, wherever it is drawn: green when airing
 *  helps, amber and red for the two CO2 limits, amber for "it would make the room
 *  more humid", grey for everything that needs no action. */
uint16_t vent_colour(const vent_t &v)
{
  switch (v.level) {
    case VENT_DRY:        return COL_GREEN;
    case VENT_CO2_WARN:   return COL_AMBER;
    case VENT_CO2_ALARM:  return COL_RED;
    case VENT_HUMIDIFIES: return COL_AMBER;
    default:              return COL_GREY;
  }
}

/*--------------------------------------------------------------------------------------
 *  Airing detection, for the progress shown in the ventilation window
 *
 *  Nobody tells the display that a window is open, so it is read off the sensors:
 *  every 30 seconds the readings go into a half-hour ring, and an airing has
 *  started when the CO2 has fallen well below its maximum of the last ten minutes
 *  and is still falling - or, with no CO2 sensor, when the temperature has. It has
 *  ended when the CO2 climbs again from the lowest point it reached, or the
 *  temperature recovers, because both happen within minutes of closing the window.
 *  A plateau near the outdoor level is NOT an end: that is an open window that has
 *  done its job.
 *
 *  This is a heuristic. A person leaving the room also lowers the CO2, slowly;
 *  the thresholds below ask for a drop that only fresh air brings about.
 *------------------------------------------------------------------------------------*/
#define VT_STEP_S        30
#define VT_N             60                 /* half an hour of samples            */
#define VT_LOOK          20                 /* the maximum is sought over 10 min  */
#define VT_CO2_OUT       420.0f             /* outdoor CO2 the room tends towards */
#define VT_MAX_S         (90UL * 60UL)      /* nobody airs for longer than this   */
#define VT_COLD_DROP     3.0f               /* the room is cooling out            */

typedef struct { uint32_t t; float co2, temp; } vt_sample_t;
static vt_sample_t vt_ring[VT_N];
static int         vt_head = 0, vt_count = 0;
static uint32_t    vt_last = 0;

typedef struct {
  bool     active;
  uint32_t start, end;                       /* end: when the last airing stopped  */
  float    co2_0, temp_0;                    /* at the start                       */
  float    co2_min, temp_min;                /* lowest since the start             */
} airing_t;
static airing_t airing = { false, 0, 0, NAN, NAN, NAN, NAN };

/*  The level airing should bring the CO2 down to before the window is closed:
 *  well under the first limit, but not the outdoor level, which takes long. */
static float vent_co2_target(void)
{
  float t = (float)cfg.co2_warn - 400.0f;
  return t < 550.0f ? 550.0f : t;
}

static const vt_sample_t *vt_back(int k)        /* k = 0: the newest */
{
  if (k >= vt_count) return nullptr;
  return &vt_ring[(vt_head - 1 - k + VT_N) % VT_N];
}

void vent_track_tick(uint32_t now)
{
  if (now < 1600000000UL || (now - vt_last) < VT_STEP_S) return;
  vt_last = now;
  const float co2 = in_co2, temp = bme_var.temperature;
  vt_ring[vt_head] = { now, co2, temp };
  vt_head = (vt_head + 1) % VT_N;
  if (vt_count < VT_N) vt_count++;

  const vt_sample_t *two = vt_back(2);             /* a minute ago */
  if (!airing.active) {
    if (!two) return;
    /*  the highest point of the last ten minutes */
    const vt_sample_t *pk = nullptr;
    const bool by_co2 = !isnan(co2);
    for (int k = 0; k < VT_LOOK && k < vt_count; k++) {
      const vt_sample_t *p = vt_back(k);
      const float v = by_co2 ? p->co2 : p->temp;
      if (isnan(v)) continue;
      if (!pk || v > (by_co2 ? pk->co2 : pk->temp)) pk = p;
    }
    if (!pk) return;
    bool start = false;
    if (by_co2 && !isnan(two->co2)) {
      const float need = fmaxf(100.0f, 0.15f * (pk->co2 - VT_CO2_OUT));
      start = co2 <= pk->co2 - need && co2 < two->co2 - 10.0f;
    }
    else if (!by_co2 && !isnan(temp) && !isnan(two->temp)) {
      start = temp <= pk->temp - 0.7f && temp < two->temp - 0.1f;
    }
    if (start) {
      /*  The window opened at the LAST sample still near the peak, not at the
       *  peak itself: sensor noise puts that a few minutes too early, and the
       *  estimate of the time left is built on this moment. */
      const float tol = by_co2 ? 30.0f : 0.15f;
      const float pv  = by_co2 ? pk->co2 : pk->temp;
      for (int k = 0; k < VT_LOOK && k < vt_count; k++) {
        const vt_sample_t *p = vt_back(k);
        const float v = by_co2 ? p->co2 : p->temp;
        if (!isnan(v) && v >= pv - tol) { pk = p; break; }
      }
      airing.active   = true;
      airing.start    = pk->t;
      airing.co2_0    = pk->co2;
      airing.temp_0   = pk->temp;
      airing.co2_min  = co2;
      airing.temp_min = temp;
    }
    return;
  }

  if (!isnan(co2)  && (isnan(airing.co2_min)  || co2  < airing.co2_min))  airing.co2_min  = co2;
  if (!isnan(temp) && (isnan(airing.temp_min) || temp < airing.temp_min)) airing.temp_min = temp;
  /*  Closed: the CO2 climbs from its lowest point - or, when the airing cooled the
   *  room noticeably, the temperature recovers. Only then: on a summer day the
   *  air coming in can be the warmer, and a rise means nothing. */
  bool closed = !isnan(co2) && !isnan(airing.co2_min) && co2 >= airing.co2_min + 40.0f;
  if (!isnan(temp) && !isnan(airing.temp_0) && airing.temp_0 - airing.temp_min >= 0.5f &&
      temp >= airing.temp_min + 0.4f)
    closed = true;
  if (closed || now - airing.start > VT_MAX_S) {
    airing.active = false;
    airing.end    = now;
  }
}

/*  Minutes the open window still needs to bring the CO2 to the target, from the
 *  decay seen so far: the room approaches the outdoor level exponentially, so two
 *  points give the time constant. -1 while that cannot be said yet. */
static int vent_co2_minutes_left(uint32_t now)
{
  if (!airing.active || isnan(in_co2) || isnan(airing.co2_0)) return -1;
  const float target = vent_co2_target();
  const float c0 = airing.co2_0 - VT_CO2_OUT, c = in_co2 - VT_CO2_OUT, ct = target - VT_CO2_OUT;
  if (c <= ct) return 0;
  const float dt = (float)(now - airing.start) / 60.0f;
  if (dt < 2.0f || c0 <= c * 1.05f) return -1;
  const float tau = dt / logf(c0 / c);
  const float left = tau * logf(c / ct);
  if (!(left > 0) || left > 120.0f) return -1;
  return (int)ceilf(left);
}

/*--------------------------------------------------------------------------------------
 *  Ventilation details: opened by a tap on the indoor readings while the window symbol is
 *  showing, closed by the next tap. Inside and outside side by side, the last three
 *  hours of whatever the advice rests on, and below them either the reasoning with
 *  the recommendation or - while a window is open - how the airing is going.
 *------------------------------------------------------------------------------------*/
static uint32_t vent_drawn_ms = 0;

void vent_show(void)
{
  vent_open = true;
}

/*  The window outlives a visit to another page; it is redrawn only while the
 *  weather page is on the glass. */
void vent_tick(void)
{
  if (vent_open && page_current == PAGE_WEATHER && page_request == PAGE_WEATHER &&
      (uint32_t)(millis() - vent_drawn_ms) > VENT_REFRESH_MS)
    page_stale[PAGE_WEATHER] = true;
}

/*  The text under the table when no airing is under way: why, and what to do. */
static void vent_reason(const vent_t &v, float rh_in, float ah_in, float ah_out,
                        float co2, char *b, size_t n)
{
  const unsigned m = v.minutes;
  switch (v.level) {
    case VENT_CO2_ALARM:
      snprintf(b, n, L("CO2 über %d ppm: die Luft ist verbraucht, das macht müde und unkonzentriert. "
                       "Jetzt %u min stoßlüften, am besten quer durch gegenüberliegende Fenster.",
                       "CO2 above %d ppm: the air is stale, which makes you tired and unfocused. "
                       "Air out for %u min now, ideally across through opposite windows."),
               (int)cfg.co2_alarm, m);
      break;
    case VENT_CO2_WARN:
      snprintf(b, n, L("CO2 über %d ppm: Zeit für frische Luft. %u min stoßlüften - Fenster weit "
                       "öffnen statt kippen, die Heizung so lange herunterdrehen.",
                       "CO2 above %d ppm: time for fresh air. Air out for %u min with the window "
                       "wide open rather than tilted, and turn the heating down meanwhile."),
               (int)cfg.co2_warn, m);
      break;
    case VENT_DRY:
      snprintf(b, n, L("Raumluft feucht (%.0f %%), draußen enthält die Luft weniger Wasser "
                       "(%.1f statt %.1f g/m³). %u min stoßlüften trocknet den Raum und beugt Schimmel vor.",
                       "Humid room (%.0f %%), and the air outside holds less water "
                       "(%.1f instead of %.1f g/m³). Airing for %u min dries the room and prevents mould."),
               rh_in, ah_out, ah_in, m);
      break;
    case VENT_HUMIDIFIES:
      snprintf(b, n, L("Raumluft feucht (%.0f %%), aber draußen enthält die Luft noch mehr Wasser "
                       "(%.1f statt %.1f g/m³). Lüften würde den Raum befeuchten - besser später.",
                       "Humid room (%.0f %%), but the air outside holds even more water "
                       "(%.1f instead of %.1f g/m³). Airing would make it damper - better later."),
               rh_in, ah_out, ah_in);
      break;
    case VENT_ROOM_DRY:
      snprintf(b, n, L("Raumluft trocken (%.0f %%). Kalte Außenluft trocknet weiter: "
                       "wenn lüften, dann nur kurz, zwei bis drei Minuten.",
                       "Dry room (%.0f %%). Cold outside air dries it further: "
                       "if you air, keep it short, two or three minutes."),
               rh_in);
      break;
    case VENT_NONE:
      snprintf(b, n, "%s", isnan(co2)
               ? L("Kein Lüftbedarf: die Luftfeuchte ist in Ordnung.", "No need to air: the humidity is fine.")
               : L("Kein Lüftbedarf: CO2 und Luftfeuchte sind in Ordnung.", "No need to air: CO2 and humidity are fine."));
      break;
    default:
      snprintf(b, n, "%s", L("Es fehlen Messwerte - innen oder die Außenwerte der Wettervorhersage.",
                             "Readings are missing - indoors, or the outdoor values of the forecast."));
      break;
  }
}

void draw_vent_detail(LvPaint &s)
{
  const uint32_t now = (uint32_t)time(nullptr);
  vent_drawn_ms = millis();

  const float t_in  = bme_var.temperature, rh_in = bme_var.humidity, co2 = in_co2;
  const float t_out = ow_have ? ow_var.temperature : NAN;
  const float rh_out = ow_have ? ow_var.humidity : NAN;
  const float ah_in  = abs_humidity_gm3(t_in, rh_in), ah_out = abs_humidity_gm3(t_out, rh_out);
  const vent_t v = vent_now();
  const uint16_t lc = vent_recommended(v) ? vent_colour(v) : (airing.active ? COL_SKYBLUE : COL_GREY);
  char b[256];

  const int x = SX(16), w = SCREEN_W - 2 * SX(16);
  const int y = SF(24), h = SCREEN_H - SF(24) - SF(12);
  s.fillRect(x, y, w, h, COL_BLACK);
  s.drawRoundRect(x, y, w, h, SF(6), lc);
  s.drawRoundRect(x + 1, y + 1, w - 2, h - 2, SF(6), lc);

  /*----- title: the symbol, the word, the verdict --------------------------------*/
  const int isz = SF(30);
  icon_window_bold(&s, x + SF(10), y + SF(8), isz, isz >= 40 ? 3 : 2, lc);
  const int tx = x + SF(10) + isz + SF(10);
  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_WHITE, COL_BLACK);
  s.drawString(L("Lüften", "Ventilation"), tx, y + SF(8));
  char vt[48];
  s.setTextColor(lc == COL_GREY ? COL_WHITE : lc, COL_BLACK);
  s.drawString(fit_text(s, String(airing.active ? L("Fenster offen", "Window open")
                                               : vent_text(v, vt, sizeof(vt))),
                        x + w - SF(10) - tx), tx, y + SF(8) + ST(1, 2));

  /*----- left: inside and outside, a column each, the unit after them -------------*/
  const int px  = x + SF(12);
  const int ty0 = y + SF(8) + isz + SF(10);
  const int rp  = ST(1, 4);
  const char *lab[5] = { L("Temperatur", "Temperature"), L("rel. Feuchte", "Rel. humidity"),
                         L("abs. Feuchte", "Abs. humidity"), L("Taupunkt", "Dew point"), "CO2" };
  const char *unit[5] = { "°C", "%", "g/m³", "°C", "ppm" };
  int lw = 0, uw = 0;
  for (int i = 0; i < 5; i++) {
    lw = max(lw, (int)s.textWidth(lab[i]));
    uw = max(uw, (int)s.textWidth(unit[i]));
  }
  const char *co2_out = L("ca. 420", "c. 420");
  const int vw  = max(max((int)s.textWidth("8888"), (int)s.textWidth(co2_out)),
                      max((int)s.textWidth(L("innen", "in")), (int)s.textWidth(L("außen", "out"))));
  const int c1  = px + lw + SF(8) + vw;              /* right edges of the two columns */
  const int c2  = c1 + SF(8) + vw;
  const int tw  = c2 + SF(5) + uw - px;
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.setTextDatum(DAT_TR);
  s.drawString(L("innen", "in"), c1, ty0);
  s.drawString(L("außen", "out"), c2, ty0);
  const float vin[5]  = { t_in, rh_in, ah_in, dew_point_c(t_in, rh_in), co2 };
  const float vout[5] = { t_out, rh_out, ah_out, dew_point_c(t_out, rh_out), NAN };
  const int   dp[5]   = { 1, 0, 1, 1, 0 };
  for (int i = 0; i < 5; i++) {
    const int ry = ty0 + (i + 1) * rp;
    if (i == 4 && isnan(co2)) break;                  /* no CO2 sensor: no row */
    s.setTextDatum(DAT_TL);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(lab[i], px, ry);
    s.setTextDatum(DAT_TR);
    uint16_t ci = COL_WHITE;
    if (i == 1 && !isnan(rh_in)) ci = (rh_in > VENT_RH_HIGH || rh_in < VENT_RH_LOW) ? COL_AMBER : COL_WHITE;
    if (i == 4) ci = co2_colour(co2_level(co2));
    s.setTextColor(ci, COL_BLACK);
    s.drawString(isnan(vin[i]) ? String("--") : String(vin[i], dp[i]), c1, ry);
    s.setTextColor(i == 4 ? COL_GREY : COL_WHITE, COL_BLACK);
    if (i == 4) s.drawString(co2_out, c2, ry);
    else        s.drawString(isnan(vout[i]) ? String("--") : String(vout[i], dp[i]), c2, ry);
    s.setTextDatum(DAT_TL);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(unit[i], c2 + SF(5), ry);
  }
  const int tbot = ty0 + 6 * rp;

  /*----- right: the last three hours of what the advice rests on ------------------
   *  CO2 for the CO2 verdicts, and whenever a sensor has it and humidity is not
   *  the point; absolute humidity inside and out otherwise, because that is the
   *  comparison the humidity advice makes. Where the airing began, a blue line. */
  {
    const bool hum = v.level == VENT_DRY || v.level == VENT_HUMIDIFIES || v.level == VENT_ROOM_DRY ||
                     isnan(co2);
    const int  axw = (int)s.textWidth(hum ? "88" : "8888") + SF(4);
    const int  cx0 = px + tw + SF(14) + axw, cx1 = x + w - SF(12);
    const int  cy0 = ty0 + PANEL_FONT_SMALL_H + SF(4), cy1 = tbot - PANEL_FONT_SMALL_H - SF(4);
    const uint32_t span = 3UL * 3600UL, t0 = now - span;
    const clim_ring_t *r = clim_fine();
    const uint16_t n = (r && r->count) ? clim_span_samples(r, span) : 0;
    const uint16_t first = r ? r->count - n : 0;
    auto X = [&](uint32_t t) -> int {
      if (t < t0) t = t0;
      return cx0 + (int)((float)(t - t0) * (float)(cx1 - cx0) / (float)span + 0.5f);
    };
    s.drawRect(cx0, cy0, cx1 - cx0 + 1, cy1 - cy0 + 1, COL_DKGREY);

    /*  the values, newest live reading last */
    float lo = 1e9f, hi = -1e9f;
    int   have = 0;
    auto val = [&](uint16_t i, bool out) -> float {
      if (!hum) return clim_co2(r, i);
      const clim_sample_t *sm = clim_get(r, i);
      if (!sm) return NAN;
      return out ? abs_humidity_gm3(clim_dec_t(sm->t_out), clim_dec_t(sm->h_out))
                 : abs_humidity_gm3(clim_dec_t(sm->t_in),  clim_dec_t(sm->h_in));
    };
    for (uint16_t i = first; i < first + n; i++) {
      for (int o = 0; o < (hum ? 2 : 1); o++) {
        const float vv = val(i, o);
        if (isnan(vv)) continue;
        lo = fminf(lo, vv); hi = fmaxf(hi, vv); have++;
      }
    }
    const float live_in = hum ? ah_in : co2;
    if (!isnan(live_in)) { lo = fminf(lo, live_in); hi = fmaxf(hi, live_in); have++; }
    if (hum && !isnan(ah_out)) { lo = fminf(lo, ah_out); hi = fmaxf(hi, ah_out); }

    s.setTextColor(COL_GREY, COL_BLACK);
    if (have < 2) {
      s.setTextDatum(DAT_MC);
      s.drawString(L("keine Daten", "no data"), (cx0 + cx1) / 2, (cy0 + cy1) / 2);
    }
    else {
      if (hum) { lo = floorf(lo - 0.5f); hi = ceilf(hi + 0.5f); }
      else {
        lo = 400.0f;
        if (hi < (float)cfg.co2_warn + 200.0f) hi = (float)cfg.co2_warn + 200.0f;
        hi = ceilf(hi / 200.0f) * 200.0f;
      }
      auto Y = [&](float vv) -> int {
        if (vv < lo) vv = lo;
        if (vv > hi) vv = hi;
        return cy1 - 1 - (int)((vv - lo) / (hi - lo) * (float)(cy1 - cy0 - 2) + 0.5f);
      };
      if (!hum) {
        const float limit[2] = { (float)cfg.co2_warn, (float)cfg.co2_alarm };
        for (int k = 0; k < 2; k++) {
          if (limit[k] >= hi) continue;
          const int ly = Y(limit[k]);
          for (int xx = cx0 + 2; xx < cx1 - 1; xx += 6) s.drawFastHLine(xx, ly, 2, co2_colour(k + 1));
        }
      }
      if (airing.start && (airing.active || airing.end > t0) && airing.start > t0) {
        const int ax = X(airing.start);
        for (int yy = cy0 + 1; yy < cy1; yy += 3) s.drawPixel(ax, yy, COL_SKYBLUE);
      }
      for (int o = (hum ? 1 : 0); o >= 0; o--) {        /* outside first, under the inside */
        int px_ = -1, py_ = 0;
        for (uint16_t i = first; i <= first + n; i++) {
          const bool live = (i == first + n);
          const float vv = live ? (o ? ah_out : live_in) : val(i, o);
          const uint32_t tt = live ? now : clim_time_of(r, i);
          if (isnan(vv) || tt < t0) { px_ = -1; continue; }
          const int xx = X(tt), yy = Y(vv);
          const uint16_t c = hum ? (o ? COL_SKYBLUE : COL_YELLOW) : co2_colour(co2_level(vv));
          if (px_ >= 0) { s.drawLine(px_, py_, xx, yy, c); s.drawLine(px_, py_ - 1, xx, yy - 1, c); }
          else s.drawPixel(xx, yy, c);
          px_ = xx; py_ = yy;
        }
      }
      s.setTextDatum(DAT_MR);
      s.setTextColor(COL_GREY, COL_BLACK);
      s.drawString(String((int)hi), cx0 - SF(3), cy0 + SF(4));
      s.drawString(String((int)lo), cx0 - SF(3), cy1 - SF(4));
    }
    /*  under the chart the span; above it, on the line of the table's header,
     *  what is plotted - beside the span it does not fit on the small panel */
    const int ly = cy1 + SF(3);
    s.setTextDatum(DAT_TL);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString("-3 h", cx0, ly);
    s.setTextDatum(DAT_TR);
    s.drawString(L("jetzt", "now"), cx1, ly);
    s.setTextDatum(DAT_TC);
    if (hum) {
      const int mx = (cx0 + cx1) / 2;
      const String a = L("innen", "in"), sep = " / ", c = L("außen", "out");
      String u = " g/m³";
      if (s.textWidth(a + sep + c + u) > cx1 - cx0 + axw) u = "";
      int xx = mx - (int)(s.textWidth(a + sep + c + u)) / 2;
      s.setTextDatum(DAT_TL);
      s.setTextColor(COL_YELLOW, COL_BLACK);  s.drawString(a, xx, ty0);   xx += s.textWidth(a);
      s.setTextColor(COL_GREY, COL_BLACK);    s.drawString(sep, xx, ty0); xx += s.textWidth(sep);
      s.setTextColor(COL_SKYBLUE, COL_BLACK); s.drawString(c, xx, ty0);   xx += s.textWidth(c);
      s.setTextColor(COL_GREY, COL_BLACK);    s.drawString(u, xx, ty0);
    }
    else {
      s.drawString("CO2 ppm", (cx0 + cx1) / 2, ty0);
    }
    s.setTextDatum(DAT_TL);
  }

  /*----- below: the reasoning, or how the airing is going --------------------------*/
  const int fy = y + h - SF(8) - PANEL_FONT_SMALL_H;
  int yy = tbot + SF(8);
  const int lp = ST(1, 3);
  if (airing.active) {
    const int el = (int)((now - airing.start) / 60);
    const unsigned rec = vent_minutes(t_out);
    snprintf(b, sizeof(b), L("Gelüftet wird seit %d min, empfohlen sind %u min", "Airing for %d min, %u min recommended"),
             el, rec);
    s.setTextColor(COL_SKYBLUE, COL_BLACK);
    s.drawString(fit_text(s, String(b), w - SF(24)), px, yy);
    yy += lp;

    char p1[48] = "", p2[48] = "";
    if (!isnan(co2) && !isnan(airing.co2_0))
      snprintf(p1, sizeof(p1), L("CO2 %.0f auf %.0f ppm", "CO2 %.0f to %.0f ppm"), airing.co2_0, co2);
    if (!isnan(t_in) && !isnan(airing.temp_0))
      snprintf(p2, sizeof(p2), L("%.1f auf %.1f °C", "%.1f to %.1f °C"), airing.temp_0, t_in);
    snprintf(b, sizeof(b), "%s%s%s", p1, (*p1 && *p2) ? " · " : "", p2);
    s.setTextColor(COL_WHITE, COL_BLACK);
    s.drawString(fit_text(s, String(b), w - SF(24)), px, yy);
    yy += lp;

    uint16_t ac = COL_WHITE;
    const int left = vent_co2_minutes_left(now);
    if (!isnan(t_in) && !isnan(airing.temp_0) && airing.temp_0 - t_in >= VT_COLD_DROP) {
      ac = COL_AMBER;
      snprintf(b, sizeof(b), "%s", L("Der Raum kühlt aus - Fenster schließen", "The room is cooling down - close the window"));
    }
    else if (!isnan(co2) && left == 0) {
      ac = COL_GREEN;
      snprintf(b, sizeof(b), "%s", L("Die Luft ist wieder gut - Fenster schließen", "The air is good again - close the window"));
    }
    else if (el >= (int)rec && (isnan(co2) || co2 < (float)cfg.co2_warn)) {
      ac = COL_GREEN;
      snprintf(b, sizeof(b), "%s", L("Empfohlene Dauer erreicht - Fenster schließen", "Recommended time reached - close the window"));
    }
    else if (!isnan(co2) && left > 0) {
      snprintf(b, sizeof(b), L("Noch etwa %d min, bis CO2 unter %.0f ppm liegt", "About %d min more until CO2 is below %.0f ppm"),
               left, vent_co2_target());
    }
    else if (!isnan(co2)) {
      ac = COL_GREY;
      snprintf(b, sizeof(b), "%s", L("Die Restdauer wird noch berechnet ...", "Working out the time left ..."));
    }
    else {
      snprintf(b, sizeof(b), L("Noch etwa %d min", "About %d min more"), (int)rec - el);
    }
    s.setTextColor(ac, COL_BLACK);
    draw_wrapped(s, b, px, yy, w - SF(24), 2);
  }
  else {
    vent_reason(v, rh_in, ah_in, ah_out, co2, b, sizeof(b));
    s.setTextColor(COL_WHITE, COL_BLACK);
    int lines = (fy - SF(4) - yy) / lp;
    draw_wrapped(s, b, px, yy, w - SF(24), lines < 1 ? 1 : (lines > 4 ? 4 : lines));
  }

  /*----- footer -------------------------------------------------------------------*/
  s.setTextColor(COL_GREY, COL_BLACK);
  b[0] = '\0';
  if (!airing.active && airing.end && now - airing.end < 6UL * 3600UL) {
    struct tm lt; time_t tt = (time_t)airing.start; localtime_r(&tt, &lt);
    snprintf(b, sizeof(b), L("Zuletzt gelüftet %02d:%02d, %u min", "Last aired %02d:%02d, %u min"),
             lt.tm_hour, lt.tm_min, (unsigned)((airing.end - airing.start + 30) / 60));
  }
  else if (!isnan(co2)) {
    snprintf(b, sizeof(b), L("CO2-Grenzen %d / %d ppm", "CO2 limits %d / %d ppm"),
             (int)cfg.co2_warn, (int)cfg.co2_alarm);
  }
  const String close_t = L("tippen: schließen", "tap: close");
  s.drawString(fit_text(s, String(b), w - SF(36) - s.textWidth(close_t)), px, fy);
  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.drawString(close_t, x + w - SF(12), fy);
  s.setTextDatum(DAT_TL);
}

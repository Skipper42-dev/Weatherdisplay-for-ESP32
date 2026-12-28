/*======================================================================================
 *  page_climate — the indoor and outdoor history, and what follows from it
 *
 *  From the climate log (climate_log.cpp), which belongs to ui_task: 24 hours at
 *  5-minute resolution, or 7 days or a year of hourly values. A tap cycles the
 *  three. With an SCD4x the page has a fourth row for CO2.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "climate_log.h"

/*  Pressure change over three hours, in the words a barometer face uses. */
const char *pressure_trend_text(float dp3)
{
  if (isnan(dp3)) return "--";

  float a = fabsf(dp3);
  if (a < 0.5f) return L("gleichbleibend", "steady");
  if (a < 1.6f) return (dp3 > 0) ? L("langsam steigend", "rising slowly")
                                 : L("langsam fallend",  "falling slowly");
  if (a < 2.5f) return (dp3 > 0) ? L("steigend", "rising") : L("fallend", "falling");
  return                (dp3 > 0) ? L("schnell steigend", "rising fast")
                                  : L("schnell fallend",  "falling fast");
}

/*  One of the six channels of a logged sample, already unscaled. Written as a
 *  switch rather than pointer arithmetic over the struct so that reordering the
 *  fields cannot silently plot humidity on the pressure axis. */
float clim_ch(const clim_sample_t *s, int ch)
{
  switch (ch) {
    case 0: return clim_dec_t(s->t_in);
    case 1: return clim_dec_t(s->h_in);
    case 2: return clim_dec_p(s->p_in);
    case 3: return clim_dec_t(s->t_out);
    case 4: return clim_dec_t(s->h_out);
    case 5: return clim_dec_p(s->p_out);
    default: return NAN;
  }
}

/*  The label column's line pitch in a row `pitch` tall: the usual one where three
 *  lines fit at it, otherwise as close as it takes for the third to end inside the
 *  row. */
static int clim_txt_pitch(int pitch)
{
  int fit = (pitch - PANEL_FONT_SMALL_H) / 2;
  return fit < CL_ROW_TXT_PITCH ? fit : CL_ROW_TXT_PITCH;
}

/*  One row: label block, then the indoor and outdoor traces over a shared
 *  auto-scaled axis. A no-data slot breaks the trace rather than being
 *  interpolated across, which is the whole reason the gaps are stored.
 *
 *  `pitch` and `gap` are the row's height and the space left under its plot:
 *  CL_ROW_PITCH and CL_ROW_GAP on the three-row page, the CL4_ pair on the
 *  four-row one. A channel of -1 is a trace this row does not have; its label
 *  line is then left out too, rather than printed as "--". */
static void clim_row(LvPaint &s, int y, int pitch, int gap,
                     const clim_ring_t *r,
                     uint16_t first, uint16_t n,
                     const char *name, int ch_in, int ch_out,
                     int dp, float min_span, const char *unit)
{
  const int h  = pitch - 2 - gap;
  const int tp = clim_txt_pitch(pitch);
  const int y0 = y;
  const int y1 = y + h;
  char      b[32];

  s.drawRect(CL_X0, y0, CL_X1 - CL_X0, h, COL_DKGREY);

  float lo = 1e9f, hi = -1e9f, last_in = NAN, last_out = NAN;
  for (uint16_t i = first; i < first + n; i++) {
    const clim_sample_t *sm = clim_get(r, i);
    if (!sm) continue;
    for (int c = 0; c < 2; c++) {
      int   ch = c ? ch_out : ch_in;
      float v  = ch < 0 ? NAN : clim_ch(sm, ch);
      if (isnan(v)) continue;
      if (v < lo) lo = v;
      if (v > hi) hi = v;
      if (c) last_out = v; else last_in = v;
    }
  }

  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString(name, 2, y0);

  if (lo > hi || n < 2) {                 /* nothing logged over this span yet */
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(L("keine Daten", "no data"), CL_X0 + SF(8), y0 + (h - PANEL_FONT_SMALL_H) / 2);
    return;
  }

  float span = hi - lo;
  if (span < min_span) {
    float mid = (lo + hi) / 2.0f;
    lo   = mid - min_span / 2.0f;
    hi   = mid + min_span / 2.0f;
    span = min_span;
  }

  /*  i is an index into the ring; the plot spans the window [first, first+n). */
  auto X = [&](uint16_t i) -> int {
    return CL_X0 + 1 + (int)((float)(i - first) * (float)(CL_X1 - CL_X0 - 3)
                             / (float)(n - 1) + 0.5f);
  };
  auto Y = [&](float v) -> int {
    return y1 - 2 - (int)((v - lo) / span * (float)(h - 4) + 0.5f);
  };

  for (int c = 0; c < 2; c++) {
    int      ch  = c ? ch_out : ch_in;
    uint16_t col = c ? COL_SKYBLUE : COL_YELLOW;
    int      px  = -1, py = 0;

    for (uint16_t i = first; i < first + n; i++) {
      const clim_sample_t *sm = clim_get(r, i);
      float v = (sm && ch >= 0) ? clim_ch(sm, ch) : NAN;
      if (isnan(v)) { px = -1; continue; }
      int x = X(i), yy = Y(v);
      if (px >= 0) s.drawLine(px, py, x, yy, col);
      else         s.drawPixel(x, yy, col);
      px = x;
      py = yy;
    }
  }

  /*  Under the name: the latest indoor and outdoor values; see CL_ROW_TXT_PITCH. */
  int line = 1;
  if (ch_in >= 0) {
    s.setTextColor(COL_YELLOW, COL_BLACK);
    s.drawString(val_s(last_in,  dp, unit), 2, y0 + line++ * tp);
  }
  if (ch_out >= 0) {
    s.setTextColor(COL_SKYBLUE, COL_BLACK);
    s.drawString(val_s(last_out, dp, unit), 2, y0 + line++ * tp);
  }

  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_GREY, COL_BLACK);
  snprintf(b, sizeof(b), "%.*f", dp, hi);
  s.drawString(b, CL_X1 - 3, y0 + 1);
  snprintf(b, sizeof(b), "%.*f", dp, lo);
  s.drawString(b, CL_X1 - 3, y1 - PANEL_FONT_SMALL_H - 1);
  s.setTextDatum(DAT_TL);
}

/*  The CO2 row of the four-row page. Like clim_row(), with three differences: one
 *  trace, since there is no outdoor CO2 to compare with; the trace takes the
 *  colour of the band each stretch of it lies in; and the two limits are drawn
 *  across the plot as dotted lines, so that how close the room is to one can be
 *  seen and not only that it is over.
 *
 *  The axis starts at 400 ppm, which is outdoor air and the floor of any reading,
 *  and always reaches past the first limit so that line is on the plot. */
static void clim_row_co2(LvPaint &s, int y, int pitch, int gap,
                         const clim_ring_t *r, uint16_t first, uint16_t n)
{
  const int h  = pitch - 2 - gap;
  const int tp = clim_txt_pitch(pitch);
  const int y0 = y;
  const int y1 = y + h;
  char      b[32];

  s.drawRect(CL_X0, y0, CL_X1 - CL_X0, h, COL_DKGREY);

  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString("CO2", 2, y0);

  /*  The figure beside the plot is the live one, as on the weather page, not the newest
   *  slot's five-minute average. */
  float now = in_co2;
  int   lvl = co2_level(now);
  if (lvl >= 0) {
    static const char *const word_de[3] = { "gut",  "erhöht", "hoch" };
    static const char *const word_en[3] = { "good", "raised", "high" };
    s.setTextColor(co2_colour(lvl), COL_BLACK);
    s.drawString(val_s(now, 0, " ppm"), 2, y0 + tp);
    s.drawString(L(word_de, word_en)[lvl], 2, y0 + 2 * tp);
  }
  else {
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString("--", 2, y0 + tp);
  }

  float hi = -1.0f;
  int   have = 0;
  for (uint16_t i = first; i < first + n; i++) {
    float v = clim_co2(r, i);
    if (isnan(v)) continue;
    if (v > hi) hi = v;
    have++;
  }
  if (have < 1 || n < 2) {
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(L("keine Daten", "no data"), CL_X0 + SF(8), y0 + (h - PANEL_FONT_SMALL_H) / 2);
    return;
  }

  const float lo = 400.0f;
  if (hi < (float)cfg.co2_warn + 200.0f) hi = (float)cfg.co2_warn + 200.0f;
  hi = ceilf(hi / 200.0f) * 200.0f;

  auto X = [&](uint16_t i) -> int {
    return CL_X0 + 1 + (int)((float)(i - first) * (float)(CL_X1 - CL_X0 - 3)
                             / (float)(n - 1) + 0.5f);
  };
  auto Y = [&](float v) -> int {
    if (v < lo) v = lo;
    return y1 - 2 - (int)((v - lo) / (hi - lo) * (float)(h - 4) + 0.5f);
  };

  const float limit[2] = { (float)cfg.co2_warn, (float)cfg.co2_alarm };
  for (int k = 0; k < 2; k++) {
    if (limit[k] >= hi) continue;
    int ly = Y(limit[k]);
    for (int x = CL_X0 + 2; x < CL_X1 - 2; x += 6) s.drawFastHLine(x, ly, 2, co2_colour(k + 1));
  }

  int px = -1, py = 0;
  for (uint16_t i = first; i < first + n; i++) {
    float v = clim_co2(r, i);
    if (isnan(v)) { px = -1; continue; }
    int      x = X(i), yy = Y(v);
    uint16_t col = co2_colour(co2_level(v));
    if (px >= 0) s.drawLine(px, py, x, yy, col);
    else         s.drawPixel(x, yy, col);
    px = x;
    py = yy;
  }

  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_GREY, COL_BLACK);
  snprintf(b, sizeof(b), "%.0f", (double)hi);
  s.drawString(b, CL_X1 - 3, y0 + 1);
  snprintf(b, sizeof(b), "%.0f", (double)lo);
  s.drawString(b, CL_X1 - 3, y1 - PANEL_FONT_SMALL_H - 1);
  s.setTextDatum(DAT_TL);
}

void draw_page_climate(LvPaint &s)
{
  char b[96];

  /*  The hourly ring holds a year, so the 7-day view is simply its last 168
   *  samples rather than a ring of its own. */
  const clim_ring_t *r;
  const char        *span;
  uint16_t           n;

  switch (climate_view) {
    case 1:
      r    = clim_hour();
      n    = clim_span_samples(r, 7UL * 86400UL);
      span = L("7 Tage", "7 days");
      break;
    case 2:
      r    = clim_hour();
      n    = r->count;
      span = L("1 Jahr", "1 year");
      break;
    default:
      r    = clim_fine();
      n    = r->count;
      span = "24 h";
      break;
  }

  s.fillScreen(COL_BLACK);
  draw_page_header(s, PAGE_CLIMATE, L("Klima innen / außen", "Climate indoor / outdoor"), span);

  if (!r || !r->count) {
    draw_page_waiting(s, L("Noch keine Messwerte", "No readings yet"),
                      L("die Aufzeichnung läuft seit dem Start", "recording since the start"));
    return;
  }

  const uint16_t first = (uint16_t)(r->count - n);

  if (scd_ok) {
    /*  Four rows: CO2 joins the three, and pressure - which this device does not
     *  measure - is the outdoor trace alone. */
    const int p = CL4_ROW_PITCH, g = CL4_ROW_GAP;
    clim_row    (s, CL_ROW0_Y,         p, g, r, first, n, "Temp",                     0,  3, 1, 4.0f,  "°C");
    clim_row    (s, CL_ROW0_Y + p,     p, g, r, first, n, L("Feuchte", "Humidity"), 1,  4, 0, 10.0f, " %");
    clim_row_co2(s, CL_ROW0_Y + 2 * p, p, g, r, first, n);
    clim_row    (s, CL_ROW0_Y + 3 * p, p, g, r, first, n, L("Druck", "Pressure"),  -1,  5, 0, 6.0f,  "");
  }
  else {
    const int p = CL_ROW_PITCH, g = CL_ROW_GAP;
    clim_row(s, CL_ROW0_Y, p, g, r, first, n, "Temp",                     0, 3, 1, 4.0f,  "°C");
    clim_row(s, CL_ROW1_Y, p, g, r, first, n, L("Feuchte", "Humidity"), 1, 4, 0, 10.0f, " %");
    clim_row(s, CL_ROW2_Y, p, g, r, first, n, L("Druck", "Pressure"),   2, 5, 1, 6.0f,  "");
  }

  /*----- derived values --------------------------------------------------------*/
  float td_in   = dew_point_c(bme_var.temperature, bme_var.humidity);
  float td_out  = dew_point_c(ow_var.temperature,  ow_var.humidity);
  float ah_in   = abs_humidity_gm3(bme_var.temperature, bme_var.humidity);
  float ah_out  = abs_humidity_gm3(ow_var.temperature,  ow_var.humidity);
  float dp3     = clim_pressure_delta(3.0f);

  s.drawFastHLine(0, CL_DERIVED_Y - SF(6), SCREEN_W, COL_DKGREY);

  const int d0 = CL_DERIVED_Y;
  const int d1 = CL_DERIVED_Y + SF(21);
  const int d2 = CL_DERIVED_Y + SF(42);

  icon_droplet(&s, CL_D_ICON_X, d0 + 1, SF(12), COL_SKYBLUE);
  s.setTextColor(COL_WHITE, COL_BLACK);
  snprintf(b, sizeof(b), L("Taupunkt   innen %s   außen %s", "Dew point   in %s   out %s"),
           val_s(td_in, 1, "°C").c_str(), val_s(td_out, 1, "°C").c_str());
  s.drawString(b, CL_D_TXT_X, d0);

  /*  vent_eval() carries the reasoning and the thresholds; only the colour is
   *  the page's business. */
  icon_window(&s, CL_D_ICON_X, d1 + 1, SF(12), COL_GREY);
  const vent_t vent = vent_now();
  char vtxt[48];
  uint16_t vcol = vent_colour(vent);
  s.setTextColor(COL_WHITE, COL_BLACK);
  snprintf(b, sizeof(b), "abs. %s / %s g/m³",
           val_s(ah_in, 1, "").c_str(), val_s(ah_out, 1, "").c_str());
  s.drawString(b, CL_D_TXT_X, d1);
  s.setTextColor(vcol, COL_BLACK);
  s.drawString(fit_text(s, String(vent_text(vent, vtxt, sizeof(vtxt))),
                        SCREEN_W - CL_D_VENT_X - SF(4)), CL_D_VENT_X, d1);

  icon_baro(&s, CL_D_ICON_X, d2 + 1, SF(12), COL_GREY);
  const char *trend = pressure_trend_text(dp3);
  int         tdir  = 0;
  if (!isnan(dp3)) tdir = (dp3 > 0.5f) ? 1 : (dp3 < -0.5f ? -1 : 0);
  char dps[16];
  if (isnan(dp3)) strlcpy(dps, "--", sizeof(dps));
  else            snprintf(dps, sizeof(dps), "%+.1f", dp3);

  s.setTextColor(COL_WHITE, COL_BLACK);
  snprintf(b, sizeof(b), L("Druck 3 h  %s hPa", "Pressure 3 h  %s hPa"), dps);
  s.drawString(b, CL_D_TXT_X, d2);
  if (!isnan(dp3)) {
    icon_trend(&s, CL_D_TREND_ICON_X, d2 + 1, SF(12),
               tdir > 0 ? COL_GREEN : (tdir < 0 ? COL_AMBER : COL_GREY), tdir);
  }
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString(trend, CL_D_TREND_TXT_X, d2);

  static const char *const next_de[3] = { "tippen: 7 Tage", "tippen: 1 Jahr", "tippen: 24 h" };
  static const char *const next_en[3] = { "tap: 7 days",    "tap: 1 year",    "tap: 24 h" };
  s.setTextDatum(DAT_TR);
  s.drawString(L(next_de, next_en)[climate_view % 3], SCREEN_W - SF(4), d2);
  s.setTextDatum(DAT_TL);
}

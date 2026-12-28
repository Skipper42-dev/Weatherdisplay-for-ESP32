/*======================================================================================
 *  page_hourly — 24 or 48 hours of temperature, precipitation and probability
 *
 *  From OpenWeather's hourly forecast, read under data_mux. A tap switches between
 *  24 and 48 hours.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"

/*  Two stacked plots: temperature on its own axis with the nights shaded, and
 *  below it precipitation (bars) and its probability (line), which both start at
 *  zero and share the shorter box. */

void draw_page_hourly(LvPaint &s)
{
  char b[64];

  s.fillScreen(COL_BLACK);

  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(800)) != pdTRUE) {
    draw_page_header(s, PAGE_HOURLY, L("Stundenvorhersage", "Hourly forecast"), "");
    draw_page_waiting(s, L("Daten gerade in Arbeit", "Data being updated"), "");
    return;
  }

  int n = hourly_48h ? OW_HOURS : 24;
  if (n > ow_hour_n) n = ow_hour_n;

  snprintf(b, sizeof(b), "%d h", n);
  draw_page_header(s, PAGE_HOURLY, L("Stundenvorhersage", "Hourly forecast"), b);

  if (!ow_have || n < 3) {
    draw_page_waiting(s, L("Warte auf die Vorhersage", "Waiting for the forecast"),
                      ow_have ? L("keine Stundenwerte in der Antwort",
                                  "no hourly values in the reply")
                      : ow_key_missing ? L("Kein OpenWeather-Key - siehe Statusseite",
                                           "No OpenWeather key - see the status page")
                      : "");
    xSemaphoreGive(data_mux);
    return;
  }

  const int   px0   = HR_X0;
  const int   px1   = HR_X1;
  const float xstep = (float)(px1 - px0) / (float)(n - 1);
  auto        xof   = [&](int i) { return px0 + (int)((float)i * xstep + 0.5f); };

  /*----- temperature scale -----------------------------------------------------*/
  float tlo = 1e9f, thi = -1e9f;
  for (int i = 0; i < n; i++) {
    float t = ow_hour[i].temp;
    if (isnan(t)) continue;
    if (t < tlo) tlo = t;
    if (t > thi) thi = t;
  }
  if (tlo > thi) { tlo = 0.0f; thi = 10.0f; }

  float lo = floorf(tlo) - 1.0f;
  float hi = ceilf(thi)  + 1.0f;
  if (hi - lo < 6.0f) {                      /* a flat day must not become noise */
    float mid = (lo + hi) / 2.0f;
    lo = mid - 3.0f;
    hi = mid + 3.0f;
  }
  const int th = HR_T_Y1 - HR_T_Y0;
  auto      yoft = [&](float t) {
    return HR_T_Y1 - (int)((t - lo) / (hi - lo) * (float)th + 0.5f);
  };

  /*  Day or night, from the sunrise/sunset pairs the daily forecast already
   *  carries. Anything not inside one of those windows is night, which is right
   *  for the whole 48 hours because four days of windows cover it. */
  auto is_night = [&](uint32_t t) {
    for (int d = 0; d < OW_DAYS; d++) {
      uint32_t sr = ow_forecast[d].sunrise;
      uint32_t ss = ow_forecast[d].sunset;
      if (!sr || !ss) continue;
      if (t >= sr && t < ss) return false;
    }
    return true;
  };

  for (int i = 0; i < n; i++) {
    if (!is_night(ow_hour[i].dt)) continue;
    int xa = (i == 0)     ? px0 : (xof(i - 1) + xof(i)) / 2;
    int xb = (i == n - 1) ? px1 : (xof(i) + xof(i + 1)) / 2;
    s.fillRect(xa, HR_T_Y0, xb - xa + 1, th, COL_DKBLUE);
  }

  /*----- grid ------------------------------------------------------------------*/
  const int tick = hourly_48h ? 6 : 3;
  for (int i = 0; i < n; i += tick) {
    int x = xof(i);
    s.drawFastVLine(x, HR_T_Y0, th, COL_DKGREY);
    s.drawFastVLine(x, HR_P_Y0, HR_P_Y1 - HR_P_Y0, COL_DKGREY);

    struct tm lt;
    time_t    tt = (time_t)ow_hour[i].dt;
    localtime_r(&tt, &lt);
    snprintf(b, sizeof(b), "%02d", lt.tm_hour);
    s.setTextDatum(DAT_TC);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(b, x, HR_AX_Y);
  }
  s.setTextDatum(DAT_TR);
  for (int k = 0; k <= 3; k++) {
    float v = lo + (hi - lo) * (float)k / 3.0f;
    int   y = yoft(v);
    s.drawFastHLine(px0, y, px1 - px0, COL_DKGREY);
    snprintf(b, sizeof(b), "%d", (int)roundf(v));
    s.drawString(b, px0 - SF(4), y - SF(8));
  }
  if (lo < 0.0f && hi > 0.0f) {              /* freezing deserves a solid line */
    s.drawFastHLine(px0, yoft(0.0f), px1 - px0, COL_GREY);
  }
  s.drawRect(px0, HR_T_Y0, px1 - px0, th, COL_DKGREY);
  s.drawRect(px0, HR_P_Y0, px1 - px0, HR_P_Y1 - HR_P_Y0, COL_DKGREY);

  /*----- temperature trace, two pixels thick so it reads across the room -------*/
  float trace[OW_HOURS];
  for (int i = 0; i < n; i++) trace[i] = ow_hour[i].temp;
  soften_trace(trace, n, cfg.hourly_smooth);
  draw_smooth_trace(s, trace, n, px0, xstep,
                    [&](float t) { return (float)HR_T_Y1 - (t - lo) / (hi - lo) * (float)th; },
                    2, COL_YELLOW);
  if (!isnan(ow_hour[0].temp)) {
    s.fillCircle(xof(0), yoft(ow_hour[0].temp), 3, COL_WHITE);
  }

  /*----- precipitation and probability -----------------------------------------*/
  float pmax = 0.0f, popmax = 0.0f, ptotal = 0.0f;
  for (int i = 0; i < n; i++) {
    if (ow_hour[i].precip > pmax)  pmax   = ow_hour[i].precip;
    if (ow_hour[i].pop    > popmax) popmax = ow_hour[i].pop;
    ptotal += ow_hour[i].precip;
  }
  const float pscale = (pmax > 1.0f) ? pmax : 1.0f;
  const int   ph     = HR_P_Y1 - HR_P_Y0 - 2;
  int         bw     = (int)(xstep * 0.62f);
  if (bw < 2) bw = 2;

  for (int i = 0; i < n; i++) {
    int hh = (int)(ow_hour[i].precip / pscale * (float)ph + 0.5f);
    if (ow_hour[i].precip > 0.0f && hh < 1) hh = 1;   /* a trace must still show */
    if (hh <= 0) continue;

    /*  A bar is as wide as the column spacing allows, so the first and last ones
     *  hang over the ends of the plot — badly so if the reply came back with only
     *  a handful of hours in it. Clamped rather than inset, because insetting the
     *  x range would change the spacing, which would change the width. */
    int bx  = xof(i) - bw / 2;
    int bwi = bw;
    if (bx < px0 + 1)       { bwi -= (px0 + 1 - bx); bx = px0 + 1; }
    if (bx + bwi > px1 - 1) { bwi  = px1 - 1 - bx; }
    if (bwi > 0) {
      s.fillRect(bx, HR_P_Y1 - 1 - hh, bwi, hh, rain_colour(ow_hour[i].precip));
    }
  }
  for (int i = 0; i < n; i++) trace[i] = ow_hour[i].pop;
  soften_trace(trace, n, cfg.hourly_smooth);
  draw_smooth_trace(s, trace, n, px0, xstep,
                    [&](float p) { return (float)(HR_P_Y1 - 1) - p * (float)ph; },
                    1, COL_GREY);
  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_GREY, COL_BLACK);
  snprintf(b, sizeof(b), "%.1f", pscale);
  s.drawString(b, px0 - SF(4), HR_P_Y0 + 1);
  s.drawString("mm", px0 - SF(4), HR_P_Y1 - SF(17));

  /*----- summary ---------------------------------------------------------------*/
  s.setTextDatum(DAT_TL);
  s.drawFastHLine(0, HR_SUM_Y - SF(6), SCREEN_W, COL_DKGREY);

  const int r1 = HR_SUM_Y;
  const int r2 = HR_SUM_Y + SF(24);

  icon_thermo(&s, HR_SUM_C0_X, r1 + 1, SF(13), COL_GREY);
  s.setTextColor(COL_YELLOW, COL_BLACK);
  snprintf(b, sizeof(b), "%.0f / %.0f°C", tlo, thi);
  s.drawString(b, HR_SUM_C0_X + HR_SUM_TXT_DX, r1);

  icon_umbrella(&s, HR_SUM_C1_X, r1 + 1, SF(13), COL_GREY);
  s.setTextColor(COL_WHITE, COL_BLACK);
  snprintf(b, sizeof(b), "max %.0f %%", popmax * 100.0f);
  s.drawString(b, HR_SUM_C1_X + HR_SUM_TXT_DX, r1);

  icon_rain(&s, HR_SUM_C2_X, r1 + 1, SF(13), COL_GREY);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  snprintf(b, sizeof(b), "%.1f mm", ptotal);
  s.drawString(b, HR_SUM_C2_X + HR_SUM_TXT_DX, r1);

  icon_sun(&s, HR_SUM_C3_X, r1 + 1, SF(13), COL_GREY);
  s.setTextColor(COL_WHITE, COL_BLACK);
  s.drawString(val_s(ow_var.uvi, 1, ""), HR_SUM_C3_X + HR_SUM_TXT_DX, r1);

  icon_clock(&s, HR_SUM_C0_X, r2 + 1, SF(13), COL_GREY);
  s.setTextColor(COL_GREY, COL_BLACK);
  snprintf(b, sizeof(b), "%s / %s", strTime(ow_var.sun_rise).c_str(),
           strTime(ow_var.sun_set).c_str());
  s.drawString(b, HR_SUM_C0_X + HR_SUM_TXT_DX, r2);

  s.setTextDatum(DAT_TR);
  s.drawString(hourly_48h ? L("tippen: 24 h", "tap: 24 h") : L("tippen: 48 h", "tap: 48 h"),
               SCREEN_W - SF(4), r2);
  s.setTextDatum(DAT_TL);

  xSemaphoreGive(data_mux);
}

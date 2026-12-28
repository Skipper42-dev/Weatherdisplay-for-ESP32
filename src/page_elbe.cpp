/*======================================================================================
 *  page_elbe — water level at the tide gauge, measured and forecast, from the BSH
 *
 *  The curve as the BSH draws it: what was measured (yellow) running into the
 *  model forecast (sky blue), with mean high water and the storm-surge lines for
 *  scale. Above it the latest reading and the next three high and low waters;
 *  heights in metres above NHN throughout, which is how Hamburg quotes them.
 *
 *  A tap switches between the next two days (12 h back, 48 h ahead) and
 *  everything the reply holds (about 21 h back and 63 h ahead).
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "elbe.h"

static uint16_t elbe_class_colour(int8_t c, int dev_cm)
{
  switch (c) {
    case 1:  return COL_AMBER;
    case 2:  return COL_RED;
    case 3:  return 0xF81F;                       /* magenta, as the BSH map has it */
    case 0:  return (dev_cm >= ELBE_RAISED) ? COL_YELLOW : COL_GREEN;
    default: return COL_GREY;
  }
}

void draw_page_elbe(LvPaint &s)
{
  static elbe_t *e = nullptr;                     /* the UI's own copy, in PSRAM */
  char b[96], m1[12];

  s.fillScreen(COL_BLACK);

  if (!e) e = (elbe_t *)heap_caps_malloc(sizeof(elbe_t), MALLOC_CAP_SPIRAM);
  bool have = false;
  if (e && elbe_data && xSemaphoreTake(data_mux, pdMS_TO_TICKS(800)) == pdTRUE) {
    memcpy(e, elbe_data, sizeof(elbe_t));
    xSemaphoreGive(data_mux);
    have = e->valid && e->n >= 2;
  }

  if (!have) {
    draw_page_header(s, PAGE_ELBE, L("Wasserstand", "Water level"), "");
    if (!cfg.elbe_station[0])
      draw_page_waiting(s, L("Kein Pegel eingestellt", "No tide gauge set"),
                        L("Statusseite > Einstellungen > Pegel", "status page > Settings > Tide gauge"));
    else
      draw_page_waiting(s, L("Warte auf den Wasserstand", "Waiting for the water level"),
                        elbe_msg);
    return;
  }

  /*----- header: the gauge, and when the forecast was made ----------------------*/
  {
    char run[32] = "";
    if (e->forecast_run) {
      struct tm lt;
      time_t    tt = (time_t)e->forecast_run;
      localtime_r(&tt, &lt);
      snprintf(run, sizeof(run), L("Prognose %02d:%02d", "forecast %02d:%02d"),
               lt.tm_hour, lt.tm_min);
    }
    snprintf(b, sizeof(b), "%s %s", L("Pegel", "Gauge"), e->label[0] ? e->label : cfg.elbe_station);
    draw_page_header(s, PAGE_ELBE, b, run);
  }

  const int8_t cls = elbe_class(e);
  const int    dev = (e->peak_cm != ELBE_NONE && e->mhw_cm != ELBE_NONE)
                     ? e->peak_cm - e->mhw_cm : 0;

  /*----- row 1: the latest reading and the outlook ----------------------------*/
  s.setTextDatum(DAT_TL);
  int x = SF(4);
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString(L("Jetzt", "Now"), x, EL_ROW1_Y);
  x += s.textWidth(L("Jetzt", "Now")) + SF(6);
  elbe_fmt_m(e->now_cm, m1, sizeof(m1));
  snprintf(b, sizeof(b), "%s m NHN", m1);
  s.setTextColor(COL_YELLOW, COL_BLACK);
  s.drawString(b, x, EL_ROW1_Y);
  x += s.textWidth(b) + SF(6);

  const int tdir = (e->trend_cm > 5) ? 1 : (e->trend_cm < -5 ? -1 : 0);
  icon_trend(&s, x, icon_on_text(EL_ROW1_Y, SF(12)), SF(12), COL_GREY, tdir);
  x += SF(12) + SF(4);
  s.setTextColor(COL_GREY, COL_BLACK);
  const char *tt = (tdir > 0) ? L("steigend", "rising")
                 : (tdir < 0) ? L("fallend", "falling") : L("Stauwasser", "slack");
  s.drawString(tt, x, EL_ROW1_Y);
  x += s.textWidth(tt) + SF(10);

  /*  The outlook: the class of the highest coming high water (or the BSH's own
   *  warning, if that is higher), right-aligned in its colour. */
  {
    const char *ct = (cls == 0 && dev >= ELBE_RAISED) ? L("erhöhtes Hochwasser", "raised high water")
                                                      : elbe_class_name(cls);
    s.setTextDatum(DAT_TR);
    s.setTextColor(elbe_class_colour(cls, dev), COL_BLACK);
    s.drawString(fit_text(s, String(ct), SCREEN_W - SF(4) - x), SCREEN_W - SF(4), EL_ROW1_Y);
    s.setTextDatum(DAT_TL);
  }

  /*----- row 2: the next three high and low waters ----------------------------*/
  for (int k = 0; k < EL_TIDE_COLS && k < e->ext_n; k++) {
    const elbe_ext_t &t = e->ext[k];
    struct tm lt;
    time_t    tw = (time_t)t.t;
    localtime_r(&tw, &lt);
    elbe_fmt_m(t.cm, m1, sizeof(m1));
    const int cx = EL_TIDE_X0 + k * EL_TIDE_PITCH;

    s.setTextColor(COL_GREY, COL_BLACK);
    snprintf(b, sizeof(b), "%s %02d:%02d", t.high ? L("HW", "HW") : L("NW", "LW"),
             lt.tm_hour, lt.tm_min);
    s.drawString(b, cx, EL_ROW2_Y);

    uint16_t c = COL_WHITE;
    if (t.high && e->mhw_cm != ELBE_NONE) {
      int d = t.cm - e->mhw_cm;
      c = (d >= ELBE_SURGE_2) ? COL_RED : (d >= ELBE_SURGE_1) ? COL_AMBER
        : (d >= ELBE_RAISED)  ? COL_YELLOW : COL_WHITE;
    }
    s.setTextColor(c, COL_BLACK);
    snprintf(b, sizeof(b), "%s m", m1);
    s.drawString(b, cx + s.textWidth("HW 00:00") + SF(6), EL_ROW2_Y);
  }

  /*----- the plot's extent ------------------------------------------------------*/
  const uint32_t now = (uint32_t)time(nullptr);
  int i0 = 0, i1 = e->n - 1;
  if (!elbe_wide && now > e->t0) {
    int ni = (int)((now - e->t0) / ELBE_STEP_S);
    i0 = ni - 12 * 4;
    i1 = ni + 48 * 4;
    if (i0 < 0) i0 = 0;
    if (i1 > e->n - 1) i1 = e->n - 1;
  }
  if (i1 - i0 < 8) { i0 = 0; i1 = e->n - 1; }

  auto val = [&](int i) -> int16_t {
    return (e->meas[i] != ELBE_NONE) ? e->meas[i] : e->fc[i];
  };

  int lo = 10000, hi = -10000;
  for (int i = i0; i <= i1; i++) {
    int16_t v = val(i);
    if (v == ELBE_NONE) continue;
    if (v < lo) lo = v;
    if (v > hi) hi = v;
  }
  if (lo > hi) { lo = -200; hi = 300; }
  /*  Mean high water and the storm-surge line are always in the picture, so the
   *  distance to them can be read off on a quiet day too. */
  const int surge1 = (e->mhw_cm != ELBE_NONE) ? e->mhw_cm + ELBE_SURGE_1 : ELBE_NONE;
  const int surge2 = (e->mhw_cm != ELBE_NONE) ? e->mhw_cm + ELBE_SURGE_2 : ELBE_NONE;
  if (surge1 != ELBE_NONE && surge1 > hi) hi = surge1;
  if (surge2 != ELBE_NONE && hi > surge1 && surge2 > hi) hi = surge2;
  lo = (int)floorf((float)(lo - 20) / 50.0f) * 50;
  hi = (int)ceilf ((float)(hi + 20) / 50.0f) * 50;

  const int   px0 = EL_X0, px1 = EL_X1, py0 = EL_P_Y0, py1 = EL_P_Y1;
  const float xs  = (float)(px1 - px0) / (float)(i1 - i0);
  auto xof = [&](int i) { return px0 + (int)((float)(i - i0) * xs + 0.5f); };
  auto yof = [&](int cm) {
    return py1 - (int)((float)(cm - lo) / (float)(hi - lo) * (float)(py1 - py0) + 0.5f);
  };

  /*----- grid: whole metres, and the hours ---------------------------------------*/
  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_GREY, COL_BLACK);
  const int ystep = (hi - lo > 500) ? 200 : 100;
  int       unit_y = py0 + 1;
  for (int v = (int)ceilf((float)lo / (float)ystep) * ystep; v <= hi; v += ystep) {
    int y = yof(v);
    s.drawFastHLine(px0, y, px1 - px0, (v == 0) ? COL_GREY : COL_DKGREY);
    if (v == 0) strlcpy(b, "0", sizeof(b));
    else        snprintf(b, sizeof(b), "%+d", v / 100);
    s.drawString(b, px0 - SF(4), y - SF(8));
    /*  The unit stands at the top, or under the topmost label if that one is there: the
     *  loop goes upwards, so the last label is the one that counts. */
    unit_y = (y - SF(8) < py0 + 1 + PANEL_FONT_SMALL_H) ? y - SF(8) + PANEL_FONT_SMALL_H : py0 + 1;
  }
  s.drawString("m", px0 - SF(4), unit_y);

  s.setTextDatum(DAT_TC);
  const int htick = elbe_wide ? 12 : 6;
  for (int i = i0; i <= i1; i++) {
    uint32_t t = e->t0 + (uint32_t)i * ELBE_STEP_S;
    struct tm lt;
    time_t    tt2 = (time_t)t;
    localtime_r(&tt2, &lt);
    if (lt.tm_min != 0 || lt.tm_hour % htick) continue;
    int xi = xof(i);
    s.drawFastVLine(xi, py0, py1 - py0, lt.tm_hour == 0 ? COL_GREY : COL_DKGREY);
    if (lt.tm_hour == 0) {
      char wd[4];
      strlcpy(wd, weekday_name((uint32_t)lt.tm_wday), 3);
      s.setTextColor(COL_WHITE, COL_BLACK);
      s.drawString(wd, xi, EL_AX_Y);
    }
    else {
      snprintf(b, sizeof(b), "%02d", lt.tm_hour);
      s.setTextColor(COL_GREY, COL_BLACK);
      s.drawString(b, xi, EL_AX_Y);
    }
  }
  s.drawRect(px0, py0, px1 - px0, py1 - py0, COL_DKGREY);

  /*----- reference lines: MHW, and where a storm surge begins ------------------*/
  s.setTextDatum(DAT_TR);
  auto refline = [&](int cm, uint16_t col, const char *name) {
    if (cm == ELBE_NONE || cm < lo || cm > hi) return;
    int y = yof(cm);
    for (int xx = px0; xx < px1; xx += 6) s.drawFastHLine(xx, y, 3, col);
    s.setTextColor(col, COL_BLACK);
    /*  The name hangs under its line: above it, the top one would run out of
     *  the plot into the row of tide times, and two lines a metre apart would
     *  put one name on top of the other's line. */
    s.drawString(name, px1 - SF(3), y + 2);
  };
  refline(e->mhw_cm, COL_GREY,  L("MHW", "MHW"));
  refline(surge1,    COL_AMBER, L("Sturmflut", "storm surge"));
  if (hi >= surge2) refline(surge2, COL_RED, L("schwere Sturmflut", "severe surge"));
  s.setTextDatum(DAT_TL);

  /*----- the curve: forecast first, then the measurement over it -------------------*/
  auto trace = [&](const int16_t *v, uint16_t col) {
    int xp = 0, yp = 0;
    bool have_p = false;
    for (int i = i0; i <= i1; i++) {
      if (v[i] == ELBE_NONE) { have_p = false; continue; }
      int xi = xof(i), yi = yof(v[i]);
      if (have_p) {
        s.drawLine(xp, yp, xi, yi, col);
        s.drawLine(xp, yp + 1, xi, yi + 1, col);
      }
      xp = xi; yp = yi; have_p = true;
    }
  };
  trace(e->fc,   COL_SKYBLUE);
  trace(e->meas, COL_YELLOW);

  /*  Now, as a vertical line, and a dot on the latest measurement. */
  if (now > e->t0) {
    int ni = (int)((now - e->t0 + ELBE_STEP_S / 2) / ELBE_STEP_S);
    if (ni >= i0 && ni <= i1) s.drawFastVLine(xof(ni), py0 + 1, py1 - py0 - 2, COL_WHITE);
  }
  if (e->now_cm != ELBE_NONE && e->now_t >= e->t0) {
    int li = (int)((e->now_t - e->t0) / ELBE_STEP_S);
    if (li >= i0 && li <= i1) s.fillCircle(xof(li), yof(e->now_cm), 3, COL_WHITE);
  }

  /*----- footer -----------------------------------------------------------------*/
  s.setTextColor(COL_GREY, COL_BLACK);
  s.setTextDatum(DAT_TL);
  if (e->official_class > 0) {
    snprintf(b, sizeof(b), "BSH: %s", e->warning);
    s.setTextColor(elbe_class_colour(e->official_class, 0), COL_BLACK);
  }
  else {
    snprintf(b, sizeof(b), L("Daten: BSH, CC BY 4.0", "Data: BSH, CC BY 4.0"));
  }
  s.drawString(b, SF(4), EL_FOOT_Y + SF(2));
  s.setTextColor(COL_GREY, COL_BLACK);
  s.setTextDatum(DAT_TR);
  s.drawString(elbe_wide ? L("tippen: 2 Tage", "tap: 2 days") : L("tippen: alles", "tap: all"),
               SCREEN_W - SF(4), EL_FOOT_Y + SF(2));
  s.setTextDatum(DAT_TL);
}

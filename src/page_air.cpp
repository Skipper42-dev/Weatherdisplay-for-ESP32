/*======================================================================================
 *  page_air — air quality (OpenWeather) and the pollen forecast (DWD)
 *
 *  A tap switches the pollen forecast between today and tomorrow.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "airquality.h"

static uint16_t aqi_colour(int aqi)
{
  switch (aqi) {
    case 1: return COL_GREEN;
    case 2: return COL_LIME;
    case 3: return COL_YELLOW;
    case 4: return COL_AMBER;
    case 5: return COL_RED;
    default: return COL_DKGREY;
  }
}

/*  Severity 0..6 in DWD's half steps. 0 is deliberately a muted grey-green: "no
 *  pollen" should not look like a reading at all. */
static uint16_t pollen_colour(int8_t sev)
{
  static const uint16_t c[7] = { 0x31A6, COL_GREEN, COL_LIME, COL_YELLOW,
                                 COL_AMBER, 0xFC00, COL_RED };
  if (sev < 0 || sev > 6) return COL_DKGREY;
  return c[sev];
}

/*  One pollutant: name, a bar against its limit value, and the figure. The bar is
 *  clipped at the limit and turns red past it, so "over the limit" is visible
 *  without having to know what the number means. */
static void aq_bar(LvPaint &s, int x, int y, const char *name, float v, float ref)
{
  /*  "PM2.5" is the widest of the four names and "999" the widest value: what they need
   *  at this panel's font is measured, and the bar gets the rest of the column.
   *
   *  colw is half the panel less the margins the two columns are placed with, so
   *  column 0 runs SF(6)..SCREEN_W/2 - SF(6) and column 1 the mirror of that. */
  const int colw = SCREEN_W / 2 - SF(12);
  const int lblw = s.textWidth("PM2.5") + SF(10);
  const int valw = s.textWidth("999")   + SF(6);
  const int bx   = x + lblw;
  const int bw   = colw - lblw - valw;

  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString(name, x, y);

  /*  The fill is the outline inset by one pixel, and derived from it: scaled on their
   *  own, SF(3)/SF(4) and SF(10)/SF(8), the two drift apart by a pixel. */
  const int bar_y = y + SF(3), bar_h = SF(10);
  s.drawRect(bx, bar_y, bw, bar_h, COL_DKGREY);
  if (!isnan(v) && ref > 0.0f) {
    float f = v / ref;
    int   w = (int)(f * (float)(bw - 2) + 0.5f);
    if (w > bw - 2) w = bw - 2;
    if (v > 0.0f && w < 1) w = 1;
    if (w > 0) s.fillRect(bx + 1, bar_y + 1, w, bar_h - 2,
                          (f > 1.0f) ? COL_RED : (f > 0.6f ? COL_AMBER : COL_GREEN));
  }
  /*  Right-aligned on the column's edge rather than left-aligned after the bar, so
   *  the four numbers line up down the page. valw above reserves the room for it. */
  s.setTextColor(COL_WHITE, COL_BLACK);
  s.setTextDatum(DAT_TR);
  s.drawString(val_s(v, 0, ""), x + colw, y);
  s.setTextDatum(DAT_TL);
}

void draw_page_air(LvPaint &s)
{
  char b[128];

  s.fillScreen(COL_BLACK);

  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(800)) != pdTRUE) {
    draw_page_header(s, PAGE_AIR, L("Luft & Pollen", "Air & pollen"), "");
    draw_page_waiting(s, L("Daten gerade in Arbeit", "Data being updated"), "");
    return;
  }

  draw_page_header(s, PAGE_AIR, L("Luft & Pollen", "Air & pollen"),
                   pollen_tomorrow ? L("morgen", "tomorrow") : L("heute", "today"));

  /*----- air quality banner ----------------------------------------------------*/
  if (air_data.valid) {
    uint16_t c = aqi_colour(air_data.aqi);
    s.fillRoundRect(SF(4), AQ_TOP_Y, SCREEN_W - 2 * SF(4), SF(30), SF(5), c);
    icon_haze(&s, SF(12), AQ_TOP_Y + SF(8), SF(14), COL_BLACK);
    snprintf(b, sizeof(b), L("Luftqualität: %s   (AQI %d)", "Air quality: %s   (AQI %d)"),
             air_aqi_label(air_data.aqi), air_data.aqi);
    s.setTextDatum(DAT_TL);
    s.setTextColor(COL_BLACK, c);
    s.drawString(b, SF(34), AQ_TOP_Y + SF(7));
  }
  else {
    s.drawRoundRect(SF(4), AQ_TOP_Y, SCREEN_W - 2 * SF(4), SF(30), SF(5), COL_DKGREY);
    s.setTextDatum(DAT_TL);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(fit_text(s, air_msg[0] ? String(L("Luft: ", "Air: ")) + air_msg
                                        : String(L("Luft: warte auf Daten", "Air: waiting for data")),
                          SCREEN_W - SF(24)), SF(14), AQ_TOP_Y + SF(7));
  }

  /*----- the four pollutants that matter, two by two --------------------------*/
  {
    const int ya = AQ_BAR_Y;
    const int yb = ya + AQ_BAR_PITCH;
    /*  Before the first good fetch the fields are zero rather than NAN — and a bar
     *  sitting at zero reads as a measurement. NAN makes the row show a dash. */
    const bool  ok = air_data.valid;
    const float v0 = ok ? air_data.pm2_5 : NAN;
    const float v1 = ok ? air_data.pm10  : NAN;
    const float v2 = ok ? air_data.no2   : NAN;
    const float v3 = ok ? air_data.o3    : NAN;

    /*  Two columns, the second from the midpoint, so that the pair is balanced at any
     *  width. */
    const int aq_c0 = SF(6);
    const int aq_c1 = SCREEN_W / 2 + SF(6);
    aq_bar(s, aq_c0, ya, "PM2.5", v0, air_reference(0));
    aq_bar(s, aq_c1, ya, "PM10",  v1, air_reference(1));
    aq_bar(s, aq_c0, yb, "NO2",   v2, air_reference(2));
    aq_bar(s, aq_c1, yb, "O3",    v3, air_reference(3));

    s.setTextDatum(DAT_TR);
    s.setTextColor(COL_GREY, COL_BLACK);
    /*  One text line below the second row. */
    s.drawString(L("µg/m³, Balken = EU-Grenzwert", "µg/m³, bar = EU limit"), SCREEN_W - SF(4), AQ_LEGEND_Y);
    s.setTextDatum(DAT_TL);
  }

  /*----- pollen ----------------------------------------------------------------*/
  s.drawFastHLine(0, AQ_LIST_Y - SF(20), SCREEN_W, COL_DKGREY);
  icon_pollen(&s, SF(4), AQ_LIST_Y - SF(17), SF(13), COL_LIME);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);

  if (pollen_data.valid) {
    snprintf(b, sizeof(b), L("Pollenflug %s - %s", "Pollen %s - %s"),
             pollen_tomorrow ? L("morgen", "tomorrow") : L("heute", "today"),
             pollen_data.partregion[0] ? pollen_data.partregion
                                       : pollen_data.region);
  }
  else {
    snprintf(b, sizeof(b), L("Pollenflug: %s", "Pollen: %s"),
             pollen_msg[0] ? pollen_msg : L("warte auf Daten", "waiting for data"));
  }
  s.drawString(fit_text(s, b, SCREEN_W - SF(130)), SF(22), AQ_LIST_Y - SF(18));

  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString(pollen_tomorrow ? L("tippen: heute", "tap: today") : L("tippen: morgen", "tap: tomorrow"),
               SCREEN_W - SF(4), AQ_LIST_Y - SF(18));
  s.setTextDatum(DAT_TL);

  for (int i = 0; i < POLLEN_TYPES; i++) {
    const int y   = AQ_LIST_Y + i * AQ_ROW_H;
    const int bx  = AQ_PL_BAR_X, bw = AQ_PL_BAR_W;
    int8_t    sev = -1;

    if (pollen_data.valid) {
      sev = pollen_tomorrow ? pollen_data.tomorrow[i] : pollen_data.today[i];
    }

    icon_pollen(&s, SF(4), y + 2, SF(12), pollen_colour(sev));
    s.setTextColor(COL_WHITE, COL_BLACK);
    s.drawString(pollen_display_name(i), SF(22), y);

    const int bar_y = y + SF(3), bar_h = SF(11);
    s.drawRect(bx, bar_y, bw, bar_h, COL_DKGREY);
    if (sev > 0) {
      int w = (int)((float)sev / 6.0f * (float)(bw - 2) + 0.5f);
      if (w < 2) w = 2;
      s.fillRect(bx + 1, bar_y + 1, w, bar_h - 2, pollen_colour(sev));
    }

    s.setTextColor((sev >= 4) ? COL_AMBER : COL_GREY, COL_BLACK);
    s.drawString(sev >= 0 ? pollen_label(sev) : "--", AQ_PL_TXT_X, y);
  }

  xSemaphoreGive(data_mux);
}

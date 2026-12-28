/*======================================================================================
 *  weather_small - the weather page of the 480 x 320 panel
 *
 *      +-------------------------------------------+
 *      |                   date                    |
 *      |  today   |   ...    |   ...    |   ...    |      WX_PANEL
 *      +--------+--------------+---------+---------+
 *      | inside | outside,     | moon    | clock   |      WX_IN  WX_OUT  WX_MOON  WX_TIME
 *      |        | wind, rain   |         | sun     |
 *      +--------+--------------+---------+---------+
 *
 *  The arc of the sun (weather_arc.cpp) has no room here. The days look as they do there.
 *  The band of an official warning covers the date, which then stands above the clock.
 *  The clock has no seconds: it is drawn again once a minute (wx_layout_changed()).
 *====================================================================================*/
#include "weather_parts.h"

#if PANEL_WX_LAYOUT == WX_SMALL
#include <Arduino.h>
#include "i18n.h"
#include "nina.h"

/*----- geometry, in this panel's pixels; text by its baseline ----------------------------*/
#define SPLIT_Y         166               /* below: the four columns                     */
#define OUT_X           112
#define MOON_X          272
#define TIME_X          374

#define LABEL_Y         190
#define FIG_Y           229               /* the large figures                           */
#define ROW0_Y          281
#define ROW1_Y          305
#define PAD             12                /* text from a column's left edge              */
#define ROSE_X          (MOON_X - 33)
#define ROSE_Y          222
#define MOON_CY         230               /* its bitmap is 60 px                         */

const int16_t WX_RECT[WX_PARTS][4] = {
  { 0, 0, SCREEN_W, SPLIT_Y },                                          /* WX_PANEL */
  { 0, SPLIT_Y, OUT_X, SCREEN_H - SPLIT_Y },                            /* WX_IN    */
  { OUT_X, SPLIT_Y, MOON_X - OUT_X, SCREEN_H - SPLIT_Y },               /* WX_OUT   */
  { MOON_X, SPLIT_Y, TIME_X - MOON_X, SCREEN_H - SPLIT_Y },             /* WX_MOON  */
  { TIME_X, SPLIT_Y, SCREEN_W - TIME_X, SCREEN_H - SPLIT_Y },           /* WX_TIME  */
};

static uint32_t drawn_min     = 0;        /* the minute the clock was drawn in           */
static int      drawn_day     = -1;
static bool     drawn_evening = false;    /* the first day had the evening's symbol      */

uint32_t wx_layout_changed(void)
{
  uint32_t     what = wx_in_changed() ? 1u << WX_IN : 0;
  const time_t t    = time(NULL);
  if ((uint32_t)(t / 60) != drawn_min) {
    struct tm lt;
    localtime_r(&t, &lt);
    what |= 1u << WX_TIME;
    if (lt.tm_mday != drawn_day || (wx_evening_id() != 0) != drawn_evening) what |= 1u << WX_PANEL;
  }
  return what;
}

/*  "Mittwoch, 14. April"; brief: "Mi, 14. April", or "Mi, 24. Sep." if the month makes it
 *  wider than `w`. Empty while the clock has not been set. */
static const char *date_text(LvPaint &s, bool brief, int w, char *b, size_t n)
{
  struct tm    lt;
  const time_t t = time(NULL);
  localtime_r(&t, &lt);
  *b = 0;
  if (lt.tm_year < 120) return b;

  const char *day = weekday_name(lt.tm_wday), *mon = month_name(lt.tm_mon);
  const bool  en  = cfg.lang == LANG_EN;
  const int   len = !brief ? (int)strlen(day) : en ? 3 : 2;
  snprintf(b, n, en ? "%.*s, %d %s" : "%.*s, %d. %s", len, day, lt.tm_mday, mon);
  if (brief && s.textWidth(b) > w)
    snprintf(b, n, en ? "%.*s, %d %.3s" : "%.*s, %d. %.3s.", len, day, lt.tm_mday, mon);
  return b;
}

/*  A column's background, with the line to its left neighbour. */
static void clear_part(LvPaint &s, int part)
{
  const int16_t *r = WX_RECT[part];
  s.fillRect(r[0], r[1], r[2], r[3], COL_BLACK);
  if (part == WX_PANEL) return;
  s.fillRect(r[0] ? r[0] : PAD, SPLIT_Y, r[0] + r[2] - (r[0] ? r[0] : PAD) - (part == WX_TIME ? PAD : 0), 1, COL_RULE);
  if (r[0]) s.fillRect(r[0], SPLIT_Y + 10, 1, r[3] - 18, COL_RULE);
}

static void draw_days(LvPaint &s)
{
  static const wx_days_t at = { SCREEN_W / OW_DAYS, 48, 83, 131, 153 };
  char b[48];
  clear_part(s, WX_PANEL);
  s.setFont(LVF_SMALL);
  if (!nina_draw_band(s))
    wx_text(s, LVF_SMALL, date_text(s, false, 0, b, sizeof(b)), SCREEN_W / 2, 19, COL_SKYBLUE, DAT_TC);
  drawn_evening = wx_evening_id() != 0;
  drawn_day     = wx_draw_days(s, at);
}

/*  A reading with its symbol. */
static void reading(LvPaint &s, const char *icon, const String &t, int x, int y, uint16_t col)
{
  const lv_image_dsc_t *d = lvp_img_cached(icon);
  if (d) s.drawImage(d, x, y - 5 - (int)d->header.h / 2);
  wx_text(s, LVF_SMALL, t.c_str(), x + 19, y, col);
}

/*  The indoor sensor: temperature, humidity and, with an SCD4x, CO2 in the colour of its
 *  band. The window beside the label says that airing is advised (vent.cpp). */
static void draw_in(LvPaint &s)
{
  char b[16];
  wx_in_drawn();
  clear_part(s, WX_IN);

  const char *label = L("Innen", "Inside");
  wx_text(s, LVF_SMALL, label, PAD, LABEL_Y, COL_LABEL);
  const vent_t v = vent_now();
  if (vent_recommended(v)) icon_window_bold(&s, PAD + s.textWidth(label) + 9, LABEL_Y - 12, 14, 2, vent_colour(v));

  wx_text(s, LVF_HUGE, wx_temp(bme_var.temperature, b, sizeof(b)), PAD - 2, FIG_Y, COL_WHITE);
  reading(s, "/icons/box_humid", val_s(bme_var.humidity, 0, " %"), PAD, ROW0_Y, COL_WHITE);
  if (scd_ok) {
    const int lvl = co2_level(in_co2);
    reading(s, "/icons/box_co2", val_s(in_co2, 0, " ppm"), PAD, ROW1_Y, lvl < 0 ? COL_LABEL : co2_colour(lvl));
  }
}

/*  Temperature, wind, and in words when it rains; a tap opens the next 24 hours. The humidity stands
 *  below the temperature. */
static void draw_out(LvPaint &s)
{
  char      b[16];
  const int x = OUT_X + PAD;
  clear_part(s, WX_OUT);
  wx_text(s, LVF_SMALL, L("Außen", "Outside"), x, LABEL_Y, COL_LABEL);
  reading(s, "/icons/box_humid", val_s(ow_var.humidity, 0, " %"), x, FIG_Y + 23, COL_LABEL);
  wx_text(s, LVF_HUGE, wx_temp(ow_var.temperature, b, sizeof(b)), x - 2, FIG_Y, COL_WHITE);
  wx_text(s, LVF_SMALL, "Wind", ROSE_X, LABEL_Y, COL_LABEL, DAT_TC);
  wx_compass(s, ROSE_X, ROSE_Y);
  outlook_draw_line(s, x, (ROW0_Y + ROW1_Y) / 2 - 5, MOON_X - 4 - x);
}

/*  The moon, with the coming rise and set, the nearer one on top. A tap opens the star map,
 *  whose symbol stands left of the label, on the right half the aurora's window. */
static void draw_moon(LvPaint &s)
{
  const int16_t *r = WX_RECT[WX_MOON];
  const int      x = r[0] + r[2] / 2;
  clear_part(s, WX_MOON);

  const char *label = L("Mond", "Moon");
  wx_text(s, LVF_SMALL, label, x, LABEL_Y, COL_LABEL, DAT_TC);
  const int side = (r[2] / 2 + s.textWidth(label) / 2) / 2;
  sky_draw_icon(s, x - side, LABEL_Y - 14);
  aurora_draw_icon(s, x + side, LABEL_Y - 14);

  s.drawImageLight(wx_moon_img(), x, MOON_CY);
  wx_moon_times(s, x, ROW0_Y, ROW1_Y);
}

/*  The clock and the day's sunrise and sunset; a tap opens the info window. */
static void draw_time(LvPaint &s)
{
  char           b[48];
  const int16_t *r = WX_RECT[WX_TIME];
  const int      x = r[0] + r[2] / 2;
  const time_t   t = time(NULL);
  struct tm      lt;
  localtime_r(&t, &lt);
  drawn_min = (uint32_t)(t / 60);
  clear_part(s, WX_TIME);

  s.setFont(LVF_SMALL);
  if (nina_band_shown()) wx_text(s, LVF_SMALL, date_text(s, true, r[2] - 6, b, sizeof(b)), x, LABEL_Y, COL_SKYBLUE, DAT_TC);
  if (lt.tm_year >= 120) snprintf(b, sizeof(b), "%02d:%02d", lt.tm_hour, lt.tm_min);
  else                   strlcpy(b, "--:--", sizeof(b));
  wx_text(s, LVF_HUGE, b, x, FIG_Y, COL_WHITE, DAT_TC);
  wx_event_row(s, "/icons/arrow_up", ow_var.sun_rise, x, ROW0_Y);
  wx_event_row(s, "/icons/arrow_down", ow_var.sun_set, x, ROW1_Y);
}

void wx_layout_draw(LvPaint &s, int part)
{
  switch (part) {
    case WX_PANEL: draw_days(s); break;
    case WX_IN:    draw_in(s);   break;
    case WX_OUT:   draw_out(s);  break;
    case WX_MOON:  draw_moon(s); break;
    case WX_TIME:  draw_time(s); break;
  }
}
#endif /* WX_SMALL */

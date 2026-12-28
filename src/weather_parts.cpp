/*======================================================================================
 *  weather_parts - what the weather page's two layouts, weather_arc.cpp and
 *  weather_small.cpp, have in common: the code a symbol is chosen by, the days, the wind
 *  rose, the moon, text on its baseline, a time with its symbol
 *====================================================================================*/
#include "weather_parts.h"

#include <Arduino.h>
#include <math.h>
#include "i18n.h"
#include "logring.h"

/*----- codes ------------------------------------------------------------------------------*/

uint32_t wx_code(uint32_t id, float mm, bool snow, float clouds)
{
  if (id >= 300 && id < 700 && mm < WX_TRACE_MM)       /* rain or snow, but none to speak of */
    return clouds < 11 ? 800 : clouds <= 25 ? 801 : clouds <= 50 ? 802 : clouds < 85 ? 803 : 804;
  if (id >= 800 && mm >= WX_TRACE_MM)                  /* dry, but it is not: a shower while */
    return id == 804 ? (snow ? 600 : 500) : (snow ? 620 : 520);          /* the sun is out   */
  return id;
}

uint32_t wx_drops_code(uint32_t id, float mm)
{
  static const uint16_t PLAIN[4] = { 300, 500, 501, 502 }, SHOWER[4] = { 321, 520, 521, 522 };
  const bool plain  = (id >= 300 && id <= 312) || (id >= 500 && id <= 504);
  const bool shower = (id >= 313 && id <= 321) || (id >= 520 && id <= 531);
  if (!plain && !shower) return id;
  const float r = rintf(mm);                           /* to even at .5, as printf() rounds */
  return (plain ? PLAIN : SHOWER)[(r >= WX_RAIN_LOW_MM) + (r >= WX_RAIN_MID_MM) + (r >= WX_RAIN_BIG_MM)];
}

/*  The first column after sunset: the evening is left of today, so the column shows the
 *  hours until midnight from the hourly forecast, with the moon in the symbol - the
 *  wettest of them, or on a dry evening the one now running. Midnight makes it a day column
 *  again. 0 while it is day, or if the hourly series has nothing for now (the daily symbol
 *  stays then). */
uint32_t wx_evening_id(float *mm)
{
  const time_t now = time(NULL);
  const time_t set = (time_t)ow_forecast[0].sunset;
  if (!set || now < set) return 0;

  struct tm a, b;
  localtime_r(&now, &a);
  localtime_r(&set, &b);
  if (a.tm_yday != b.tm_yday) return 0;              /* the forecast is a day old */

  uint32_t id = 0;
  float    most = 0, sum = 0;
  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(50)) == pdTRUE) {
    for (int i = 0; i < (int)ow_hour_n; i++) {
      const ow_hour_t &h  = ow_hour[i];
      const time_t     dt = (time_t)h.dt;
      if (dt + 3600 <= now) continue;
      localtime_r(&dt, &b);
      if (id && b.tm_yday != a.tm_yday) break;
      if (!id || h.precip > most) id = wx_code(h.id, h.precip, h.temp < 1, h.clouds);
      if (h.precip > most) most = h.precip;
      sum += h.precip;
    }
    xSemaphoreGive(data_mux);
  }
  if (mm) *mm = sum;
  return id;
}

/*----- text and figures --------------------------------------------------------------------*/

void wx_text(LvPaint &s, const lv_font_t *f, const char *t, int x, int y, uint16_t col,
             uint8_t datum)
{
  s.setFont(f);
  s.setTextDatum(datum);
  s.setTextColor(col);
  s.drawString(t, x, y - (lv_font_get_line_height(f) - f->base_line));
  s.setFont(LVF_SMALL);
  s.setTextDatum(DAT_TL);
}

static const char *decimal_sign(char *b)
{
  if (cfg.lang != LANG_EN)
    for (char *p = b; *p; p++) if (*p == '.') *p = ',';
  return b;
}

const char *wx_temp(float t, char *b, size_t n)
{
  if (isnan(t)) { strlcpy(b, "--°", n); return b; }
  snprintf(b, n, "%.1f°", t);
  return decimal_sign(b);
}

const char *wx_mm(float mm, char *b, size_t n)
{
  if (!(mm >= WX_TRACE_MM)) *b = 0;
  else snprintf(b, n, "%.*f mm", mm < 0.95f ? 1 : 0, mm);
  return decimal_sign(b);
}

/*----- the days ------------------------------------------------------------------------------*/

/*  The wind of a day: its force in a small ring, and on the rim a pointer to where it comes
 *  from - the big rose's red arrow, which would not fit in here. None in a calm. */
static void draw_day_wind(LvPaint &s, const ow_forecast_t &f, int cx, int cy)
{
  const uint32_t bft = calc_beaufort(f.wind_speed);
  const float    r = AF(17), base = r + 1, tip = r + AF(13), half = AF(9);
  s.drawCircle(cx, cy, AF(17), rgb565(100, 100, 100));
  s.setTextDatum(DAT_MC);
  s.setTextColor(COL_WHITE);
  s.drawString(String(bft), cx, cy);
  s.setTextDatum(DAT_TL);
  if (!bft) return;

  const float w = (float)(f.wind_deg + WIND_ARROW_OFFSET_DEG) * (float)M_PI / 180, ux = sinf(w), uy = -cosf(w);
  const int   n = (int)ceilf(tip) + 1;
  for (int j = -n; j <= n; j++)
    for (int i = -n; i <= n; i++) {
      int in = 0;                         /* of 4 x 4 samples, those inside the pointer  */
      for (int k = 0; k < 16; k++) {
        const float x = i + ((k & 3) - 1.5f) / 4, y = j + ((k >> 2) - 1.5f) / 4;
        const float along = x * ux + y * uy, across = fabsf(x * uy - y * ux);
        in += along >= base && across <= half * (tip - along) / (tip - base);
      }
      if (in) s.blendPixel(cx + i, cy + j, COL_RED, (uint8_t)(in * 255 / 16));
    }
}

/*  A column for each day: name, symbol and wind, highest and lowest temperature, and the
 *  rain or snow if there is any. */
int wx_draw_days(LvPaint &s, const wx_days_t &at)
{
  char b[16];
  printLocalTime();
  float          evening_mm = 0;
  const uint32_t evening = wx_evening_id(&evening_mm);
  for (int i = 0; i < OW_DAYS; i++) {
    const int            x = at.w / 2 + i * at.w;
    const ow_forecast_t &f = ow_forecast[i];
    wx_text(s, LVF_SMALL, i ? weekday_name((timeinfo.tm_wday + i) % 7) : L("Heute", "Today"), x, at.name,
            COL_SKYBLUE, DAT_TC);
    if (!ow_have) continue;               /* no forecast yet                             */

    const int sx = x - AF(28);
    float     mm = f.rain + f.snow;
    if (i == 0 && evening) { mm = evening_mm; drawWeather(s, wx_drops_code(evening, mm), sx, at.sym, true); }
    else drawWeather(s, wx_drops_code(wx_code(f.id, mm, f.snow > f.rain, f.clouds), mm), sx, at.sym);
    draw_day_wind(s, f, x + AF(47), at.sym);

    /*  The day's highest and lowest, centred as a pair. */
    char lo[8];
    snprintf(b, sizeof(b), "%d°", (int)lroundf(f.temp_max));
    snprintf(lo, sizeof(lo), "%d°", (int)lroundf(f.temp_min));
    s.setFont(LVF_DAY);
    const int w = s.textWidth(b);
    s.setFont(LVF_SMALL);
    const int x0 = x - (w + AF(9) + s.textWidth(lo)) / 2;
    wx_text(s, LVF_DAY, b, x0, at.temp, COL_WHITE);
    wx_text(s, LVF_SMALL, lo, x0 + w + AF(9), at.temp, COL_LABEL);

    wx_text(s, LVF_SMALL, wx_mm(mm, b, sizeof(b)), x, at.mm, COL_MM, DAT_TC);
  }
  return timeinfo.tm_mday;
}

/*----- the wind rose -------------------------------------------------------------------------*/

/*  The wind arrow, turned by `ang` about the ring's centre rcx, rcy, its middle `orbit`
 *  above it, anti-aliased. */
static void wind_arrow(LvPaint &s, int rcx, int rcy, int orbit, int aw, int ah, float ang)
{
  s.drawImageRotated(lvp_img_cached(WIND_ARROW_IMG), rcx - aw / 2, rcy - orbit - ah / 2, aw / 2,
                     orbit + ah / 2, ang);
}

/*  Everything is placed from the ring's centre, so ring and arrow cannot drift apart. */
void wx_compass(LvPaint &s, int rcx, int rcy)
{
  static uint16_t aw = 0, ah = 0;
  static bool     asked    = false;   /* the bitmap's size has been looked up */
  static bool     reported = false;   /* ... and the resulting layout logged  */
  int             arrow_orbit = -1;     /* where the arrow goes, once its size is known */

  s.drawCircle(rcx, rcy, WIND_RADIUS, COL_GREY);

  /*  Cardinal ticks; north is the longer, white one. */
  for (int k = 0; k < 4; k++) {
    float    a  = (float)k * (float)M_PI / 2.0f - (float)M_PI / 2.0f;
    int      r0 = (k == 0) ? (WIND_RADIUS - SY(7)) : (WIND_RADIUS - SY(4));
    uint16_t c  = (k == 0) ? COL_WHITE : COL_GREY;

    s.drawLine(rcx + (int)lroundf((float)r0 * cosf(a)),
               rcy + (int)lroundf((float)r0 * sinf(a)),
               rcx + (int)lroundf((float)WIND_RADIUS * cosf(a)),
               rcy + (int)lroundf((float)WIND_RADIUS * sinf(a)), c);
  }

  /*  The hub: the radius the needle should stay clear of, so that the Beaufort
   *  number (up to "12") stays readable. */
  const int tw  = s.textWidth("12");
  const int thh = s.fontHeight();
  int       hub = (int)(sqrtf((float)(tw * tw + thh * thh)) * 0.5f) + 1;
  if (hub < WIND_HUB_R) hub = WIND_HUB_R;

  /*  Where the arrow sits follows from the bitmap's size: a short one travels
   *  round the rim as a pointer tip, a long one goes through the centre as a full
   *  needle - whichever leaves more of it visible outside the hub. Either way it is
   *  centred horizontally on the pivot, so it turns on the spot. */
  if (!asked) {
    asked = true;
    const lv_image_dsc_t *a = lvp_img_cached(WIND_ARROW_IMG);
    if (!a) {
      Log.printf("wind: cannot read %s - no arrow will be drawn\n", WIND_ARROW_IMG);
    }
    else {
      aw = (uint16_t)a->header.w;
      ah = (uint16_t)a->header.h;
    }
  }

  if (aw && ah) {
    int orbit = WIND_RADIUS - ah / 2 - 1;         /* tip just inside the rim */
    int room  = WIND_PIVOT  - ah / 2;             /* and inside its square   */
    if (orbit > room) orbit = room;
    if (orbit < 0)    orbit = 0;

    int inner      = orbit - ah / 2;
    if (inner < hub) inner = hub;
    int vis_orbit  = (orbit + ah / 2) - inner;
    int vis_centre = (ah / 2) - hub;
    if (vis_centre > vis_orbit) orbit = 0;        /* a full needle fits better */

    if (!reported) {
      reported = true;
      Log.printf("wind: arrow %ux%u px in a %dx%d square, pivot %d, ring r%d, "
                    "hub r%d -> orbit r%d (visible %d..%d px from centre)\n",
                    (unsigned)aw, (unsigned)ah, WIND_BOX_PX, WIND_BOX_PX,
                    WIND_PIVOT, WIND_RADIUS, hub, orbit,
                    (orbit - ah / 2 > hub) ? orbit - ah / 2 : hub, orbit + ah / 2);
    }

    arrow_orbit = orbit;
  }

  /*  The number goes on before the arrow: the other way round its background would cut
   *  a notch out of the needle. */
  s.setTextDatum(DAT_MC);
  s.setTextColor(COL_WHITE, COL_BLACK);
  s.drawString(ow_have ? String(ow_var.wind_speed_bft) : String("-"), rcx, rcy);
  s.setTextDatum(DAT_TL);

  if (arrow_orbit >= 0 && ow_have) {
    wind_arrow(s, rcx, rcy, arrow_orbit, aw, ah,
               (float)ow_var.wind_dir + (float)WIND_ARROW_OFFSET_DEG);
  }
}

/*----- the part with the indoor sensor ------------------------------------------------------*/

/*  What it shows, as text: the readings as they are printed, the CO2 band and the colour of
 *  the window symbol. */
static char in_drawn[48] = "";
static void in_state(char *b, size_t n)
{
  const vent_t v = vent_now();
  snprintf(b, n, "%s %s %s %d %u", val_s(bme_var.temperature, 1, "").c_str(),
           val_s(bme_var.humidity, 1, "").c_str(),
           (scd_ok ? val_s(in_co2, 0, "") : val_s(bme_var.pressure, 1, "")).c_str(),
           scd_ok ? co2_level(in_co2) : -1, vent_recommended(v) ? (unsigned)vent_colour(v) : 0u);
}

void wx_in_drawn(void) { in_state(in_drawn, sizeof(in_drawn)); }

bool wx_in_changed(void)
{
  char now[sizeof(in_drawn)];
  in_state(now, sizeof(now));
  return strcmp(now, in_drawn) != 0;
}

/*----- a time with its symbol, the moon ----------------------------------------------------*/

void wx_event_row(LvPaint &s, const char *icon, uint32_t t, int x, int y)
{
  const lv_image_dsc_t *d  = lvp_img_cached(icon);
  const String          tm = t ? strTime(t) : String("--:--");
  const int             iw = d ? (int)d->header.w : 0, w = iw + AF(5) + s.textWidth(tm);
  if (d) s.drawImage(d, x - w / 2, y - AF(7) - (int)d->header.h / 2);
  wx_text(s, LVF_SMALL, tm.c_str(), x - w / 2 + iw + AF(5), y, COL_WHITE);
}

const lv_image_dsc_t *wx_moon_img(void)
{
  char b[32];
  snprintf(b, sizeof(b), "/moon/moonphase_L%u", (unsigned)ow_var.moon_phase);
  return lvp_img_cached(b);
}

/*  Sort key: coming events by their time, then passed ones, then missing ones. */
static uint32_t event_order(uint32_t t, uint32_t now)
{
  if (t == 0)  return UINT32_MAX;
  if (t <= now) return UINT32_MAX - 1;
  return t;
}

void wx_moon_times(LvPaint &s, int x, int y0, int y1)
{
  const uint32_t now       = (uint32_t)time(NULL);
  const bool     set_first = event_order(ow_var.moon_set, now) < event_order(ow_var.moon_rise, now);
  wx_event_row(s, "/icons/moonrise", ow_var.moon_rise, x, set_first ? y1 : y0);
  wx_event_row(s, "/icons/moonset",  ow_var.moon_set,  x, set_first ? y0 : y1);
}

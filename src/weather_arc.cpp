/*======================================================================================
 *  weather_arc — the weather page with the arc of the sun
 *
 *      +---------------------------+---------------+
 *      |        sun's way          | outside, wind |      WX_TIME      WX_OUT
 *      |      clock and date       | rain, frost   |
 *      |                           | inside        |                   WX_IN
 *      +---------+---------+-------+-+-------------+
 *      | today   | ...     | ...     | moon or sun |      WX_PANEL     WX_MOON
 *      +---------+---------+---------+-------------+
 *
 *  Each day has its symbol, the wind as a small rose, highest and lowest temperature, and
 *  the rain if there is any.
 *
 *  By day the sun stands on the arc where the day has got to, sunrise on the left and
 *  sunset on the right; the moon has the last column. After sunset the moon takes the arc
 *  for as long as it is up, between its own rise and set, and the last column gives the
 *  sun's next times. A night without the moon shows how far the night has got, from sunset
 *  to sunrise, and leaves the moon its column.
 *
 *  On panels with PANEL_SKY the weather of the moment is painted behind all that
 *  (weather_sky.cpp); the arc, the clock and the date are then drawn over it.
 *
 *  The clock has no seconds: the arc is drawn again once a minute (wx_layout_changed()).
 *  The windows that open over the page and LVGL's objects are page_weather.cpp's.
 *====================================================================================*/
#include "weather_parts.h"

#if PANEL_WX_LAYOUT == WX_ARC
#include <Arduino.h>
#include <math.h>
#include "astro.h"
#include "i18n.h"
#include "nina.h"
#include "weather_sky.h"

/*----- geometry, in pixels of the 800 x 480 panel (weather_parts.h) ---------------------*/
#define SPLIT_X         ARC_W              /* right of the arc: outside and inside        */
#define SPLIT_Y         AY(284)            /* below: the days                             */
#define IN_Y            AY(166)
#define DAY_W           AX(160)            /* four days and the moon, equally wide        */
#define SIDE_X0         (OW_DAYS * DAY_W)  /* the moon's column                           */

#define ARC_RY          AY(190)
#define ARC_RY_WARNED   AY(158)            /* under the band of an official warning       */
#define MOON_R          AY(45)             /* its bitmap is 90 px                         */
#define SUN_W           AX(60)             /* the clear-sky symbol, made smaller          */

#define SIDE_X          AX(552)            /* labels and figures of outside and inside    */
#define ROSE_X          AX(752)

const int16_t WX_RECT[WX_PARTS][4] = {
  { 0, SPLIT_Y, OW_DAYS * DAY_W, SCREEN_H - SPLIT_Y },                  /* WX_PANEL */
  { SPLIT_X, IN_Y, SCREEN_W - SPLIT_X, SPLIT_Y - IN_Y },                /* WX_IN    */
  { SPLIT_X, 0, SCREEN_W - SPLIT_X, IN_Y },                             /* WX_OUT   */
  { SIDE_X0, SPLIT_Y, SCREEN_W - SIDE_X0, SCREEN_H - SPLIT_Y },         /* WX_MOON  */
  { 0, 0, SPLIT_X, SPLIT_Y },                                           /* WX_TIME  */
};

static void clear_part(LvPaint &s, int part)
{
  const int16_t *r = WX_RECT[part];
  s.fillRect(r[0], r[1], r[2], r[3], COL_BLACK);
}

/*----- what is on the arc -----------------------------------------------------------------*/

enum { ON_SUN, ON_MOON, ON_NIGHT };       /* ON_NIGHT: neither of them is up             */
typedef struct {
  uint8_t  on;
  uint32_t from, to;                      /* the arc's two ends; 0 = not known           */
  float    done;                          /* how much of it is over, 0..1                */
} arc_t;

#define HORIZON_DEG   (-0.833)            /* the upper limb, with the air's refraction   */

static bool moon_up(uint32_t t)
{
  astro_pos_t p;
  astro_body(BODY_MOON, t, latitude, longitude, &p);
  return p.alt > HORIZON_DEG;
}

/*  The moonrise or moonset next to `t`, looking back (dir -1) or ahead (+1) from a moment at
 *  which the moon is up; 0 if there is none within a day. OpenWeather sends the coming
 *  times only, and the arc wants the rise that has been. */
static uint32_t moon_event(uint32_t t, int dir)
{
  uint32_t up = t;
  for (int i = 0; i < 48; i++) {
    uint32_t down = up + dir * 1800;
    if (moon_up(down)) { up = down; continue; }
    while ((up > down ? up - down : down - up) > 30) {
      const uint32_t mid = up + ((int32_t)down - (int32_t)up) / 2;
      if (moon_up(mid)) up = mid; else down = mid;
    }
    return up;
  }
  return 0;
}

static void arc_now(arc_t *a)
{
  /*  The moon's passage is worked out once and kept: some thirty positions. */
  static uint32_t m_from = 0, m_to = 0;
  static float    m_lat = NAN, m_lon = NAN;

  const uint32_t now = (uint32_t)time(NULL);
  uint32_t rise = ow_var.sun_rise, set = ow_var.sun_set;
  *a = { ON_NIGHT, 0, 0, 0 };
  if (!rise || !set || now < 1700000000UL) return;
  while (now >= rise + 86400) { rise += 86400; set += 86400; }    /* a forecast of yesterday */

  if (now >= rise && now < set) { a->on = ON_SUN; a->from = rise; a->to = set; }
  else {
    if (now < m_from || now >= m_to || m_lat != latitude || m_lon != longitude) {
      m_from = m_to = 0;
      m_lat = latitude;
      m_lon = longitude;
      if (moon_up(now)) { m_from = moon_event(now, -1); m_to = moon_event(now, 1); }
    }
    if (m_from && m_to) { a->on = ON_MOON; a->from = m_from; a->to = m_to; }
    else if (now < rise) { a->from = set - 86400; a->to = rise; }
    else                 { a->from = set; a->to = rise + 86400; }
  }
  a->done = min(1.0f, max(0.0f, (float)(now - a->from) / (float)(a->to - a->from)));
}

/*  The arc's height: lower while the band of an official warning takes the top. */
static bool warned(void)
{
  return nina_band_shown();
}

static int arc_ry(void) { return warned() ? ARC_RY_WARNED : ARC_RY; }

static void arc_point(const arc_t &a, int *x, int *y)
{
  const float w = (float)M_PI * (1.0f - a.done);
  *x = ARC_CX + (int)lroundf(ARC_RX * cosf(w));
  *y = ARC_HZ - (int)lroundf(arc_ry() * sinf(w));
}

static uint32_t drawn_min = 0;            /* the minute the arc was drawn in             */
static int      drawn_day = -1;
static uint8_t  drawn_on  = 255;

bool arc_moon_at(int x, int y)
{
  arc_t a;
  int   mx, my;
  arc_now(&a);
  if (a.on != ON_MOON) return false;
  arc_point(a, &mx, &my);
  return (x - mx) * (x - mx) + (y - my) * (y - my) <= MOON_R * MOON_R && y < ARC_HZ;
}

uint32_t wx_layout_changed(void)
{
  uint32_t     what = wx_in_changed() ? 1u << WX_IN : 0;
  const time_t t    = time(NULL);
  if ((uint32_t)(t / 60) != drawn_min) {
    struct tm lt;
    arc_t     a;
    localtime_r(&t, &lt);
    arc_now(&a);
    what |= 1u << WX_TIME;
    if (a.on != drawn_on)        what |= 1u << WX_MOON | 1u << WX_PANEL;   /* the evening's symbol */
    if (lt.tm_mday != drawn_day) what |= 1u << WX_PANEL;
  }
  return what;
}

/*----- the arc ------------------------------------------------------------------------------*/

/*  The sky under the arc, a little lighter towards the horizon. RGB565 has some seven steps
 *  for that, which would show as bands: a 4 x 4 pattern mixes neighbouring ones. */
static void draw_sky_fill(LvPaint &s, int ry, bool night)
{
  static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
  static const uint8_t top[2][3] = { { 8, 20, 44 }, { 4, 6, 16 } }, add[2][3] = { { 26, 34, 44 }, { 10, 14, 34 } };

  for (int y = ARC_HZ - ry; y < ARC_HZ; y++) {
    const float u  = (float)(ARC_HZ - y) / ry;
    const int   hw = (int)(ARC_RX * sqrtf(max(0.0f, 1 - u * u)));
    if (!s.visible(ARC_CX - hw, y, 2 * hw + 1, 1)) continue;
    int v[3];                                          /* in sixteenths of a colour step   */
    for (int i = 0; i < 3; i++) {
      const float c = top[night][i] + add[night][i] * (1 - u);
      v[i] = (int)(c * (i == 1 ? 63 : 31) * 16 / 255);
    }
    uint16_t c4[4];
    for (int i = 0; i < 4; i++) {
      const int b = bayer[y & 3][i];
      c4[i] = (uint16_t)(((v[0] + b) >> 4) << 11 | ((v[1] + b) >> 4) << 5 | ((v[2] + b) >> 4));
    }
    if (c4[0] == c4[1] && c4[1] == c4[2] && c4[2] == c4[3]) s.drawFastHLine(ARC_CX - hw, y, 2 * hw + 1, c4[0]);
    else for (int x = ARC_CX - hw; x <= ARC_CX + hw; x++) s.drawPixel(x, y, c4[x & 3]);
  }
}

/*  The arc's line with smooth edges: `w0` pixels wide in c0 up to the point x = to, from
 *  there `w1` in c1. A pixel's distance from the ellipse comes from its slope there. */
static void draw_arc_line(LvPaint &s, int ry, int to, float w0, uint16_t c0, float w1, uint16_t c1)
{
  const float rx2 = (float)ARC_RX * ARC_RX, ry2 = (float)ry * ry;
  for (int dy = 0; dy <= ry + 3; dy++) {
    const int y = ARC_HZ - dy;
    if (!s.visible(ARC_CX - ARC_RX - 3, y, 2 * ARC_RX + 7, 1)) continue;
    const float uo = (float)dy / (ry + 3), ui = (float)dy / (ry - 3);
    const int   xo = (int)ceilf((ARC_RX + 3) * sqrtf(max(0.0f, 1 - uo * uo)));
    const int   xi = ui < 1 ? (int)((ARC_RX - 3) * sqrtf(1 - ui * ui)) : 0;
    for (int dx = xi; dx <= xo; dx++) {
      const float q    = dx * dx / rx2 + dy * dy / ry2, g = sqrtf(q);
      const float dist = fabsf(g - 1) * g / sqrtf(dx * dx / (rx2 * rx2) + dy * dy / (ry2 * ry2));
      for (int side = dx ? -1 : 1; side <= 1; side += 2) {
        const int   x = ARC_CX + side * dx;
        const bool  over = x <= to;
        const float a = (over ? w0 : w1) / 2 + 0.5f - dist;
        if (a > 0) s.blendPixel(x, y, over ? c0 : c1, (uint8_t)(min(1.0f, a) * 255));
      }
    }
  }
}

/*  A small disc with a smooth edge. */
static void draw_dot(LvPaint &s, int x, int y, float r, uint16_t c)
{
  const int n = (int)ceilf(r);
  for (int j = -n; j <= n; j++)
    for (int i = -n; i <= n; i++) {
      const float a = r + 0.5f - sqrtf((float)(i * i + j * j));
      if (a > 0) s.blendPixel(x + i, y + j, c, (uint8_t)(min(1.0f, a) * 255));
    }
}

static void draw_stars(LvPaint &s, int ry)
{
  /*  From the middle of the horizon, in thousandths of the two radii; size 0 or 1. */
  static const int16_t star[][3] = { { -640, 470, 1 }, { -510, 230, 0 }, { -400, 740, 0 }, { -240, 870, 1 },
                                     { -20, 920, 0 }, { 160, 770, 1 }, { -560, 620, 0 }, { 560, 250, 1 },
                                     { -750, 170, 0 }, { -120, 720, 0 }, { 420, 640, 0 }, { 700, 430, 0 } };
  for (const auto &p : star) {
    const int x = ARC_CX + p[0] * ARC_RX / 1000, y = ARC_HZ - p[1] * ry / 1000;
    draw_dot(s, x, y, p[2] ? 1.7f : 1.1f, rgb565(215, 220, 235));
  }
}

static void draw_clock(LvPaint &s, uint16_t date_col)
{
  char         b[48];
  const time_t t = time(NULL);
  struct tm    lt;
  localtime_r(&t, &lt);
  const bool set = lt.tm_year >= 120;     /* the clock has been set                      */
  if (set) snprintf(b, sizeof(b), "%02d:%02d", lt.tm_hour, lt.tm_min);
  else     strlcpy(b, "--:--", sizeof(b));
  wx_text(s, LVF_HUGE, b, ARC_CX, AY(168), COL_WHITE, DAT_TC);
  if (!set) return;
  const char *day = weekday_name(lt.tm_wday), *mon = month_name(lt.tm_mon);
  if (cfg.lang == LANG_EN) snprintf(b, sizeof(b), "%s, %d %s", day, lt.tm_mday, mon);
  else                     snprintf(b, sizeof(b), "%s, %d. %s", day, lt.tm_mday, mon);
  wx_text(s, LVF_SMALL, b, ARC_CX, AY(208), date_col, DAT_TC);
}

/*  The horizon, and below it the two times. */
static void draw_horizon(LvPaint &s, const arc_t &a, uint16_t col)
{
  s.fillRect(0, ARC_HZ, SPLIT_X, SPLIT_Y - ARC_HZ, COL_BLACK);
  const int left  = PANEL_SKY ? 0 : ARC_CX - ARC_RX - AX(30);         /* a sky begins at the edge */
  const int right = SKY_WIDE ? 2 * ARC_CX : ARC_CX + ARC_RX + AX(30);
  s.fillRect(left, ARC_HZ, right - left, 2, rgb565(110, 110, 110));
  if (!a.from) return;
  wx_text(s, LVF_SMALL, strTime(a.from).c_str(), ARC_CX - ARC_RX, ARC_HZ + AF(24), col, DAT_TC);
  wx_text(s, LVF_SMALL, strTime(a.to).c_str(), ARC_CX + ARC_RX, ARC_HZ + AF(24), col, DAT_TC);
}

static uint16_t arc_col(const arc_t &a) { return a.on == ON_MOON ? COL_SILVER : COL_SUN; }

static void draw_moon(LvPaint &s, int x, int y, int r)
{
  s.fillCircle(x, y, r, COL_BLACK);
  s.drawImageLight(wx_moon_img(), x, y);
}

#if PANEL_SKY
/*----- ... with the sky behind it ------------------------------------------------------------*/

static bool  with_sky = false;
static arc_t sky_arc;                     /* as wx_layout_prepare() found it              */

/*  What stands before the sky. The sun is not here: there it is a light, not a symbol. */
static void draw_before_sky(LvPaint &s)
{
  int bx, by;
  const arc_t &a = sky_arc;
  arc_point(a, &bx, &by);
  draw_arc_line(s, arc_ry(), a.from ? bx : -1, 4, a.on == ON_NIGHT ? rgb565(110, 118, 140) : arc_col(a), 2,
                a.on == ON_SUN ? rgb565(184, 204, 230) : rgb565(107, 122, 158));
  if (a.on == ON_MOON) draw_moon(s, bx, by, AY(37));
  else if (a.on == ON_NIGHT && a.from) draw_dot(s, bx, by, AF(5), COL_SILVER);
  draw_clock(s, rgb565(158, 219, 255));
}

/*  The rows under the band of a warning (nina_draw_band()). */
static int band_h(void) { return warned() ? NINA_BAND_H : 0; }

void wx_layout_prepare(void)
{
  int bx, by;
  arc_now(&sky_arc);
  arc_point(sky_arc, &bx, &by);
  const time_t t = time(NULL);
  struct tm    lt;
  localtime_r(&t, &lt);
  const uint32_t now = (uint32_t)(t / 60), day = (uint32_t)lt.tm_yday;
  const wsky_arc_t w = { (int16_t)arc_ry(), (int16_t)bx, (int16_t)by,
                         (uint8_t)(sky_arc.on == ON_SUN ? WSKY_SUN : sky_arc.on == ON_MOON ? WSKY_MOON : WSKY_NONE),
                         now, (uint32_t)(day * 256 + ow_var.moon_phase * 8 + cfg.lang * 4 + sky_arc.on) };
  with_sky = wsky_prepare(w, draw_before_sky);
  if (!with_sky) return;
  drawn_min = now;
  drawn_on  = sky_arc.on;
}

bool wx_layout_minute(void)
{
  wx_layout_prepare();
  return with_sky && wsky_show(band_h());
}

bool wx_layout_animate(lv_area_t *a)
{
  bool anew;
  int  y0 = band_h(), y1 = 0;
  if (!wsky_step(&anew, &y0, &y1)) return false;
  if (anew) {                             /* the first sky brings all of the part along  */
    wx_layout_prepare();
    *a = { 0, 0, SPLIT_X - 1, SPLIT_Y - 1 };
    return true;
  }
  y0 = max(y0, band_h());
  *a = { 0, y0, SPLIT_X - 1, y1 - 1 };
  return y0 < y1;
}

bool wx_layout_covers(LvPaint &s)
{
  return with_sky && !s.visible(SPLIT_X, 0, SCREEN_W - SPLIT_X, SCREEN_H) && !s.visible(0, SPLIT_Y, SCREEN_W, SCREEN_H - SPLIT_Y);
}
#endif

static void draw_arc(LvPaint &s)
{
  arc_t a;
  int   bx, by;
#if PANEL_SKY
  if (with_sky) {
    wsky_draw(s);
    if (s.visible(0, ARC_HZ, SPLIT_X, SPLIT_Y - ARC_HZ)) draw_horizon(s, sky_arc, arc_col(sky_arc));
    if (s.visible(0, 0, SPLIT_X, band_h())) nina_draw_band(s);
    return;
  }
#endif
  arc_now(&a);
  drawn_min = (uint32_t)(time(NULL) / 60);
  drawn_on  = a.on;
  clear_part(s, WX_TIME);

  const int      ry  = arc_ry();
  const uint16_t col = arc_col(a);
  draw_sky_fill(s, ry, a.on != ON_SUN);
  if (a.on != ON_SUN) draw_stars(s, ry);
  arc_point(a, &bx, &by);
  draw_arc_line(s, ry, a.from ? bx : -1, 4, a.on == ON_NIGHT ? rgb565(110, 118, 140) : col, 2,
                a.on == ON_SUN ? rgb565(90, 120, 150) : rgb565(70, 82, 104));

  /*  The sun or the moon, in a gap of the line; whatever is below the horizon goes. */
  if (a.on == ON_SUN) {
    s.fillCircle(bx, by, SUN_W * 2 / 5, COL_BLACK);
    s.drawImageLight(lvp_img_cached("/weather/symb01"), bx, by, SUN_W);
  }
  else if (a.on == ON_MOON) draw_moon(s, bx, by, MOON_R);
  else if (a.from) draw_dot(s, bx, by, AF(5), COL_SILVER);
  draw_horizon(s, a, col);
  draw_clock(s, COL_SKYBLUE);
  nina_draw_band(s);
}

/*----- outside and inside ---------------------------------------------------------------------*/

/*  A reading with its symbol before it, y the baseline. Gives the x where it ends. */
static int reading(LvPaint &s, const char *icon, const String &t, int x, int y, uint16_t col)
{
  const lv_image_dsc_t *d = lvp_img_cached(icon);
  if (d) {
    s.drawImage(d, x, y - AF(7) - (int)d->header.h / 2);
    x += (int)d->header.w + AF(3);
  }
  wx_text(s, LVF_SMALL, t.c_str(), x, y, col);
  return x + s.textWidth(t);
}

/*  The label of a part and, beside it, the humidity: beside the figure outside there is no room,
 *  "-10,5°" reaches to the rose. Gives the x where it ends. */
static int label_humidity(LvPaint &s, const char *label, float humidity, int y)
{
  wx_text(s, LVF_SMALL, label, SIDE_X, y, COL_LABEL);
  return reading(s, "/icons/box_humid", val_s(humidity, 0, " %"), SIDE_X + s.textWidth(label) + AF(7), y, COL_LABEL);
}

/*  Temperature, wind, and in words when it rains; a tap opens the next 24 hours. */
static void draw_out(LvPaint &s)
{
  char      b[16];
  const int d = warned() ? AY(14) : 0;     /* down, out of the way of the band            */
  clear_part(s, WX_OUT);
  label_humidity(s, L("Außen", "Outside"), ow_var.humidity, AY(38) + d);
  wx_text(s, LVF_HUGE, wx_temp(ow_var.temperature, b, sizeof(b)), SIDE_X - AX(6), AY(100) + d * 6 / 7, COL_WHITE);
  wx_text(s, LVF_SMALL, "Wind", ROSE_X, AY(38) + d, COL_LABEL, DAT_TC);
  wx_compass(s, ROSE_X, AY(81) + d);
  outlook_draw_line(s, SIDE_X, AY(136) + d / 2, SCREEN_W - AX(8) - SIDE_X);
  nina_draw_band(s);
}

/*  The indoor sensor: temperature, humidity and, with an SCD4x, CO2 in the colour of its
 *  band. The window after them says that airing is advised (vent.cpp). */
static void draw_in(LvPaint &s)
{
  char b[16];
  wx_in_drawn();
  clear_part(s, WX_IN);

  const int    end = label_humidity(s, L("Innen", "Inside"), bme_var.humidity, AY(192));
  const vent_t v   = vent_now();
  if (vent_recommended(v)) icon_window_bold(&s, end + AF(16), AY(192) - AF(16), AF(18), 2, vent_colour(v));

  wx_temp(bme_var.temperature, b, sizeof(b));
  wx_text(s, LVF_FIG, b, SIDE_X - AX(2), AY(238), COL_WHITE);
  if (!scd_ok) return;
  const int lvl = co2_level(in_co2);
  s.setFont(LVF_FIG);
  const int x = SIDE_X - AX(2) + s.textWidth(b) + AF(14);
  reading(s, "/icons/box_co2", val_s(in_co2, 0, " ppm"), x, AY(238), lvl < 0 ? COL_LABEL : co2_colour(lvl));
}

/*----- the days and the last column --------------------------------------------------------------*/

static void draw_rule(LvPaint &s) { s.drawFastHLine(AX(20), SPLIT_Y, SCREEN_W - AX(40), COL_RULE); }

static void draw_days(LvPaint &s)
{
  static const wx_days_t at = { DAY_W, AY(316), AY(362), AY(434), AY(463) };
  clear_part(s, WX_PANEL);
  draw_rule(s);
  drawn_day = wx_draw_days(s, at);
}

/*  The moon, with the coming rise and set, the nearer one on top; while it is on the arc
 *  the sun's next times. A tap opens the star map, whose symbol stands left of the label. */
static void draw_side(LvPaint &s)
{
  const uint32_t now = (uint32_t)time(NULL);
  const int      x = SIDE_X0 + DAY_W / 2, y = AY(316);
  arc_t          a;
  arc_now(&a);
  clear_part(s, WX_MOON);
  draw_rule(s);

  const char *label = a.on == ON_MOON ? L("Sonne", "Sun") : L("Mond", "Moon");
  wx_text(s, LVF_SMALL, label, x, y, COL_SKYBLUE, DAT_TC);
  const int half = s.textWidth(label) / 2, side = (DAY_W / 2 + half) / 2, top = y - AF(19);
  sky_draw_icon(s, x - side, top);
  aurora_draw_icon(s, x + side, top);

  if (a.on == ON_MOON) {
    uint32_t rise = ow_var.sun_rise, set = ow_var.sun_set;
    if (rise && set) {
      while (rise <= now) rise += 86400;
      while (set <= now)  set  += 86400;
      for (const ow_forecast_t &f : ow_forecast) {     /* the coming days' own, where known */
        if (f.sunrise > now) { rise = f.sunrise; break; }
      }
      for (const ow_forecast_t &f : ow_forecast) {
        if (f.sunset > now) { set = f.sunset; break; }
      }
    }
    wx_event_row(s, "/icons/arrow_up", rise, x, AY(369));
    wx_event_row(s, "/icons/arrow_down", set, x, AY(417));
    return;
  }

  s.drawImageLight(wx_moon_img(), x, AY(372));
  wx_moon_times(s, x, AY(443), AY(443) + AF(25));
}

void wx_layout_draw(LvPaint &s, int part)
{
  switch (part) {
    case WX_PANEL: draw_days(s); break;
    case WX_IN:    draw_in(s);   break;
    case WX_OUT:   draw_out(s);  break;
    case WX_MOON:  draw_side(s); break;
    case WX_TIME:  draw_arc(s);  break;
  }
}
#endif /* WX_ARC */

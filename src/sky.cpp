/*======================================================================================
 *  sky — the star map
 *
 *  The whole sky as a circle, the way a planisphere is held overhead: horizon at
 *  the edge, zenith in the middle, north at the top and - because you look up at
 *  it - east on the LEFT. Stars down to cfg.star_mag with constellation lines, the
 *  planets, the moon and the sun, the satellites with ten minutes of their path,
 *  and beside the circle the planets and satellites above the horizon by name.
 *
 *  Opened from the moon's part of the weather page. A tap on a symbol or a name selects
 *  it; the X in the top right corner goes back to the weather page. ui_task only.
 *
 *  With the ISS among the satellites the right column also lists its next visible
 *  passes (sat_pass.h). A tap on one shows the preview: the whole map as it will be at
 *  that pass, with the station's path across it. Any other tap goes back to now.
 *====================================================================================*/
#include <Arduino.h>
#include <Sgp4.h>
#include "ui.h"
#include "astro.h"
#include "satellites.h"
#include "sat_pass.h"
#include "i18n.h"
#include "sky_data.h"

volatile bool sky_open = false;

#define SKY_REFRESH_MS   (10UL * 1000UL)          /* satellites move: redraw that often */
#define SKY_TIMEOUT_MS   (10UL * 60UL * 1000UL)   /* back to the start page after that  */
#define SKY_TRACK_MIN    10                       /* minutes of path ahead              */
#define SKY_HITS         (BODY_COUNT + SAT_MAX)

static uint32_t sky_open_ms  = 0;
static uint32_t sky_drawn_ms = 0;

/*  What can be tapped, as drawn last time. */
#define SKY_K_BODY   0
#define SKY_K_SAT    1
#define SKY_K_PASS   2                                   /* rows only */
typedef struct { int16_t x, y; uint8_t kind; uint8_t idx; } sky_hit_t;
static sky_hit_t sky_hit[SKY_HITS];
static int       sky_hit_n   = 0;
static int8_t    sky_sel_kind = -1;      /* the selection: -1 none */
static uint8_t   sky_sel_idx  = 0;

/*  The rows of the two name tables, as drawn last time: a tap on a name selects
 *  that object as a tap on its symbol would. */
#define SKY_ROWS_MAX     (BODY_COUNT + 16 + SAT_PASS_MAX)
typedef struct { int16_t x0, y0, x1, y1; uint8_t kind; uint8_t idx; } sky_row_t;
static sky_row_t sky_row[SKY_ROWS_MAX];
static int       sky_row_n = 0;

/*  The passes as listed last time, and the one being previewed - a copy, because the
 *  list is renewed behind the page's back. Two entries are the same pass if they rise
 *  within SKY_PASS_SAME of each other: new elements move a pass by seconds, while the
 *  next one is an orbit, 93 minutes, away. */
#define SKY_PASS_SAME    (20L * 60L)
static sat_pass_t sky_pass[SAT_PASS_MAX];
static int        sky_pass_n = 0;
static sat_pass_t sky_pv;
static bool       sky_pv_on  = false;

static bool same_pass(const sat_pass_t &a, const sat_pass_t &b)
{
  return labs((long)(int32_t)(a.rise - b.rise)) < SKY_PASS_SAME;
}

/*  Catalogue positions precessed to today, made once: precession moves a star by
 *  about a minute of arc a year, so once a boot is plenty. */
static float *sky_star_ra = nullptr, *sky_star_dec = nullptr;
static float *sky_line_ra = nullptr, *sky_line_dec = nullptr;

/*  The satellites above the horizon, for the table: index, altitude, sunlit. In PSRAM
 *  with the rest: 1.4 kB that internal RAM is short of. */
typedef struct { uint8_t idx; int8_t lit; float el; } sky_up_t;
static sky_up_t *sky_up = nullptr;

static bool sky_prepare(void)
{
  if (sky_star_ra) return true;
  const uint32_t now = (uint32_t)time(nullptr);
  if (now < 1600000000UL) return false;
  sky_star_ra  = (float *)heap_caps_malloc(sizeof(float) * SKY_STARS, MALLOC_CAP_SPIRAM);
  sky_star_dec = (float *)heap_caps_malloc(sizeof(float) * SKY_STARS, MALLOC_CAP_SPIRAM);
  sky_line_ra  = (float *)heap_caps_malloc(sizeof(float) * SKY_LINE_PTS, MALLOC_CAP_SPIRAM);
  sky_line_dec = (float *)heap_caps_malloc(sizeof(float) * SKY_LINE_PTS, MALLOC_CAP_SPIRAM);
  sky_up       = (sky_up_t *)heap_caps_malloc(sizeof(sky_up_t) * SAT_MAX, MALLOC_CAP_SPIRAM);
  if (!sky_star_ra || !sky_star_dec || !sky_line_ra || !sky_line_dec || !sky_up) return false;
  for (int i = 0; i < SKY_STARS; i++) {
    double ra, dec;
    astro_precess(SKY_STAR[i].ra * (360.0 / 65536.0), SKY_STAR[i].dec * (90.0 / 32767.0), now, &ra, &dec);
    sky_star_ra[i] = (float)ra; sky_star_dec[i] = (float)dec;
  }
  for (int i = 0; i < SKY_LINE_PTS; i++) {
    double ra, dec;
    astro_precess(SKY_LINE_PT[i].ra * (360.0 / 65536.0), SKY_LINE_PT[i].dec * (90.0 / 32767.0), now, &ra, &dec);
    sky_line_ra[i] = (float)ra; sky_line_dec[i] = (float)dec;
  }
  return true;
}

/*  The geometry, the same for drawing and for taps. */
/*  The circle fills the height, but leaves at least SF(100) either side for the
 *  texts - on the small panel that makes it a little smaller. */
#define SKY_R_H    (SCREEN_H / 2 - SF(16))
#define SKY_R_W    (SCREEN_W / 2 - SF(10) - SF(100))
#define SKY_R      (SKY_R_H < SKY_R_W ? SKY_R_H : SKY_R_W)
#define SKY_CX     (SCREEN_W / 2)
#define SKY_CY     (SCREEN_H / 2)
#define SKY_X_SZ   SF(30)
#define SKY_X_X    (SCREEN_W - SKY_X_SZ - SF(6))
#define SKY_X_Y    SF(6)

static inline void sky_xy(float alt, float az, int *x, int *y)
{
  const float r = SKY_R * (90.0f - alt) / 90.0f;
  const float a = az * (float)(M_PI / 180.0);
  *x = SKY_CX - (int)lroundf(r * sinf(a));
  *y = SKY_CY - (int)lroundf(r * cosf(a));
}

/*  Star colour from its temperature (k100 = kelvin / 100), dimmed for faint stars. */
static uint16_t star_colour(uint8_t k100, float bright)
{
  uint8_t r, g, b;
  if      (k100 >= 100) { r = 175; g = 195; b = 255; }
  else if (k100 >= 75)  { r = 225; g = 232; b = 255; }
  else if (k100 >= 60)  { r = 255; g = 250; b = 235; }
  else if (k100 >= 50)  { r = 255; g = 236; b = 185; }
  else if (k100 >= 35)  { r = 255; g = 205; b = 145; }
  else                  { r = 255; g = 175; b = 125; }
  return rgb565((uint8_t)(r * bright), (uint8_t)(g * bright), (uint8_t)(b * bright));
}

/*  The start-page symbol: one large four-pointed sparkle, a small one and a dot. */
static void draw_sparkle(LvPaint &s, float cx, float cy, float r, uint16_t c)
{
  const float k = r * 0.26f;
  const int x = (int)cx, y = (int)cy;
  s.fillTriangle(x, (int)(cy - r), (int)(cx - k), y, (int)(cx + k), y, c);
  s.fillTriangle(x, (int)(cy + r), (int)(cx - k), y, (int)(cx + k), y, c);
  s.fillTriangle((int)(cx - r), y, x, (int)(cy - k), x, (int)(cy + k), c);
  s.fillTriangle((int)(cx + r), y, x, (int)(cy - k), x, (int)(cy + k), c);
}

static void draw_star_icon(LvPaint &s, int x0, int y0, int sz)
{
  const uint16_t gold  = rgb565(255, 236, 160);
  const uint16_t white = COL_WHITE;
  draw_sparkle(s, x0 + sz * 0.42f, y0 + sz * 0.58f, sz * 0.42f, gold);
  s.fillCircle(x0 + (int)(sz * 0.42f), y0 + (int)(sz * 0.58f), sz / 12 + 1, white);
  draw_sparkle(s, x0 + sz * 0.82f, y0 + sz * 0.20f, sz * 0.18f, gold);
  s.fillCircle(x0 + (int)(sz * 0.12f), y0 + (int)(sz * 0.14f), sz > 24 ? 1 : 0, white);
}

#define SKY_ICON_SZ   SF(20)

/*  Name and up to four short lines of facts about the selected object - short,
 *  because on the small panel the column beside the circle is 100 px wide. False
 *  if the object is no longer above the horizon. */
static bool sky_describe(char l[5][40], uint32_t now)
{
  for (int i = 0; i < 5; i++) l[i][0] = '\0';
  if (sky_sel_kind == SKY_K_BODY) {
    astro_pos_t p;
    astro_body((astro_body_t)sky_sel_idx, now, latitude, longitude, &p);
    if (p.alt < 0) return false;
    strlcpy(l[0], astro_body_name((astro_body_t)sky_sel_idx), 40);
    snprintf(l[1], 40, L("Höhe %.0f°", "alt. %.0f°"), p.alt);
    snprintf(l[2], 40, L("Richtung %s", "dir. %s"), compass_point((uint32_t)(p.az + 0.5)));
    if (sky_sel_idx == BODY_MOON) {
      snprintf(l[3], 40, L("zu %.0f %%", "%.0f %%"), p.phase * 100.0);
      strlcpy(l[4], L("beleuchtet", "lit"), 40);
    }
    else if (sky_sel_idx != BODY_SUN && !isnan(p.mag)) {
      snprintf(l[3], 40, "%.1f mag", p.mag);
    }
    return true;
  }
  if (sky_sel_kind == SKY_K_SAT) {
    bool ok = false;
    sat_lock();
    Sgp4 *st = sat_get(sky_sel_idx);
    if (st) {
      st->findsat((unsigned long)now);
      if (st->satEl >= 0) {
        ok = true;
        strlcpy(l[0], st->satName, 40);
        snprintf(l[1], 40, L("Höhe %.0f°", "alt. %.0f°"), st->satEl);
        snprintf(l[2], 40, L("Richtung %s", "dir. %s"), compass_point((uint32_t)(st->satAz + 0.5)));
        snprintf(l[3], 40, "%.0f km", st->satDist);
        strlcpy(l[4], st->satVis == -1 ? L("Taghimmel", "daylight")
                    : (st->satVis >= 500 ? L("sichtbar", "visible") : L("im Schatten", "in shadow")), 40);
      }
    }
    sat_unlock();
    return ok;
  }
  return false;
}

/*  The satellite symbol, a small diamond. */
static void sky_diamond(LvPaint &s, int x, int y, int r, uint16_t c)
{
  s.fillTriangle(x, y - r, x - r, y, x + r, y, c);
  s.fillTriangle(x, y + r, x - r, y, x + r, y, c);
}

/*--------------------------------------------------------------------------------------
 *  A pass of the ISS
 *------------------------------------------------------------------------------------*/

/*  Screen points the time labels have to keep clear of. */
#define PASS_PTS   96
typedef struct { struct { int16_t x, y; } p[PASS_PTS]; int n; } pass_pts_t;

static void pts_add(pass_pts_t *o, int x, int y)
{
  if (o->n < PASS_PTS) { o->p[o->n].x = (int16_t)x; o->p[o->n].y = (int16_t)y; o->n++; }
}

/*  A time beside a point of the path. Of 32 places round it, the one inside the circle
 *  that covers the least of the path, of the other labels and of the cardinal letters:
 *  a low pass runs along the horizon and a high one through the middle, so no fixed
 *  side is right for both. */
static void pass_label(LvPaint &s, pass_pts_t *o, uint32_t t, int x, int y, uint16_t bg, uint16_t c)
{
  char b[8];
  struct tm lt; time_t tt = (time_t)t; localtime_r(&tt, &lt);
  snprintf(b, sizeof(b), "%02d:%02d", lt.tm_hour, lt.tm_min);
  const int w = s.textWidth(b), h = PANEL_FONT_SMALL_H;
  int least = 0x7FFFFFFF, bx = x, by = y;
  for (int k = 0; k < 32; k++) {
    const int   ring = k / 16;
    const float a  = (k % 16) * (float)(M_PI / 8);
    const int   cx = x + (int)((w / 2 + SF(7 + 6 * ring)) * sinf(a));
    const int   cy = y + (int)((h / 2 + SF(6 + 6 * ring)) * cosf(a));
    int cost = 2 * ring;                                 /* near rather than far */
    for (int i = 0; i < 4; i++) {
      const int ex = cx + ((i & 1) ? w / 2 + 3 : -w / 2 - 3) - SKY_CX;
      const int ey = cy + ((i & 2) ? h / 2 : -h / 2) - SKY_CY;
      if (ex * ex + ey * ey > (SKY_R - 2) * (SKY_R - 2)) cost += 100;
    }
    for (int i = 0; i < o->n; i++)
      if (abs(o->p[i].x - cx) <= w / 2 + 4 && abs(o->p[i].y - cy) <= h / 2 + 2) cost += 10;
    if (cost < least) { least = cost; bx = cx; by = cy; }
  }
  s.fillRoundRect(bx - w / 2 - 2, by - h / 2, w + 4, h, SF(3), bg);
  s.setTextDatum(DAT_TL);
  s.setTextColor(c);
  s.drawString(b, bx - w / 2, by - h / 2);
  for (int i = -2; i <= 2; i++) pts_add(o, bx + i * w / 4, by);
}

/*  The path across the sky: gold while the station can be seen (thick from SAT_PASS_EL
 *  up), grey dots while it is in shadow, a white dot at every full minute, an arrow
 *  where it goes out of sight. Call with the satellites locked. */
static void draw_pass(LvPaint &s, Sgp4 &st, const sat_pass_t &q, uint16_t bg)
{
  const uint16_t gold = rgb565(255, 205, 70);
  const uint16_t dim  = rgb565(165, 165, 175);
  pass_pts_t o;
  o.n = 0;
  pts_add(&o, SKY_CX, SKY_CY - SKY_R + SF(10)); pts_add(&o, SKY_CX, SKY_CY + SKY_R - SF(10));
  pts_add(&o, SKY_CX - SKY_R + SF(10), SKY_CY); pts_add(&o, SKY_CX + SKY_R - SF(10), SKY_CY);

  int  x, y, px = 0, py = 0, k = 0;
  bool was_lit = false;
  for (uint32_t t = q.rise; t <= q.set; t += SAT_PASS_STEP_S, k++) {
    st.findsat((unsigned long)t);
    if (st.satEl < 0) continue;
    sky_xy((float)st.satEl, (float)st.satAz, &x, &y);
    if (k % 2 == 0 && o.n < PASS_PTS - 15) pts_add(&o, x, y);         /* 15 for three labels */
    const bool lit = st.satVis >= 500;
    if (lit && was_lit) {
      const int hw = (t > q.from && t <= q.to) ? SF(1) : 0;
      for (int d = -hw; d <= hw; d++) {
        s.drawLine(px + d, py, x + d, y, gold);
        s.drawLine(px, py + d, x, y + d, gold);
      }
    }
    else if (!lit && k % 2 == 0) s.fillRect(x, y, 2, 2, dim);
    px = x; py = y; was_lit = lit;
  }

  for (uint32_t t = (q.from / 60 + 1) * 60; t + 20 < q.to; t += 60) {
    st.findsat((unsigned long)t);
    sky_xy((float)st.satEl, (float)st.satAz, &x, &y);
    s.fillCircle(x, y, SF(3), bg);
    s.fillCircle(x, y, SF(2), COL_WHITE);
  }

  int x0, y0, xb, yb, x1, y1;
  sky_xy(q.el_from, q.az_from, &x0, &y0);
  sky_xy(q.el_best, q.az_best, &xb, &yb);
  sky_xy(q.el_to,   q.az_to,   &x1, &y1);
  st.findsat((unsigned long)(q.to - 25));                             /* where it came from */
  sky_xy((float)st.satEl, (float)st.satAz, &x, &y);
  float dx = (float)(x1 - x), dy = (float)(y1 - y), dl = sqrtf(dx * dx + dy * dy);
  if (dl < 1) dl = 1;
  dx /= dl; dy /= dl;
  const float al = SF(12), aw = SF(6);
  s.fillTriangle((int)(x1 + dx * al), (int)(y1 + dy * al), (int)(x1 - dy * aw), (int)(y1 + dx * aw),
                 (int)(x1 + dy * aw), (int)(y1 - dx * aw), gold);

  pass_label(s, &o, q.from, x0, y0, bg, gold);
  if (abs(xb - x0) > SF(48) && abs(xb - x1) > SF(48)) pass_label(s, &o, q.best, xb, yb, bg, COL_WHITE);
  pass_label(s, &o, q.to, x1, y1, bg, gold);
}

/*  "So 20.12." / "Su 20 Dec" */
static void pass_day(char *o, size_t n, const struct tm &lt)
{
  static const char *const mon[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
  if (cfg.lang == LANG_EN) snprintf(o, n, "%.2s %d %s", weekday_name((uint32_t)lt.tm_wday), lt.tm_mday, mon[lt.tm_mon % 12]);
  else                     snprintf(o, n, "%.2s %d.%d.", weekday_name((uint32_t)lt.tm_wday), lt.tm_mday, lt.tm_mon + 1);
}

/*  Where to look, in the order it happens. */
static void pass_describe(char l[5][40], const sat_pass_t &q)
{
  struct tm a, z;
  time_t ta = (time_t)q.from, tz = (time_t)q.to;
  localtime_r(&ta, &a);
  localtime_r(&tz, &z);
  /*  Eight directions for the highest point: the station sweeps through several of the
   *  sixteen there within a minute, and "max WSW 62°" does not fit the small panel. */
  const uint32_t az8 = ((uint32_t)((q.az_best + 22.5f) / 45.0f) % 8) * 45;
  snprintf(l[0], 40, "ISS, %lu min", (unsigned long)((q.to - q.from + 30) / 60));
  snprintf(l[1], 40, "%02d:%02d-%02d:%02d", a.tm_hour, a.tm_min, z.tm_hour, z.tm_min);
  snprintf(l[2], 40, L("ab %s %.0f°",  "at %s %.0f°"), compass_point((uint32_t)(q.az_from + 0.5f)), q.el_from);
  snprintf(l[3], 40, "max %s %.0f°",                     compass_point(az8), q.el_best);
  snprintf(l[4], 40, L("bis %s %.0f°", "to %s %.0f°"),   compass_point((uint32_t)(q.az_to   + 0.5f)), q.el_to);
}

void draw_sky(LvPaint &s)
{
  const uint32_t real_now = (uint32_t)time(nullptr);
  const bool     sats_on  = cfg.sat_set != SAT_NONE || cfg.sat_extra[0];
  const sat_pass_state_t pass_st = sats_on ? sat_pass_list(sky_pass, &sky_pass_n, real_now) : SAT_PASS_NONE;
  if (pass_st == SAT_PASS_NONE) { sky_pass_n = 0; sky_pv_on = false; }
  const bool     pv  = sky_pv_on;
  const uint32_t now = pv ? sky_pv.best : real_now;        /* the moment the map shows */
  const float    lat = latitude, lon = longitude;
  const float    sl = sinf(lat * (float)(M_PI / 180.0)), cl = cosf(lat * (float)(M_PI / 180.0));
  const float    lst = (float)astro_lst(now, lon);
  char b[64];

  s.fillScreen(COL_BLACK);
  sky_hit_n = 0;
  sky_drawn_ms = millis();

  /*  the sky's colour follows the sun */
  astro_pos_t sun;
  astro_body(BODY_SUN, now, lat, lon, &sun);
  uint16_t bg = (sun.alt > 0)   ? rgb565(28, 58, 112)
              : (sun.alt > -6)  ? rgb565(16, 32, 78)
              : (sun.alt > -12) ? rgb565(8, 16, 44)
              : (sun.alt > -18) ? rgb565(4, 8, 26)
                                : rgb565(2, 4, 14);
  s.fillCircle(SKY_CX, SKY_CY, SKY_R, bg);
  for (int a = 30; a <= 60; a += 30) {                      /* altitude rings */
    const int r = SKY_R * (90 - a) / 90;
    for (int k = 0; k < 360; k += 3) {
      const float t = k * (float)(M_PI / 180.0);
      s.drawPixel(SKY_CX + (int)(r * cosf(t)), SKY_CY + (int)(r * sinf(t)), COL_DKGREY);
    }
  }
  s.drawCircle(SKY_CX, SKY_CY, SKY_R, COL_GREY);
  s.drawCircle(SKY_CX, SKY_CY, SKY_R + 1, COL_GREY);
  s.drawFastHLine(SKY_CX - 3, SKY_CY, 7, COL_DKGREY);
  s.drawFastVLine(SKY_CX, SKY_CY - 3, 7, COL_DKGREY);

  const bool cat = sky_prepare();

  /*----- constellation lines ----------------------------------------------------*/
  if (cat) {
    const uint16_t lc = rgb565(46, 70, 108);
    int p = 0;
    for (int l = 0; l < SKY_LINES; l++) {
      int px = 0, py = 0;
      bool up = false;
      for (int k = 0; k < SKY_LINE_LEN[l]; k++, p++) {
        float alt, az;
        astro_eq2hor(sky_line_ra[p], sky_line_dec[p], lst, sl, cl, &alt, &az);
        int x, y;
        sky_xy(alt, az, &x, &y);
        const bool v = alt > 0;
        if (up && v) s.drawLine(px, py, x, y, lc);
        px = x; py = y; up = v;
      }
    }
  }

  /*----- stars, brightest first, down to the set limit ---------------------------*/
  if (cat) {
    const int lim10 = (int)lroundf(cfg.star_mag * 10.0f);
    const float sc = (float)PANEL_FONT_SMALL_H / 16.0f;      /* bigger dots on bigger panels */
    for (int i = 0; i < SKY_STARS && SKY_STAR[i].mag10 <= lim10; i++) {
      float alt, az;
      astro_eq2hor(sky_star_ra[i], sky_star_dec[i], lst, sl, cl, &alt, &az);
      if (alt <= 0) continue;
      int x, y;
      sky_xy(alt, az, &x, &y);
      const float m = SKY_STAR[i].mag10 / 10.0f;
      const float r = (2.6f - 0.45f * m) * sc;                 /* 0 mag: 2.6, 4 mag: 0.8 */
      const float br = m < 2.0f ? 1.0f : (m < 4.0f ? 0.9f - (m - 2.0f) * 0.15f : 0.55f);
      const uint16_t c = star_colour(SKY_STAR[i].k100, br);
      if (r >= 1.5f) s.fillCircle(x, y, (int)lroundf(r), c);
      else if (r >= 1.0f) { s.drawPixel(x, y, c); s.drawPixel(x + 1, y, c); s.drawPixel(x, y + 1, c); s.drawPixel(x + 1, y + 1, c); }
      else s.drawPixel(x, y, c);
    }
  }

  /*----- planets, moon, sun -------------------------------------------------------*/
  static const uint8_t pc[BODY_COUNT][3] = {
    { 255, 220, 60 },  { 225, 225, 215 }, { 200, 195, 190 }, { 255, 252, 220 }, { 255, 120, 80 },
    { 255, 222, 175 }, { 235, 205, 140 }, { 160, 230, 230 }, { 120, 150, 255 } };
  bool body_up[BODY_COUNT] = { false };
  for (int bi = BODY_COUNT - 1; bi >= 0; bi--) {      /* sun and moon drawn last, on top */
    astro_pos_t p;
    astro_body((astro_body_t)bi, now, lat, lon, &p);
    if (p.alt <= 0) continue;
    body_up[bi] = true;
    int x, y;
    sky_xy((float)p.alt, (float)p.az, &x, &y);
    const uint16_t c = rgb565(pc[bi][0], pc[bi][1], pc[bi][2]);
    if (bi == BODY_SUN) {
      const int r = SF(7);
      for (int k = 0; k < 8; k++) {
        const float t = k * (float)(M_PI / 4);
        s.drawLine(x + (int)(r * 1.3f * cosf(t)), y + (int)(r * 1.3f * sinf(t)),
                   x + (int)(r * 1.8f * cosf(t)), y + (int)(r * 1.8f * sinf(t)), c);
      }
      s.fillCircle(x, y, r, c);
    }
    else if (bi == BODY_MOON) {
      /*  the lit part as a crescent or gibbous shape: a light disc with a dark
       *  disc offset over it, on the side away from the sun */
      const int r = SF(7);
      s.fillCircle(x, y, r, c);
      int sx, sy;
      sky_xy((float)sun.alt, (float)sun.az, &sx, &sy);
      float dx = (float)(x - sx), dy = (float)(y - sy), dl = sqrtf(dx * dx + dy * dy);
      if (dl < 1) { dx = 1; dy = 0; dl = 1; }
      const float off = (float)(2.0 * r * p.phase);         /* 0 new .. 2r full */
      if (p.phase < 0.97)
        s.fillCircle(x + (int)(dx / dl * off), y + (int)(dy / dl * off), r, bg);
      s.drawCircle(x, y, r, rgb565(110, 110, 105));
    }
    else {
      const float m = isnan(p.mag) ? 3.0f : (float)p.mag;
      const int r = (m < -3.0f) ? SF(5) : (m < -1.0f ? SF(4) : (m < 1.0f ? SF(3) : SF(2)));
      /*  a thin ring in the planet's colour sets it apart from the stars */
      s.fillCircle(x, y, r + 1, COL_BLACK);
      s.fillCircle(x, y, r, c);
      s.drawCircle(x, y, r + SF(3), rgb565(pc[bi][0] / 2, pc[bi][1] / 2, pc[bi][2] / 2));
    }
    if (sky_hit_n < SKY_HITS) sky_hit[sky_hit_n++] = { (int16_t)x, (int16_t)y, SKY_K_BODY, (uint8_t)bi };
  }

  /*----- satellites with the next minutes of their path ---------------------------*/
  int sats_up = 0;
  /*  the ones above the horizon, for the table (sky_up) */
  sky_up_t *const up = sky_up;
  if (sats_on && up) {
    sat_lock();
    Sgp4 *iss = pv ? sat_find(SAT_PASS_ID) : nullptr;
    if (iss) draw_pass(s, *iss, sky_pv, bg);             /* under the symbols */
    for (int i = 0; i < sat_count(); i++) {
      Sgp4 *st = sat_get(i);
      st->findsat((unsigned long)now);
      if (st->satEl < -15.0) continue;
      /*  the path: a dot every 30 seconds while above the horizon */
      const uint16_t tc = rgb565(150, 150, 170);
      for (int k = 1; k <= SKY_TRACK_MIN * 2 && !pv; k++) {    /* the preview has one path */
        st->findsat((unsigned long)(now + k * 30));
        if (st->satEl <= 0) continue;
        int x, y;
        sky_xy((float)st->satEl, (float)st->satAz, &x, &y);
        s.drawPixel(x, y, tc);
        if (k % 2 == 0) s.drawPixel(x + 1, y, tc);
      }
      st->findsat((unsigned long)now);
      if (st->satEl <= 0) continue;
      if (sats_up < SAT_MAX)
        up[sats_up] = { (uint8_t)i, (int8_t)(st->satVis >= 500 ? 2 : (st->satVis == -1 ? 1 : 0)), (float)st->satEl };
      sats_up++;
      int x, y;
      sky_xy((float)st->satEl, (float)st->satAz, &x, &y);
      const uint16_t c = (st->satVis >= 500) ? COL_WHITE
                        : (st->satVis == -1 ? rgb565(170, 190, 220) : COL_GREY);
      sky_diamond(s, x, y, SF(4), c);
      if (sky_hit_n < SKY_HITS) sky_hit[sky_hit_n++] = { (int16_t)x, (int16_t)y, SKY_K_SAT, (uint8_t)i };
    }
    sat_unlock();
  }

  /*----- cardinal points ------------------------------------------------------------*/
  s.setTextColor(COL_SKYBLUE);
  s.setTextDatum(DAT_TC); s.drawString("N", SKY_CX, SKY_CY - SKY_R + SF(3));
  s.setTextDatum(DAT_BC); s.drawString("S", SKY_CX, SKY_CY + SKY_R - SF(2));
  s.setTextDatum(DAT_ML); s.drawString(L("O", "E"), SKY_CX - SKY_R + SF(4), SKY_CY);
  s.setTextDatum(DAT_MR); s.drawString("W", SKY_CX + SKY_R - SF(4), SKY_CY);

  /*----- the selection: a ring round it, and its facts ------------------------------*/
  char sel[5][40];
  bool have_sel = false;
  if (sky_sel_kind >= 0) {
    for (int i = 0; i < sky_hit_n; i++) {
      if (sky_hit[i].kind == sky_sel_kind && sky_hit[i].idx == sky_sel_idx) {
        s.drawCircle(sky_hit[i].x, sky_hit[i].y, SF(10), COL_YELLOW);
        have_sel = sky_describe(sel, now);
        break;
      }
    }
    if (!have_sel) sky_sel_kind = -1;                   /* set below the horizon */
  }

  /*----- side texts -------------------------------------------------------------------*/
  const int colw  = SKY_CX - SKY_R - SF(10);
  const int pitch = ST(1, 3);
  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  const char *title = L("Sternenhimmel", "Night sky");
  if (s.textWidth(title) > colw) title = L("Himmel", "Sky");
  s.drawString(title, SF(6), SF(6));
  struct tm lt; time_t tt = (time_t)now; localtime_r(&tt, &lt);
  if (pv) snprintf(b, sizeof(b), "%.2s %02d:%02d", weekday_name((uint32_t)lt.tm_wday), lt.tm_hour, lt.tm_min);
  else    snprintf(b, sizeof(b), "%02d:%02d", lt.tm_hour, lt.tm_min);
  s.setTextColor(pv ? COL_YELLOW : COL_WHITE, COL_BLACK);
  s.drawString(b, SF(6), SF(6) + pitch);
  s.setTextColor(pv ? COL_YELLOW : COL_GREY, COL_BLACK);
  if (pv) strlcpy(b, L("Vorschau", "Preview"), sizeof(b));
  else    snprintf(b, sizeof(b), L("bis %.1f mag", "to %.1f mag"), cfg.star_mag);
  s.drawString(fit_text(s, String(b), colw), SF(6), SF(6) + 2 * pitch + SF(4));

  /*----- the name tables: moon and planets on the left, satellites on the right.
   *  Names only; the facts appear bottom left once one is tapped. The left table
   *  starts a line lower than the right one, which keeps it apart from the three
   *  lines above it; the right one needs that line for the passes of the ISS. The
   *  rows sit closer than the text lines. ---------------------------------------*/
  const int by  = SCREEN_H - SF(6) - 5 * pitch;       /* top of the selection block */
  const int hy  = SF(6) + 3 * pitch + SF(8);          /* header and first row, right */
  const int ry  = hy + pitch;
  const int hyl = hy + pitch;                         /* the same, left             */
  const int ryl = hyl + pitch;
  const int rp  = ST(1, 1);
  const int lx  = SF(6);
  const int rx0 = SKY_CX + SKY_R + SF(6);
  const int rw  = SCREEN_W - SF(6) - rx0;
  sky_row_n = 0;

  auto table_head = [&](const char *t, int x, int y, int w) {
    s.setTextColor(COL_SKYBLUE, COL_BLACK);
    s.drawString(fit_text(s, String(t), w), x, y);
    s.drawFastHLine(x, y + PANEL_FONT_SMALL_H + 1, w, COL_DKGREY);
  };
  auto table_row = [&](int x, int y, int w, const char *name, uint16_t c, uint8_t kind, uint8_t idx) {
    if (sky_sel_kind == (int8_t)kind && sky_sel_idx == idx) {
      s.fillRoundRect(x - SF(3), y - 1, w + SF(3), rp, SF(3), rgb565(72, 60, 0));
      c = COL_YELLOW;
    }
    s.setTextColor(c);                                 /* no background: keeps the highlight */
    s.drawString(fit_text(s, String(name), w - SF(2)), x, y);
    if (sky_row_n < SKY_ROWS_MAX)
      sky_row[sky_row_n++] = { (int16_t)(x - SF(3)), (int16_t)(y - 1), (int16_t)(x + w), (int16_t)(y - 1 + rp), kind, idx };
  };
  auto table_more = [&](int x, int y, int w, int k) {
    snprintf(b, sizeof(b), L("+%d weitere", "+%d more"), k);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(fit_text(s, String(b), w), x, y);
  };

  /*  left: the moon and the planets above the horizon, in the usual order */
  {
    table_head(L("Planeten", "Planets"), lx, hyl, colw);
    const int rows = (by - SF(4) - ryl) / rp;
    int n = 0;
    for (int bi = BODY_MOON; bi < BODY_COUNT; bi++) n += body_up[bi];
    if (n == 0) {
      s.setTextColor(COL_GREY, COL_BLACK);
      s.drawString(fit_text(s, String(L("keiner", "none")), colw), lx, ryl);
    }
    int shown = 0;
    for (int bi = BODY_MOON; bi < BODY_COUNT && rows > 0; bi++) {
      if (!body_up[bi]) continue;
      if (n > rows && shown == rows - 1) { table_more(lx, ryl + shown * rp, colw, n - shown); break; }
      table_row(lx, ryl + shown * rp, colw, astro_body_name((astro_body_t)bi),
                rgb565(pc[bi][0], pc[bi][1], pc[bi][2]), SKY_K_BODY, (uint8_t)bi);
      shown++;
    }
  }

  /*  right: the satellites above the horizon - sunlit ones first, as those are
   *  the ones you can see, then by altitude. Three rows of them if the passes of the
   *  ISS follow underneath, else down to the legend. */
  const int rend = by + 3 * pitch - SF(4);               /* above the legend */
  if (sats_on) {
    const int n = sats_up < SAT_MAX ? sats_up : SAT_MAX;
    if (sat_count() == 0) {
      table_head(L("Satelliten", "Satellites"), rx0, hy, rw);
      s.setTextColor(COL_GREY, COL_BLACK);
      draw_wrapped(s, sat_msg[0] ? sat_msg : L("warte auf Bahndaten", "waiting for orbits"), rx0, ry, rw, 3);
    }
    else {
      snprintf(b, sizeof(b), L("Satelliten (%d)", "Satellites (%d)"), n);
      table_head(b, rx0, hy, rw);
      for (int i = 1; i < n; i++) {                     /* a handful: insertion sort */
        const sky_up_t t = up[i];
        int j = i - 1;
        while (j >= 0 && (up[j].lit < t.lit || (up[j].lit == t.lit && up[j].el < t.el))) { up[j + 1] = up[j]; j--; }
        up[j + 1] = t;
      }
      const int rows = (pass_st != SAT_PASS_NONE) ? 3 : (rend - ry) / rp;
      if (n == 0) {
        s.setTextColor(COL_GREY, COL_BLACK);
        draw_wrapped(s, L("keiner am Himmel", "none above the horizon"), rx0, ry, rw, 2);
      }
      sat_lock();
      for (int k = 0; k < n && rows > 0; k++) {
        if (n > rows && k == rows - 1) { table_more(rx0, ry + k * rp, rw, n - k); break; }
        Sgp4 *st = sat_get(up[k].idx);
        if (!st) continue;
        const uint16_t c = up[k].lit == 2 ? COL_WHITE
                         : (up[k].lit == 1 ? rgb565(170, 190, 220) : COL_GREY);
        table_row(rx0, ry + k * rp, rw, st->satName, c, SKY_K_SAT, up[k].idx);
      }
      sat_unlock();
    }
  }

  /*  below them: the visible passes of the ISS, by day - start and highest altitude.
   *  The first row of a day can be tapped on its date as well. */
  if (pass_st != SAT_PASS_NONE) {
    const int py = ry + 3 * rp + SF(6);
    table_head(L("ISS sichtbar", "ISS visible"), rx0, py, rw);
    int y = py + pitch, day = -1;
    if (sky_pass_n == 0) {
      char m[40];
      if (pass_st == SAT_PASS_BUSY) strlcpy(m, L("wird berechnet ...", "computing ..."), sizeof(m));
      else snprintf(m, sizeof(m), L("keine in den nächsten %d Tagen", "none in the next %d days"), SAT_PASS_DAYS);
      s.setTextColor(COL_GREY, COL_BLACK);
      draw_wrapped(s, m, rx0, y, rw, 3);
    }
    for (int i = 0; i < sky_pass_n; i++) {
      const sat_pass_t &q = sky_pass[i];
      struct tm pt; time_t t0 = (time_t)q.from; localtime_r(&t0, &pt);
      const bool new_day = pt.tm_yday != day;
      if (y + (new_day ? 2 : 1) * rp > rend + 1) break;
      const int tap_y0 = y - 1;
      if (new_day) {
        day = pt.tm_yday;
        pass_day(b, sizeof(b), pt);
        s.setTextColor(COL_GREY);
        s.drawString(fit_text(s, String(b), rw), rx0, y);
        y += rp;
      }
      uint16_t c = (q.el_best >= 40) ? COL_WHITE : rgb565(170, 190, 220);
      if (pv && same_pass(q, sky_pv)) {
        s.fillRoundRect(rx0 - SF(3), y - 1, rw + SF(3), rp, SF(3), rgb565(72, 60, 0));
        c = COL_YELLOW;
      }
      s.setTextColor(c);
      snprintf(b, sizeof(b), "%02d:%02d", pt.tm_hour, pt.tm_min);
      s.drawString(b, rx0 + SF(8), y);
      snprintf(b, sizeof(b), "%.0f°", q.el_best);
      s.setTextDatum(DAT_TR);
      s.drawString(b, rx0 + rw - SF(2), y);
      s.setTextDatum(DAT_TL);
      if (sky_row_n < SKY_ROWS_MAX)
        sky_row[sky_row_n++] = { (int16_t)(rx0 - SF(3)), (int16_t)tap_y0, (int16_t)(rx0 + rw), (int16_t)(y - 1 + rp), SKY_K_PASS, (uint8_t)i };
      y += rp;
    }
  }
  s.setTextDatum(DAT_TL);

  /*  bottom left: the pass, the selection, or how to make one */
  if (pv) {
    pass_describe(sel, sky_pv);
    for (int i = 0; i < 5; i++) {
      s.setTextColor(i == 0 ? COL_YELLOW : COL_WHITE, COL_BLACK);
      s.drawString(fit_text(s, String(sel[i]), colw), SF(6), by + i * pitch);
    }
  }
  else if (have_sel) {
    for (int i = 0; i < 5; i++) {
      s.setTextColor(i == 0 ? COL_YELLOW : (i < 3 ? COL_WHITE : COL_GREY), COL_BLACK);
      s.drawString(fit_text(s, String(sel[i]), colw), SF(6), by + i * pitch);
    }
  }
  else {
    /*  two lines, or three where the column is too narrow for the last two words */
    const int hl = s.textWidth(L("Namen antippen", "or name")) > colw ? 3 : 2;
    s.setTextColor(COL_GREY, COL_BLACK);
    draw_wrapped(s, L("Symbol oder Namen antippen", "Tap a symbol or name"), SF(6),
                 by + (5 - hl) * pitch, colw, hl);
  }

  /*  bottom right: the two satellite symbols */
  if (cfg.sat_set != SAT_NONE || cfg.sat_extra[0]) {
    const int rx = SCREEN_W - SF(6);
    const int dr = SF(4);
    s.setTextDatum(DAT_TR);
    s.setTextColor(COL_WHITE, COL_BLACK);
    const char *t1 = L("sichtbar", "visible"), *t2 = L("Schatten", "shadow");
    s.drawString(t1, rx, by + 3 * pitch);
    sky_diamond(s, rx - s.textWidth(t1) - SF(4) - dr, by + 3 * pitch + PANEL_FONT_SMALL_H / 2, dr, COL_WHITE);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(t2, rx, by + 4 * pitch);
    sky_diamond(s, rx - s.textWidth(t2) - SF(4) - dr, by + 4 * pitch + PANEL_FONT_SMALL_H / 2, dr, COL_GREY);
    s.setTextDatum(DAT_TL);
  }

  /*  the X */
  s.fillRoundRect(SKY_X_X, SKY_X_Y, SKY_X_SZ, SKY_X_SZ, SF(5), COL_DKGREY);
  s.drawRoundRect(SKY_X_X, SKY_X_Y, SKY_X_SZ, SKY_X_SZ, SF(5), COL_GREY);
  const int m = SKY_X_SZ / 4;
  for (int k = -1; k <= 1; k++) {
    s.drawLine(SKY_X_X + m + k, SKY_X_Y + m, SKY_X_X + SKY_X_SZ - m + k, SKY_X_Y + SKY_X_SZ - m, COL_WHITE);
    s.drawLine(SKY_X_X + SKY_X_SZ - m + k, SKY_X_Y + m, SKY_X_X + m + k, SKY_X_Y + SKY_X_SZ - m, COL_WHITE);
  }
}

/*  A tap while the sky is open: the X closes it, a pass of the ISS opens its preview,
 *  a name in one of the tables selects that object, anything else selects the nearest
 *  planet or satellite within reach - or clears the selection. In the preview any tap
 *  but one on another pass only goes back to now: what it hit is not up there yet. */
void sky_tap(int tx, int ty)
{
  const int pad = SF(8);
  if (tx >= SKY_X_X - pad && ty <= SKY_X_Y + SKY_X_SZ + pad) {
    sky_open = false;
    sky_sel_kind = -1;
    sky_pv_on = false;
    return;
  }
  const bool was_pv = sky_pv_on;
  sky_pv_on = false;
  for (int i = 0; i < sky_row_n; i++) {
    const sky_row_t &r = sky_row[i];
    if (r.kind == SKY_K_PASS && tx >= r.x0 && tx < r.x1 && ty >= r.y0 && ty < r.y1 && r.idx < sky_pass_n) {
      if (was_pv && same_pass(sky_pass[r.idx], sky_pv)) return;        /* again: back to now */
      sky_pv    = sky_pass[r.idx];
      sky_pv_on = true;
      sky_sel_kind = -1;
      return;
    }
  }
  if (was_pv) return;
  for (int i = 0; i < sky_row_n; i++) {
    const sky_row_t &r = sky_row[i];
    if (r.kind != SKY_K_PASS && tx >= r.x0 && tx < r.x1 && ty >= r.y0 && ty < r.y1) {
      sky_sel_kind = r.kind;
      sky_sel_idx  = r.idx;
      return;
    }
  }
  int best = -1, bd = SF(20) * SF(20);
  for (int i = 0; i < sky_hit_n; i++) {
    const int dx = sky_hit[i].x - tx, dy = sky_hit[i].y - ty, d = dx * dx + dy * dy;
    if (d < bd) { bd = d; best = i; }
  }
  if (best >= 0) { sky_sel_kind = sky_hit[best].kind; sky_sel_idx = sky_hit[best].idx; }
  else           sky_sel_kind = -1;
}

void sky_draw_icon(LvPaint &s, int cx, int y)
{
  draw_star_icon(s, cx - SKY_ICON_SZ / 2, icon_on_text(y, SKY_ICON_SZ), SKY_ICON_SZ);
}

void sky_show(void)
{
  sky_open     = true;
  sky_open_ms  = millis();
  sky_sel_kind = -1;
  sky_pv_on    = false;
}

/*  Closes when the page is left or after SKY_TIMEOUT_MS, and is redrawn every
 *  SKY_REFRESH_MS so that the satellites move - not in the preview, which shows one
 *  moment and costs some 150 satellite positions to draw. */
void sky_tick(void)
{
  if (!sky_open) return;
  if (page_request != PAGE_WEATHER || (uint32_t)(millis() - sky_open_ms) > SKY_TIMEOUT_MS) {
    sky_open = false;
    page_stale[PAGE_WEATHER] = true;
  }
  else if (!sky_pv_on && (uint32_t)(millis() - sky_drawn_ms) > SKY_REFRESH_MS) {
    page_stale[PAGE_WEATHER] = true;
  }
}

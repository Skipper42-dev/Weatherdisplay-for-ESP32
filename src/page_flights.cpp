/*======================================================================================
 *  page_flights — the aircraft around the display, on the map of the radar page
 *
 *  The same map, position and scale as the radar page, darker and without the rain, so
 *  that the aircraft stand out: each a small outline of its kind (jet, long-range, light,
 *  helicopter) that points the way it flies, in the colour of its altitude, with a line
 *  for its speed and its call sign where there is room. The positions are carried on between two fetches, every FL_REDRAW_MS.
 *
 *  A tap on an aircraft opens the window with its details, on whichever side leaves the
 *  aircraft itself free; the next tap, wherever it lands, closes it. ui_task only. Data,
 *  map and routes come from flights.h.
 *====================================================================================*/
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "ui.h"
#include "flights.h"
#include "radar.h"
#include "logring.h"

#define FL_REDRAW_MS    2000UL               /* 440 knots are 1.5 pixels in that time    */
#define FL_MAP_DIM      148                  /* of 256: how bright the map is            */
#define FL_SYM_R        SF(10)               /* half the length of a single-aisle jet    */
#define FL_TAP_R        SF(22)               /* how far beside it a tap still counts     */
#define FL_FOOT_H       RD_FOOT_H

#define FL_LOW_M        3000.0f              /* the three altitude colours               */
#define FL_HIGH_M       9000.0f

typedef struct { int16_t x0, y0, x1, y1; } rect_t;

/*  In PSRAM, taken on the first visit. */
typedef struct {
  flight_t f[FL_MAX];
  int16_t  x[FL_MAX], y[FL_MAX];             /* on the glass; x = -1: not on the map     */
  int8_t   slot[FL_MAX];                     /* where its label went, -1 = none          */
  rect_t   box[2 * FL_MAX + 8];              /* what a label must keep clear of          */
  struct { uint32_t hex; uint8_t slot; } mem[FL_MAX];      /* where its label was        */
  int      mem_n;
} page_mem_t;

static page_mem_t *pm       = nullptr;
static int         shown_n  = 0;
static uint32_t    sel_hex  = 0;             /* the open window's aircraft; 0 = none     */
static uint32_t    drawn_ms = 0;
static uint32_t    logged   = 0;

static uint16_t alt_colour(const flight_t &f)
{
  if (f.emergency)          return COL_RED;
  if (isnan(f.alt_m))       return COL_GREY;
  if (f.alt_m < FL_LOW_M)   return rgb565(255, 150, 40);
  if (f.alt_m < FL_HIGH_M)  return rgb565(255, 226, 60);
  return rgb565(235, 245, 255);
}

/*----- the symbols ---------------------------------------------------------------------
 *  Each kind of aircraft (flights.h) from above, nose up, in hundredths of its size: a
 *  few convex parts, each given by its right half. A part that starts and ends on the
 *  middle line is closed with its mirror image, any other is drawn twice, the second
 *  time mirrored. A helicopter has its rotor as a ring round the mast, which is where it
 *  stands on the map. Vectors rather than pictures, so that they turn to any course and
 *  scale to all three panels; all four together are 220 bytes. */
#define SYM_PARTS 4
typedef struct { uint8_t n; int8_t p[6][2]; } part_t;
typedef struct {
  uint8_t size;                              /* eighths of FL_SYM_R                      */
  uint8_t rotor;                             /* the ring's radius; 0 = none              */
  uint8_t n;
  part_t  part[SYM_PARTS];
} sym_t;

static const sym_t SYM[FL_KINDS] = {
  { 8, 0, 3, { { 6, { { 0, -100 }, { 10, -90 }, { 15, -74 }, { 15, 50 }, { 10, 82 }, { 0, 96 } } },
               { 4, { { 13, -24 }, { 100, 30 }, { 100, 48 }, { 13, 22 } } },
               { 4, { { 9, 62 }, { 42, 86 }, { 42, 100 }, { 0, 92 } } } } },        /* JET   */
  { 11, 0, 4, { { 6, { { 0, -100 }, { 13, -90 }, { 19, -74 }, { 19, 50 }, { 12, 84 }, { 0, 97 } } },
                { 4, { { 17, -26 }, { 100, 28 }, { 100, 44 }, { 17, 24 } } },
                { 4, { { 30, -34 }, { 44, -34 }, { 44, -2 }, { 30, -2 } } },           /* engine */
                { 4, { { 11, 64 }, { 42, 87 }, { 42, 100 }, { 0, 93 } } } } },       /* WIDE  */
  { 8, 0, 3, { { 6, { { 0, -76 }, { 9, -74 }, { 13, -64 }, { 13, -22 }, { 5, 58 }, { 0, 74 } } },
               { 4, { { 8, -44 }, { 100, -44 }, { 100, -20 }, { 8, -20 } } },
               { 4, { { 3, 52 }, { 38, 54 }, { 38, 66 }, { 3, 70 } } } } },         /* LIGHT */
  { 9, 66, 3, { { 6, { { 0, -50 }, { 15, -44 }, { 22, -26 }, { 22, 8 }, { 14, 28 }, { 0, 36 } } },
                { 4, { { 0, 24 }, { 7, 24 }, { 6, 100 }, { 0, 100 } } },            /* boom  */
                { 4, { { 4, 76 }, { 26, 74 }, { 26, 84 }, { 4, 86 } } } } },        /* HELI  */
};

static const sym_t &sym_of(uint8_t kind) { return SYM[kind < FL_KINDS ? kind : (uint8_t)FL_KIND_JET]; }

/*  Half the size of the symbol, in pixels: for its labels, its line and its circle. */
static int sym_r(uint8_t kind) { return FL_SYM_R * sym_of(kind).size / 8; }

/*  With a black edge one pixel wide, then in the colour of its altitude. */
static void draw_aircraft(LvPaint &s, int x, int y, float track, uint8_t kind, uint16_t c)
{
  const sym_t &k  = sym_of(kind);
  const int    r  = sym_r(kind);
  const int    rr = k.rotor * r / 100;
  if (rr) s.fillArc(x, y, rr - 1, rr + 1, 0, 360, COL_BLACK);
  if (isnan(track)) {                        /* which way is not known */
    if (rr) {                                /* a helicopter: the ring and a dot */
      s.fillCircle(x, y, r / 4 + 1, COL_BLACK);
      s.fillArc(x, y, rr, rr, 0, 360, c);
      s.fillCircle(x, y, r / 4, c);
      return;
    }
    const int d = r * 2 / 3;                 /* anything else: a diamond */
    s.fillTriangle(x - d - 2, y, x + d + 2, y, x, y - d - 2, COL_BLACK);
    s.fillTriangle(x - d - 2, y, x + d + 2, y, x, y + d + 2, COL_BLACK);
    s.fillTriangle(x - d, y, x + d, y, x, y - d, c);
    s.fillTriangle(x - d, y, x + d, y, x, y + d, c);
    return;
  }
  const float a = track * (float)(M_PI / 180.0), ca = cosf(a) * r / 100, sa = sinf(a) * r / 100;
  int16_t X[2 * SYM_PARTS][10], Y[2 * SYM_PARTS][10];
  uint8_t N[2 * SYM_PARTS];
  int     np = 0;
  for (int i = 0; i < k.n; i++) {
    const part_t &p   = k.part[i];
    const bool    mid = p.p[0][0] == 0 && p.p[p.n - 1][0] == 0;
    for (int m = 0; m < (mid ? 1 : 2); m++) {
      int q = 0;
      auto put = [&](int u, int v) {
        X[np][q] = (int16_t)lroundf(u * ca - v * sa);
        Y[np][q] = (int16_t)lroundf(u * sa + v * ca);
        q++;
      };
      for (int j = 0; j < p.n; j++) put(m ? -p.p[j][0] : p.p[j][0], p.p[j][1]);
      if (mid) for (int j = p.n - 2; j > 0; j--) put(-p.p[j][0], p.p[j][1]);
      N[np++] = (uint8_t)q;
    }
  }
  auto fill = [&](int ox, int oy, uint16_t col) {
    ox += x; oy += y;
    for (int i = 0; i < np; i++)
      for (int j = 1; j + 1 < N[i]; j++)
        s.fillTriangle(ox + X[i][0], oy + Y[i][0], ox + X[i][j], oy + Y[i][j],
                       ox + X[i][j + 1], oy + Y[i][j + 1], col);
  };
  fill(-1, 0, COL_BLACK); fill(1, 0, COL_BLACK); fill(0, -1, COL_BLACK); fill(0, 1, COL_BLACK);
  if (rr) s.fillArc(x, y, rr, rr, 0, 360, c);
  fill(0, 0, c);
}

/*  Text on the map, with a black edge. */
static void map_text(LvPaint &s, const char *t, int x, int y, uint16_t c)
{
  s.setTextColor(COL_BLACK);
  s.drawString(t, x - 1, y); s.drawString(t, x + 1, y);
  s.drawString(t, x, y - 1); s.drawString(t, x, y + 1);
  s.setTextColor(c);
  s.drawString(t, x, y);
}

static bool overlap(const rect_t &a, const rect_t &b)
{
  return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
}

/*  Place number `k` of eight round an aircraft of size R for a label of w x h. */
static rect_t label_at(int k, int x, int y, int R, int w, int h)
{
  const int g = SF(3);
  int lx, ly;
  switch (k) {
    case 0:  lx = x + R + g;     ly = y - h / 2;     break;         /* right, left       */
    case 1:  lx = x - R - g - w; ly = y - h / 2;     break;
    case 2:  lx = x - w / 2;     ly = y + R + 1;     break;         /* below, above      */
    case 3:  lx = x - w / 2;     ly = y - R - 1 - h; break;
    case 4:  lx = x + R;         ly = y + R - g;     break;         /* the corners       */
    case 5:  lx = x + R;         ly = y - R + g - h; break;
    case 6:  lx = x - R - w;     ly = y + R - g;     break;
    default: lx = x - R - w;     ly = y - R + g - h; break;
  }
  return { (int16_t)lx, (int16_t)ly, (int16_t)(lx + w), (int16_t)(ly + h) };
}

/*  The range rings that fit, with their names; those go on the list of occupied places. */
static int draw_rings(LvPaint &s, int boxes)
{
  static const uint16_t KM[] = { 10, 25, 50, 100, 250, 500 };
  const uint16_t c  = rgb565(190, 200, 190);
  const int      cx = SCREEN_W / 2, cy = SCREEN_H / 2, bottom = SCREEN_H - FL_FOOT_H;
  for (uint16_t km : KM) {
    const float r = km * 1000.0f / cfg.radar_m_per_px;
    if (r < SF(45) || r > SCREEN_W * 0.52f) continue;
    const int n = (int)(r * 0.9f);                       /* a dot every seven pixels     */
    for (int k = 0; k < n; k++) {
      const float a = k * (float)(2 * M_PI) / n;
      const int   x = cx + (int)lroundf(r * cosf(a)), y = cy + (int)lroundf(r * sinf(a));
      if (y < bottom) s.drawPixel(x, y, c);
    }
    char b[12];
    snprintf(b, sizeof(b), "%u km", (unsigned)km);
    const int x = cx + (int)(r * 0.707f) + 3, y = cy - (int)(r * 0.707f) - PANEL_FONT_SMALL_H;
    const int w = s.textWidth(b);
    if (x + w < SCREEN_W && y > 0) {
      map_text(s, b, x, y, c);
      pm->box[boxes++] = { (int16_t)x, (int16_t)y, (int16_t)(x + w), (int16_t)(y + PANEL_FONT_SMALL_H) };
    }
  }
  return boxes;
}

static void draw_footer(LvPaint &s, const flights_info_t &in, int visible)
{
  const int y = SCREEN_H - FL_FOOT_H;
  char b[80], when[12] = "--:--:--";
  s.fillRect(0, y, SCREEN_W, FL_FOOT_H, COL_BLACK);
  if (in.have) {
    struct tm lt; time_t t = (time_t)in.at; localtime_r(&t, &lt);
    snprintf(when, sizeof(when), "%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
  }
  s.setTextColor(COL_GREY, COL_BLACK);
  /*  The sources first, whatever else has to go: naming adsb.fi is a condition of using
   *  it, and the map is the DWD's. */
  const char *src = "adsb.fi / DWD";
  const int   end = SCREEN_W - SF(4) - s.textWidth(src);
  s.drawString(src, end, y + 2);

  int x = SF(4);
  if (in.have && in.age_ms > FL_STALE_MS) {
    snprintf(b, sizeof(b), L("veraltet, Stand %s  %s", "stale, as of %s  %s"), when, in.msg);
    s.setTextColor(COL_ORANGE, COL_BLACK);
    s.drawString(fit_text(s, String(b), end - SF(10) - x), x, y + 2);
    return;
  }
  snprintf(b, sizeof(b), visible == 1 ? L("%s   %d Flugzeug", "%s   %d aircraft")
                                      : L("%s   %d Flugzeuge", "%s   %d aircraft"), when, visible);
  s.drawString(b, x, y + 2);
  x += s.textWidth(b) + SF(12);

  /*  The altitude colours, "km" once for all three. */
  static const struct { const char *t; float m; } LG[] = { { "< 3", 0 }, { "3-9", 5000 }, { "> 9 km", 10000 } };
  for (const auto &l : LG) {
    const int w = SF(9) + s.textWidth(l.t);
    if (x + w > end - SF(6)) return;
    flight_t f = {};
    f.alt_m = l.m;
    s.fillCircle(x + SF(3), y + FL_FOOT_H / 2, SF(3), alt_colour(f));
    s.drawString(l.t, x + SF(9), y + 2);
    x += w + SF(8);
  }
}

/*  The window. `ax`, `ay` is the aircraft on the glass. */
static void draw_window(LvPaint &s, const flight_t &f, float lat, float lon, int ax, int ay)
{
  char head[4][64], key[5][16], val[5][40];
  int  nh = 0, nr = 0;

  fl_route_t r;
  memset(&r, 0, sizeof(r));
  if (f.has_cs) flights_route(f.cs, &r);
  if (r.airline[0]) strlcpy(head[nh++], r.airline, 64);      /* also without a route      */
  if (f.type[0] || f.reg[0])
    snprintf(head[nh++], 64, "%s%s%s", f.type, f.type[0] && f.reg[0] ? ", " : "", f.reg);
  const int route_line = nh;
  const bool fits = r.state == FL_ROUTE_KNOWN && fl_route_fits(&r, lat, lon, f.track);
  if      (fits)                       snprintf(head[nh++], 64, "%s - %s", city_name(r.from), city_name(r.to));
  else if (r.state == FL_ROUTE_WAIT)   strlcpy(head[nh++], L("Strecke wird gesucht ...", "looking up the route ..."), 64);
  else                                 strlcpy(head[nh++], L("Strecke unbekannt", "route unknown"), 64);
  if (f.emergency) snprintf(head[nh++], 64, L("Notfallcode %u", "emergency code %u"), (unsigned)f.squawk);

  const float km = fl_dist_km((float)radar_lat, (float)radar_lon, lat, lon);
  const char *where = compass_point((uint32_t)(fl_bearing((float)radar_lat, (float)radar_lon, lat, lon) + 0.5f));
  if (!isnan(f.alt_m)) {
    strlcpy(key[nr], L("Höhe", "Altitude"), 16);
    const int v = isnan(f.climb_ms) ? 0 : (int)lroundf(f.climb_ms);
    if      (v >= 1)  snprintf(val[nr], 40, L("%.0f m, steigt %d m/s", "%.0f m, climbing %d m/s"), f.alt_m, v);
    else if (v <= -1) snprintf(val[nr], 40, L("%.0f m, sinkt %d m/s", "%.0f m, sinking %d m/s"), f.alt_m, -v);
    else              snprintf(val[nr], 40, "%.0f m", f.alt_m);
    nr++;
  }
  if (!isnan(f.gs_ms)) { strlcpy(key[nr], L("Tempo", "Speed"), 16); snprintf(val[nr++], 40, "%.0f km/h", f.gs_ms * 3.6f); }
  if (!isnan(f.track)) {
    strlcpy(key[nr], L("Kurs", "Course"), 16);
    snprintf(val[nr++], 40, "%s, %.0f°", compass_point((uint32_t)(f.track + 0.5f)), f.track);
  }
  strlcpy(key[nr], L("Entfernung", "Distance"), 16);
  snprintf(val[nr++], 40, L("%.0f km im %s", "%.0f km to the %s"), km, where);
  if (!isnan(f.alt_m)) {
    const float el = fl_elevation(km, f.alt_m);
    strlcpy(key[nr], L("Am Himmel", "In the sky"), 16);
    if (el < 1) strlcpy(val[nr++], L("unter 1° hoch", "below 1° up"), 40);
    else        snprintf(val[nr++], 40, L("%.0f° hoch im %s", "%.0f° up in the %s"), el, where);
  }

  const char *close = L("tippen zum Schließen", "tap to close");
  const int pitch = ST(1, 3), pad = SF(10);
  int kw = 0, w = std::max(s.textWidth(f.cs), s.textWidth(close));
  for (int i = 0; i < nr; i++) kw = std::max(kw, (int)s.textWidth(key[i]));
  kw += SF(12);
  for (int i = 0; i < nr; i++) w = std::max(w, kw + (int)s.textWidth(val[i]));
  for (int i = 0; i < nh; i++) w = std::max(w, (int)s.textWidth(head[i]));
  w = std::min(w + 2 * pad, SCREEN_W - SF(16));
  const int h  = SF(8) + pitch * (1 + nh + nr + 1) + SF(16), fh = SCREEN_H - FL_FOOT_H;

  /*  Beside the aircraft if it can be: the far half first, in the middle, then up or down. */
  const int near_x = ax > SCREEN_W / 2 ? SCREEN_W - SF(8) - w : SF(8);
  const int far_x  = ax > SCREEN_W / 2 ? SF(8) : SCREEN_W - SF(8) - w;
  const int ys[3]  = { (fh - h) / 2, SF(4), fh - h - SF(4) };
  const int m      = FL_SYM_R + SF(8);
  int x = far_x, y = std::max(0, ys[0]);
  bool found = false;
  for (int i = 0; i < 6 && !found; i++) {
    const int tx = i & 1 ? near_x : far_x, ty = std::max(0, ys[i / 2]);
    if (ax > tx - m && ax < tx + w + m && ay > ty - m && ay < ty + h + m) continue;
    x = tx; y = ty; found = true;
  }

  s.fillRoundRect(x, y, w, h, SF(6), COL_BLACK);
  s.drawRoundRect(x, y, w, h, SF(6), COL_YELLOW);
  int ty = y + SF(8);
  s.setTextColor(COL_YELLOW, COL_BLACK);
  s.drawString(f.cs, x + pad, ty);
  ty += pitch;
  for (int i = 0; i < nh; i++) {
    s.setTextColor(i > route_line ? COL_RED : (i == route_line && !fits) ? COL_GREY : COL_WHITE, COL_BLACK);
    s.drawString(fit_text(s, String(head[i]), w - 2 * pad), x + pad, ty);
    ty += pitch;
  }
  s.drawFastHLine(x + pad, ty + SF(3), w - 2 * pad, COL_DKGREY);
  ty += SF(8);
  for (int i = 0; i < nr; i++) {
    s.setTextColor(COL_SKYBLUE, COL_BLACK);
    s.drawString(key[i], x + pad, ty);
    s.setTextColor(COL_WHITE, COL_BLACK);
    s.drawString(fit_text(s, String(val[i]), w - 2 * pad - kw), x + pad + kw, ty);
    ty += pitch;
  }
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString(close, x + pad, ty);
}

void draw_page_flights(LvPaint &s)
{
  const uint32_t t0 = millis();
  s.setTextDatum(DAT_TL);
  if (!pm) pm = (page_mem_t *)heap_caps_calloc(1, sizeof(page_mem_t), MALLOC_CAP_SPIRAM);

  /*----- the map -------------------------------------------------------------------*/
  size_t len = 0;
  flights_lock();
  const uint8_t *png = flights_map(&len);
  const bool     map = png && radar_draw_map(s, png, len, FL_MAP_DIM);
  flights_unlock();
  if (!map) s.fillScreen(rgb565(20, 30, 34));
  const uint32_t t1 = millis();

  flights_info_t in;
  memset(&in, 0, sizeof(in));
  if (pm) flights_get(pm->f, &in);
  const uint32_t now = millis();
  const int cx = SCREEN_W / 2, cy = SCREEN_H / 2, bottom = SCREEN_H - FL_FOOT_H;
  int boxes = 0;
  if (pm) boxes = draw_rings(s, 0);

  /*  our own position, as on the radar page */
  const int xr = SY(9);
  s.drawFastHLine(cx - xr, cy, 2 * xr + 1, COL_WHITE);
  s.drawFastVLine(cx, cy - xr, 2 * xr + 1, COL_WHITE);
  s.drawCircle(cx, cy, SY(4), COL_WHITE);

  /*----- the aircraft: where they are by now, then the lines, then the symbols --------*/
  int   visible = 0, sel = -1;
  float sel_lat = 0, sel_lon = 0;
  shown_n = in.n;
  if (pm) pm->box[boxes++] = { (int16_t)(cx - xr), (int16_t)(cy - xr), (int16_t)(cx + xr), (int16_t)(cy + xr) };
  for (int i = 0; i < in.n; i++) {
    const flight_t &f = pm->f[i];
    float lat, lon, x, y;
    fl_position(&f, now, &lat, &lon);
    fl_project(lat, lon, radar_lat, radar_lon, cfg.radar_m_per_px, SCREEN_W, SCREEN_H, &x, &y);
    pm->x[i] = -1;
    pm->slot[i] = -1;
    if (!(x >= 3 && x < SCREEN_W - 3 && y >= 3 && y < bottom - 3)) continue;
    pm->x[i] = (int16_t)x;
    pm->y[i] = (int16_t)y;
    visible++;
    if (sel_hex && f.hex == sel_hex) { sel = i; sel_lat = lat; sel_lon = lon; }
    const int r = sym_r(f.kind);
    pm->box[boxes++] = { (int16_t)(x - r), (int16_t)(y - r), (int16_t)(x + r), (int16_t)(y + r) };
    if (!isnan(f.gs_ms) && !isnan(f.track)) {            /* SF(30) at 900 km/h           */
      const float v = f.gs_ms * SF(30) / 250.0f + r, a = f.track * (float)(M_PI / 180.0);
      const int   ex = (int)(x + v * sinf(a)), ey = (int)(y - v * cosf(a));
      for (int d = -1; d <= 1; d++) { s.drawLine((int)x + d, (int)y, ex + d, ey, COL_BLACK); s.drawLine((int)x, (int)y + d, ex, ey + d, COL_BLACK); }
      s.drawLine((int)x, (int)y, ex, ey, alt_colour(f));
    }
  }
  for (int i = 0; i < in.n; i++)
    if (pm->x[i] >= 0) draw_aircraft(s, pm->x[i], pm->y[i], pm->f[i].track, pm->f[i].kind, alt_colour(pm->f[i]));

  /*----- the labels, the nearest aircraft first -----------------------------------------
   *  A label stays where it was last time while that place is free, so that they do not
   *  hop about; an aircraft without a free place goes without one, its window has it. */
  const bool two = visible <= 14 && SCREEN_W >= 800;     /* room for the altitude as well */
  int mem_n = 0, labels = 0;
  for (int i = 0; i < in.n; i++) {
    if (pm->x[i] < 0) continue;
    const flight_t &f = pm->f[i];
    char alt[12] = "";
    if (two && !isnan(f.alt_m)) snprintf(alt, sizeof(alt), "%.0f m", f.alt_m);
    const int w = std::max(s.textWidth(f.cs), alt[0] ? s.textWidth(alt) : 0);
    const int h = PANEL_FONT_SMALL_H * (alt[0] ? 2 : 1) - SF(3);
    const int r = sym_r(f.kind);
    uint8_t was = 0;
    for (int k = 0; k < pm->mem_n; k++) if (pm->mem[k].hex == f.hex) was = pm->mem[k].slot;
    for (int k = 0; k < 9; k++) {
      const uint8_t slot = k == 0 ? was : (uint8_t)(k - 1);
      const rect_t  b    = label_at(slot, pm->x[i], pm->y[i], r, w, h);
      if (b.x0 < 2 || b.y0 < 2 || b.x1 > SCREEN_W - 2 || b.y1 > bottom - 1) continue;
      bool free_ = true;
      const rect_t own = { (int16_t)(pm->x[i] - r), (int16_t)(pm->y[i] - r),
                           (int16_t)(pm->x[i] + r), (int16_t)(pm->y[i] + r) };
      for (int q = 0; q < boxes && free_; q++)
        if (memcmp(&pm->box[q], &own, sizeof(own)) && overlap(b, pm->box[q])) free_ = false;
      if (!free_) continue;
      map_text(s, f.cs, b.x0, b.y0, f.emergency ? COL_RED : COL_WHITE);
      if (alt[0]) map_text(s, alt, b.x0, b.y0 + PANEL_FONT_SMALL_H - SF(2), rgb565(205, 212, 205));
      pm->box[boxes++] = b;
      labels++;
      pm->slot[i] = (int8_t)slot;
      break;
    }
  }
  for (int i = 0; i < in.n; i++)
    if (pm->slot[i] >= 0) pm->mem[mem_n++] = { pm->f[i].hex, (uint8_t)pm->slot[i] };
  if (pm) pm->mem_n = mem_n;

  draw_footer(s, in, visible);

  /*----- the window, or what is being waited for ---------------------------------------*/
  if (sel >= 0) {
    const int r = sym_r(pm->f[sel].kind) + SF(5);
    s.drawCircle(pm->x[sel], pm->y[sel], r, COL_YELLOW);
    s.drawCircle(pm->x[sel], pm->y[sel], r - 1, COL_YELLOW);
    draw_window(s, pm->f[sel], sel_lat, sel_lon, pm->x[sel], pm->y[sel]);
  }
  else {
    sel_hex = 0;                             /* flown off the map, or no longer heard */
    const char *wait = !in.have ? (in.msg[0] ? in.msg : L("Lade Flugzeuge ...", "Loading aircraft ..."))
                     : !map     ? L("Lade Karte ...", "Loading the map ...") : NULL;
    if (wait) map_text(s, wait, SF(6), SF(5), COL_YELLOW);
  }
  drawn_ms = millis();
  if (logged < 3 && in.have && map) {
    logged++;
    Log.printf("[flights] page drawn in %lu ms, %lu of it the map; %d on it, %d labelled\n",
               (unsigned long)(drawn_ms - t0), (unsigned long)(t1 - t0), visible, labels);
  }
}

/*  With a window open any tap closes it; otherwise the nearest aircraft within reach. */

void flights_tap(int tx, int ty)
{
  if (sel_hex) { sel_hex = 0; return; }
  int best = FL_TAP_R * FL_TAP_R;
  for (int i = 0; pm && i < shown_n; i++) {
    if (pm->x[i] < 0) continue;
    const int dx = pm->x[i] - tx, dy = pm->y[i] - ty, d = dx * dx + dy * dy;
    if (d < best) { best = d; sel_hex = pm->f[i].hex; }
  }
}

/*  Once per pass of ui_task: keeps the aircraft moving while the page shows, and closes
 *  the window when it is left. */
void flights_tick(void)
{
  if (page_current != PAGE_FLIGHTS) { sel_hex = 0; return; }
  if (ui_seen() && millis() - drawn_ms >= FL_REDRAW_MS) page_stale[PAGE_FLIGHTS] = true;
}

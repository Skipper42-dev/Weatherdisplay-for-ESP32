/* A stand-in for the firmware's painter (LvPaint, include/lv_paint.h) and the project's ui.h:
 * a picture in memory with the drawing calls the pages drawn here use, the display's images
 * (data/, LVGL's format) and the glyphs of its fonts (the .vlw cuts in tools/fonts/, which
 * tools/vlw_to_lvgl.py turns into the firmware's LVGL fonts). The class has the painter's
 * name, so the pages' own code draws into it: layout, sizes and texts come from the project
 * itself, only the shapes are drawn here. */
#pragma once
#define UI_H        /* a header in include/ that asks for "ui.h" finds the real one beside it: keep it out */
#include <Arduino.h>
#include <map>
#include "panel_geom.h"
#include "layout.h"
#include "settings.h"
#include "esp_heap_caps.h"
#include "i18n.h"
#include "main.h"
#define PROGMEM

/* from include/draw.h */
#define COL_BLACK   0x0000
#define COL_WHITE   0xFFFF
#define COL_YELLOW  0xFFE0
#define COL_SKYBLUE 0x867D
#define COL_GREEN   0x07E0
#define COL_GREY    0x7BEF
#define COL_DKGREY  0x39C7
#define COL_RED     0xF800
#define COL_ORANGE  0xFDA0
#define COL_AMBER   0xFD40
enum { DAT_TL = 0, DAT_TC = 1, DAT_TR = 2, DAT_ML = 4, DAT_MC = 5, DAT_MR = 6, DAT_BL = 8, DAT_BC = 9, DAT_BR = 10 };

/* as in include/ui_style.h */
static inline uint16_t rgb565(int r, int g, int b)
{
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

class String {
  std::string s;
public:
  String(const char *c = "") : s(c) {}
  String(const std::string &c) : s(c) {}
  explicit String(int v) : s(std::to_string(v)) {}
  int length() const { return (int)s.size(); }
  const char *c_str() const { return s.c_str(); }
  String substring(int a, int b = -1) const { return String(s.substr(a, b < 0 ? std::string::npos : b - a)); }
  int lastIndexOf(char c, int from) const { size_t p = s.rfind(c, from); return p == std::string::npos ? -1 : (int)p; }
  void remove(int i) { s.erase(i); while (!s.empty() && ((uint8_t)s.back() & 0xC0) == 0xC0) s.pop_back(); }
  void trim() { while (!s.empty() && s[0] == ' ') s.erase(0, 1); while (!s.empty() && s.back() == ' ') s.pop_back(); }
  String operator+(const char *o) const { return String(s + o); }
};

/*----- the .vlw smooth font ----------------------------------------------------------*/
struct VlwFont {
  struct Glyph { int cp, h, w, adv, dy, dx; const uint8_t *bm; };
  int asc = 0, desc = 0;
  std::vector<Glyph> g;
  static int be(const uint8_t *p) { return (int)((uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]); }
  void load(const uint8_t *d)
  {
    const int n = be(d);
    asc = be(d + 16); desc = be(d + 20);
    const uint8_t *b = d + 24 + n * 28;
    g.clear();
    for (int i = 0; i < n; i++) {
      const uint8_t *e = d + 24 + i * 28;
      Glyph x = { be(e), be(e + 4), be(e + 8), be(e + 12), be(e + 16), be(e + 20), b };
      b += x.w * x.h;
      g.push_back(x);
    }
  }
  const Glyph &get(int cp) const { for (const Glyph &x : g) if (x.cp == cp) return x; return g[0]; }
};

/*  An image of LVGL's binary format (tools/bmp_to_lvgl.py) as lvp_img_cached() hands it out:
 *  RGB565 words in the CPU's order and, for RGB565A8, one alpha byte per pixel. */
struct lv_image_dsc_t {
  struct { uint32_t cf, w, h; } header;
  std::vector<uint16_t> rgb;
  std::vector<uint8_t>  a;                                      /* empty: opaque */
};
/*  The directory of this panel's set (data/pix800, ...), set by the program. */
static inline std::string &mock_img_dir() { static std::string d; return d; }
/*  As lv_assets.cpp: read once. */
static inline const lv_image_dsc_t *lvp_img_cached(const char *path)
{
  static std::map<std::string, lv_image_dsc_t> cache;
  std::string n = path;
  auto it = cache.find(n);
  if (it != cache.end()) return &it->second;
  FILE *f = fopen((mock_img_dir() + n + ".bin").c_str(), "rb");
  if (!f) { fprintf(stderr, "no %s%s.bin\n", mock_img_dir().c_str(), n.c_str()); exit(2); }
  uint8_t h[12];
  if (fread(h, 1, 12, f) != 12 || h[0] != 0x19) exit(2);
  lv_image_dsc_t &d = cache[n];
  d.header = { h[1], (uint32_t)(h[4] | h[5] << 8), (uint32_t)(h[6] | h[7] << 8) };
  const size_t np = d.header.w * d.header.h;
  std::vector<uint8_t> b(np * (d.header.cf == 0x14 ? 3 : 2));
  if (fread(b.data(), 1, b.size(), f) != b.size()) exit(2);
  fclose(f);
  d.rgb.resize(np);
  for (size_t i = 0; i < np; i++)               /* 0x1B: high byte first; 0x14: the CPU's order */
    d.rgb[i] = d.header.cf == 0x1B ? (uint16_t)(b[2 * i] << 8 | b[2 * i + 1]) : (uint16_t)(b[2 * i] | b[2 * i + 1] << 8);
  if (d.header.cf == 0x14) d.a.assign(b.begin() + 2 * np, b.end());
  return &d;
}

class LvPaint {
  int datum = 0;
  uint16_t fg = 0xFFFF;
  static int next(const char *&p)                              /* one UTF-8 character */
  {
    const uint8_t c = *p++;
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0) return ((c & 31) << 6) | (*p++ & 63);
    int v = (c & 15) << 12;
    v |= (*p++ & 63) << 6;
    return v | (*p++ & 63);
  }
  static bool in_rr(int i, int j, int w, int h, int r)         /* inside a rounded rectangle */
  {
    if (i < 0 || j < 0 || i >= w || j >= h) return false;
    const int cx = i < r ? r : (i >= w - r ? w - 1 - r : i), cy = j < r ? r : (j >= h - r ? h - 1 - r : j);
    return (i - cx) * (i - cx) + (j - cy) * (j - cy) <= r * r + r * 0.8;
  }
public:
  int W, H;
  std::vector<uint16_t> px;
  VlwFont f;
  LvPaint(int w, int h) : W(w), H(h), px(w * h, 0) {}
  int width() const { return W; }
  int height() const { return H; }
  int fontHeight() const { return f.asc + f.desc; }
  /*  As LvPaint::drawImage(): top-left at x, y; pixels of alpha 0 left out. */
  void drawImage(const lv_image_dsc_t *d, int x, int y)
  {
    if (!d) return;
    for (uint32_t j = 0; j < d->header.h; j++) for (uint32_t i = 0; i < d->header.w; i++) {
      const size_t k = j * d->header.w + i;
      if (d->a.empty() || d->a[k] >= 128) drawPixel(x + i, y + j, d->rgb[k]);
    }
  }
  /*  As LvPaint::drawImageRotated(): the image with its top-left at x, y, turned clockwise
   *  by deg about its point (px, py), each pixel mixed from four, colour and alpha. */
  void drawImageRotated(const lv_image_dsc_t *d, int x, int y, int px0, int py0, float deg)
  {
    if (!d) return;
    const int   w = d->header.w, h = d->header.h, cx = x + px0, cy = y + py0;
    const float a = deg * (float)M_PI / 180, c = cosf(a), s = sinf(a);
    const int   r = (int)ceilf(hypotf((float)std::max(px0, w - px0), (float)std::max(py0, h - py0))) + 1;
    auto rgb = [&](int i, int j, int sh, int mk) { return (float)((d->rgb[j * w + i] >> sh) & mk); };
    auto al  = [&](int i, int j) { return i < 0 || j < 0 || i >= w || j >= h ? 0.f : d->a.empty() ? 255.f : (float)d->a[j * w + i]; };
    for (int Y = cy - r; Y <= cy + r; Y++) for (int X = cx - r; X <= cx + r; X++) {
      const float dx = X - cx, dy = Y - cy, u = c * dx + s * dy + px0, v = -s * dx + c * dy + py0;
      const int   i = (int)floorf(u), j = (int)floorf(v);
      const float p = u - i, q = v - j;
      const float wt[4] = { al(i, j) * (1 - p) * (1 - q), al(i + 1, j) * p * (1 - q), al(i, j + 1) * (1 - p) * q, al(i + 1, j + 1) * p * q };
      const float sum = wt[0] + wt[1] + wt[2] + wt[3];
      if (sum < 1 || X < 0 || Y < 0 || X >= W || Y >= H) continue;
      const int ii[4] = { i, i + 1, i, i + 1 }, jj[4] = { j, j, j + 1, j + 1 };
      auto ch = [&](int sh, int mk) {
        float v2 = 0;
        for (int k = 0; k < 4; k++) if (wt[k] > 0) v2 += wt[k] * rgb(ii[k], jj[k], sh, mk);
        const float o = (float)((px[Y * W + X] >> sh) & mk), na = sum / 255;
        return (int)(v2 / sum * na + o * (1 - na) + 0.5f);
      };
      px[Y * W + X] = (uint16_t)(ch(11, 31) << 11 | ch(5, 63) << 5 | ch(0, 31));
    }
  }
  void fillScreen(uint16_t c) { std::fill(px.begin(), px.end(), c); }
  void drawPixel(int x, int y, uint16_t c) { if (x >= 0 && y >= 0 && x < W && y < H) px[y * W + x] = c; }
  void drawFastHLine(int x, int y, int w, uint16_t c) { for (int i = 0; i < w; i++) drawPixel(x + i, y, c); }
  void drawFastVLine(int x, int y, int h, uint16_t c) { for (int i = 0; i < h; i++) drawPixel(x, y + i, c); }
  void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) drawFastHLine(x, y + j, w, c); }
  void drawRect(int x, int y, int w, int h, uint16_t c)
  {
    drawFastHLine(x, y, w, c); drawFastHLine(x, y + h - 1, w, c); drawFastVLine(x, y, h, c); drawFastVLine(x + w - 1, y, h, c);
  }
  void drawLine(int x0, int y0, int x1, int y1, uint16_t c)
  {
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    for (int e = dx + dy;;) {
      drawPixel(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      const int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  void fillCircle(int x, int y, int r, uint16_t c)
  {
    for (int j = -r; j <= r; j++) { const int w = (int)sqrt(r * r + r * 0.8 - j * j); drawFastHLine(x - w, y + j, 2 * w + 1, c); }
  }
  void drawCircle(int x, int y, int r, uint16_t c)
  {
    for (int i = 0, j = r, e = 1 - r; i <= j; i++) {
      for (int s = 0; s < 4; s++) {
        const int a = (s & 1) ? -1 : 1, b = (s & 2) ? -1 : 1;
        drawPixel(x + a * i, y + b * j, c);
        drawPixel(x + a * j, y + b * i, c);
      }
      if (e < 0) e += 2 * i + 3; else { e += 2 * (i - j) + 5; j--; }
    }
  }
  void fillArc(int x, int y, int r0, int r1, float, float, uint16_t c)   /* whole rings only */
  {
    if (r0 < r1) std::swap(r0, r1);
    for (int j = -r0; j <= r0; j++) for (int i = -r0; i <= r0; i++) {
      const int d = i * i + j * j;                             /* as LovyanGFX's fill_arc_helper */
      if (d >= r1 * (r1 - 1) && d < r0 * (r0 + 1)) drawPixel(x + i, y + j, c);
    }
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c)
  {
    auto side = [](int ax, int ay, int bx, int by, int x, int y) { return (bx - ax) * (y - ay) - (by - ay) * (x - ax); };
    for (int y = std::min({ y0, y1, y2 }); y <= std::max({ y0, y1, y2 }); y++)
      for (int x = std::min({ x0, x1, x2 }); x <= std::max({ x0, x1, x2 }); x++) {
        const int a = side(x0, y0, x1, y1, x, y), b = side(x1, y1, x2, y2, x, y), d = side(x2, y2, x0, y0, x, y);
        if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) drawPixel(x, y, c);
      }
  }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c)
  {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (in_rr(i, j, w, h, r)) drawPixel(x + i, y + j, c);
  }
  void drawRoundRect(int x, int y, int w, int h, int r, uint16_t c)
  {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
      if (in_rr(i, j, w, h, r) && !(in_rr(i - 1, j, w, h, r) && in_rr(i + 1, j, w, h, r) &&
                                    in_rr(i, j - 1, w, h, r) && in_rr(i, j + 1, w, h, r))) drawPixel(x + i, y + j, c);
  }
  void setTextDatum(int d) { datum = d; }
  void setTextColor(uint16_t c) { fg = c; }
  void setTextColor(uint16_t c, uint16_t) { fg = c; }
  int textWidth(const char *t) const { int w = 0; while (*t) w += f.get(next(t)).adv; return w; }
  int textWidth(const String &t) const { return textWidth(t.c_str()); }
  void drawString(const String &t, int x, int y) { drawString(t.c_str(), x, y); }
  void drawString(const char *t, int x, int y)
  {
    const int w = textWidth(t), h = f.asc + f.desc;
    if ((datum & 3) == 1) x -= w / 2; else if ((datum & 3) == 2) x -= w;
    if ((datum & 12) == 4) y -= h / 2; else if ((datum & 12) == 8) y -= h;
    while (*t) {
      const VlwFont::Glyph &g = f.get(next(t));
      for (int r = 0; r < g.h; r++) for (int c = 0; c < g.w; c++) {
        const int a = g.bm[r * g.w + c], X = x + g.dx + c, Y = y + f.asc - g.dy + r;
        if (!a || X < 0 || Y < 0 || X >= W || Y >= H) continue;
        const uint16_t o = px[Y * W + X];
        auto mix = [&](int sh, int mk) { return (((o >> sh) & mk) * (255 - a) + ((fg >> sh) & mk) * a + 127) / 255; };
        px[Y * W + X] = (uint16_t)(mix(11, 31) << 11 | mix(5, 63) << 5 | mix(0, 31));
      }
      x += g.adv;
    }
  }
};

/* as in include/draw.h and src/gfx.cpp */
template <class T> static inline String fit_text(T &s, const String &in, int w)
{
  if (s.textWidth(in) <= w) return in;
  String o = in;
  while (o.length() > 1 && s.textWidth(o + "...") > w) o.remove(o.length() - 1);
  return o + "...";
}
static inline int draw_wrapped(LvPaint &s, const char *txt, int x, int y, int w, int lines)
{
  String rest(txt);
  for (int l = 0; l < lines && rest.length(); l++) {
    int cut = rest.length();
    while (cut > 0 && s.textWidth(rest.substring(0, cut)) > w) {
      const int sp = rest.lastIndexOf(' ', cut - 1);
      if (sp <= 0) break;
      cut = sp;
    }
    String line = rest.substring(0, cut);
    if (l == lines - 1 && cut < rest.length()) line = fit_text(s, rest, w);
    else if (s.textWidth(line) > w) line = fit_text(s, line, w);
    s.drawString(line, x, y);
    rest = rest.substring(cut);
    rest.trim();
    y += ST(1, 3);
  }
  return y;
}
static inline int icon_on_text(int text_y, int size) { return text_y + TXT_DIGIT_MID - (size - 1) / 2; }
static inline uint16_t mix565(uint8_t r0, uint8_t g0, uint8_t b0, uint8_t r1, uint8_t g1, uint8_t b1, float t)
{
  t = std::min(1.0f, std::max(0.0f, t));
  return rgb565((uint8_t)(r0 + (r1 - r0) * t), (uint8_t)(g0 + (g1 - g0) * t), (uint8_t)(b0 + (b1 - b0) * t));
}
#include "icons.h"

extern double latitude, longitude;
extern volatile bool page_stale[7];
extern volatile uint8_t page_request;
extern volatile uint8_t page_current;
extern volatile bool backlight_on;
static inline bool ui_seen(void) { return backlight_on; }        /* app.h; nobody watches in a browser */
extern volatile bool sky_open, aurora_open, vent_open, outlook_open, info_open, nina_open;
void sky_draw_icon(LvPaint &s, int cx, int y);
void sky_show(void);
void sky_tap(int x, int y);
void sky_tick(void);
void draw_sky(LvPaint &s);
extern SemaphoreHandle_t data_mux;
extern bool ow_have;
extern ow_var_t ow_var;
extern ow_hour_t ow_hour[OW_HOURS];
extern uint8_t ow_hour_n;
bool aurora_icon_shown(void);
void aurora_draw_icon(LvPaint &s, int cx, int y);
void aurora_show(void);
void aurora_tick(void);
void draw_aurora_detail(LvPaint &s);
int ow_minutes_now(float *out);
bool outlook_ready(void);
void outlook_show(void);
void outlook_tick(void);
void draw_outlook_detail(LvPaint &s);
void info_show(void);
void info_close(void);
void info_tick(void);
void draw_info_detail(LvPaint &s);
void draw_page_flights(LvPaint &s);
void flights_tap(int x, int y);
void flights_tick(void);
bool nina_draw_band(LvPaint &s);
void draw_nina_detail(LvPaint &s);
bool nina_takes_tap(int y);
bool nina_tap(int y);
void nina_turn(int dir);
void nina_tick(void);

static inline time_t mock_time() { return mock_now; }
#define time(x) mock_time()                                    /* last: the headers are in */

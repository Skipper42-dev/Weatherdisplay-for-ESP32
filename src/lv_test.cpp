/*======================================================================================
 *  lv_test - test sheets for LVGL: fonts, images, colours, timing
 *
 *  Built only with -DLVGL_TEST ([env:rgb800c_lvgl]). GET /api/lvtest?sheet=N puts sheet N
 *  on the glass the way a page arrives - rendered into the spare page buffer, slid in by
 *  ui.cpp - and logs what it measures; sheet=0, a tap or a swipe goes back to the pages.
 *  GET /api/screen.bmp shows what the glass shows.
 *
 *      1  fonts: both of this panel, the whole Latin-1 range, and the widths of a few
 *         strings by the firmware's rule (lvp_text_width()) beside LVGL's own
 *      2  the weather symbols, from LittleFS through LVGL's bin decoder
 *      3  the moon phases, the icons, the wind arrow turned (alpha, RGB565A8)
 *      4  colours checked in the buffer (RGB565, high byte first), a full-screen redraw
 *         and flush, a curve, wrapped and cut text
 *      5  a new panel: colour bars with their names, ramps, the outermost pixels, 1-pixel lines
 *      6  touch: crosses to hit, a dot for every sample
 *
 *  With -DPANEL_TEST as well the board stops in setup() before the WiFi and shows sheet 5;
 *  the keys 0 to 6 on the serial port change the sheet (lvt_panel(), ui.cpp). That is for
 *  a board whose radio is not up yet, and the only way to feed sheet 6.
 *
 *  Every sheet has a clock that changes once a second: that is the partial redraw and
 *  flush of lvp_handler(), logged for its first few seconds.
 *
 *  The PC renderer draws the same sheets (LV_HOST; docs/manual_tools/screens/lv_host.py),
 *  so that its picture can be held against the device's /api/screen.bmp.
 *====================================================================================*/
#ifdef LVGL_TEST

#include <Arduino.h>
#include <esp_heap_caps.h>
#include "lv_port.h"
#include "test_build.h"
#include "lv_paint.h"
#include "main.h"
#include "logring.h"
#ifndef LV_HOST
#include "app.h"
#include "tasks.h"
#endif

volatile int8_t lv_test_req = -1;
volatile int8_t lv_nina_req = -1;
volatile int8_t lv_radar_req = -1;
volatile int8_t lv_pop_req   = -1;
volatile int8_t lv_sky_req   = -1;
volatile bool   lv_guest_req = false;
char            lv_guest_id[25] = "";

static lv_obj_t *scr       = NULL;
static lv_obj_t *lbl_clock = NULL;
static int       sheet     = 0;
static int       shown_s   = -1;      /* the second the clock shows    */
static int       logged    = 0;       /* clock updates logged so far   */

static void mem_line(const char *what)
{
#ifdef LV_HOST
  (void)what;
#else
  Log.printf("lvgl test: %-18s dram %u/%u  psram %u/%u  lvgl heap %u B  ui stack %u B free\n",
             what, (unsigned)dram_free(), (unsigned)dram_largest(),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
             (unsigned)lvp_heap_used(), (unsigned)uxTaskGetStackHighWaterMark(NULL));
#endif
}

#ifndef LV_HOST
/*  GET /api/lvtest?map=1: the PSRAM from its beginning to its end into the log, each gap of 2 kB and more
 *  and what lies between two of them, the blocks of 512 B and more in their order. For finding out what
 *  has cut the memory into pieces. */
void lvt_map(void)
{
  typedef struct { uint32_t at, size; bool used; } rec_t;
  typedef struct { rec_t *r; int n, all, small; uint32_t small_b; intptr_t from; } map_t;
  static const int MOST = 700;
  map_t m = {};
  m.r = (rec_t *)heap_caps_malloc(MOST * sizeof(rec_t), MALLOC_CAP_SPIRAM);
  if (!m.r) { Log.println("map: no memory"); return; }
  heap_caps_walk(MALLOC_CAP_SPIRAM, [](walker_heap_into_t h, walker_block_info_t b, void *p) {
    map_t *o = (map_t *)p;
    if (!o->from) o->from = h.start;
    o->all++;
    if (b.size < 512) { o->small++; o->small_b += b.size; }
    else if (o->n < MOST) o->r[o->n++] = { (uint32_t)((intptr_t)b.ptr - o->from), (uint32_t)b.size, b.used };
    return true;
  }, &m);
  Log.printf("map: %d blocks, %d of them below 512 B with %u B; %u free, largest %u, lowest %u\n", m.all, m.small, (unsigned)m.small_b,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM), (unsigned)psram_low());
  char     line[220];
  int      n = 0, k = 0;
  uint32_t sum = 0;
  auto put = [&]() { if (n) Log.printf("map:   used %7u in %3d:%s\n", (unsigned)sum, n, line); n = k = 0; sum = 0; *line = '\0'; };
  *line = '\0';
  for (int i = 0; i < m.n; i++) {
    const rec_t &r = m.r[i];
    if (r.used) {
      sum += r.size;
      n++;
      if (k < (int)sizeof(line) - 10) k += snprintf(line + k, sizeof(line) - k, " %u", (unsigned)r.size);
    }
    else if (r.size >= 2048) { put(); Log.printf("map: FREE %7u at %7u\n", (unsigned)r.size, (unsigned)r.at); }
  }
  put();
  heap_caps_free(m.r);
}
#endif

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *f, uint16_t col, int x, int y,
                       const char *text)
{
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, lvp_col(col), 0);
  lv_label_set_text(l, text);
  lv_obj_set_pos(l, x, y);
  return l;
}

/*  A black screen with a title on the left and the clock on the right. */
static lv_obj_t *new_screen(const char *title)
{
  lv_obj_t *s = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(s, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(s, 0, 0);
  lv_obj_set_style_pad_all(s, 0, 0);
  lv_obj_set_scrollable(s, false);
  label(s, LVF_SMALL, 0xFFE0, 6, 2, title);
  lbl_clock = label(s, LVF_SMALL, 0x867D, SCREEN_W - 6, 2, "--:--:--");
  lv_obj_set_align(lbl_clock, LV_ALIGN_TOP_RIGHT);
  lv_obj_set_pos(lbl_clock, -6, 2);
  shown_s = -1;
  logged  = 0;
  return s;
}

/*  An image from this panel's set, centred in a w x h cell at x, y. */
static lv_obj_t *image(lv_obj_t *parent, const char *name, int x, int y, int w, int h)
{
  char      path[64];
  lv_obj_t *im = lv_image_create(parent);
  lv_image_set_src(im, lvp_img(name, path, sizeof(path)));
  lv_obj_set_pos(im, x, y);
  lv_obj_set_size(im, w, h);
  lv_image_set_inner_align(im, LV_IMAGE_ALIGN_CENTER);
  return im;
}

/*----- sheet 1: the fonts ------------------------------------------------------------------*/
static const char *const WIDTH_TEXTS[] = {
  "Wetter Hamburg 12,4 \xC2\xB0" "C",
  "Regen ab 17 Uhr, 2,4 mm/h",
  "\xC3\x84rger \xC3\xBC" "ber \xC3\x96l und Stra\xC3\x9F" "e",
  "Luftfeuchte 87 % / Druck 1013 hPa",
  "0123456789 -+.,:;!? \xE2\x82\xAC",
  "WMQ@#&$ ijl1|/()[]{}",
};

static void sheet_fonts(lv_obj_t *s)
{
  const int lh_s = lv_font_get_line_height(LVF_SMALL);
  const int lh_l = lv_font_get_line_height(LVF_LARGE);
  int       y    = lh_s + 8;

  /*  The Latin-1 range in both fonts, as the glyph table has it. */
  static const char *const ROWS[] = {
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz",
    "0123456789 !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~",
    "\xC2\xA1\xC2\xA2\xC2\xA3\xC2\xA5\xC2\xA7\xC2\xA9\xC2\xAB\xC2\xAE\xC2\xB0\xC2\xB1\xC2\xB2\xC2\xB3\xC2\xB5\xC2\xB7\xC2\xBB\xC2\xBC\xC2\xBD\xC2\xBF \xE2\x82\xAC",
    "\xC3\x80\xC3\x81\xC3\x82\xC3\x84\xC3\x85\xC3\x86\xC3\x87\xC3\x88\xC3\x89\xC3\x8A\xC3\x8B\xC3\x91\xC3\x93\xC3\x96\xC3\x98\xC3\x9A\xC3\x9C\xC3\x9F \xC3\xA0\xC3\xA1\xC3\xA2\xC3\xA4\xC3\xA5\xC3\xA6\xC3\xA7\xC3\xA8\xC3\xA9\xC3\xAA\xC3\xAB\xC3\xB1\xC3\xB3\xC3\xB6\xC3\xB8\xC3\xBA\xC3\xBC\xC3\xBF",
  };
  for (const char *r : ROWS) { label(s, LVF_SMALL, 0xFFFF, 6, y, r); y += lh_s; }
  y += 6;
  label(s, LVF_LARGE, 0xFFFF, 6, y, "12,4\xC2\xB0" "C  1013 hPa  \xC3\x84\xC3\x96\xC3\x9C \xE2\x82\xAC");
  y += lh_l;
  label(s, LVF_LARGE, 0xFFE0, 6, y, "Hamburg 87 % 18 km/h");
  y += lh_l + 6;

  /*  Widths: LVGL's own (the advances) against the rule the layout uses (lvp_text_width():
   *  the last glyph's box where it reaches further, as "€" does). */
  int same = 0, n = 0;
  for (const char *t : WIDTH_TEXTS) {
    for (int big = 0; big < 2; big++) {
      const lv_font_t *f  = big ? LVF_LARGE : LVF_SMALL;
      lv_point_t       sz;
      lv_text_get_size(&sz, t, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      const int        lv = sz.x;
      const int        lg = lvp_text_width(f, t);
      n++;
      if (lv == lg) same++;
      else Log.printf("lvgl test: width by the firmware's rule %d, by LVGL's %d, %s font: %s\n",
                      lg, lv, big ? "large" : "small", t);
    }
  }
  char line[96];
  snprintf(line, sizeof(line), "Breiten gleich: %d von %d Texten", same, n);
  label(s, LVF_SMALL, 0xFFFF, 6, y, line);
  Log.printf("lvgl test: text widths equal by both rules in %d of %d strings "
             "(line heights: small %d, large %d)\n", same, n, lh_s, lh_l);
}

/*----- sheet 2: the weather symbols ------------------------------------------------------------*/
static const char *const SYMBOLS[] = {
  "01", "01n", "02", "02n", "03", "03n", "04", "04n", "05", "42", "42n",
  "61", "62", "62n", "63", "64", "64n", "65", "65n", "66", "68", "68n", "69", "73", "75", "75n", "76", "78",
  "78n", "79", "85", "86", "92", "92n", "93",
};

static void sheet_symbols(lv_obj_t *s)
{
  const int top  = lv_font_get_line_height(LVF_SMALL) + 6;
  const int cols = 8, rows = 5;
  const int cw   = SCREEN_W / cols, ch = (SCREEN_H - top) / rows;
  int       i    = 0;
  for (const char *sym : SYMBOLS) {
    char name[24];
    snprintf(name, sizeof(name), "/weather/symb%s", sym);
    image(s, name, (i % cols) * cw, top + (i / cols) * ch, cw, ch);
    i++;
  }
}

/*----- sheet 3: moon, icons, the wind arrow ------------------------------------------------------*/
static void sheet_moon(lv_obj_t *s)
{
  const int top = lv_font_get_line_height(LVF_SMALL) + 6;
  const int cw  = SCREEN_W / 8, ch = SCREEN_H * 19 / 100;
  for (int i = 0; i < 24; i++) {
    char name[32];
    snprintf(name, sizeof(name), "/moon/moonphase_L%d", i);
    image(s, name, (i % 8) * cw, top + (i / 8) * ch, cw, ch);
  }
  static const char *const ICONS[] = {
    "/icons/arrow_up", "/icons/arrow_down", "/icons/moonrise", "/icons/moonset",
    "/icons/box_thermo", "/icons/box_humid", "/icons/box_baro", "/icons/box_co2",
  };
  int       y  = top + 3 * ch;
  const int iw = SCREEN_W / 8, ih = SCREEN_H / 10;
  for (int i = 0; i < 8; i++) image(s, ICONS[i], i * iw, y, iw, ih);
  y += ih;

  /*  The wind arrow at four angles over a coloured strip: where the BMP is black the
   *  strip must show through. */
  lv_obj_t *strip = lv_obj_create(s);
  lv_obj_remove_style_all(strip);
  lv_obj_set_style_bg_color(strip, lvp_col(0x10C7), 0);
  lv_obj_set_style_bg_opa(strip, LV_OPA_COVER, 0);
  lv_obj_set_pos(strip, 0, y);
  lv_obj_set_size(strip, SCREEN_W, SCREEN_H - y);
  const lv_image_dsc_t *arrow = lvp_img_cached("/icons/red-arrow20px");      /* turned, so held in memory */
  for (int i = 0; i < 6; i++) {
    lv_obj_t *a = lv_image_create(strip);
    lv_image_set_src(a, arrow);
    lv_obj_set_pos(a, i * SCREEN_W / 6, 0);
    lv_obj_set_size(a, SCREEN_W / 6, SCREEN_H - y);
    lv_image_set_inner_align(a, LV_IMAGE_ALIGN_CENTER);
    lv_image_set_rotation(a, i * 450);                 /* 0.1 degree */
    lv_image_set_pivot(a, LV_PCT(50), LV_PCT(50));
  }
}

/*----- sheet 4: colours, a full redraw, a curve, text ------------------------------------------------*/
struct swatch_t { uint8_t r, g, b; const char *name; };
static const swatch_t SWATCH[] = {
  { 255, 0, 0, "rot" }, { 0, 255, 0, "gruen" }, { 0, 0, 255, "blau" }, { 255, 255, 255, "weiss" },
  { 255, 224, 0, "gelb" }, { 0x12, 0x34, 0x56, "dunkel" }, { 0x80, 0x80, 0x80, "grau" },
};
#define SW_SIZE   (SCREEN_W / 12)
#define SW_Y      (SCREEN_H / 8)

static void curve_draw(lv_event_t *e)
{
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_obj_t   *o     = (lv_obj_t *)lv_event_get_target(e);
  lv_area_t   c;
  lv_obj_get_coords(o, &c);
  const int w = lv_area_get_width(&c), h = lv_area_get_height(&c);

  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = lvp_col(0xFFE0);
  d.width = 2;
  float yp = 0;
  for (int x = 0; x <= w; x += 2) {
    const float y = h * 0.5f - h * 0.38f * sinf(x * 0.012f) * cosf(x * 0.004f);
    if (x) {
      d.p1.x = c.x1 + x - 2; d.p1.y = c.y1 + (int)yp;
      d.p2.x = c.x1 + x;     d.p2.y = c.y1 + (int)y;
      lv_draw_line(layer, &d);
    }
    yp = y;
  }
}

static void sheet_timing(lv_obj_t *s)
{
  int i = 0;
  for (const swatch_t &w : SWATCH) {
    lv_obj_t *b = lv_obj_create(s);
    lv_obj_remove_style_all(b);
    lv_obj_set_style_bg_color(b, lv_color_make(w.r, w.g, w.b), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_pos(b, 6 + i * (SW_SIZE + 8), SW_Y);
    lv_obj_set_size(b, SW_SIZE, SW_SIZE);
    label(s, LVF_SMALL, 0x7BEF, 6 + i * (SW_SIZE + 8), SW_Y + SW_SIZE + 2, w.name);
    i++;
  }
  const int y0 = SW_Y + SW_SIZE + lv_font_get_line_height(LVF_SMALL) + 10;

  lv_obj_t *cv = lv_obj_create(s);
  lv_obj_remove_style_all(cv);
  lv_obj_set_pos(cv, 6, y0);
  lv_obj_set_size(cv, SCREEN_W / 2 - 12, SCREEN_H - y0 - 6);
  lv_obj_set_style_border_color(cv, lvp_col(0x39C7), 0);
  lv_obj_set_style_border_width(cv, 1, 0);
  lv_obj_add_event_cb(cv, curve_draw, LV_EVENT_DRAW_MAIN, NULL);

  /*  LVGL's own wrapping, and its own cut with dots. */
  lv_obj_t *wr = label(s, LVF_SMALL, 0xFFFF, SCREEN_W / 2, y0,
                       "Ein langer Warntext des Deutschen Wetterdienstes, der in mehrere "
                       "Zeilen umbrochen wird, wie draw_wrapped() es heute tut, und nach "
                       "drei Zeilen endet, auch wenn noch mehr zu sagen w\xC3\xA4re.");
  lv_obj_set_width(wr, SCREEN_W / 2 - 6);
  lv_label_set_long_mode(wr, LV_LABEL_LONG_MODE_WRAP);
  lv_label_set_max_lines(wr, 3);
  lv_obj_t *cut = label(s, LVF_SMALL, 0x867D, SCREEN_W / 2, y0 + 4 * lv_font_get_line_height(LVF_SMALL),
                        "Rathausmarkt 1, 20095 Hamburg, Deutschland, Europa, Erde");
  /*  Dots need a fixed height: one line. */
  lv_obj_set_size(cut, SCREEN_W / 2 - 6, lv_font_get_line_height(LVF_SMALL));
  lv_label_set_long_mode(cut, LV_LABEL_LONG_MODE_DOTS);
}

/*  After sheet 4 is in buffer `buf`: does each swatch hold its colour's RGB565 word in the
 *  order the panel takes? */
static void check_colours(int buf)
{
  const uint16_t *px = (const uint16_t *)ui_lv_buffer(buf);
  int ok = 0, i = 0;
  for (const swatch_t &w : SWATCH) {
    const int      x    = 6 + i * (SW_SIZE + 8) + SW_SIZE / 2, y = SW_Y + SW_SIZE / 2;
    const uint16_t got  = px[y * SCREEN_W + x];
    const uint16_t c    = (uint16_t)(((w.r & 0xF8) << 8) | ((w.g & 0xFC) << 3) | (w.b >> 3));
    const uint16_t want = lvp_word(c);
    if (got == want) ok++;
    else Log.printf("lvgl test: colour %s: buffer holds 0x%04X, expected 0x%04X\n", w.name, got, want);
    i++;
  }
  Log.printf("lvgl test: colours in the buffer as expected: %d of %d\n", ok, i);
}

/*----- sheet 5: a new panel - colours, edges, single pixels ---------------------------------------
 *  For the eye, on a board that shows its first picture: each bar has the colour its name
 *  says (byte order, red and blue the right way round), the ramps have no step out of place
 *  (every data bit arrives), the outermost pixel row and column are lit on all four sides,
 *  and the 1-pixel lines stay lines (no scaling, a steady clock). */
static const struct { uint16_t c, text; const char *name; } BARS[] = {
  { 0xF800, 0xFFFF, "Rot" },     { 0x07E0, 0x0000, "Gr\xC3\xBCn" }, { 0x001F, 0xFFFF, "Blau" },
  { 0xFFFF, 0x0000, "Wei\xC3\x9F" }, { 0xFFE0, 0x0000, "Gelb" },    { 0x07FF, 0x0000, "Cyan" },
  { 0xF81F, 0xFFFF, "Magenta" }, { 0x0000, 0xFFFF, "Schwarz" },
};

static void panel_draw(lv_event_t *e)
{
  LvPaint   p(e);
  const int lh = lv_font_get_line_height(LVF_SMALL), top = lh + 8, bh = SCREEN_H * 3 / 10;
  const int n  = sizeof(BARS) / sizeof(BARS[0]);

  for (int i = 0; i < n; i++) {
    const int x0 = i * SCREEN_W / n, x1 = (i + 1) * SCREEN_W / n;
    p.fillRect(x0, top, x1 - x0, bh, BARS[i].c);
  }

  /*  Ramps: 32 steps of red, 64 of green, 32 of blue, 32 of grey. */
  int       y  = top + bh + 6;
  const int rh = SCREEN_H / 14;
  for (int k = 0; k < 4; k++, y += rh + 2) {
    const int steps = (k == 1) ? 64 : 32;
    for (int i = 0; i < steps; i++) {
      const int      x0 = i * SCREEN_W / steps, x1 = (i + 1) * SCREEN_W / steps;
      const uint16_t c  = (k == 0) ? (uint16_t)(i << 11) : (k == 1) ? (uint16_t)(i << 5)
                        : (k == 2) ? (uint16_t)i
                        : (uint16_t)((i << 11) | (i << 6) | ((i >> 4) << 5) | i);
      p.fillRect(x0, y, x1 - x0, rh, c);
    }
  }

  /*  Lines one pixel wide, one pixel apart. */
  y += 6;
  const int ph = SCREEN_H - y - 14, pw = SCREEN_W / 5;
  for (int x = 0; x < pw; x += 2) p.drawFastVLine(20 + x, y, ph, 0xFFFF);
  for (int r = 0; r < ph; r += 2) p.drawFastHLine(20 + pw + 20, y + r, pw, 0xFFFF);

  p.drawRect(0, 0, SCREEN_W, SCREEN_H, 0xFFFF);
  for (int i = 0; i < 4; i++)                          /* the four corner pixels sit in these */
    p.fillRect((i & 1) ? SCREEN_W - 6 : 0, (i & 2) ? SCREEN_H - 6 : 0, 6, 6, 0xFFE0);
}

static lv_obj_t *whole(lv_obj_t *s, lv_event_cb_t cb)
{
  lv_obj_t *o = lv_obj_create(s);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, 0, 0);
  lv_obj_set_size(o, SCREEN_W, SCREEN_H);
  lv_obj_add_event_cb(o, cb, LV_EVENT_DRAW_MAIN, NULL);
  lv_obj_move_background(o);
  return o;
}

static void sheet_panel(lv_obj_t *s)
{
  whole(s, panel_draw);
  const int lh = lv_font_get_line_height(LVF_SMALL), n = sizeof(BARS) / sizeof(BARS[0]);
  for (int i = 0; i < n; i++)
    label(s, LVF_SMALL, BARS[i].text, i * SCREEN_W / n + 8, lh + 14, BARS[i].name);
  label(s, LVF_SMALL, 0xFFFF, SCREEN_W / 2 - 40, SCREEN_H - 20 - lh, PANEL_NAME);
}

/*----- sheet 6: touch ---------------------------------------------------------------------------
 *  Crosses to put a finger on, four of them in the corners and five along the top edge; one
 *  that was hit turns green. Every sample leaves a dot, so a finger drawn across the glass
 *  shows whether the coordinates run straight and reach the edges. Fed by lvt_touch() from
 *  the panel test's loop (ui.cpp); lvt_touch_report() has the figures. */
#define TT_IN     (SCREEN_H / 20)            /* a cross's distance from the edge */
#define TT_NEAR   (SCREEN_H / 10)            /* this close counts as meant       */
#define TT_DOTS   800
#define TT_NEW_MS 80                         /* no sample for so long: a new contact */
static const struct { uint8_t x, y; } TARGET[] = {     /* in quarters of the way */
  { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 0, 2 }, { 2, 2 }, { 4, 2 }, { 0, 4 }, { 2, 4 }, { 4, 4 },
};
#define TT_N ((int)(sizeof(TARGET) / sizeof(TARGET[0])))
static bool tt_hit[TT_N];
/*  Every contact: where it began, the sum for its mean, how far it wandered. A tap's first
 *  sample is taken while the finger is still coming down, so the mean is the better one. */
#define TT_LOG    80
static struct { int16_t x, y, x0, x1, y0, y1; int32_t sx, sy; int n; } tt_log[TT_LOG];
static struct { int16_t x, y; } tt_dot[TT_DOTS];
static int       tt_dots = 0, tt_contacts = 0, tt_samples = 0;
static int       tt_x0 = SCREEN_W, tt_x1 = -1, tt_y0 = SCREEN_H, tt_y1 = -1;
static uint32_t  tt_last = 0;
static lv_obj_t *tt_obj = NULL, *tt_lbl = NULL;

static int tt_px(int i) { return TT_IN + TARGET[i].x * (SCREEN_W - 1 - 2 * TT_IN) / 4; }
static int tt_py(int i) { return TT_IN + TARGET[i].y * (SCREEN_H - 1 - 2 * TT_IN) / 4; }

static void touch_draw(lv_event_t *e)
{
  LvPaint p(e);
  p.drawRect(0, 0, SCREEN_W, SCREEN_H, 0x7BEF);
  for (int i = 0; i < TT_N; i++) {
    const uint16_t c = tt_hit[i] ? 0x07E0 : 0xFFE0;
    p.drawFastHLine(tt_px(i) - 20, tt_py(i), 41, c);
    p.drawFastVLine(tt_px(i), tt_py(i) - 20, 41, c);
    p.drawCircle(tt_px(i), tt_py(i), 14, c);
  }
  const int n = tt_dots < TT_DOTS ? tt_dots : TT_DOTS;
  for (int i = 0; i < n; i++) p.fillRect(tt_dot[i].x - 1, tt_dot[i].y - 1, 3, 3, 0x07FF);
}

static void sheet_touch(lv_obj_t *s)
{
  memset(tt_hit, 0, sizeof(tt_hit));
  tt_dots = tt_contacts = tt_samples = 0;
  tt_x0 = SCREEN_W; tt_y0 = SCREEN_H; tt_x1 = tt_y1 = -1;
  tt_obj = whole(s, touch_draw);
  /*  The corners belong to the crosses: title and clock move towards the middle. */
  lv_obj_set_pos(lv_obj_get_child(s, 1), SCREEN_W / 4, SCREEN_H / 4);
  lv_obj_set_pos(lbl_clock, -SCREEN_W / 4, SCREEN_H / 4);
  tt_lbl = label(s, LVF_LARGE, 0xFFFF, SCREEN_W / 4, SCREEN_H * 5 / 8, "-");
}

/*  The cross nearest to x, y, or -1 if none is near. */
static int tt_near(int x, int y)
{
  int  best = -1;
  long bd   = (long)TT_NEAR * TT_NEAR;
  for (int i = 0; i < TT_N; i++) {
    const long dx = x - tt_px(i), dy = y - tt_py(i), d = dx * dx + dy * dy;
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

void lvt_touch(int x, int y)
{
  if (sheet != 6 || !scr) return;
  const uint32_t now = millis();
  if (!tt_samples || now - tt_last > TT_NEW_MS) {
    if (tt_contacts < TT_LOG) tt_log[tt_contacts] = { (int16_t)x, (int16_t)y, (int16_t)x, (int16_t)x, (int16_t)y, (int16_t)y, 0, 0, 0 };
    tt_contacts++;
    const int c = tt_near(x, y);
    if (c >= 0 && !tt_hit[c]) {
      tt_hit[c] = true;
      lv_obj_invalidate(tt_obj);
    }
  }
  if (tt_contacts <= TT_LOG) {
    auto &l = tt_log[tt_contacts - 1];
    l.sx += x; l.sy += y; l.n++;
    if (x < l.x0) l.x0 = (int16_t)x;
    if (x > l.x1) l.x1 = (int16_t)x;
    if (y < l.y0) l.y0 = (int16_t)y;
    if (y > l.y1) l.y1 = (int16_t)y;
  }
  tt_last = now;
  tt_samples++;
  if (x < tt_x0) tt_x0 = x;
  if (x > tt_x1) tt_x1 = x;
  if (y < tt_y0) tt_y0 = y;
  if (y > tt_y1) tt_y1 = y;
  tt_dot[tt_dots % TT_DOTS].x = (int16_t)x;
  tt_dot[tt_dots % TT_DOTS].y = (int16_t)y;
  tt_dots++;
  const lv_area_t a = { x - 2, y - 2, x + 2, y + 2 };
  lv_obj_invalidate_area(tt_obj, &a);
  lv_label_set_text_fmt(tt_lbl, "x %d  y %d", x, y);
}

/*  All contacts: a tap as its distance from the cross it meant, a drawn line as its reach. */
void lvt_touch_report(void)
{
  Log.printf("touch test: %d contacts, %d samples, x %d to %d of 0 to %d, y %d to %d of 0 to %d\n", tt_contacts,
             tt_samples, tt_x0, tt_x1, SCREEN_W - 1, tt_y0, tt_y1, SCREEN_H - 1);
  for (int i = 0; i < tt_contacts && i < TT_LOG; i++) {
    const auto &l = tt_log[i];
    if (!l.n) continue;
    const int mx = (int)(l.sx / l.n), my = (int)(l.sy / l.n), c = tt_near(mx, my);
    if (c < 0 || l.x1 - l.x0 > TT_NEAR || l.y1 - l.y0 > TT_NEAR)
      Log.printf("touch test: %2d  line, x %d to %d, y %d to %d, %d samples\n", i + 1, l.x0, l.x1, l.y0, l.y1, l.n);
    else
      Log.printf("touch test: %2d  cross %2d at %4d,%3d: first %+d,%+d  mean %+d,%+d  spread %d,%d  %d samples\n", i + 1,
                 c + 1, tt_px(c), tt_py(c), l.x - tt_px(c), l.y - tt_py(c), mx - tt_px(c), my - tt_py(c),
                 l.x1 - l.x0, l.y1 - l.y0, l.n);
  }
}

/*----- what ui.cpp calls ---------------------------------------------------------------------------*/

/*  Builds sheet `n` and renders it into page buffer `buf`; false for no such sheet. */
bool lvt_sheet(int n, int buf)
{
  static const char *const TITLE[] = {
    "", "1 Schriften", "2 Wettersymbole (LittleFS)", "3 Mond, Icons, Windpfeil", "4 Farben und Zeiten",
    "5 Panel", "6 Touch: Kreuze ber\xC3\xBChren",
  };
  if (n < 1 || n > 6) return false;

  lv_obj_t *old = scr;
  scr   = new_screen(TITLE[n]);
  sheet = n;
  const uint32_t tb = micros();
  switch (n) {
    case 1: sheet_fonts(scr);   break;
    case 2: sheet_symbols(scr); break;
    case 3: sheet_moon(scr);    break;
    case 4: sheet_timing(scr);  break;
    case 5: sheet_panel(scr);   break;
    case 6: sheet_touch(scr);   break;
  }
  const uint32_t built = micros() - tb;
  const uint32_t us    = lvp_render(scr, buf);
  if (old) lv_obj_delete(old);
  Log.printf("lvgl test: sheet %d built in %lu ms, rendered into buffer %d in %lu ms\n",
             n, (unsigned long)(built / 1000), buf, (unsigned long)(us / 1000));
  if (n == 4) check_colours(buf);
  mem_line("after the sheet");
  return true;
}

/*  Every ui_task pass while a sheet is on the glass. */
void lvt_tick(void)
{
  const time_t t = time(NULL);
  struct tm    lt;
  localtime_r(&t, &lt);
  if (lt.tm_sec != shown_s && lbl_clock) {
    shown_s = lt.tm_sec;
    lv_label_set_text_fmt(lbl_clock, "%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
  }

  const uint32_t t0 = micros();
  lvp_handler();
  const uint32_t us = micros() - t0;
  if (lvp_flush_px && logged < 3) {
    logged++;
    Log.printf("lvgl test: clock: redraw + flush %lu us, of it flush %lu us for %lu px\n",
               (unsigned long)us, (unsigned long)lvp_flush_us, (unsigned long)lvp_flush_px);
  }

  /*  Sheet 4, a few seconds in: the whole screen again, to time a full flush. */
  if (sheet == 4 && logged == 3) {
    logged++;
    lv_obj_invalidate(scr);
    const uint32_t t1 = micros();
    lvp_handler();
    Log.printf("lvgl test: full redraw + flush %lu ms, of it flush %lu ms for %lu px\n",
               (unsigned long)((micros() - t1) / 1000), (unsigned long)(lvp_flush_us / 1000),
               (unsigned long)lvp_flush_px);
  }
}

/*  The 1 Hz update and the radar's frames as the mean of ten, the rest one by one. */
void lvt_time(int what, uint8_t page, uint32_t us)
{
  static const char *const WHAT[] = { "rendered", "redrawn", "1 Hz update" };
  static uint32_t sum = 0, most = 0, n = 0;
  static int      key = -1;
  if (what == LVT_ARRIVE || (what == LVT_STAY && page != PAGE_RADAR)) {
    Log.printf("lvgl test: page %u %s in %lu us\n", page, WHAT[what], (unsigned long)us);
    return;
  }
  if (key != what * 16 + page) { key = what * 16 + page; sum = most = n = 0; }
  sum += us;
  if (us > most) most = us;
  if (++n < 10) return;
  Log.printf("lvgl test: page %u %s in %lu us (mean of 10, most %lu), %lu px copied in %lu us\n",
             page, WHAT[what], (unsigned long)(sum / n), (unsigned long)most,
             (unsigned long)lvp_flush_px, (unsigned long)lvp_flush_us);
  sum = most = n = 0;
}

void lvt_end(void)
{
  static lv_obj_t *blank = NULL;              /* LVGL will not delete its active screen */
  if (scr) {
    if (!blank) blank = lv_obj_create(NULL);
    lv_screen_load(blank);
    lv_obj_delete(scr);
    scr = NULL;
  }
  lbl_clock = NULL;
  sheet     = 0;
  mem_line("sheets closed");
}

#endif /* LVGL_TEST */

/*======================================================================================
 *  lv_paint - drawing calls painted straight into LVGL's buffer
 *
 *  LvPaint is what the pages, the popups and the line icons (icons.h) draw with: made in a
 *  draw event of an LVGL object (LV_EVENT_DRAW_MAIN or _POST), it sets the pixels of the
 *  layer LVGL is drawing.
 *
 *      static void mark_draw(lv_event_t *e)
 *      {
 *        LvPaint p(e);
 *        icon_pagemark(&p, x, y, d, cols, up, down, col, row, COL_YELLOW, COL_DKGREY);
 *      }
 *      lv_obj_add_event_cb(obj, mark_draw, LV_EVENT_DRAW_MAIN, NULL);
 *
 *  Why pixels and not lv_draw_line() and friends:
 *  - speed: every lv_draw_*() call is a draw task allocated on LVGL's heap; a chart trace
 *    is one segment per pixel column, so hundreds of them;
 *  - the look: the shapes are not anti-aliased and follow the rules of the library this
 *    firmware drew with before LVGL (lv_paint.cpp has its licence).
 *  Text and images go through LVGL (lv_draw_label(), lv_draw_image()).
 *
 *  This relies on two properties of the configuration, both checked: LV_USE_OS is
 *  LV_OS_NONE, so LVGL carries out each draw task the moment it is created and what lies
 *  under the object is already in the buffer when the event runs; and the layer's pixels
 *  are reachable (lv_layer_t is public). Coordinates are the screen's; the painter clips
 *  to the area LVGL is redrawing, which never extends past the object.
 *
 *  ui_task only, like all of LVGL.
 *====================================================================================*/
#ifndef LV_PAINT_H
#define LV_PAINT_H

#include <stdint.h>
#include <utility>
#include "lvgl.h"
#include "panel_geom.h"
#include "lv_port.h"

/*  The width `s` takes in font `f`: each glyph advances the pen, and the last one counts
 *  with its box where that reaches further than its advance ("€" does by a pixel). A first
 *  glyph that hangs left of the pen moves the whole string right, by `lead`. The painter and
 *  the labels of lv_ui.h both place text by it. */
int32_t lvp_text_width(const lv_font_t *f, const char *s, int32_t *lead = nullptr);

/*  The buffer itself, for loops that set many pixels one by one (weather_sky.cpp): the pixel x, y is
 *  px[y * stride + x], and only x0 .. x1, y0 .. y1 may be touched. */
typedef struct {
  uint16_t *px;                          /* RGB565                                  */
  int32_t   stride;                      /* words a row                             */
  int32_t   x0, y0, x1, y1;              /* inclusive                               */
  bool      swap;                        /* high byte first                         */
} lvp_raw_t;

class LvPaint {
public:
  /*  Starts with the small font and datum top left. */
  explicit LvPaint(lv_event_t *e);       /* in a draw event of an LVGL object       */
  explicit LvPaint(lv_layer_t *layer);

  /*  False if the layer was of no use (a colour format the painter does not write); then
   *  every call below does nothing. */
  bool ok(void) const { return px_ != nullptr; }

  /*  Whether any of x, y, w x h lies in the area LVGL is redrawing - to skip work. */
  bool visible(int32_t x, int32_t y, int32_t w, int32_t h) const
  {
    return px_ && x <= cr_ && x + w - 1 >= cl_ && y <= cb_ && y + h - 1 >= ct_;
  }

  /*  False if the buffer does not hold RGB565, or there is nothing to redraw. */
  bool raw(lvp_raw_t *r) const;

  int32_t width(void)  const { return SCREEN_W; }
  int32_t height(void) const { return SCREEN_H; }

  /*----- shapes; the colour is an RGB565 word (ui_style.h's COL_*) --------------------*/
  void drawPixel(int32_t x, int32_t y, uint16_t c);
  /*  `a` of 255 parts of the colour over what is there: a smooth edge. */
  void blendPixel(int32_t x, int32_t y, uint16_t c, uint8_t a);
  void drawFastHLine(int32_t x, int32_t y, int32_t w, uint16_t c);
  void drawFastVLine(int32_t x, int32_t y, int32_t h, uint16_t c);
  void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
  void drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
  void fillRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c);
  void drawRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c);
  void drawCircle(int32_t x, int32_t y, int32_t r, uint16_t c);
  void fillCircle(int32_t x, int32_t y, int32_t r, uint16_t c);
  void drawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c);
  void fillTriangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                    uint16_t c);
  /*  The ring between radii r0 and r1 from angle a0 to a1, in degrees clockwise from
   *  3 o'clock. */
  void fillArc(int32_t x, int32_t y, int32_t r0, int32_t r1, float a0, float a1, uint16_t c);
  void fillScreen(uint16_t c) { fillRect(0, 0, SCREEN_W, SCREEN_H, c); }

  /*----- text, anchored by a datum (ui_style.h's DAT_*) --------------------------------
   *  With a background colour that differs from the text's, drawString() first fills the
   *  text's box - textWidth() by the font's height - and so blanks whatever lay there.
   *  With one colour, or the same twice, the glyphs alone are drawn. */
  void    setFont(const lv_font_t *f) { font_ = f; }   /* LVF_SMALL, LVF_LARGE (lv_port.h) */
  void    setTextDatum(uint8_t d)     { datum_ = d; }
  void    setTextColor(uint16_t fg)   { fg_ = fg; bg_ = fg; }
  void    setTextColor(uint16_t fg, uint16_t bg) { fg_ = fg; bg_ = bg; }
  int32_t drawString(const char *s, int32_t x, int32_t y);
  /*  Arduino's String and the like: anything with c_str(), not a char array. */
  template <class S, class = decltype(std::declval<const S &>().c_str())>
  int32_t drawString(const S &s, int32_t x, int32_t y) { return drawString(s.c_str(), x, y); }
  int32_t textWidth(const char *s) const;
  template <class S, class = decltype(std::declval<const S &>().c_str())>
  int32_t textWidth(const S &s) const { return textWidth(s.c_str()); }
  int32_t fontHeight(void) const;

  /*----- pixels: `w` x `h` RGB565 words in the CPU's order, row by row - the PNG decode
   *  of the flights page's map. -------------------------------------------------------*/
  void pushImage(int32_t x, int32_t y, int32_t w, int32_t h, const uint16_t *data);

  /*----- images (lvp_img_cached()): at x, y as they are, or turned by `deg` clockwise about
   *  the point px, py of the image, anti-aliased - the wind arrow. -----------------------*/
  void drawImage(const lv_image_dsc_t *d, int32_t x, int32_t y);
  void drawImageRotated(const lv_image_dsc_t *d, int32_t x, int32_t y, int32_t px, int32_t py,
                        float deg);
  /*  An image drawn on black, laid over what is there: of each pixel the brighter of the two,
   *  channel by channel, so the black round the artwork lets the ground through. Its middle at
   *  cx, cy, averaged down to `w` pixels wide (0: as it is). */
  void drawImageLight(const lv_image_dsc_t *d, int32_t cx, int32_t cy, int32_t w = 0);

  /*  `w` x `h` bytes of palette indices, row by row, through `pal` (RGB565 words in the
   *  CPU's order) - the radar frames. */
  void blit8(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *idx, const uint16_t *pal);

  /*----- a QR code: `version` is the smallest to try, level L, modules of w / size
   *  pixels, white around them up to the square w x w at x, y. -------------------------*/
  void qrcode(const char *text, int32_t x, int32_t y, int32_t w, uint8_t version);

private:
  void init(lv_layer_t *layer);
  void hline(int32_t x, int32_t y, int32_t w, uint16_t c);    /* clipped */
  void vline(int32_t x, int32_t y, int32_t h, uint16_t c);
  void rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
  void fill_pc(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c); /* pre-clipped */
  uint16_t get(int32_t x, int32_t y) const;                             /* pre-clipped */
  void circle_fill_helper(int32_t x, int32_t y, int32_t r, uint8_t corners, int32_t delta,
                          uint16_t c);
  void arc_helper(int32_t cx, int32_t cy, int32_t ro, int32_t ri, float start, float end,
                  uint16_t c);

  lv_layer_t        *layer_  = nullptr;
  uint8_t           *px_     = nullptr;   /* the layer's pixel (0, 0) of its buffer   */
  uint32_t           stride_ = 0;         /* bytes per row                            */
  int32_t            bx_ = 0, by_ = 0;    /* screen position of the buffer's (0, 0)   */
  lv_color_format_t  cf_     = LV_COLOR_FORMAT_UNKNOWN;
  int32_t            cl_ = 0, ct_ = 0, cr_ = -1, cb_ = -1;  /* clip, inclusive        */
  const lv_font_t   *font_   = LVF_SMALL;
  uint8_t            datum_  = 0;
  uint16_t           fg_     = 0xFFFF;
  uint16_t           bg_     = 0xFFFF;      /* = fg_: no box behind the text            */
};

#endif /* LV_PAINT_H */

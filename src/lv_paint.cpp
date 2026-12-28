/*======================================================================================
 *  lv_paint - drawing calls into LVGL's buffer; see include/lv_paint.h
 *
 *  The rasterisation of the shapes - Bresenham lines, midpoint circles, triangle edges, the
 *  arc test - and the rules for the width and the box of a text are adapted from LovyanGFX,
 *  Copyright (c) 2020 lovyan03 (https://github.com/lovyan03), FreeBSD licence; its
 *  primitives go back to Adafruit GFX, Copyright (c) 2012 Adafruit Industries, BSD
 *  licence:
 *
 *    Redistribution and use in source and binary forms, with or without modification,
 *    are permitted provided that the following conditions are met:
 *    1. Redistributions of source code must retain the above copyright notice, this
 *       list of conditions and the following disclaimer.
 *    2. Redistributions in binary form must reproduce the above copyright notice, this
 *       list of conditions and the following disclaimer in the documentation and/or
 *       other materials provided with the distribution.
 *    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY
 *    EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 *    OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT
 *    SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 *    INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED
 *    TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 *    BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 *    CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 *    ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH
 *    DAMAGE.
 *====================================================================================*/
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include "lv_paint.h"
#include "accel.h"
#include "src/draw/lv_draw_private.h"     /* lv_draw_task_t: see sync() */
#include "src/libs/qrcode/qrcodegen.h"

#if LV_USE_OS != LV_OS_NONE
#error "lv_paint.cpp needs LV_USE_OS == LV_OS_NONE: with a draw thread the layer may not hold what lies under the object yet"
#endif

/*----- set-up ---------------------------------------------------------------------------*/

/*  Every draw task of the layer carried out. Without an OS LVGL runs each one as it is
 *  created, so this finds nothing to do; it is here so that a change of that does not
 *  turn into pixels drawn under, instead of over, what was meant to be beneath them. */
static void sync(lv_layer_t *layer)
{
  for (int guard = 0; guard < 64; guard++) {
    bool open = false;
    for (lv_draw_task_t *t = layer->draw_task_head; t; t = t->next) {
      if (t->state != LV_DRAW_TASK_STATE_FINISHED && t->state != LV_DRAW_TASK_STATE_FAILED) {
        open = true;
        break;
      }
    }
    if (!open) return;
    lv_draw_dispatch();
  }
}

LvPaint::LvPaint(lv_event_t *e)      { init(lv_event_get_layer(e)); }
LvPaint::LvPaint(lv_layer_t *layer)  { init(layer); }

void LvPaint::init(lv_layer_t *layer)
{
  layer_ = layer;
  if (!layer || !layer->draw_buf || !layer->draw_buf->data) return;
  const lv_color_format_t cf = (lv_color_format_t)layer->draw_buf->header.cf;
  if (cf != LV_COLOR_FORMAT_RGB565_SWAPPED && cf != LV_COLOR_FORMAT_RGB565 &&
      cf != LV_COLOR_FORMAT_ARGB8888 && cf != LV_COLOR_FORMAT_XRGB8888) {
    LV_LOG_WARN("lv_paint: layer format %d not supported, nothing drawn", (int)cf);
    return;
  }
  sync(layer);
  cf_     = cf;
  px_     = layer->draw_buf->data;
  stride_ = layer->draw_buf->header.stride;
  bx_     = layer->buf_area.x1;
  by_     = layer->buf_area.y1;

  /*  The clip LVGL has set for this object, within the buffer; empty when the two do
   *  not meet (cr_ < cl_), and then nothing is drawn. */
  const lv_area_t &k = layer->_clip_area, &b = layer->buf_area;
  cl_ = std::max(k.x1, b.x1);
  ct_ = std::max(k.y1, b.y1);
  cr_ = std::min(k.x2, b.x2);
  cb_ = std::min(k.y2, b.y2);
}

bool LvPaint::raw(lvp_raw_t *r) const
{
  if (!px_ || cr_ < cl_ || cb_ < ct_) return false;
  if (cf_ != LV_COLOR_FORMAT_RGB565_SWAPPED && cf_ != LV_COLOR_FORMAT_RGB565) return false;
  r->stride = (int32_t)(stride_ / 2);
  r->px     = (uint16_t *)px_ - by_ * r->stride - bx_;
  r->x0 = cl_; r->y0 = ct_; r->x1 = cr_; r->y1 = cb_;
  r->swap   = cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED;
  return true;
}

/*----- the one place that writes pixels ---------------------------------------------------*/
void LvPaint::fill_pc(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
  uint8_t *row = px_ + (size_t)(y - by_) * stride_;
  if (cf_ == LV_COLOR_FORMAT_RGB565 && w * h >= ACCEL_MIN_PX &&
      accel_fill(row, stride_, x - bx_, w, h, c)) return;
  if (cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED || cf_ == LV_COLOR_FORMAT_RGB565) {
    const uint16_t v = (cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED) ? (uint16_t)((c >> 8) | (c << 8)) : c;
    for (; h > 0; h--, row += stride_) {
      uint16_t *p = (uint16_t *)row + (x - bx_);
      for (int32_t i = 0; i < w; i++) p[i] = v;
    }
  }
  else {
    const uint32_t v = 0xFF000000u | ((uint32_t)((c >> 8) & 0xF8) << 16) |
                       ((uint32_t)((c >> 3) & 0xFC) << 8) | (uint32_t)((c << 3) & 0xF8);
    for (; h > 0; h--, row += stride_) {
      uint32_t *p = (uint32_t *)row + (x - bx_);
      for (int32_t i = 0; i < w; i++) p[i] = v;
    }
  }
}

/*  The one place that reads one. */
uint16_t LvPaint::get(int32_t x, int32_t y) const
{
  const uint8_t *row = px_ + (size_t)(y - by_) * stride_;
  if (cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED || cf_ == LV_COLOR_FORMAT_RGB565) {
    const uint16_t v = ((const uint16_t *)row)[x - bx_];
    return (cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED) ? (uint16_t)((v >> 8) | (v << 8)) : v;
  }
  const uint32_t v = ((const uint32_t *)row)[x - bx_];
  return (uint16_t)(((v >> 8) & 0xF800) | ((v >> 5) & 0x07E0) | ((v >> 3) & 0x001F));
}

/*----- lines and rectangles, clipped ---------------------------------------------------------*/
void LvPaint::hline(int32_t x, int32_t y, int32_t w, uint16_t c)
{
  if (!px_ || y < ct_ || y > cb_) return;
  if (x < cl_) { w += x - cl_; x = cl_; }
  const int32_t cr = cr_ + 1 - x;
  if (w > cr) w = cr;
  if (w < 1) return;
  fill_pc(x, y, w, 1, c);
}

void LvPaint::vline(int32_t x, int32_t y, int32_t h, uint16_t c)
{
  if (!px_ || x < cl_ || x > cr_) return;
  if (y < ct_) { h += y - ct_; y = ct_; }
  const int32_t cb = cb_ + 1 - y;
  if (h > cb) h = cb;
  if (h < 1) return;
  fill_pc(x, y, 1, h, c);
}

void LvPaint::rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
  if (!px_) return;
  if (x < cl_) { w += x - cl_; x = cl_; }
  const int32_t cr = cr_ + 1 - x;
  if (w > cr) w = cr;
  if (w < 1) return;
  if (y < ct_) { h += y - ct_; y = ct_; }
  const int32_t cb = cb_ + 1 - y;
  if (h > cb) h = cb;
  if (h < 1) return;
  fill_pc(x, y, w, h, c);
}

/*  A negative extent counts back from x. */
static inline bool adjust_abs(int32_t &x, int32_t &w)
{
  if (w < 0) { x += w; w = -w; }
  return !w;
}

/*----- the primitives ----------------------------------------------------------------------*/
void LvPaint::drawPixel(int32_t x, int32_t y, uint16_t c)
{
  if (px_ && x >= cl_ && x <= cr_ && y >= ct_ && y <= cb_) fill_pc(x, y, 1, 1, c);
}

void LvPaint::blendPixel(int32_t x, int32_t y, uint16_t c, uint8_t a)
{
  if (!px_ || !a || x < cl_ || x > cr_ || y < ct_ || y > cb_) return;
  if (a < 255) {
    const uint16_t o = get(x, y);
    const auto mix = [&](int sh, int mask) {
      return ((((o >> sh) & mask) * (255 - a) + ((c >> sh) & mask) * a + 127) / 255) << sh;
    };
    c = (uint16_t)(mix(11, 31) | mix(5, 63) | mix(0, 31));
  }
  fill_pc(x, y, 1, 1, c);
}

void LvPaint::drawFastHLine(int32_t x, int32_t y, int32_t w, uint16_t c)
{
  adjust_abs(x, w);
  hline(x, y, w, c);
}

void LvPaint::drawFastVLine(int32_t x, int32_t y, int32_t h, uint16_t c)
{
  adjust_abs(y, h);
  vline(x, y, h, c);
}

void LvPaint::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
  adjust_abs(x, w);
  adjust_abs(y, h);
  rect(x, y, w, h, c);
}

void LvPaint::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
  if (adjust_abs(x, w) || adjust_abs(y, h)) return;
  hline(x, y, w, c);
  if (--h) {
    hline(x, y + h, w, c);
    if (--h) {
      vline(x, ++y, h, c);
      vline(x + w - 1, y, h, c);
    }
  }
}

void LvPaint::drawCircle(int32_t x, int32_t y, int32_t r, uint16_t c)
{
  if (r <= 0) {
    drawPixel(x, y, c);
    return;
  }
  int32_t f = 1 - r, ddF_y = -(r << 1), ddF_x = 1, i = 0, j = -1;
  do {
    while (f < 0) {
      ++i;
      f += (ddF_x += 2);
    }
    f += (ddF_y += 2);

    hline(x - i,     y + r, i - j, c);
    hline(x - i,     y - r, i - j, c);
    hline(x + j + 1, y - r, i - j, c);
    hline(x + j + 1, y + r, i - j, c);

    vline(x + r, y + j + 1, i - j, c);
    vline(x + r, y - i,     i - j, c);
    vline(x - r, y - i,     i - j, c);
    vline(x - r, y + j + 1, i - j, c);
    j = i;
  } while (i < --r);
}

void LvPaint::fillCircle(int32_t x, int32_t y, int32_t r, uint16_t c)
{
  hline(x - r, y, (r << 1) + 1, c);
  circle_fill_helper(x, y, r, 3, 0, c);
}

void LvPaint::circle_fill_helper(int32_t x, int32_t y, int32_t r, uint8_t corners,
                                 int32_t delta, uint16_t c)
{
  if (r <= 0) return;
  ++delta;
  int32_t f = 1 - r, ddF_y = -(r << 1), ddF_x = 1, i = 0;
  do {
    int32_t len = 0;
    while (f < 0) {
      f += (ddF_x += 2);
      ++len;
    }
    i += len;
    f += (ddF_y += 2);

    if (corners & 0x1) {
      if (len) rect(x - r, y + i - len + 1, (r << 1) + delta, len, c);
      hline(x - i, y + r, (i << 1) + delta, c);
    }
    if (corners & 0x2) {
      hline(x - i, y - r, (i << 1) + delta, c);
      if (len) rect(x - r, y - i, (r << 1) + delta, len, c);
    }
  } while (i < --r);
}

void LvPaint::drawRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
  if (adjust_abs(x, w) || adjust_abs(y, h)) return;
  w--;
  h--;
  int32_t len = (r << 1) + 1;
  int32_t y1 = y + h - r;
  int32_t y0 = y + r;
  vline(x,     y0 + 1, h - len, c);
  vline(x + w, y0 + 1, h - len, c);

  int32_t x1 = x + w - r;
  int32_t x0 = x + r;
  hline(x0 + 1, y,     w - len, c);
  hline(x0 + 1, y + h, w - len, c);

  int32_t f = 1 - r, ddF_y = -(r << 1), ddF_x = 1;
  len = 0;
  for (int32_t i = 0; i <= r; i++) {
    len++;
    if (f >= 0) {
      hline(x0 - i,           y0 - r, len, c);
      hline(x0 - i,           y1 + r, len, c);
      hline(x1 + i - len + 1, y1 + r, len, c);
      hline(x1 + i - len + 1, y0 - r, len, c);
      vline(x1 + r, y1 + i - len + 1, len, c);
      vline(x0 - r, y1 + i - len + 1, len, c);
      vline(x1 + r, y0 - i, len, c);
      vline(x0 - r, y0 - i, len, c);
      len = 0;
      r--;
      ddF_y += 2;
      f     += ddF_y;
    }
    ddF_x += 2;
    f     += ddF_x;
  }
}

void LvPaint::fillRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
  if (adjust_abs(x, w) || adjust_abs(y, h)) return;
  int32_t y2 = y + r;
  int32_t y1 = y + h - r - 1;
  int32_t ddF_y = -(r << 1);
  int32_t delta = w + ddF_y;
  rect(x, y2, w, h + ddF_y, c);
  int32_t x0 = x + r;
  int32_t f = 1 - r, ddF_x = 1, len = 0;
  for (int32_t i = 0; i <= r; i++) {
    len++;
    if (f >= 0) {
      rect(x0 - r, y2 - i,           (r << 1) + delta, len, c);
      rect(x0 - r, y1 + i - len + 1, (r << 1) + delta, len, c);
      if (i == r) break;
      len = 0;
      hline(x0 - i, y1 + r, (i << 1) + delta, c);
      ddF_y += 2;
      f     += ddF_y;
      hline(x0 - i, y2 - r, (i << 1) + delta, c);
      r--;
    }
    ddF_x += 2;
    f     += ddF_x;
  }
}

void LvPaint::drawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
  if (!px_) return;
  const bool steep = abs(y1 - y0) > abs(x1 - x0);

  int32_t xstart = cl_, ystart = ct_, xend = cr_, yend = cb_;
  if (steep) {
    std::swap(xstart, ystart);
    std::swap(xend, yend);
    std::swap(x0, y0);
    std::swap(x1, y1);
  }
  if (x0 > x1) {
    std::swap(x0, x1);
    std::swap(y0, y1);
  }
  if (x0 > xend || x1 < xstart) return;
  if (std::max(y0, y1) < ystart || std::min(y0, y1) > yend) return;
  xend = std::min(x1, xend);

  const int32_t dy    = abs(y1 - y0);
  const int32_t ystep = (y1 > y0) ? 1 : -1;
  const int32_t dx    = x1 - x0;
  int32_t       err   = dx >> 1;

  while (x0 < xstart || y0 < ystart || y0 > yend) {
    err -= dy;
    if (err < 0) {
      err += dx;
      y0  += ystep;
    }
    if (++x0 > xend) return;
  }
  int32_t xs = x0, dlen = 0;
  if (ystep < 0) std::swap(ystart, yend);
  yend += ystep;

  if (steep) {
    do {
      ++dlen;
      if ((err -= dy) < 0) {
        fill_pc(y0, xs, 1, dlen, c);
        err += dx;
        xs = x0 + 1; dlen = 0; y0 += ystep;
        if (y0 == yend) break;
      }
    } while (++x0 <= xend);
    if (dlen) fill_pc(y0, xs, 1, dlen, c);
  }
  else {
    do {
      ++dlen;
      if ((err -= dy) < 0) {
        fill_pc(xs, y0, dlen, 1, c);
        err += dx;
        xs = x0 + 1; dlen = 0; y0 += ystep;
        if (y0 == yend) break;
      }
    } while (++x0 <= xend);
    if (dlen) fill_pc(xs, y0, dlen, 1, c);
  }
}

void LvPaint::fillTriangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2,
                           int32_t y2, uint16_t c)
{
  int32_t a, b;

  if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }
  if (y1 > y2) { std::swap(y2, y1); std::swap(x2, x1); }
  if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }

  if (y0 == y2) {                       /* all on one line */
    a = b = x0;
    if (x1 < a)      a = x1;
    else if (x1 > b) b = x1;
    if (x2 < a)      a = x2;
    else if (x2 > b) b = x2;
    drawFastHLine(a, y0, b - a + 1, c);
    return;
  }
  if ((x1 - x0) * (y2 - y0) == (x2 - x0) * (y1 - y0)) {
    drawLine(x0, y0, x2, y2, c);
    return;
  }

  int32_t dy1 = y1 - y0, dy2 = y2 - y0;
  const bool change = ((x1 - x0) * dy2 > (x2 - x0) * dy1);
  int32_t dx1 = abs(x1 - x0), dx2 = abs(x2 - x0);
  int32_t xstep1 = x1 < x0 ? -1 : 1, xstep2 = x2 < x0 ? -1 : 1;
  a = b = x0;
  if (change) {
    std::swap(dx1, dx2);
    std::swap(dy1, dy2);
    std::swap(xstep1, xstep2);
  }
  int32_t err1 = (std::max(dx1, dy1) >> 1) + (xstep1 < 0 ? std::min(dx1, dy1) : dx1);
  int32_t err2 = (std::max(dx2, dy2) >> 1) + (xstep2 > 0 ? std::min(dx2, dy2) : dx2);
  if (y0 != y1) {
    do {
      err1 -= dx1;
      while (err1 < 0) { err1 += dy1; a += xstep1; }
      err2 -= dx2;
      while (err2 < 0) { err2 += dy2; b += xstep2; }
      hline(a, y0, b - a + 1, c);
    } while (++y0 < y1);
  }

  if (change) {
    b      = x1;
    xstep2 = x2 < x1 ? -1 : 1;
    dx2    = abs(x2 - x1);
    dy2    = y2 - y1;
    err2   = (std::max(dx2, dy2) >> 1) + (xstep2 > 0 ? std::min(dx2, dy2) : dx2);
  }
  else {
    a      = x1;
    dx1    = abs(x2 - x1);
    dy1    = y2 - y1;
    xstep1 = x2 < x1 ? -1 : 1;
    err1   = (std::max(dx1, dy1) >> 1) + (xstep1 < 0 ? std::min(dx1, dy1) : dx1);
  }
  do {
    err1 -= dx1;
    while (err1 < 0) { err1 += dy1; if ((a += xstep1) == x2) break; }
    err2 -= dx2;
    while (err2 < 0) { err2 += dy2; if ((b += xstep2) == x2) break; }
    hline(a, y0, b - a + 1, c);
  } while (++y0 <= y2);
}

/*  The angles normalised, then arc_helper(). */
void LvPaint::fillArc(int32_t x, int32_t y, int32_t r0, int32_t r1, float start, float end,
                      uint16_t c)
{
  if (r0 < r1) std::swap(r0, r1);
  if (r1 < 0) return;

  const bool ring = fabsf(start - end) >= 360;
  start = fmodf(start, 360);
  end   = fmodf(end, 360);
  if (start < 0.0f) start = fmodf(start + 360.0f, 360);
  if (end < 0.0f)   end   = fmodf(end + 360.0f, 360);
  if (ring && (fabsf(start - end) <= 0.0001f)) { start = .0f; end = 360.0f; }
  arc_helper(x, y, r0, r1, start, end, c);
}

void LvPaint::arc_helper(int32_t cx, int32_t cy, int32_t ro, int32_t ri, float start, float end,
                         uint16_t c)
{
  if (!px_) return;
  const float deg_to_rad = 0.017453292519943295769236907684886f;
  const float s_cos  = cosf(start * deg_to_rad);
  const float e_cos  = cosf(end * deg_to_rad);
  const float sslope = s_cos / sinf(start * deg_to_rad);
  float       eslope = -1000000;
  if (end != 360.0f) eslope = e_cos / sinf(end * deg_to_rad);
  const float swidth = 0.5f / s_cos;
  const float ewidth = -0.5f / e_cos;

  const bool start180 = !(start < 180);
  const bool end180   = end < 180;
  const bool reversed = start + 180 < end || (end < start && start < end + 180);

  int32_t xleft = -ro, xright = ro + 1, y = -ro, ye = ro;
  if (!reversed) {
    if ((end >= 270 || end < 90) && (start >= 270 || start < 90)) xleft = 0;
    else if (end < 270 && end >= 90 && start < 270 && start >= 90) xright = 1;
    if (end >= 180 && start >= 180)    ye = 0;
    else if (end < 180 && start < 180) y  = 0;
  }
  if (y  < ct_ - cy)     y  = ct_ - cy;
  if (ye > cb_ - cy + 1) ye = cb_ - cy + 1;
  if (xleft  < cl_ - cx)     xleft  = cl_ - cx;
  if (xright > cr_ - cx + 1) xright = cr_ - cx + 1;

  const int32_t iradius2 = ri * (ri - 1);
  const int32_t oradius2 = ro * (ro + 1);

  do {
    const int32_t y2        = y * y;
    const int32_t compare_o = oradius2 - y2;
    const int32_t compare_i = iradius2 - y2;
    int32_t       xe        = (int32_t)ceilf(sqrtf((float)compare_o));
    int32_t       x         = 1 - xe;

    if (x < xleft)   x  = xleft;
    if (xe > xright) xe = xright;
    const float ysslope = (y + swidth) * sslope;
    const float yeslope = (y + ewidth) * eslope;
    int         len     = 0;
    do {
      const bool    flg1 = start180 != (x <= ysslope);
      const bool    flg2 = end180   != (x <= yeslope);
      const int32_t x2   = x * x;
      if (x2 >= compare_i && ((flg1 && flg2) || (reversed && (flg1 || flg2))) && x != xe &&
          x2 < compare_o) {
        ++len;
      }
      else {
        if (len) {
          hline(cx + x - len, cy + y, len, c);
          len = 0;
        }
        if (x2 >= compare_o) break;
        if (x < 0 && x2 < compare_i) { x = -x; }
      }
    } while (++x <= xe);
  } while (++y <= ye);
}

/*----- text -----------------------------------------------------------------------------------*/

/*  One code point from UTF-8; 0 at the end. */
static uint32_t utf8_next(const char *&s)
{
  const uint8_t c = (uint8_t)*s;
  if (!c) return 0;
  s++;
  if (c < 0x80) return c;
  int      more = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : 0;
  uint32_t cp   = c & (0x3F >> more);
  while (more-- && ((uint8_t)*s & 0xC0) == 0x80) cp = (cp << 6) | ((uint8_t)*s++ & 0x3F);
  return cp;
}

int32_t lvp_text_width(const lv_font_t *f, const char *s, int32_t *lead)
{
  int32_t left = 0, right = 0;
  if (lead) *lead = 0;
  if (!f || !s) return 0;
  bool first = true;
  for (uint32_t cp; (cp = utf8_next(s)) != 0;) {
    if (cp < 0x20) break;
    lv_font_glyph_dsc_t g;
    if (!lv_font_get_glyph_dsc(f, &g, cp, 0)) continue;
    const int32_t adv = (int32_t)g.adv_w;
    if (first && g.ofs_x < 0) {
      left = right = -g.ofs_x;
      if (lead) *lead = -g.ofs_x;
    }
    first = false;
    right = left + std::max<int32_t>(adv, (int32_t)g.box_w + g.ofs_x);
    left += adv;
  }
  return right;
}

int32_t LvPaint::textWidth(const char *s) const
{
  return lvp_text_width(font_, s);
}

int32_t LvPaint::fontHeight(void) const
{
  return font_ ? lv_font_get_line_height(font_) : 0;
}

int32_t LvPaint::drawString(const char *s, int32_t x, int32_t y)
{
  if (!px_ || !font_ || !s || !*s) return 0;
  int32_t       lead = 0;
  const int32_t w    = lvp_text_width(font_, s, &lead);
  const int32_t h    = lv_font_get_line_height(font_);

  /*  The datums (ui_style.h): 0/1/2 top, 4/5/6 middle, 8/9/10 bottom; left, centre, right. */
  if (datum_ & 4)      y -= h >> 1;
  else if (datum_ & 8) y -= h;
  if (datum_ & 1)      x -= w >> 1;
  else if (datum_ & 2) x -= w;

  /*  Outside what is being redrawn: no draw task. A line's height of margin all round, for
   *  glyphs that reach past the box. */
  if (!visible(x - h, y - h, w + 2 * h, 3 * h)) return w;

  if (bg_ != fg_) rect(x, y, w, h, bg_);

  lv_draw_label_dsc_t d;
  lv_draw_label_dsc_init(&d);
  d.text       = s;
  d.text_local = 1;                       /* LVGL keeps its own copy */
  d.font       = font_;
  d.color      = lv_color_make((uint8_t)((fg_ >> 8) & 0xF8), (uint8_t)((fg_ >> 3) & 0xFC),
                               (uint8_t)((fg_ << 3) & 0xF8));
  d.align      = LV_TEXT_ALIGN_LEFT;
  d.flag       = LV_TEXT_FLAG_EXPAND;
  lv_area_t a  = { x + lead, y, x + lead + w + h, y + h - 1 };
  lv_draw_label(layer_, &d, &a);
  return w;
}

/*----- pixels ------------------------------------------------------------------------------------*/
void LvPaint::pushImage(int32_t x, int32_t y, int32_t w, int32_t h, const uint16_t *data)
{
  if (!px_ || !data || w < 1 || h < 1) return;
  const int32_t x0 = std::max(x, cl_), x1 = std::min(x + w - 1, cr_);
  const int32_t y0 = std::max(y, ct_), y1 = std::min(y + h - 1, cb_);
  if (x1 < x0 || y1 < y0) return;
  if (cf_ == LV_COLOR_FORMAT_RGB565 && (x1 - x0 + 1) * (y1 - y0 + 1) >= ACCEL_MIN_PX &&
      accel_copy(data, w, x0 - x, y0 - y, (uint16_t *)px_, stride_ / 2, x0 - bx_, y0 - by_,
                 x1 - x0 + 1, y1 - y0 + 1)) return;
  for (int32_t yy = y0; yy <= y1; yy++) {
    const uint16_t *src = data + (size_t)(yy - y) * w + (x0 - x);
    uint8_t        *row = px_ + (size_t)(yy - by_) * stride_;
    if (cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED) {
      uint16_t *p = (uint16_t *)row + (x0 - bx_);
      for (int32_t xx = x0; xx <= x1; xx++) { const uint16_t c = *src++; *p++ = (uint16_t)((c >> 8) | (c << 8)); }
    }
    else if (cf_ == LV_COLOR_FORMAT_RGB565) {
      memcpy((uint16_t *)row + (x0 - bx_), src, (size_t)(x1 - x0 + 1) * 2);
    }
    else {
      for (int32_t xx = x0; xx <= x1; xx++) fill_pc(xx, yy, 1, 1, *src++);
    }
  }
}

void LvPaint::drawImage(const lv_image_dsc_t *d, int32_t x, int32_t y)
{
  if (!d || !visible(x, y, (int32_t)d->header.w, (int32_t)d->header.h)) return;
  drawImageRotated(d, x, y, 0, 0, 0.0f);
}

void LvPaint::drawImageRotated(const lv_image_dsc_t *d, int32_t x, int32_t y, int32_t px, int32_t py,
                               float deg)
{
  if (!px_ || !d) return;
  lv_draw_image_dsc_t dsc;
  lv_draw_image_dsc_init(&dsc);
  dsc.src = d;
  int32_t r = (int32_t)lroundf(deg * 10.0f) % 3600;
  if (r < 0) r += 3600;
  if (r) {
    dsc.rotation  = r;
    dsc.pivot.x   = px;
    dsc.pivot.y   = py;
    dsc.antialias = 1;
  }
  lv_area_t a = { x, y, x + (int32_t)d->header.w - 1, y + (int32_t)d->header.h - 1 };
  lv_draw_image(layer_, &dsc, &a);
}

void LvPaint::drawImageLight(const lv_image_dsc_t *d, int32_t cx, int32_t cy, int32_t w)
{
  if (!px_ || !d) return;
  const bool swap = (d->header.cf == LV_COLOR_FORMAT_RGB565_SWAPPED);
  if (!swap && d->header.cf != LV_COLOR_FORMAT_RGB565) return;
  const int32_t iw = (int32_t)d->header.w, ih = (int32_t)d->header.h;
  if (w <= 0 || w > iw) w = iw;
  const int32_t h  = (ih * w + iw / 2) / iw, x = cx - w / 2, y = cy - h / 2;
  const int32_t n  = (w == iw) ? 1 : 4;              /* n x n samples to a pixel */
  const int32_t x0 = std::max(x, cl_), x1 = std::min(x + w - 1, cr_);
  const int32_t y0 = std::max(y, ct_), y1 = std::min(y + h - 1, cb_);
  for (int32_t yy = y0; yy <= y1; yy++)
    for (int32_t xx = x0; xx <= x1; xx++) {
      int32_t r = 0, g = 0, b = 0;
      for (int32_t j = 0; j < n; j++) {
        const int32_t   v   = ((2 * ((yy - y) * n + j) + 1) * ih) / (2 * n * h);
        const uint16_t *row = (const uint16_t *)(d->data + (size_t)v * d->header.stride);
        for (int32_t i = 0; i < n; i++) {
          uint16_t p = row[((2 * ((xx - x) * n + i) + 1) * iw) / (2 * n * w)];
          if (swap) p = (uint16_t)((p >> 8) | (p << 8));
          r += p >> 11;
          g += (p >> 5) & 63;
          b += p & 31;
        }
      }
      const int32_t  m = n * n;
      const uint16_t o = get(xx, yy);
      r = std::max<int32_t>((r + m / 2) / m, o >> 11);
      g = std::max<int32_t>((g + m / 2) / m, (o >> 5) & 63);
      b = std::max<int32_t>((b + m / 2) / m, o & 31);
      fill_pc(xx, yy, 1, 1, (uint16_t)(r << 11 | g << 5 | b));
    }
}

void LvPaint::blit8(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *idx, const uint16_t *pal)
{
  if (!px_ || !idx || !pal || w < 1 || h < 1) return;
  const int32_t x0 = std::max(x, cl_), x1 = std::min(x + w - 1, cr_);
  const int32_t y0 = std::max(y, ct_), y1 = std::min(y + h - 1, cb_);
  if (x1 < x0) return;
  if (cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED || cf_ == LV_COLOR_FORMAT_RGB565) {
    /*  The palette in the buffer's byte order, then a lookup per pixel. */
    const bool swap = (cf_ == LV_COLOR_FORMAT_RGB565_SWAPPED);
    uint16_t   sw[256];
    for (int i = 0; i < 256; i++) sw[i] = swap ? (uint16_t)((pal[i] >> 8) | (pal[i] << 8)) : pal[i];
    for (int32_t yy = y0; yy <= y1; yy++) {
      const uint8_t *src = idx + (size_t)(yy - y) * w + (x0 - x);
      uint16_t      *p   = (uint16_t *)(px_ + (size_t)(yy - by_) * stride_) + (x0 - bx_);
      for (int32_t xx = x0; xx <= x1; xx++) *p++ = sw[*src++];
    }
    return;
  }
  for (int32_t yy = y0; yy <= y1; yy++) {
    const uint8_t *src = idx + (size_t)(yy - y) * w + (x0 - x);
    for (int32_t xx = x0; xx <= x1; xx++) fill_pc(xx, yy, 1, 1, pal[*src++]);
  }
}

/*----- QR codes -----------------------------------------------------------------------------------*/

/*  Large enough for version 10, the largest qr_modules() (gfx.cpp) hands out. */
#define LVP_QR_MAX_VERSION  10

void LvPaint::qrcode(const char *text, int32_t x, int32_t y, int32_t w, uint8_t version)
{
  /*  The encoder's two buffers, 408 bytes each, on LVGL's heap (PSRAM) rather than in
   *  static internal RAM, which this firmware runs short of. Kept once made. */
  const size_t    len = qrcodegen_BUFFER_LEN_FOR_VERSION(LVP_QR_MAX_VERSION);
  static uint8_t *qr  = NULL;
  if (!qr) qr = (uint8_t *)lv_malloc(2 * len);
  if (!px_ || !text || !qr) return;
  uint8_t *tmp = qr + len;
  if (version < 1) version = 1;

  for (; version <= LVP_QR_MAX_VERSION; ++version) {
    if (!qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_LOW, version, version,
                              qrcodegen_Mask_AUTO, false)) continue;
    const int32_t size      = qrcodegen_getSize(qr);
    const int32_t thickness = w / size;
    const int32_t line      = size * thickness;
    const int32_t offset    = (w - line) >> 1;

    rect(x, y, w, offset, 0xFFFF);
    int32_t dy = y + offset;
    if (thickness) {
      for (int32_t iy = 0; iy < size; iy++) {
        rect(x, dy, offset, thickness, 0xFFFF);
        int32_t dx = x + offset;
        for (int32_t ix = 0; ix < size; ix++) {
          rect(dx, dy, thickness, thickness, qrcodegen_getModule(qr, ix, iy) ? 0x0000 : 0xFFFF);
          dx += thickness;
        }
        rect(dx, dy, x + w - dx, thickness, 0xFFFF);
        dy += thickness;
      }
    }
    rect(x, dy, w, y + w - dy, 0xFFFF);
    return;
  }
}

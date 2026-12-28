/*======================================================================================
 *  icons — small vector glyphs drawn from the painter's shapes (lv_paint.h)
 *
 *  No files, no fonts, no PROGMEM bitmaps: every icon is a handful of lines, rects
 *  and circles laid out inside an s x s box whose top-left corner is (x, y). That
 *  means an icon can be drawn at any size, tinted any colour, and costs nothing in
 *  flash or in LittleFS.
 *
 *  They are templates over the target, so that the manual's PC programs can draw them
 *  with their stand-in for the painter (docs/manual_tools/screens/mock/).
 *
 *  Sizes from about 11 px up look right; below that the sub-features collapse. The
 *  pages use SF(11) and more.
 *
 *  Nothing here touches the background, so an icon can be drawn over a map or a
 *  filled bar. The one exception is icon_warning(), which takes a background colour
 *  because a filled triangle with a knocked-out exclamation mark reads far better in
 *  a warning bar than an outline would.
 *====================================================================================*/
#ifndef ICONS_H
#define ICONS_H

#include <math.h>
#include <stdint.h>

/*--------------------------------------------------------------------------------------
 *  Water
 *------------------------------------------------------------------------------------*/

/*  Teardrop: a disc with a triangle grown out of its top. Used for dew point. */
template <class T>
void icon_droplet(T *g, int x, int y, int s, uint16_t col)
{
  int r  = s * 32 / 100;  if (r < 2) r = 2;
  int cx = x + s / 2;
  int cy = y + s - r - 1;

  g->fillCircle(cx, cy, r, col);
  g->fillTriangle(cx, y, cx - r, cy, cx + r, cy, col);
}

/*  Cloud with three slanted streaks. The cloud is two discs and a bar, which is
 *  enough of a silhouette at this size. */
template <class T>
void icon_rain(T *g, int x, int y, int s, uint16_t col)
{
  int ch = s * 45 / 100;                 /* cloud band height */
  int r1 = ch / 2;      if (r1 < 2) r1 = 2;
  int r2 = ch * 35 / 100; if (r2 < 1) r2 = 1;
  int cy = y + r1 + 1;

  g->fillCircle(x + r1 + 1,          cy,     r1, col);
  g->fillCircle(x + s - r2 - 1,      cy + 1, r2, col);
  g->fillRect  (x + 1, cy, s - 2, r1, col);

  for (int i = 0; i < 3; i++) {
    int sx = x + 2 + i * (s - 4) / 3 + 1;
    g->drawLine(sx + 2, y + ch + 2, sx, y + s - 1, col);
  }
}

/*  Umbrella: a half-disc canopy on a stem with a hooked handle. Stands for
 *  probability of precipitation, which is a different thing from how much. */
template <class T>
void icon_umbrella(T *g, int x, int y, int s, uint16_t col)
{
  int cx = x + s / 2;
  int r  = s / 2 - 1;  if (r < 2) r = 2;
  int cy = y + r + 1;

  for (int dy = 0; dy <= r; dy++) {                 /* filled upper half only */
    int dx = (int)(sqrtf((float)(r * r - dy * dy)) + 0.5f);
    g->drawFastHLine(cx - dx, cy - dy, 2 * dx + 1, col);
  }
  g->drawFastVLine(cx, cy, s - r - 3, col);
  g->drawFastHLine(cx - 2, y + s - 2, 3, col);      /* the hook */
  g->drawPixel(cx - 3, y + s - 3, col);
}

/*--------------------------------------------------------------------------------------
 *  Instruments
 *------------------------------------------------------------------------------------*/

/*  Thermometer: hollow stem, filled bulb, part-filled column.
 *
 *  The bulb's *bottom* sits on the box's bottom edge, not its centre: otherwise the icon
 *  would paint below its own box. The bulb is also a little wider than the stem, which is
 *  what makes it read as a thermometer at 13 px. */
template <class T>
void icon_thermo(T *g, int x, int y, int s, uint16_t col)
{
  int w   = s * 30 / 100;  if (w < 3) w = 3;
  int br  = w / 2 + 1;     if (br < 2) br = 2;
  int cx  = x + s / 2;
  int bcy = y + s - 1 - br;                 /* bulb centre */
  int stem = bcy - y;      if (stem < 2) stem = 2;

  g->drawRoundRect(cx - w / 2, y, w, stem, w / 2, col);
  g->fillCircle(cx, bcy, br, col);
  g->fillRect(cx - 1, y + s / 3, 2, bcy - (y + s / 3), col);
}

/*  Barometer: dial with a needle pointing up-right, which is where a rising
 *  pressure would put it. The trend itself is drawn with icon_trend(). */
template <class T>
void icon_baro(T *g, int x, int y, int s, uint16_t col)
{
  int r  = s / 2 - 1;  if (r < 3) r = 3;
  int cx = x + s / 2;
  int cy = y + s / 2;

  g->drawCircle(cx, cy, r, col);
  g->drawLine(cx, cy, cx + (int)(r * 0.62f), cy - (int)(r * 0.62f), col);
  g->fillCircle(cx, cy, 1, col);
}

/*  Clock face with hands at about ten past ten. */
template <class T>
void icon_clock(T *g, int x, int y, int s, uint16_t col)
{
  int r  = s / 2 - 1;  if (r < 3) r = 3;
  int cx = x + s / 2;
  int cy = y + s / 2;

  g->drawCircle(cx, cy, r, col);
  g->drawFastVLine(cx, cy - r * 60 / 100, r * 60 / 100, col);
  g->drawFastHLine(cx, cy, r * 50 / 100, col);
}

/*--------------------------------------------------------------------------------------
 *  Sky
 *------------------------------------------------------------------------------------*/

/*  Sun: disc with eight rays. Used for the UV index. */
template <class T>
void icon_sun(T *g, int x, int y, int s, uint16_t col)
{
  int cx = x + s / 2;
  int cy = y + s / 2;
  int r  = s * 26 / 100;  if (r < 2) r = 2;
  int r0 = r + 2;
  int r1 = s / 2 - 1;     if (r1 <= r0) r1 = r0 + 1;

  g->fillCircle(cx, cy, r, col);
  for (int i = 0; i < 8; i++) {
    float a = i * (float)M_PI / 4.0f;
    g->drawLine(cx + (int)(r0 * cosf(a)), cy + (int)(r0 * sinf(a)),
                cx + (int)(r1 * cosf(a)), cy + (int)(r1 * sinf(a)), col);
  }
}

/*--------------------------------------------------------------------------------------
 *  Air and pollen
 *------------------------------------------------------------------------------------*/

/*  Haze: four stacked bars of unequal length and a couple of specks. Reads as
 *  particulates where a cloud would read as weather. */
template <class T>
void icon_haze(T *g, int x, int y, int s, uint16_t col)
{
  const int frac[4] = { 100, 70, 90, 55 };
  for (int i = 0; i < 4; i++) {
    int yy = y + 2 + i * (s - 4) / 3;
    int w  = s * frac[i] / 100;
    int ox = (i & 1) ? (s - w) : 0;
    g->drawFastHLine(x + ox, yy, w, col);
  }
  g->drawPixel(x + s / 3,     y + 1,     col);
  g->drawPixel(x + s * 2 / 3, y + s - 1, col);
}

/*  Flower: five petals round a centre. */
template <class T>
void icon_pollen(T *g, int x, int y, int s, uint16_t col)
{
  int cx = x + s / 2;
  int cy = y + s / 2;
  int pr = s * 20 / 100;  if (pr < 2) pr = 2;
  int d  = s / 2 - pr;

  for (int i = 0; i < 5; i++) {
    float a = -(float)M_PI / 2.0f + i * 2.0f * (float)M_PI / 5.0f;
    g->fillCircle(cx + (int)(d * cosf(a)), cy + (int)(d * sinf(a)), pr, col);
  }
  g->fillCircle(cx, cy, pr * 70 / 100, col);
}

/*--------------------------------------------------------------------------------------
 *  Indicators
 *------------------------------------------------------------------------------------*/

/*  Warning triangle. Filled in `col` with the bar and dot knocked out in `bg`,
 *  so it needs to know what it is sitting on. */
template <class T>
void icon_warning(T *g, int x, int y, int s, uint16_t col, uint16_t bg)
{
  g->fillTriangle(x + s / 2, y, x, y + s - 1, x + s - 1, y + s - 1, col);

  int bw = s * 14 / 100;  if (bw < 1) bw = 1;
  int bx = x + s / 2 - bw / 2;
  g->fillRect(bx, y + s * 32 / 100, bw, s * 34 / 100, bg);
  g->fillRect(bx, y + s * 74 / 100, bw, bw,           bg);
}

/*  Trend arrow: dir > 0 up, dir < 0 down, 0 a flat bar. */
template <class T>
void icon_trend(T *g, int x, int y, int s, uint16_t col, int dir)
{
  int cx = x + s / 2;

  if (dir == 0) {
    g->fillRect(x + 1, y + s / 2 - 1, s - 2, 2, col);
    g->fillTriangle(x + s - 1, y + s / 2, x + s - 1 - s / 3, y + s / 4,
                    x + s - 1 - s / 3, y + s * 3 / 4, col);
    return;
  }
  if (dir > 0) {
    g->fillTriangle(cx, y, x, y + s / 2, x + s - 1, y + s / 2, col);
    g->fillRect(cx - 1, y + s / 2, 2, s / 2, col);
  }
  else {
    g->fillTriangle(cx, y + s - 1, x, y + s / 2 - 1, x + s - 1, y + s / 2 - 1, col);
    g->fillRect(cx - 1, y, 2, s / 2, col);
  }
}

/*  Window with four panes, for the ventilation advice. */
template <class T>
void icon_window(T *g, int x, int y, int s, uint16_t col)
{
  g->drawRect(x, y, s, s, col);
  g->drawFastVLine(x + s / 2, y, s, col);
  g->drawFastHLine(x, y + s / 2, s, col);
}

/*  The same window with a frame and bars `t` pixels thick, for the start page,
 *  where it is a flag to be seen from across the room rather than a bullet. */
template <class T>
void icon_window_bold(T *g, int x, int y, int s, int t, uint16_t col)
{
  for (int k = 0; k < t; k++) g->drawRect(x + k, y + k, s - 2 * k, s - 2 * k, col);
  g->fillRect(x + s / 2 - t / 2, y, t, s, col);
  g->fillRect(x, y + s / 2 - t / 2, s, t, col);
}

/*  The plus-layout position indicator: `cols` cells across a row, one more above
 *  the first cell with `up` and one below it with `down`, and the one you are on
 *  filled in `col_on` against `col_off` for the rest.
 *
 *  `col_idx` is the place in the row; `row_idx` is -1 for the cell above, 0 for the
 *  row itself and +1 for the one below. Occupies cols*d x 3*d pixels, so d = 4
 *  gives the 20 x 12 badge the pages use with all of them switched on. */
template <class T>
void icon_pagemark(T *g, int x, int y, int d, int cols, bool up, bool down,
                   int col_idx, int row_idx, uint16_t col_on, uint16_t col_off)
{
  for (int c = 0; c < cols; c++) {
    bool on = (row_idx == 0 && c == col_idx);
    g->fillRect(x + c * d, y + d, d - 1, d - 1, on ? col_on : col_off);
  }
  if (up)   g->fillRect(x, y,         d - 1, d - 1, (row_idx < 0) ? col_on : col_off);
  if (down) g->fillRect(x, y + 2 * d, d - 1, d - 1, (row_idx > 0) ? col_on : col_off);
}

#endif /* ICONS_H */

/*======================================================================================
 *  draw — the drawing toolkit every page and popup uses
 *
 *  Everything here draws through LVGL's painter (lv_paint.h) in a draw event of a screen,
 *  never onto the panel: only panel.cpp knows the panel.
 *
 *  Implemented in gfx.cpp and, for QR codes, lv_ui.cpp. The PC programs that
 *  make the manual's figures have a stand-in for all of it (docs/manual_tools/screens/mock/).
 *====================================================================================*/
#ifndef DRAW_H
#define DRAW_H

#include <Arduino.h>
#include <time.h>
#include <math.h>

#include "panel_geom.h"
#include "layout.h"
#include "icons.h"
#include "main.h"
#include "lv_paint.h"
#include "ui_style.h"                 /* COL_*, DAT_*, rgb565(), page_row() */

/*----- the clock, as the pages show it --------------------------------------------------
 *  Refreshed by printLocalTime() on ui_task; nothing else may write them. */
extern struct tm timeinfo;
extern char      timeHour[3], timeMin[3], timeSec[3];
void   printLocalTime(void);
String strTime(time_t unixTime);                 /* "HH:MM", local */

/*----- images from LittleFS -------------------------------------------------------------
 *  LVGL's binary format (tools/bmp_to_lvgl.py), one set per resolution. The names are
 *  panel-independent and without the extension ("/weather/symb63"); asset_resolve_dir(),
 *  called once after the mount, decides whether this panel's set lives under PIX_DIR, and
 *  the image cache (lvp_img_cached(), lv_port.h) reads the file. */
bool asset_resolve_dir(void);    /* false: no image of LVGL's format at all (an old image) */

/*  The symbol for an OpenWeather condition id, centred on cx, cy; with `night`, the moon
 *  instead of the sun where the symbol has one. Nothing for an id without a symbol. */
void drawWeather(LvPaint &s, uint32_t id, int32_t cx, int32_t cy, bool night = false);

/*----- text ------------------------------------------------------------------------------*/

/*  A value with its unit, or "--" plus the unit while there is no value. */
String val_s(float v, int dp, const char *unit);

/*  Trims a string until it fits `w` pixels in the painter's current font. */
String fit_text(LvPaint &s, const String &in, int w);

/*  Up to `lines` lines of word-wrapped text, the last one trimmed with "..." if the
 *  text runs on. Returns the y below what it drew. */
int draw_wrapped(LvPaint &s, const char *txt, int x, int y, int w, int lines);

/*  The top at which an icon `size` px tall has to start so that its middle lines up
 *  with the middle of the digits of a reading drawn at `text_y` (DAT_TL). */
static inline int icon_on_text(int text_y, int size)
{
  return text_y + TXT_DIGIT_MID - (size - 1) / 2;
}

/*----- QR codes ----------------------------------------------------------------------------
 *  qr_modules() works out the module count of the smallest QR version the text fits at
 *  the lowest error-correction level - the capacity table in gfx.cpp is the QR
 *  standard's, byte mode, level L - and qr_draw() draws the code at exactly that size
 *  inside a white frame QR_QUIET modules wider all round: a phone camera will not find a
 *  code that runs straight into a black screen. */
#define QR_QUIET   3        /* modules of white around the code; the standard asks
                               for 4, phones are content with 2 */
int  qr_modules(const char *text);             /* 0 if it is too long               */
/*  `text` as a QR code of `px` pixels a module, centred in a white square of side `frame`
 *  whose top edge is at y and whose centre is at cx. */
void qr_draw(LvPaint &s, const char *text, int cx, int y, int frame, int px);

/*----- colours ---------------------------------------------------------------------------*/
uint16_t mix565(uint8_t r0, uint8_t g0, uint8_t b0, uint8_t r1, uint8_t g1, uint8_t b1, float t);
uint16_t rain_colour(float mmh);               /* the DWD's intensity bands, mm/h */

/*----- the furniture of the data pages ---------------------------------------------------*/

/*  The title bar: name on the left, the current view on the right, and in the corner where
 *  this page sits in the layout (main.h). */
void draw_page_header(LvPaint &s, uint8_t page, const char *title, const char *right);

/*  Instead of the data while there are none: what is awaited, and why it is not there. */
void draw_page_waiting(LvPaint &s, const char *what, const char *why);

/*----- a smooth trace through hourly values ------------------------------------------------
 *  soften_trace() averages each inner value with its neighbours, `passes` times; the
 *  ends and any value next to a gap are left alone.
 *
 *  draw_smooth_trace() draws a MONOTONE cubic (Fritsch-Carlson) through v[0..n-1]:
 *  unlike an ordinary spline it never overshoots, so a temperature curve cannot
 *  rise above the day's maximum nor a probability above 100 %. NAN breaks the trace.
 *  Column i is at x0 + i * xstep; yof maps a value to a fractional y; thick is 1 or
 *  2 pixels. */
void soften_trace(float *v, int n, int passes);

template <typename YOF>
static void draw_smooth_trace(LvPaint &s, const float *v, int n, int x0, float xstep,
                              YOF yof, int thick, uint16_t colour)
{
  float m[OW_HOURS];                         /* the slope at each value */
  if (n > OW_HOURS) n = OW_HOURS;

  int a = 0;
  while (a < n) {
    if (isnan(v[a])) { a++; continue; }
    int e = a;                               /* [a, e]: one unbroken run of values */
    while (e + 1 < n && !isnan(v[e + 1])) e++;

    if (e > a) {
      /*  Slopes: the mean of the two neighbouring steps, zero at a peak or trough,
       *  then cut back wherever they would carry the curve past its neighbours. */
      m[a] = v[a + 1] - v[a];
      m[e] = v[e] - v[e - 1];
      for (int i = a + 1; i < e; i++) {
        float d0 = v[i] - v[i - 1], d1 = v[i + 1] - v[i];
        m[i] = (d0 * d1 <= 0.0f) ? 0.0f : (d0 + d1) * 0.5f;
      }
      for (int i = a; i < e; i++) {
        float d = v[i + 1] - v[i];
        if (d == 0.0f) { m[i] = 0.0f; m[i + 1] = 0.0f; continue; }
        float p = m[i] / d, q = m[i + 1] / d;
        float r = p * p + q * q;
        if (r > 9.0f) {
          float k = 3.0f / sqrtf(r);
          m[i]     = k * p * d;
          m[i + 1] = k * q * d;
        }
      }

      /*  One point per pixel column, joined by short lines so a steep stretch has
       *  no gaps in it. */
      const int xa = x0 + (int)((float)a * xstep + 0.5f);
      const int xb = x0 + (int)((float)e * xstep + 0.5f);
      int       yp = 0;
      for (int x = xa; x <= xb; x++) {
        float f = (float)(x - x0) / xstep;
        int   i = (int)f;
        if (i < a)     i = a;
        if (i > e - 1) i = e - 1;
        float u = f - (float)i;
        if (u < 0.0f) u = 0.0f;
        if (u > 1.0f) u = 1.0f;
        float u2 = u * u, u3 = u2 * u;
        float val = (2.0f * u3 - 3.0f * u2 + 1.0f) * v[i]     + (u3 - 2.0f * u2 + u) * m[i]
                  + (3.0f * u2 - 2.0f * u3)        * v[i + 1] + (u3 - u2)            * m[i + 1];
        int y = (int)floorf(yof(val) + 0.5f);
        if (x > xa) {
          for (int k = 0; k < thick; k++) s.drawLine(x - 1, yp + k, x, y + k, colour);
        }
        yp = y;
      }
    }
    a = e + 1;
  }
}

#endif /* DRAW_H */

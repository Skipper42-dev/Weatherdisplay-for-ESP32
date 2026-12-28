/*======================================================================================
 *  gfx — the drawing toolkit of draw.h: the clock, the image directory, weather symbols,
 *  text, QR capacity, colours, the furniture of the data pages
 *
 *  ui_task only.
 *====================================================================================*/
#include <Arduino.h>
#include <LittleFS.h>
#include "draw.h"
#include "settings.h"
#include "logring.h"

struct tm timeinfo;
char      timeHour[3];
char      timeMin[3];
char      timeSec[3];

/*  Refreshes `timeinfo` without getLocalTime()'s default 5 s retry loop. */
void printLocalTime(void)
{
  if (!getLocalTime(&timeinfo, 10)) return;
  strftime(timeHour, sizeof(timeHour), "%H", &timeinfo);
  strftime(timeMin,  sizeof(timeMin),  "%M", &timeinfo);
  strftime(timeSec,  sizeof(timeSec),  "%S", &timeinfo);
}

String strTime(time_t unixTime)
{
  struct tm lt;
  char      b[8];
  localtime_r(&unixTime, &lt);
  snprintf(b, sizeof(b), "%02d:%02d", lt.tm_hour, lt.tm_min);
  return String(b);
}

/*--------------------------------------------------------------------------------------
 *  Images from LittleFS
 *
 *  The artwork is made per resolution (tools/make_weather_symbols.py, make_sun_icons.py,
 *  scale_assets.py) and converted to LVGL's binary format (tools/bmp_to_lvgl.py); the
 *  three sets sit side by side on one filesystem image: /pix800, /pix1024 (PIX_DIR in
 *  panel_geom.h) and, at the root, the one of the 480 x 320 panel. The image cache
 *  (lv_assets.cpp) adds the prefix.
 *------------------------------------------------------------------------------------*/

/*  PIX_DIR, or "" when the assets are at the root. Settled once by
 *  asset_resolve_dir(). */
static const char *pix_dir = "";

/*  The prefix settled below; the image paths are built on it (lv_port.cpp). */
const char *asset_dir(void)
{
  return pix_dir;
}

bool asset_resolve_dir(void)
{
  pix_dir = LittleFS.exists(PIX_DIR "/weather/symb01.bin") ? PIX_DIR : "";
  if (!pix_dir[0] && !LittleFS.exists("/weather/symb01.bin")) {
    /*  A filesystem image for firmware 3.3 or older: BMPs only. The firmware comes first
     *  in an update (the old one refuses an image without BMPs), the image next. */
    Log.println("assets: no images in LVGL's format on the filesystem - upload the "
                "filesystem image that belongs to this firmware (status page)");
    return false;
  }
  Log.printf("assets: %s%s\n",
             pix_dir[0] ? PIX_DIR : "/ (root, no " PIX_DIR " on the filesystem)",
             pix_dir[0] ? "" : " - correct for a single-panel image, but check it "
                               "matches this build's resolution");
  return true;
}

void drawWeather(LvPaint &s, uint32_t id, int32_t cx, int32_t cy, bool night)
{
  const char *f = NULL;                         /* the symbol number */
  switch (id) {
    case 200: case 210: case 221: case 230:
    case 231: case 232: f = "92"; break;    /* light or scattered thunderstorm */
    case 201: case 202: case 211:
    case 212: f = "93"; break;              /* thunderstorm        */
    case 300: f = "61"; break;              /* light drizzle, any rain below 2 mm (wx_drops_code()) */
    case 301: case 310:
    case 311: f = "63"; break;              /* drizzle             */
    case 302: case 312: f = "66"; break;    /* heavy drizzle       */
    case 321: f = "62"; break;              /* any shower below 2 mm */
    case 313: f = "65"; break;              /* shower drizzle      */
    case 314: f = "68"; break;              /* heavy shower with drizzle */
    case 500: f = "63"; break;              /* light rain          */
    case 501: f = "66"; break;              /* moderate rain       */
    case 502: case 503: case 504: f = "69"; break; /* heavy rain */
    case 511: f = "86"; break;              /* freezing rain       */
    case 520: f = "64"; break;              /* light shower rain   */
    case 521: f = "65"; break;              /* shower rain         */
    case 522: case 531: f = "68"; break;    /* heavy shower */
    case 600: f = "73"; break;              /* light snow          */
    case 601: f = "76"; break;              /* snow                */
    case 602: f = "79"; break;              /* heavy snow          */
    case 611: case 615:
    case 616: f = "86"; break;              /* rain & snow         */
    case 612: case 613: f = night ? "86" : "85"; break; /* sleet shower; 85 has no night version */
    case 620: case 621: f = "75"; break;    /* snow shower         */
    case 622: f = "78"; break;              /* heavy snow shower   */
    case 701: case 711: case 721: case 731:
    case 741: case 751: case 761:
    case 762: f = "42"; break;              /* fog                 */
    case 771: case 781: f = "05"; break;    /* squalls, tornado: no symbol for wind */
    case 800: f = "01"; break;              /* clear sky           */
    case 801: f = "02"; break;              /* few clouds          */
    case 802: f = "03"; break;              /* scattered clouds    */
    case 803: f = "04"; break;              /* broken clouds       */
    case 804: f = "05"; break;              /* overcast clouds     */
    default : break;
  }
  if (!f) return;

  /*  The symbols with the sun in them have a night version, the sun swapped for
   *  the moon: symbXXn. */
  static const char night_set[] = " 01 02 03 04 42 62 64 65 68 75 78 92 ";
  char key[5] = { ' ', f[0], f[1], ' ', 0 };
  char name[24];
  snprintf(name, sizeof(name), "/weather/symb%s%s", f, (night && strstr(night_set, key)) ? "n" : "");
  const lv_image_dsc_t *d = lvp_img_cached(name);
  if (d) s.drawImage(d, cx - (int32_t)d->header.w / 2, cy - (int32_t)d->header.h / 2);
  else if (id == 300) drawWeather(s, 500, cx, cy, night);   /* a filesystem of 3.9 or before: */
  else if (id == 321 || id == 520) drawWeather(s, 521, cx, cy, night);      /* no 61, 62, 64 */
}

/*--------------------------------------------------------------------------------------
 *  Text
 *------------------------------------------------------------------------------------*/

String val_s(float v, int dp, const char *unit)
{
  if (isnan(v)) return String("--") + unit;
  return String(v, dp) + unit;
}

String fit_text(LvPaint &s, const String &in, int w)
{
  if (s.textWidth(in) <= w) return in;
  String o = in;
  while (o.length() > 1 && s.textWidth(o + "...") > w) o.remove(o.length() - 1);
  return o + "...";
}

int draw_wrapped(LvPaint &s, const char *txt, int x, int y, int w, int lines)
{
  String rest(txt);
  for (int l = 0; l < lines && rest.length(); l++) {
    int cut = rest.length();
    while (cut > 0 && s.textWidth(rest.substring(0, cut)) > w) {
      int sp = rest.lastIndexOf(' ', cut - 1);
      if (sp <= 0) break;                    /* one word wider than the line */
      cut = sp;
    }
    String line = rest.substring(0, cut);
    if (l == lines - 1 && cut < (int)rest.length()) line = fit_text(s, rest, w);
    else if (s.textWidth(line) > w)                 line = fit_text(s, line, w);
    s.drawString(line, x, y);
    rest = rest.substring(cut);
    rest.trim();
    y += ST(1, 3);
  }
  return y;
}

/*--------------------------------------------------------------------------------------
 *  QR codes
 *------------------------------------------------------------------------------------*/

int qr_modules(const char *text)
{
  static const uint16_t cap[10] = { 17, 32, 53, 78, 106, 134, 154, 192, 230, 271 };
  size_t n = strlen(text);
  for (int v = 1; v <= 10; v++) {
    if (n <= cap[v - 1]) return 17 + 4 * v;
  }
  return 0;
}

/*--------------------------------------------------------------------------------------
 *  Colours
 *------------------------------------------------------------------------------------*/

uint16_t mix565(uint8_t r0, uint8_t g0, uint8_t b0, uint8_t r1, uint8_t g1, uint8_t b1, float t)
{
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  return rgb565((uint8_t)(r0 + (r1 - r0) * t), (uint8_t)(g0 + (g1 - g0) * t),
                        (uint8_t)(b0 + (b1 - b0) * t));
}

uint16_t rain_colour(float mmh)
{
  if (mmh < 0.5f) return 0x5D1F;      /* light blue */
  if (mmh < 2.5f) return 0x031F;      /* blue       */
  if (mmh < 7.5f) return COL_YELLOW;
  return COL_RED;
}

/*--------------------------------------------------------------------------------------
 *  The furniture of the data pages
 *------------------------------------------------------------------------------------*/

int page_row(uint8_t row[PAGE_ROW_MAX])
{
  static const uint8_t all[PAGE_ROW_MAX] = { PAGE_WEATHER, PAGE_RADAR, PAGE_HOURLY, PAGE_ELBE, PAGE_FLIGHTS };
  int n = 0;
  for (uint8_t p : all) if (page_on(p)) row[n++] = p;
  return n;
}

/*  Where this page sits in the layout (see main.h): the row with the weather page
 *  first, CLIMATE above and AIR below the weather page - as far as they are switched
 *  on. The weather page itself has no marker, and neither do the two maps. */
static void draw_page_indicator(LvPaint &s, uint8_t page)
{
  uint8_t   pages[PAGE_ROW_MAX];
  const int cols = page_row(pages);
  const int row  = (page == PAGE_CLIMATE) ? -1 : (page == PAGE_AIR) ? 1 : 0;
  int       col  = 0;

  while (row == 0 && col < cols && pages[col] != page) col++;
  if (col == cols) return;                   /* just switched off, and about to go */
  icon_pagemark(&s, SCREEN_W - SF(3) - cols * SF(4), SF(3), SF(4), cols, page_on(PAGE_CLIMATE), page_on(PAGE_AIR),
                col, row, COL_YELLOW, COL_DKGREY);
}

void draw_page_header(LvPaint &s, uint8_t page, const char *title, const char *right)
{
  s.fillRect(0, 0, SCREEN_W, SF(21), COL_BLACK);
  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.drawString(title, SF(4), 2);

  if (right && *right) {
    s.setTextDatum(DAT_TR);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(right, SCREEN_W - SF(28), 2);
    s.setTextDatum(DAT_TL);
  }
  draw_page_indicator(s, page);
  s.drawFastHLine(0, SF(21), SCREEN_W, COL_DKGREY);
}

void draw_page_waiting(LvPaint &s, const char *what, const char *why)
{
  s.setTextDatum(DAT_TC);
  s.setTextColor(COL_YELLOW, COL_BLACK);
  s.drawString(what, SCREEN_W / 2, PG_WAIT_Y);
  if (why && *why) {
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(fit_text(s, why, SCREEN_W - SF(20)), SCREEN_W / 2, PG_WAIT_SUB_Y);
  }
  s.setTextDatum(DAT_TL);
}

/*  The ends stay as they are - the first value is "now" and carries the white dot.
 *  Averaging lowers peaks and raises troughs, which is why the figures printed
 *  under a plot come from the values as they arrived, not from the trace. */
void soften_trace(float *v, int n, int passes)
{
  float w[OW_HOURS];
  if (n > OW_HOURS) n = OW_HOURS;
  for (int p = 0; p < passes; p++) {
    for (int i = 0; i < n; i++) {
      bool inner = i > 0 && i < n - 1 &&
                   !isnan(v[i - 1]) && !isnan(v[i]) && !isnan(v[i + 1]);
      w[i] = inner ? 0.25f * v[i - 1] + 0.5f * v[i] + 0.25f * v[i + 1] : v[i];
    }
    memcpy(v, w, (size_t)n * sizeof(float));
  }
}

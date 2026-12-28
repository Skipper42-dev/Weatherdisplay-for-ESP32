/*======================================================================================
 *  outlook_ui — umbrella and frost on the weather page, and the window with the next 24 hours
 *
 *  The rules are in outlook.cpp. One symbol for the rain (do I need an umbrella?) and one
 *  for the cold (what does the night bring?). The shape says what it is, the colour what to
 *  do about it: green nothing, yellow plan for it, amber watch out, red danger; blue just
 *  says how things are.
 *
 *  A tap on the outdoor readings opens the window with the same in words and a chart; the next
 *  tap, a minute or leaving the page closes it. ui_task only.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "outlook.h"
#include "outlook_icons.h"
#include "aurora.h"
#include "logring.h"

#define OUTLOOK_POPUP_MS    (60UL * 1000UL)     /* the clock is not updated underneath */
#define OUTLOOK_CHECK_MS    (20UL * 1000UL)
#define OUTLOOK_HOURS       24                  /* in the chart */

static_assert(OL_ICON_PX == SY(26), "tools/make_outlook_icons.py and the layout disagree");

static const uint16_t COL_RAIN = rgb565(70, 160, 255);
static const uint16_t COL_ICE  = rgb565(150, 215, 255);

volatile bool    outlook_open    = false;
static uint32_t  outlook_open_ms = 0;
static outlook_t ol_shown;                      /* as drawn last */

/*  The outlook for this minute. False, and nothing changed, if data_mux is busy. The
 *  evaluation is some 20 sun positions at most, so it runs under the mutex. */
static bool outlook_now(outlook_t *o)
{
  float min[OW_MINUTES];
  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  const int mn = ow_have ? ow_minutes_now(min) : 0;
  outlook_eval((uint32_t)time(nullptr), latitude, longitude, ow_hour, ow_have ? ow_hour_n : 0, min, mn, o);
  xSemaphoreGive(data_mux);
  return true;
}

/*----- the two symbols ------------------------------------------------------------------*/

static void put_icon(LvPaint &s, int icon, int x, int y, uint16_t col)
{
  const uint8_t *p = ol_icons[icon];
  const uint8_t  r = ((col >> 11) & 31) << 3, g = ((col >> 5) & 63) << 2, b = (col & 31) << 3;
  for (int j = 0; j < OL_ICON_PX; j++, p += (OL_ICON_PX + 1) / 2)
    for (int i = 0; i < OL_ICON_PX; i++) {
      const int a = (i & 1) ? p[i / 2] & 15 : p[i / 2] >> 4;
      if (a) s.drawPixel(x + i, y + j, a == 15 ? col : mix565(0, 0, 0, r, g, b, a / 15.0f));
    }
}

static uint16_t rain_col(const outlook_t &o)
{
  switch (o.rain) {
    case OL_RAIN_NONE:  return COL_GREEN;
    case OL_RAIN_LATER: return COL_YELLOW;
    case OL_RAIN_SOON:  return COL_AMBER;
    case OL_RAIN_NOW:   return COL_RAIN;
    case OL_RAIN_STORM: return COL_RED;
    default:            return COL_GREY;
  }
}

static uint16_t cold_col(const outlook_t &o)
{
  switch (o.cold) {
    case OL_COLD_FROST:    return COL_ICE;
    case OL_COLD_SCRAPE:   return COL_YELLOW;
    case OL_COLD_SLIPPERY: return COL_AMBER;
    case OL_COLD_ICE:      return COL_RED;
    default:               return COL_GREY;
  }
}

static void rain_icon(LvPaint &s, const outlook_t &o, int x, int y)
{
  static const uint8_t icon[] = { 0, OLI_NO_UMBRELLA, OLI_CLOSED, OLI_OPEN, OLI_RAIN, OLI_STORM };
  if (o.rain != OL_RAIN_UNKNOWN) put_icon(s, icon[o.rain], x, y, rain_col(o));
}

static void cold_icon(LvPaint &s, const outlook_t &o, int x, int y)
{
  if (o.cold == OL_COLD_NONE) return;
  if (o.cold == OL_COLD_FROST) { put_icon(s, OLI_FROST, x, y, cold_col(o)); return; }
  const bool car = o.cold == OL_COLD_SCRAPE;
  put_icon(s, car ? OLI_CAR     : OLI_SIGN,     x, y, cold_col(o));
  put_icon(s, car ? OLI_CAR_ICE : OLI_SIGN_ICE, x, y, COL_WHITE);
}

static void hhmm(uint32_t t, char *b, size_t n)
{
  struct tm lt;
  time_t    tt = (time_t)t;
  localtime_r(&tt, &lt);
  snprintf(b, n, "%02d:%02d", lt.tm_hour, lt.tm_min);
}

static int whole(float t) { return (int)lroundf(t); }

static const char *rain_label(const outlook_t &o);

/*  For the weather page: what falls and from or until when, then the frost, from x on in
 *  `w` pixels around the line cy; nothing on a dry day without frost. Without room for both
 *  the rain keeps its time only. */
void outlook_draw_line(LvPaint &s, int x, int cy, int w)
{
  outlook_now(&ol_shown);
  const outlook_t &o  = ol_shown;
  const int        ty = cy - TXT_DIGIT_MID, gap = SF(5);
  char             fig[12] = "", hm[8], t[48];

  s.setTextDatum(DAT_TL);
  int cold_w = 0;
  if (o.cold != OL_COLD_NONE) {
    snprintf(fig, sizeof(fig), "%d°", whole(o.t_min));
    cold_w = OL_ICON_PX + gap + s.textWidth(fig);
  }
  if (o.rain > OL_RAIN_NONE) {
    const int room = w - OL_ICON_PX - gap - (cold_w ? cold_w + 2 * gap : 0);
    strlcpy(t, rain_label(o), sizeof(t));
    if (o.rain_t) {
      hhmm(o.rain_t, hm, sizeof(hm));
      snprintf(t, sizeof(t), o.here ? L("%s bis %s", "%s until %s") : L("%s ab %s", "%s from %s"), rain_label(o), hm);
      if (s.textWidth(t) > room) snprintf(t, sizeof(t), o.here ? L("bis %s", "until %s") : L("ab %s", "from %s"), hm);
      if (s.textWidth(t) > room) strlcpy(t, hm, sizeof(t));
    }
    rain_icon(s, o, x, cy - OL_ICON_PX / 2);
    s.setTextColor(rain_col(o));
    s.drawString(t, x + OL_ICON_PX + gap, ty);
    x += OL_ICON_PX + gap + s.textWidth(t) + 2 * gap;
  }
  if (cold_w) {
    cold_icon(s, o, x, cy - OL_ICON_PX / 2);
    s.setTextColor(cold_col(o));
    s.drawString(fig, x + OL_ICON_PX + gap, ty);
  }
}

/*----- the window ---------------------------------------------------------------------------*/

bool outlook_ready(void) { return ol_shown.rain != OL_RAIN_UNKNOWN; }

void outlook_show(void)
{
  outlook_open    = true;
  outlook_open_ms = millis();
}

/*  "17:00", "morgen 04:00", "Montag 16:00". */
static const char *day_time(uint32_t t, char *b, size_t n)
{
  char      hm[8];
  struct tm a, d;
  time_t    now = time(nullptr), tt = (time_t)t;
  localtime_r(&now, &a);
  localtime_r(&tt, &d);
  hhmm(t, hm, sizeof(hm));
  const int days = (d.tm_wday - a.tm_wday + 7) % 7;
  if (days == 0)      strlcpy(b, hm, n);
  else if (days == 1) snprintf(b, n, "%s %s", L("morgen", "tomorrow"), hm);
  else                snprintf(b, n, "%s %s", weekday_name((uint32_t)d.tm_wday), hm);
  return b;
}

/*  The rain row: what is coming, and when. */
static const char *rain_label(const outlook_t &o)
{
  if (o.rain == OL_RAIN_STORM) return L("Gewitter", "Storm");
  if (o.fall == OL_FALL_SLEET) return L("Schneeregen", "Sleet");
  return o.fall == OL_FALL_SNOW ? L("Schnee", "Snow") : L("Regen", "Rain");
}

static void rain_words(const outlook_t &o, char *b, size_t n)
{
  char t[32];
  day_time(o.rain_t, t, sizeof(t));
  switch (o.rain) {
    case OL_RAIN_UNKNOWN:
      strlcpy(b, L("keine Vorhersage", "no forecast"), n);
      break;
    case OL_RAIN_NONE:
      if (o.rain_t) snprintf(b, n, L("trocken bis %s", "dry until %s"), t);
      else          strlcpy(b, L("nicht in Sicht", "none in sight"), n);
      break;
    case OL_RAIN_SOON:
      snprintf(b, n, L("gleich, ab %s", "soon, from %s"), t);
      break;
    default:                                   /* later, now, or a thunderstorm */
      if (!o.here)       snprintf(b, n, L("ab %s", "from %s"), t);
      else if (o.rain_t) snprintf(b, n, L("jetzt, bis %s", "now, until %s"), t);
      else               strlcpy(b, L("jetzt, länger als 12 Stunden", "now, for more than 12 hours"), n);
      break;
  }
}

/*  The night's row; by day it is about the roads, if they are slippery. */
static const char *cold_label(const outlook_t &o)
{
  return !o.night && o.cold != OL_COLD_NONE ? L("Straße", "Roads") : L("Nacht", "Night");
}

static void cold_words(const outlook_t &o, char *b, size_t n)
{
  char low[8], t[32];
  if (isnan(o.t_min)) { strlcpy(b, L("keine Vorhersage", "no forecast"), n); return; }
  hhmm(o.t_min_t, low, sizeof(low));
  day_time(o.cold_t, t, sizeof(t));
  const int lo = whole(o.t_min);
  switch (o.cold) {
    case OL_COLD_FROST:
      snprintf(b, n, L("Frost bis %d° um %s, Scheiben wohl frei", "frost, %d° at %s, windscreens likely clear"), lo, low);
      break;
    case OL_COLD_SCRAPE:
      snprintf(b, n, L("Scheiben kratzen, bis %d° um %s", "scrape the windscreen, %d° at %s"), lo, low);
      break;
    case OL_COLD_SLIPPERY:
      snprintf(b, n, L("Glätte möglich ab %s", "slippery roads possible from %s"), t);
      break;
    case OL_COLD_ICE:
      snprintf(b, n, L("gefrierender Regen ab %s", "freezing rain from %s"), t);
      break;
    default:
      if (o.night) snprintf(b, n, L("ohne Frost, tiefster Wert %d° um %s", "no frost, lowest %d° at %s"), lo, low);
      else         snprintf(b, n, L("Vorschau ab %d:00", "outlook from %d:00 on"), OL_NIGHT_FROM);
      break;
  }
}

/*  What lies behind it, or what to do: the more serious of the two first. */
static const char *advice(const outlook_t &o)
{
  if (o.cold == OL_COLD_ICE)
    return L("Gefrierender Regen macht Wege und Straßen schlagartig spiegelglatt.",
             "Freezing rain turns paths and roads into sheer ice within minutes.");
  if (o.rain == OL_RAIN_STORM)
    return L("Bei Blitz und Donner ins Haus, Fenster und Markise schließen.",
             "Go inside when you hear thunder; close windows and awning.");
  if (o.cold == OL_COLD_SLIPPERY)
    return L("Regen oder Schnee um 0 °C, oder eine nasse Straße gefriert: mehr Zeit einplanen.",
             "Rain or snow around 0 °C, or a wet road freezing: allow more time.");
  if (o.cold == OL_COLD_SCRAPE)
    return L("Unter klarem, ruhigem Himmel werden Scheiben bis zu 5 °C kälter als die Luft und bereifen.",
             "Under a clear, calm sky panes get up to 5 °C colder than the air and frost over.");
  if (o.cold == OL_COLD_FROST)
    return L("Für Reif ist es zu trüb, zu windig oder zu trocken. Pflanzen und Wasserhahn schützen.",
             "Too cloudy, windy or dry for hoar frost. Protect plants and the outdoor tap.");
  return L("Nass zählt ab 0,2 mm in der Stunde und 30 % Wahrscheinlichkeit.",
           "An hour counts as wet from 0.2 mm and a probability of 30 %.");
}

/*  The next 24 hours: the nights shaded, the temperature as a line - pale blue below
 *  0 degrees - and the rain as bars; under it a strip, green for dry and blue for wet.
 *  Returns the rain of those hours in mm, NAN without a forecast. */
static float draw_chart(LvPaint &s, int x0, int x1, int y0, int y1)
{
  struct { uint32_t dt; float t, mm; bool wet; } h[OUTLOOK_HOURS];
  const uint32_t now = (uint32_t)time(nullptr);
  int n = 0;
  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(500)) != pdTRUE) return NAN;
  for (int i = 0; i < (ow_have ? ow_hour_n : 0) && n < OUTLOOK_HOURS; i++) {
    if (ow_hour[i].dt + 3600 <= now || isnan(ow_hour[i].temp)) continue;
    h[n].dt = ow_hour[i].dt;
    h[n].t  = ow_hour[i].temp;
    h[n].mm = ow_hour[i].precip;
    h[n++].wet = outlook_wet(ow_hour[i]);
  }
  xSemaphoreGive(data_mux);
  if (n < 2) return NAN;

  int   lo = 0, hi = 0, wettest = 0;
  float sum = h[0].mm;
  for (int i = 1; i < n; i++) {
    if (h[i].t < h[lo].t) lo = i;
    if (h[i].t > h[hi].t) hi = i;
    if (h[i].mm > h[wettest].mm) wettest = i;
    sum += h[i].mm;
  }
  /*  A line of text has to fit above the highest and below the lowest point. */
  const int   top = y0 + PANEL_FONT_SMALL_H + SF(2), bot = y1 - PANEL_FONT_SMALL_H - SF(2);
  const float t0 = h[lo].t, span = h[hi].t - t0 < 4.0f ? 4.0f : h[hi].t - t0;
  const float bw = (float)(x1 - x0) / n;
  auto xl = [&](int i)   { return x0 + (int)(i * bw + 0.5f); };
  auto xm = [&](int i)   { return x0 + (int)((i + 0.5f) * bw); };
  auto yt = [&](float t) { return bot - (int)((t - t0) / span * (bot - top) + 0.5f); };

  for (int i = 0; i < n; i++)
    if (sun_elevation_deg(h[i].dt + 1800, latitude, longitude) < -0.8f)
      s.fillRect(xl(i), y0, xl(i + 1) - xl(i), y1 - y0, rgb565(10, 18, 40));

  const float full = h[wettest].mm > 2.0f ? h[wettest].mm : 2.0f;      /* mm, half the height */
  for (int i = 0; i < n; i++) {
    const int bh = (int)(h[i].mm / full * (y1 - y0) / 2 + 0.5f);
    if (bh > 0) s.fillRect(xl(i) + 1, y1 - bh, xl(i + 1) - xl(i) - 2, bh, rgb565(40, 110, 210));
  }

  const int zero = yt(0);
  if (zero > y0 && zero < y1) {
    for (int x = x0; x < x1; x += 6) s.drawFastHLine(x, zero, 3, COL_ICE);
    s.setTextDatum(DAT_MR);
    s.setTextColor(COL_ICE, COL_BLACK);
    s.drawString("0°", x0 - SF(4), zero);
  }
  for (int i = 0; i + 1 < n; i++) {
    const uint16_t c = h[i].t <= 0 && h[i + 1].t <= 0 ? COL_ICE : COL_YELLOW;
    for (int d = 0; d < 2; d++) s.drawLine(xm(i), yt(h[i].t) + d, xm(i + 1), yt(h[i + 1].t) + d, c);
  }
  auto label = [&](const char *b, int i, int y, uint16_t c) {
    const int half = s.textWidth(b) / 2 + 1;
    int       cx   = xm(i);
    if (cx < x0 + half) cx = x0 + half;
    if (cx > x1 - half) cx = x1 - half;
    s.setTextDatum(DAT_TC);
    s.setTextColor(c);                         /* over the shading: no background */
    s.drawString(b, cx, y);
  };
  char b[16];
  snprintf(b, sizeof(b), "%d°", whole(h[hi].t));
  label(b, hi, yt(h[hi].t) - PANEL_FONT_SMALL_H, h[hi].t <= 0 ? COL_ICE : COL_YELLOW);
  snprintf(b, sizeof(b), "%d°", whole(h[lo].t));
  label(b, lo, yt(h[lo].t) + SF(2), h[lo].t <= 0 ? COL_ICE : COL_YELLOW);

  s.drawFastHLine(x0, y1, x1 - x0, COL_GREY);
  for (int i = 0; i < n; i++)
    s.fillRect(xl(i), y1 + SF(3), xl(i + 1) - xl(i) - 1, SF(4), h[i].wet ? COL_RAIN : rgb565(0, 180, 0));

  s.setTextDatum(DAT_TC);
  s.setTextColor(COL_GREY, COL_BLACK);
  for (int i = 0; i < n; i += 3) {
    struct tm lt;
    time_t    tt = (time_t)h[i].dt;
    localtime_r(&tt, &lt);
    snprintf(b, sizeof(b), "%02d", lt.tm_hour);
    s.drawString(b, xl(i), y1 + SF(9));
  }
  s.setTextDatum(DAT_TL);
  return sum;
}

void draw_outlook_detail(LvPaint &s)
{
  outlook_now(&ol_shown);
  const outlook_t &o = ol_shown;
  const int x = SX(16), w = SCREEN_W - 2 * SX(16);
  const int y = SF(24), h = SCREEN_H - SF(24) - SF(12);
  /*  The frame in the colour of the more serious of the two. */
  static const uint8_t rain_sev[] = { 0, 0, 1, 2, 1, 3 }, cold_sev[] = { 0, 0, 1, 2, 3 };
  const uint16_t lc = cold_sev[o.cold] > rain_sev[o.rain] ? cold_col(o) : rain_col(o);
  char b[96];

  s.fillRect(x, y, w, h, COL_BLACK);
  s.drawRoundRect(x, y, w, h, SF(6), lc);
  s.drawRoundRect(x + 1, y + 1, w - 2, h - 2, SF(6), lc);

  /*  Two rows, each its symbol and the words for it. */
  int yy = y + SF(8);
  const int tx = x + SF(12) + OL_ICON_PX + SF(12);
  for (int row = 0; row < 2; row++) {
    if (row) cold_icon(s, o, x + SF(12), yy);
    else     rain_icon(s, o, x + SF(12), yy);
    if (row) cold_words(o, b, sizeof(b));
    else     rain_words(o, b, sizeof(b));
    const int ty = icon_on_text(yy, OL_ICON_PX) - yy;          /* the words at the symbol's middle */
    int       lw = s.textWidth(L("Gewitter", "Roads"));        /* one column, wider only for a wider word */
    if (s.textWidth(rain_label(o)) > lw) lw = s.textWidth(rain_label(o));
    const char *label = row ? cold_label(o) : rain_label(o);
    int         vx    = tx + lw + SF(12);
    if (vx + s.textWidth(b) > x + w - SF(10)) vx = tx + s.textWidth(label) + SF(12);   /* too long: next to its own word */
    s.setTextDatum(DAT_TL);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(label, tx, yy - ty);
    s.setTextColor(row ? (o.cold == OL_COLD_NONE ? COL_WHITE : cold_col(o)) : rain_col(o), COL_BLACK);
    s.drawString(fit_text(s, String(b), x + w - SF(10) - vx), vx, yy - ty);
    yy += OL_ICON_PX + SF(5);
  }
  s.setTextColor(COL_GREY, COL_BLACK);
  yy = draw_wrapped(s, advice(o), x + SF(12), yy + SF(1), w - SF(24), 2);

  const int fy = y + h - SF(8) - PANEL_FONT_SMALL_H;
  const float mm = draw_chart(s, x + SF(30), x + w - SF(14), yy + SF(3), fy - SF(14) - PANEL_FONT_SMALL_H);

  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_GREY, COL_BLACK);
  if (isnan(mm)) strlcpy(b, "OpenWeather", sizeof(b));
  else           snprintf(b, sizeof(b), "OpenWeather: %.1f mm in 24 h", mm);
  s.drawString(b, x + SF(12), fy);
  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.drawString(L("tippen: schließen", "tap: close"), x + w - SF(12), fy);
  s.setTextDatum(DAT_TL);
}

/*  Closes the window, and has the page drawn again when the minute brings something new:
 *  the page itself follows only new data. */
void outlook_tick(void)
{
  static uint32_t checked = 0;
  static uint8_t  rain = 0xFF, cold = 0xFF, fall = 0xFF;
  const uint32_t  ms = millis();

  if (outlook_open && (page_request != PAGE_WEATHER || (uint32_t)(ms - outlook_open_ms) > OUTLOOK_POPUP_MS)) {
    outlook_open = false;
    page_stale[PAGE_WEATHER] = true;
  }
  if (checked && (uint32_t)(ms - checked) < OUTLOOK_CHECK_MS) return;
  checked = ms ? ms : 1;

  outlook_t o;
  if (!outlook_now(&o)) return;
  if (o.rain != ol_shown.rain || o.rain_t != ol_shown.rain_t || o.fall != ol_shown.fall || o.cold != ol_shown.cold ||
      (o.cold != OL_COLD_NONE && whole(o.t_min) != whole(ol_shown.t_min)))
    page_stale[PAGE_WEATHER] = true;

  if (!ow_have || (o.rain == rain && o.cold == cold && o.fall == fall)) return;
  rain = o.rain;
  cold = o.cold;
  fall = o.fall;
  static const char *const rn[] = { "unknown", "none", "later", "soon", "now", "thunderstorm" };
  static const char *const cn[] = { "nothing", "frost", "windscreens", "slippery", "freezing rain" };
  char a[8] = "-", c[8] = "-", l[8] = "-";
  if (o.rain_t)         hhmm(o.rain_t, a, sizeof(a));
  if (o.cold_t)         hhmm(o.cold_t, c, sizeof(c));
  if (!isnan(o.t_min))  hhmm(o.t_min_t, l, sizeof(l));
  Log.printf("outlook: rain %s (code %u), next change %s; %s %s, slippery from %s, lowest %.1f at %s\n",
             rn[o.rain], (unsigned)o.code, a, o.night ? "night" : "day", cn[o.cold], c, o.t_min, l);
}

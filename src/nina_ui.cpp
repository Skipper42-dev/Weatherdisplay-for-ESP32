/*======================================================================================
 *  nina_ui — the official warnings on the weather page: the red band and its window
 *
 *  The band takes the place of the address at the top of the page. It shows the most
 *  severe warning that has not been closed yet and how many more there are. A tap on it
 *  opens the window with the whole text; swiping up and down turns its pages. The next
 *  tap closes the window and the warning with it: the band goes, or shows the next one.
 *
 *  What also removes the band is the end of the warning itself (nina.h); an open window
 *  goes with it. A window nobody has touched for NINA_POPUP_MS closes as well, as does one
 *  whose page is left, but then the band stays: nobody has said that they have read it.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "nina.h"
#include "test_build.h"
#include "esp_heap_caps.h"

#define NINA_POPUP_MS   (5UL * 60UL * 1000UL)
#define LINES_MAX       400
#define PAGES_MAX       40

#define NINA_RED        rgb565(206, 0, 0)

volatile bool nina_open = false;

/*  One line of the window: where it is in its text, and how it is drawn. */
enum : uint8_t { LN_TITLE, LN_META, LN_PLACE, LN_TEXT, LN_HEAD };
typedef struct { const char *at; uint16_t len; uint8_t kind; } line_t;

typedef struct {
  nina_warn_t w;                             /* a copy: the list can change any time    */
  char        when[100], place[200], where[80];
  line_t      line[LINES_MAX];
  uint16_t    start[PAGES_MAX + 1];
} show_t;

static show_t   *sh      = nullptr;          /* PSRAM, from the first window on         */
static int       lines   = 0, pages = 0, page = 0;
static bool      laid    = false;            /* the lines have been worked out          */
static uint32_t  open_ms = 0, seen_gen = 0;

#ifdef LVGL_TEST
/*  A made-up warning for the test build (nina_test(), test_build.h), for the band and the
 *  window alone: nina.cpp's list never sees it, so neither do MQTT, night mode and the
 *  acknowledgements in NVS. GET /api/lvtest?nina=band|window|off. */
static bool test_band = false, test_window = false;

static void test_item(nina_item_t *it)
{
  const uint32_t now = (uint32_t)time(NULL);
  memset(it, 0, sizeof(*it));
  strlcpy(it->id, "test.lvgl", sizeof(it->id));
  it->key     = 1;
  it->sev     = NINA_SEVERE;
  it->sent    = now - 600;
  it->expires = now + 3600;
  strlcpy(it->source, "MOWAS", sizeof(it->source));
  strlcpy(it->title, "Testwarnung: Ausfall der Wasserversorgung im Stadtgebiet, "
                     "Trinkwasser bitte abkochen", sizeof(it->title));
}
#endif

/*----- the band ------------------------------------------------------------------------*/

static bool band_item(nina_item_t *it, int *more)
{
#ifdef LVGL_TEST
  if (test_band) { test_item(it); *more = 1; return true; }
#endif
  return nina_top(it, more);
}

bool nina_band_shown(void)
{
  nina_item_t it;
  int         more;
  return band_item(&it, &more);
}

bool nina_draw_band(LvPaint &s)
{
  nina_item_t it;
  int         more;
  if (!band_item(&it, &more)) return false;

  const int h = NINA_BAND_H, ic = SF(14), ty = (h - PANEL_FONT_SMALL_H) / 2;
  int x = SF(6), r = SCREEN_W - SF(6);
  s.fillRect(0, 0, SCREEN_W, h, NINA_RED);
  icon_warning(&s, x, (h - ic) / 2, ic, COL_WHITE, NINA_RED);
  x += ic + SF(6);
  s.setTextColor(COL_WHITE, NINA_RED);
  if (more) {
    char b[8];
    snprintf(b, sizeof(b), "+%d", more);
    s.setTextDatum(DAT_TR);
    s.drawString(b, r, ty);
    r -= s.textWidth(b) + SF(8);
  }
  s.setTextDatum(DAT_TL);
  s.drawString(fit_text(s, it.title, r - x), x, ty);
  return true;
}

/*----- the window ----------------------------------------------------------------------*/

static void add_line(const char *at, size_t len, uint8_t kind)
{
  if (lines < LINES_MAX) sh->line[lines++] = { at, (uint16_t)len, kind };
}

/*  Breaks `t` into lines of at most `w` pixels, at spaces and where the text has its own
 *  line breaks. */
static void wrap(LvPaint &s, const char *t, int w, uint8_t kind)
{
  const int sp = s.textWidth(" ");
  char      one[80];                         /* a word of it                           */

  while (*t) {
    const char *a = t, *end = t;             /* the line so far: a .. end               */
    int         used = 0;
    while (*t && *t != '\n') {
      const char *b = t;
      while (*b && *b != ' ' && *b != '\n' && (size_t)(b - t) < sizeof(one) - 5) b++;
      while ((*b & 0xC0) == 0x80) b++;       /* a very long word: whole characters      */
      memcpy(one, t, b - t);
      one[b - t] = '\0';
      int ww = s.textWidth(one);
      if (used && used + sp + ww > w) break;
      while (!used && ww > w && b > t + 1) { /* a web address wider than the window     */
        do b--; while ((*b & 0xC0) == 0x80);
        one[b - t] = '\0';
        ww = s.textWidth(one);
      }
      used += (used ? sp : 0) + ww;
      end = t = b;
      if (*t == ' ') t++;
      else if (*t && *t != '\n') break;      /* the rest of that word on the next line  */
    }
    add_line(a, end - a, kind);
    if (*t == '\n') t++;
  }
}

static void stamp(uint32_t t, char *o, size_t n)
{
  struct tm lt;
  time_t    tt = (time_t)t;
  localtime_r(&tt, &lt);
  char day[4];
  strlcpy(day, weekday_name((uint32_t)lt.tm_wday), 3);       /* "Fr"                    */
  snprintf(o, n, L("%s %d.%d. %02d:%02d", "%s %d/%d %02d:%02d"), day, lt.tm_mday, lt.tm_mon + 1, lt.tm_hour, lt.tm_min);
}

static void lay_out(LvPaint &s, int w, int rows)
{
  const nina_warn_t &n = sh->w;
  char a[40], b[40];

  lines = 0;
  wrap(s, n.it.title, w, LN_TITLE);
  if (n.sender[0]) wrap(s, n.sender, w, LN_META);
  sh->when[0] = '\0';
  if (n.it.sent) {
    stamp(n.it.sent, a, sizeof(a));
    if (n.it.expires) {
      stamp(n.it.expires, b, sizeof(b));
      snprintf(sh->when, sizeof(sh->when), L("%s, gültig bis %s", "%s, valid until %s"), a, b);
    }
    else strlcpy(sh->when, a, sizeof(sh->when));
    wrap(s, sh->when, w, LN_META);
  }
  if (n.area[0]) {
    snprintf(sh->place, sizeof(sh->place), "%s: %s", L("Gebiet", "Area"), n.area);
    wrap(s, sh->place, w, LN_META);
  }
  if (isnan(n.dist_km))
    strlcpy(sh->where, L("Für den Landkreis, ohne genaues Gebiet", "For the county, no exact area given"), sizeof(sh->where));
  else if (n.dist_km < 0.05f)
    strlcpy(sh->where, L("Das Display steht im Warngebiet", "The display is in the warned area"), sizeof(sh->where));
  else {
    snprintf(sh->where, sizeof(sh->where), L("Das Warngebiet ist %.1f km entfernt", "The warned area is %.1f km away"), (double)n.dist_km);
    if (cfg.lang == LANG_DE) { char *p = strchr(sh->where, '.'); if (p) *p = ','; }
  }
  wrap(s, sh->where, w, LN_PLACE);
  add_line("", 0, LN_TEXT);
  if (!n.detail) wrap(s, L("Der Text der Warnung wird noch geladen.", "The text of the warning is still being loaded."), w, LN_TEXT);
  wrap(s, n.text, w, LN_TEXT);
  if (n.advice[0]) {
    add_line("", 0, LN_TEXT);
    wrap(s, L("Was zu tun ist", "What to do"), w, LN_HEAD);
    wrap(s, n.advice, w, LN_TEXT);
  }

  /*  Pages: none begins with an empty line or ends with a heading. */
  pages = 0;
  for (int i = 0; i < lines && pages < PAGES_MAX; ) {
    sh->start[pages++] = (uint16_t)i;
    int e = i + rows;
    if (e < lines) while (e > i + 1 && sh->line[e - 1].kind == LN_HEAD) e--;
    while (e < lines && !sh->line[e].len) e++;
    i = e;
  }
  sh->start[pages] = (uint16_t)lines;
  if (page >= pages) page = pages - 1;
  laid = true;
}

void draw_nina_detail(LvPaint &s)
{
  const int x = SX(4), y = SX(4), w = SCREEN_W - 2 * x, h = SCREEN_H - 2 * y;
  const int hh = ST(1, 8), fh = ST(1, 6), pitch = ST(1, 1), pad = SF(10);
  const int rows = (h - hh - fh - SF(6)) / pitch;
  char b[80];

  if (!laid) lay_out(s, w - 2 * pad, rows);

  s.fillScreen(COL_BLACK);
  s.fillRoundRect(x, y, w, hh + SF(6), SF(6), NINA_RED);
  s.fillRect(x, y + hh, w, SF(6), COL_BLACK);
  s.drawRoundRect(x, y, w, h, SF(6), NINA_RED);
  s.drawRoundRect(x + 1, y + 1, w - 2, h - 2, SF(6), NINA_RED);

  const int ic = SF(16), ty = y + (hh - PANEL_FONT_SMALL_H) / 2;
  icon_warning(&s, x + pad, y + (hh - ic) / 2, ic, COL_WHITE, NINA_RED);
  s.setTextColor(COL_WHITE, NINA_RED);
  s.setTextDatum(DAT_TL);
  s.drawString(nina_severity(sh->w.it.sev), x + pad + ic + SF(8), ty);
  if (pages > 1) {
    snprintf(b, sizeof(b), L("Seite %d von %d", "page %d of %d"), page + 1, pages);
    s.setTextDatum(DAT_TR);
    s.drawString(b, x + w - pad, ty);
    s.setTextDatum(DAT_TL);
  }

  int yy = y + hh + SF(4);
  char buf[260];
  for (int i = sh->start[page]; i < sh->start[page + 1] && i < sh->start[page] + rows; i++, yy += pitch) {
    const line_t &l = sh->line[i];
    if (!l.len) continue;
    const size_t n = l.len < sizeof(buf) ? l.len : sizeof(buf) - 1;
    memcpy(buf, l.at, n);
    buf[n] = '\0';
    s.setTextColor(l.kind == LN_TITLE ? COL_YELLOW : l.kind == LN_META ? COL_GREY : l.kind == LN_PLACE ? COL_ORANGE :
                   l.kind == LN_HEAD ? COL_SKYBLUE : COL_WHITE, COL_BLACK);
    s.drawString(buf, x + pad, yy);
  }

  /*  The source, and what a finger can do here. */
  const int fy = y + h - fh + SF(1);
  s.setTextColor(COL_GREY, COL_BLACK);
  s.drawString("BBK / NINA", x + pad, fy);
  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.drawString(pages < 2        ? L("tippen: erledigt", "tap: done")
               : page + 1 < pages ? L("hoch wischen: weiterlesen, tippen: erledigt", "swipe up: read on, tap: done")
                                  : L("runter wischen: zurück, tippen: erledigt", "swipe down: back, tap: done"), x + w - pad, fy);
  s.setTextDatum(DAT_TL);
}

/*----- what a finger does, and time ------------------------------------------------------*/

static void open_window(void)
{
  laid      = false;
  page      = 0;
  open_ms   = millis();
  seen_gen  = nina_gen;
  nina_open = true;
}

static bool show(uint32_t key)
{
  if (!sh) sh = (show_t *)heap_caps_calloc(1, sizeof(show_t), MALLOC_CAP_SPIRAM);
  if (!sh || !nina_get(key, &sh->w)) return false;
  open_window();
  return true;
}

bool nina_takes_tap(int y)
{
  nina_item_t it;
  int         more;
  if (nina_open) return true;
  /*  Three times the band's height, because alone it is low for a finger. Up there it goes
   *  before the arc and the outdoor part. */
  return !sky_open && !aurora_open && !vent_open && !outlook_open && !info_open &&
         y < 3 * NINA_BAND_H && nina_top(&it, &more);
}

bool nina_tap(int y)
{
  nina_item_t it;
  int         more;
  if (nina_open) {
    nina_open = false;
#ifdef LVGL_TEST
    if (test_window) { test_window = false; return true; }   /* nothing to acknowledge */
#endif
    nina_close(sh->w.it.key);
    return true;
  }
  return nina_takes_tap(y) && nina_top(&it, &more) && show(it.key);
}

void nina_turn(int dir)
{
  open_ms = millis();
  if (page + dir < 0 || page + dir >= pages) return;
  page += dir;
  page_stale[PAGE_WEATHER] = true;
}

void nina_tick(void)
{
  if (!nina_open) return;
  if (page_request != PAGE_WEATHER || (uint32_t)(millis() - open_ms) > NINA_POPUP_MS) {
    nina_open = false;
    page_stale[PAGE_WEATHER] = true;
  }
  else if (seen_gen != nina_gen) {           /* its text has arrived, or it is over     */
    seen_gen = nina_gen;
#ifdef LVGL_TEST
    if (!test_window)
#endif
    if (!nina_get(sh->w.it.key, &sh->w)) nina_open = false;
    laid = false;
    page_stale[PAGE_WEATHER] = true;
  }
}

#ifdef LVGL_TEST
void nina_test(int what)
{
  test_band = (what == 1 || what == 2);
  if (what == 2) {
    if (!sh) sh = (show_t *)heap_caps_calloc(1, sizeof(show_t), MALLOC_CAP_SPIRAM);
    if (!sh) return;
    memset(&sh->w, 0, sizeof(sh->w));
    test_item(&sh->w.it);
    sh->w.dist_km = 2.4f;
    sh->w.detail  = true;
    strlcpy(sh->w.sender, "Testsender, Behörde für Inneres", sizeof(sh->w.sender));
    strlcpy(sh->w.area, "Bezirk Mitte, Bezirk Nord und angrenzende Gebiete", sizeof(sh->w.area));
    strlcpy(sh->w.text,
            "Dies ist eine Testwarnung für den Vergleich der Darstellung. Im gesamten "
            "Stadtgebiet kann es zu Störungen der Wasserversorgung kommen. Das Leitungswasser "
            "ist bis auf Weiteres vor dem Trinken abzukochen.\n"
            "Betroffen sind vor allem Haushalte in höher gelegenen Straßenzügen. Die Ursache "
            "wird derzeit ermittelt; über Änderungen wird hier informiert.\n"
            "Öffentliche Einrichtungen, Schulen und Kitas sind gesondert informiert worden. "
            "Krankenhäuser werden über Tankwagen versorgt.", sizeof(sh->w.text));
    strlcpy(sh->w.advice,
            "Wasser vor dem Trinken mindestens drei Minuten sprudelnd kochen lassen. "
            "Auch für Babynahrung, Zähneputzen und das Waschen von Obst abgekochtes Wasser "
            "verwenden. Nachbarn informieren, besonders ältere Menschen.", sizeof(sh->w.advice));
    open_window();
    test_window = true;
  }
  else if (test_window) {
    nina_open   = false;
    test_window = false;
  }
  page_stale[PAGE_WEATHER] = true;
}
#endif

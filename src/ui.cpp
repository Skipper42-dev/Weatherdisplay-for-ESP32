/*======================================================================================
 *  ui — the page buffers, navigation, touch, and ui_task
 *
 *  Everything on the glass is an LVGL screen (lv_port.h, lv_ui.h): LVGL renders it into
 *  one of two full-screen page buffers of our own, and panel.h copies from them to the
 *  glass - the only way there. ui_task is the only one that does.
 *
 *  Two page buffers, not one per page: one holds what is on the glass, the other is
 *  scratch. show_page() renders the arriving page into the scratch buffer, slides it
 *  in, and swaps the roles; staying on a page, LVGL redraws what changed in the front
 *  buffer and copies only that. One buffer per page would be 5.9 MB of PSRAM at
 *  1024 x 600 - more than there is - and with two all panels run the same machinery.
 *
 *  The pages (main.h), those switched off left out:
 *
 *     CLIMATE
 *        |
 *     WEATHER - RADAR - HOURLY - ELBE - FLIGHTS    left and right walk the row,
 *        |                                         which wraps
 *       AIR                                        up and down only from WEATHER
 *
 *  A short tap gives each page a second view (handle_tap()).
 *====================================================================================*/
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include "panel.h"
#include "weather_sky.h"
#include "accel.h"
#include "ui.h"
#include "radar.h"
#include "climate_log.h"
#include "nina.h"
#include "logring.h"
#include "lv_port.h"
#include "lv_ui.h"
#include "test_build.h"

/*----- gestures -----------------------------------------------------------------------*/
#define UI_POLL_MS          20           /* touch sampling and UI tick            */
#define SWIPE_MIN_PX        20           /* minimum travel along the chosen axis  */
#define SWIPE_MAX_MS        1200         /* longer is a drag, not a swipe         */
#define SWIPE_LOCKOUT_MS    400
/*  A tap is a contact that went essentially nowhere; 12 to 20 px is deliberately
 *  neither. The log line in poll_touch() shows what each contact was taken for. Holding
 *  the finger down has no meaning of its own, so the time is generous: ordinary taps take
 *  up to about 700 ms. */
#define TAP_MAX_PX          12
#define TAP_MAX_MS          800

/*  A slide frame costs one full-screen push whatever the step, so the step is a
 *  fraction of the width and every panel takes the same number of frames:
 *  PANEL_SLIDE_FRAMES, 15 on the ILI9488 and 8 on the RGB panels, where a push
 *  shares PSRAM with the scanout and takes about 105 ms at 1024 x 600. The P4 shows one
 *  with each frame of the panel, 14 ms apart, and takes 16. */
#define SLIDE_FRAMES        PANEL_SLIDE_FRAMES
#define SLIDE_STEP          (SCREEN_W / SLIDE_FRAMES)

/*  How often the moon phase is recomputed. */
#define MOON_PERIOD_MS      (2UL * 60UL * 1000UL)

/*----- the page buffers ----------------------------------------------------------------
 *  SCREEN_W x SCREEN_H RGB565 words each, in the panel's byte order (lv_port.h), in PSRAM. */
static uint16_t *page_buf[2] = { NULL, NULL };

/*----- requests from other tasks (app.h) ------------------------------------------------*/
volatile bool   clim_clear_req  = false;
volatile bool   clim_save_req   = false;
volatile bool   ota_active      = false;
volatile uint8_t ota_kind       = OTA_NONE;
volatile bool   ui_parked       = false;
volatile bool   net_parked      = false;
volatile int8_t remote_page_req = -1;
volatile int8_t backlight_req   = -1;
volatile bool   backlight_on    = true;

/*----- page state ---------------------------------------------------------------------------
 *  ui_task owns page_current; poll_touch() raises page_request together with the
 *  direction the finger travelled, so that show_page() knows how to slide. */
volatile uint8_t page_current = PAGE_WEATHER;
volatile uint8_t page_request = PAGE_WEATHER;
static volatile int8_t page_dx = 1;     /* +1: the new page enters from the right  */
static volatile int8_t page_dy = 0;     /* +1: ... from the bottom                 */

/*  Per page, "the drawing does not match the data any more". Only the page on the
 *  glass is redrawn for it; a page is drawn fresh on arrival anyway. An array
 *  because the producers in both tasks know only which page their data feed. */
volatile bool page_stale[PAGE_COUNT];

/*  Which buffer is on the glass, and which page it holds. page_resident is
 *  PAGE_NONE whenever the glass was last painted directly - the boot screen, the
 *  radar message, the WiFi portal - so the next pass redraws from scratch. */
static uint8_t page_front    = 0;
static uint8_t page_resident = PAGE_NONE;
/*  True while an LVGL screen holds the front buffer and LVGL renders into it: then what
 *  changes on that screen goes to the glass through lvp_handler(), a few labels' worth at
 *  a time. */
static bool lv_live = false;

/*  Test build only: what the pages' drawing takes, into the log (lvt_time(), lv_test.cpp). */
#ifdef LVGL_TEST
#define LVT_CLOCK(t)            const uint32_t t = micros()
#define LVT_TIME(what, page, t) lvt_time(what, page, micros() - (t))
#else
#define LVT_CLOCK(t)
#define LVT_TIME(what, page, t)
#endif

/*  Puts LVGL screen `scr` on the glass. Arriving, it is rendered whole into the spare
 *  buffer and cut in - the boot screen, the messages and the setup screen have nothing
 *  to slide from - and the buffers swap roles as for a page. Already there, only what
 *  changed is redrawn. */
static void glass_lv(lv_obj_t *scr)
{
  if (lv_live && lv_screen_active() == scr) {
    lvp_handler();
    return;
  }
  const int back = page_front ^ 1;
  lvp_render(scr, back);
  panel_show(page_buf[back]);
  page_front    = (uint8_t)back;
  page_resident = PAGE_NONE;
  lv_live       = true;
}

/*----- the pages' screens ----------------------------------------------------------------
 *  page_screen() brings a page's LVGL screen up to date with the data - building it the
 *  first time - and returns it.
 *
 *  Most pages are drawn whole by their module: one object over the whole screen, whose
 *  draw event runs the page's drawing code. Each call - arriving, or new data - marks it
 *  for a redraw, which lvp_render() or lvp_handler() then does. */
static lv_obj_t *lv_whole_scr[PAGE_COUNT], *lv_whole_obj[PAGE_COUNT];

static void lv_whole_draw(lv_event_t *e)
{
  LvPaint p(e);
  switch ((uint8_t)(uintptr_t)lv_event_get_user_data(e)) {
    case PAGE_AIR:     draw_page_air(p);     break;
    case PAGE_ELBE:    draw_page_elbe(p);    break;
    case PAGE_HOURLY:  draw_page_hourly(p);  break;
    case PAGE_CLIMATE: draw_page_climate(p); break;
    case PAGE_FLIGHTS: draw_page_flights(p); break;
    default:                                 break;
  }
}

static lv_obj_t *lv_page_whole(uint8_t page)
{
  if (!lv_whole_scr[page]) {
    lv_whole_scr[page] = lvu_screen(false);       /* each starts with a fill or a map of its own */
    lv_whole_obj[page] = lvu_canvas(lv_whole_scr[page], 0, 0, SCREEN_W, SCREEN_H, lv_whole_draw,
                                    (void *)(uintptr_t)page);
  }
  else {
    lv_obj_invalidate(lv_whole_obj[page]);
  }
  return lv_whole_scr[page];
}

/*  The radar page: the frame with its overlays (page_radar.cpp), and over it the "stale"
 *  band and the warnings in full, shown while they are wanted. Nothing to show until a
 *  frame is decoded: NULL then, and show_page() puts up the radar message instead. */
static lv_obj_t *rd_scr = NULL, *rd_obj[3];
static void stale_banner(LvPaint &g);   /* below, with the radar message */
static void alert_window(LvPaint &g);

static void rd_draw(lv_event_t *e)
{
  LvPaint p(e);
  switch ((int)(intptr_t)lv_event_get_user_data(e)) {
    case 0: if (!radar_compose(p)) p.fillScreen(COL_BLACK); break;
    case 1: stale_banner(p);  break;
    case 2: alert_window(p);  break;
  }
}

static lv_obj_t *lv_page_radar(void)
{
  if (!(radar_state == RADAR_OK && radar_valid > 0)) return NULL;
  if (!rd_scr) {
    rd_scr    = lvu_screen(false);
    rd_obj[0] = lvu_canvas(rd_scr, 0, 0, SCREEN_W, SCREEN_H, rd_draw, (void *)(intptr_t)0);
    rd_obj[1] = lvu_canvas(rd_scr, 0, 0, SCREEN_W, ST(1, 2), rd_draw, (void *)(intptr_t)1);
    rd_obj[2] = lvu_canvas(rd_scr, SX(16), SF(28), SCREEN_W - 2 * SX(16), SCREEN_H - SF(28) - SF(44),
                           rd_draw, (void *)(intptr_t)2);
  }
  lv_obj_set_hidden(rd_obj[1], !radar_stale);
  lv_obj_set_hidden(rd_obj[2], !alert_detail);
  lv_obj_invalidate(rd_scr);
  return rd_scr;
}

/*  The page's screen, up to date; NULL for the radar page without a frame. */
static lv_obj_t *page_screen(uint8_t page)
{
  switch (page) {
    case PAGE_WEATHER: return page_weather_lv();
    case PAGE_RADAR:   return lv_page_radar();
    default:           return (page < PAGE_COUNT) ? lv_page_whole(page) : NULL;
  }
}

/*  The second view of each page, cycled by a tap. */
volatile bool    hourly_48h      = false;
volatile uint8_t climate_view    = 0;
volatile bool    pollen_tomorrow = false;
volatile bool    elbe_wide       = false;
volatile bool    radar_paused    = false;
volatile bool    alert_detail    = false;

/*  A tap waiting to be acted on, and where it landed. */
static volatile bool    tap_pending = false;
static volatile int16_t tap_x = 0, tap_y = 0;

void board_i2c_begin(void)
{
  Wire.begin(panel_i2c_sda(), panel_i2c_scl(), 400000UL);
}

/*--------------------------------------------------------------------------------------
 *  Page presentation
 *------------------------------------------------------------------------------------*/

/*  Slide page buffer `to` in over `from`. panel_blit() copies only what lies on the
 *  screen, so the two copies per frame together cost exactly one screenful of pixels: p
 *  columns (or rows) of the outgoing page and the rest of the incoming one. Exactly one
 *  of dx and dy is non-zero, and both follow the same convention so there is no
 *  asymmetry to get wrong at the call site: a positive value brings the new page in from
 *  the far edge of that axis - dx > 0 from the right, dy > 0 from the bottom. Both are
 *  therefore the opposite sign to the finger's travel. */
static void slide_pages(int from, int to, int dx, int dy)
{
  const uint16_t *f = page_buf[from], *t = page_buf[to];
  if (dx) {
    for (int p = SLIDE_STEP; p < SCREEN_W; p += SLIDE_STEP) {
      if (dx > 0) { panel_blit(f, -p, 0); panel_blit(t, SCREEN_W - p, 0); }
      else        { panel_blit(f,  p, 0); panel_blit(t, p - SCREEN_W, 0); }
      panel_flip();
    }
  }
  else if (dy) {
    for (int p = SLIDE_STEP; p < SCREEN_H; p += SLIDE_STEP) {
      if (dy > 0) { panel_blit(f, 0, -p); panel_blit(t, 0, SCREEN_H - p); }
      else        { panel_blit(f, 0,  p); panel_blit(t, 0, p - SCREEN_H); }
      panel_flip();
    }
  }
  panel_show(t);
}

/*  Where a swipe goes. Left and right walk the row, which wraps; up and down mean
 *  something only on the weather page and the two pages above and below it, and a
 *  sideways swipe on those two leads back to the weather page. Direction follows
 *  the finger: dx < 0 (swiping left) brings in the page to the right, dy < 0
 *  (swiping up) the one below. Pages that are switched off are not there. */
static uint8_t nav_next(uint8_t cur, int dx, int dy)
{
  if (dx) {
    uint8_t   row[PAGE_ROW_MAX];
    const int n = page_row(row);
    for (int i = 0; i < n; i++) {
      if (row[i] != cur) continue;
      if (n == 1) return PAGE_NONE;       /* the weather page is all there is */
      return row[(i + ((dx < 0) ? 1 : n - 1)) % n];      /* the row wraps both ways */
    }
    return PAGE_WEATHER;
  }
  if (dy) {
    if (cur == PAGE_WEATHER) {
      const uint8_t to = (dy < 0) ? PAGE_AIR : PAGE_CLIMATE;
      return page_on(to) ? to : (uint8_t)PAGE_NONE;
    }
    /*  Both arms cast, because mixing the enumeration with a plain uint8_t in a
     *  conditional is a -Wextra warning in its own right. */
    if (cur == PAGE_CLIMATE)
      return (dy < 0) ? (uint8_t)PAGE_WEATHER : (uint8_t)PAGE_NONE;
    if (cur == PAGE_AIR)
      return (dy > 0) ? (uint8_t)PAGE_WEATHER : (uint8_t)PAGE_NONE;
  }
  return PAGE_NONE;
}

static void stale_banner(LvPaint &g)
{
  g.fillRect(0, 0, SCREEN_W, ST(1, 2), COL_BLACK);
  g.setTextDatum(DAT_TL);
  g.setTextColor(COL_ORANGE, COL_BLACK);
  g.drawString(fit_text(g, String(L("veraltet - ", "stale - ")) + radar_msg,
                          SCREEN_W - SF(8)), SF(4), 1);
}

/*  Instead of the radar page while there is nothing to compose: before the first
 *  frame ("loading"), between cycles when arriving from another page
 *  ("refreshing" - a matter of seconds), or after the fetch failed. Drawn only when
 *  it changes, since show_page() is retried every pass until a frame lands. */
static const char *radar_msg_head = NULL;
static char        radar_msg_shown[sizeof(radar_msg)];

/*  The message, on the message screen (lv_ui.h). */
static lv_obj_t *radar_msg_lv(const char *head, const char *sub)
{
  char b[sizeof(radar_msg) + 8];
  lvu_msg_clear();
  lvu_msg_line(0, COL_YELLOW, MSG_RADAR_Y, head);
  if (sub[0]) lvu_msg_line(1, COL_GREY, MSG_RADAR_SUB_Y,
                           lvu_fit(LVF_SMALL, sub, SCREEN_W - SF(16), b, sizeof(b)));
  return lvu_msg();
}

static void draw_radar_message(void)
{
  const char *head = (radar_state == RADAR_EMPTY) ? L("Lade Regenradar ...", "Loading rain radar...")
                   : (radar_state == RADAR_OK)    ? L("Aktualisiere Regenradar ...", "Refreshing rain radar...")
                                                  : L("Regenradar nicht verfügbar", "Rain radar unavailable");

  if (page_resident == PAGE_NONE && head == radar_msg_head &&
      strcmp(radar_msg, radar_msg_shown) == 0) return;
  radar_msg_head = head;
  strlcpy(radar_msg_shown, radar_msg, sizeof(radar_msg_shown));

  glass_lv(radar_msg_lv(head, radar_msg));
}

/*  The warnings in full, over the frame (an object of the radar page's screen).
 *
 *  OpenWeather's `description` is deliberately not kept — several hundred
 *  characters of DWD prose would not fit here either — so this is the headline,
 *  who issued it and the window it covers, for every warning rather than just the
 *  two the bar at the bottom of the map has room for. */
static void alert_window(LvPaint &g)
{
  const int x = SX(16), w = SCREEN_W - 2 * SX(16);
  const int y = SF(28), h = SCREEN_H - SF(28) - SF(44);

  g.fillRect(x, y, w, h, COL_BLACK);
  g.drawRoundRect(x, y, w, h, SF(6), COL_AMBER);

  g.setTextDatum(DAT_TL);
  icon_warning(&g, x + SF(10), y + SF(8), SF(16), COL_AMBER, COL_BLACK);
  g.setTextColor(COL_AMBER, COL_BLACK);
  g.drawString(L("Wetterwarnungen", "Weather warnings"), x + SF(34), y + SF(7));

  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(500)) == pdTRUE) {
    /*  Two text lines per warning, chained off the real line height. */
    int ty = y + SF(7) + ST(1, 13);

    for (int i = 0; i < (int)ow_alert_n && ty < y + h - ST(2, 12); i++) {
      char      line[180];
      struct tm ta, tb;
      time_t    ts = (time_t)ow_alert[i].start;
      time_t    te = (time_t)ow_alert[i].end;

      localtime_r(&ts, &ta);
      localtime_r(&te, &tb);

      g.setTextColor(COL_WHITE, COL_BLACK);
      char ev[sizeof(ow_alert[i].event) + 32];
      g.drawString(fit_text(g, alert_event_text(ow_alert[i].event, ev, sizeof(ev)), w - SF(20)),
                     x + SF(10), ty);
      ty += ST(1, 3);

      snprintf(line, sizeof(line), "%02d:%02d - %02d:%02d   %s",
               ta.tm_hour, ta.tm_min, tb.tm_hour, tb.tm_min, ow_alert[i].sender);
      g.setTextColor(COL_GREY, COL_BLACK);
      g.drawString(fit_text(g, line, w - SF(20)), x + SF(10), ty);
      ty += ST(1, 10);
    }
    if (!ow_alert_n) {
      g.setTextColor(COL_GREY, COL_BLACK);
      g.drawString(L("keine aktiven Warnungen", "no active warnings"), x + SF(10), y + SF(38));
    }
    xSemaphoreGive(data_mux);
  }

  g.setTextColor(COL_SKYBLUE, COL_BLACK);
  g.drawString(L("tippen zum Schließen", "tap to close"), x + SF(10), y + h - SF(24));
}

/*  Puts `page` on the glass, sliding into it when asked. Returns false when
 *  nothing could be drawn, so the caller does not record a page change that never
 *  reached the glass.
 *
 *  Arriving at a page renders its screen into the spare buffer and swaps the two roles;
 *  staying on one updates the screen and lets LVGL redraw what changed in the front
 *  buffer. Those are the only two cases, and page_resident is what tells them apart.
 *
 *  No lock is held here: the pages' drawing takes data_mux and radar_mux itself, one at
 *  a time, inside LVGL's rendering. */
static bool show_page(uint8_t page, int dx, int dy, bool animate)
{
  if (page >= PAGE_COUNT) return false;

  /*  Nothing to show on the radar page until a frame has been decoded. */
  if (page == PAGE_RADAR && radar_state != RADAR_OK) {
    draw_radar_message();
    page_resident = PAGE_NONE;            /* the glass no longer holds a page */
    return true;
  }

  /*  Staying: the screen brought up to date, and what changed redrawn, straight to the
   *  glass. The radar page without a frame (net_task fetching the observation at the
   *  head of a cycle) keeps what is on the glass. */
  if (page == page_resident) {
    LVT_CLOCK(t0);
    if (page_screen(page)) lvp_handler();
    LVT_TIME(LVT_STAY, page, t0);
    page_stale[page] = false;
    radar_msg_head   = NULL;
    return true;
  }

  /*  Arriving with nothing to show: the radar message instead. */
  lv_obj_t *scr = page_screen(page);
  if (!scr) {
    draw_radar_message();
    page_resident = PAGE_NONE;
    return true;
  }
  const int back = page_front ^ 1;
  LVT_CLOCK(t0);
  lvp_render(scr, back);
  LVT_TIME(LVT_ARRIVE, page, t0);
  page_stale[page] = false;

  /*  A slide needs somewhere to slide from, which the front buffer only is when it
   *  holds a page. After the radar message or the boot screen it does not, so the
   *  first draw after one of those cuts rather than sliding. */
  if (animate && (dx || dy) && page_resident != PAGE_NONE) slide_pages(page_front, back, dx, dy);
  else                                                      panel_show(page_buf[back]);

  page_front     = (uint8_t)back;         /* LVGL renders into the front buffer now */
  page_resident  = page;
  radar_msg_head = NULL;
  lv_live        = true;
  return true;
}

/*  Keeps the page on the glass up to date; ui_task, every pass that did not change
 *  page. `tick` is the 1 Hz edge. */
static void ui_refresh_current(bool tick)
{
  /*  The glass shows something other than this page - the boot screen or a radar
   *  message - so the page has to be drawn from scratch. */
  const bool absent = (page_resident != page_current);

  switch (page_current) {
    case PAGE_WEATHER:
      /*  On the 1 Hz tick only the clock changes, and the room's values now and then: LVGL
       *  redraws and copies just that. Not while a popup covers them; of the info window it is the
       *  values that move, and only they are redrawn. */
      if (absent || page_stale[PAGE_WEATHER]) {
        show_page(PAGE_WEATHER, 0, 0, false);
      }
      else if (tick && info_open) {
        const uint32_t t0 = millis();
        page_weather_lv_info_tick();
        lvp_handler();
        info_refreshed(millis() - t0);
      }
      else if (tick && !aurora_open && !sky_open && !vent_open && !outlook_open && !nina_open) {
        LVT_CLOCK(t0);
        page_weather_lv_tick();
        lvp_handler();
        LVT_TIME(LVT_TICK, PAGE_WEATHER, t0);
      }
#if PANEL_SKY
      if (ui_seen() && page_resident == PAGE_WEATHER && !info_open && !aurora_open && !sky_open &&
          !vent_open && !outlook_open && !nina_open && page_weather_lv_animate()) {
        lvp_handler();
        wsky_done();
      }
#endif
      break;

    case PAGE_RADAR:
      /*  `absent` is what retries after a refresh message: show_page() put one up
       *  because net_task had nothing published, and this comes back every
       *  UI_POLL_MS until a frame lands. */
      if (radar_dirty || absent) {
        radar_dirty = false;
        show_page(PAGE_RADAR, 0, 0, false);
      }
      break;

    default:
      /*  Redrawn on a tap, when the data changes and - for the climate page - on
       *  the slow timer. Not on the 1 Hz tick: nothing on them moves that fast,
       *  and each redraw is a few hundred lines of chart. */
      if (page_stale[page_current] || absent) {
        show_page(page_current, 0, 0, false);
      }
      break;
  }
}

/*--------------------------------------------------------------------------------------
 *  Night mode, and the one way the backlight is switched
 *
 *  The backlight has four masters - night mode, a touch on a dark panel, Home
 *  Assistant, and the firmware-update notice - and all of them go through
 *  backlight_set(), on ui_task, so there is one place that knows what it is doing.
 *
 *  Night mode acts on the EDGES of its range: dark when the range begins, lit when
 *  it ends, and nothing in between. That is what lets Home Assistant or a finger
 *  overrule it for a while without being switched back within the second. A panel
 *  lit by a tap during the night is the exception: it works as by day, taps and all, and
 *  goes dark again after cfg.night_wake_min minutes without a touch - by nothing else.
 *  One that Home Assistant lit stays lit; that was somebody's decision.
 *
 *  The other exception is an official warning (nina.h). If it is severe enough for
 *  cfg.nina_night it lights a dark panel, whoever darkened it, once; and as long as it
 *  has not been closed night mode leaves the light on. After that the panel goes dark as
 *  after a tap.
 *
 *  The range is judged on local time, so night mode waits until the clock has been
 *  set. After a restart inside the range the panel goes dark on the first second
 *  the clock is known - a power cut at three in the morning should not leave it
 *  lit until seven.
 *------------------------------------------------------------------------------------*/
static int8_t   night_state    = -1;      /* -1 not judged yet, 0 day, 1 night      */
static bool     night_woken    = false;   /* lit by a tap during the night          */
static uint32_t night_touch_ms = 0;       /* last contact while lit during the night */

static void backlight_set(bool on, const char *why)
{
  if (!on) night_woken = false;
  if (on == backlight_on) return;
  panel_backlight(on);
  backlight_on = on;
  Log.printf("backlight %s (%s)\n", on ? "on" : "off", why);
}

/*  Whether minute `m` after midnight lies in the configured night. */
static bool night_in_range(int m, const settings_t *c)
{
  if (!c->night_on || c->night_start == c->night_end) return false;
  if (c->night_start < c->night_end) return m >= c->night_start && m < c->night_end;
  return m >= c->night_start || m < c->night_end;     /* across midnight */
}

/*  Whether a warning of this severity may light the panel. */
static bool warning_wakes(int sev)
{
  return cfg.nina_night == NINA_WAKE_ALL || (cfg.nina_night == NINA_WAKE_SEVERE && sev >= NINA_SEVERE);
}

/*  ui_task, every pass: a new official warning has arrived. It is brought to the glass,
 *  whatever page is on it, and lights the panel if it may. */
static void warning_update(void)
{
  static uint32_t gen = 0;
  if (gen == nina_gen) return;
  gen = nina_gen;
  const int sev = nina_news();
  if (sev < 0) return;
  sky_open     = false;
  aurora_open  = false;
  vent_open    = false;
  outlook_open = false;
  info_close();
  page_stale[PAGE_WEATHER] = true;
  if (page_current != PAGE_WEATHER) remote_page_req = PAGE_WEATHER;
  if (!backlight_on && warning_wakes(sev)) {
    backlight_set(true, "official warning");
    if (night_state == 1) night_woken = true;
    night_touch_ms = millis();
  }
}

/*  ui_task, once a second. */
static void night_update(void)
{
  time_t    now = time(NULL);
  struct tm lt;
  localtime_r(&now, &lt);
  if (lt.tm_year + 1900 < 2024) return;               /* the clock is not set yet */

  int8_t st = night_in_range(lt.tm_hour * 60 + lt.tm_min, &cfg) ? 1 : 0;

  /*  A warning nobody has closed yet, on a lit panel: the light stays. */
  nina_item_t it;
  int         more;
  if (st == 1 && backlight_on && cfg.nina_night != NINA_WAKE_NEVER && nina_top(&it, &more) && warning_wakes(it.sev)) {
    night_state    = st;
    night_woken    = true;
    night_touch_ms = millis();
    return;
  }

  if (st != night_state) {
    if (st == 1)               backlight_set(false, "night mode begins");
    else if (night_state == 1) backlight_set(true,  "night mode ends");
    night_state = st;
    return;
  }
  if (st == 1 && backlight_on && night_woken && millis() - night_touch_ms >= cfg.night_wake_min * 60000UL) {
    backlight_set(false, "night mode, no touch for a while");
  }
}

/*--------------------------------------------------------------------------------------
 *  Touch: swipes change the page, a tap is handled by handle_tap()
 *------------------------------------------------------------------------------------*/

/*  What a finished contact from x0, y0 to xl, yl was: a swipe, a tap or neither. */
static void contact_end(int32_t x0, int32_t y0, int32_t xl, int32_t yl, uint32_t dt)
{
  static uint32_t lockout = 0;
  int32_t     dx       = xl - x0;
  int32_t     dy       = yl - y0;
  bool        unlocked = (millis() - lockout) > SWIPE_LOCKOUT_MS;
  const char *verdict  = "ignored";

  /*  By the dominant axis, with a 2:1 margin so that a diagonal is neither. */
  bool horiz = (labs(dx) >= SWIPE_MIN_PX) && (labs(dx) > 2 * labs(dy));
  bool vert  = (labs(dy) >= SWIPE_MIN_PX) && (labs(dy) > 2 * labs(dx));
  bool tap   = (labs(dx) <  TAP_MAX_PX)   && (labs(dy) <  TAP_MAX_PX) &&
               (dt <= TAP_MAX_MS);

  if (unlocked && dt <= SWIPE_MAX_MS && vert && nina_open && page_current == PAGE_WEATHER) {
    lockout = millis();
    nina_turn(dy < 0 ? 1 : -1);
    verdict = "swipe in the warning";
  }
  else if (unlocked && dt <= SWIPE_MAX_MS && (horiz || vert)) {
    uint8_t want = nav_next(page_current, horiz ? (int)dx : 0,
                                          vert  ? (int)dy : 0);
    if (want != PAGE_NONE) {
      lockout      = millis();
      /*  Opposite sign to the finger, so the new page follows it in. */
      page_dx      = horiz ? ((dx < 0) ? 1 : -1) : 0;
      page_dy      = vert  ? ((dy < 0) ? 1 : -1) : 0;
      page_request = want;
      verdict      = "swipe";
    }
    else {
      verdict = "swipe, but no page that way";
    }
  }
  else if (unlocked && tap) {
    lockout     = millis();
    tap_x       = (int16_t)xl;
    tap_y       = (int16_t)yl;
    tap_pending = true;
    verdict     = "tap";
  }

  /*  Every completed contact is logged: one that leaves no line at all was never
   *  reported by the controller. */
  Log.printf("[touch] release dx=%ld dy=%ld dt=%lu -> %s\n",
             (long)dx, (long)dy, (unsigned long)dt, verdict);
}

#if SCREEN_MIRROR
/*  A contact made in a browser (web_mirror.cpp), waiting for ui_task. It works on a dark
 *  panel too and leaves it dark: whoever made it sees the picture. */
static struct { int16_t x0, y0, x1, y1; uint32_t ms; bool ready; } remote;

bool ui_remote_touch(int x0, int y0, int x1, int y1, uint32_t ms)
{
  if (__atomic_load_n(&remote.ready, __ATOMIC_ACQUIRE)) return false;
  remote.x0 = (int16_t)x0;
  remote.y0 = (int16_t)y0;
  remote.x1 = (int16_t)x1;
  remote.y1 = (int16_t)y1;
  remote.ms = ms;
  __atomic_store_n(&remote.ready, true, __ATOMIC_RELEASE);
  return true;
}

static void poll_remote(void)
{
  if (!__atomic_load_n(&remote.ready, __ATOMIC_ACQUIRE)) return;
  contact_end(remote.x0, remote.y0, remote.x1, remote.y1, remote.ms);
  __atomic_store_n(&remote.ready, false, __ATOMIC_RELEASE);
}
#endif

static void poll_touch(void)
{
  static bool     down = false;
  static int32_t  x0 = 0, y0 = 0, xl = 0, yl = 0;
  static uint32_t t0 = 0;

  int32_t x = 0, y = 0;
  bool    pressed = panel_touch(&x, &y);

  /*  A read of all 0xFF - a NACK, or a controller not yet producing data - comes
   *  back as raw 4095 and looks like a contact; on the small panel the idle
   *  registers read like that on nearly every poll. Such samples are dropped, and
   *  counted in the log so that a controller that really misbehaves still shows. */
  if (pressed && (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H)) {
    static uint32_t dropped = 0, window_t0 = 0;
    if (dropped == 0) {
      Log.printf("[touch] out-of-range sample %ld,%ld - filtering these "
                    "(idle-register artefact, harmless)\n", (long)x, (long)y);
      window_t0 = millis();
    }
    dropped++;
    if (millis() - window_t0 >= 60000) {
      Log.printf("[touch] %lu out-of-range samples in the last %lu s\n",
                    (unsigned long)dropped,
                    (unsigned long)((millis() - window_t0) / 1000));
      dropped   = 1;
      window_t0 = millis();
    }
    pressed = false;
  }

  /*  A dark panel: the first touch only brings the light back and does nothing
   *  else - nobody can see what they are tapping on - until the finger has lifted
   *  and a moment has passed. */
  static uint32_t wake_until = 0;
  if (!backlight_on) {
    if (pressed) {
      backlight_set(true, "woken by a touch");
      wake_until = millis() + 700;
      if (night_state == 1) {
        night_woken    = true;
        night_touch_ms = millis();
      }
    }
    down = false;
    return;
  }
  if (pressed && night_state == 1) night_touch_ms = millis();
  if (wake_until) {
    if (pressed) wake_until = millis() + 300;            /* still the waking finger */
    if ((int32_t)(millis() - wake_until) < 0) { down = false; return; }
    wake_until = 0;
  }

  if (pressed) {
    /*  A contact that has outlasted any swipe is re-based rather than carried. */
    if (down && (millis() - t0) > SWIPE_MAX_MS) down = false;

    if (!down) { down = true; x0 = x; y0 = y; t0 = millis(); }
    xl = x;
    yl = y;
  }
  else if (down) {
    down = false;
    contact_end(x0, y0, xl, yl, millis() - t0);
  }
}

/*--------------------------------------------------------------------------------------
 *  UI task — the only one that draws
 *------------------------------------------------------------------------------------*/

/*  What a tap does: a second view on each page, and on the weather page the popups. */
#ifdef LVGL_TEST
static bool lvt_on  = false;              /* a test sheet of lv_test.cpp is on the glass */
static bool lvt_tap = false;
#endif

static void handle_tap(void)
{
#ifdef LVGL_TEST
  if (lvt_on) { lvt_tap = true; return; }   /* a tap closes the test sheet */
#endif
  switch (page_current) {
    case PAGE_RADAR:
      /*  On the warning bars: the full text. Anywhere else on the map: hold the
       *  animation, which is what you want when a shower is heading somewhere you
       *  care about and you would rather look than watch. */
      if (alert_detail) {
        alert_detail = false;
      }
      else if (ow_alert_n && tap_y >= radar_alert_top) {
        alert_detail = true;
      }
      else {
        radar_paused = !radar_paused;
        radar_rebake = true;          /* so the footer gains or loses "Pause" */
      }
      radar_dirty = true;
      break;

    case PAGE_HOURLY:
      hourly_48h = !hourly_48h;
      break;

    case PAGE_CLIMATE:
      climate_view = (uint8_t)((climate_view + 1) % 3);
      break;

    case PAGE_AIR:
      pollen_tomorrow = !pollen_tomorrow;
      break;

    case PAGE_ELBE:
      elbe_wide = !elbe_wide;
      break;

    case PAGE_FLIGHTS:
      flights_tap(tap_x, tap_y);
      break;

    case PAGE_WEATHER:
      /*  The start page's taps: the ventilation details from the indoor readings while the
       *  window symbol shows, umbrella and frost in words from the outdoor ones, the star
       *  map and the aurora details from the moon, the display's own state from the clock
       *  (page_weather_hit()), an official warning from the top of the page; any tap closes
       *  an open window again. */
      if (nina_open || nina_takes_tap(tap_y)) {
        if (!nina_tap(tap_y)) return;
      }
      else if (sky_open) {
        sky_tap(tap_x, tap_y);
      }
      else if (aurora_open) {
        aurora_open = false;
      }
      else if (vent_open) {
        vent_open = false;
      }
      else if (outlook_open) {
        outlook_open = false;
      }
      else if (info_open) {
        info_close();
      }
      else {
        switch (page_weather_hit(tap_x, tap_y)) {
          case WX_HIT_VENT:    vent_show();    break;
          case WX_HIT_OUTLOOK: outlook_show(); break;
          case WX_HIT_SKY:     sky_show();     break;
          case WX_HIT_AURORA:  aurora_show();  break;
          case WX_HIT_INFO:    info_show();    break;
          default:             return;
        }
      }
      break;

    default:
      return;
  }
  page_stale[page_current] = true;
}

/*  LVGL's side (lv_port.h): the page buffers it renders into, and an area of one copied
 *  to the glass - the redraw of what changed. */
void *ui_lv_buffer(int buf)
{
  return page_buf[buf & 1];
}

void ui_lv_push(int buf, int x, int y, int w, int h)
{
  panel_push(page_buf[buf & 1], x, y, w, h);
}

#ifdef LVGL_TEST
/*  GET /api/lvtest?tap=x,y: a tap at x, y as if a finger had made it, so that every view
 *  and popup can be reached and photographed (/api/screen.bmp) without one. */
void ui_test_tap(int x, int y)
{
  tap_x       = (int16_t)x;
  tap_y       = (int16_t)y;
  tap_pending = true;
}

/*  GET /api/lvtest?swipe=l|r|u|d: a swipe the way a finger would make it (dx, dy are the
 *  finger's travel, as in poll_touch()), so that a page slides in. */
void ui_test_swipe(int dx, int dy)
{
  const uint8_t want = nav_next(page_current, dx, dy);
  if (want == PAGE_NONE) return;
  page_dx      = dx ? ((dx < 0) ? 1 : -1) : 0;
  page_dy      = dy ? ((dy < 0) ? 1 : -1) : 0;
  page_request = want;
}

/*  ui_task, every pass while a test is asked for or shown. True while a sheet holds the
 *  glass, so the pages leave it alone. A new sheet arrives the way a page does:
 *  rendered into the spare buffer, slid in, the roles swapped. Leaving - sheet 0, a tap
 *  or a swipe - makes the page on the glass draw itself afresh. */
static bool lvt_service(bool leave)
{
  const int8_t req = lv_test_req;
  lv_test_req = -1;

  if (lvt_on && (leave || lvt_tap || req == 0)) {
    lvt_on  = false;
    lvt_tap = false;
    lvt_end();
    page_resident = PAGE_NONE;
    lv_live       = false;
    return false;
  }
  if (req > 0) {
    const int back = page_front ^ 1;
    if (lvt_sheet(req, back)) {
      const bool     slide = lvt_on || page_resident != PAGE_NONE;
      const uint32_t t0    = micros();
      if (slide) slide_pages(page_front, back, 1, 0);
      else       panel_show(page_buf[back]);
      Log.printf("lvgl test: %s %lu ms\n", slide ? "slide in," : "push,",
                 (unsigned long)((micros() - t0) / 1000));
      page_front    = (uint8_t)back;
      page_resident = PAGE_NONE;
      lv_live       = true;
      lvt_on        = true;
    }
  }
  if (lvt_on) lvt_tick();
  return lvt_on;
}

/*  -DPANEL_TEST: setup() stops here, before the WiFi, with the test sheets under the keys
 *  0 to 6 of the serial port, "s" for the touch figures and "q" to go on. Nothing else
 *  draws yet: ui_task does not run. */
#ifdef PANEL_TEST
void lvt_panel(void)
{
#ifndef PANEL_ILI9488
  /*  The GT911's own configuration, read only: version, the range it reports in, the points
   *  it follows, its switches (swapped or mirrored axes), thresholds and blank borders. */
  uint8_t g[22] = { 0 };
  Wire.beginTransmission(0x5D);
  Wire.write(0x80);
  Wire.write(0x47);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(0x5D, (int)sizeof(g)) == sizeof(g))
    for (uint8_t &b : g) b = (uint8_t)Wire.read();
  Log.printf("panel test: GT911 config %u, %u x %u, %u points, switches %02X %02X, filter %02X, "
             "levels %u/%u, move %u/%u, border %02X %02X\n", g[0], g[1] | g[2] << 8, g[3] | g[4] << 8, g[5] & 15,
             g[6], g[7], g[9], g[12], g[13], g[16], g[17], g[20], g[21]);
#endif
  Log.println("panel test: keys 0..6 sheet, s touch figures, q go on");
  lv_test_req = 5;
  for (;;) {
    const int c = Serial.available() ? Serial.read() : -1;
    if (c >= '0' && c <= '6') lv_test_req = (int8_t)(c - '0');
    if (c == 's') lvt_touch_report();
    if (c == 'q') break;
    int32_t x, y;
    if (panel_touch(&x, &y)) lvt_touch((int)x, (int)y);
    lvt_service(false);
    delay(5);
  }
  lv_test_req = 0;
  lvt_service(false);
}
#endif
#elif defined(PANEL_TEST)
#error "PANEL_TEST needs LVGL_TEST"
#endif

void ui_task(void *)
{
  uint32_t t_tick  = 0;     /* 1 s   */
  uint32_t t_moon  = 0;     /* 2 min */
  uint32_t t_slow  = 0;     /* 30 s, the climate page only */
  uint32_t t_frame = 0;     /* the radar animation */

  for (int i = 0; i < PAGE_COUNT; i++) page_stale[i] = true;

  while (!init_done) vTaskDelay(pdMS_TO_TICKS(500));
  wdt_join();

  bool ota_shown = false;

  while (1) {
    uint32_t now  = millis();
    bool     tick = false;
    bool     data = false;

    wdt_feed();

    /*  An upload is in progress: say so once and then keep off the panel and the I2C
     *  bus until it is over. On an RGB panel that runs its code from flash the picture
     *  may tear or shift meanwhile, which is harmless, because a successful update ends
     *  in a restart. If the upload fails instead, page_resident is PAGE_NONE, so the
     *  next pass redraws the current page from scratch. */
    if (ota_active) {
      if (!ota_shown) {
        ota_shown = true;
        backlight_set(true, "firmware update");   /* a notice nobody can see is no notice */
        if (ota_kind == OTA_FS)
          wifi_ui(L("Daten-Update", "Data update"),
                  L("Symbole und Bilder werden geschrieben.", "Writing the symbols and pictures."),
                  L("Bitte nicht ausschalten.", "Please do not switch off."),
                  L("Danach startet das Display neu.", "The display restarts afterwards."));
        else
          wifi_ui(L("Firmware-Update", "Firmware update"),
                  L("Die neue Firmware wird geschrieben.", "Writing the new firmware."),
                  L("Bitte nicht ausschalten.", "Please do not switch off."),
                  L("Danach startet das Display neu.", "The display restarts afterwards."));
        page_resident = PAGE_NONE;
      }
      ui_parked = true;              /* after the notice: no file is open from here */
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    ui_parked = false;
    ota_shown = false;

    /*  Heartbeat into RTC memory; see rtc_heartbeat_report(). Two words per poll,
     *  and the uptime is written from here rather than from a timer so that it stops
     *  advancing the moment this loop does. */
    rtc_ui_ticks++;
    rtc_uptime_s = now / 1000u;

    /*  What Home Assistant asked for over MQTT. The page arrives without a slide:
     *  there was no finger to follow. */
    if (backlight_req >= 0) {
      bool on = backlight_req != 0;
      backlight_req = -1;
      backlight_set(on, "Home Assistant");
    }
    warning_update();
    if (remote_page_req >= 0) {
      uint8_t want = (uint8_t)remote_page_req;
      remote_page_req = -1;
      if (want < PAGE_COUNT && want != page_current && page_on(want)) {
        page_dx = 0;
        page_dy = 0;
        page_request = want;
      }
    }

    poll_touch();
#if SCREEN_MIRROR
    poll_remote();
#endif
    if (tap_pending) {
      tap_pending = false;
      handle_tap();
    }

    if ((int32_t)(now - t_tick) >= 0) {
      t_tick = now + 1000;
      read_bme();
      read_scd();
      vent_track_tick((uint32_t)time(NULL));
      night_update();
      tick = true;

      /*  Clearing the history is done here because this task owns the climate log. */
      if (clim_clear_req) {
        clim_reset();
        clim_clear_req = false;
        page_stale[PAGE_CLIMATE] = true;
      }
      if (clim_save_req) {
        clim_save_fine();
        clim_save_req = false;
      }

      /*  One sample a second; the log averages into its 5-minute and hourly slots. The
       *  outdoor values only once a forecast has arrived: NAN is what the log leaves out
       *  of an average. */
      const bool  out_ok = ow_have;
      clim_tick((uint32_t)time(NULL),
                bme_var.temperature, bme_var.humidity, bme_var.pressure,
                out_ok ? ow_var.temperature : NAN,
                out_ok ? ow_var.humidity    : NAN,
                out_ok ? ow_var.pressure    : NAN,
                in_co2);
    }
    if ((int32_t)(now - t_moon) >= 0) {
      t_moon = now + MOON_PERIOD_MS;
      update_moon();
      data = true;                       /* the moon box has to follow it */
    }
    /*  The fetch itself lives in net_task; this is just the notification that
     *  there is something new to draw. */
    if (ow_fresh) {
      ow_fresh = false;
      data     = true;
    }
    /*  The climate traces grow as the log does, so that page gets a slow refresh
     *  of its own; the others only change when their data do. */
    if (page_current == PAGE_CLIMATE && (int32_t)(now - t_slow) >= 0) {
      t_slow = now + 30000;
      page_stale[PAGE_CLIMATE] = true;
    }

    /*----- the radar animation ---------------------------------------------------
     *  Only runs while the page is on screen; leaving it winds back to
     *  the observation so coming back always starts at "now" rather than
     *  mid-nowcast. A refresh replaces frames in place; radar_next_frame() keeps
     *  the half-new set in time order and never steps onto the slot being
     *  decoded. */
    if (page_current != PAGE_RADAR) {
      if (radar_shown != 0) { radar_shown = 0; radar_dirty = true; }
    }
    else if (radar_state == RADAR_OK && radar_valid > 1 && !radar_paused &&
             !alert_detail && (int32_t)(now - t_frame) >= 0) {
      int k = radar_next_frame(radar_shown);
      if (k >= 0 && k != (int)radar_shown) {
        radar_shown = (uint8_t)k;
        radar_dirty = true;
      }
      t_frame = now + ((k >= radar_valid - 1) ? cfg.radar_hold_ms
                                              : cfg.radar_frame_ms);
    }

    /*  The rain forecast has moved on by a minute: the strip has to follow even
     *  when the animation is paused or a warning is open and nothing else would
     *  recompose the page. */
    {
      static int shown_shift = -1;
      int sh = ow_minutes_shift();
      if (sh != shown_shift) {
        shown_shift = sh;
        if (page_current == PAGE_RADAR) radar_rebake = true;
      }
    }

    /*  New warnings or a new minutely strip: a recompose, not a re-decode. */
    if (radar_rebake) {
      radar_rebake = false;
      radar_dirty  = true;
    }

    /*  Only noted here: the branch below redraws the weather page if that is the one on
     *  the glass, and arriving at it draws it fresh anyway. */
    if (data) page_stale[PAGE_WEATHER] = true;

    /*  The popups over the weather page: closing, timing out, moving on. */
    aurora_tick();
    vent_tick();
    outlook_tick();
    info_tick();
    sky_tick();
    flights_tick();
    nina_tick();

#ifdef LVGL_TEST
    /*  GET /api/lvtest?nina=...: the made-up warning of nina_ui.cpp; ?radar=stale|alert:
     *  the radar page's band or warning window on or off, whatever the data say. */
#if PANEL_SKY
    if (lv_sky_req >= 0) {
      wsky_test(lv_sky_req);
      lv_sky_req = -1;
      page_stale[PAGE_WEATHER] = true;
    }
    if (lv_guest_req) {
      wsky_guest(lv_guest_id);
      lv_guest_req = false;
    }
#endif
    if (lv_nina_req >= 0) {
      nina_test(lv_nina_req);
      lv_nina_req = -1;
    }
    if (lv_pop_req >= 0) {                     /* ?pop=aurora|vent: the window, whatever its symbol */
      if (lv_pop_req == 1) aurora_show();
      else                 vent_show();
      page_stale[PAGE_WEATHER] = true;
      lv_pop_req = -1;
    }
    if (lv_radar_req >= 0) {
      if (lv_radar_req == 1) radar_stale  = !radar_stale;
      else                   alert_detail = !alert_detail;
      radar_dirty  = true;
      lv_radar_req = -1;
    }
    if ((lv_test_req >= 0 || lvt_on) && lvt_service(page_request != page_current)) {
      vTaskDelay(pdMS_TO_TICKS(UI_POLL_MS));
      continue;
    }
#endif
    if (page_request != page_current) {
      /*  Only record the change once it has actually been drawn. show_page() can
       *  still decline, and leaving page_current naming a page that was never put
       *  on the glass would wedge the navigation. */
      if (show_page(page_request, page_dx, page_dy, true)) {
        page_current = page_request;
        radar_dirty  = false;
      }
    }
    else {
      ui_refresh_current(tick);
    }

#if PANEL_SKY
    if (page_current == PAGE_WEATHER && ui_seen()) {         /* the next picture of the sky */
      vTaskDelay(pdMS_TO_TICKS(wsky_wait(UI_POLL_MS)));
      continue;
    }
#endif
    vTaskDelay(pdMS_TO_TICKS(UI_POLL_MS));
  }
}

/*--------------------------------------------------------------------------------------
 *  The WiFi setup screen
 *------------------------------------------------------------------------------------*/

/*  A field of a WIFI: payload, with the characters that format reserves escaped.
 *  Appends to out; false if it did not fit. */
static bool qr_wifi_field(char *out, size_t len, const char *s)
{
  size_t n = strlen(out);
  for (; *s; s++) {
    bool special = (*s == '\\' || *s == ';' || *s == ',' || *s == ':' || *s == '"');
    if (n + (special ? 2 : 1) + 1 > len) return false;
    if (special) out[n++] = '\\';
    out[n++] = *s;
  }
  out[n] = 0;
  return true;
}

/*  What the setup screen shows: the WIFI: payload of
 *  the left code, the module size `px` both codes share and the frame around them, and the
 *  password line. False if it cannot be drawn as codes (cannot happen with the names this
 *  firmware uses). */
static bool portal_layout(const char *ssid, const char *pass, const char *url, char *join,
                          size_t join_len, int *frame, int *px, char *line, size_t line_len)
{
  const bool open = !pass || !*pass;
  bool       ok   = true;

  strlcpy(join, "WIFI:T:", join_len);
  strlcat(join, open ? "nopass;S:" : "WPA;S:", join_len);
  ok = ok && qr_wifi_field(join, join_len, ssid);
  if (!open) {
    ok = ok && strlcat(join, ";P:", join_len) < join_len;
    ok = ok && qr_wifi_field(join, join_len, pass);
  }
  ok = ok && strlcat(join, ";;", join_len) < join_len;

  int m  = qr_modules(join);
  int m2 = qr_modules(url);
  if (m2 > m) m = m2;
  *px    = (m && m2) ? PQ_SIDE / (m + 2 * QR_QUIET) : 0;
  *frame = (m + 2 * QR_QUIET) * *px;
  if (open) strlcpy(line, L("(offenes Netz)", "(open network)"), line_len);
  else      snprintf(line, line_len, L("Passwort:  %s", "Password:  %s"), pass);
  return ok && *px >= 2;
}

/*  The setup screen, with the portal's access point as QR codes: the left one joins
 *  the phone to the access point - the WIFI: format phone cameras understand since
 *  Android 10 and iOS 11 - and the right one opens the setup page, for the phones
 *  that do not open it by themselves once they are connected. The name, the
 *  password and the address stay on the screen as text, for typing in by hand. */
void wifi_ui_ap(const char *ssid, const char *pass, const char *url)
{
  char join[160], line[96];
  int  frame = 0, px = 0;

  if (!portal_layout(ssid, pass, url, join, sizeof(join), &frame, &px, line, sizeof(line))) {
    char a[96], b[96], c[96];
    const bool open = !pass || !*pass;
    snprintf(a, sizeof(a), L("WLAN verbinden:  %s", "Join WiFi:  %s"), ssid);
    snprintf(b, sizeof(b), open ? L("(offenes Netz)", "(open network)")
                                : L("Passwort:  %s", "Password:  %s"), pass);
    snprintf(c, sizeof(c), L("Dann öffnen  %s", "Then open  %s"), url);
    wifi_ui(L("WLAN einrichten", "WiFi setup"), a, b, c);
    return;
  }

  radar_msg_head = NULL;
  glass_lv(lvu_portal(join, url, ssid, line, frame, px));
}

/*  What the glass shows, for GET /api/screen.bmp: W x H pixels of RGB565 (lvp_word()).
 *  On an RGB or DSI panel the framebuffer it scans out; the ILI9488 keeps its picture in its own
 *  GRAM, so there the front page buffer is the nearest. Read while ui_task may be
 *  drawing: a row or two can be caught half-way. */
const uint16_t *ui_glass(void)
{
  const uint16_t *fb = panel_framebuffer();
  return fb ? fb : page_buf[page_front];
}

/*  A message of up to four centred lines (the message screen, lv_ui.h). */
static lv_obj_t *msg_lv(const char *title, const char *l1, const char *l2, const char *l3)
{
  lvu_msg_clear();
  lvu_msg_line(0, COL_YELLOW, MSG_TITLE_Y, title);
  lvu_msg_line(1, COL_WHITE, MSG_L1_Y, l1);
  lvu_msg_line(2, COL_WHITE, MSG_L2_Y, l2);
  lvu_msg_line(3, COL_SKYBLUE, MSG_L3_Y, l3);
  return lvu_msg();
}

void wifi_ui(const char *title, const char *l1, const char *l2, const char *l3)
{
  radar_msg_head = NULL;
  glass_lv(msg_lv(title, l1, l2, l3));
}

/*--------------------------------------------------------------------------------------
 *  Bring-up, called from setup()
 *------------------------------------------------------------------------------------*/

/*  The order is the panel's: panel_pre_init() releases the resets esp_lcd cannot reach
 *  (on the RGB boards through the expander, with the touch INT held so that the GT911
 *  lands on a known address), panel_begin() starts the bus and the framebuffer and
 *  clears it, and the backlight comes on last so that no uninitialised PSRAM is ever
 *  shown. Then the two page buffers and LVGL on them. */
void display_begin(void)
{
  const uint32_t heap_before = dram_free();

  panel_pre_init();
  Log.println("Init display");
  if (!panel_begin()) Log.println("panel: bring-up FAILED, see the next lines");
  panel_power_on();          /* 7C: panel supply and reset only now the clock runs */
  panel_backlight(true);
  panel_report();
  /*  On an RGB build the bounce buffers and DMA descriptors come out of internal
   *  RAM, and a shortage there shows up much later as a failing TLS handshake. */
  Log.printf("heap after display init: %u DRAM free, largest block %u (%u free before)\n",
             (unsigned)dram_free(), (unsigned)dram_largest(), (unsigned)heap_before);

  /*  Both in PSRAM: internal RAM could not hold them. Without both the UI cannot work,
   *  since a slide needs two. Black, as the glass is. */
  const size_t bytes = (size_t)SCREEN_W * SCREEN_H * 2;
  for (int i = 0; i < 2; i++) {
    page_buf[i] = (uint16_t *)heap_caps_aligned_calloc(ACCEL_ALIGN, 1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!page_buf[i]) {
      Log.printf("page buffer %d failed to allocate (%d x %d x 2 = %u bytes) - "
                 "check that PSRAM came up (board_build.arduino.memory_type)\n",
                 i, SCREEN_W, SCREEN_H, (unsigned)bytes);
    }
  }
  Log.printf("page buffers: %p and %p, %u kB each\n", page_buf[0], page_buf[1],
             (unsigned)(bytes / 1024));

  /*  What a full-screen copy costs on this panel - on an RGB panel it competes with the
   *  scanout for PSRAM. The radar animation needs it well below cfg.radar_frame_ms.
   *  Five copies, so that the spread shows too. */
  {
    uint32_t best = 0xFFFFFFFFu, worst = 0, total = 0;
    for (int i = 0; i < 5; i++) {
      uint32_t t0 = micros();
      panel_blit(page_buf[0], 0, 0);
      uint32_t dt = micros() - t0;
      if (dt < best)  best  = dt;
      if (dt > worst) worst = dt;
      total += dt;
    }
    Log.printf("full-screen push: %lu / %lu / %lu ms (min/mean/max), %lu MB/s\n",
               (unsigned long)(best / 1000), (unsigned long)(total / 5000),
               (unsigned long)(worst / 1000),
               (unsigned long)((uint64_t)SCREEN_W * SCREEN_H * 2 * 5 / (total ? total : 1)));
  }

  lvp_begin();               /* LVGL on the two page buffers (lv_port.h) */
  boot_line(0, "Setting up TFT...");
}

/*  The panel's own touch bring-up (panel.h): the ILI9488 build retries the FT6236
 *  until it answers, the RGB build confirms the GT911 that panel_pre_init() reset and
 *  addressed. */
bool touch_begin(void)
{
  const uint32_t t0 = millis();
  const bool     ok = panel_touch_begin();
  Log.printf("touch controller: %s after %lu ms\n", ok ? "responding" : "NO ANSWER",
             (unsigned long)(millis() - t0));
  return ok;
}

/*  The boot screen: a list of steps, each with its result on the right - a screen of
 *  labels (lv_ui.h), where each step redraws only its own. */
void boot_line(int row, const char *text)
{
  lvu_boot_line(row, text);
  glass_lv(lvu_boot());
}

void boot_status(int row, const char *text)
{
  lvu_boot_status(row, text);
  glass_lv(lvu_boot());
}

void boot_clear(void)
{
  lvu_boot_clear();
  glass_lv(lvu_boot());
}

/*  The last boot screen, until ui_task draws the first page: "loading weather data", and
 *  where to enter the key if there is none. */
static lv_obj_t *wait_lv(const char *key_line)
{
  lvu_msg_clear();
  lvu_msg_line(0, COL_YELLOW, MSG_WAIT_Y, L("Lade Wetterdaten ...", "Loading weather data..."));
  lvu_msg_line(1, COL_WHITE, MSG_WAIT_Y + 2 * PANEL_FONT_SMALL_H, key_line);
  return lvu_msg();
}

void boot_waiting(void)
{
  char s[96] = "";
  if (ow_key_missing) {
    /*  Nothing can be fetched without it: say where to enter it. */
    snprintf(s, sizeof(s), L("OpenWeather-Key fehlt: http://%s/",
                             "OpenWeather key missing: http://%s/"),
             WiFi.localIP().toString().c_str());
  }
  radar_msg_head = NULL;
  glass_lv(wait_lv(s));
}

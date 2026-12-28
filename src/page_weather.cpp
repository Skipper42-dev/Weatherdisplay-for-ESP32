/*======================================================================================
 *  page_weather — the start page: its LVGL screen
 *
 *  What is on it draws weather_arc.cpp, on the 480 x 320 panel weather_small.cpp, with what
 *  the two have in common in weather_parts.cpp. Here are the objects, when they are drawn
 *  again and what a tap opens. ui_task only.
 *
 *  One object for each of the layout's five parts (weather_parts.h), clipped to what LVGL
 *  redraws. Over them two more, shown only when wanted: the windows (aurora, ventilation,
 *  outlook, info - one at a time, in that order of precedence), and the two views that take the
 *  page's place, the star map and the window of an official warning. While one of those is up,
 *  the five parts are hidden; round a window cut-off words would look out.
 *
 *  The info window's values change every second: two more objects lie over the two blocks
 *  info_lv_values() wipes and fills, draw only those values and are opaque, so that LVGL's
 *  cover check starts the update's redraw with them: the values and nothing else - neither the
 *  window nor the page under it.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "logring.h"
#include "weather_parts.h"
#include "lv_ui.h"

enum { WX_POP = WX_PARTS, WX_FULL, WX_VAL0, WX_VAL1, WX_OBJS };
static lv_obj_t *wx_scr = NULL, *wx_obj[WX_OBJS];

#ifdef LVGL_TEST
static uint32_t wx_us[WX_OBJS], wx_n[WX_OBJS];     /* what each object's drawing costs */
#endif

static void wx_draw_part(lv_event_t *e);

static void wx_draw(lv_event_t *e)
{
#ifdef LVGL_TEST
  const int      i  = (int)(intptr_t)lv_event_get_user_data(e);
  const uint32_t t0 = micros();
  wx_draw_part(e);
  wx_us[i] += micros() - t0;
  wx_n[i]++;
#else
  wx_draw_part(e);
#endif
}

static void wx_draw_part(lv_event_t *e)
{
  LvPaint p(e);
  const int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < WX_PARTS) { wx_layout_draw(p, i); return; }
  switch (i) {
    case WX_POP:
      if (aurora_open)       draw_aurora_detail(p);
      else if (vent_open)    draw_vent_detail(p);
      else if (outlook_open) draw_outlook_detail(p);
      else if (info_open)    draw_info_detail(p);
      break;
    case WX_FULL:
      if (sky_open) draw_sky(p);
      else          draw_nina_detail(p);
      break;
    case WX_VAL0:
    case WX_VAL1:
      info_lv_values(p);
      break;
  }
}

#if PANEL_SKY
static void wx_ground(lv_event_t *e)
{
  LvPaint p(e);
  if (lv_obj_is_hidden(wx_obj[WX_TIME]) || !wx_layout_covers(p)) p.fillScreen(COL_BLACK);
}
#endif

lv_obj_t *page_weather_lv(void)
{
  if (!wx_scr) {
    static const int16_t all[4] = { 0, 0, SCREEN_W, SCREEN_H };
#if PANEL_SKY
    wx_scr = lvu_screen(false);
    lv_obj_add_event_cb(wx_scr, wx_ground, LV_EVENT_DRAW_MAIN, NULL);
#else
    wx_scr = lvu_screen();
#endif
    for (int i = 0; i < WX_VAL0; i++) {
      const int16_t *r = i < WX_PARTS ? WX_RECT[i] : all;
      wx_obj[i] = lvu_canvas(wx_scr, r[0], r[1], r[2], r[3], wx_draw, (void *)(intptr_t)i);
    }
    lv_area_t a[2];
    info_lv_areas(a);
    for (int i = 0; i < 2; i++) {
      wx_obj[WX_VAL0 + i] = lvu_canvas(wx_scr, a[i].x1, a[i].y1, lv_area_get_width(&a[i]),
                                       lv_area_get_height(&a[i]), wx_draw, (void *)(intptr_t)(WX_VAL0 + i));
      /*  Opaque, so that LVGL's own cover check finds them: lv_event_set_cover_res()
       *  can only weaken the answer, never claim cover over a transparent object. */
      lv_obj_set_style_bg_color(wx_obj[WX_VAL0 + i], lv_color_black(), 0);
      lv_obj_set_style_bg_opa(wx_obj[WX_VAL0 + i], LV_OPA_COVER, 0);
    }
  }
  const bool full = sky_open || nina_open;
  const bool pop  = !full && (aurora_open || vent_open || outlook_open || info_open);
  const bool info = pop && !aurora_open && !vent_open && !outlook_open;
  for (int i = 0; i < WX_PARTS; i++) lv_obj_set_hidden(wx_obj[i], full || pop);
  lv_obj_set_hidden(wx_obj[WX_POP], !pop);
  lv_obj_set_hidden(wx_obj[WX_FULL], !full);
  lv_obj_set_hidden(wx_obj[WX_VAL0], !info);
  lv_obj_set_hidden(wx_obj[WX_VAL1], !info);
#if PANEL_SKY
  if (!full && !pop) wx_layout_prepare();
#endif
  lv_obj_invalidate(wx_scr);
  return wx_scr;
}

void page_weather_lv_tick(void)
{
  if (!wx_scr) return;
  uint32_t what = wx_layout_changed();
#if PANEL_SKY
  if ((what & (1u << WX_TIME)) && wx_layout_minute()) what &= ~(1u << WX_TIME);
#endif
  for (int i = 0; i < WX_PARTS; i++)
    if (what & (1u << i)) lv_obj_invalidate(wx_obj[i]);
}

#if PANEL_SKY
bool page_weather_lv_animate(void)
{
  lv_area_t a;
  if (!wx_scr || !wx_layout_animate(&a)) return false;
  lv_obj_invalidate_area(wx_obj[WX_TIME], &a);
  return true;
}
#endif

/*  Which window a tap at x, y opens, with none open yet. */
wx_hit_t page_weather_hit(int x, int y)
{
  int part = WX_PANEL;
  for (int i = WX_PARTS - 1; i > WX_PANEL; i--) {
    const int16_t *r = WX_RECT[i];
    if (x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3]) { part = i; break; }
  }
#if PANEL_WX_LAYOUT == WX_ARC
  if (part == WX_TIME && arc_moon_at(x, y)) return WX_HIT_SKY;
#endif
  switch (part) {
    case WX_IN:   return vent_recommended(vent_now()) ? WX_HIT_VENT : WX_HIT_NONE;
    case WX_OUT:  return outlook_ready() ? WX_HIT_OUTLOOK : WX_HIT_NONE;
    /*  The aurora window from the right half while that symbol shows, the star map from
     *  anywhere else in it. */
    case WX_MOON: return x >= WX_RECT[WX_MOON][0] + WX_RECT[WX_MOON][2] / 2 && aurora_icon_shown()
                         ? WX_HIT_AURORA : WX_HIT_SKY;
    case WX_TIME: return WX_HIT_INFO;
    default:      return WX_HIT_NONE;
  }
}

void page_weather_lv_info_tick(void)
{
  if (!wx_scr) return;
#ifdef LVGL_TEST
  static int logged = 0;
  if (logged < 3 && wx_n[WX_VAL0]) {               /* what the last update drew, and how long */
    logged++;
    char b[160];
    int  n = 0;
    for (int i = 0; i < WX_OBJS; i++)
      if (wx_n[i]) n += snprintf(b + n, sizeof(b) - n, " %d:%lux%lu us", i, (unsigned long)wx_n[i],
                                 (unsigned long)(wx_us[i] / wx_n[i]));
    Log.printf("lvgl test: weather objects drawn:%s\n", b);
  }
  memset(wx_us, 0, sizeof(wx_us));
  memset(wx_n, 0, sizeof(wx_n));
#endif
  lv_obj_invalidate(wx_obj[WX_VAL0]);
  lv_obj_invalidate(wx_obj[WX_VAL1]);
}

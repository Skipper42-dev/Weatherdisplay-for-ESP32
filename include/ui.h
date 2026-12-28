/*======================================================================================
 *  ui — the pages and popups, and the state ui_task keeps for them
 *
 *  ui.cpp owns the panel, the two page buffers and the navigation; each page and
 *  each popup lives in a module of its own and draws through the painter it is handed:
 *
 *    page_weather.cpp   the start page's screen, and what a tap on it opens
 *    weather_arc.cpp    its layout with the arc of the sun (PANEL_WX_LAYOUT)
 *    weather_small.cpp  ... and the one of the 480 x 320 panel
 *    weather_parts.cpp  what these two have in common
 *    weather_sky.cpp    the weather painted behind the arc (PANEL_SKY)
 *    page_radar.cpp     the overlays on the radar frame        (radar.h)
 *    page_hourly.cpp    24 or 48 h of temperature and rain
 *    page_climate.cpp   indoor and outdoor history
 *    page_air.cpp       air quality and pollen
 *    page_elbe.cpp      water level and storm surge
 *    page_flights.cpp   the aircraft around the display    (flights.h)
 *    vent.cpp           ventilation advice, airing detection, its popup
 *    aurora_ui.cpp      the aurora symbol and its popup
 *    outlook_ui.cpp     umbrella and frost beside the outside values, and the next 24 hours
 *    info_ui.cpp        the display's own state: version, network, memory, age of the data
 *    sky.cpp            the star map
 *    nina_ui.cpp        official warnings: the red band and its window
 *
 *  Everything here is ui_task's alone unless it says otherwise.
 *====================================================================================*/
#ifndef UI_H
#define UI_H

#include "draw.h"
#include "tasks.h"
#include "settings.h"
#include "i18n.h"
#include "lv_paint.h"

/*----- page state ----------------------------------------------------------------------*/
extern volatile uint8_t page_request;    /* where poll_touch() or MQTT wants to go   */

/*  The view each page's tap cycles through; on the radar page it is radar_paused (app.h). */
extern volatile bool    hourly_48h;
extern volatile uint8_t climate_view;    /* 0 = 24 h, 1 = 7 days, 2 = 1 year */
extern volatile bool    pollen_tomorrow;
extern volatile bool    elbe_wide;       /* water level: everything, not 2 days */
extern volatile bool    alert_detail;    /* the warnings in full over the radar page */

/*----- the pages --------------------------------------------------------------------------
 *  Each draws its page whole with the painter, in a draw event of the page's screen
 *  (ui.cpp). */
void draw_page_hourly(LvPaint &s);
void draw_page_climate(LvPaint &s);
void draw_page_air(LvPaint &s);
void draw_page_elbe(LvPaint &s);
void draw_page_flights(LvPaint &s);
void flights_tap(int x, int y);              /* opens and closes the window         */
void flights_tick(void);                     /* keeps them moving                   */

/*  The weather page's screen: its five parts, the windows over them, the star map and the
 *  warning window (page_weather.cpp). */
lv_obj_t *page_weather_lv(void);
void      page_weather_lv_tick(void);        /* the 1 Hz update: what has changed     */
#if PANEL_SKY
/*  The sky behind the arc one picture further, if it is time for one: then lvp_handler() draws
 *  it. Only while the page is seen and no window is open over it. */
bool      page_weather_lv_animate(void);
#endif
typedef enum { WX_HIT_NONE, WX_HIT_VENT, WX_HIT_OUTLOOK, WX_HIT_SKY, WX_HIT_AURORA, WX_HIT_INFO } wx_hit_t;
wx_hit_t  page_weather_hit(int x, int y);    /* the window a tap there opens              */
void      page_weather_lv_info_tick(void);   /* ... or the info window's values      */

/*----- popups over the weather page ---------------------------------------------------------
 *  At most one is open. A tap closes the aurora, outlook, ventilation, info and warning
 *  windows; the star map has its own X. Each module's *_tick() runs once per ui_task pass
 *  and asks for a redraw (page_stale) when its window has to move on or close. */
extern volatile bool sky_open, aurora_open, vent_open, outlook_open, info_open;

/*  Ventilation (vent.cpp) */
vent_t   vent_now(void);                     /* the advice for the current readings */
uint16_t vent_colour(const vent_t &v);
void     vent_track_tick(uint32_t now);      /* airing detection, once a second     */
void     vent_show(void);
void     vent_tick(void);
void     draw_vent_detail(LvPaint &s);

/*  Aurora (aurora_ui.cpp) */
bool     aurora_icon_shown(void);            /* tonight brings Kp 5 or more         */
bool     aurora_to_see(void);                /* ... now, and the sky is dark and clear */
void     aurora_draw_icon(LvPaint &s, int cx, int y);   /* beside the moon's label: centred on cx,
                                                on the line of a text drawn at y      */
void     aurora_show(void);
void     aurora_tick(void);
void     draw_aurora_detail(LvPaint &s);

/*  Umbrella and frost (outlook_ui.cpp, the rules: outlook.h) */
void     outlook_draw_line(LvPaint &s, int x, int cy, int w);   /* the two in a line, the rain in words */
bool     outlook_ready(void);                /* there is a forecast to show         */
void     outlook_show(void);
void     outlook_tick(void);
void     draw_outlook_detail(LvPaint &s);

/*  The display's own state (info_ui.cpp) */
void     info_show(void);
void     info_close(void);                   /* nothing if it is not open           */
void     info_tick(void);
void     draw_info_detail(LvPaint &s);
/*  Once a second while it is open: the values again, in their two blocks (the areas of
 *  the weather page's objects over them), over what draw_info_detail() drew. */
int      info_lv_areas(lv_area_t a[2]);
void     info_lv_values(LvPaint &s);
void     info_refreshed(uint32_t ms);        /* ... done, and how long it took, for the log */

/*  Official warnings (nina_ui.cpp, the data: nina.h) */
extern volatile bool nina_open;
bool     nina_draw_band(LvPaint &s);         /* at the top; false if there is none  */
bool     nina_band_shown(void);              /* ... without drawing it              */
void     draw_nina_detail(LvPaint &s);
bool     nina_takes_tap(int y);              /* a tap there is for the warning      */
bool     nina_tap(int y);                    /* opens the window, or closes it      */
void     nina_turn(int dir);                 /* +1 = the next page of the window    */
void     nina_tick(void);

/*  Star map (sky.cpp) */
void     sky_draw_icon(LvPaint &s, int cx, int y);      /* as aurora_draw_icon()        */
void     sky_show(void);
void     sky_tap(int x, int y);
void     sky_tick(void);
void     draw_sky(LvPaint &s);

/*----- bring-up, from setup() (ui.cpp) -----------------------------------------------------*/
void display_begin(void);                    /* panel, page buffers, LVGL          */
bool touch_begin(void);
void boot_line(int row, const char *text);   /* the boot screen's steps ...        */
void boot_status(int row, const char *text); /* ... and their results              */
void boot_clear(void);
void boot_waiting(void);                     /* "loading weather data"             */

/*  The WiFi portal's screens (wifi_portal.h calls them back). */
void wifi_ui(const char *title, const char *l1, const char *l2, const char *l3);
void wifi_ui_ap(const char *ssid, const char *pass, const char *url);

#endif /* UI_H */

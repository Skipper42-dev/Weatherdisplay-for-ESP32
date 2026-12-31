/*======================================================================================
 *  weather_parts - what the two layouts of the weather page share
 *
 *  page_weather.cpp has the page's LVGL screen. What is on it is drawn by weather_arc.cpp or
 *  weather_small.cpp (PANEL_WX_LAYOUT, panel_geom.h). Both cut the page into the same five
 *  parts, one LVGL object each. ui_task only.
 *====================================================================================*/
#ifndef WEATHER_PARTS_H
#define WEATHER_PARTS_H

#include <Arduino.h>
#include "ui.h"

enum { WX_PANEL, WX_IN, WX_OUT, WX_MOON, WX_TIME, WX_PARTS };

/*----- codes ------------------------------------------------------------------------------*/
/*  A code that agrees with the amount: OpenWeather's own can say rain without any, and
 *  clouds with some. From WX_TRACE_MM on there is an amount to show. */
#define WX_TRACE_MM      0.05f
uint32_t wx_code(uint32_t id, float mm, bool snow, float clouds);
/*  For the symbol above an amount: OpenWeather's code says how hard it rains, the figure is
 *  the sum, and 3 mm of a short downpour had more drops than 4 mm of drizzle. So the drops of
 *  rain, drizzle and showers go by the sum, rounded as wx_mm() writes it: one, two from
 *  WX_RAIN_LOW_MM, three from WX_RAIN_MID_MM, five from WX_RAIN_BIG_MM. Snow, sleet, freezing
 *  rain and thunderstorms come back as they are. */
#define WX_RAIN_LOW_MM   2
#define WX_RAIN_MID_MM   5
#define WX_RAIN_BIG_MM   20
uint32_t wx_drops_code(uint32_t id, float mm);
/*  After sunset the first column stands for the evening: the code for the hours left until
 *  midnight, in *mm what falls in them; 0 while it is day. */
uint32_t wx_evening_id(float *mm = nullptr);

/*----- drawing ----------------------------------------------------------------------------*/
/*  Pixels of the 800 x 480 panel: AX and AY scale with the screen, AF with the small font. */
#define AX(v)            ((v) * SCREEN_W / 800)
#define AY(v)            ((v) * SCREEN_H / 480)
#define AF(v)            ((v) * PANEL_FONT_SMALL_PX / 20)

static const uint16_t COL_LABEL  = rgb565(140, 140, 140);
static const uint16_t COL_MM     = rgb565(110, 180, 255);
static const uint16_t COL_RULE   = rgb565(56, 56, 56);
static const uint16_t COL_SUN    = rgb565(255, 196, 60);
static const uint16_t COL_SILVER = rgb565(190, 198, 214);

/*  `t` with its baseline at y, so that figures of different size can share one; the datum
 *  gives left, centre or right only. Leaves LVF_SMALL set. */
void wx_text(LvPaint &s, const lv_font_t *f, const char *t, int x, int y, uint16_t col, uint8_t datum = DAT_TL);
/*  "10,8°", with the decimal sign of the display's language. */
const char *wx_temp(float t, char *b, size_t n);
/*  "6 mm", below 1 mm "0,3 mm"; empty below WX_TRACE_MM. */
const char *wx_mm(float mm, char *b, size_t n);
/*  Symbol and time, the pair centred on x; "--:--" for t = 0. */
void wx_event_row(LvPaint &s, const char *icon, uint32_t t, int x, int y);
/*  The coming moonrise and moonset, the nearer one at y0, the other at y1. */
void wx_moon_times(LvPaint &s, int x, int y0, int y1);
const lv_image_dsc_t *wx_moon_img(void);                         /* tonight's phase       */
/*  The ring with the wind's arrow and its force, around cx, cy. */
void wx_compass(LvPaint &s, int cx, int cy);
/*  The four days, each `w` wide, from x = 0; the symbol by its middle, the rest by its
 *  baseline. Returns the day of the month it was drawn for. */
typedef struct { int w, name, sym, temp, mm; } wx_days_t;
int wx_draw_days(LvPaint &s, const wx_days_t &at);

/*  The part with the indoor sensor: called as it is drawn, and whether it would show
 *  something else by now. */
void wx_in_drawn(void);
bool wx_in_changed(void);

/*----- what each of the two layouts provides ----------------------------------------------*/
extern const int16_t WX_RECT[WX_PARTS][4];                       /* x, y, w, h            */
void wx_layout_draw(LvPaint &s, int part);
/*  What the 1 Hz update has to draw again, as bits 1 << part. */
uint32_t wx_layout_changed(void);
#if PANEL_WX_LAYOUT == WX_ARC
/*  The arc, for weather_arc.cpp and the sky behind it (weather_sky.cpp). */
/*  The part of the page it has. SKY_WIDE: the sky is seen as far to the right of the arc as to the
 *  left, and only there goes over into the black of the figures' column, SKY_FADE wide. Else it
 *  does so from the arc's right end on. */
#if SKY_WIDE
#define ARC_W            AX(539)
#define SKY_FADE         (18 * SCREEN_H / 480.0f)
#else
#define ARC_W            AX(520)
#define SKY_FADE         (58 * SCREEN_H / 480.0f)
#endif
#define ARC_CX           AX(265)
#define ARC_HZ           AY(236)           /* the horizon                                 */
#define ARC_RX           AX(220)
/*  Whether x, y is on the moon while it is on the arc. */
bool     arc_moon_at(int x, int y);
#endif
#if PANEL_SKY
/*  Before the page is drawn: the sky for this minute, if there is one. */
void     wx_layout_prepare(void);
/*  The same each minute, for the page on the glass: true if that has brought the clock there. */
bool     wx_layout_minute(void);
/*  The sky one picture further: what of the page has to be drawn again, if anything. */
bool     wx_layout_animate(lv_area_t *a);
/*  Whether the sky's part paints all of what is being drawn: then it needs no black ground. */
bool     wx_layout_covers(LvPaint &s);
#endif

#endif /* WEATHER_PARTS_H */

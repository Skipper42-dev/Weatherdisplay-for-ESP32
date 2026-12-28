/*======================================================================================
 *  weather_sky - the weather now, painted behind the arc of the sun
 *
 *  A picture of the clouds that suits the weather (data/<panel>/sky, tools/sky), lit by the hour
 *  of the day, and in front of it what falls: rain as drops on a window pane that merge and run
 *  down, snow, banks of fog, leaves in a strong wind, stars, lightning. How much falls decides how
 *  many drops there are, how large they are and how dark it gets.
 *
 *  Whether something falls is judged as for the words beside the arc (outlook_rate()), so that the
 *  two agree. The status page can stop the movement and set its speed (cfg.sky_anim, sky_speed).
 *
 *  Only on panels with PANEL_SKY 1 (panel_geom.h): it takes some 5 MB of PSRAM, with SKY_LEAN half
 *  a megabyte. Without the pictures, the memory or a forecast the arc looks as it does on the other
 *  panels. ui_task only.
 *====================================================================================*/
#ifndef WEATHER_SKY_H
#define WEATHER_SKY_H

#include "lv_paint.h"

#if PANEL_SKY
enum { WSKY_NONE, WSKY_SUN, WSKY_MOON };
typedef struct {
  int16_t  ry;                            /* the arc's height                            */
  int16_t  x, y;                          /* the sun or the moon                         */
  uint8_t  body;                          /* WSKY_SUN, WSKY_MOON                         */
  uint32_t minute;                        /* what the clock shows                        */
  uint32_t key;                           /* anything else that paint() shows            */
} wsky_arc_t;

/*  Once at the start, before the network: takes the memory that the sky keeps, in one place. */
void wsky_begin(void);

/*  Before the page is drawn, and once a minute: makes ready what wsky_draw() shows. `paint` draws
 *  what stands before the sky, the arc and the clock. False if there is no sky to show. */
bool wsky_prepare(const wsky_arc_t &a, void (*paint)(LvPaint &));
void wsky_draw(LvPaint &s);
/*  After wsky_prepare(), if the page is on the glass: draws there from row y0 on what the minute has
 *  changed. False if it cannot (without SKY_LEAN never): then the page has to be drawn again. */
bool wsky_show(int y0);

/*  One picture further, if it is time for it and the status page wants movement: true if the rows
 *  *y0 .. *y1 - 1 have to be drawn again. *anew: another sky is ready, so wsky_prepare() has to run
 *  first, and the rows are not set. With SKY_LEAN it draws the picture itself, into the page and onto
 *  the glass, from row *y0 on (what is above is not the sky's), and is true for *anew alone. */
bool     wsky_step(bool *anew, int *y0, int *y1);
/*  That picture is on the glass: for the measured rate in the log. */
void     wsky_done(void);
/*  Milliseconds until the next picture is due, at most `most`. */
uint32_t wsky_wait(uint32_t most);
#endif

#endif /* WEATHER_SKY_H */

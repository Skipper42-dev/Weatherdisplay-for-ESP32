/*======================================================================================
 *  sky_guests - what now and then crosses the sky behind the arc (weather_sky.h)
 *
 *  Birds, a balloon, an airliner, a ship on the Elbe, the ISS, fireworks at midnight on New
 *  Year's Eve: one guest at a time, some minutes apart (cfg.sky_guests). Which one comes depends
 *  on the weather, the hour and the season; the ISS and the northern lights come only when they
 *  are really to be seen. The planets stand in a clear night all the time.
 *
 *  Six guests are part of the firmware: they need the real sky, or a look that is made pixel by
 *  pixel. All others are files (guest_file.h, guest_store.h).
 *
 *  This file moves them and says for each picture what they look like, as a list of simple shapes
 *  in pixels of the panel. weather_sky.cpp puts those into the page, behind the arc and the clock,
 *  asking shape_row() for one row of a shape after the other - on both cores, so nothing here may
 *  change while it draws. Everything else is for ui_task only.
 *
 *  Lengths are pixels of the 800 x 480 page, as in weather_sky.cpp. Some 60 kB of PSRAM, taken when
 *  the first guest or planet comes.
 *====================================================================================*/
#ifndef SKY_GUESTS_H
#define SKY_GUESTS_H

#include "panel_geom.h"

#if PANEL_SKY
#include <stdint.h>
#include <time.h>

/*  Those of the firmware, in the order of FIRMWARE[] in guest_store.cpp, and one from a file. */
enum guest_t : uint8_t { G_NONE, G_ISS, G_NAMES, G_AURORA, G_FIREWORKS, G_FILE, G_COUNT };
enum { GUESTS_OFF, GUESTS_RARE, GUESTS_NORMAL, GUESTS_OFTEN };         /* cfg.sky_guests       */

/*----- the sky they come into ----------------------------------------------------------*/

typedef struct {
  bool    dry, rain, snow, fog;           /* none: a thunderstorm                          */
  float   sight;                          /* metres, in fog                                */
  float   rate;                           /* mm/h, in rain                                 */
  bool    clear, overcast;                /* neither: some clouds                          */
  float   night, warm;                    /* 0 .. 1, as in weather_sky.cpp                 */
  uint8_t bft;
  float   side;                           /* the wind blows to the right: -1 .. 1          */
  float   temp;
  bool    aurora;                         /* now, by the forecast and the clouds           */
  bool    moon;                           /* it stands on the arc, at ...                  */
  float   moon_x, moon_y;
  /*  How much of the sky is to be seen at a place, 0 .. 1; `far`: of what is behind the clouds. */
  float (*open)(float x, float y, bool far);
  float (*glare)(float x, float y);       /* how bright a cloud is there                   */
} guest_sky_t;

void guests_sky(const guest_sky_t &s);

/*  Whether one comes now, and which: call it about once a second. One the status page asks for comes at
 *  once, whatever is there. */
guest_t guests_due(uint32_t now_ms, uint8_t often);
void    guests_begin(void);               /* takes the memory now, otherwise the first one does */
bool    guests_start(guest_t g);          /* false: no memory                              */
/*  `dt` seconds further, at the speed the status page asks for, `real` by the clock. Then the list
 *  of shapes is that of the new picture. */
void    guests_step(float dt, float real);
void    guests_clear(void);
guest_t guests_now(void);
const char *guests_name(void);            /* the id of the one that is there               */
int     guests_seen(void);                /* how much of it the fog leaves, 256: all       */

/*----- the planets ------------------------------------------------------------------------*/

#define PLANETS 5
typedef struct { float x, y, r; uint8_t body; } planet_t;
typedef struct { uint8_t *px; int16_t w, h; } guest_mask_t;       /* a name, 0 .. 255        */
extern guest_mask_t guest_mask[PLANETS];  /* made by weather_sky.cpp before G_NAMES starts */

/*  Where they stand now, once a minute; none by day, behind clouds or with now = 0. */
void planets_update(uint32_t now);
int  planets_list(const planet_t **p);

/*----- the shapes of a picture -------------------------------------------------------------*/

enum { SH_FILL, SH_LINE, SH_GLOW, SH_WASH, SH_MASK, SH_TRAIL, SH_AURORA };
enum { SHF_FAR = 1,                       /* the clouds hide it                            */
       SHF_FRONT = 2,                     /* it passes before the moon                     */
       SHF_ADD = 4,                       /* light: added to what is there                 */
       SHF_PART = 8,                      /* a part of something wide: it covers the rows it had
                                             before, too                                   */
       SHF_STILL = 16 };                  /* ... and looks as it did in the picture before */
typedef struct {
  int16_t  x0, y0, x1, y1;                /* pixels it may reach, both ends within         */
  uint8_t  kind, flags;
  uint8_t  a, a2;                         /* how solid, at its start and at its end        */
  uint8_t  c[3], c2[3];                   /* its colour, at the top and at the bottom      */
  uint16_t at, n;                         /* its points                                    */
} shape_t;

/*  *moving: from this one on they change with each picture, before it stand the planets. */
int guests_shapes(const shape_t **s, int *moving);

/*  Row y of a shape from x0 to x1 (at most SHAPE_RUN pixels) as 0xAARRGGBB; false if it is empty. */
#define SHAPE_RUN 64
bool shape_row(const shape_t &s, int y, int x0, int x1, uint32_t *out);

#endif /* PANEL_SKY */
#endif /* SKY_GUESTS_H */

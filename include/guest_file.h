/*======================================================================================
 *  guest_file - guests of the sky from files (plug-ins)
 *
 *  A guest file is JSON: when the guest comes, how it moves and what it looks like. Its
 *  format is described in docs/GUEST_FILES.md; tools/guest_sim has the same player for the
 *  browser. This file reads and checks one, turns its expressions into short programs, and
 *  draws the picture for a moment of a visit as a list of shapes (sky_shapes.h). Where the
 *  files lie and which guest comes is the business of guest_store.h.
 *
 *  A file may come from anywhere. Whatever is in it, reading it and playing it end after a
 *  bounded time, in bounded memory and on a bounded stack; and guest_trial() says before a
 *  file is taken whether it comes to an end and keeps within what a picture may cost.
 *====================================================================================*/
#ifndef GUEST_FILE_H
#define GUEST_FILE_H

#include "panel_geom.h"

#if PANEL_SKY
#include <stddef.h>
#include <stdint.h>
#include <time.h>

struct shapes_t;                           /* the list of shapes (sky_shapes.h)           */

#define GUEST_BYTES   16384                /* the largest file                            */
#define GUEST_ID      25                   /* bytes of an id with its end                 */
#define GUEST_NAME    61
#define GUEST_DATES   12

/*  From..to as month * 100 + day, both within; it may go over New Year. */
typedef struct { uint16_t from, to; } guest_dates_t;

enum { GW_CLEAR = 1, GW_CLOUDS = 2, GW_OVERCAST = 4, GW_RAIN = 8, GW_SNOW = 16, GW_FOG = 32 };
/*  When it may come. An open side of a range is -INFINITY or INFINITY. */
typedef struct {
  float         temp[2], wind[2];
  float         rain[2];                   /* mm/h, judged only while it rains            */
  uint8_t       sky;                       /* GW_*                                        */
  int8_t        light;                     /* 1 day, -1 night, 0 both                     */
  float         hours[2];                  /* from .. before; { 0, 24 }: always           */
  uint8_t       months[2];                 /* 0: all year                                 */
  int8_t        easter[2];                 /* days after Easter Sunday; [0] > [1]: always */
  uint8_t       n_dates;                   /* 0: every day                                */
  guest_dates_t dates[GUEST_DATES];
} guest_when_t;

typedef struct {
  char          id[GUEST_ID], name[2][GUEST_NAME];                      /* German, English */
  guest_when_t  when;
  float         weight, peak;              /* how often it comes; on the days of peak_on  */
  float         distance;                  /* metres: how much of it is left in fog       */
  uint8_t       n_peak;
  guest_dates_t peak_on[GUEST_DATES];
  uint8_t       flags;                     /* SHF_FAR, SHF_FRONT                          */
} guest_head_t;

/*  What `when` is held against. */
typedef struct {
  float   temp, hour;
  uint8_t wind, sky;                       /* GW_*, 0: a thunderstorm                     */
  int8_t  light;                           /* as in guest_when_t, 0: between day and night */
  uint8_t month, day;
  int16_t easter;                          /* days since Easter Sunday of this year       */
  float   rain;                            /* mm/h                                        */
} guest_now_t;

/*  Of that day, with the month from 1. */
int   easter_day(int year, int month, int day);

/*  Whether it may come now. With `why` that gets the reasons why not, for the status page. */
bool  guest_may(const guest_when_t &w, const guest_now_t &n, char *why = NULL, size_t cap = 0);
/*  Its weight today. */
float guest_weight(const guest_head_t &h, const guest_now_t &n);

typedef struct guest_file guest_file_t;
typedef struct { int lasts, shapes, points, steps; } guest_needs_t;

/*  Reads a file; NULL with `why` in the page's language if something is wrong with it. Needs up to
 *  10 kB of stack and, for a moment, 150 kB of PSRAM. */
guest_file_t       *guest_read(const char *text, size_t len, char *why, size_t cap);
/*  Set when it failed for want of free memory: nothing is wrong with the file, so try again later. */
inline volatile bool guest_starved = false;
const guest_head_t &guest_head(const guest_file_t *f);
void                guest_free(guest_file_t *f);
/*  Four visits in the wind it may come with: they must end, show something, and keep within the limits of
 *  the smaller displays. Half a second. */
bool                guest_trial(const guest_file_t *f, char *why, size_t cap, guest_needs_t *needs);

/*  What a visit starts with. */
typedef struct {
  float wind, side, temp, night;
  int   month;
  bool  moon;
  float moon_x, moon_y;
  float (*random)(void);                   /* 0 .. 1                                      */
  float (*open)(float x, float y, bool far);          /* NULL: 1                          */
  float (*glare)(float x, float y);                   /* NULL: 0                          */
} guest_env_t;

typedef struct guest_run guest_run_t;
guest_run_t *guest_start(const guest_file_t *f, const guest_env_t &env);          /* NULL: no memory */
bool         guest_ends(guest_run_t *r, float t);                               /* over after t seconds */
void         guest_picture(guest_run_t *r, float t, shapes_t *out);             /* added to the list */
void         guest_run_free(guest_run_t *r);

#endif /* PANEL_SKY */
#endif /* GUEST_FILE_H */

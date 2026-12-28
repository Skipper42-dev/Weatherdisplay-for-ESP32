/*======================================================================================
 *  nina — official warnings of the population, as a red band on the weather page
 *
 *  The warnings of the German modular warning system (MoWaS: fire, smoke, contaminated
 *  water, unexploded bombs, power cuts ...), of KATWARN, BIWAPP, the police and the flood
 *  centres, from the Federal Office of Civil Protection (BBK) - what its NINA app shows.
 *  No key and no account. The weather warnings of the DWD in the same source are left out:
 *  they come with the OpenWeather data and are on the radar page.
 *
 *    list      warnung.bund.de/api31/dashboard/<county>.json, every NINA_PERIOD_MS
 *    area      .../api31/warnings/<id>.geojson, once per warning. Shown are those whose
 *              area contains the display or comes within NINA_NEAR_KM of it.
 *    text      .../api31/warnings/<id>.json, once per warning that is shown
 *    counties  which lists to ask for: the BKG's map of administrative districts, asked
 *              with the position rounded to 0.01 degrees, and then kept in NVS until
 *              the display moves
 *
 *  An all-clear takes the warning off the list and puts a message "Entwarnung" in its
 *  place, which is not shown: the band disappears with the warning. A failed request
 *  removes nothing. A warning that was closed on the display stays closed, also over a
 *  restart; an update of it counts as a new one and is shown again.
 *
 *  net_task fetches (nina_poll), ui_task draws (nina_ui.cpp). Switched off with
 *  cfg.nina_on nothing is asked and nothing is shown.
 *
 *  The first part is plain C++ and runs on a PC as well (NINA_HOST_TEST).
 *====================================================================================*/
#ifndef NINA_H
#define NINA_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define NINA_PERIOD_MS  (3UL * 60UL * 1000UL)     /* between two looks at the lists     */
#define NINA_MAX        6           /* warnings kept; the most severe ones of more     */
#define NINA_LIST_MAX   16          /* looked at in the lists                          */
#define NINA_COUNTIES   6           /* as many meet within the search radius           */
#define NINA_NEAR_KM    5.0f        /* this close to the area still counts             */

/*  CAP's five degrees of severity; a warning without one is 0. */
enum : uint8_t { NINA_UNKNOWN = 0, NINA_MINOR, NINA_MODERATE, NINA_SEVERE, NINA_EXTREME };

typedef struct {
  char     id[96];
  uint32_t key;                     /* of id and time of issue: an update has another  */
  uint8_t  sev;                     /* NINA_*                                          */
  uint32_t sent;                    /* unix, 0 = not given                             */
  uint32_t expires;
  char     source[12];              /* "MOWAS", "KATWARN", "LHP" ...                   */
  char     title[240];
} nina_item_t;

/*  Texts are UTF-8 with nothing but the characters of the display's fonts, paragraphs
 *  end with '\n'. */
typedef struct {
  nina_item_t it;
  float    dist_km;                 /* from the area, 0 = inside, NAN = no area given  */
  bool     detail;                  /* what follows has been fetched                   */
  bool     told;                    /* ui_task has reacted to it                       */
  char     sender[100];
  char     area[160];
  char     text[3300];
  char     advice[2000];
} nina_warn_t;

typedef struct {
  char     ars[6];                  /* first five digits of the regional key           */
  char     name[42];
} nina_county_t;

/*----- plain C++: parsing and geometry -------------------------------------------------*/

/*  Text out of a warning: tags and character references resolved, typographic characters
 *  replaced, white space tidied up. With `para` line breaks stay. Too long ends in "...". */
void     nina_clean(const char *in, char *out, size_t n, bool para);

/*  A county's list, most severe first, without weather warnings, all-clears and what has
 *  expired by `now`; how many, or -1 if it is not such a list. */
int      nina_list_parse(const char *json, size_t len, bool en, uint32_t now,
                         nina_item_t out[NINA_LIST_MAX]);
/*  Sorts `in` into the `n` there are, unless one of the same id is; the new number. */
int      nina_list_add(nina_item_t *list, int n, const nina_item_t &in);
/*  The text of one warning: 1, 0 if it turns out not to be a warning (an all-clear, a
 *  test of the system), -1 if unreadable. */
int      nina_detail_parse(const char *json, size_t len, bool en, nina_warn_t *w);
int      nina_counties_parse(const char *json, size_t len, nina_county_t out[NINA_COUNTIES]);

/*  How far a point is from the area of a warning. The GeoJSON is fed in as it arrives and
 *  never held: an area can have any number of corners. */
typedef struct {
  double   lat0, lon0;
  float    kx, ky;                  /* km per degree                                   */
  float    x0, y0, xp, yp;          /* first and previous point of the ring            */
  float    xy[2];
  float    best;                    /* nearest so far, km squared                      */
  uint32_t points;
  char     tok[26];                 /* the number or key being read                    */
  uint8_t  ntok;
  int8_t   depth, pos, idx;         /* brackets, those around a position, its value    */
  int      braces;
  bool     str, esc, key, on, odd, inside, ring, bad, seen;
} nina_area_t;

void     nina_area_begin(nina_area_t *a, double lat, double lon);
void     nina_area_feed(nina_area_t *a, const char *p, size_t n);
/*  False if the reply broke off or has no area in it. */
bool     nina_area_end(const nina_area_t *a, float *dist_km);

/*----- net_task ------------------------------------------------------------------------*/
void     nina_begin(void);                        /* the buffers; once, from setup()   */
void     nina_poll(void);                         /* every pass; mostly returns at once */
/*  Whether nina_poll() would ask now: the radar cycle, which takes minutes when the DWD's
 *  server is slow, then gives way between two frames. */
bool     nina_due(void);

/*----- for ui_task, mqtt and the web server --------------------------------------------*/
extern volatile uint32_t nina_gen;                /* +1 whenever anything below changed */

/*  The warning the band shows - the most severe one not closed yet - and how many more
 *  there are; false if none. */
bool     nina_top(nina_item_t *out, int *more);
/*  The whole warning; false if it is no longer there. */
bool     nina_get(uint32_t key, nina_warn_t *out);
/*  The severity of a warning ui_task has not been told about yet, -1 if there is none. */
int      nina_news(void);
void     nina_close(uint32_t key);                /* closed on the display             */

typedef struct {
  int      n, open;                 /* warnings in force, and not closed yet           */
  uint8_t  sev;                     /* the most severe                                 */
  uint32_t checked;                 /* when the lists were last read, unix             */
  char     title[240];
  char     places[100];             /* the counties asked                              */
  char     msg[80];                 /* what is wrong, "" = nothing                     */
} nina_state_t;
void     nina_state(nina_state_t *out);
/*  All warnings with their texts as JSON for the status page, in PSRAM: free() it. */
char    *nina_json(size_t *len);

const char *nina_severity(uint8_t sev);

#endif /* NINA_H */

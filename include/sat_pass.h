/*======================================================================================
 *  sat_pass — when the ISS can be seen from here
 *
 *  Most of the ISS's passes cannot be seen: it crosses the sky about six times a day,
 *  but by day, or inside the earth's shadow, there is nothing to look at. A pass counts
 *  here while the sky is dark (sun below -6 degrees, the library's limit), the station
 *  is sunlit and it stands at least SAT_PASS_EL degrees high, for at least
 *  SAT_PASS_MIN_S seconds. The altitude of a pass is the highest one at which it is
 *  VISIBLE: a pass that climbs to 33 degrees can come out of the shadow at 17.
 *
 *  Computed on the device from the elements the star map has anyway, so it needs the
 *  ISS among the chosen satellites and costs no fetch. The search runs in net_task, one
 *  pass per call of sat_pass_poll(): SGP4 is double precision, which the ESP32-S3 does
 *  in software, and ten days at a stretch would hold up MQTT and the status page.
 *
 *  Plain C++ apart from the allocation and the log, so it also compiles on a PC.
 *====================================================================================*/
#ifndef SAT_PASS_H
#define SAT_PASS_H

#include <stdint.h>

#define SAT_PASS_ID      25544UL       /* NORAD number of the ISS                     */
#define SAT_PASS_DAYS    10            /* how far ahead; the times drift by then      */
#define SAT_PASS_MAX     8             /* passes kept, the next ones first            */
#define SAT_PASS_EL      10.0          /* degrees; below that, houses and haze        */
#define SAT_PASS_MIN_S   60            /* seconds in sight                            */
#define SAT_PASS_STEP_S  5             /* the grid the visible part is found on       */

typedef struct {
  uint32_t rise, set;                  /* over the horizon, seen or not, unix time    */
  uint32_t from, to;                   /* in sight                                    */
  uint32_t best;                       /* highest while in sight                      */
  float    el_from, az_from;           /* where to look, degrees; az from north       */
  float    el_best, az_best;           /*   through east                              */
  float    el_to,   az_to;
} sat_pass_t;

typedef enum {
  SAT_PASS_NONE = 0,                   /* no ISS among the chosen satellites          */
  SAT_PASS_BUSY,                       /* the first search has not finished           */
  SAT_PASS_READY
} sat_pass_state_t;

/*  Call on every pass of net_task. Starts a search when there are new elements, when
 *  the first pass of the list is over, and once a day; returns after one step of it.
 *  The old list stays up until the new one is complete. */
void sat_pass_poll(uint32_t now);

/*  Copies the passes that are not over yet, the next one first. Takes sat_lock(). */
sat_pass_state_t sat_pass_list(sat_pass_t out[SAT_PASS_MAX], int *n, uint32_t now);

#endif

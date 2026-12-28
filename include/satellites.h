/*======================================================================================
 *  satellites — orbits for the star map
 *
 *  Two-line elements from CelesTrak (celestrak.org, free, no key), propagated with
 *  SGP4 on the device (lib/Sgp4). Which satellites is a setting (cfg.sat_set and
 *  cfg.sat_extra, settings.h).
 *
 *  CelesTrak asks for each data set to be fetched no more often than it changes,
 *  a few times a day at most, and answers too-frequent requests with an error.
 *  So the elements are kept in a file (/tle.txt) and fetched again only when that
 *  file is a day old, when the selection changes, or - after a failure - two
 *  hours later. Elements a few days old are still good to a fraction of a degree
 *  for a picture of the sky.
 *
 *  net_task fetches; ui_task propagates. sat_lock() guards the set between them.
 *====================================================================================*/
#ifndef SATELLITES_H
#define SATELLITES_H

#include <Arduino.h>

class Sgp4;

#define SAT_MAX          180           /* CelesTrak's "visual" list is ~160      */
#define SAT_TLE_FILE     "/tle.txt"
#define SAT_REFRESH_S    (24UL * 3600UL)
#define SAT_RETRY_MS     (2UL * 3600UL * 1000UL)

extern char sat_msg[64];               /* why the last fetch failed, "" if ok   */
extern volatile bool force_tle;        /* fetch again now (selection changed)   */

/*  Reads the cached file if it still matches the selection. Call after LittleFS
 *  is mounted. True if satellites are loaded. */
bool sat_begin(float lat, float lon);

/*  Whether a fetch is due: no data, data a day old, or a changed selection. */
bool sat_due(void);

/*  Fetches the selection, writes the file and swaps the set in. */
bool sat_fetch(float lat, float lon);

/*  The set, under the lock. */
void  sat_lock(void);
void  sat_unlock(void);
int   sat_count(void);
Sgp4 *sat_get(int i);
Sgp4 *sat_find(uint32_t norad);        /* by catalogue number, or nullptr       */
uint32_t sat_generation(void);         /* counts the sets loaded; 0 = none yet  */

#endif

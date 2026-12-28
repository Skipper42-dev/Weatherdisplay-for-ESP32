/*======================================================================================
 *  location_cache — remembers where the display is, so it stops asking
 *
 *  WiFi geolocation and the reverse geocode are two network calls for a figure that does
 *  not change: the display sits on a desk. So the answer is kept in NVS, and only
 *  measured again when there is a reason to.
 *
 *  The reasons are: the WiFi network is not the one the position was measured on,
 *  or the stored fix is older than the refresh interval. Nothing else — a different
 *  room on the same network is far inside the accuracy of WiFi geolocation, let
 *  alone of a 144 x 96 km radar frame.
 *
 *  Only a complete answer is stored. If the position came back but the geocode
 *  failed, nothing is written, so the next boot tries again rather than carrying a
 *  wrong caption around for a month.
 *====================================================================================*/
#ifndef LOCATION_CACHE_H
#define LOCATION_CACHE_H

#include <Arduino.h>

#define LOC_SSID_MAX    33       /* 32 characters plus the terminator */
#define LOC_ADDR_MAX   192       /* as `address` in main.cpp         */

typedef struct {
  bool     valid;
  double   lat, lon;
  uint32_t when;                 /* unix time of the measurement, 0 if unknown */
  char     ssid[LOC_SSID_MAX];
  char     address[LOC_ADDR_MAX];
} loc_cache_t;

/*  Loads the stored position. Returns false when there is nothing usable — never
 *  stored, stored by an older build, or a nonsense (0, 0) fix. */
bool loc_cache_load(loc_cache_t *out);

/*  Whether `c` can be used instead of measuring again, for the network named
 *  `ssid` at unix time `now`. `reason` always comes back set to a short phrase
 *  suitable for the log, whichever way the answer goes.
 *
 *  `now` below 1e9 means the clock is not set yet. In that case a cache for the
 *  same network is accepted rather than rejected: a board with no working clock
 *  has no working internet either, so measuring again would fail too, and
 *  refusing here would mean re-measuring on every boot exactly when it cannot
 *  work. The same applies if the clock appears to have gone backwards. */
bool loc_cache_usable(const loc_cache_t *c, const char *ssid, uint32_t now,
                      uint32_t max_age_s, const char **reason);

/*  Stores a freshly measured position. Returns false if NVS refused it. */
bool loc_cache_store(const char *ssid, double lat, double lon,
                     const char *address, uint32_t now);

/*  Drops the stored position, so the next boot measures again. */
void loc_cache_forget(void);

#endif /* LOCATION_CACHE_H */

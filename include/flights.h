/*======================================================================================
 *  flights — the aircraft around the display, for PAGE_FLIGHTS
 *
 *  These sources, all without a key and all fetched by net_task, and only while the page
 *  is on the glass (flights_active()):
 *
 *    the aircraft   adsb.fi, what its receivers hear by ADS-B, every FL_PERIOD_MS.
 *                   Terms: personal, non-commercial use, at most one request a second,
 *                   and the source has to be named (the page's footer) and linked (the
 *                   status page). The position goes out rounded to a tenth of a degree
 *                   with a radius that makes up for it. Each aircraft's type designator
 *                   and emitter category decide its symbol on the page (fl_kind()).
 *    the map        the radar page's map without the rain: the same request to the DWD
 *                   without that one layer (radar_map_url()), so the two pages match. It
 *                   never changes, so it is fetched once and kept in a file; and it is
 *                   kept as the PNG it came as, 20 to 60 kB, and unpacked for every
 *                   redraw - 375 kB for the pixels would be half of what the 5-inch
 *                   board has left.
 *    the route      for the one aircraft whose window is open, from hexdb.io and, if that
 *                   has none the aircraft is on, from adsbdb.com. Both go by call sign,
 *                   and airlines give their call signs new routes: a route is only
 *                   believed if the aircraft is on it, fl_route_fits(). Of the call signs
 *                   around Hamburg hexdb has such a route for about 85 %, the two
 *                   together for 90 %. hexdb's terms: free for a private
 *                   display, a User-Agent that names the project, answers to be cached.
 *                   If neither has one, and only then, FlightAware AeroAPI - the one
 *                   source here with a key (secret store, "aero"), and the one that knows
 *                   charter, freight and business flights, from their flight plans: by
 *                   the aircraft's registration, else its call sign, the flight that is
 *                   in the air (fl_aero_parse()). At most cfg.fa_day queries a day, the
 *                   count kept in NVS over restarts; a query costs US$ 0.005 of the
 *                   US$ 5 a month a personal account gets for free.
 *    the city       of each airport: hexdb names the airport only. From FL_CITY_FILE in
 *                   the filesystem image (data/), made from OurAirports by
 *                   tools/make_airport_cities.py; a file because a constant in the
 *                   firmware is copied into PSRAM at start as well, 50 kB of it.
 *                   Without the file the airport's name stands in for its city.
 *    the airline    adsbdb.com, by the first three letters of the call sign; it comes
 *                   with adsbdb's route, and is kept for FL_AIRLINES airlines.
 *
 *  Never two connections at once: net_radar_cycle(), which can take minutes when the DWD
 *  server is slow, gives way between two frames (flights_due()).
 *
 *  Parsing and geometry are plain C++ and are tested on a PC (FLIGHTS_HOST_TEST).
 *====================================================================================*/
#ifndef FLIGHTS_H
#define FLIGHTS_H

#include <stddef.h>
#include <stdint.h>

#define FL_MAX          80                    /* aircraft kept, the nearest ones          */
#define FL_PERIOD_MS    (10UL * 1000UL)
#define FL_RETRY_MS     (30UL * 1000UL)       /* after a failure                          */
#define FL_STALE_MS     (40UL * 1000UL)       /* the footer says so from here on          */
#define FL_DEAD_S       60.0f                 /* a position is carried on this long       */
#define FL_RADIUS_NM    150                   /* most that is asked for                   */
#define FL_AERO_AIR_S   (20UL * 3600UL)       /* longest flight FlightAware may still have
                                                 in the air (fl_aero_parse())             */
#define FL_CITY_FILE    "/flcity.bin"         /* the airports' cities, in data/           */

/*  What the page draws for an aircraft; fl_kind() says how it is told. */
typedef enum {
  FL_KIND_JET = 0,                            /* single-aisle, and what is not known      */
  FL_KIND_WIDE,                               /* long-range, two aisles                   */
  FL_KIND_LIGHT,                              /* small, general aviation                  */
  FL_KIND_HELI,                               /* helicopter                               */
  FL_KINDS
} fl_kind_t;

typedef struct {
  uint32_t hex;                               /* the transponder's address                */
  char     cs[9];                             /* call sign, else registration, else hex   */
  char     reg[12];
  char     type[32];                          /* "Airbus A-321"                           */
  bool     has_cs;                            /* cs is a call sign: a route can be looked up */
  bool     emergency;                         /* squawk 7500, 7600 or 7700                */
  uint8_t  kind;                              /* fl_kind_t                                */
  uint16_t squawk;                           /* as written, 7700; 0 = none sent          */
  float    lat, lon;                          /* at pos_ms                                */
  uint32_t pos_ms;                            /* millis() at which it was there           */
  float    alt_m;                             /* NAN where not sent; also the next three  */
  float    gs_ms, track, climb_ms;            /* m/s, degrees from north, m/s             */
  float    dist_km;                           /* from the display, for the choice         */
} flight_t;

typedef enum { FL_ROUTE_UNASKED = 0, FL_ROUTE_WAIT, FL_ROUTE_KNOWN, FL_ROUTE_NONE } fl_route_state_t;

typedef struct {
  char    cs[9];
  uint8_t state;                              /* fl_route_state_t                         */
  char    airline[32];                        /* "" if not known; also with FL_ROUTE_NONE */
  char    from[28], to[28];                   /* the cities, Latin-1                      */
  float   from_lat, from_lon, to_lat, to_lon;
} fl_route_t;

/*  One airport of a route as hexdb.io gives it. */
#define FL_STOPS_MAX    6                     /* a route with more is cut there           */
typedef struct {
  char  icao[5];
  char  name[40];                             /* the airport's, Latin-1                   */
  float lat, lon;                             /* NAN where hexdb has none                 */
} fl_stop_t;

/*----- plain C++: parsing and geometry ------------------------------------------------*/

/*  The reply of adsb.fi (or any of its kind) into `out`, nearest first; aircraft on the
 *  ground are left out. `now_ms` is when it arrived. Returns their number, -1 if this is
 *  not such a reply. `buf` need not be terminated. */
int   flights_parse(const char *buf, size_t n, double lat, double lon, uint32_t now_ms,
                    flight_t out[FL_MAX]);
/*  The kind of aircraft from its ICAO type designator ("A20N", "" if not known) and the
 *  emitter category its transponder sends ("A3", "" if none). */
uint8_t fl_kind(const char *type, const char *category);
/*  The reply of adsbdb.com. False if it has no route for the call sign. */
bool  fl_route_parse(const char *buf, size_t n, fl_route_t *out);
/*  Whether an aircraft there, flying that way, can be on the route. Always true of a route
 *  without positions, which AeroAPI's are. */
bool  fl_route_fits(const fl_route_t *r, float lat, float lon, float track);
/*  The reply of hexdb.io (/api/v2/routes): its airports in order, at most `max`. Returns
 *  their number; 0 if it is not such a reply. */
int   fl_hexdb_parse(const char *buf, size_t n, fl_stop_t *out, int max);
/*  Of the legs of a route, the one an aircraft there, flying that way, is on: its cities
 *  and positions into `out`, the rest of `out` left as it is. With `lat` NAN, the whole
 *  route. False if it is on none. */
bool  fl_route_pick(const fl_stop_t *s, int n, float lat, float lon, float track, fl_route_t *out);
/*  The reply of FlightAware AeroAPI (/flights/{ident}): the cities of the flight that is
 *  in the air at `now` (unix time), positions NAN; the operator's ICAO code into `op`.
 *  False if no flight of the reply is; `why` then says for the log what is wrong with each,
 *  "none in the air of 2: FHM4772 no take-off time, "Scheduled"; FHM4771 landed 08:12Z". */
bool  fl_aero_parse(const char *buf, size_t n, uint32_t now, fl_route_t *out, char *op, size_t oplen,
                    char *why, size_t whylen);
/*  What AeroAPI says about an error ("REASON: detail"), as one line for the log; the start
 *  of the text if it is not the JSON expected. Empty if there is nothing to say. */
void  fl_aero_error(const char *buf, size_t n, char *out, size_t len);
/*  The reply of adsbdb.com about an airline (/v0/airline): its name, Latin-1. */
bool  fl_airline_parse(const char *buf, size_t n, char *out, size_t len);
/*  The city of an airport from its ICAO code, UTF-8, into `out`; false (and "") if
 *  FL_CITY_FILE does not have it or is missing or damaged. */
bool  fl_airport_city(const char *icao, char *out, size_t len);
/*  How many airports FL_CITY_FILE holds; -1 if it is missing or damaged. */
int   fl_city_count(void);

float fl_dist_km(float lat1, float lon1, float lat2, float lon2);
float fl_bearing(float lat1, float lon1, float lat2, float lon2);
/*  How high above the horizon something at that distance and altitude stands, degrees. */
float fl_elevation(float dist_km, float alt_m);
/*  Where the aircraft is at `now_ms`: its position carried on along its track. */
void  fl_position(const flight_t *f, uint32_t now_ms, float *lat, float *lon);
/*  Screen coordinates on the map of the radar request: `mpp` ground metres per pixel,
 *  the middle of a w x h picture at lat0/lon0. */
void  fl_project(double lat, double lon, double lat0, double lon0, float mpp, int w, int h,
                 float *x, float *y);
/*  UTF-8 text cut down to what the display's fonts have: Latin-1. Letters like the n in
 *  "Gdansk" lose their accent; anything else unknown becomes '?'. */
void  fl_latin1(const char *in, char *out, size_t n);

/*----- net_task and setup() -----------------------------------------------------------*/

void flights_begin(void);                     /* the buffers; once, from setup()          */
/*  The page's map from the file system into PSRAM (41 kB), so that it is there when the page
 *  is opened. From setup(), once the position is known. The DWD is asked for it only when
 *  there is none for this place and scale; it is kept over restarts. */
void flights_map_begin(void);
/*  The page is on the glass and lit, and the feature is switched on. */
bool flights_active(void);
/*  Something to fetch now? For the radar cycle, which then closes its own connection. */
bool flights_due(void);
/*  Fetches what is due, one thing per call: with the page closed only a missing map.
 *  net_task only. */
void flights_poll(void);

/*----- a new filesystem image (webserver.cpp), with ui_task and net_task parked --------*/

/*  The map file into PSRAM before the image is written, which has none: it holds for as
 *  long as the display stays where it is, and the DWD can be slow to send it again. */
void flights_map_hold(void);
/*  ... and back into the new filesystem once it is mounted; frees the copy. */
void flights_map_put_back(void);

/*----- ui_task ------------------------------------------------------------------------*/

typedef struct {
  int         n;                              /* aircraft copied                          */
  bool        have;                           /* at least one reply has arrived           */
  uint32_t    at;                             /* unix time of the last one                */
  uint32_t    age_ms;                         /* how long ago that was                    */
  char        msg[64];                        /* why the last fetch failed, "" if it did not */
} flights_info_t;

/*  Copies the current set. */
void flights_get(flight_t out[FL_MAX], flights_info_t *info);

/*  The map for the current position and scale, or NULL while there is none. Only valid
 *  between flights_lock() and flights_unlock(). */
void           flights_lock(void);
void           flights_unlock(void);
const uint8_t *flights_map(size_t *len);

/*  What is known about a call sign's route; asks for it the first time. */
void flights_route(const char *cs, fl_route_t *out);

/*----- web server ---------------------------------------------------------------------*/

/*  FlightAware today (local date): queries made and routes found by them. */
void flights_aero_today(uint8_t *used, uint8_t *found);

#endif

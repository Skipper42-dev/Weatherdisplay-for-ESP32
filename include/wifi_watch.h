/*======================================================================================
 *  wifi_watch - keeps the display on its network once it has joined it
 *
 *  wifi_portal.h joins the stored network at the start; from then on it is this one's
 *  business. The Arduino core tries again by itself after most disconnects, but not after
 *  all: a router that sends the display away with reason 8 (ASSOC_LEAVE) or a login that
 *  fails once (202, AUTH_FAIL) ends it for good, and so does a router that lets the display
 *  join and then gives it no address. Some routers do that every few hours. So here:
 *
 *    - every loss goes into the log with its reason, and the status page counts them;
 *    - when the core has stopped trying, the stored network is joined again, without end;
 *    - when that has not helped for some minutes, the radio is started anew;
 *    - the router is pinged once a minute. That finds a connection that is only there by
 *      name, and is the traffic some routers want to see from a device they keep;
 *    - after the second loss within a day the radio no longer sleeps between the beacons:
 *      asleep it can miss the router's new group key, and then it is sent away.
 *====================================================================================*/
#ifndef WIFI_WATCH_H
#define WIFI_WATCH_H

#include <stddef.h>
#include <stdint.h>

/*  Once, when the network has been joined. */
void wifi_watch_begin(void);

/*  net_task, every pass: between two fetches, so that no connection is open when the
 *  network is joined again. Returns at once unless something is due. */
void wifi_watch(void);

/*  How often the network was lost since the start. */
uint32_t wifi_drops(void);

/*  The last loss in words, in the page's language - when, why, for how long; "" for none. */
void wifi_last_drop(char *s, size_t n);

#ifdef LVGL_TEST
/*  GET /api/lvtest?wifi=drop|mute|radio: 1 the network goes as if the router had sent the
 *  display away with reason 8, 2 the router seems to answer no ping, 3 as 1, and the radio
 *  is started anew at once. */
void wifi_test(int what);
#endif

#endif /* WIFI_WATCH_H */

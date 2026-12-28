/*======================================================================================
 *  test_build - what the test build adds ([env:rgb800c_lvgl], -DLVGL_TEST)
 *
 *  The test sheets are in lv_test.cpp, which also says what each one shows; the switches
 *  behind GET /api/lvtest are in webserver.cpp, and ui_task carries them out (ui.cpp).
 *  Without LVGL_TEST this header is empty.
 *====================================================================================*/
#ifndef TEST_BUILD_H
#define TEST_BUILD_H

#ifdef LVGL_TEST
#include <stdint.h>

/*----- asked for by the web server, carried out by ui_task; -1 = nothing asked --------------*/
extern volatile int8_t lv_test_req;        /* ?sheet=0..6, 0 goes back to the pages */
extern volatile int8_t lv_nina_req;        /* ?nina=off|band|window                 */
extern volatile int8_t lv_radar_req;       /* ?radar=stale|alert                    */
extern volatile int8_t lv_pop_req;         /* ?pop=aurora|vent                      */
extern volatile int8_t lv_sky_req;         /* ?sky=0..18, 0 = the real weather (weather_sky.cpp) */
extern volatile bool   lv_guest_req;       /* ?guest=ID, the guest lv_guest_id again and again (guest_store.h) */
extern char            lv_guest_id[];
void lvt_map(void);                        /* ?map=1, what lies where in the PSRAM, into the log */
void wsky_test(int n);
void wsky_guest(const char *id);           /* "": as they come                */
void ui_test_tap(int x, int y);            /* ?tap=x,y     as a finger would (ui.cpp) */
void ui_test_swipe(int dx, int dy);        /* ?swipe=l|r|u|d, the finger's travel     */

/*----- the sheets (lv_test.cpp), ui_task only -----------------------------------------------*/
bool lvt_sheet(int n, int buf);            /* builds sheet n and renders it into page buffer
                                              `buf`; false for no such sheet        */
void lvt_tick(void);                       /* every pass while a sheet is on the glass */
void lvt_end(void);
void lvt_touch(int x, int y);              /* a touch sample, for sheet 6           */
void lvt_touch_report(void);               /* ... and what they add up to, into the log */

/*  What a page took, into the log: rendered off the glass on arrival, redrawn and copied
 *  while it stays, or its 1 Hz update. */
enum { LVT_ARRIVE, LVT_STAY, LVT_TICK };
void lvt_time(int what, uint8_t page, uint32_t us);

/*  A made-up warning for band and window (nina_ui.cpp): 0 off, 1 band, 2 window. */
void nina_test(int what);

#ifdef PANEL_TEST
void lvt_panel(void);                      /* test sheets instead of a start (ui.cpp) */
#endif
#endif /* LVGL_TEST */

#endif /* TEST_BUILD_H */

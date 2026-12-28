/*======================================================================================
 *  tasks — what the firmware's own modules share, below the display
 *
 *  app.h is the interface to the web server; this is the rest of the plumbing
 *  between main.cpp, the two tasks and the data modules. Nothing here needs the
 *  graphics library.
 *
 *  Who runs where:
 *
 *    ui_task    core 1, prio 5   touch, every draw, the radar animation, the sensors,
 *                                the climate log                          (ui.cpp)
 *    net_task   core 1, prio 4   every HTTP fetch, the radar decodes, MQTT
 *                                                                    (net_task.cpp)
 *    loop()     core 1, prio 1   the status web server            (webserver.cpp)
 *
 *  All three share core 1 on purpose; see UI_CORE / NET_CORE in main.cpp.
 *====================================================================================*/
#ifndef TASKS_H
#define TASKS_H

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "app.h"

/*----- tasks ---------------------------------------------------------------------------*/
#define UI_STACK    8192         /* bytes of internal SRAM; see the note in main.cpp */
/*  net_task has used 8.4 kB of it at its deepest (-7C, 13 Dec 2026). The OpenWeather summary
 *  logs the headroom: if it ever falls near 2 kB, raise this. */
#define NET_STACK  12288

void ui_task(void *arg);
void net_task(void *arg);

extern volatile bool init_done;     /* setup() finished; both tasks wait for it     */
extern TaskHandle_t  ui_handle;     /* so net_task can report ui_task's stack       */

/*  The task watchdog: each task joins once and feeds once per pass. */
void wdt_join(void);
void wdt_feed(void);

/*  Heartbeat words in RTC memory, which survive a reset but not a power cycle;
 *  see rtc_heartbeat_report() in main.cpp. */
extern uint32_t rtc_uptime_s;
extern uint32_t rtc_ui_ticks;
extern uint32_t rtc_net_ticks;

/*----- how old the data are (net_task.cpp) ---------------------------------------------*/
enum { DATA_WEATHER, DATA_RADAR, DATA_WARN, DATA_AIR, DATA_POLLEN, DATA_TIDE, DATA_AURORA, DATA_COUNT };
extern volatile uint32_t data_at[DATA_COUNT];    /* the last good fetch, unix; 0 = none yet */
extern const uint16_t    data_late_min[DATA_COUNT];   /* older than this: it has failed for a while */
static inline void data_fetched(int k) { data_at[k] = (uint32_t)time(nullptr); }

/*----- position ------------------------------------------------------------------------*/
#define FALLBACK_LAT   53.5511f     /* Hamburg, if geolocation fails */
#define FALLBACK_LON    9.9937f

/*----- OpenWeather (openweather.cpp) --------------------------------------------------*/
extern ow_forecast_t ow_forecast[OW_DAYS];
extern ow_hour_t     ow_hour[OW_HOURS];
extern uint8_t       ow_hour_n;
extern volatile bool ow_fresh;      /* net_task sets it after a commit, ui_task clears it */
extern char          ow_url[256];      /* "" while no OpenWeather key is stored */

/*  The forecast and air-pollution URLs from the position and the stored key (main.cpp).
 *  From setup(), and from net_task after a new key has been stored. */
void     urls_build(void);

/*  One fetch and parse; true when new data were committed. net_task only. */
bool     download_owdata(void);
/*  The start of the current minute of the rain forecast, 0 if unknown. */
uint32_t ow_minutes_origin(void);
/*  ow_var.moon_phase from the clock; ui_task, every MOON_PERIOD_MS. */
void     update_moon(void);

/*----- air quality and pollen (net_task.cpp) --------------------------------------------*/
extern char air_url[256];

/*  Raised by key_check.cpp after a new OpenWeather key: fetch on the next pass. */
extern volatile bool force_ow;             /* force_air: app.h */

/*----- indoor sensors (sensors.cpp) ---------------------------------------------------*/
/*  Opens the board's I2C bus - shared with the touch controller and, on most boards, the
 *  chip that switches the backlight (CH422G, IO EXTENSION or an STC8). In ui.cpp. */
void  board_i2c_begin(void);
/*  Finds an SCD4x or a BME280 on the bus; once, from setup(). */
void  sensors_begin(void);
/*  ui_task, once a second. */
void  read_bme(void);
void  read_scd(void);

#endif /* TASKS_H */

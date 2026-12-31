/*======================================================================================
 *  app — what the firmware and its web server (webserver.cpp) share
 *
 *  The tasks (ui.cpp, net_task.cpp) and the data modules own the display and every
 *  piece of live data. The status web server reads that data and raises a few
 *  requests. This is the whole of the interface between them, so that neither side
 *  has to be read to know what the other may touch. MQTT (mqtt.cpp) uses it too.
 *
 *  Deliberately NOT included from here: panel.h. The web server needs the screen size
 *  and nothing else of the display, and panel_geom.h gives it that. Anything it wants
 *  DONE to the panel goes through a function declared below and defined in ui.cpp.
 *
 *  THE LOCKING RULES, which are the reason most of these are declared at all:
 *
 *    data_mux   guards the OpenWeather blocks, air_data, pollen_data, the water level
 *               and the aurora data. The web handlers take it with a timeout and
 *               answer 503 rather than wait.
 *    radar_mux  guards radar_valid and the frame set. Of the web handlers only
 *               /api/radar.bmp takes it.
 *    the rest   single words written by one task; read here without a lock, and a
 *               value that is one poll out of date is of no consequence on a
 *               status page.
 *
 *  The climate rings belong to ui_task and are not locked at all; see
 *  clim_clear_req for how the one writer outside that task gets its way.
 *====================================================================================*/
#ifndef APP_H
#define APP_H

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <esp_heap_caps.h>

#include "main.h"
#include "panel_geom.h"
#include "airquality.h"
#include "climate_log.h"
#include "scd4x.h"

/*  When this firmware was built, "Dec 12 2026 10:25:10": the boot log, the status page and
 *  Home Assistant all show this one. Defined in src/build_time.cpp, which is compiled again
 *  whenever any source file has changed (tools/gzip_webui.py). */
extern const char BUILD_TIME[];

/*  The version, "3.3 (98f00db+)": the number is raised by hand for each delivery and goes
 *  with that of the manuals; behind it the commit the build was made from, "+" if the
 *  source had changed since (tools/gzip_webui.py). FW_TEXT is in src/build_time.cpp. */
#define FW_VERSION  "3.13.1"
extern const char FW_TEXT[];

/*--------------------------------------------------------------------------------------
 *  Heap figures that mean what they say
 *
 *  ESP.getFreeHeap() and ESP.getMaxAllocHeap() both query MALLOC_CAP_INTERNAL, and on
 *  the S3 that pool INCLUDES the leftover IRAM - internal SRAM reachable only through
 *  the instruction bus, which is 32-bit-only and NOT byte-addressable. Anything that
 *  calls plain malloc() or calloc() gets MALLOC_CAP_DEFAULT, which requires
 *  MALLOC_CAP_8BIT and therefore cannot touch a single byte of it.
 *
 *  So the Arduino accessors overstate the memory available to almost everything that
 *  matters here - String, HTTPClient, the WiFi buffers, mbedtls - by however much IRAM the
 *  build happens not to use.
 *
 *  Every diagnostic line, /api/status and /metrics print these instead. The gap
 *  between the two pools is printed once at boot.
 *------------------------------------------------------------------------------------*/
#define CAP_DRAM8  (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)

static inline uint32_t dram_free(void)
{
  return (uint32_t)heap_caps_get_free_size(CAP_DRAM8);
}

static inline uint32_t dram_largest(void)
{
  return (uint32_t)heap_caps_get_largest_free_block(CAP_DRAM8);
}

/*  The low-water mark: the least DRAM that was free at any moment since boot,
 *  kept by the heap itself on every allocation. Unlike dram_free() it cannot miss
 *  a short dip between two log lines - a TLS handshake that overlaps a web
 *  transfer, say. It only ever goes down. There is no such mark for the largest
 *  block; dram_largest() stays a snapshot.
 *
 *  While a TlsProbe (tls.h) measures a fetch, the heap answers with the least since the
 *  fetch began instead; dram_low_before is the mark from before it. */
inline volatile uint32_t dram_low_before = UINT32_MAX;

static inline uint32_t dram_low(void)
{
  const uint32_t low = (uint32_t)heap_caps_get_minimum_free_size(CAP_DRAM8);
  const uint32_t old = dram_low_before;
  return low < old ? low : old;
}

/*  The same for the PSRAM. Without CONFIG_SPIRAM_BOOT_INIT it is Arduino that adds it to the
 *  heap, after start-up, and then ESP-IDF sets the heap's own mark to 0 for good. There the
 *  least that a TlsProbe has seen stands in: the large borrowers are the fetches. */
inline volatile uint32_t psram_low_fetch = UINT32_MAX;

static inline uint32_t psram_low(void)
{
  const uint32_t mark = (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
  const uint32_t seen = psram_low_fetch;
  uint32_t       low  = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  if (seen < low)         low = seen;
  if (mark && mark < low) low = mark;
  return low;
}

/*----- live data, guarded by data_mux -----------------------------------------------*/
extern SemaphoreHandle_t data_mux;

/*  The indoor readings of whichever sensor the device has: an SCD4x if one was found at
 *  boot, otherwise a BME280. With an SCD4x the pressure is NAN - that part has no
 *  barometer - and in_co2 carries the CO2 figure; with a BME280 in_co2 stays NAN. */
extern bme_var_t     bme_var;
extern bool          bme_ok;          /* a BME280 is fitted and in use      */
extern bool          scd_ok;          /* an SCD4x is fitted and in use      */
extern volatile float in_co2;         /* ppm, NAN without an SCD4x          */

/*  Which band a CO2 figure falls in against the two limits of the settings:
 *  0 good, 1 raised, 2 high, and -1 when there is no figure. */
int co2_level(float ppm);
extern ow_var_t      ow_var;
extern float         ow_minutely[OW_MINUTES];
extern uint8_t       ow_min_n;

/*  The 60-minute rain forecast moved on to the current minute: copies the minutes
 *  still ahead into out[OW_MINUTES], entry 0 being this minute, and returns how
 *  many there are. Read ow_minutely through this, never directly - it is as old as
 *  the last fetch. Call with data_mux held. ow_minutes_shift() is the number of
 *  minutes dropped. */
int ow_minutes_now(float *out);
int ow_minutes_shift(void);
extern ow_alert_t    ow_alert[OW_ALERTS];
extern uint8_t       ow_alert_n;
extern bool          ow_have;
extern volatile bool ow_key_missing;  /* no OpenWeather key stored (status page)   */

extern air_t         air_data;
extern pollen_t      pollen_data;
extern char          air_msg[80];
extern char          pollen_msg[96];

extern float         longitude;
extern float         latitude;
extern char          address[192];

/*----- page and radar state: single words, read without a lock ----------------------*/
extern volatile uint8_t page_current;
extern volatile bool    page_stale[PAGE_COUNT];
extern volatile bool    radar_rebake;        /* radar overlay (bars, footer) to be redrawn */

extern SemaphoreHandle_t radar_mux;
extern volatile int      radar_valid;
extern volatile int      radar_busy;         /* slot being decoded into, or -1 */
uint32_t radar_frame_gen(int k);              /* +1 each time slot k is overwritten */
extern volatile uint8_t  radar_shown;
extern volatile uint8_t  radar_state;
extern volatile bool     radar_stale;
extern volatile bool     radar_paused;
extern char              radar_msg[160];
extern int32_t           radar_lag_min;
extern uint32_t          radar_decode_ms;

/*  Frame `k` of the current radar set: its SCREEN_W x SCREEN_H index plane, one byte
 *  a pixel, and the 256-entry RGB565 palette those indices go through. NULL when
 *  there is no such frame. Call with radar_mux held and only for k < radar_valid -
 *  net_task decodes into the frames at and above that count.
 *
 *  Accessors rather than the frame array itself, so that the web server needs nothing
 *  of the radar's internals. */
const uint8_t  *radar_frame_pixels(int k);
const uint16_t *radar_frame_palette(int k);

/*----- requests the web server raises, and the tasks carry out ----------------------*/
extern volatile bool force_radar;      /* refetch the radar on net_task's next pass  */
extern volatile bool force_air;        /* ... and the air quality                    */
extern volatile bool force_pollen;     /* ... and the pollen file                    */
extern volatile bool force_elbe;       /* ... and the water level                    */

extern volatile bool clim_clear_req;   /* clear the climate history, on ui_task      */
extern volatile bool clim_save_req;    /* write its 24 h, before a restart           */

/*  Set for the length of a firmware upload. ui_task puts a notice on the panel and
 *  stops drawing; net_task stops fetching. Both are for the same reason: an update is
 *  several megabytes of flash writes, each of which stops the flash cache on both
 *  cores, and neither a redraw nor a TLS handshake is worth having compete with it. */
extern volatile bool ota_active;

/*  What the upload is, once its first bytes have shown it: OTA_APP, a firmware
 *  image for the other app slot, or OTA_FS, a new filesystem image (the icons,
 *  symbols and fonts). ui_task words its notice by it. */
enum { OTA_NONE = 0, OTA_APP = 1, OTA_FS = 2 };
extern volatile uint8_t ota_kind;

/*  Set by ui_task and net_task while they sit out an upload, cleared when they go
 *  back to work. A filesystem image is only written once both are set: either
 *  task may be in the middle of reading a bitmap or writing a file when ota_active
 *  goes up, and the filesystem is unmounted underneath them. */
extern volatile bool ui_parked;
extern volatile bool net_parked;

/*----- requests from other tasks, for MQTT and the web server ----------------------
 *  ui_task owns the panel, the touch state and the page that is showing, so nothing
 *  else switches the backlight or the page itself. A request is left here and
 *  ui_task carries it out on its next pass, within UI_POLL_MS. */
extern volatile int8_t remote_page_req;   /* a PAGE_* to show, or -1 for none          */
extern volatile int8_t backlight_req;     /* 1 = on, 0 = off, -1 = nothing asked       */
extern volatile bool   backlight_on;      /* what the backlight is doing now           */

/*----- the display in a browser, for a dashboard: web_mirror.cpp, switched on on the status
 *      page (cfg.mirror). Not there without a JPEG encoder ------------------------------*/
#ifndef SCREEN_MIRROR
  #if __has_include(<esp_jpeg_enc.h>)
    #define SCREEN_MIRROR 1
  #else
    #define SCREEN_MIRROR 0
  #endif
#endif
#if SCREEN_MIRROR
class WebServer;
void mirror_begin(WebServer &server, bool (*authorised)(void));   /* its routes; authorised()
                                             answers the request itself if it says no   */
void mirror_poll(void);                   /* from web_loop()                           */
bool mirror_watched(void);                /* somebody has asked for a picture just now */

/*  A finished contact from (x0, y0) to (x1, y1) that took `ms`, as a finger would make it
 *  (ui.cpp). False while the one before has not been carried out. */
bool ui_remote_touch(int x0, int y0, int x1, int y1, uint32_t ms);
#endif

/*  Somebody can see what is drawn: at the panel, or in a browser while the panel is dark. */
static inline bool ui_seen(void)
{
#if SCREEN_MIRROR
  if (mirror_watched()) return true;
#endif
  return backlight_on;
}

/*----- helpers the display and the web page both use, so they cannot disagree -------*/
/*  What opening a window would do, and for how long. CO2 decides when it is over
 *  a limit; below that, or without a CO2 figure (NAN), the humidities do - and
 *  then only when the room needs it: drying is advised above VENT_RH_HIGH, and
 *  below VENT_RH_LOW the advice is to keep it short. The duration follows the
 *  outdoor temperature (the usual Stosslueften guidance: 5 min at frost up to
 *  25 min in summer). See vent_eval() in vent.cpp. */
#define VENT_RH_HIGH   60.0f
#define VENT_RH_LOW    35.0f

typedef enum {
  VENT_NA = -1,        /* a reading is missing                         */
  VENT_NONE,           /* nothing to gain                              */
  VENT_DRY,            /* airing takes moisture out of a humid room    */
  VENT_CO2_WARN,       /* CO2 over the first limit                     */
  VENT_CO2_ALARM,      /* CO2 over the second limit                    */
  VENT_HUMIDIFIES,     /* humid room, and outside is wetter still      */
  VENT_ROOM_DRY,       /* the room is dry already: short bursts only   */
} vent_level_t;

typedef struct {
  vent_level_t level;
  uint8_t      minutes;    /* suggested burst, 0 when no airing is advised */
} vent_t;

vent_t      vent_eval(float t_in, float rh_in, float t_out, float rh_out, float co2 = NAN);
/*  The advice as one short line, e.g. "Lueften trocknet · 10 min". Writes into
 *  `buf` and returns it, so it is safe from any task. */
const char *vent_text(const vent_t &v, char *buf, size_t len);
/*  True when the advice is "open the window now" - what the start page flags. */
static inline bool vent_recommended(const vent_t &v)
{ return v.level == VENT_DRY || v.level == VENT_CO2_WARN || v.level == VENT_CO2_ALARM; }
const char *pressure_trend_text(float dp3);

/*  The aurora outlook for this moment (aurora.h), computed with the current cloud
 *  data and location. Takes data_mux itself. */
struct aurora_view_t;
bool aurora_compute(struct aurora_view_t *v);

float       clim_ch(const clim_sample_t *s, int ch);

/*----- the status web server, webserver.cpp -----------------------------------------*/

/*  Registers the routes, starts the server and announces it over mDNS as
 *  PANEL_HOSTNAME.local. Call once WiFi is up. */
void web_begin(void);

/*  One pass of the server: call it from loop(). Returns at once when no request is
 *  pending. Also carries out a restart that a handler asked for, once the reply to
 *  that request has had time to leave. */
void web_loop(void);

/*  Asks for a restart `ms` from now, which web_loop() then carries out. For the
 *  web handlers, and for anything else that wants the display restarted cleanly
 *  from the task that is allowed to do it. */
void web_restart_in(uint32_t ms, const char *why);

/*  millis() for a time stamp whose 0 means "none": now or 1 ms ago, never 0 and never ahead.
 *  A stamp that is 1 ms ahead makes `millis() - stamp` four billion, long over any limit. */
static inline uint32_t stamp_ms(void) { return (millis() - 1) | 1; }

/*  Every restart the firmware wants goes through here: the next start's log then says why,
 *  also when the RTC watchdog had to finish it (main.cpp). `why` is a word or two, at most
 *  31 characters, and nothing private. */
void restart_now(const char *why);
/*  Whether this start came from such a restart. */
bool restart_was_wanted(void);

/*  The chip's temperature now and at the start, in degC, and the running check of the
 *  PSRAM at 120 MHz (psram_watch.h): how often, and how many words were wrong. checks is
 *  -1 where that check does not run. From one task only (ui_task). */
typedef struct {
  float    t, t_boot;
  int32_t  checks;
  uint32_t errors;
} chip_info_t;
void chip_info(chip_info_t *out);

/*  The clocks in MHz as the chip runs, read from its registers and not from the build's
 *  configuration. */
typedef struct {
  uint32_t cpu, flash, psram;
} clock_info_t;
void clock_info(clock_info_t *out);

#endif /* APP_H */

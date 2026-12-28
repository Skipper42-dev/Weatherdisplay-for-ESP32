/*======================================================================================
 *  Weatherdisplay for ESP32 — a weather display on the ESP32-S3 and the ESP32-P4
 *
 *  Panel : one of six boards, chosen by the PlatformIO environment through the PANEL_*
 *          macro (include/panel.h, include/panel_geom.h), drawn by LVGL:
 *            480 x 320  ILI9488, 8-bit i80 through LCD_CAM + GDMA, FT6236 touch
 *            800 x 480  ST7262 RGB (Waveshare ESP32-S3-Touch-LCD-5),  GT911 touch
 *            800 x 480  RGB (Waveshare ESP32-S3-Touch-LCD-7C), GT911 touch; BOARD_LCD_7C
 *            800 x 480  SC7277 RGB (Elecrow CrowPanel Advance 7"), GT911; BOARD_CROWPANEL7
 *           1024 x 600  ST7262 RGB (Waveshare ESP32-S3-Touch-LCD-5B), GT911 touch
 *           1024 x 600  EK79007 MIPI DSI (Elecrow CrowPanel Advanced 7", ESP32-P4), GT911
 *          Every size follows SCREEN_W / SCREEN_H; only the panel drivers (panel*.*) and a
 *          log line or a self-test here and in ui.cpp ask which panel it is.
 *
 *  Pages : weather, rain radar, hourly forecast, water level and aircraft in a row;
 *          indoor climate above and air quality and pollen below the weather page
 *          (ui.cpp). A swipe slides the neighbour in, a tap switches the view within a
 *          page. Every page but the first can be switched off.
 *
 *  Tasks : ui_task   core 1, prio 5  touch, every draw, the sensors     (ui.cpp)
 *          net_task  core 1, prio 4  every fetch and the radar decodes  (net_task.cpp)
 *          loop()    core 1, prio 1  the status web server and its API (webserver.cpp)
 *          All three share core 1 on purpose; see UI_CORE / NET_CORE below.
 *
 *  Files : main.cpp        boot, the system-level settings below, the watchdog
 *          settings.cpp, location_cache.cpp, climate_log.cpp   what survives a restart
 *          wifi_portal.cpp the WiFi and its setup portal
 *          secret_store.cpp, key_check.cpp   the encrypted keys, and trying a new one
 *
 *          ui.cpp          navigation, touch, ui_task; the only user of the panel
 *          page_*.cpp      the pages; vent.cpp, aurora_ui.cpp, outlook_ui.cpp, info_ui.cpp,
 *                          sky.cpp, nina_ui.cpp the popups (ui.h)
 *          lv_ui.cpp       LVGL screens and labels in this firmware's style; gfx.cpp the rest
 *                          of the toolkit (draw.h)
 *          lv_paint.cpp    the painter the pages draw with, in LVGL's draw events
 *          lv_assets.cpp, lv_port.cpp   the image cache, and LVGL on this hardware
 *          panel.cpp       the glass: esp_lcd drivers in panel_rgb.h, panel_ili9488.h and
 *                          panel_dsi.h; accel.cpp the P4's 2D units
 *
 *          net_task.cpp    the fetch schedule; openweather.cpp, radar.cpp,
 *                          airquality.cpp, elbe.cpp, aurora.cpp, satellites.cpp,
 *                          flights.cpp, nina.cpp the sources; net_get.cpp how most
 *                          of them fetch
 *          sensors.cpp     the indoor sensor (SCD4x or BME280)
 *          webserver.cpp   status page, settings, firmware upload (app.h)
 *          mqtt.cpp        Home Assistant
 *
 *  Supply: (the ILI9488 build) the panel's 3.3 V needs decoupling AT THE PANEL.
 *          Contact resistance in the harness dropped 70-200 mV with the panel's
 *          content-dependent current, which walked VCOM around and showed as a
 *          shimmer. Fixed in hardware with 100 nF + 22 uF + 100 uF at the display
 *          connector and a TLV1117LV33. If flicker ever returns, measure at the
 *          connector before changing anything here.
 *====================================================================================*/

#include <Arduino.h>
#include <WiFi.h>
#include "net_get.h"
#include "psram_json.h"
#include "tls.h"               /* TLS_HTTP_SCHEME          */
#include <LittleFS.h>
#include <esp_partition.h>
#include <esp_heap_caps.h>
#include <esp_system.h>        /* esp_reset_reason()       */
#include <esp_task_wdt.h>      /* the task watchdog        */
#include <esp_sntp.h>          /* sntp_get_sync_status()   */
#ifdef CONFIG_IDF_TARGET_ESP32S3
#include <soc/spi_mem_reg.h>   /* the PSRAM's clock        */
#endif
#include <sys/time.h>
#include <mbedtls/platform.h>  /* mbedtls_platform_set_calloc_free() */
#include "ui.h"
#include "test_build.h"
#include "radar.h"
#include "climate_log.h"
#include "elbe.h"
#include "flights.h"
#include "nina.h"
#include "aurora.h"
#include "satellites.h"
#include "mqtt.h"
#include "wifi_portal.h"
#include "wifi_watch.h"
#include "location_cache.h"
#include "logring.h"
#include "psram_watch.h"
#include "secret_store.h"
#include "key_check.h"

/*----- WiFi provisioning ----------------------------------------------------------------
 *  Credentials live in NVS (the password encrypted). When none are stored, or the stored
 *  network cannot be reached, the display raises this access point and serves a
 *  captive portal; its name and password are shown on screen. PORTAL_AP_PASS must
 *  be at least 8 characters, or "" for an open AP. */
#define PORTAL_AP_SSID          "Wetterdisplay-Setup"
#define PORTAL_AP_PASS          "wetter1234"
#define WIFI_CONNECT_TIMEOUT_MS 20000

/*  How long a stored position stays good. The position is also measured again when
 *  the WiFi network's name changes, which covers moving the display. */
#define LOC_REFRESH_DAYS        30

#define GEOCODE_BUF_MAX         (128 * 1024)   /* Google's list of addresses, about 15 kB */

/*----- shared state -------------------------------------------------------------------------
 *  data_mux guards the OpenWeather blocks, air and pollen, the water level and the
 *  aurora data. net_task takes it to commit, ui_task for the length of a data
 *  page's redraw, loop() while it serialises a reply - all briefly, never nested
 *  with radar_mux, and /api/status releases it before writing to the socket. The
 *  weather page's single floats are read without it: a torn float is invisible
 *  for one frame. The climate log is ui_task's and is not covered. */
SemaphoreHandle_t data_mux = NULL;

float         longitude;
float         latitude;
char          address[192];

volatile bool init_done = false;
TaskHandle_t  ui_handle = NULL;

/*  Task stacks (UI_STACK, NET_STACK in tasks.h) are internal SRAM, the same scarce
 *  memory the bounce buffers and the PNG decoder use. The OpenWeather summary logs how
 *  much of each has never been touched. */

/*  WHICH CORE EACH TASK RUNS ON - not a free choice on an RGB build.
 *
 *  The bounce-buffer refill of the RGB panel is a GDMA interrupt on the core that
 *  created the panel: setup(), core 1. What it can lose to is the OTHER core
 *  issuing a long run of cache-missing PSRAM writes - interrupt priority does not
 *  arbitrate the memory path between two cores. With net_task (and its decodes)
 *  on core 1 as well, the ISR simply preempts the decode mid-burst. Confirmed on
 *  the 800 x 480 panel: with net_task on core 0 a web request left horizontal lines
 *  and a shifted picture; on core 1 the picture is stable. A decode takes about
 *  10 % longer, which does not matter. WiFi and lwIP stay on core 0 either way.
 *
 *  On the P4 no interrupt copies pixels, so net_task could have core 0. Not before it has
 *  been measured: the tasks have never run at the same time. */
#define UI_CORE     1
#define NET_CORE    1

/*--------------------------------------------------------------------------------------
 *  Where mbedtls gets its memory
 *
 *  ESP-IDF's default takes every mbedtls allocation out of internal DRAM. One TLS
 *  connection wants an input buffer of 16384 + ~317 bytes in ONE contiguous piece, a 4 kB
 *  output buffer, a handshake struct, and - with ESP-IDF 6, whose crypto is TF-PSA-Crypto -
 *  many requests of 1 to 4 kB. The RGB builds do not have that to spare: the two bounce
 *  buffers take 32 to 40 kB, the PNG decoder 50 kB, the two task stacks 20 kB. With mbedtls
 *  on DRAM every radar frame failed with MBEDTLS_ERR_SSL_ALLOC_FAILED (-0x7F00), and with
 *  only the requests from 4 kB up in PSRAM a handshake during a status page transfer did
 *  with PSA_ERROR_INSUFFICIENT_MEMORY (-141).
 *
 *  mbedtls reaches its allocator through function pointers, which
 *  mbedtls_platform_set_calloc_free() replaces at runtime. So whatever is
 *  TLS_PSRAM_THRESHOLD bytes or more goes to PSRAM. What is smaller stays in DRAM: the
 *  bulk of the handshake's bookkeeping, and WPA2's requests, which come through the same
 *  mbedtls. Espressif's own option, MBEDTLS_EXTERNAL_MEM_ALLOC, moves even those, and the
 *  precompiled ESP-IDF of the *_stock environments has no options to set.
 *
 *  PSRAM bandwidth is not a concern here, unlike for the PNG decoder (see radar.cpp):
 *  these buffers are written and read once per TLS record at network speed, a few
 *  hundred kB/s against the scanout's 24 MB/s.
 *------------------------------------------------------------------------------------*/
#define TLS_PSRAM_THRESHOLD   1024   /* bytes; below this, stay in DRAM */

static void *tls_calloc(size_t n, size_t sz)
{
  /*  calloc() semantics: the result must be zeroed. heap_caps_calloc() does that;
   *  heap_caps_malloc() would not, and mbedtls relies on it. */
  if ((size_t)n * sz >= TLS_PSRAM_THRESHOLD) {
    void *p = heap_caps_calloc(n, sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) return p;
    /*  PSRAM shortage falls through rather than failing the handshake outright. */
  }
  return heap_caps_calloc(n, sz, CAP_DRAM8);
}

static void tls_free(void *p)
{
  /*  heap_caps_free() takes a pointer from either pool, so a buffer allocated by
   *  the previous allocator before this one was installed still frees correctly. */
  heap_caps_free(p);
}

/*--------------------------------------------------------------------------------------
 *  What the PSRAM interface actually is, and what it actually delivers
 *
 *  The mode is not a property of the module's name, it is whatever the driver
 *  programmed. esp_psram_impl_octal.c sets SPI_MEM_SPI_SMEM_DDR_EN together with
 *  SCMD_OCT / SADDR_OCT / SDOUT_OCT / SDIN_OCT, so an OCTAL part runs eight lanes on
 *  BOTH clock edges - DDR. The quad driver sets no DDR bit at all, so a quad part is
 *  four lanes, one edge. Hence 2 bytes per clock octal against 0.5 quad: 160 MB/s
 *  versus 40 MB/s at 80 MHz.
 *
 *  Those are ceilings for the bus and nothing more. What a CPU gets out of PSRAM is
 *  set by cache-line fills, read latency and a single-port controller shared by two
 *  cores, and it is a large fraction below the ceiling. Since the question that
 *  matters is "how much room is there above the ~24 MB/s the scanout already takes",
 *  the ceiling is the wrong number to reason from - so psram_bench() measures the
 *  three patterns that matter instead:
 *
 *    read      32-bit loads from PSRAM          what the bounce-refill ISR does
 *    ps -> dram  memcpy out of PSRAM            the refill again, as it really runs
 *    dram -> ps  memcpy into PSRAM              what a radar decode does per line
 *
 *  It runs after the panel is live, so every figure already includes the scanout
 *  competing for the same controller. That is the point: an idle-bus number would
 *  flatter it and answer a question nobody is asking.
 *
 *  MEASURED, 1024x600 at 16 MHz pclk, 32-byte data cache lines:
 *
 *      8 lanes DDR at 80 MHz                     160 MB/s on paper
 *      read (32-bit loads)                        27.8 MB/s
 *      ps -> dram (16 kB memcpy bursts)           26.0 MB/s
 *      dram -> ps (16 kB memcpy bursts)           18.5 MB/s
 *      scanout running throughout                 22   MB/s
 *
 *  So about 48 MB/s of aggregate, under a third of the signalling rate. The loss is
 *  per-miss overhead: a 32-byte cache line costs roughly 46 clocks of which 16 carry
 *  data - command, address, ~10 dummy clocks of read latency, and a CPU that stalls
 *  on each miss instead of overlapping them. Writes are the worse direction because
 *  the cache is write-allocate, so a store to a non-resident line pays a fill and a
 *  later writeback. A single CPU stream tops out near 27 MB/s whatever the scanout
 *  is doing, which says the ceiling is miss latency rather than a full bus.
 *
 *  Off by default: it hammers PSRAM for a few tens of ms while the panel scans out, a
 *  visible disturbance at boot. The main environments have 64-byte lines now and the -7C
 *  a faster PSRAM, so their figures are higher; to measure them add -DPSRAM_BENCH=1 to the
 *  environment's build_flags for one run.
 *------------------------------------------------------------------------------------*/
#ifndef PSRAM_BENCH
#define PSRAM_BENCH   0
#endif

#if PSRAM_BENCH
#ifdef CONFIG_SPIRAM_MODE_OCT
  #define PSRAM_LANES  8
  #define PSRAM_DDR    1
#else
  #define PSRAM_LANES  4
  #define PSRAM_DDR    0          /* the quad driver programmes no DDR bit */
#endif

#if   defined(CONFIG_SPIRAM_SPEED_120M)
  #define PSRAM_MHZ  120
#elif defined(CONFIG_SPIRAM_SPEED_80M)
  #define PSRAM_MHZ   80
#elif defined(CONFIG_SPIRAM_SPEED_40M)
  #define PSRAM_MHZ   40
#elif defined(CONFIG_SPIRAM_SPEED_26M)
  #define PSRAM_MHZ   26
#elif defined(CONFIG_SPIRAM_SPEED_20M)
  #define PSRAM_MHZ   20
#else
  #define PSRAM_MHZ    0          /* unknown: the log says so rather than guessing */
#endif

/*  bytes/s = lanes/8 * edges * Hz */
#define PSRAM_PEAK_MBPS  ((PSRAM_LANES / 8.0f) * (PSRAM_DDR ? 2 : 1) * PSRAM_MHZ)
#endif

/*--------------------------------------------------------------------------------------
 *  The task watchdog
 *
 *  Without one, a task that hangs leaves a display that looks alive and is not: the
 *  panel keeps showing its last picture, the clock stops, and nothing recovers until
 *  somebody notices. ui_task and net_task each subscribe to ESP-IDF's task watchdog
 *  and feed it once a pass; if either goes WDT_TIMEOUT_S without feeding, the chip
 *  panics and restarts. The next boot's log then says "task watchdog" as the reset
 *  reason and the RTC counters say which of the two had stopped.
 *
 *  THE TIMEOUT IS LONG ON PURPOSE. It has to exceed the longest thing a healthy task
 *  does between two feeds, and for net_task that is one network request: the connect, the
 *  TLS handshake and the wait for a slow server's answer can take close to a minute
 *  (radar.cpp). So net_task feeds between requests - once per radar frame, not once per
 *  cycle. Three minutes of frozen display before a restart is still far better than
 *  frozen until morning.
 *
 *  The idle tasks are deliberately NOT watched: this firmware runs three tasks on
 *  core 1 on purpose, and a radar decode keeping that core busy is not a fault.
 *  loop() is not subscribed either - a firmware upload legitimately keeps it busy.
 *
 *  A failure to set it up is logged and otherwise harmless - wdt_feed() on a task that
 *  never subscribed does nothing.
 *------------------------------------------------------------------------------------*/
#define WDT_TIMEOUT_S   180

static void wdt_begin(void)
{
  esp_task_wdt_config_t c = {};
  c.timeout_ms     = (uint32_t)WDT_TIMEOUT_S * 1000u;
  c.idle_core_mask = 0;
  c.trigger_panic  = true;
  /*  The Arduino core has usually initialised it already, in which case it has to
   *  be reconfigured rather than initialised again. */
  esp_err_t err = esp_task_wdt_reconfigure(&c);
  if (err != ESP_OK) err = esp_task_wdt_init(&c);
  Log.printf("watchdog: %s, %d s, covering ui_task and net_task\n",
             err == ESP_OK ? "armed" : "COULD NOT BE SET UP", (int)WDT_TIMEOUT_S);
}

/*  Called by a task once, when it starts its real work ... */
void wdt_join(void)
{
  esp_task_wdt_add(NULL);
}

/*  ... and then at least once every WDT_TIMEOUT_S. */
void wdt_feed(void)
{
  esp_task_wdt_reset();
}

/*--------------------------------------------------------------------------------------
 *  A few words that survive a reset but NOT a power cycle
 *
 *  The reset reason alone does not tell a pressed reset button from a supply that failed:
 *  both can read "power-on". So memory has to. RTC_NOINIT_ATTR data lives in the RTC
 *  domain and is deliberately NOT cleared at startup. It survives a software reset, the EN
 *  pin, a watchdog and a panic, but not the RTC domain losing power. So on the next boot:
 *
 *    magic intact  -> the chip was RESET. The counters are from the session that
 *                     stopped, so they also say how long it had been up and whether
 *                     both tasks were still running when it went.
 *    magic gone    -> the RTC domain lost power. A genuine power-on, a supply dip
 *                     deep enough to drop the RTC rail, or the first boot after a
 *                     flash.
 *
 *  If one of the two tick counters stopped long before the other, that task died rather
 *  than the chip.
 *------------------------------------------------------------------------------------*/
#define RTC_HB_MAGIC   0x5733B007u

/*  Why the firmware restarted itself. esp_restart() arms the RTC watchdog for a second as a
 *  safety net, and now and then that has to finish the restart: the next start then reads
 *  "some other watchdog", as after a fault. So restart_now() leaves the reason here, with a
 *  magic of its own, and the next start takes it out again. */
#define RTC_WHY_MAGIC  0x5733B0E5u
RTC_NOINIT_ATTR static uint32_t rtc_why_magic;
RTC_NOINIT_ATTR static char     rtc_why[32];
static bool boot_wanted = false;

RTC_NOINIT_ATTR static uint32_t rtc_magic;
RTC_NOINIT_ATTR static uint32_t rtc_boots;
RTC_NOINIT_ATTR uint32_t        rtc_uptime_s;
RTC_NOINIT_ATTR uint32_t        rtc_ui_ticks;
RTC_NOINIT_ATTR uint32_t        rtc_net_ticks;

void restart_now(const char *why)
{
  strlcpy(rtc_why, why, sizeof(rtc_why));
  rtc_why_magic = RTC_WHY_MAGIC;
  esp_restart();
}

bool restart_was_wanted(void)
{
  return boot_wanted;
}

static void restart_report(esp_reset_reason_t r)
{
  boot_wanted = r == ESP_RST_SW;
  if (rtc_why_magic != RTC_WHY_MAGIC) return;
  rtc_why_magic = 0;
  rtc_why[sizeof(rtc_why) - 1] = '\0';
  boot_wanted = true;
  Log.printf("restart wanted: %s%s\n", rtc_why,
             r == ESP_RST_SW  ? "" :
             r == ESP_RST_WDT ? " (finished by the RTC watchdog, no fault)" :
                                " (but the chip was reset by something else, see above)");
}

static void rtc_heartbeat_report(void)
{
  if (rtc_magic == RTC_HB_MAGIC) {
    Log.printf("previous session: boot #%lu, up %lu s, ui %lu ticks, net %lu ticks\n",
               (unsigned long)rtc_boots, (unsigned long)rtc_uptime_s,
               (unsigned long)rtc_ui_ticks, (unsigned long)rtc_net_ticks);
    Log.println("previous session: RTC memory SURVIVED, so the chip was reset rather "
                "than power-cycled");
    rtc_boots++;
  } else {
    Log.println("previous session: RTC memory was lost, so the RTC domain lost power "
                "- a real power-on, a supply dip, or the first boot after flashing");
    rtc_magic = RTC_HB_MAGIC;
    rtc_boots = 1;
  }
  rtc_uptime_s  = 0;
  rtc_ui_ticks  = 0;
  rtc_net_ticks = 0;
}

#if PSRAM_BENCH
/*  Measures the three access patterns described above, with the panel already
 *  scanning out, so the figures are what is available in service. The DRAM side is
 *  a 16 kB buffer, close to what the refill ISR moves per burst. */
static void psram_bench(void)
{
  const size_t chunk = 16u * 1024u;
  size_t       n     = (size_t)SCREEN_W * SCREEN_H * 2;   /* one page buffer */
  if (n > 512u * 1024u) n = 512u * 1024u;
  n -= n % chunk;

  uint8_t *ps = (uint8_t *)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  uint8_t *dr = (uint8_t *)heap_caps_malloc(chunk, CAP_DRAM8);
  if (!ps || !dr) {
    Log.println("psram bench: skipped (no scratch)");
    heap_caps_free(ps);
    heap_caps_free(dr);
    return;
  }

  if (PSRAM_MHZ)
    Log.printf("PSRAM interface: %d lanes %s at %d MHz -> %.0f MB/s peak\n",
               (int)PSRAM_LANES, PSRAM_DDR ? "DDR (both clock edges)" : "SDR",
               (int)PSRAM_MHZ, (double)PSRAM_PEAK_MBPS);
  else
    Log.printf("PSRAM interface: %d lanes %s, clock not known at compile time\n",
               (int)PSRAM_LANES, PSRAM_DDR ? "DDR (both clock edges)" : "SDR");

  /*  1. 32-bit loads straight out of PSRAM. volatile so it cannot be optimised away. */
  uint32_t t0 = micros();
  {
    volatile uint32_t sink = 0;
    for (size_t i = 0; i < n; i += 4) sink += *(volatile uint32_t *)(ps + i);
    (void)sink;
  }
  uint32_t t_rd = micros() - t0;

  /*  2. and 3. the two memcpy directions, in refill-sized bursts. */
  t0 = micros();
  for (size_t off = 0; off < n; off += chunk) memcpy(dr, ps + off, chunk);
  uint32_t t_out = micros() - t0;

  t0 = micros();
  for (size_t off = 0; off < n; off += chunk) memcpy(ps + off, dr, chunk);
  uint32_t t_in = micros() - t0;

  heap_caps_free(dr);
  heap_caps_free(ps);

  const double mb = (double)n / (1024.0 * 1024.0);
  Log.printf("psram bench: read %.1f MB/s, ps->dram %.1f MB/s, dram->ps %.1f MB/s "
             "(%u kB each, panel scanning out)\n",
             mb / (t_rd  / 1e6), mb / (t_out / 1e6), mb / (t_in / 1e6),
             (unsigned)(n / 1024));
  /*  Compare with the "RGB refill" line of panel_report(): that share is taken
   *  continuously, and the rest is what a decode or a page push can use. */
}
#endif

/*  WHY THE CHIP STARTED, printed as the first thing in the log.
 *
 *  ESP_RST_USB is the one to know about. The ESP32-S3's USB-Serial-JTAG can reset the
 *  chip from the host's DTR and RTS lines - that is how esptool reboots a board over
 *  native USB - and a terminal program that drops those lines when it closes the port asks
 *  for the same reset by accident. Depending on the order it drops them, the chip can come
 *  back in DOWNLOAD MODE, where it sits waiting for esptool: display dark, nothing
 *  running, until something resets it again. From the outside that is indistinguishable
 *  from a hang, and nothing in the firmware can prevent it. */
static const char *reset_reason_name(esp_reset_reason_t r)
{
  switch (r) {
    case ESP_RST_POWERON:    return "power-on";
    case ESP_RST_EXT:        return "external reset pin";
    case ESP_RST_SW:         return "esp_restart()";
    case ESP_RST_PANIC:      return "PANIC - exception or assert";
    case ESP_RST_INT_WDT:    return "interrupt watchdog";
    case ESP_RST_TASK_WDT:   return "task watchdog";
    case ESP_RST_WDT:        return "some other watchdog";
    case ESP_RST_DEEPSLEEP:  return "woke from deep sleep";
    case ESP_RST_BROWNOUT:   return "brownout - supply sagged";
    case ESP_RST_SDIO:       return "SDIO";
    case ESP_RST_USB:        return "USB PERIPHERAL - the host's DTR/RTS reset the chip";
    case ESP_RST_JTAG:       return "JTAG";
    case ESP_RST_EFUSE:      return "eFuse error";
    case ESP_RST_PWR_GLITCH: return "power glitch";
    case ESP_RST_CPU_LOCKUP: return "CPU lockup - double exception";
    default:                 return "unknown";
  }
}

/*  With the running check its last reading, at most 30 s old: the conversion runs with the
 *  interrupts of its core off, and that task is on core 0, away from the panel's refill
 *  interrupt. Without it the sensor is read here, every 10 s at most. */
static float chip_t_boot = NAN;

void chip_info(chip_info_t *out)
{
#ifdef PSRAM_WATCH_BYTES
  if (psram_watch_buf) {
    out->t      = psram_watch_t;
    out->t_boot = psram_watch_t_boot;
    out->checks = (int32_t)psram_watch_checks;
    out->errors = psram_watch_errors;
    return;
  }
#endif
  static float    t  = NAN;
  static uint32_t at = 0;
  if (isnan(t) || millis() - at >= 10000) {
    t  = temperatureRead();
    at = millis();
  }
  out->t      = t;
  out->t_boot = chip_t_boot;
  out->checks = -1;
  out->errors = 0;
}

/*  Flash and PSRAM hang on one controller, SPI0, with one source clock (80, 120, 160 or
 *  240 MHz) and a divider each. The core knows source and flash; the PSRAM's divider is in
 *  SPI_MEM_SRAM_CLK_REG. The 120 or 80 MHz are the clock itself, the octal PSRAM moves data
 *  on both of its edges. */
void clock_info(clock_info_t *out)
{
  out->cpu   = getCpuFrequencyMhz();
  out->flash = ESP.getFlashFrequencyMHz();
#ifdef CONFIG_IDF_TARGET_ESP32S3
  const uint32_t r = REG_READ(SPI_MEM_SRAM_CLK_REG(0));
  out->psram = ESP.getFlashSourceFrequencyMHz() /
               (r & SPI_MEM_SCLK_EQU_SYSCLK ? 1 : ((r >> SPI_MEM_SCLKCNT_N_S) & SPI_MEM_SCLKCNT_N) + 1);
#else
  out->psram = CONFIG_SPIRAM_SPEED;
#endif
}

/*--------------------------------------------------------------------------------------
 *  setup
 *------------------------------------------------------------------------------------*/

#define LOC_WIFI_MAX  40           /* networks sent to Google, the strongest first       */

/*  Asks Google's Geolocation API where the WiFi networks around are. With fewer than two
 *  that it knows it answers from the internet address, which is right to a town at best and
 *  still nearer than Hamburg. Costs one scan, about 3 s. Neither the networks nor the
 *  position nor the URL, which carries the key, are logged here. */
static bool wifi_position(const char *key, float *lat, float *lon)
{
  String body;
  {
    PSRAM_DOC(q);
    JsonArray aps = q["wifiAccessPoints"].to<JsonArray>();
    const int n   = min((int)WiFi.scanNetworks(), LOC_WIFI_MAX);       /* < 0: it failed */
    for (int i = 0; i < n; i++) {
      JsonObject a = aps.add<JsonObject>();
      a["macAddress"]     = WiFi.BSSIDstr(i);
      a["signalStrength"] = WiFi.RSSI(i);
      a["channel"]        = WiFi.channel(i);
    }
    WiFi.scanDelete();
    Log.printf("position: %d WiFi networks for Google\n", max(n, 0));
    serializeJson(q, body);
  }

  char     url[224], err[64];
  NetReply r;
  NetGet   g = { "geoloc", 2048, 10000 };
  g.post     = body.c_str();
  snprintf(url, sizeof(url), "https://www.googleapis.com/geolocation/v1/geolocate?key=%s", key);
  const bool ok = net_get(g, url, r, err, sizeof(err));
  sec_wipe(url, sizeof(url));
  if (!ok) {
    Log.printf("position: Google: %s\n", err);
    return false;
  }

  PSRAM_DOC(d);
  const DeserializationError e = deserializeJson(d, (const char *)r.data, r.len);
  *lat = d["location"]["lat"] | 0.0f;
  *lon = d["location"]["lng"] | 0.0f;
  if (e || (fabsf(*lat) < 0.001f && fabsf(*lon) < 0.001f)) {
    Log.printf("position: Google's reply is unusable (%s)\n", e ? e.c_str() : "no position");
    return false;
  }
  Log.printf("position: measured, to %.0f m\n", d["accuracy"] | 0.0);
  return true;
}

/*  Where the display stands: a stored position when it is recent and was taken on
 *  this WiFi, otherwise Google's WiFi geolocation and its geocoder for the caption.
 *  Only a complete answer - position and caption - is stored. Without a Google key
 *  (status page, "Zugangsdaten") nothing is measured: a stored position is used
 *  however old it is, and otherwise Hamburg. */
static void position_begin(void)
{
  boot_line(3, "Get position...");
  strlcpy(address, "Hamburg", sizeof(address));

  char gkey[SEC_VALUE_MAX + 1];
  const bool have_key = sec_get(SEC_GOOGLE, gkey, sizeof(gkey));

  const String   ssid_now   = WiFi.SSID();
  const uint32_t now_unix   = (uint32_t)time(NULL);
  loc_cache_t    cached;
  const bool     have_cache = loc_cache_load(&cached);
  const char    *cache_why  = "";
  const bool     use_cache  = loc_cache_usable(have_cache ? &cached : NULL,
                                               ssid_now.c_str(), now_unix,
                                               LOC_REFRESH_DAYS * 86400UL, &cache_why);
  bool measured = false;

  if (have_cache) {
    Log.printf("position: stored %.4f,%.4f on \"%s\"", cached.lat, cached.lon, cached.ssid);
    if (cached.when && now_unix > cached.when)
      Log.printf(", %lu days old", (unsigned long)((now_unix - cached.when) / 86400UL));
    Log.println();
  }
  if (!have_key) {
    Log.printf("position: no Google key stored - %s\n",
               have_cache ? "using the stored position, however old" : "using Hamburg");
    if (have_cache) {
      latitude  = (float)cached.lat;
      longitude = (float)cached.lon;
      if (cached.address[0]) strlcpy(address, cached.address, sizeof(address));
    }
    else {
      latitude  = FALLBACK_LAT;
      longitude = FALLBACK_LON;
    }
    radar_lat = latitude;
    radar_lon = longitude;
    boot_status(3, "no Google key");
    boot_line(4, "Get location...");
    boot_status(4, address);
    return;
  }
  Log.printf("position: %s -> %s\n", cache_why, use_cache ? "reusing it" : "measuring again");

  if (use_cache) {
    latitude  = (float)cached.lat;
    longitude = (float)cached.lon;
    if (cached.address[0]) strlcpy(address, cached.address, sizeof(address));
    boot_status(3, "stored");
  }
  else {
    measured = wifi_position(gkey, &latitude, &longitude);
    if (!measured) {
      /*  A stale fix from this very desk beats the middle of Hamburg. */
      if (have_cache) {
        Log.println("Geolocation failed, falling back to the stored position");
        latitude  = (float)cached.lat;
        longitude = (float)cached.lon;
        if (cached.address[0]) strlcpy(address, cached.address, sizeof(address));
      }
      else {
        Log.println("Geolocation failed, falling back to Hamburg");
        latitude  = FALLBACK_LAT;
        longitude = FALLBACK_LON;
      }
    }
  }
  radar_lat = latitude;
  radar_lon = longitude;

  char s[96];
  Log.printf("Lat %f  Lon %f\n", latitude, longitude);
  snprintf(s, sizeof(s), "Lat:%.4f  Lon:%.4f", latitude, longitude);
  boot_status(3, s);

  /*----- the caption, by reverse geocoding ---------------------------------------------*/
  boot_line(4, "Get location...");
  bool geocoded = false;

  if (use_cache) {
    boot_status(4, "stored");
  }
  else {
    char     url[224], err[64];
    NetReply r;
    snprintf(url, sizeof(url),
             "https://maps.googleapis.com/maps/api/geocode/json?latlng=%f,%f&language=%s&key=%s",
             (double)latitude, (double)longitude, L("de", "en"), gkey);
    if (net_get({ "geocode", GEOCODE_BUF_MAX, 10000 }, url, r, err, sizeof(err))) {
      PSRAM_DOC(filter);
      PSRAM_DOC(doc);
      filter["results"][0]["formatted_address"] = true;
      DeserializationError e = deserializeJson(doc, (const char *)r.data, r.len,
                                               DeserializationOption::Filter(filter));
      const char *got = doc["results"][0]["formatted_address"] | "";
      if (e) Log.printf("Geocode JSON error: %s\n", e.c_str());
      else if (*got) {
        strlcpy(address, got, sizeof(address));
        geocoded = true;
      }
    }
    else {
      Log.printf("Geocode: %s\n", err);
    }
    sec_wipe(url, sizeof(url));
    boot_status(4, address);
  }
  sec_wipe(gkey, sizeof(gkey));

  /*  A transient geocode failure must not bake a wrong caption into NVS for a month. */
  if (measured && geocoded) {
    if (loc_cache_store(ssid_now.c_str(), latitude, longitude, address, now_unix))
      Log.printf("position: stored for \"%s\", next refresh in %d days\n",
                 ssid_now.c_str(), LOC_REFRESH_DAYS);
  }
  else if (measured) {
    Log.println("position: geocode failed, not storing - will retry next boot");
  }
}

/*  The OpenWeather URLs, from the position and the stored key. The air-pollution
 *  endpoint takes the same key as the forecast. Neither URL is ever logged: both
 *  contain the key. With TLS_VERIFY both go over HTTPS (tls.h). Called from setup()
 *  and, after a new key has been stored, from net_task - the only reader of both. */
void urls_build(void)
{
  char key[SEC_VALUE_MAX + 1];

  if (!sec_get(SEC_OW, key, sizeof(key))) {
    ow_url[0]  = '\0';
    air_url[0] = '\0';
    ow_key_missing = true;
    Log.println("OW: no OpenWeather key stored - enter it on the status page");
    return;
  }
  snprintf(ow_url, sizeof(ow_url),
           TLS_HTTP_SCHEME "api.openweathermap.org/data/3.0/onecall"
           "?lat=%f&lon=%f&lang=%s&units=metric&appid=%s",
           (double)latitude, (double)longitude, L("de", "en"), key);
  snprintf(air_url, sizeof(air_url),
           TLS_HTTP_SCHEME "api.openweathermap.org/data/2.5/air_pollution?lat=%.4f&lon=%.4f&appid=%s",
           (double)latitude, (double)longitude, key);
  sec_wipe(key, sizeof(key));
  ow_key_missing = false;
  Log.println("OW: forecast and air-pollution endpoints built from the stored key");
}

/*  The boot log's memory and framework summary. */
static void log_memory(void)
{
  Log.printf("Total heap : %lu\n", (unsigned long)ESP.getHeapSize());
  /*  ESP.getFreeHeap() also counts leftover IRAM, which malloc() cannot use; every
   *  figure in this log is dram_free() / dram_largest() instead (app.h). */
  Log.printf("Free DRAM  : %lu (largest single block %lu)\n",
             (unsigned long)dram_free(), (unsigned long)dram_largest());
  Log.printf("             + %lu of IRAM that malloc() cannot reach\n",
             (unsigned long)(ESP.getFreeHeap() - dram_free()));
  Log.printf("Total PSRAM: %lu\n", (unsigned long)ESP.getPsramSize());
  Log.printf("Free PSRAM : %lu\n", (unsigned long)ESP.getFreePsram());

  /*  What the framework libraries were built with - compile-time options of the
   *  framework, not of this project, so this line is how to tell that a custom
   *  sdkconfig really took effect. */
#ifdef CONFIG_SPIRAM_SPEED
  const int fw_psram_mhz = CONFIG_SPIRAM_SPEED;
#else
  const int fw_psram_mhz = 0;
#endif
#if defined(CONFIG_SPIRAM_FETCH_INSTRUCTIONS) && defined(CONFIG_SPIRAM_RODATA)
  const char *fw_code = "and constants run from PSRAM (flash writes no longer stop the display)";
#elif defined(PANEL_DSI1024)
  const char *fw_code = "in flash (on a bus of its own, the display reads PSRAM)";
#else
  const char *fw_code = "in flash (a flash write stops the display refill)";
#endif
#ifdef CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE
  const int fw_line = CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE;
#elif defined(CONFIG_CACHE_L2_CACHE_LINE_SIZE)
  const int fw_line = CONFIG_CACHE_L2_CACHE_LINE_SIZE;
#else
  const int fw_line = 0;
#endif
#ifdef CONFIG_FREERTOS_HZ
  const int fw_tick = CONFIG_FREERTOS_HZ;
#else
  const int fw_tick = 0;
#endif
  Log.printf("Framework  : PSRAM %d MHz, code %s, data cache line %d B, tick %d Hz\n",
             fw_psram_mhz, fw_code, fw_line, fw_tick);

  /*  The flash side of the clock. Flash and PSRAM share one clock. On the -7C
   *  (octal flash) 120 MHz needs nothing more; a quad flash above 80 MHz would need
   *  extra dummy cycles (HPM-DC) and a DC-aware bootloader - the N16R8 boards
   *  cannot do 120 MHz, see platformio.ini. */
  /*  Not CONFIG_ESPTOOLPY_FLASHFREQ: that is the image-header value, which ESP-IDF
   *  keeps at "80m" for a 120 MHz build. */
#if defined(CONFIG_ESPTOOLPY_FLASHFREQ_120M)
  const char *fw_flash = "120 MHz";
#elif defined(CONFIG_ESPTOOLPY_FLASHFREQ_80M)
  const char *fw_flash = "80 MHz";
#elif defined(CONFIG_ESPTOOLPY_FLASHFREQ_40M)
  const char *fw_flash = "40 MHz";
#else
  const char *fw_flash = "below 40 MHz";
#endif
#ifdef CONFIG_SPI_FLASH_HPM_DC_ON
  const char *fw_hpm = "HPM with dummy cycles (needs the DC-aware bootloader)";
#elif defined(CONFIG_SPI_FLASH_HPM_ON)
  const char *fw_hpm = "HPM without dummy cycles";
#else
  const char *fw_hpm = "no HPM";
#endif
#ifdef CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR
  const char *fw_tune = ", PSRAM timing follows the temperature every "
                        _APP_STR(CONFIG_SPIRAM_TIMING_MEASURE_TEMPERATURE_INTERVAL_SECOND) " s";
#else
  const char *fw_tune = "";
#endif
  Log.printf("Flash      : %s, %s%s\n\n", fw_flash, fw_hpm, fw_tune);
}

/*----- the radio of the P4 -----------------------------------------------------------------
 *  The P4 has none; an ESP32-C6 on the board does WiFi, over SDIO, with a firmware of its own
 *  (ESP-Hosted, docs/P4_PORT_PLAN.md). The pins are Elecrow's from board V1.1 on, not the Arduino
 *  core's defaults, so they have to be set before anything touches WiFi. V1.0 has only one data
 *  line, D0 on 14, which needs the libraries built with CONFIG_ESP_HOSTED_SDIO_1_BIT_BUS.
 *
 *  Started here and not by the first WiFi call, so that the log has the C6's version even when
 *  no network is joined: with its factory firmware (2.3.0) owners lose WiFi after minutes. */
#ifdef CONFIG_ESP_HOSTED_ENABLED
static void radio_begin(void)
{
  static const int8_t CLK = 18, CMD = 19, D0 = 17, D1 = 16, D2 = 15, D3 = 14, RST = 32;
  uint32_t h[3] = { 0, 0, 0 }, s[3] = { 0, 0, 0 };
  const uint32_t t0 = millis();
  if (!WiFi.setPins(CLK, CMD, D0, D1, D2, D3, RST)) Log.println("radio: the pins to the C6 were refused");
  /*  No sleep between the beacons: the display alone draws watts, and asleep the C6 answers a
   *  ping after 100 ms on average. */
  WiFi.setSleep(false);
  const bool ok = hostedInitWiFi();
  hostedGetHostVersion(&h[0], &h[1], &h[2]);
  if (ok) hostedGetSlaveVersion(&s[0], &s[1], &s[2]);
  Log.printf("radio: ESP32-C6 %s after %lu ms, its firmware %lu.%lu.%lu, ours %lu.%lu.%lu%s\n",
             ok ? "answers" : "DOES NOT ANSWER", (unsigned long)(millis() - t0),
             (unsigned long)s[0], (unsigned long)s[1], (unsigned long)s[2],
             (unsigned long)h[0], (unsigned long)h[1], (unsigned long)h[2],
             ok && memcmp(h, s, sizeof(h)) ? " - they should be the same" : "");
}
#else
static void radio_begin(void) { }
#endif

/*  How long the start waits for the time server. */
#define NTP_WAIT_MS  10000UL

static int64_t unix_us(void)
{
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (int64_t)tv.tv_sec * 1000000LL + tv.tv_usec;
}

/*  In words how far out the clock was: `kept_us` is what it would show now without the
 *  server's answer, `ntp_us` what it shows with it (unix time in microseconds). */
static void clock_error(char *out, size_t n, int64_t kept_us, int64_t ntp_us)
{
  const double off = (double)(kept_us - ntp_us) / 1e6;
  if (kept_us < 1700000000LL * 1000000LL) snprintf(out, n, "the clock was not set");
  else snprintf(out, n, "the clock was %.1f s %s", fabs(off), off < 0 ? "slow" : "fast");
}

void setup()
{
  Log.begin(115200);               /* Serial plus the ring /api/log serves */
  delay(200);

  /*  First, before anything that could itself reset: see reset_reason_name(). */
  Log.printf("reset reason: %s\n", reset_reason_name(esp_reset_reason()));
  restart_report(esp_reset_reason());
  rtc_heartbeat_report();
  Log.printf("\nWeatherdisplay for ESP32\nFirmware: %s\nBuildtime: %s\n", FW_TEXT, BUILD_TIME);

  if (psramInit()) {
    Log.println("\nPSRAM initialized");
    log_memory();
  }
  else {
    Log.println("\nPSRAM NOT available - the page buffers will not fit!");
  }

  /*  After psramInit(), so the big buffers have somewhere to go, and before
   *  WiFi.begin(), so WPA2 - which uses the same mbedtls - sees one allocator for
   *  its whole life. Its allocations are below the threshold and stay in DRAM. */
  mbedtls_platform_set_calloc_free(tls_calloc, tls_free);
  Log.printf("mbedtls: allocations >= %u B go to PSRAM, smaller ones stay in DRAM\n",
             (unsigned)TLS_PSRAM_THRESHOLD);

  /*  Before anything reads a tunable. The radar span is clamped to the frames this
   *  panel can hold. */
  settings_begin(RADAR_FRAMES);
  /*  Before WiFi, whose password is in it. */
  sec_begin();
  keyjob_begin();
  elbe_begin();
  flights_begin();
  nina_begin();
  aurora_begin();
  data_mux = xSemaphoreCreateMutex();

  board_i2c_begin();
  sensors_begin();

  display_begin();
  radar_begin();
#if PSRAM_BENCH
  psram_bench();
#endif
  boot_status(0, "OK");

  /*----- filesystem: artwork and the climate history -----------------------------------*/
  boot_line(1, "Setting up file system...");
  if (!LittleFS.begin()) {
    /*  LittleFS.begin() looks for the partition label "spiffs"; tell a missing
     *  partition from an empty one. */
    const esp_partition_t *p =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");
    Log.printf("Flash FS mount failed: partition \"spiffs\" %s\n",
               p ? "exists but holds no valid image - run 'pio run -t uploadfs'"
                 : "is missing - check partitions_custom.csv and that "
                   "board_build.partitions points at it");
    boot_status(1, "FAILED");
  }
  else {
    Log.println("Flash FS mounted");
    boot_status(1, asset_resolve_dir() ? "OK" : "NO IMAGES");
    clim_begin();

    /*  Two of the images, into the cache (lv_assets.cpp) and their sizes into the log. */
    const lv_image_dsc_t *d = lvp_img_cached("/weather/symb01");
    if (d)
      Log.printf("assets: weather symbol %ux%u px\n", (unsigned)d->header.w, (unsigned)d->header.h);
    d = lvp_img_cached("/moon/moonphase_L0");
    if (d) Log.printf("assets: moon phase %ux%u px\n", (unsigned)d->header.w, (unsigned)d->header.h);
  }

  /*----- touch ------------------------------------------------------------------------*/
  boot_line(2, "Setting up touch...");
  boot_status(2, touch_begin() ? "OK" : "FAILED");
#ifdef PANEL_TEST
  lvt_panel();                     /* the test sheets, until "q" on the serial port */
#endif

  /*----- WiFi: blocks until a network is joined, with the setup portal if need be ---*/
  boot_line(3, "Setting up Wifi...");
  radio_begin();
  wifi_connect_or_portal(PORTAL_AP_SSID, PORTAL_AP_PASS, WIFI_CONNECT_TIMEOUT_MS,
                         wifi_ui, wifi_ui_ap);
  wifi_watch_begin();              /* from here on it is joined again when it goes */

  boot_clear();
  {
    String s = "WiFi: " + WiFi.SSID() + "  " + WiFi.localIP().toString();
    boot_line(0, s.c_str());
  }

  /*----- time --------------------------------------------------------------------------*/
  boot_line(2, "Get current time...");
  {
    /*  The clock runs on over a reset, but on the chip's RC oscillator: seventeen seconds
     *  out after a flash over USB, and getLocalTime() is content with that. So this waits for
     *  the server's answer itself. It takes up to 5 s, because lwIP holds its first request
     *  back by a random time; without an answer the clock's own time has to do. */
    const int64_t kept = unix_us(), since = esp_timer_get_time();
    configTime(0, 0, "pool.ntp.org");
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

    bool     answer = false;
    uint32_t t0     = millis();
    while (!(answer = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED)
           && millis() - t0 < NTP_WAIT_MS) delay(20);
    uint32_t took = millis() - t0;

    struct tm t;
    if (!getLocalTime(&t, 0)) {
      Log.println("NTP time not available");
      boot_status(2, "FAILED");
    }
    else {
      char s[32], how[64];
      strftime(s, sizeof(s), "%d.%m.%Y %H:%M:%S", &t);
      if (answer) {
        clock_error(how, sizeof(how), kept + (esp_timer_get_time() - since), unix_us());
        Log.printf("Time set: %s (NTP after %lu ms, %s)\n", s, (unsigned long)took, how);
      }
      else {
        Log.printf("Time kept over the reset: %s (no NTP answer within %lu ms)\n", s,
                   (unsigned long)took);
      }
      boot_status(2, s);
    }
  }

  Log.print("IP address: ");
  Log.println(WiFi.localIP());

  position_begin();
  urls_build();
  flights_map_begin();

  /*----- servers ------------------------------------------------------------------------*/
  boot_line(5, "Start webserver...");
  web_begin();
  mqtt_begin();                    /* reads its settings; net_task connects */
  {
    char s[64];
    snprintf(s, sizeof(s), "http://%s/", WiFi.localIP().toString().c_str());
    boot_status(5, s);
    Log.printf("web: status page on %s and http://" PANEL_HOSTNAME ".local/\n", s);
  }
  boot_waiting();

  /*----- tasks -----------------------------------------------------------------------------*/
  wdt_begin();
  sat_begin(latitude, longitude);
  xTaskCreatePinnedToCore(ui_task,  "UI",  UI_STACK,  NULL, 5, &ui_handle, UI_CORE);
  xTaskCreatePinnedToCore(net_task, "Net", NET_STACK, NULL, 4, NULL,       NET_CORE);
  Log.printf("tasks: ui on core %d (prio 5), net on core %d (prio 4)%s\n", (int)UI_CORE, (int)NET_CORE,
             PANEL_SWAPPED ? "; the bounce-refill ISR is on core 1" : "");
  chip_t_boot = temperatureRead();
  psram_watch_begin();       /* PSRAM at 120 MHz (rgb800c) only; empty otherwise */

  /*  Where the low-water mark stands once start-up is through: later lines show
   *  "low" next to the free DRAM, and anything below this figure was reached in
   *  normal operation, not during boot. */
  Log.printf("dram: %lu free, largest %lu, low-water %lu at the end of start-up\n",
             (unsigned long)dram_free(), (unsigned long)dram_largest(),
             (unsigned long)dram_low());

  init_done = true;
}

/*--------------------------------------------------------------------------------------
 *  loop - nothing but the status web server
 *
 *  The lowest-priority task on core 1, the right place for work nobody is waiting
 *  on. web_loop() returns at once when no request is pending; the delay yields to
 *  the idle task.
 *------------------------------------------------------------------------------------*/
void loop()
{
  web_loop();
  delay(5);
}

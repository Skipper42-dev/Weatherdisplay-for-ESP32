/*======================================================================================
 *  radar — fetching and decoding the DWD rain radar (see radar.h)
 *
 *  net_task only, except radar_frame_pixels() / radar_frame_palette() for the web
 *  server and radar_next_frame() for ui_task.
 *
 *  Source: DWD GeoServer WMS 1.1.1, layer "Niederschlagsradar" - the RV composite,
 *  1 km grid, 5-minute frames plus a 2-hour nowcast - with basemap and borders
 *  composited by the server. (c) Deutscher Wetterdienst, https://www.dwd.de/copyright
 *====================================================================================*/
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <esp_rom_crc.h>
#include "tls.h"
#include "net_get.h"
#include <PNGdec.h>
#include "radar.h"
#include "lv_paint.h"
#include "accel.h"
#include "flights.h"
#include "nina.h"
#include "key_check.h"
#include "tasks.h"
#include "mqtt.h"
#include "logring.h"

/*----- the request ----------------------------------------------------------------------
 *  https because maps.dwd.de redirects plain http; the handshake's big buffers come
 *  from PSRAM (tls_calloc() in main.cpp). */
#define RADAR_SCHEME        "https://"
#define RADAR_HOST          "maps.dwd.de"

/*  Drawn left to right, so the last layer is on top. The state borders go over the
 *  radar so that they stay visible while it rains. "Laender" are country polygons;
 *  "Warngebiete_Bundeslaender" are the German states and draw nothing abroad.
 *  RADAR_STYLES needs one entry per layer (count the commas); empty means the
 *  layer's default. Not Bundeslaender_Warnungen: that one shades by warning. */
#define RADAR_LAYERS        "Natural_Earth_Map,Laender,Niederschlagsradar," \
                            "Warngebiete_Bundeslaender"
#define RADAR_STYLES        ",,,Bundeslaender"
/*  The same without the rain, for the flights page. */
#define RADAR_MAP_LAYERS    "Natural_Earth_Map,Laender,Warngebiete_Bundeslaender"
#define RADAR_MAP_STYLES    ",,Bundeslaender"
/*  png8: GeoServer's JPEG is progressive, which no MCU decoder takes, and the
 *  palette indices go into the 8-bit frames as they are. */
#define RADAR_FORMAT        "image/png8"
/*  XML exceptions: an in-image exception would be a valid PNG of an error message. */
#define RADAR_EXCEPTIONS    "application/vnd.ogc.se_xml"

/*  How long to wait for the server's answer. maps.dwd.de draws every GetMap from
 *  scratch and takes anything from 1 to 17 s before the first byte; the transfer
 *  itself is well under a second. At 15 s the slow ones were dropped as if the
 *  frame did not exist, at a cost of 15 s each. 30 s keeps them, and stays inside
 *  half the MQTT keep-alive (mqtt.cpp) and the watchdog (180 s). After a timeout HTTPClient
 *  closes the connection, so a late reply can never be read as the next frame. */
#define RADAR_READ_TIMEOUT_MS  30000
/*  How long the TCP connect may take; the TLS handshake after it has TLS_HANDSHAKE_S. */
#define RADAR_CONNECT_MS       8000

/*  The RV composite is published 3 to 5 minutes late. Until then the server answers the
 *  boundary just gone by with the picture of the one before, byte for byte and without a
 *  word; radar_repeats() finds that. Frame 0 starts this far back; if it is refused,
 *  radar_fetch_all() walks further back and remembers what worked. */
#define RADAR_BASE_LAG_MIN  5
/*  A boundary older than this has been published, whatever its picture looks like. */
#define RADAR_PUBLISHED_S   600U
/*  The second look (radar_second_look()) needs this long before the next round starts: a slow
 *  answer must not cost that start. */
#define RADAR_LOOK_ROOM_S   60U
/*  When it is worth asking again: for a boundary that has gone by once it is this old - the
 *  latest seen so far was published after 5:02 - and for what the server refused this long
 *  after the refusal. */
#define RADAR_LATE_S        310U
#define RADAR_REFUSED_S     60U
#define RADAR_MISS_MAX      8

/*  One download buffer for every frame, sized from the pixel count: a DWD frame is
 *  png8 of a mostly flat basemap and compresses to about 0.3 bit a pixel at worst,
 *  so 2 bits a pixel, but at least 56 kB (56 kB at 480 x 320, 96 kB at 800 x 480,
 *  150 kB at 1024 x 600). A larger reply is refused with a message, not truncated. */
#define RADAR_PNG_MAX       (((SCREEN_W * SCREEN_H) / 4 > (56 * 1024)) \
                             ? (SCREEN_W * SCREEN_H) / 4 : (56 * 1024))

/*----- the frame store ------------------------------------------------------------------
 *  The handshake with ui_task and the web server, all under radar_mux:
 *
 *    radar_valid  frames 0..radar_valid-1 are published
 *    radar_busy   the slot net_task is decoding into, or -1; never read
 *
 *  A refresh replaces the set IN PLACE, slot by slot, rather than emptying it
 *  first: with 6 to 24 s per frame from the DWD server, emptying meant a loop that
 *  shrank to one frame and took a minute or two to fill again, every five minutes.
 *  Each download lands in the separate buffer radar_png; only the decode (about
 *  60 ms) touches the slot, and only then is the slot busy. While the set is half
 *  new, half old, radar_next_frame() skips frames that are not newer than the one
 *  before, so the loop never shows the same time twice or runs backwards.
 *
 *  The set is still emptied first when the map itself changes (scale or position),
 *  because old and new frames would then show different areas. */
SemaphoreHandle_t radar_mux   = NULL;   /* guards radar_valid and the metadata   */
/*  The per-frame metadata, RADAR_FRAMES x 528 B - 13.2 kB for 25 frames, most of it the
 *  256-colour palette. In PSRAM from radar_begin(): nothing here needs the scarce internal
 *  DRAM, as the decoder writes a palette once per frame and /api/radar.bmp reads one per
 *  request. Until then it is NULL, and every access is behind radar_slots / radar_valid,
 *  both 0 until then. */
radar_frame_t    *radar_frame = NULL;
static uint8_t   *radar_png   = NULL;   /* the one shared download buffer        */
static int        radar_slots = 0;      /* frames that actually got an image     */
volatile int      radar_valid = 0;      /* frames 0..radar_valid-1 are current   */
volatile int      radar_busy  = -1;     /* being decoded into; nobody reads it   */
volatile uint8_t  radar_shown = 0;      /* which frame is composed into the page */
volatile bool     radar_rebake = false; /* overlay data changed, recompose        */

/*  What webserver.cpp may see of a frame; see app.h for the calling rules. */
const uint8_t *radar_frame_pixels(int k)
{
  if (k < 0 || k >= radar_slots || !radar_frame[k].img) return NULL;
  return radar_frame[k].img;
}

const uint16_t *radar_frame_palette(int k)
{
  if (k < 0 || k >= radar_slots || !radar_frame[k].img) return NULL;
  return radar_frame[k].pal;
}

uint32_t radar_frame_gen(int k)
{
  return (k >= 0 && k < radar_slots) ? radar_frame[k].gen : 0;
}

/*  Claims slot k for a decode: nobody reads it from here on. */
static void radar_claim(int k)
{
  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
    radar_busy = k;
    radar_frame[k].gen++;
    xSemaphoreGive(radar_mux);
  }
  else {
    radar_busy = k;                     /* still correct, just not atomic with gen */
    radar_frame[k].gen++;
  }
}

/*  Publishes slot k with its time: the slot is readable again, and the set is at
 *  least k+1 long. The first one that ever arrives opens the page: the rest of the set
 *  can take the DWD's server minutes. */
static void radar_publish(int k, uint32_t t, bool future)
{
  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
    radar_frame[k].t      = t;
    radar_frame[k].future = future;
    radar_busy = -1;
    if (radar_valid < k + 1) radar_valid = k + 1;
    xSemaphoreGive(radar_mux);
    if (radar_state != RADAR_OK) {
      radar_msg[0] = '\0';
      radar_stale  = false;
      radar_state  = RADAR_OK;
      radar_dirty  = true;
    }
  }
}

/*  The PNG decoder (about 50 kB, mostly the inflate window) lives in internal SRAM
 *  and has to: its window is accessed at random, and that much random PSRAM traffic
 *  starves the RGB panel's bounce-buffer refill - the picture jittered and went
 *  blank when it was tried. */
static PNG        png;                  /* in .bss; sizeof printed at startup */
/*  One decoder, two users: the frames in net_task and the map of the flights page in
 *  ui_task (radar_draw_map()). */
static SemaphoreHandle_t png_mux = NULL;
volatile uint8_t  radar_state = RADAR_EMPTY;
volatile bool     radar_dirty = false;
volatile bool     radar_stale = false;  /* a frame is shown but the last fetch failed */
char              radar_msg[160] = "";
double            radar_lat = FALLBACK_LAT;
double            radar_lon = FALLBACK_LON;
int32_t           radar_lag_min   = RADAR_BASE_LAG_MIN;  /* learned, see below   */
uint32_t          radar_decode_ms = 0;  /* measured, for the log and the footer  */
/*  The last request split in two: waiting for the server's reply (its drawing
 *  time plus the round trip) and receiving the body. For the log only. */
static uint32_t   radar_wait_ms   = 0;
static uint32_t   radar_xfer_ms   = 0;
/*  Whether the last request failed on the way, not at the server: no connection came about,
 *  the kept one was gone, or the picture broke off. Such a frame is worth a second try. */
static bool       radar_broke     = false;
static bool       radar_no_conn   = false;  /* the first of these                    */

static bool radar_decode_into(int k, size_t len, bool verbose);

/*--------------------------------------------------------------------------------------
 *  Fetching: WMS GetMap -> PNG in radar_png
 *------------------------------------------------------------------------------------*/

/* Web Mercator (EPSG:3857) bounding box centred on lat/lon. Mercator metres are
 * inflated by 1/cos(lat), so the ground resolution is divided by cos(lat). */
static int wms_url(char *out, size_t len, double lat, double lon,
                   const char *layers, const char *styles)
{
  const double R   = 6378137.0;
  double lr        = lat * M_PI / 180.0;
  double cx        = R * lon * M_PI / 180.0;
  double cy        = R * log(tan(M_PI / 4.0 + lr / 2.0));
  double mercPerPx = cfg.radar_m_per_px / cos(lr);
  double hx        = SCREEN_W * mercPerPx / 2.0;
  double hy        = SCREEN_H * mercPerPx / 2.0;

  return snprintf(out, len,
           RADAR_SCHEME RADAR_HOST "/geoserver/dwd/wms"
           "?SERVICE=WMS&VERSION=1.1.1&REQUEST=GetMap"
           "&LAYERS=%s"
           "&STYLES=%s"
           "&SRS=EPSG:3857"
           "&BBOX=%.0f,%.0f,%.0f,%.0f"
           "&WIDTH=%d&HEIGHT=%d"
           "&FORMAT=" RADAR_FORMAT
           "&EXCEPTIONS=" RADAR_EXCEPTIONS,
           layers, styles, cx - hx, cy - hy, cx + hx, cy + hy, SCREEN_W, SCREEN_H);
}

void radar_map_url(char *out, size_t len)
{
  wms_url(out, len, radar_lat, radar_lon, RADAR_MAP_LAYERS, RADAR_MAP_STYLES);
}

static void radar_build_url(char *out, size_t len, double lat, double lon,
                            uint32_t when)
{
  int n = wms_url(out, len, lat, lon, RADAR_LAYERS, RADAR_STYLES);

  /*  The layer declares default="current" with nearestValue="0", so a TIME that is
   *  not an exact 5-minute multiple is rejected outright rather than snapped to the
   *  nearest frame. Every caller therefore floors to a boundary first. */
  if (n > 0 && (size_t)n < len) {
    struct tm g;
    time_t    tt = (time_t)when;
    gmtime_r(&tt, &g);
    snprintf(out + n, len - (size_t)n, "&TIME=%04d-%02d-%02dT%02d:%02d:00Z",
             g.tm_year + 1900, g.tm_mon + 1, g.tm_mday,
             g.tm_hour, g.tm_min);
  }
}

/*  A server that complains may repeat the request, and the middle of its bounding box is
 *  where the display stands. Its metres are the only numbers of five digits and more. */
static void hide_metres(uint8_t *buf, size_t n)
{
  for (size_t i = 0; i < n; ) {
    size_t j = i;
    while (j < n && isdigit(buf[j])) j++;
    if (j - i >= 5) memset(buf + i, '#', j - i);
    i = j + 1;
  }
}

/*  Lift the text out of <ServiceException code="...">message</ServiceException>
 *  into radar_msg, collapsing the runs of whitespace GeoServer indents with. */
static void radar_msg_from_xml(uint8_t *buf, size_t got)
{
  size_t cap = (got < RADAR_PNG_MAX - 1) ? got : (RADAR_PNG_MAX - 1);
  buf[cap] = '\0';

  /*  The document opens with <ServiceExceptionReport>, which also matches a plain
   *  search for "<ServiceException" — so require a delimiter after the tag name,
   *  otherwise the wrapper is parsed and the real element ends up in the text. */
  char *p = (char *)buf;
  for (;;) {
    p = strstr(p, "<ServiceException");
    if (!p) break;
    char nxt = p[17];                       /* one past "<ServiceException" */
    if (nxt == ' ' || nxt == '>' || nxt == '\t' || nxt == '\n' || nxt == '\r') break;
    p++;
  }
  if (!p) {
    strlcpy(radar_msg, "WMS exception (no ServiceException element)", sizeof(radar_msg));
    return;
  }

  size_t o = 0;
  char  *c = strstr(p, "code=\"");
  if (c && c < p + 80) {
    c += 6;
    while (*c && *c != '"' && o < sizeof(radar_msg) - 3) radar_msg[o++] = *c++;
    if (o) { radar_msg[o++] = ':'; radar_msg[o++] = ' '; }
  }

  size_t o_tag = o;                         /* where the message text begins */
  char  *body  = strchr(p, '>');
  char  *end   = body ? strstr(body + 1, "</ServiceException>") : NULL;
  if (body && end) {
    bool sp = false;
    for (char *q = body + 1; q < end && o < sizeof(radar_msg) - 1; q++) {
      if (*q == '\n' || *q == '\r' || *q == '\t' || *q == ' ') { sp = true; continue; }
      if (sp && o > o_tag) radar_msg[o++] = ' ';
      sp = false;
      if (o < sizeof(radar_msg) - 1) radar_msg[o++] = *q;
    }
  }
  radar_msg[o] = '\0';
  if (o == o_tag) strlcpy(radar_msg + o, "(no message text)", sizeof(radar_msg) - o);
  if (!o)         strlcpy(radar_msg, "WMS exception", sizeof(radar_msg));
}

/*  Floors a time to a 5-minute boundary, which is the only kind of TIME the layer
 *  will accept. */
static uint32_t radar_floor5(uint32_t t)
{
  return t - (t % 300U);
}

/*  Fetches the picture for `when` into radar_png. Returns its length, or 0 with the
 *  reason in radar_msg.
 *
 *  `rh` and `net` are shared across the whole set, because a TLS handshake to
 *  maps.dwd.de costs a second or more and there are up to 25 frames; with the
 *  connection reused the extra frames cost one round trip each.
 *
 *  `verbose` dumps the start of a failed reply. Only the first failure of a cycle
 *  asks for it: the nowcast running out before the end of the span is a normal and
 *  expected failure, and a 700-byte dump of the same XML for each of them every five
 *  minutes would bury everything else in the log. */
static size_t radar_fetch_frame(HTTPClient &rh, TlsClient &net,
                                uint32_t when, bool verbose)
{
  static char url[700];
  const char *collect[] = { "Content-Type" };

  radar_build_url(url, sizeof(url), radar_lat, radar_lon, when);

  if (!rh.begin(net, url)) {
    strlcpy(radar_msg, "begin() failed", sizeof(radar_msg));
    return 0;
  }
  rh.collectHeaders(collect, 1);

  radar_broke   = false;
  radar_no_conn = false;
  uint32_t t0   = millis();
  int      code = rh.GET();
  radar_wait_ms = millis() - t0;
  radar_xfer_ms = 0;
  if (code != HTTP_CODE_OK) {
    snprintf(radar_msg, sizeof(radar_msg), "HTTP %d", code);
    /*  A negative code is HTTPClient's own, not the server's. -1 is
     *  HTTPC_ERROR_CONNECTION_REFUSED, which it returns for everything that goes
     *  wrong before a reply arrives: a failed DNS lookup, a refused TCP connect and
     *  a TLS handshake that never completed all print identically. mbedtls knows which
     *  it was, so ask it and put the answer in the same line as the -1. */
    if (code < 0) {
      radar_broke   = code != HTTPC_ERROR_READ_TIMEOUT;
      radar_no_conn = code == HTTPC_ERROR_CONNECTION_REFUSED;
      char   why[96] = "";
      int    e       = tls_error(net, why, sizeof(why));
      size_t o       = strlen(radar_msg);
      if (code != HTTPC_ERROR_CONNECTION_REFUSED)
        snprintf(radar_msg + o, sizeof(radar_msg) - o, " (%s)",
                 HTTPClient::errorToString(code).c_str());
      else if (e)
        snprintf(radar_msg + o, sizeof(radar_msg) - o,
                 " [tls %d / -0x%04X: %s]", e, (unsigned)(-e), why);
      else
        snprintf(radar_msg + o, sizeof(radar_msg) - o,
                 " [tls recorded no error, so it failed before the handshake]");
    }
    rh.end();
    return 0;
  }

  /* Captured before end(). The status code alone proves nothing: a WMS 1.1.1
   * exception comes back as HTTP 200 with an XML body, which is why the payload is
   * identified by its magic bytes below rather than by the response code. */
  String   ctype = rh.header("Content-Type");
  int      clen  = rh.getSize();        /* -1 when the reply is chunked */
  uint8_t *buf   = radar_png;

  BufSink sink(buf, RADAR_PNG_MAX);
  uint32_t  t1      = millis();
  int       written = rh.writeToStream(&sink);
  size_t    got     = sink.length();
  radar_xfer_ms     = millis() - t1;
  rh.end();

  if (sink.overflowed()) {
    snprintf(radar_msg, sizeof(radar_msg), "frame larger than the %u byte buffer",
             (unsigned)RADAR_PNG_MAX);
    return 0;
  }
  if (written < 0) {
    snprintf(radar_msg, sizeof(radar_msg), "read error %d after %u bytes",
             written, (unsigned)got);
    radar_broke = true;
    return 0;
  }

  if (got < 8 || memcmp(buf, "\x89PNG\r\n\x1a\n", 8) != 0) {
    const char *kind = "unknown";
    bool        xml  = (got >= 1 && buf[0] == '<');

    if      (got >= 2 && buf[0] == 0xFF && buf[1] == 0xD8)  kind = "JPEG";
    else if (got >= 2 && buf[0] == 0x1F && buf[1] == 0x8B)  kind = "gzip";
    else if (xml)                                           kind = "XML";

    hide_metres(buf, got);
    if (xml) radar_msg_from_xml(buf, got);        /* the expected failure mode */
    else     snprintf(radar_msg, sizeof(radar_msg), "%s, not PNG (%u bytes)",
                      kind, (unsigned)got);

    if (verbose) {
      Log.printf("radar: Content-Type %s, Content-Length %d, received %u\n",
                    ctype.c_str(), clen, (unsigned)got);
      Log.println("radar: start of reply --------------------------------");
      size_t show = (got < 700) ? got : 700;
      for (size_t i = 0; i < show; i++) {
        char ch = (char)buf[i];
        Log.print(((ch >= 32 && ch < 127) || ch == '\n') ? ch : '.');
      }
      Log.println("\n-----------------------------------------------------");
    }
    return 0;
  }
  return got;
}

/*  Runs after a whole cycle has failed to fetch even the observation frame.
 *
 *  HTTPClient collapses a failed DNS lookup, a refused TCP connect and a failed TLS
 *  handshake into the same -1, so DNS and the bare connect are walked separately
 *  here. The handshake itself is not retried: radar_fetch_frame() already asks
 *  mbedtls for its error code on every failure and puts it in the same log line. */
static void radar_probe(void)
{
  IPAddress ip;
  uint32_t  t0     = millis();
  bool      dns    = WiFi.hostByName(RADAR_HOST, ip);
  uint32_t  t_dns  = millis() - t0;

  Log.printf("radar probe: dram %lu/%lu low %lu, psram %lu, net_task stack %u B unused of %u\n",
             (unsigned long)dram_free(), (unsigned long)dram_largest(),
             (unsigned long)dram_low(),
             (unsigned long)ESP.getFreePsram(),
             (unsigned)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t)),
             (unsigned)NET_STACK);

  Log.printf("radar probe: DNS %s %s in %lu ms\n",
             dns ? "->" : "FAILED for " RADAR_HOST,
             dns ? ip.toString().c_str() : "",
             (unsigned long)t_dns);
  if (!dns) return;

  WiFiClient raw;           /* a bare TCP connect: routing, firewall, server up */
  t0         = millis();
  int ok     = raw.connect(ip, 443, 8000);
  uint32_t t = millis() - t0;
  raw.stop();
  Log.printf("radar probe: TCP :443 %s in %lu ms\n",
             ok ? "open" : "REFUSED", (unsigned long)t);
}

/*  Somebody is looking at the flights page, waits on the status page for a key to be tested,
 *  or the official warnings are due: between two frames this connection is closed for a
 *  moment and they have their turn, so that they need not wait for a whole cycle - minutes,
 *  when the server is slow - and there is still never more than one TLS connection open. The
 *  next frame connects again by itself. */
static void give_way(TlsClient &net)
{
  const bool warnings = nina_due(), aircraft = flights_due(), key = keyjob_due();
  if (!warnings && !aircraft && !key) return;
  net.stop();
  if (key) keyjob_poll();
  if (warnings) nina_poll();
  if (aircraft) flights_poll();
  wdt_feed();
  mqtt_poll();                       /* not silent for these and the next frame together */
}

/*  One frame, with a second try over a new connection if the first failed on the way
 *  (radar_broke) and had not taken long. Without it a lost connection costs the frame, and
 *  with the observation five minutes of age until the next cycle. `retries` is what is left
 *  of them for this cycle, so that a bad line cannot double it; if the second try gets no
 *  connection either, the server or the line is down and there are no more. `ms` is the
 *  time of the try that counted.
 *
 *  Not long: a connection that does not come about fails after the TCP connect and the
 *  handshake at the latest, and the handshake may overrun its limit a little. */
#define RADAR_AGAIN_MAX  3
#define RADAR_AGAIN_MS   (RADAR_CONNECT_MS + TLS_HANDSHAKE_S * 1000UL + 2000UL)

static size_t radar_fetch_twice(HTTPClient &rh, TlsClient &net, uint32_t when, bool verbose,
                                int &retries, uint32_t &ms)
{
  uint32_t t0  = millis();
  size_t   len = radar_fetch_frame(rh, net, when, verbose);
  ms = millis() - t0;
  if (len || !radar_broke || retries <= 0 || ms > RADAR_AGAIN_MS || ota_active) return len;

  retries--;
  struct tm lt;
  time_t    tt = (time_t)when;
  localtime_r(&tt, &lt);
  Log.printf("radar: %02d:%02d %s after %lu ms (%s), trying again\n",
             lt.tm_hour, lt.tm_min, radar_no_conn ? "no connection" : "broke off",
             (unsigned long)ms, radar_msg);
  net.stop();
  wdt_feed();
  mqtt_poll();
  t0  = millis();
  len = radar_fetch_frame(rh, net, when, verbose);
  ms  = millis() - t0;
  if (radar_no_conn) retries = 0;
  return len;
}

/*  A downloaded picture, to tell whether the next one is the same. */
typedef struct {
  size_t   len;
  uint32_t crc;
} radar_print_t;

/*  Whether the picture for `want` is the one before it over again: the same bytes, for a
 *  boundary that has gone by but may not be published yet. A nowcast with the same bytes is
 *  dry weather. So is a published boundary with them, and it goes too: nobody sees a
 *  difference, and the server does not say which of the two it is. */
static bool radar_repeats(uint32_t want, uint32_t now, radar_print_t pic, radar_print_t before)
{
  return want <= now && now - want < RADAR_PUBLISHED_S
      && pic.len == before.len && pic.crc == before.crc;
}

/*  What the last round had to leave open, in the order of time: boundaries the server had not
 *  published yet, and those it refused or that were lost on the way. */
typedef struct {
  uint32_t      t;                      /* 0: nothing to ask for any more        */
  uint32_t      due;                    /* not worth asking before this, unix    */
  int           at;                     /* its place in the set                  */
  radar_print_t before;                 /* the frame before that place           */
} radar_miss_t;
static radar_miss_t radar_miss[RADAR_MISS_MAX];
static int          radar_miss_n  = 0;
static uint32_t     radar_look_at = 0;  /* when to ask for them, unix; 0 = not at all */

/*  Notes one; returns its index, -1 if there are too many. */
static int radar_missed(uint32_t t, uint32_t due, int at, radar_print_t before)
{
  if (radar_miss_n >= RADAR_MISS_MAX) return -1;
  radar_miss[radar_miss_n] = { t, due, at, before };
  return radar_miss_n++;
}

/*  The map the set was made for. Frames of another scale or position do not go with it. */
static float  set_mpp = -1.0f;
static double set_lat = 0.0, set_lon = 0.0;
static bool radar_set_fits(void)
{
  return set_mpp == cfg.radar_m_per_px && set_lat == radar_lat && set_lon == radar_lon;
}

/*  Publishes the picture just decoded into slot `from`, the first one behind the set, at
 *  place `to` with its time: the frames from there on move up by one. Only the entries move,
 *  not the pixels. `gen` stays with its slot and counts up, as each slot now holds another
 *  frame, and the frame on show stays on show. Not inlined: the entry on the stack (528 B)
 *  must not lie under every TLS handshake of the cycle. */
static bool __attribute__((noinline)) radar_insert(int from, int to, uint32_t t, bool future)
{
  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) != pdTRUE) return false;
  radar_frame_t f = radar_frame[from];
  for (int k = from; k > to; k--) {
    const uint32_t gen = radar_frame[k].gen;
    radar_frame[k]     = radar_frame[k - 1];
    radar_frame[k].gen = gen + 1;
  }
  f.t      = t;
  f.future = future;
  f.gen    = radar_frame[to].gen + 1;
  radar_frame[to] = f;
  radar_busy  = -1;
  radar_valid = from + 1;
  if (radar_shown >= to && radar_shown < from) radar_shown = (uint8_t)(radar_shown + 1);
  xSemaphoreGive(radar_mux);
  return true;
}

/*  Asks once more for the boundary `t`, which belongs at place `at` behind the picture
 *  `before`. True, with `before` as its own picture, if it is there now and has its place.
 *  `retries` as for radar_fetch_twice(). */
static bool radar_ask_again(HTTPClient &rh, TlsClient &net, uint32_t t, int at, radar_print_t &before,
                            int &retries)
{
  struct tm lt;
  time_t    tt   = (time_t)t;
  const int slot = radar_valid;         /* the first one behind the set          */
  localtime_r(&tt, &lt);
  /*  Observations come first in the set: behind a nowcast there is none, even if its time
   *  has gone by in a long round. */
  const bool ahead = t > (uint32_t)time(NULL) || (at > 0 && radar_frame[at - 1].future);

  uint32_t     dl  = 0;
  const size_t len = radar_fetch_twice(rh, net, t, false, retries, dl);
  if (len) {
    const radar_print_t pic = { len, esp_rom_crc32_le(0, radar_png, len) };
    if (radar_repeats(t, (uint32_t)time(NULL), pic, before)) {
      Log.printf("radar: %02d:%02d asked again, %lu ms, still the picture before it\n",
                 lt.tm_hour, lt.tm_min, (unsigned long)dl);
      return false;
    }
    radar_claim(slot);
    if (radar_decode_into(slot, len, false) && radar_insert(slot, at, t, ahead)) {
      Log.printf("radar: %02d:%02d asked again and there, frame %d, %u B, download %lu ms "
                 "(server %lu, transfer %lu), decode %lu ms\n",
                 lt.tm_hour, lt.tm_min, at, (unsigned)len, (unsigned long)dl,
                 (unsigned long)radar_wait_ms, (unsigned long)radar_xfer_ms,
                 (unsigned long)radar_decode_ms);
      before = pic;
      return true;
    }
  }
  Log.printf("radar: %02d:%02d asked again, not fetched after %lu ms (%s)\n",
             lt.tm_hour, lt.tm_min, (unsigned long)dl, radar_msg);
  return false;
}

/*  A boundary that went by so short a time ago that its picture can still be the one before
 *  it. If it was ahead when the round asked for it, the next round is early enough. */
static bool radar_just_gone(uint32_t t, uint32_t now)
{
  return t <= now && now - t < RADAR_LATE_S;
}

/*  At the end of a round: when to look for what is missing. Once for all of it, when the last
 *  of it is worth asking for. What would come too close to the next round is left to that. */
static void radar_plan_look(void)
{
  const uint32_t now = (uint32_t)time(NULL), latest = now + radar_wait_s(now) - RADAR_LOOK_ROOM_S;
  uint32_t       at  = 0;
  int            n   = 0;

  for (int i = 0; i < radar_miss_n; i++) {
    radar_miss_t &m = radar_miss[i];
    if (m.due < now) m.due = now;
    if (m.due > latest) m.t = 0;
    if (m.t && m.due > at) at = m.due;
  }
  for (int i = 0; i < radar_miss_n; i++) {
    if (radar_just_gone(radar_miss[i].t, at)) radar_miss[i].t = 0;
    n += radar_miss[i].t != 0;
  }
  radar_look_at = n ? at : 0;
  if (!n) return;
  struct tm lt;
  time_t    tt = (time_t)radar_look_at;
  localtime_r(&tt, &lt);
  Log.printf("radar: %d missing, asking again at %02d:%02d:%02d\n", n, lt.tm_hour, lt.tm_min, lt.tm_sec);
}

/*  Once a round, over a connection of its own. The set stays as it is while this runs, with
 *  every frame that arrives in its place; without any nothing has changed. */
void radar_second_look(void)
{
  const uint32_t from = (uint32_t)time(NULL);
  if (!radar_look_at || from < radar_look_at) return;
  const bool gone = from - radar_look_at > RADAR_PERIOD_S;                /* the clock was set */
  radar_look_at = 0;
  if (gone || radar_state != RADAR_OK || radar_stale || !radar_set_fits() || WiFi.status() != WL_CONNECTED) return;

  TlsProbe   probe("radar2");
  TlsClient  net;
  HTTPClient rh;
  tls_trust(net);
  rh.setConnectTimeout(RADAR_CONNECT_MS);
  rh.setTimeout(RADAR_READ_TIMEOUT_MS);
  rh.setReuse(true);

  /*  No longer than the round would have made it: with steps of 10 min it took the boundary
   *  after a missing one in its place. */
  const int     full  = settings_frames() < radar_slots ? settings_frames() : radar_slots;
  /*  This often falls into the minutes in which the server is overrun and a connection may
   *  not come about: one second try for that, as in the round. */
  int           retries = 1;
  int           added = 0, place = -1;       /* the last one that arrived ...  */
  radar_print_t pic   = { 0, 0 };            /* ... and its picture            */
  for (int i = 0; i < radar_miss_n; i++) {
    const radar_miss_t &m = radar_miss[i];
    if (!m.t) continue;
    wdt_feed();
    mqtt_poll();
    give_way(net);
    const uint32_t now = (uint32_t)time(NULL);
    if (ota_active || !page_on(PAGE_RADAR) || radar_valid >= full || radar_wait_s(now) < RADAR_LOOK_ROOM_S ||
        WiFi.status() != WL_CONNECTED) break;
    if (radar_just_gone(m.t, now)) continue;

    radar_print_t before = m.at == place ? pic : m.before;
    if (radar_ask_again(rh, net, m.t, m.at + added, before, retries)) {
      pic   = before;
      place = m.at;
      added++;
    }
    else if (radar_no_conn) break;
  }
  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
    radar_busy = -1;                    /* after a decode that failed            */
    xSemaphoreGive(radar_mux);
  }
  radar_miss_n = 0;
  radar_msg[0] = '\0';                  /* the set on show is a good one         */
  if (added) radar_dirty = true;        /* the footer counts the frames          */
}

/*  Fetches the whole animation and returns how many frames arrived.
 *
 *  Slot 0 is the observation nearest to now and the rest are the RV nowcast, which
 *  reaches two hours ahead. If slot 0 is refused, or there is no connection, the
 *  base is walked back in 5-minute steps. Whatever lag worked is kept
 *  for next time, and the search starts one step below it, so a lag that was only
 *  needed once creeps back down instead of becoming permanent.
 *
 *  A frame that is refused, or is the one before it again (radar_repeats()), is
 *  skipped and the walk moves on, so the published set
 *  stays contiguous: frames 0..radar_valid-1, no holes to step over. What was skipped
 *  is noted for radar_second_look(). Running out
 *  before the end of the span is normal, not an error. */
static int radar_fetch_all(void)
{
  TlsProbe         probe("radar");              /* the whole cycle, one connection reused */
  TlsClient        net;
  HTTPClient       rh;
  time_t           now = time(NULL);
  int              got = 0;
  int              retries = RADAR_AGAIN_MAX;
  bool             first_failure = true;

  radar_miss_n  = 0;                         /* this round asks for everything itself */
  radar_look_at = 0;

  /*  Settings decide how many frames to ask for; radar_slots is how many
   *  actually got allocated at boot. Taking the smaller of the two means a PSRAM
   *  shortage degrades the animation rather than overrunning the array. */
  int want_frames = settings_frames();
  if (want_frames > radar_slots) want_frames = radar_slots;

  if (now < 1000000000L) {
    strlcpy(radar_msg, "clock not set yet", sizeof(radar_msg));
    return 0;
  }
  if (!radar_png) {
    strlcpy(radar_msg, "no memory for the download", sizeof(radar_msg));
    return 0;
  }

  tls_trust(net);                      /* root bundle with TLS_VERIFY, see tls.h */
  rh.setConnectTimeout(RADAR_CONNECT_MS);
  rh.setTimeout(RADAR_READ_TIMEOUT_MS);
  rh.setReuse(true);

  /*  The set is replaced in place (see the frame store above) - unless the map
   *  itself has changed. Then old and new frames would show different areas, so
   *  the set is emptied first and ui_task holds what is on the glass until the
   *  first new frame arrives. */
  if (!radar_set_fits()) {
    if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
      radar_valid = 0;
      xSemaphoreGive(radar_mux);
    }
    set_mpp = cfg.radar_m_per_px;
    set_lat = radar_lat;
    set_lon = radar_lon;
  }

  int start = radar_lag_min - (int)cfg.radar_step_min;
  if (start < RADAR_BASE_LAG_MIN) start = RADAR_BASE_LAG_MIN;

  uint32_t      base      = 0;
  bool          have_base = false;
  radar_print_t before    = { 0, 0 };   /* the picture of the last frame kept */

  for (int lag = start; lag <= start + 20 && !have_base && WiFi.status() == WL_CONNECTED; lag += 5) {
    wdt_feed();                      /* per request, not per cycle */
    mqtt_poll();                     /* a command need not wait for the whole set */
    give_way(net);
    base = radar_floor5((uint32_t)now) - (uint32_t)lag * 60U;

    uint32_t dl  = 0;
    size_t   len = radar_fetch_twice(rh, net, base, first_failure, retries, dl);
    if (len) {
      before = { len, esp_rom_crc32_le(0, radar_png, len) };
      radar_claim(0);
    }
    if (len && radar_decode_into(0, len, true)) {
      /*  Download and decode timed separately, per frame: the download is
       *  network-paced and mostly idle CPU, the decode is a burst of PSRAM writes,
       *  so anything seen on the glass can be placed in one phase or the other. */
      Log.printf("radar: frame 0 at -%d min, %u B, download %lu ms "
                 "(server %lu, transfer %lu), decode %lu ms\n",
                 lag, (unsigned)len, (unsigned long)dl, (unsigned long)radar_wait_ms,
                 (unsigned long)radar_xfer_ms, (unsigned long)radar_decode_ms);
      radar_publish(0, base, false);
      have_base     = true;
      radar_lag_min = lag;
    }
    else {
      Log.printf("radar: observation at -%d min not fetched after %lu ms (%s)\n",
                 lag, (unsigned long)dl, radar_msg);
      first_failure = false;
    }
  }
  if (!have_base) {
    /*  Every attempt at the observation frame has been refused, so the cycle is
     *  lost either way. If a decode into slot 0 failed, that frame is gone; drop
     *  it, and with it the set, which no longer has its observation. Otherwise
     *  nothing was overwritten and the old set stays on show, marked stale.
     *  Spend the few hundred ms on finding out why. */
    if (radar_busy == 0 && xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
      radar_valid = 0;
      radar_busy  = -1;
      xSemaphoreGive(radar_mux);
    }
    radar_probe();
    return 0;
  }

  got = 1;

  /*  The nowcast is not laid out on the regular grid a fixed step assumes. On the
   *  live server some 5-minute boundaries inside the next hour have a frame and
   *  some answer InvalidDimensionValue, and which ones is not something this end
   *  can work out.
   *
   *  So aim for cfg.radar_step_min, and when a target is refused step on to the
   *  next 5-minute boundary and try that one instead. The loop stays dense, the
   *  spacing stays roughly even when the grid is complete, and every frame carries
   *  the time it actually got rather than the time it was asked for. */
  const uint32_t limit   = base + (uint32_t)cfg.radar_span_min * 60U;
  const int      max_try = (cfg.radar_span_min / 5) + 2;
  uint32_t       want    = base + (uint32_t)cfg.radar_step_min * 60U;
  int            tries   = 0;
  int            refused = 0;
  int            late    = -1;          /* the one left out below, in radar_miss */

  while (got < want_frames && want <= limit && tries < max_try) {
    /*  An upload is waiting for net_task to park (webserver.cpp), or the page has been
     *  switched off: keep what has arrived and stop, rather than go on for the rest of
     *  the set. */
    if (ota_active || !page_on(PAGE_RADAR)) {
      Log.printf("radar: %s - stopping after %d frame%s\n", ota_active ? "upload waiting" : "page switched off",
                 got, got == 1 ? "" : "s");
      break;
    }
    /*  The network has gone: net_task joins it again, and that only between two fetches. */
    if (WiFi.status() != WL_CONNECTED) {
      Log.printf("radar: no WiFi - stopping after %d frame%s\n", got, got == 1 ? "" : "s");
      break;
    }
    tries++;
    wdt_feed();
    mqtt_poll();
    give_way(net);
    /*  A new OpenWeather key: the first weather goes before the rest of the set. */
    if (force_ow) {
      Log.printf("radar: new key, the forecast first - stopping after %d frame%s\n", got, got == 1 ? "" : "s");
      break;
    }

    uint32_t dl  = 0;
    size_t   len = radar_fetch_twice(rh, net, want, first_failure, retries, dl);
    const radar_print_t pic = { len, len ? esp_rom_crc32_le(0, radar_png, len) : 0 };
    if (len) {
      if (radar_repeats(want, (uint32_t)time(NULL), pic, before)) {
        struct tm lt;
        time_t    tt = (time_t)want;
        localtime_r(&tt, &lt);
        Log.printf("radar: %02d:%02d left out after %lu ms, the picture before it again "
                   "(not published yet, or dry)\n", lt.tm_hour, lt.tm_min, (unsigned long)dl);
        late  = radar_missed(want, want + RADAR_LATE_S, got, before);
        want += 300U;
        continue;
      }
      radar_claim(got);
    }
    if (len && radar_decode_into(got, len, false)) {
      Log.printf("radar: frame %d, %u B, download %lu ms "
                 "(server %lu, transfer %lu), decode %lu ms\n",
                 got, (unsigned)len, (unsigned long)dl, (unsigned long)radar_wait_ms,
                 (unsigned long)radar_xfer_ms, (unsigned long)radar_decode_ms);
      /*  Published as it lands: replaces the old frame in this slot, or makes the
       *  loop one longer on the first cycle. */
      radar_publish(got, want, want > (uint32_t)now);
      /*  The same picture a third time: it is dry, and nothing was missed. */
      if (late >= 0 && got == radar_miss[late].at && pic.len == before.len && pic.crc == before.crc)
        radar_miss[late].t = 0;
      before = pic;
      got++;
      want += (uint32_t)cfg.radar_step_min * 60U;
    }
    else {
      struct tm lt;
      time_t    tt = (time_t)want;
      localtime_r(&tt, &lt);
      Log.printf("radar: %02d:%02d not fetched after %lu ms (%s)\n",
                 lt.tm_hour, lt.tm_min, (unsigned long)dl, radar_msg);
      first_failure = false;
      refused++;
      const uint32_t at  = (uint32_t)time(NULL);
      uint32_t       due = at + RADAR_REFUSED_S;
      if (want <= at && want + RADAR_LATE_S > due) due = want + RADAR_LATE_S;
      radar_missed(want, due, got, before);
      want += 300U;                       /* try the next boundary along */
    }
  }

  /*  The new set is complete: whatever the old one had beyond it goes, and so does
   *  a slot whose decode failed and was never filled again. */
  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
    radar_valid = got;
    radar_busy  = -1;
    if (radar_shown >= got) radar_shown = 0;
    xSemaphoreGive(radar_mux);
  }

  if (got) radar_msg[0] = '\0';

  Log.printf("radar: %d frame%s", got, got == 1 ? "" : "s");
  for (int k = 0; k < got; k++) {
    struct tm lt;
    time_t    tt = (time_t)radar_frame[k].t;
    localtime_r(&tt, &lt);
    Log.printf(" %02d:%02d%s", lt.tm_hour, lt.tm_min,
                  radar_frame[k].future ? "*" : "");
  }
  Log.printf("   (* = nowcast, %d of %d boundaries not fetched)\n",
                refused, tries);
  radar_plan_look();
  return got;
}

/*  The published set is contiguous, so stepping it is modular arithmetic - with
 *  two exceptions. The busy slot is skipped. And while a refresh is half done the
 *  front of the set is new and the back still old, which would show the time
 *  where they meet twice (a new frame carries the time of the old one after it):
 *  a frame that is not newer than the one it would follow is skipped too. Slot 0
 *  always starts a new round. */
int radar_next_frame(int from)
{
  int n = radar_valid;
  if (n <= 0) return -1;
  if (from < 0 || from >= n) from = n - 1;

  uint32_t t_prev = radar_frame[from].t;
  int      k      = from;
  for (int i = 0; i < n; i++) {
    k = (k + 1) % n;
    if (k == radar_busy) continue;
    if (k == 0 || radar_frame[k].t > t_prev) return k;
  }
  return (radar_busy == 0) ? -1 : 0;
}

/*  PNGdec calls back once per decoded row. Returning 1 carries on; returning 0
 *  makes PNGdec set PNG_QUIT_EARLY and stop, so rows past the bottom of the screen
 *  are skipped rather than refused. */
static uint8_t     *png_target = NULL;   /* the frame being decoded into */
/*  Where png_draw_cb also writes the palette in RGB565, for /api/radar.bmp to
 *  expand indices through from loop(). NULL is allowed and simply skips it. */
static uint16_t    *png_pal    = NULL;

/*  One PNG palette entry (R, G, B) as an RGB565 word (the CPU's order: red in the top
 *  bits), what the painter's blit8() and /api/radar.bmp expand the indices through. */
static uint16_t png_pal_entry(const uint8_t *e)
{
  return rgb565(e[0], e[1], e[2]);
}

static int png_draw_cb(PNGDRAW *pDraw)
{
  if (!png_target) return 0;

  if (pDraw->y >= SCREEN_H || pDraw->iWidth > SCREEN_W) return 1;

  /*  The frames are 8-bit palette indices, so the DWD's own indices go in untouched
   *  and getLineAsRGB565() is out of the path entirely: one byte a pixel, row stride
   *  equal to the width, so a row is a memcpy. The painter's blit8() applies the
   *  palette on the way into the 16-bit page buffer.
   *
   *  The palette comes with row 0 and belongs to this image alone: GeoServer
   *  requantises per frame, so two frames five minutes apart do not share one.
   *  256 palette entries once per frame are nothing against 150 kB of
   *  pixels. Entries past the image's own count are never indexed. */
  if (pDraw->y == 0 && pDraw->pPalette) {
    if (png_pal) {
      for (int i = 0; i < 256; i++) png_pal[i] = png_pal_entry(pDraw->pPalette + i * 3);
    }
  }

  if (pDraw->pPixels) {
    uint8_t *row = png_target + (size_t)pDraw->y * SCREEN_W;
    memcpy(row, pDraw->pPixels, (size_t)pDraw->iWidth);
  }

  return 1;
}

/*  A PNG is an 8-byte signature followed by IHDR: 4-byte length, "IHDR", then
 *  width(4) height(4) bit-depth(1) colour-type(1) compression(1) filter(1)
 *  interlace(1). Colour type 3 is palette, 6 truecolor+alpha; PNGdec cannot decode
 *  an interlaced (Adam7) image. A complete file ends with the 12-byte IEND chunk. */
static void png_report(const uint8_t *p, size_t n)
{
  if (n < 33) {
    Log.printf("radar: only %u bytes, too short for an IHDR\n", (unsigned)n);
    return;
  }
  uint32_t w = ((uint32_t)p[16] << 24) | ((uint32_t)p[17] << 16) |
               ((uint32_t)p[18] <<  8) |  (uint32_t)p[19];
  uint32_t h = ((uint32_t)p[20] << 24) | ((uint32_t)p[21] << 16) |
               ((uint32_t)p[22] <<  8) |  (uint32_t)p[23];

  Log.printf("radar: IHDR %ux%u depth=%u colour=%u compr=%u filter=%u "
                "interlace=%u\n",
                (unsigned)w, (unsigned)h, p[24], p[25], p[26], p[27], p[28]);
  Log.printf("radar: IEND present: %s\n",
                (n >= 12 && memcmp(p + n - 8, "IEND", 4) == 0)
                  ? "yes, file is complete"
                  : "NO - the body is truncated");
}

/*  Decodes the PNG now sitting in radar_png into frame `k`'s own image.
 *
 *  Nothing else may be reading that frame: the caller has claimed it as
 *  radar_busy, which is what makes it safe to do this without holding a lock for
 *  the length of a decode.
 *
 *  `verbose` prints the image's own description, which is worth having once per
 *  fetch cycle rather than for every frame. */
static bool radar_decode_into(int k, size_t len, bool verbose)
{
  if (k < 0 || k >= radar_slots || !radar_frame[k].img || len == 0) return false;

  uint8_t     *dst = radar_frame[k].img;
  uint8_t     *buf = radar_png;
  uint32_t     t0  = millis();

  struct PngLock {                       /* there are four ways out of here */
    PngLock()  { xSemaphoreTake(png_mux, portMAX_DELAY); }
    ~PngLock() { xSemaphoreGive(png_mux); }
  } lock;

  int rc = png.openRAM(buf, (int)len, png_draw_cb);
  if (rc != PNG_SUCCESS) {
    snprintf(radar_msg, sizeof(radar_msg), "PNG open failed, rc %d", rc);
    png_report(buf, len);
    return false;
  }

  int w = png.getWidth();
  int h = png.getHeight();
  if (verbose) {
    Log.printf("radar: %u bytes PNG, %dx%d, %d bpp, pixel type %d\n",
                  (unsigned)len, w, h, png.getBpp(), png.getPixelType());
  }

  /* png_draw_cb copies iWidth bytes into a SCREEN_W wide row, so refuse a wider
   * image rather than overrun it. */
  if (w > SCREEN_W) {
    snprintf(radar_msg, sizeof(radar_msg), "image %d px wide, max %d", w, SCREEN_W);
    png.close();
    return false;
  }
  /*  And another format than the one asked for: PNGdec's two rows have room for png8 alone
   *  (PNG_MAX_BUFFERED_PIXELS, platformio.ini), and nothing in the library minds. */
  if (png.getPixelType() != PNG_PIXEL_INDEXED || png.getBpp() != 8) {
    snprintf(radar_msg, sizeof(radar_msg), "not a png8: pixel type %d, %d bits", png.getPixelType(), png.getBpp());
    png.close();
    return false;
  }
  if (verbose && (w != SCREEN_W || h != SCREEN_H)) {
    Log.printf("radar: server returned %dx%d, expected %dx%d\n",
                  w, h, SCREEN_W, SCREEN_H);
  }

  /*  Index 0, not a colour: the frame is 8-bit indexed. */
  memset(dst, 0, (size_t)SCREEN_W * SCREEN_H);

  png_target = dst;
  png_pal    = radar_frame[k].pal;
  rc         = png.decode(NULL, 0);
  /*  Captured before close(), and separately from rc, because they are not the same
   *  namespace: DecodePNG() returns a bare 1 for "failed" - not an error code - and
   *  puts the reason in iError, which getLastError() reads. */
  int err    = png.getLastError();
  png_target = NULL;
  png_pal    = NULL;
  png.close();

  if (rc != PNG_SUCCESS) {
    static const char *why[] = { "success", "invalid parameter", "decode error",
                                 "out of memory", "no buffer",
                                 "unsupported feature", "invalid file",
                                 "too big for PNG_MAX_BUFFERED_PIXELS",
                                 "quit early" };
    snprintf(radar_msg, sizeof(radar_msg), "PNG decode failed, rc %d, error %d (%s)",
             rc, err,
             (err >= 0 && err < (int)(sizeof(why) / sizeof(why[0]))) ? why[err]
                                                                     : "unknown");
    png_report(buf, len);
    return false;
  }

  radar_decode_ms = millis() - t0;
  return true;
}

/*  The map of the flights page: unpacked straight into the page buffer LVGL is drawing,
 *  darker by `dim` / 256, which costs nothing as it only touches the palette. Rows go
 *  through the painter's pushImage(), so the byte order stays its business.
 *
 *  Unpacking takes 40 ms on the P4, for a picture that changes when the place or the scale
 *  does. That board has the PSRAM to keep it unpacked (map_img), and its DMA copies it in 8 ms. */
static LvPaint     *map_target = NULL;
static uint16_t     map_dim    = 256;
static uint16_t     map_pal[256];
static uint16_t    *map_row    = NULL;        /* SCREEN_W pixels, PSRAM */
#if PANEL_ACCEL
static uint16_t    *map_img    = NULL;        /* SCREEN_W x SCREEN_H pixels, PSRAM         */
static uint32_t     map_key[3] = {};          /* what is in it; see radar_draw_map()       */
#endif

static int png_map_cb(PNGDRAW *d)
{
  if (d->y >= SCREEN_H || d->iWidth > SCREEN_W || !d->pPixels || !map_target) return 1;
  if (d->y == 0 && d->pPalette) {
    for (int i = 0; i < 256; i++) {
      uint8_t e[3];
      for (int k = 0; k < 3; k++) e[k] = (uint8_t)((d->pPalette[i * 3 + k] * map_dim) >> 8);
      map_pal[i] = png_pal_entry(e);
    }
  }
  for (int x = 0; x < d->iWidth; x++) map_row[x] = map_pal[d->pPixels[x]];
#if PANEL_ACCEL
  if (map_img) {
    memcpy(map_img + (size_t)d->y * SCREEN_W, map_row, (size_t)d->iWidth * 2);
    return 1;
  }
#endif
  map_target->pushImage(0, d->y, d->iWidth, 1, map_row);
  return 1;
}

bool radar_draw_map(LvPaint &s, const uint8_t *buf, size_t len, uint16_t dim)
{
  if (!map_row) map_row = (uint16_t *)heap_caps_malloc(SCREEN_W * 2, MALLOC_CAP_SPIRAM);
#if PANEL_ACCEL
  /*  The same picture as last time? By its length and the CRC of its last block of data, in
   *  front of the 12 bytes that end a PNG: that block holds the checksum of all pixels. */
  if (len < 64) return false;
  uint32_t key[3] = { (uint32_t)len, dim, 0 };
  memcpy(&key[2], buf + len - 16, 4);
  if (map_img && memcmp(key, map_key, sizeof(key)) == 0) {
    s.pushImage(0, 0, SCREEN_W, SCREEN_H, map_img);
    return true;
  }
  if (!map_img) map_img = (uint16_t *)heap_caps_aligned_calloc(ACCEL_ALIGN, SCREEN_H, SCREEN_W * 2, MALLOC_CAP_SPIRAM);
  map_key[0] = 0;
#endif
  /*  A frame takes 20 to 80 ms to decode; longer than that somebody is stuck. */
  if (!map_row || !png_mux || xSemaphoreTake(png_mux, pdMS_TO_TICKS(400)) != pdTRUE) return false;
  bool ok = false;
  if (png.openRAM((uint8_t *)buf, (int)len, png_map_cb) == PNG_SUCCESS) {
    /*  png8, like the frames; anything else would need another row conversion. */
    if (png.getWidth() <= SCREEN_W && png.getPixelType() == PNG_PIXEL_INDEXED && png.getBpp() == 8) {
      map_target = &s;
      map_dim    = dim;
      ok = png.decode(NULL, 0) == PNG_SUCCESS;
      map_target = NULL;
    }
    png.close();
  }
  xSemaphoreGive(png_mux);
#if PANEL_ACCEL
  if (ok && map_img) {
    memcpy(map_key, key, sizeof(key));
    s.pushImage(0, 0, SCREEN_W, SCREEN_H, map_img);
  }
#endif
  return ok;
}

/*  One refresh of the whole animation. Returns true if any frame arrived. */
bool net_radar_cycle(void)
{
  bool ok = false;

  if (WiFi.status() != WL_CONNECTED) {
    strlcpy(radar_msg, "no WiFi", sizeof(radar_msg));
  }
  else {
    ok = (radar_fetch_all() > 0);
  }

  /*  An upstream hiccup should not cost the picture. A failed fetch leaves the decoded
   *  frames and the composition ui_task made from them alone: keep showing what is there
   *  and mark it stale, and only fall back to the message page when there has never been
   *  anything to show. */
  if (ok) {
    radar_state = RADAR_OK;
    radar_stale = false;
  }
  else if (radar_state == RADAR_OK) {
    radar_stale = true;
  }
  else {
    radar_state = RADAR_ERR;
    radar_stale = false;
  }
  radar_dirty = true;

  Log.printf("radar: state=%u valid=%d stale=%d lag=%ld decode=%lu ms "
                "msg=\"%s\" dram=%lu/%lu low=%lu psram=%lu\n",
                (unsigned)radar_state, radar_valid, (int)radar_stale,
                (long)radar_lag_min, (unsigned long)radar_decode_ms, radar_msg,
                (unsigned long)dram_free(), (unsigned long)dram_largest(),
                (unsigned long)dram_low(),
                (unsigned long)ESP.getFreePsram());
  return ok;
}

/*  The frame buffers stay: they were allocated before the heap got crowded, and a page that is
 *  switched on again needs them back. */
void radar_drop(void)
{
  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(1000)) == pdTRUE) {
    radar_valid = 0;
    radar_busy  = -1;
    xSemaphoreGive(radar_mux);
  }
  radar_look_at = 0;
  radar_state  = RADAR_EMPTY;
  radar_stale  = false;
  radar_msg[0] = '\0';
  radar_dirty  = true;
}

/*--------------------------------------------------------------------------------------
 *  Allocation, once at boot
 *------------------------------------------------------------------------------------*/

/*  A PSRAM shortage cuts the number of frames rather than failing: with a single
 *  frame the radar page is a still picture, which beats a blank one. */
void radar_begin(void)
{
  radar_mux = xSemaphoreCreateMutex();
  png_mux   = xSemaphoreCreateMutex();
  radar_png = (uint8_t *)ps_malloc(RADAR_PNG_MAX);

  /*  PSRAM first, DRAM only if PSRAM has none. */
  radar_frame = (radar_frame_t *)heap_caps_calloc(RADAR_FRAMES, sizeof(radar_frame_t),
                                                  MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!radar_frame)
    radar_frame = (radar_frame_t *)heap_caps_calloc(RADAR_FRAMES, sizeof(radar_frame_t), CAP_DRAM8);
  if (!radar_frame) {
    Log.println("radar store: no memory for the frame table, radar off");
    return;
  }

  for (int k = 0; k < RADAR_FRAMES; k++) {
    /*  8-bit indexed: half the memory of RGB565, and index 0 everywhere to start. */
    radar_frame[k].img    = (uint8_t *)heap_caps_calloc(1, (size_t)SCREEN_W * SCREEN_H,
                                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    radar_frame[k].t      = 0;
    radar_frame[k].future = false;
    if (!radar_frame[k].img) break;
    radar_slots++;
  }

  Log.printf("radar store: %d of %d frames x %u kB indexed = %u kB "
                "(16-bit would be %u kB), download buffer %s\n",
                radar_slots, (int)RADAR_FRAMES,
                (unsigned)(SCREEN_W * SCREEN_H / 1024),
                (unsigned)((size_t)radar_slots * SCREEN_W * SCREEN_H / 1024),
                (unsigned)((size_t)radar_slots * SCREEN_W * SCREEN_H * 2 / 1024),
                radar_png ? "ok" : "FAILED");
  Log.printf("PNG decoder: %lu bytes in internal SRAM   dram %lu/%lu   psram %lu\n",
                (unsigned long)sizeof(PNG),
                (unsigned long)dram_free(), (unsigned long)dram_largest(),
                (unsigned long)ESP.getFreePsram());
}

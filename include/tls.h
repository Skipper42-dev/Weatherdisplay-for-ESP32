/*======================================================================================
 *  tls.h - certificate checking for the HTTPS fetches, and what it costs
 *
 *  Two build flags, both set in [common] of platformio.ini:
 *
 *  TLS_VERIFY = 1   every HTTPS connection checks the server's certificate chain
 *                   against ESP-IDF's built-in root bundle (Mozilla's list, ~70 kB
 *                   of flash, linked only when used), and OpenWeather - whose URL
 *                   carries the API key - and the DWD pollen file, which plain HTTP
 *                   would give as well, are fetched over HTTPS (TLS_HTTP_SCHEME).
 *             = 0   no check (setInsecure()), and those two over plain HTTP: only to
 *                   measure what the checking costs.
 *
 *  TLS_PROBE  = 1   one log line per fetch with what it cost:
 *
 *    tls owm     verify  ok      812 ms  dram 47300 -> min 38120 (-9180), after 47296 (-4)  psram min -21 kB
 *
 *                   "min" is the least internal RAM that was free at any moment of
 *                   the fetch (ESP-IDF's local low-water window), "after" the free
 *                   RAM once the client is gone - a difference there would be a
 *                   leak. The window is global: anything else that allocates during
 *                   the fetch (the web server, say) shows up in it too.
 *
 *  Time: a certificate check needs the clock - every fetch here runs after the NTP
 *  sync.
 *====================================================================================*/
#pragma once
#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include "app.h"
#include "logring.h"

#ifndef TLS_VERIFY
#define TLS_VERIFY 0
#endif
#ifndef TLS_PROBE
#define TLS_PROBE 0
#endif

/*  The scheme for the servers that answer over plain HTTP as well. */
#if TLS_VERIFY
#define TLS_HTTP_SCHEME "https://"
#else
#define TLS_HTTP_SCHEME "http://"
#endif

/*  The longest a TLS handshake may take, in seconds. The library's own limit is 120 s, and
 *  HTTPClient's setConnectTimeout() covers the TCP connect only: the DWD's server has let
 *  a handshake hang for 50.8 s before it reset it, and net_task fetches nothing else
 *  meanwhile. The slowest complete fetches take about 3 s. The limit is looked at between
 *  the steps of the handshake, so one long calculation can overrun it. */
#define TLS_HANDSHAKE_S  15

/*  The client for every HTTPS fetch: WiFiClientSecure with that limit and a readBytes()
 *  that waits.
 *
 *  NetworkClient::readBytes() gives up as soon as read() returns -1 - which over TLS also
 *  means "nothing there yet". HTTPClient::writeToStream() reads the CR LF behind each block
 *  of a chunked reply with it, and if those two bytes come a moment after the block, the
 *  whole reply is lost with "read error -11" (Arduino core 4.0.0). The DWD sends its maps
 *  in blocks of 8184 B, so a radar frame failed after 40920 = 5 x 8184 B.
 *  This one waits for the rest as long as setTimeout() says, or until the connection is
 *  closed. */
class TlsClient : public WiFiClientSecure {
public:
  TlsClient() { setHandshakeTimeout(TLS_HANDSHAKE_S); }    /* stop() keeps it */

  using WiFiClientSecure::readBytes;
  size_t readBytes(char *buf, size_t n) override
  {
    size_t   got = 0;
    uint32_t t0  = millis();
    while (got < n) {
      const int r = read((uint8_t *)buf + got, n - got);
      if (r > 0) { got += (size_t)r; t0 = millis(); continue; }
      if (!connected() || millis() - t0 >= getTimeout()) break;
      delay(1);
    }
    return got;
  }
};

/*  Why a connection could not be set up: the code, 0 for none (the name was not found, or
 *  the last set-up went well - the library then keeps the socket's number there), and the
 *  text to go with it. mbedtls has no text for the two that happen most: -1 is the
 *  library's own, for a TCP connect that failed and for TLS_HANDSHAKE_S alike; -0x0050 is
 *  a connection the other side reset. */
static inline int tls_error(WiFiClientSecure &c, char *out, size_t n)
{
  const int e = c.lastError(out, n);
  if (e >= 0) { out[0] = '\0'; return 0; }
  if (e == -1)           strlcpy(out, "no connection within the time limit, or refused", n);
  else if (e == -0x0050) strlcpy(out, "reset by the other side", n);
  return e;
}

/*  How this build trusts a server: the root bundle, or not at all. */
static inline void tls_trust(TlsClient &c)
{
#if TLS_VERIFY
  c.useBuiltinCACertBundle();
#else
  c.setInsecure();
#endif
}

static inline const char *tls_mode(void)
{
  return TLS_VERIFY ? "verify" : "insecure";
}

static inline bool tls_is_https(const char *url)
{
  return strncmp(url, "https://", 8) == 0;
}

/*  Measures one fetch. Declare it BEFORE the client objects, so that it is
 *  destroyed after them and "after" sees the TLS context freed:
 *
 *      TlsProbe probe("air", tls_is_https(url));
 *      TlsClient tls;  HTTPClient h;  ...
 *      int code = h.GET();
 *      probe.result(code, &tls);
 */
inline int tls_running = 0;                /* fetches under way: what can wait leaves the memory to them */

class TlsProbe {
public:
  TlsProbe(const char *name, bool https = true)
  {
    __atomic_add_fetch(&tls_running, 1, __ATOMIC_RELAXED);
#if TLS_PROBE
    name_  = name;
    https_ = https;
    d0_    = (uint32_t)heap_caps_get_free_size(CAP_DRAM8);
    p0_    = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    dram_low_before = dram_low();          /* see dram_low() in app.h */
    mon_   = heap_caps_monitor_local_minimum_free_size_start() == ESP_OK;
    t0_    = millis();
#else
    (void)name; (void)https;
#endif
  }

  /*  The fetch's outcome; with a failed TLS client, its last mbedtls error. */
  void result(int code, WiFiClientSecure *c = nullptr)
  {
#if TLS_PROBE
    code_ = code;
    if (code < 0 && c) {
      char e[72];
      int  n = tls_error(*c, e, sizeof(e));
      if (n) snprintf(err_, sizeof(err_), "tls -0x%04X %s", (unsigned)-n, e);
    }
#else
    (void)code; (void)c;
#endif
  }

  ~TlsProbe()
  {
    __atomic_sub_fetch(&tls_running, 1, __ATOMIC_RELAXED);
#if TLS_PROBE
    const uint32_t ms   = millis() - t0_;
    uint32_t       dmin = d0_, pmin = p0_;
    if (mon_) {
      dmin = (uint32_t)heap_caps_get_minimum_free_size(CAP_DRAM8);
      pmin = (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
      heap_caps_monitor_local_minimum_free_size_stop();
      if (pmin && pmin < psram_low_fetch) psram_low_fetch = pmin;      /* psram_low(), app.h */
    }
    const uint32_t d1 = (uint32_t)heap_caps_get_free_size(CAP_DRAM8);
    char res[20];
    if (code_ == 200)              snprintf(res, sizeof(res), "ok");
    else if (code_ == INT32_MIN)   snprintf(res, sizeof(res), "-");
    else                           snprintf(res, sizeof(res), "HTTP %d", code_);
    Log.printf("tls %-7s %-8s %-8s %5lu ms  dram %lu -> min %lu (%+ld), after %lu (%+ld)  "
               "psram min %+ld kB%s%s%s\n",
               name_, https_ ? tls_mode() : "plain", res, (unsigned long)ms,
               (unsigned long)d0_, (unsigned long)dmin, (long)dmin - (long)d0_,
               (unsigned long)d1, (long)d1 - (long)d0_,
               ((long)pmin - (long)p0_) / 1024,
               mon_ ? "" : "  (window busy)",
               err_[0] ? "  " : "", err_);
#endif
  }

private:
#if TLS_PROBE
  const char *name_  = "";
  bool        https_ = true;
  bool        mon_   = false;
  uint32_t    d0_ = 0, p0_ = 0, t0_ = 0;
  int         code_  = INT32_MIN;
  char        err_[96] = "";
#endif
};

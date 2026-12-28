/*======================================================================================
 *  wifi_watch - see include/wifi_watch.h
 *
 *  Two tasks: the events come on the core's event task, which only notes and logs them;
 *  everything that acts on the radio is done by net_task, in wifi_watch().
 *====================================================================================*/
#include "wifi_watch.h"
#include "logring.h"
#include "settings.h"          /* L() */

#include <WiFi.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <lwip/icmp.h>
#include <lwip/inet_chksum.h>
#include <lwip/ip4.h>
#include <lwip/sockets.h>
#include <time.h>

#define GIVEN_UP_MS     10000UL             /* no event for so long: the core has stopped trying. One
                                               attempt of its own takes 3 to 8 s              */
#define NO_ADDRESS_MS   25000UL             /* joined, but the router gives no address        */
#define RADIO_MS        (3UL * 60000UL)     /* without the network: start the radio anew ...  */
#define RADIO_MAX_MS    (30UL * 60000UL)    /* ... then after twice the time, up to this      */
#define PING_FIRST_MS   10000UL
#define PING_MS         60000UL
#define PING_AGAIN_MS   5000UL              /* after one that was not answered                */
#define PING_WAIT_MS    1000
#define PING_LOST_MAX   4
#define PING_ID         0x5744
#define OFTEN_MS        (24UL * 3600000UL)  /* two losses within this: no more power saving   */

/*  Beside the driver's reasons (wifi_err_reason_t, 1 and up). */
#define WHY_NO_ADDRESS  0                   /* the address was lost                           */
#define WHY_MUTE        255                 /* the router answers no ping                     */

/*----- what the events say; written on the event task and, by gone(), on net_task -----------*/
static volatile bool     up       = false;  /* joined, with an address                        */
static volatile bool     linked   = false;  /* joined, with an address or without             */
static volatile uint32_t event_ms = 0;      /* the last event: while they come, the core is at it */
static volatile uint32_t up_ms    = 0;
static volatile uint32_t lost_ms  = 0;
static volatile uint32_t before_ms = 0;     /* the loss before the last one                   */
static volatile uint8_t  tried    = 0;      /* the reason of the last failed attempt          */

static volatile uint32_t drops    = 0;
static volatile uint8_t  drop_why = 0;
static volatile uint32_t drop_at  = 0;      /* Unix time, 0 without a clock                   */
static volatile uint32_t drop_s   = 0;      /* how long it was, once it is over               */

/*----- net_task only ------------------------------------------------------------------------*/
static bool     begun = false;
static uint32_t radio_ms, radio_wait = RADIO_MS;
static uint32_t joins = 0;                  /* our own attempts since the loss                */

#ifdef LVGL_TEST
static volatile bool test_mute  = false;
static volatile bool test_radio = false;

/*  At once and not in wifi_watch(): a loss does not wait for the end of a fetch either. Half
 *  a second for the answer to the browser. */
void wifi_test(int what)
{
  static esp_timer_handle_t timer = nullptr;
  if (what == 2) { test_mute = true; return; }
  test_radio = what == 3;
  const esp_timer_create_args_t a = { .callback = [](void *) { esp_wifi_disconnect(); }, .name = "wifi_test" };
  if (timer || esp_timer_create(&a, &timer) == ESP_OK) esp_timer_start_once(timer, 500000);
}
#endif

static const char *why_name(uint8_t why)
{
  if (why == WHY_NO_ADDRESS) return "address lost";
  if (why == WHY_MUTE)       return "router silent";
  return WiFi.STA.disconnectReasonName((wifi_err_reason_t)why);
}

/*  "45 s", "12 min", "3 h 20 min" */
static void span(uint32_t s, char *out, size_t n)
{
  if (s < 120)       snprintf(out, n, "%lu s", (unsigned long)s);
  else if (s < 7200) snprintf(out, n, "%lu min", (unsigned long)(s / 60));
  else               snprintf(out, n, "%lu h %lu min", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60));
}

static void gone(uint8_t why, int rssi)
{
  const uint32_t now = millis();
  const time_t   t   = time(NULL);
  char           d[24];
  up        = false;
  before_ms = lost_ms;
  lost_ms   = now;
  tried     = 0;
  drop_why  = why;
  drop_at   = t > 1700000000 ? (uint32_t)t : 0;
  drop_s    = 0;
  drops     = drops + 1;
  span((now - up_ms) / 1000, d, sizeof(d));
  Log.printf("[wifi] lost after %s: reason %u %s, %d dBm, loss %lu since the start\n",
             d, (unsigned)why, why_name(why), rssi, (unsigned long)drops);
}

static void on_event(arduino_event_id_t id, arduino_event_info_t info)
{
  switch (id) {
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: {
      uint8_t why = info.wifi_sta_disconnected.reason;
      if (!why) why = WIFI_REASON_UNSPECIFIED;
      event_ms = millis();
      linked   = false;
      if (up) gone(why, info.wifi_sta_disconnected.rssi);
      /*  A failed attempt; the same reason over and over fills the log for nothing, and
       *  ASSOC_LEAVE is what our own attempts begin with. */
      else if (why != tried && why != WIFI_REASON_ASSOC_LEAVE) {
        tried = why;
        Log.printf("[wifi] not joined: reason %u %s\n", (unsigned)why, why_name(why));
      }
      break;
    }
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      event_ms = millis();
      linked   = true;
      break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:
      event_ms = millis();
      if (up) gone(WHY_NO_ADDRESS, WiFi.RSSI());
      break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP: {
      event_ms = millis();
      linked   = true;
      if (up) break;                        /* the address was only renewed */
      up_ms = event_ms;
      if (drops) {
        char d[24];
        drop_s = (up_ms - lost_ms) / 1000;
        span(drop_s, d, sizeof(d));
        Log.printf("[wifi] back after %s, channel %d, %d dBm\n", d, (int)WiFi.channel(), (int)WiFi.RSSI());
      }
      up = true;
      break;
    }
    default:
      break;
  }
}

/*  The stored network again. The driver still has its name and password, so neither is
 *  needed here. The disconnect first, or a half-finished attempt would be in the way. */
static void join(void)
{
  joins++;
  WiFi.disconnect(false, false, 200);
  WiFi.begin();
  event_ms = millis();
}

/*  Off and on again, without taking the network interface down: the status page, mDNS and
 *  MQTT hang on that. */
static void radio_restart(void)
{
  WiFi.setAutoReconnect(false);             /* or the core tries to join in between */
  WiFi.disconnect(false, false, 200);
  const esp_err_t off = esp_wifi_stop();
  delay(200);
  const esp_err_t on  = esp_wifi_start();
  delay(100);
  WiFi.setAutoReconnect(true);
  if (off != ESP_OK || on != ESP_OK) {
    Log.printf("[wifi] radio: stop %s, start %s\n", esp_err_to_name(off), esp_err_to_name(on));
  }
}

/*  One echo request. True also if none could be sent for want of a socket: that says
 *  nothing about the router. */
static bool ping(uint32_t ip)
{
  static uint16_t seq = 0;
  struct { struct icmp_echo_hdr h; uint8_t data[24]; } p;
  bool ok = false;

#ifdef LVGL_TEST
  if (test_mute) return false;
#endif
  const int s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
  if (s < 0) return true;
  struct timeval tv = { PING_WAIT_MS / 1000, (PING_WAIT_MS % 1000) * 1000 };
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

  memset(&p, 0, sizeof(p));
  ICMPH_TYPE_SET(&p.h, ICMP_ECHO);
  p.h.id     = PP_HTONS(PING_ID);
  p.h.seqno  = lwip_htons(++seq);
  p.h.chksum = inet_chksum(&p, sizeof(p));

  struct sockaddr_in to;
  memset(&to, 0, sizeof(to));
  to.sin_family      = AF_INET;
  to.sin_addr.s_addr = ip;

  if (sendto(s, &p, sizeof(p), 0, (struct sockaddr *)&to, sizeof(to)) == (int)sizeof(p)) {
    const uint32_t t0 = millis();
    while (!ok && millis() - t0 < PING_WAIT_MS) {
      uint8_t in[96];                       /* the socket sees every ICMP packet, with its IP header */
      const int n = recv(s, in, sizeof(in), 0);
      if (n < (int)sizeof(struct ip_hdr)) break;
      const int off = IPH_HL_BYTES((struct ip_hdr *)in);
      struct icmp_echo_hdr r;
      if (n < off + (int)sizeof(r)) continue;
      memcpy(&r, in + off, sizeof(r));
      ok = r.type == ICMP_ER && r.id == p.h.id && r.seqno == p.h.seqno;
    }
  }
  close(s);
  return ok;
}

/*  Whether the router is still there. Only a router that has answered before counts as
 *  silent when it does not: some never answer. */
static void router_check(uint32_t now)
{
  static uint32_t of = 0, next = 0;         /* the connection this is about, by its start */
  static bool     answers = false;
  static int      lost = 0;

  if (of != up_ms) {
    of   = up_ms;
    next = now + PING_FIRST_MS;
    lost = 0;
    return;
  }
  if ((int32_t)(now - next) < 0) return;
  if (ping((uint32_t)WiFi.gatewayIP())) {
    if (!answers) Log.println("[wifi] the router answers a ping, asked every minute from now on");
    answers = true;
    lost    = 0;
    next    = millis() + PING_MS;
    return;
  }
  next = millis() + (answers ? PING_AGAIN_MS : PING_MS);
  if (!answers || ++lost < PING_LOST_MAX || !up) return;
  gone(WHY_MUTE, WiFi.RSSI());
  join();
}

void wifi_watch_begin(void)
{
  WiFi.onEvent(on_event);
  const bool     joined = WiFi.status() == WL_CONNECTED;
  const uint32_t now    = millis();
  linked   = joined;
  up_ms    = now;
  event_ms = now;
  lost_ms  = now;
  up       = joined;
  begun    = true;
}

void wifi_watch(void)
{
  static uint32_t seen  = 0;                /* the losses already looked at */
  bool            force = false;
  const uint32_t  now   = millis();
  if (!begun) return;

#ifdef LVGL_TEST
  if (!up) { test_mute = false; force = test_radio; test_radio = false; }
#endif

  /*  By the count and not by the state: a fetch can take half a minute, and the network can
   *  go and come back within it. */
  if (seen != drops) {
    seen       = drops;
    joins      = 0;
    radio_ms   = lost_ms;
    radio_wait = RADIO_MS;
    if (seen > 1 && lost_ms - before_ms < OFTEN_MS && WiFi.getSleep() != WIFI_PS_NONE) {
      WiFi.setSleep(false);
      Log.println("[wifi] lost twice within a day: power saving off until the next start");
    }
  }
  if (up) {
    router_check(now);
    return;
  }

  /*  Signed: an event can have come in since `now` was read. */
  if (force || (int32_t)(now - radio_ms) >= (int32_t)radio_wait) {
    char d[24];
    span((now - lost_ms) / 1000, d, sizeof(d));
    Log.printf("[wifi] without the network for %s, %lu attempts of our own: radio started anew\n",
               d, (unsigned long)joins);
    radio_ms   = now;
    radio_wait = radio_wait * 2 < RADIO_MAX_MS ? radio_wait * 2 : RADIO_MAX_MS;
    radio_restart();
    join();
  }
  else if ((int32_t)(now - event_ms) >= (int32_t)(linked ? NO_ADDRESS_MS : GIVEN_UP_MS)) {
    if (!joins || linked) {
      Log.printf("[wifi] %s, joining again\n", linked ? "joined, but no address from the router"
                                                      : "the core has stopped trying");
    }
    join();
  }
}

uint32_t wifi_drops(void)
{
  return drops;
}

void wifi_last_drop(char *s, size_t n)
{
  char      at[20] = "--:--", d[24], why[48];
  struct tm lt;
  time_t    t = drop_at;
  if (n) s[0] = '\0';
  if (!drops) return;
  if (t) { localtime_r(&t, &lt); strftime(at, sizeof(at), L("%d.%m. %H:%M", "%d %b %H:%M"), &lt); }
  span(drop_s, d, sizeof(d));
  if (drop_why == WHY_NO_ADDRESS) strlcpy(why, L("Adresse verloren", "address lost"), sizeof(why));
  else if (drop_why == WHY_MUTE)  strlcpy(why, L("Router antwortete nicht", "router did not answer"), sizeof(why));
  else snprintf(why, sizeof(why), L("Grund %u %s", "reason %u %s"), (unsigned)drop_why, why_name(drop_why));
  snprintf(s, n, L("zuletzt %s, %s lang, %s", "last on %s, for %s, %s"), at, up ? d : "?", why);
}

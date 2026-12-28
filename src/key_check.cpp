/*======================================================================================
 *  key_check — see include/key_check.h
 *====================================================================================*/
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "psram_json.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "key_check.h"
#include "secret_store.h"
#include "tasks.h"
#include "settings.h"           /* L() */
#include "logring.h"
#include "tls.h"

#define CHECK_TIMEOUT_MS  12000
#define KEY_LEN_MAX       64
#define BODY_MAX          2048

enum { JOB_KEYS = 1, JOB_MQTT = 2 };

typedef struct {
  uint8_t    kind;
  bool       burn;
  bool       has_ow, has_google, has_aero, has_webpw;
  char       ow[KEY_LEN_MAX + 1];
  char       google[KEY_LEN_MAX + 1];
  char       aero[KEY_LEN_MAX + 1];
  char       webpw[KEY_LEN_MAX + 1];
  mqtt_cfg_t mq;
} job_t;

static SemaphoreHandle_t mux = NULL;
static job_t             job;              /* queued, under mux                     */
static job_t             run;              /* net_task's working copy               */
static volatile uint8_t  state  = KEYJOB_IDLE;
static uint32_t          job_id = 0;
static char              result[320] = "";

void keyjob_begin(void)
{
  if (!mux) mux = xSemaphoreCreateMutex();
}

/*----- what a value may look like -------------------------------------------------------
 *  Checked before anything is queued, so that a stray space or a pasted URL is
 *  reported at once - and so that nothing ends up in a URL that would change it. */
static bool charset_ok(const char *s, const char *extra)
{
  for (; *s; s++)
    if (!isalnum((unsigned char)*s) && !strchr(extra, *s)) return false;
  return true;
}

static bool form_ok(const char *ow, const char *google, const char *aero, const char *webpw,
                    char *err, size_t errlen)
{
  if (ow) {
    size_t l = strlen(ow);
    if (l < 16 || l > KEY_LEN_MAX || !charset_ok(ow, "")) {
      snprintf(err, errlen, "%s", L("OpenWeather-Key: 16 bis 64 Buchstaben und Ziffern, "
                                    "ohne Leerzeichen",
                                    "OpenWeather key: 16 to 64 letters and digits, no spaces"));
      return false;
    }
  }
  if (google && *google) {
    size_t l = strlen(google);
    if (l < 30 || l > KEY_LEN_MAX || !charset_ok(google, "-_")) {
      snprintf(err, errlen, "%s", L("Google-Key: 30 bis 64 Zeichen (Buchstaben, Ziffern, - und _)",
                                    "Google key: 30 to 64 characters (letters, digits, - and _)"));
      return false;
    }
  }
  /*  FlightAware's keys come in more than one length. The bounds only keep out what
   *  cannot be a key and anything that could break the header it travels in. */
  if (aero && *aero) {
    size_t l = strlen(aero);
    if (l < 8 || l > KEY_LEN_MAX || !charset_ok(aero, "-_")) {
      snprintf(err, errlen, "%s", L("FlightAware-Key: 8 bis 64 Zeichen (Buchstaben, Ziffern, - und _), "
                                    "ohne Leerzeichen",
                                    "FlightAware key: 8 to 64 characters (letters, digits, - and _), no spaces"));
      return false;
    }
  }
  if (webpw && *webpw) {
    size_t l = strlen(webpw);
    bool   printable = true;
    for (const char *p = webpw; *p; p++) if ((unsigned char)*p < 0x20) printable = false;
    if (l < 8 || l > KEY_LEN_MAX || !printable) {
      snprintf(err, errlen, "%s", L("Web-Passwort: 8 bis 64 Zeichen",
                                    "Web password: 8 to 64 characters"));
      return false;
    }
  }
  return true;
}

/*----- queueing, from the web server ------------------------------------------------*/
static bool take_slot(char *err, size_t errlen)
{
  if (!mux || xSemaphoreTake(mux, pdMS_TO_TICKS(200)) != pdTRUE) {
    snprintf(err, errlen, "%s", L("beschäftigt, bitte gleich noch einmal", "busy, try again"));
    return false;
  }
  if (state == KEYJOB_QUEUED || state == KEYJOB_CHECKING) {
    xSemaphoreGive(mux);
    snprintf(err, errlen, "%s", L("eine Prüfung läuft noch", "a check is still running"));
    return false;
  }
  sec_wipe(&job, sizeof(job));
  return true;
}

static void queue(uint32_t *id)
{
  job_id++;
  if (id) *id = job_id;
  strlcpy(result, L("wartet auf die Prüfung ...", "waiting to be checked ..."), sizeof(result));
  state = KEYJOB_QUEUED;
  xSemaphoreGive(mux);
}

bool keyjob_submit_keys(const char *ow, const char *google, const char *aero, const char *webpw,
                        bool burn, char *err, size_t errlen, uint32_t *id)
{
  if (errlen) err[0] = 0;
  if (!ow && !google && !aero && !webpw) {
    snprintf(err, errlen, "%s", L("nichts eingegeben", "nothing entered"));
    return false;
  }
  if (!form_ok(ow, google, aero, webpw, err, errlen)) return false;
  if (!take_slot(err, errlen)) return false;

  job.kind = JOB_KEYS;
  job.burn = burn;
  if (ow)     { job.has_ow     = true; strlcpy(job.ow,     ow,     sizeof(job.ow)); }
  if (google) { job.has_google = true; strlcpy(job.google, google, sizeof(job.google)); }
  if (aero)   { job.has_aero   = true; strlcpy(job.aero,   aero,   sizeof(job.aero)); }
  if (webpw)  { job.has_webpw  = true; strlcpy(job.webpw,  webpw,  sizeof(job.webpw)); }
  queue(id);
  return true;
}

bool keyjob_submit_mqtt(const mqtt_cfg_t *c, bool burn, char *err, size_t errlen, uint32_t *id)
{
  if (errlen) err[0] = 0;
  if (!take_slot(err, errlen)) return false;
  job.kind = JOB_MQTT;
  job.burn = burn;
  job.mq   = *c;
  queue(id);
  return true;
}

void keyjob_status(uint32_t *id, uint8_t *st, char *msg, size_t msglen)
{
  if (mux && xSemaphoreTake(mux, pdMS_TO_TICKS(100)) == pdTRUE) {
    *id = job_id;
    *st = state;
    strlcpy(msg, result, msglen);
    xSemaphoreGive(mux);
  }
  else {
    *id = job_id;
    *st = state;
    strlcpy(msg, "", msglen);
  }
}

/*----- the tests ---------------------------------------------------------------------*/

/*  One request; the reply body only when it is short (error replies are). The URL
 *  carries the key and is wiped by the caller, never logged; or the key goes in the
 *  header `xkey` (FlightAware's x-apikey), never logged either. */
static int fetch(const char *probe_name, const char *url, const char *post,
                 String *body, char *neterr, size_t nelen, const char *xkey = nullptr)
{
  int code;
  TlsProbe   probe(probe_name);          /* before the clients: see tls.h */
  TlsClient  tls;
  HTTPClient http;

  tls_trust(tls);
  http.begin(tls, url);
  http.useHTTP10(true);                  /* no chunking: the stream is the body itself */
  http.setTimeout(CHECK_TIMEOUT_MS);
  if (xkey) http.addHeader("x-apikey", xkey);
  if (post) {
    http.addHeader("Content-Type", "application/json");
    code = http.POST((uint8_t *)post, strlen(post));
  }
  else {
    code = http.GET();
  }
  probe.result(code, &tls);

  if (code > 0) {
    /*  At most BODY_MAX bytes: every answer that matters here is an error message
     *  or a short status, and a long reply is not worth the DRAM. */
    const int   sz = http.getSize();             /* -1: until the server closes */
    const size_t want = (sz >= 0 && sz < BODY_MAX) ? (size_t)sz : BODY_MAX;
    WiFiClient &s  = http.getStream();
    uint32_t    t0 = millis();
    body->reserve(want);
    while (body->length() < want && millis() - t0 < CHECK_TIMEOUT_MS) {
      int c = s.read();
      if (c >= 0) { *body += (char)c; continue; }
      if (!http.connected() && !s.available()) break;
      delay(5);
    }
  }
  else {
    strlcpy(neterr, http.errorToString(code).c_str(), nelen);
  }
  http.end();
  return code;
}

static bool check_ow(const char *key, char *msg, size_t n)
{
  char   url[256], neterr[48] = "";
  String body;
  snprintf(url, sizeof(url),
           "https://api.openweathermap.org/data/3.0/onecall?lat=%.4f&lon=%.4f"
           "&exclude=minutely,hourly,daily,alerts&units=metric&appid=%s",
           (double)latitude, (double)longitude, key);
  int code = fetch("owkey", url, nullptr, &body, neterr, sizeof(neterr));
  sec_wipe(url, sizeof(url));

  if (code == 200) return true;
  if (code == 429) {
    Log.println("keys: OpenWeather says 429 - the key is valid, today's calls are used up");
    return true;
  }
  if (code < 0) {
    snprintf(msg, n, L("OpenWeather nicht erreichbar (%s) – Key nicht geprüft, nicht gespeichert",
                       "OpenWeather unreachable (%s) – key not checked, not stored"), neterr);
    return false;
  }

  PSRAM_DOC(d);
  const char  *m = "";
  if (!deserializeJson(d, body)) m = d["message"] | "";
  if (code == 401) {
    snprintf(msg, n, L("OpenWeather lehnt den Key ab (%.120s). Ein neuer Key wird erst nach "
                       "bis zu 2 Stunden aktiv; One Call 3.0 braucht zusätzlich das Abo "
                       "\"One Call by Call\".",
                       "OpenWeather refuses the key (%.120s). A new key takes up to 2 hours "
                       "to become active; One Call 3.0 also needs the \"One Call by Call\" "
                       "subscription."), *m ? m : "401");
  }
  else {
    snprintf(msg, n, L("OpenWeather antwortet HTTP %d %.120s – nicht gespeichert",
                       "OpenWeather answers HTTP %d %.120s – not stored"), code, m);
  }
  Log.printf("keys: OpenWeather test failed, HTTP %d\n", code);
  return false;
}

static bool check_google(const char *key, char *msg, size_t n)
{
  char   url[224], neterr[48] = "";
  String body;

  /*  1. Geocoding: answers 200 in any case, the verdict is in "status". Asking
   *  for the country alone keeps a good reply around 1 kB. */
  snprintf(url, sizeof(url),
           "https://maps.googleapis.com/maps/api/geocode/json?latlng=%.4f,%.4f"
           "&result_type=country&key=%s",
           (double)latitude, (double)longitude, key);
  int code = fetch("gcode", url, nullptr, &body, neterr, sizeof(neterr));
  sec_wipe(url, sizeof(url));

  if (code < 0) {
    snprintf(msg, n, L("Google nicht erreichbar (%s) – Key nicht geprüft, nicht gespeichert",
                       "Google unreachable (%s) – key not checked, not stored"), neterr);
    return false;
  }
  {
    /*  "status" comes last in Google's reply; should a reply be cut at BODY_MAX the
     *  JSON does not parse, and 200 without a readable status counts as a pass:
     *  every refusal is short. */
    PSRAM_DOC(filter);
    PSRAM_DOC(d);
    filter["status"] = true;
    filter["error_message"] = true;
    const char *st = "", *em = "";
    if (body.length() && !deserializeJson(d, body, DeserializationOption::Filter(filter))) {
      st = d["status"] | "";
      em = d["error_message"] | "";
    }
    bool pass = code == 200 && (!*st || !strcmp(st, "OK") || !strcmp(st, "ZERO_RESULTS"));
    if (!pass) {
      snprintf(msg, n, L("Google Geocoding API: %s %.140s – nicht gespeichert",
                         "Google Geocoding API: %s %.140s – not stored"),
               *st ? st : "HTTP", *em ? em : (*st ? "" : String(code).c_str()));
      Log.printf("keys: Google geocoding test failed: %s\n", *st ? st : "HTTP");
      return false;
    }
  }

  /*  2. Geolocation: 200 with a position from our address, or 404 "notFound" -
   *  both mean the key was accepted. */
  body = "";
  snprintf(url, sizeof(url), "https://www.googleapis.com/geolocation/v1/geolocate?key=%s", key);
  code = fetch("gloc", url, "{\"considerIp\":true}", &body, neterr, sizeof(neterr));
  sec_wipe(url, sizeof(url));

  if (code == 200 || code == 404) return true;
  if (code < 0) {
    snprintf(msg, n, L("Google nicht erreichbar (%s) – Key nicht geprüft, nicht gespeichert",
                       "Google unreachable (%s) – key not checked, not stored"), neterr);
    return false;
  }
  PSRAM_DOC(d);
  const char  *em = "";
  if (!deserializeJson(d, body)) em = d["error"]["message"] | "";
  snprintf(msg, n, L("Google Geolocation API: HTTP %d %.140s – nicht gespeichert",
                     "Google Geolocation API: HTTP %d %.140s – not stored"), code, em);
  Log.printf("keys: Google geolocation test failed, HTTP %d\n", code);
  return false;
}

/*  FlightAware AeroAPI: one flight-status query, the one the aircraft page makes. It
 *  costs what any query costs (half a US cent of the monthly allowance): FlightAware has
 *  no free way to test a key. A flight number every day of the year, and a window of two
 *  hours, so that the reply stays small. */
static bool check_aero(const char *key, char *msg, size_t n)
{
  char   url[200], neterr[48] = "", a[32] = "", b[32] = "";
  String body;
  time_t now = time(nullptr);
  if (now > 1700000000) {
    time_t t0 = now - 2 * 3600;
    struct tm tm;
    gmtime_r(&t0, &tm);  strftime(a, sizeof(a), "&start=%Y-%m-%dT%H:%M:%SZ", &tm);
    gmtime_r(&now, &tm); strftime(b, sizeof(b), "&end=%Y-%m-%dT%H:%M:%SZ", &tm);
  }
  snprintf(url, sizeof(url), "https://aeroapi.flightaware.com/aeroapi/flights/DLH400"
           "?ident_type=designator%s%s", a, b);
  int code = fetch("aerokey", url, nullptr, &body, neterr, sizeof(neterr), key);

  if (code == 200) return true;
  if (code == 429) {
    Log.println("keys: FlightAware says 429 - the key is valid, too many queries just now");
    return true;
  }
  if (code < 0) {
    snprintf(msg, n, L("FlightAware nicht erreichbar (%s) – Key nicht geprüft, nicht gespeichert",
                       "FlightAware unreachable (%s) – key not checked, not stored"), neterr);
    return false;
  }
  PSRAM_DOC(d);
  const char *m = "";
  if (!deserializeJson(d, body)) m = d["detail"] | (d["title"] | "");
  if (code == 401 || code == 403)
    snprintf(msg, n, L("FlightAware lehnt den Key ab (%.120s) – nicht gespeichert",
                       "FlightAware refuses the key (%.120s) – not stored"), *m ? m : String(code).c_str());
  else
    snprintf(msg, n, L("FlightAware antwortet HTTP %d %.120s – nicht gespeichert",
                       "FlightAware answers HTTP %d %.120s – not stored"), code, m);
  Log.printf("keys: FlightAware test failed, HTTP %d\n", code);
  return false;
}

/*  The eFuse key, if the job may write it. */
static bool need_store(bool burn, char *msg, size_t n)
{
  if (sec_ready()) return true;
  if (!burn) {
    snprintf(msg, n, "%s", L("Der sichere Speicher ist noch nicht eingerichtet – nicht gespeichert",
                             "Secure storage is not set up yet – not stored"));
    return false;
  }
  char e[96];
  if (sec_provision(e, sizeof(e))) return true;
  snprintf(msg, n, L("Sicherer Speicher: %s – nicht gespeichert",
                     "Secure storage: %s – not stored"), e);
  return false;
}

static void add(char *msg, size_t n, const char *s)
{
  if (*msg) strlcat(msg, " ", n);
  strlcat(msg, s, n);
}

static bool run_keys(char *msg, size_t n)
{
  if (WiFi.status() != WL_CONNECTED &&
      (run.has_ow || (run.has_google && run.google[0]) || (run.has_aero && run.aero[0]))) {
    snprintf(msg, n, "%s", L("kein WLAN – nicht geprüft, nicht gespeichert",
                             "no WiFi – not checked, not stored"));
    return false;
  }
  if (run.has_ow && !check_ow(run.ow, msg, n)) return false;
  wdt_feed();
  if (run.has_google && run.google[0] && !check_google(run.google, msg, n)) return false;
  wdt_feed();
  if (run.has_aero && run.aero[0] && !check_aero(run.aero, msg, n)) return false;
  wdt_feed();

  bool storing = (run.has_ow) || (run.has_google && run.google[0]) ||
                 (run.has_aero && run.aero[0]) || (run.has_webpw && run.webpw[0]);
  if (storing && !need_store(run.burn, msg, n)) return false;

  msg[0] = 0;
  bool ok = true;
  if (run.has_ow) {
    if (sec_put(SEC_OW, run.ow)) {
      add(msg, n, L("OpenWeather-Key geprüft und verschlüsselt gespeichert.",
                    "OpenWeather key checked and stored encrypted."));
      urls_build();                         /* the forecast and air URLs, new key */
      force_ow  = true;
      force_air = true;
    }
    else ok = false;
  }
  if (run.has_google) {
    if (sec_put(SEC_GOOGLE, run.google))
      add(msg, n, run.google[0]
                  ? L("Google-Key geprüft und verschlüsselt gespeichert; er wird beim "
                      "nächsten Bestimmen des Standorts benutzt.",
                      "Google key checked and stored encrypted; it is used the next time "
                      "the position is determined.")
                  : L("Google-Key gelöscht.", "Google key removed."));
    else ok = false;
  }
  if (run.has_aero) {
    if (sec_put(SEC_AERO, run.aero))
      add(msg, n, run.aero[0]
                  ? L("FlightAware-Key geprüft und verschlüsselt gespeichert; die Flugzeugseite "
                      "fragt FlightAware, wenn hexdb.io und adsbdb.com keine Strecke kennen.",
                      "FlightAware key checked and stored encrypted; the aircraft page asks "
                      "FlightAware when hexdb.io and adsbdb.com know no route.")
                  : L("FlightAware-Key gelöscht.", "FlightAware key removed."));
    else ok = false;
  }
  if (run.has_webpw) {
    if (sec_webpw_set(run.webpw))
      add(msg, n, run.webpw[0]
                  ? L("Web-Passwort gesetzt (Benutzer admin).", "Web password set (user admin).")
                  : L("Web-Passwort entfernt – Änderungen sind wieder ohne Anmeldung möglich.",
                      "Web password removed – changes no longer need a login."));
    else ok = false;
  }
  if (!ok) add(msg, n, L("Schreiben in den Flash fehlgeschlagen.", "Writing to flash failed."));
  return ok;
}

static bool run_mqtt(char *msg, size_t n)
{
  mqtt_cfg_t &c = run.mq;
  char note[200] = "";

  if (c.enabled && c.host[0]) {
    if (!mqtt_test(&c, msg, n)) return false;
    strlcpy(note, msg, sizeof(note));
  }
  else {
    strlcpy(note, L("Passwort nicht geprüft: MQTT ist aus oder kein Broker eingetragen.",
                    "Password not checked: MQTT is off or no broker is set."), sizeof(note));
  }
  if (c.pass[0] && !need_store(run.burn, msg, n)) return false;

  char adj[128] = "";
  mqtt_cfg_set(&c, false, adj, sizeof(adj));
  snprintf(msg, n, L("%s Gespeichert.%s%s", "%s Stored.%s%s"), note,
           adj[0] ? L(" Angepasst: ", " Adjusted: ") : "", adj);
  return true;
}

bool keyjob_due(void) { return state == KEYJOB_QUEUED; }

void keyjob_poll(void)
{
  if (state != KEYJOB_QUEUED || !mux) return;
  if (xSemaphoreTake(mux, pdMS_TO_TICKS(50)) != pdTRUE) return;
  run = job;
  sec_wipe(&job, sizeof(job));
  state = KEYJOB_CHECKING;
  strlcpy(result, L("prüfe ...", "checking ..."), sizeof(result));
  uint32_t id = job_id;
  xSemaphoreGive(mux);

  char msg[sizeof(result)] = "";
  bool ok = (run.kind == JOB_KEYS) ? run_keys(msg, sizeof(msg)) : run_mqtt(msg, sizeof(msg));
  sec_wipe(&run, sizeof(run));
  Log.printf("keys: job %lu %s\n", (unsigned long)id, ok ? "stored" : "refused");

  xSemaphoreTake(mux, portMAX_DELAY);
  strlcpy(result, msg, sizeof(result));
  state = ok ? KEYJOB_OK : KEYJOB_ERROR;
  xSemaphoreGive(mux);
}

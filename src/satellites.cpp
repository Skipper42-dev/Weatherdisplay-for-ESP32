/*======================================================================================
 *  satellites — see include/satellites.h
 *====================================================================================*/
#include "satellites.h"
#include "settings.h"
#include "logring.h"
#include <Sgp4.h>
#include <LittleFS.h>
#include "net_get.h"
#include "tasks.h"
#include <esp_heap_caps.h>
#include <new>

char          sat_msg[64];
volatile bool force_tle = false;

static SemaphoreHandle_t sat_mux   = nullptr;
static Sgp4             *sat_arr   = nullptr;
static int               sat_n     = 0;
static uint32_t          sat_time  = 0;     /* when the elements were fetched */
static volatile uint32_t sat_gen   = 0;     /* one up with every set swapped in */
static char              sat_sig[80];       /* the selection they belong to   */

/*  ISS (ZARYA), Tiangong (Tianhe core module), Hubble. */
static const uint32_t BRIGHT_IDS[] = { 25544, 48274, 20580 };

void sat_lock(void)   { if (sat_mux) xSemaphoreTake(sat_mux, portMAX_DELAY); }
void sat_unlock(void) { if (sat_mux) xSemaphoreGive(sat_mux); }
int  sat_count(void)  { return sat_n; }
Sgp4 *sat_get(int i)  { return (i >= 0 && i < sat_n) ? &sat_arr[i] : nullptr; }
uint32_t sat_generation(void) { return sat_gen; }

Sgp4 *sat_find(uint32_t norad)
{
  for (int i = 0; i < sat_n; i++)
    if ((uint32_t)sat_arr[i].satrec.satnum == norad) return &sat_arr[i];
  return nullptr;
}

static void make_sig(char *o, size_t n)
{
  snprintf(o, n, "%u|%s", (unsigned)cfg.sat_set, cfg.sat_extra);
}

/*--------------------------------------------------------------------------------------
 *  Text to satellites
 *------------------------------------------------------------------------------------*/

/*  Builds a new set from TLE text (name line, line 1, line 2, repeated; a missing
 *  name line is tolerated) and swaps it in. Returns the number of satellites. */
static int build(const char *txt, float lat, float lon)
{
  /*  count the element pairs first */
  int cnt = 0;
  for (const char *p = txt; *p; ) {
    if (p[0] == '1' && p[1] == ' ') cnt++;
    const char *e = strchr(p, '\n');
    if (!e) break;
    p = e + 1;
  }
  if (cnt > SAT_MAX) cnt = SAT_MAX;
  if (cnt == 0) return 0;

  Sgp4 *arr = (Sgp4 *)heap_caps_calloc(cnt, sizeof(Sgp4), MALLOC_CAP_SPIRAM);
  if (!arr) { snprintf(sat_msg, sizeof(sat_msg), "no PSRAM for %d satellites", cnt); return 0; }

  int  n = 0;
  char name[25] = "", l1[130], l2[130];
  const char *p = txt;
  while (*p && n < cnt) {
    const char *e = strchr(p, '\n');
    size_t len = e ? (size_t)(e - p) : strlen(p);
    while (len && (p[len - 1] == '\r' || p[len - 1] == ' ')) len--;
    char line[130];
    if (len >= sizeof(line)) len = sizeof(line) - 1;
    memcpy(line, p, len); line[len] = '\0';
    p = e ? e + 1 : p + strlen(p);

    if (line[0] == '1' && line[1] == ' ' && len >= 69) {
      strlcpy(l1, line, sizeof(l1));
      /*  line 2 follows directly */
      const char *e2 = strchr(p, '\n');
      size_t len2 = e2 ? (size_t)(e2 - p) : strlen(p);
      while (len2 && (p[len2 - 1] == '\r' || p[len2 - 1] == ' ')) len2--;
      if (len2 >= sizeof(l2)) len2 = sizeof(l2) - 1;
      memcpy(l2, p, len2); l2[len2] = '\0';
      p = e2 ? e2 + 1 : p + strlen(p);
      if (l2[0] != '2') continue;
      if (!name[0]) snprintf(name, sizeof(name), "NORAD %.5s", l1 + 2);

      Sgp4 *s = new (&arr[n]) Sgp4();
      s->site(lat, lon, 10.0);
      if (s->init(name, l1, l2)) n++;
      name[0] = '\0';
    }
    else if (len && line[0] != '2' && line[0] != '#') {
      /*  a name line; CelesTrak pads it to 24 characters */
      strlcpy(name, line, sizeof(name));
      for (int k = (int)strlen(name) - 1; k >= 0 && name[k] == ' '; k--) name[k] = '\0';
    }
  }

  if (!n) { heap_caps_free(arr); return 0; }         /* the set there is stays in use */

  sat_lock();
  Sgp4 *old = sat_arr;
  sat_arr = arr;
  sat_n   = n;
  sat_gen = sat_gen + 1;
  sat_unlock();
  if (old) heap_caps_free(old);
  return n;
}

/*--------------------------------------------------------------------------------------
 *  Cache file
 *------------------------------------------------------------------------------------*/

bool sat_begin(float lat, float lon)
{
  if (!sat_mux) sat_mux = xSemaphoreCreateMutex();
  if (cfg.sat_set == SAT_NONE && !cfg.sat_extra[0]) return false;

  File f = LittleFS.open(SAT_TLE_FILE, "r");
  if (!f) return false;
  String head = f.readStringUntil('\n');            /* "#<time> <signature>" */
  char want[80];
  make_sig(want, sizeof(want));
  unsigned long t = 0;
  char sig[80] = "";
  if (sscanf(head.c_str(), "#%lu %79s", &t, sig) < 1) { f.close(); return false; }
  if (strcmp(sig, want) != 0) { f.close(); return false; }

  size_t sz = f.size();
  char *buf = (char *)heap_caps_malloc(sz + 1, MALLOC_CAP_SPIRAM);
  if (!buf) { f.close(); return false; }
  size_t got = f.read((uint8_t *)buf, sz);
  buf[got] = '\0';
  f.close();

  int n = build(buf, lat, lon);
  heap_caps_free(buf);
  if (n) {
    sat_time = (uint32_t)t;
    strlcpy(sat_sig, sig, sizeof(sat_sig));
    Log.printf("[sat] %d satellites from %s\n", n, SAT_TLE_FILE);
  }
  return n > 0;
}

bool sat_due(void)
{
  if (cfg.sat_set == SAT_NONE && !cfg.sat_extra[0]) return false;
  char want[80];
  make_sig(want, sizeof(want));
  if (!sat_n || strcmp(want, sat_sig) != 0) return true;
  uint32_t now = (uint32_t)time(nullptr);
  return now > 1600000000UL && now - sat_time > SAT_REFRESH_S;
}

/*--------------------------------------------------------------------------------------
 *  Fetch
 *------------------------------------------------------------------------------------*/

#define SAT_BUF_MAX  (96 * 1024)               /* the 160 brightest are about 28 kB */

/*  Appends one CelesTrak query's TLE text to `out`. */
static bool get(const char *query, String &out)
{
  char url[160], err[40];
  snprintf(url, sizeof(url), "https://celestrak.org/NORAD/elements/gp.php?%s&FORMAT=TLE", query);
  NetReply r;
  wdt_feed();                                /* up to eleven of these in a row */
  if (!net_get({ "sat", SAT_BUF_MAX, 10000 }, url, r, err, sizeof(err))) {
    snprintf(sat_msg, sizeof(sat_msg), "CelesTrak %s: %s", query, err);
    return false;
  }
  if (!strstr(r.data, "\n1 ") && strncmp(r.data, "1 ", 2)) {
    /*  "No GP data found" for an unknown number: skip it, keep the rest */
    Log.printf("[sat] nothing for %s\n", query);
    return true;
  }
  out += r.data;
  if (!out.endsWith("\n")) out += "\n";
  return true;
}

bool sat_fetch(float lat, float lon)
{
  if (!sat_mux) sat_mux = xSemaphoreCreateMutex();
  sat_msg[0] = '\0';
  String txt;
  txt.reserve(cfg.sat_set == SAT_VISUAL ? 30000 : 1200);
  char q[40];
  bool ok = true;

  if (cfg.sat_set == SAT_VISUAL) {
    ok = get("GROUP=visual", txt);
  }
  else if (cfg.sat_set == SAT_ISS || cfg.sat_set == SAT_BRIGHT) {
    const int n = (cfg.sat_set == SAT_ISS) ? 1 : (int)(sizeof(BRIGHT_IDS) / sizeof(BRIGHT_IDS[0]));
    for (int i = 0; i < n && ok; i++) {
      snprintf(q, sizeof(q), "CATNR=%u", (unsigned)BRIGHT_IDS[i]);
      ok = get(q, txt);
    }
  }
  /*  the extra numbers, unless already part of the list */
  for (const char *p = cfg.sat_extra; ok && *p; ) {
    unsigned id = (unsigned)strtoul(p, nullptr, 10);
    if (id) {
      char key[12];
      snprintf(key, sizeof(key), "%05u", id);
      bool have = false;
      for (int k = txt.indexOf("\n1 "); k >= 0; k = txt.indexOf("\n1 ", k + 1))
        if (txt.substring(k + 3, k + 8) == key) { have = true; break; }
      if (!have) { snprintf(q, sizeof(q), "CATNR=%u", id); ok = get(q, txt); }
    }
    const char *c = strchr(p, ',');
    if (!c) break;
    p = c + 1;
  }
  if (!ok) return false;

  int n = build(txt.c_str(), lat, lon);
  if (!n) {
    if (!sat_msg[0]) snprintf(sat_msg, sizeof(sat_msg), "no usable elements");
    return false;
  }

  sat_time = (uint32_t)time(nullptr);
  make_sig(sat_sig, sizeof(sat_sig));
  File f = LittleFS.open(SAT_TLE_FILE, "w");
  if (f) {
    f.printf("#%lu %s\n", (unsigned long)sat_time, sat_sig);
    f.print(txt);
    f.close();
  }
  sat_msg[0] = '\0';
  Log.printf("[sat] %d satellites fetched from CelesTrak\n", n);
  return true;
}

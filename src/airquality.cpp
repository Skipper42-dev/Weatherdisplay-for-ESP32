/*======================================================================================
 *  airquality — see include/airquality.h
 *====================================================================================*/
#include "airquality.h"
#include "logring.h"
#include "settings.h"

#include "net_get.h"
#include "psram_json.h"
#include "tls.h"               /* TLS_HTTP_SCHEME */
#include <string.h>
#include <stdlib.h>

/*  The national pollen file is about 16 kB out of season and not much more in it.
 *  It is parsed as text rather than as JSON because a DOM of the whole country
 *  costs far more than a string scan of one region, and the fields wanted are all
 *  shallow. */
#define POLLEN_BUF_MAX   (64 * 1024)
#define AIR_BUF_MAX      (8 * 1024)            /* a single reading, about 300 bytes */

/*  The file carries one object per region/partregion pair; there are 27 of them.
 *  Generous, because a region added upstream must not silently fall off the end. */
#define POLLEN_MAX_OBJ   64

const char *const pollen_name[POLLEN_TYPES] = {
  "Hasel", "Erle", "Esche", "Birke", "Gräser", "Roggen", "Beifuß", "Ambrosia"
};

static const char *const pollen_name_en[POLLEN_TYPES] = {
  "Hazel", "Alder", "Ash", "Birch", "Grasses", "Rye", "Mugwort", "Ragweed"
};

const char *pollen_display_name(int i)
{
  if (i < 0 || i >= POLLEN_TYPES) return "";
  return L(pollen_name[i], pollen_name_en[i]);
}

/*  The keys inside the JSON, which are ASCII transliterations of the above. */
static const char *const pollen_key[POLLEN_TYPES] = {
  "Hasel", "Erle", "Esche", "Birke", "Graeser", "Roggen", "Beifuss", "Ambrosia"
};

/*--------------------------------------------------------------------------------------
 *  Air pollution
 *------------------------------------------------------------------------------------*/

const char *air_aqi_label(int aqi)
{
  switch (aqi) {
    case 1: return L("gut",           "good");
    case 2: return L("ordentlich",    "fair");
    case 3: return L("mittel",        "moderate");
    case 4: return L("schlecht",      "poor");
    case 5: return L("sehr schlecht", "very poor");
    default: return "";
  }
}

/*  EU limit values, except ozone where the 8-hour target value is the figure
 *  normally quoted. A bar at 100% means "at the legal limit", not "worst case". */
float air_reference(int which)
{
  switch (which) {
    case 0: return 25.0f;      /* PM2.5, EU annual limit        */
    case 1: return 50.0f;      /* PM10,  EU 24 h limit          */
    case 2: return 40.0f;      /* NO2,   EU annual limit        */
    case 3: return 120.0f;     /* O3,    EU 8 h target value    */
    default: return 100.0f;
  }
}

bool air_fetch(const char *url, air_t *out, char *err, size_t errlen)
{
  NetReply r;
  if (!net_get({ "air", AIR_BUF_MAX, 8000 }, url, r, err, errlen)) return false;

  PSRAM_DOC(doc);
  DeserializationError e = deserializeJson(doc, r.data, r.len);
  if (e != DeserializationError::Ok) {
    snprintf(err, errlen, "JSON: %s", e.c_str());
    return false;
  }

  JsonObject o = doc["list"][0];
  if (o.isNull()) {
    snprintf(err, errlen, "no list[0] in the reply");
    return false;
  }

  air_t t;
  t.valid = true;
  t.dt    = o["dt"]   | 0UL;
  t.aqi   = o["main"]["aqi"] | 0;

  JsonObject c = o["components"];
  t.pm2_5 = c["pm2_5"] | NAN;
  t.pm10  = c["pm10"]  | NAN;
  t.no2   = c["no2"]   | NAN;
  t.o3    = c["o3"]    | NAN;
  t.so2   = c["so2"]   | NAN;
  t.co    = c["co"]    | NAN;
  t.nh3   = c["nh3"]   | NAN;

  if (t.aqi < 1 || t.aqi > 5) {
    snprintf(err, errlen, "AQI %d out of range", t.aqi);
    return false;
  }

  *out   = t;                        /* only now, so a failure keeps the old data */
  err[0] = '\0';
  return true;
}

/*--------------------------------------------------------------------------------------
 *  Pollen — text scanning helpers
 *------------------------------------------------------------------------------------*/

static const char *skip_ws(const char *p, const char *limit)
{
  while (p < limit && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
  return p;
}

/*  strstr bounded by `limit`, since the buffer as a whole is far longer than the
 *  object being searched and a plain strstr would happily run into the next one. */
static const char *find_in(const char *from, const char *limit, const char *needle)
{
  size_t n = strlen(needle);
  if (!from || from >= limit) return NULL;
  for (const char *p = from; p + n <= limit; p++) {
    if (memcmp(p, needle, n) == 0) return p;
  }
  return NULL;
}

static bool int_field(const char *from, const char *limit, const char *key, long *out)
{
  const char *p = find_in(from, limit, key);
  if (!p) return false;
  p = skip_ws(p + strlen(key), limit);
  char *end = NULL;
  long  v   = strtol(p, &end, 10);
  if (end == p) return false;
  *out = v;
  return true;
}

static bool str_field(const char *from, const char *limit, const char *key,
                      char *out, size_t outlen)
{
  const char *p = find_in(from, limit, key);
  if (!p) return false;
  p = skip_ws(p + strlen(key), limit);
  if (p >= limit || *p != '"') return false;
  p++;

  size_t o = 0;
  while (p < limit && *p != '"' && o + 1 < outlen) out[o++] = *p++;
  out[o] = '\0';
  return (p < limit && *p == '"');
}

/*  DWD writes the index as a string in half steps. Flattened to 0..6 so a bar
 *  length and a colour can be derived with no special cases. */
static int8_t pollen_index(const char *v)
{
  if (!v || !*v)              return -1;
  if (!strcmp(v, "-1"))       return -1;
  if (!strcmp(v, "0"))        return 0;
  if (!strcmp(v, "0-1"))      return 1;
  if (!strcmp(v, "1"))        return 2;
  if (!strcmp(v, "1-2"))      return 3;
  if (!strcmp(v, "2"))        return 4;
  if (!strcmp(v, "2-3"))      return 5;
  if (!strcmp(v, "3"))        return 6;
  return -1;
}

const char *pollen_label(int8_t s)
{
  switch (s) {
    case 0: return L("keine",         "none");
    case 1: return L("keine-gering",  "none-low");
    case 2: return L("gering",        "low");
    case 3: return L("gering-mittel", "low-moderate");
    case 4: return L("mittel",        "moderate");
    case 5: return L("mittel-hoch",   "moderate-high");
    case 6: return L("hoch",          "high");
    default: return "";
  }
}

/*  Skips a JSON string literal, starting at its opening quote, and returns the
 *  position just past the closing one. Escapes are stepped over so a quote inside
 *  a name cannot be mistaken for the end. */
static const char *skip_string(const char *p, const char *limit)
{
  p++;                                              /* the opening quote */
  while (p < limit && *p != '"') {
    if (*p == '\\') p++;
    p++;
  }
  return (p < limit) ? p + 1 : limit;
}

/*  The brace-delimited object that follows `key`, so a value can never be read out
 *  of the object next door. */
static bool brace_after(const char *from, const char *limit, const char *key,
                        const char **ob, const char **oe)
{
  const char *p = find_in(from, limit, key);
  if (!p) return false;

  p = skip_ws(p + strlen(key), limit);
  if (p >= limit || *p != '{') return false;

  const char *s     = p;
  int         depth = 0;

  while (p < limit) {
    if (*p == '"') { p = skip_string(p, limit); continue; }
    if (*p == '{') depth++;
    else if (*p == '}') {
      depth--;
      if (depth == 0) { *ob = s; *oe = p + 1; return true; }
    }
    p++;
  }
  return false;
}

/*  Splits the "content" array into its elements by brace depth.
 *
 *  This has to go by the braces rather than by the distance from one "region_id"
 *  to the next, because DWD serialises each object from a hash and the key order
 *  is different from one element to the next. In the real file some objects carry
 *  region_id second and some carry it *after* the Pollen block — and for those, a
 *  window running from one region_id to the next would begin past the end of the
 *  object it was meant to describe and read the following region's values.
 *
 *  Returns how many elements were found, filling up to `max` of them. */
static int pollen_objects(const char *body, const char *bend,
                          const char **starts, const char **ends, int max)
{
  const char *p = find_in(body, bend, "\"content\":");
  if (!p) return 0;

  p = skip_ws(p + 10, bend);
  if (p >= bend || *p != '[') return 0;
  p++;

  int         n     = 0;
  int         depth = 0;
  const char *obj   = NULL;

  while (p < bend && n < max) {
    if (*p == '"') { p = skip_string(p, bend); continue; }

    if (*p == '{') {
      if (depth == 0) obj = p;
      depth++;
    }
    else if (*p == '}') {
      depth--;
      if (depth == 0 && obj) {
        starts[n] = obj;
        ends[n]   = p + 1;
        n++;
        obj = NULL;
      }
      else if (depth < 0) break;
    }
    else if (*p == ']' && depth == 0) {
      break;                                        /* end of the array */
    }
    p++;
  }
  return n;
}

/*  Pulls the eight pollen types and the names out of one content object, whose
 *  exact bounds the caller has already established. */
static void pollen_take(const char *start, const char *limit, pollen_t *t)
{
  str_field(start, limit, "\"region_name\":",     t->region,     sizeof(t->region));
  str_field(start, limit, "\"partregion_name\":", t->partregion, sizeof(t->partregion));

  for (int i = 0; i < POLLEN_TYPES; i++) {
    char        key[24];
    char        val[12];
    const char *ob = NULL, *oe = NULL;

    t->today[i]    = -1;
    t->tomorrow[i] = -1;

    snprintf(key, sizeof(key), "\"%s\":", pollen_key[i]);
    if (!brace_after(start, limit, key, &ob, &oe)) continue;

    /*  Bounded by that type's own braces, so "today" cannot come from the next
     *  type along if this one is ever missing it. The keys inside are in a random
     *  order too, which is why they are searched for by name. */
    if (str_field(ob, oe, "\"today\":",    val, sizeof(val))) t->today[i]    = pollen_index(val);
    if (str_field(ob, oe, "\"tomorrow\":", val, sizeof(val))) t->tomorrow[i] = pollen_index(val);
  }
}

/*  DWD Pollenflug-Gefahrenindex, open data, no key. The region and partregion are DWD's
 *  own ids:
 *
 *     10  Schleswig-Holstein und Hamburg   11 Inseln und Marschen
 *                                          12 Geest, Schleswig-Holstein und Hamburg
 *     20  Mecklenburg-Vorpommern           -1
 *     30  Niedersachsen und Bremen         31 Westl. Niedersachsen/Bremen
 *                                          32 Oestl. Niedersachsen
 *     40  Nordrhein-Westfalen              41 Rhein.-Westfael. Tiefland
 *                                          42 Ostwestfalen
 *                                          43 Mittelgebirge NRW
 *     50  Brandenburg und Berlin           -1
 *     60  Sachsen-Anhalt                   61 Tiefland  62 Harz
 *     70  Thueringen                       71 Tiefland  72 Mittelgebirge
 *     80  Sachsen                          81 Tiefland  82 Mittelgebirge
 *     90  Hessen                           91 Nordhessen und hess. Mittelgebirge
 *                                          92 Rhein-Main
 *    100  Rheinland-Pfalz und Saarland    101 Rhein, Pfalz, Nahe und Mosel
 *                                         102 Mittelgebirgsbereich Rheinland-Pfalz
 *                                         103 Saarland
 *    110  Baden-Wuerttemberg              111 Oberrhein und unteres Neckartal
 *                                         112 Hohenlohe/mittlerer Neckar/Oberschwaben
 *                                         113 Mittelgebirge Baden-Wuerttemberg
 *    120  Bayern                          121 Allgaeu/Oberbayern/Bay. Wald
 *                                         122 Donauniederungen
 *                                         123 Bayern noerdl. der Donau
 *                                         124 Mainfranken
 *
 *  Hamburg is 10 / 12. A partregion of -1 takes the first entry of the region,
 *  which is only right where DWD does not subdivide it. */
#define POLLEN_URL \
  TLS_HTTP_SCHEME "opendata.dwd.de/climate_environment/health/alerts/s31fg.json"   /* https with TLS_VERIFY */

bool pollen_fetch(int region, int partregion, pollen_t *out, char *err, size_t errlen)
{
  NetReply r;
  if (!net_get({ "pollen", POLLEN_BUF_MAX, 15000 }, POLLEN_URL, r, err, errlen)) return false;
  const char *body = r.data;
  const char *bend = body + r.len;

  pollen_t t;
  memset(&t, 0, sizeof(t));
  for (int i = 0; i < POLLEN_TYPES; i++) { t.today[i] = -1; t.tomorrow[i] = -1; }
  str_field(body, bend, "\"last_update\":", t.last_update, sizeof(t.last_update));

  /*  Walk the entries for this region. A region DWD subdivides appears several
   *  times with different partregion_id values; one it does not appears once with
   *  -1. Take the requested partregion if it is there, otherwise the first entry
   *  for the region, which is the sane answer in both cases.
   *
   *  Searching for "region_id": with its opening quote is what keeps it from
   *  matching "partregion_id", where the character before region_id is a 't'. */
  const char *st[POLLEN_MAX_OBJ];
  const char *en[POLLEN_MAX_OBJ];
  int         nobj   = pollen_objects(body, bend, st, en, POLLEN_MAX_OBJ);
  int         chosen = -1;
  int         first  = -1;

  for (int i = 0; i < nobj; i++) {
    long rid = 0;
    if (!int_field(st[i], en[i], "\"region_id\":", &rid)) continue;
    if (rid != (long)region) continue;

    if (first < 0) first = i;

    long pr   = 0;
    bool have = int_field(st[i], en[i], "\"partregion_id\":", &pr);
    if (partregion < 0 || (have && pr == (long)partregion)) {
      chosen = i;
      break;
    }
  }

  if (chosen < 0) chosen = first;
  if (chosen < 0) {
    snprintf(err, errlen, "region %d not among the %d entries (%u bytes)",
             region, nobj, (unsigned)r.len);
    return false;
  }

  pollen_take(st[chosen], en[chosen], &t);

  /*  An entry where every single type is unknown means the scan found the region
   *  header but not the values, which is a parse failure rather than a quiet
   *  winter. Out of season DWD reports "0", not "-1". */
  bool any = false;
  for (int i = 0; i < POLLEN_TYPES; i++) if (t.today[i] >= 0) any = true;
  if (!any) {
    snprintf(err, errlen, "no index values found for region %d", region);
    return false;
  }

  /*  DWD writes partregion_name as "Geest,Schleswig-Holstein und Hamburg": the
   *  sub-area, a comma, then the region it sits in. Every place that shows this
   *  shows the region next to it anyway, so the tail is pure repetition — and on
   *  the air page it is repetition that has to fit in 480 px. Cut it once here
   *  rather than three times at each point of display. Nothing matches on this
   *  string; the selection above is by partregion_id. */
  char *tail = strchr(t.partregion, ',');
  if (tail) *tail = '\0';

  t.valid = true;
  *out    = t;
  err[0]  = '\0';

  Log.printf("[pollen] %s / %s, updated %s\n",
                t.region[0] ? t.region : "?",
                t.partregion[0] ? t.partregion : "-", t.last_update);
  return true;
}

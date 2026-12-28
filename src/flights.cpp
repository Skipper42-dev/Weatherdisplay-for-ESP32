/*======================================================================================
 *  flights — see include/flights.h
 *====================================================================================*/
#include "flights.h"

#include "iso_time.h"
#include "psram_json.h"
#include <ctype.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef O_BINARY
#define O_BINARY 0                          /* only Windows, for the PC test, knows it */
#endif

#ifndef FLIGHTS_HOST_TEST
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <time.h>
#include "logring.h"
#include "net_get.h"
#include "radar.h"
#include "secret_store.h"
#include "settings.h"
#include "tasks.h"
#endif

#define RAD   ((float)(M_PI / 180.0))
#define R_KM  6371.0f

/*--------------------------------------------------------------------------------------
 *  Geometry
 *------------------------------------------------------------------------------------*/

float fl_dist_km(float lat1, float lon1, float lat2, float lon2)
{
  const float a = sinf((lat2 - lat1) * RAD / 2), b = sinf((lon2 - lon1) * RAD / 2);
  float h = a * a + cosf(lat1 * RAD) * cosf(lat2 * RAD) * b * b;
  if (h > 1) h = 1;
  return 2 * R_KM * asinf(sqrtf(h));
}

float fl_bearing(float lat1, float lon1, float lat2, float lon2)
{
  const float d = (lon2 - lon1) * RAD, p = lat1 * RAD, q = lat2 * RAD;
  const float b = atan2f(sinf(d) * cosf(q), cosf(p) * sinf(q) - sinf(p) * cosf(q) * cosf(d)) / RAD;
  return b < 0 ? b + 360.0f : b;
}

float fl_elevation(float dist_km, float alt_m)
{
  /*  The earth drops away by d^2 / 2R on the way there: 1.5 km at 140 km. */
  const float h = alt_m / 1000.0f - dist_km * dist_km / (2 * R_KM);
  return atan2f(h, dist_km > 0.05f ? dist_km : 0.05f) / RAD;
}

void fl_position(const flight_t *f, uint32_t now_ms, float *lat, float *lon)
{
  *lat = f->lat;
  *lon = f->lon;
  if (isnan(f->gs_ms) || isnan(f->track)) return;
  float s = (int32_t)(now_ms - f->pos_ms) / 1000.0f;
  if (s < 0) s = 0;
  if (s > FL_DEAD_S) s = FL_DEAD_S;
  const float m = f->gs_ms * s;
  *lat += m * cosf(f->track * RAD) / 111195.0f;
  *lon += m * sinf(f->track * RAD) / (111195.0f * cosf(f->lat * RAD));
}

void fl_project(double lat, double lon, double lat0, double lon0, float mpp, int w, int h,
                float *x, float *y)
{
  /*  Web Mercator, as in radar_map_url(). */
  const double R = 6378137.0, r = M_PI / 180.0;
  const double k = mpp / cos(lat0 * r);
  const double my  = R * log(tan(M_PI / 4 + lat  * r / 2));
  const double my0 = R * log(tan(M_PI / 4 + lat0 * r / 2));
  *x = (float)(w / 2.0 + R * (lon - lon0) * r / k);
  *y = (float)(h / 2.0 - (my - my0) / k);
}

bool fl_route_fits(const fl_route_t *r, float lat, float lon, float track)
{
  const float a = fl_dist_km(r->from_lat, r->from_lon, lat, lon);
  const float b = fl_dist_km(lat, lon, r->to_lat, r->to_lon);
  const float d = fl_dist_km(r->from_lat, r->from_lon, r->to_lat, r->to_lon);
  if (a + b > 1.12f * d + 60.0f) return false;              /* a detour nobody flies     */
  /*  En route, the nose points more or less at the destination; the table also has
   *  flights the wrong way round. Near either airport it may point anywhere. */
  if (a > 100 && b > 100 && !isnan(track)) {
    float t = fabsf(fl_bearing(lat, lon, r->to_lat, r->to_lon) - track);
    if (t > 180) t = 360 - t;
    if (t > 100) return false;
  }
  return true;
}

/*--------------------------------------------------------------------------------------
 *  Text
 *------------------------------------------------------------------------------------*/

void fl_latin1(const char *in, char *out, size_t n)
{
  /*  U+0100 to U+017F without their accents. */
  static const char ext[] =
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
  size_t o = 0;
  for (const uint8_t *p = (const uint8_t *)in; *p && o + 3 < n; ) {
    if (*p < 0x80) { out[o++] = (char)*p++; continue; }
    uint32_t c = 0;
    int more = (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 : (*p & 0xF8) == 0xF0 ? 3 : -1;
    if (more < 0) { p++; continue; }
    c = *p++ & (0x3F >> more);
    for (; more > 0 && (*p & 0xC0) == 0x80; more--) c = (c << 6) | (*p++ & 0x3F);
    if (more > 0) break;                                     /* cut off in mid-character  */
    if (c >= 0xA1 && c <= 0xFF) { out[o++] = (char)(0xC0 | (c >> 6)); out[o++] = (char)(0x80 | (c & 0x3F)); }
    else if (c == 0x152 || c == 0x153) { out[o++] = c & 1 ? 'o' : 'O'; out[o++] = 'e'; }
    else if (c == 0x132 || c == 0x133) { out[o++] = c & 1 ? 'i' : 'I'; out[o++] = 'j'; }
    else if (c >= 0x100 && c <= 0x17F && (c - 0x100) < sizeof(ext) - 1) out[o++] = ext[c - 0x100];
    else if (c == 0x2019 || c == 0x2018) out[o++] = '\'';
    else if (c == 0x2013 || c == 0x2014) out[o++] = '-';
    else out[o++] = '?';
  }
  out[o] = '\0';
}

/*  "AIRBUS A-321" -> "Airbus A-321": whole words in capitals, not the short ones. */
static void soften(char *s)
{
  for (char *p = s; *p; ) {
    char *e = p;
    bool caps = true;
    while (*e && *e != ' ' && *e != '-') { if (!isupper((unsigned char)*e)) caps = false; e++; }
    if (caps && e - p >= 4) for (char *q = p + 1; q < e; q++) *q = (char)tolower((unsigned char)*q);
    p = *e ? e + 1 : e;
  }
}

static void copy_trim(char *o, size_t n, const char *s)
{
  while (*s == ' ') s++;
  size_t l = strlen(s);
  while (l && s[l - 1] == ' ') l--;
  if (l >= n) l = n - 1;
  memcpy(o, s, l);
  o[l] = '\0';
}

/*--------------------------------------------------------------------------------------
 *  JSON. The aircraft are taken out of the reply one by one, so the document never holds
 *  more than one of them however many there are.
 *------------------------------------------------------------------------------------*/

/*  The end of the object that starts at p, or NULL if the text ends first. */
static const char *object_end(const char *p, const char *end)
{
  int  depth = 0;
  bool str = false;
  for (; p < end; p++) {
    if (str) {
      if (*p == '\\') p++;
      else if (*p == '"') str = false;
    }
    else if (*p == '"') str = true;
    else if (*p == '{' || *p == '[') depth++;
    else if (*p == '}' || *p == ']') { if (--depth == 0) return p + 1; }
  }
  return NULL;
}

static const char *find(const char *p, const char *end, const char *what)
{
  const size_t l = strlen(what);
  for (; p + l <= end; p++) if (*p == *what && !memcmp(p, what, l)) return p;
  return NULL;
}

/*--------------------------------------------------------------------------------------
 *  The kind of aircraft
 *
 *  A transponder with ADS-B sends an emitter category: A1 light (below 7 t), A2 small,
 *  A3 large, A4 the B757, A5 heavy (above 136 t), A6 fast, A7 rotorcraft; B1 to B7
 *  gliders, balloons, ultralights, drones; C ground vehicles, which are on the ground and
 *  never get this far. A0 is "no category given". Three kinds go by the type designator
 *  (ICAO Doc 8643) first: helicopters, some of which send A1, the long-range types, and
 *  the single-aisle and regional jets, for the ones that send A0, nothing or a wrong
 *  category; a few airliners do. Turboprops and business jets are not listed: by category
 *  they are what they send, without one they stay small. An aircraft without a category
 *  and a listed type is mostly heard by MLAT only, without ADS-B, which in Europe every
 *  aircraft above 5.7 t has to have: a small one.
 *------------------------------------------------------------------------------------*/
static const char HELI_TYPES[] =
  " A109 A119 A129 A139 A149 A169 A189 ALO2 ALO3 AS32 AS50 AS55 AS65 B06 B06T B105 B212"
  " B222 B230 B407 B412 B427 B429 B430 B47G B505 B525 BK17 EC20 EC25 EC30 EC35 EC45 EC55"
  " EC75 EH10 EN28 EN48 G2CA GAZL H160 H269 H47 H500 H53 H53S H60 KA32 LAMA LYNX MI2 MI24"
  " MI26 MI8 NH90 PUMA R22 R44 R66 S61 S64 S76 S92 TIGR UH1 ";
static const char WIDE_TYPES[] =
  " A124 A225 A306 A30B A310 A332 A333 A337 A338 A339 A342 A343 A345 A346 A359 A35K A388"
  " A3ST A400 B741 B742 B743 B744 B748 B74R B74S B762 B763 B764 B772 B773 B778 B779 B77L"
  " B77W B788 B789 B78X BLCF C17 C5 C5M DC10 IL86 IL96 L101 MD11 ";
static const char JET_TYPES[] =
  " A318 A319 A320 A321 A19N A20N A21N AJ27 B461 B462 B463 B712 B731 B732 B733 B734 B735"
  " B736 B737 B738 B739 B37M B38M B39M B3XM B752 B753 BCS1 BCS3 C919 CRJ1 CRJ2 CRJ7 CRJ9"
  " CRJX E135 E145 E170 E75L E75S E190 E195 E290 E295 F70 F100 MD81 MD82 MD83 MD87 MD88"
  " MD90 RJ1H RJ70 RJ85 SU95 ";

static bool listed(const char *list, const char *t)
{
  char k[8];
  const size_t n = strlen(t);
  if (n < 2 || n > 4) return false;
  snprintf(k, sizeof(k), " %s ", t);
  return strstr(list, k) != NULL;
}

uint8_t fl_kind(const char *t, const char *cat)
{
  if (listed(HELI_TYPES, t) || !strcmp(cat, "A7")) return FL_KIND_HELI;
  if (listed(WIDE_TYPES, t) || !strcmp(cat, "A5")) return FL_KIND_WIDE;
  if (listed(JET_TYPES, t)) return FL_KIND_JET;
  if (cat[0] == 'A' && cat[1] >= '2' && cat[1] <= '6' && !cat[2]) return FL_KIND_JET;
  return FL_KIND_LIGHT;                                   /* A0, A1, B1 to B7, none    */
}

/*  One aircraft; false if it is on the ground or has no position. */
static bool one_flight(JsonDocument &d, double lat, double lon, uint32_t now_ms, flight_t *f)
{
  if (!d["lat"].is<float>() || !d["lon"].is<float>()) return false;
  if (d["alt_baro"].is<const char *>()) return false;                          /* "ground" */
  const float ft = 0.3048f, kt = 0.514444f;

  memset(f, 0, sizeof(*f));
  /*  "~2a3b4c" is an address the ground network made up; kept apart from the real ones,
   *  and never 0, which the page takes for "none". */
  const char *hx = d["hex"] | "";
  f->hex = (uint32_t)strtoul(*hx == '~' ? hx + 1 : hx, NULL, 16) | (*hx == '~' ? 0x1000000UL : 0);
  if (!f->hex) return false;
  f->lat = d["lat"];
  f->lon = d["lon"];
  if (fabsf(f->lat) > 89 || fabsf(f->lon) > 180) return false;
  const float age = d["seen_pos"] | 0.0f;
  if (age > FL_DEAD_S) return false;
  f->pos_ms   = now_ms - (uint32_t)(age > 0 ? age * 1000 : 0);
  f->alt_m    = (d["alt_baro"] | (d["alt_geom"] | NAN)) * ft;
  f->gs_ms    = (d["gs"] | NAN) * kt;
  f->track    = d["track"] | NAN;
  f->climb_ms = (d["baro_rate"] | (d["geom_rate"] | NAN)) * ft / 60;
  f->dist_km  = fl_dist_km((float)lat, (float)lon, f->lat, f->lon);

  const char *sq = d["squawk"] | "";
  f->squawk    = (uint16_t)atoi(sq);
  f->emergency = f->squawk == 7500 || f->squawk == 7600 || f->squawk == 7700;

  char t[40];
  fl_latin1(d["r"] | "", t, sizeof(t));
  copy_trim(f->reg, sizeof(f->reg), t);
  fl_latin1(d["desc"] | (d["t"] | ""), t, sizeof(t));
  copy_trim(f->type, sizeof(f->type), t);
  soften(f->type);
  f->kind = fl_kind(d["t"] | "", d["category"] | "");
  copy_trim(f->cs, sizeof(f->cs), d["flight"] | "");
  f->has_cs = f->cs[0] != '\0';
  for (const char *c = f->cs; *c; c++) if (!isalnum((unsigned char)*c)) f->has_cs = false;
  if (!f->has_cs) {
    if (f->reg[0]) copy_trim(f->cs, sizeof(f->cs), f->reg);
    else           snprintf(f->cs, sizeof(f->cs), "%06X", (unsigned)(f->hex & 0xFFFFFF));
  }
  return true;
}

int flights_parse(const char *buf, size_t n, double lat, double lon, uint32_t now_ms,
                  flight_t out[FL_MAX])
{
  const char *end = buf + n;
  const char *p = find(buf, end, "\"ac\"");
  if (!p) p = find(buf, end, "\"aircraft\"");                /* the older form            */
  if (!p) return -1;
  while (p < end && *p != '[') p++;
  if (p >= end) return -1;
  p++;

  PSRAM_DOC(filter);
  for (const char *k : { "hex", "flight", "r", "t", "desc", "category", "alt_baro", "alt_geom", "gs", "track",
                         "baro_rate", "geom_rate", "squawk", "lat", "lon", "seen_pos" }) filter[k] = true;
  PSRAM_DOC(d);
  int got = 0;
  for (;;) {
    while (p < end && *p != '{' && *p != ']') p++;
    if (p >= end) return -1;                                 /* broken off in mid-list    */
    if (*p == ']') break;
    const char *e = object_end(p, end);
    if (!e) return -1;
    flight_t f;
    if (deserializeJson(d, p, (size_t)(e - p), DeserializationOption::Filter(filter)) == DeserializationError::Ok &&
        one_flight(d, lat, lon, now_ms, &f)) {
      int i = got < FL_MAX ? got : FL_MAX;                   /* sorted in, nearest first  */
      while (i > 0 && out[i - 1].dist_km > f.dist_km) { if (i < FL_MAX) out[i] = out[i - 1]; i--; }
      if (i < FL_MAX) { out[i] = f; if (got < FL_MAX) got++; }
    }
    p = e;
  }
  return got;
}

/*--------------------------------------------------------------------------------------
 *  Routes
 *------------------------------------------------------------------------------------*/

/*  The cities file (tools/make_airport_cities.py describes it) is read where it lies, a
 *  few bytes at a time: a binary search over 3 212 codes is a dozen reads. Plain POSIX
 *  calls rather than LittleFS's File, so that the PC test runs the same code on the same
 *  file; on the device they go through the VFS to LittleFS, which main.cpp mounts at
 *  "/littlefs" (LittleFS.begin()'s default). */
#ifndef FL_CITY_PATH
#define FL_CITY_PATH  "/littlefs" FL_CITY_FILE
#endif
#define FL_CITY_READ  48                     /* longest name + NUL; the script checks it */

static bool read_at(int fd, long off, void *buf, size_t n)
{
  return lseek(fd, off, SEEK_SET) == off && read(fd, buf, n) == (long)n;
}

static uint32_t le(const uint8_t *p, int n)
{
  uint32_t v = 0;
  while (n--) v = (v << 8) | p[n];
  return v;
}

/*  Opens the file and checks its header and length; -1 if it is missing or damaged. */
static int city_open(uint32_t *n, uint32_t *size)
{
  const int fd = open(FL_CITY_PATH, O_RDONLY | O_BINARY);
  if (fd < 0) return -1;
  uint8_t h[8];
  const long len = lseek(fd, 0, SEEK_END);
  if (read_at(fd, 0, h, sizeof(h)) && !memcmp(h, "FLC1", 4)) {
    *n = le(h + 4, 2);
    *size = le(h + 6, 2);
    if (len == (long)(8 + 6 * *n + *size)) return fd;
  }
  close(fd);
  return -1;
}

int fl_city_count(void)
{
  uint32_t n, size;
  const int fd = city_open(&n, &size);
  if (fd < 0) return -1;
  close(fd);
  return (int)n;
}

bool fl_airport_city(const char *icao, char *out, size_t len)
{
  if (len == 0) return false;
  out[0] = '\0';
  if (strlen(icao) != 4) return false;
  uint32_t k = 0, n, size;
  for (int i = 0; i < 4; i++) k = (k << 8) | (uint8_t)toupper((unsigned char)icao[i]);
  const int fd = city_open(&n, &size);
  if (fd < 0) return false;

  bool ok = false;
  uint8_t b[4];
  uint32_t lo = 0, hi = n;
  while (lo < hi) {
    const uint32_t m = (lo + hi) / 2;
    if (!read_at(fd, 8 + 4 * (long)m, b, 4)) { lo = hi = n; break; }
    if (le(b, 4) < k) lo = m + 1;
    else              hi = m;
  }
  if (lo < n && read_at(fd, 8 + 4 * (long)lo, b, 4) && le(b, 4) == k &&
      read_at(fd, 8 + 4 * (long)n + 2 * (long)lo, b, 2)) {
    const uint32_t at = le(b, 2);
    char name[FL_CITY_READ];
    const size_t want = at < size ? (size - at < sizeof(name) ? size - at : sizeof(name)) : 0;
    if (want && read_at(fd, 8 + 6 * (long)n + (long)at, name, want) && memchr(name, '\0', want) && name[0]) {
      snprintf(out, len, "%s", name);
      ok = true;
    }
  }
  close(fd);
  return ok;
}

static void cut_at(char *s, const char *what)
{
  char *p = strstr(s, what);
  if (p && p != s) *p = '\0';
}

/*  The city of an airport, Latin-1: from the table, else from `name` (Latin-1 as well) -
 *  a city, or with `is_airport` the airport's own name, which loses its "Airport". */
static void city_of(char *out, size_t n, const char *icao, const char *name, bool is_airport)
{
  char c[FL_CITY_READ];
  if (fl_airport_city(icao, c, sizeof(c))) fl_latin1(c, out, n);
  else {
    copy_trim(c, sizeof(c), name);                           /* whole first: cut short,   */
    if (is_airport)                                          /* "... Internationa" stays  */
      for (const char *w : { " International", " Airport", " Airfield" }) cut_at(c, w);
    copy_trim(out, n, c);
  }
  cut_at(out, " (");                                         /* "Helsinki (Vantaa)"       */
  if (strlen(out) + 3 >= n) cut_at(out, ", ");               /* full: as in the table     */
  if (!out[0]) snprintf(out, n, "%s", *icao ? icao : "?");
}

bool fl_route_parse(const char *buf, size_t n, fl_route_t *out)
{
  PSRAM_DOC(filter);
  JsonObject ff = filter["response"]["flightroute"].to<JsonObject>();
  ff["airline"]["name"] = true;
  for (const char *k : { "origin", "destination" })
    for (const char *v : { "icao_code", "municipality", "name", "latitude", "longitude" }) ff[k][v] = true;
  PSRAM_DOC(d);
  if (deserializeJson(d, buf, n, DeserializationOption::Filter(filter)) != DeserializationError::Ok) return false;
  JsonObject r = d["response"]["flightroute"];
  if (r.isNull()) return false;
  JsonObject a = r["origin"], b = r["destination"];
  if (!a["latitude"].is<float>() || !b["latitude"].is<float>()) return false;
  char t[40];
  fl_latin1(r["airline"]["name"] | "", out->airline, sizeof(out->airline));
  fl_latin1(a["municipality"] | (a["name"] | "?"), t, sizeof(t));
  city_of(out->from, sizeof(out->from), a["icao_code"] | "", t, false);
  fl_latin1(b["municipality"] | (b["name"] | "?"), t, sizeof(t));
  city_of(out->to, sizeof(out->to), b["icao_code"] | "", t, false);
  out->from_lat = a["latitude"]; out->from_lon = a["longitude"];
  out->to_lat   = b["latitude"]; out->to_lon   = b["longitude"];
  return true;
}

int fl_hexdb_parse(const char *buf, size_t n, fl_stop_t *out, int max)
{
  PSRAM_DOC(filter);
  for (const char *k : { "icao", "name", "latitude", "longitude" }) filter["airports"][0][k] = true;
  PSRAM_DOC(d);
  if (deserializeJson(d, buf, n, DeserializationOption::Filter(filter)) != DeserializationError::Ok) return 0;
  int got = 0;
  for (JsonObject a : d["airports"].as<JsonArray>()) {
    if (got >= max) break;
    fl_stop_t *s = &out[got++];
    memset(s, 0, sizeof(*s));
    copy_trim(s->icao, sizeof(s->icao), a["icao"] | "");
    fl_latin1(a["name"] | "", s->name, sizeof(s->name));
    /*  null where hexdb does not know the airport, and then the leg cannot be judged. */
    s->lat = a["latitude"].is<float>()  ? a["latitude"].as<float>()  : NAN;
    s->lon = a["longitude"].is<float>() ? a["longitude"].as<float>() : NAN;
  }
  return got;
}

bool fl_route_pick(const fl_stop_t *s, int n, float lat, float lon, float track, fl_route_t *out)
{
  int   a = -1;
  float best = 0;
  for (int i = 0; i + 1 < n; i++) {
    const fl_stop_t &p = s[i], &q = isnan(lat) ? s[n - 1] : s[i + 1];
    if (isnan(p.lat) || isnan(p.lon) || isnan(q.lat) || isnan(q.lon)) continue;
    if (isnan(lat)) { a = i; break; }
    fl_route_t leg;
    memset(&leg, 0, sizeof(leg));
    leg.from_lat = p.lat; leg.from_lon = p.lon; leg.to_lat = q.lat; leg.to_lon = q.lon;
    if (!fl_route_fits(&leg, lat, lon, track)) continue;
    /*  Near a stop the legs on both sides of it fit; the one with the smaller detour. */
    const float e = fl_dist_km(p.lat, p.lon, lat, lon) + fl_dist_km(lat, lon, q.lat, q.lon) -
                    fl_dist_km(p.lat, p.lon, q.lat, q.lon);
    if (a < 0 || e < best) { a = i; best = e; }
  }
  if (a < 0) return false;
  const fl_stop_t &p = s[a], &q = isnan(lat) ? s[n - 1] : s[a + 1];
  city_of(out->from, sizeof(out->from), p.icao, p.name, true);
  city_of(out->to,   sizeof(out->to),   q.icao, q.name, true);
  out->from_lat = p.lat; out->from_lon = p.lon;
  out->to_lat   = q.lat; out->to_lon   = q.lon;
  return true;
}

bool fl_airline_parse(const char *buf, size_t n, char *out, size_t len)
{
  PSRAM_DOC(filter);
  filter["response"][0]["name"] = true;
  PSRAM_DOC(d);
  if (deserializeJson(d, buf, n, DeserializationOption::Filter(filter)) != DeserializationError::Ok) return false;
  const char *s = d["response"][0]["name"] | "";
  if (!*s) return false;
  fl_latin1(s, out, len);
  return true;
}

/*  What speaks against a flight of AeroAPI's being the one in the air, into `out`; "" if
 *  nothing does, and then its take-off into `off`. */
static void aero_objection(JsonObject f, uint32_t now, uint32_t *off, char *out, size_t n)
{
  const char *on = f["actual_on"] | "", *t = f["actual_off"] | "";
  *off = iso_time(t);
  out[0] = '\0';
  if (f["cancelled"] | false)         { copy_trim(out, n, "cancelled"); return; }
  if (!f["actual_on"].isNull()) {
    if (iso_time(on)) snprintf(out, n, "landed %.5sZ", on + 11);          /* "...T08:12:00Z" */
    else              copy_trim(out, n, "landed");
    return;
  }
  if (f["origin"].isNull())           copy_trim(out, n, "no origin");       /* no flight plan */
  else if (f["destination"].isNull()) copy_trim(out, n, "no destination");
  else if (!*off)                     copy_trim(out, n, "no take-off time");
  else if (*off > now + 600)          copy_trim(out, n, "take-off in the future");
  else if (now - *off > FL_AERO_AIR_S) snprintf(out, n, "off %lu h ago", (unsigned long)((now - *off) / 3600));
  if (!out[0]) return;
  /*  FlightAware's own word for it, "Scheduled", "En Route / On Time". */
  const char *st = f["status"] | "";
  size_t      k  = strlen(out);
  if (*st && k + 8 < n) {
    k += (size_t)snprintf(out + k, n - k, ", \"");
    for (int i = 0; i < 32 && st[i] && k + 2 < n; i++) out[k++] = st[i] >= 0x20 && st[i] < 0x7F ? st[i] : '?';
    out[k++] = '"';
    out[k]   = '\0';
  }
}

/*  FlightAware AeroAPI: the flights of a registration or call sign, newest first. Wanted
 *  is the one in the air: off its runway, not yet on one, not given up, and off no more
 *  than FL_AERO_AIR_S ago - a flight whose landing FlightAware never saw stays "in the
 *  air" for ever. Of two such, the later take-off. Its airports carry no position, so
 *  fl_route_fits() cannot judge it - nor does it need to: this is the aircraft's own
 *  flight plan, not a table by call sign. */
bool fl_aero_parse(const char *buf, size_t n, uint32_t now, fl_route_t *out, char *op, size_t oplen,
                   char *why, size_t whylen)
{
  copy_trim(why, whylen, "not the reply expected");
  PSRAM_DOC(filter);
  JsonObject ff = filter["flights"][0].to<JsonObject>();
  for (const char *k : { "ident", "status", "actual_off", "actual_on", "cancelled", "operator_icao" }) ff[k] = true;
  for (const char *k : { "origin", "destination" })
    for (const char *v : { "code", "code_icao", "city", "name" }) ff[k][v] = true;
  PSRAM_DOC(d);
  if (deserializeJson(d, buf, n, DeserializationOption::Filter(filter)) != DeserializationError::Ok) return false;

  JsonArray flights = d["flights"].as<JsonArray>();
  if (flights.isNull()) return false;
  JsonObject best;
  uint32_t   best_off = 0;
  int        told = 0;
  size_t     k = (size_t)snprintf(why, whylen, flights.size() ? "none in the air of %u:" : "no flight listed",
                                  (unsigned)flights.size());
  for (JsonObject f : flights) {
    uint32_t off;
    char     no[72];
    aero_objection(f, now, &off, no, sizeof(no));
    if (!no[0]) {
      if (off > best_off) { best = f; best_off = off; }
    }
    else if (told < 3 && k < whylen) {                       /* the newest three will do  */
      k += (size_t)snprintf(why + k, whylen - k, "%s %.10s %s", told ? ";" : "", f["ident"] | "?", no);
      told++;
    }
  }
  if (best.isNull()) return false;
  why[0] = '\0';

  memset(out, 0, sizeof(*out));
  for (int i = 0; i < 2; i++) {
    JsonObject a = best[i ? "destination" : "origin"];
    char      *c = i ? out->to : out->from;
    const size_t cn = i ? sizeof(out->to) : sizeof(out->from);
    const char *icao = a["code_icao"] | (a["code"] | "");
    const char *city = a["city"] | "";
    char t[40];
    fl_latin1(*city ? city : (a["name"] | ""), t, sizeof(t));
    city_of(c, cn, strlen(icao) == 4 ? icao : "", t, !*city);
  }
  out->from_lat = out->from_lon = out->to_lat = out->to_lon = NAN;
  if (op) copy_trim(op, oplen, best["operator_icao"] | "");
  return true;
}

void fl_aero_error(const char *buf, size_t n, char *out, size_t len)
{
  size_t k = 0;
  /*  Control characters and runs of spaces become one space: it is to stay one line. */
  auto add = [&](const char *s, size_t m) {
    for (size_t i = 0; i < m && s[i] && k + 1 < len; i++) {
      const char c = (unsigned char)s[i] < 0x20 || s[i] == 0x7F ? ' ' : s[i];
      if (c != ' ' || (k && out[k - 1] != ' ')) out[k++] = c;
    }
  };
  PSRAM_DOC(d);
  if (deserializeJson(d, buf, n) == DeserializationError::Ok && d.is<JsonObject>()) {
    const char *why    = d["reason"] | (d["title"] | "");
    const char *detail = d["detail"] | "";
    add(why, strlen(why));
    if (*why && *detail) add(": ", 2);
    add(detail, strlen(detail));
  }
  else add(buf, n);
  /*  Cut by `len` inside a UTF-8 character: without that character. */
  if (k + 1 == len) {
    size_t i = k;
    while (i && ((unsigned char)out[i - 1] & 0xC0) == 0x80) i--;
    if (i && (unsigned char)out[i - 1] >= 0xC0) {
      const unsigned char c = (unsigned char)out[i - 1];
      const size_t need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
      if (k - (i - 1) < need) k = i - 1;
    }
  }
  while (k && out[k - 1] == ' ') k--;
  out[k] = '\0';
}

/*--------------------------------------------------------------------------------------
 *  The device: buffers, fetches, the map file
 *------------------------------------------------------------------------------------*/
#ifndef FLIGHTS_HOST_TEST

#define FL_URL        "https://opendata.adsb.fi/api/v3/lat/%.1f/lon/%.1f/dist/%d"
#define FL_HEXDB_URL  "https://hexdb.io/api/v2/routes/%s"
#define FL_ROUTE_URL  "https://api.adsbdb.com/v0/callsign/%s"
#define FL_LINE_URL   "https://api.adsbdb.com/v0/airline/%s"
#define FL_AERO_URL   "https://aeroapi.flightaware.com/aeroapi/flights/%s?ident_type=%s&start=%s&end=%s&max_pages=1"
/*  hexdb.io asks for one that names the project; nothing personal in it. */
#define FL_AGENT      "Wetterdisplay (ESP32)"
#define FL_MAP_FILE   "/flmap.bin"
#define FL_MAP_RETRY      (60UL * 1000UL)     /* after a failure, with the page open      */
#define FL_MAP_RETRY_BG   (300UL * 1000UL)    /* ... and without                          */

/*  About 600 bytes an aircraft: 300 of them. Around Hamburg it is a tenth of that. Taken
 *  from PSRAM per fetch and given back. */
#define FL_BUF_MAX    (192 * 1024)
#define FL_ROUTE_MAX  (8 * 1024)
/*  AeroAPI: the scheduled departures from FL_AERO_AIR_S ago, the longest flight that can
 *  still be in the air, to FL_AERO_AHEAD_S ahead, for one that left early. Without such a
 *  window the reply holds two weeks of the aircraft's flights, about 2.5 kB each; with
 *  it, an airliner's day of four to eight. */
#define FL_AERO_MAX      (48 * 1024)
#define FL_AERO_ERR_MAX  1024                 /* of the text that comes with an error     */
#define FL_AERO_AHEAD_S  (2UL * 3600UL)
#define FL_AERO_NVS      "aero"               /* today's count, over restarts             */
/*  As for the radar frames, whose map this is. */
#define FL_PNG_MAX    (((SCREEN_W * SCREEN_H) / 4 > (56 * 1024)) ? (SCREEN_W * SCREEN_H) / 4 : (56 * 1024))

#define FL_ROUTES     12
#define FL_AIRLINES   16

/*  An airline's name by its ICAO code; name "" if adsbdb does not know it. */
typedef struct {
  char code[4];
  char name[32];
} fl_airline_t;

/*  What the map shows. Written in front of the PNG in the file. */
typedef struct {
  uint32_t magic;
  int32_t  lat_e4, lon_e4, mpp_cm;
  uint16_t w, h;
  uint32_t len;
} map_sig_t;
#define MAP_MAGIC  0x31504C46UL               /* "FLP1" */

typedef struct {
  flight_t   live[FL_MAX];                    /* guarded by fl_mux                        */
  flight_t   stage[FL_MAX];                   /* net_task's                               */
  fl_route_t route[FL_ROUTES];                /* guarded; the last ones asked for         */
  fl_airline_t line[FL_AIRLINES];             /* net_task's                               */
  char       url[700];                        /* the map request                          */
} fl_mem_t;

static fl_mem_t          *fm       = nullptr;
static SemaphoreHandle_t  fl_mux   = nullptr;
static int                live_n   = 0;
static bool               have     = false;
static uint32_t           live_at  = 0, live_ms = 0;
static char               fl_msg[64] = "";
static int                route_i  = 0;       /* the next slot to be reused               */
static int                line_i   = 0;       /* the same for fm->line                    */
static uint16_t           route_n[4] = {};    /* from hexdb, adsbdb, AeroAPI; none        */
static uint32_t           aero_day   = 0;     /* local date of the counts, days since 1970 */
static uint8_t            aero_used  = 0;     /* AeroAPI queries that day                 */
static uint8_t            aero_found = 0;     /* ... and routes they gave                 */

static uint8_t  *map_png  = nullptr;          /* guarded                                  */
static map_sig_t map_sig  = {};               /* guarded; len 0 = none                    */
static bool      file_tried = false;          /* for the signature wanted now             */
static map_sig_t file_for = {};
static bool      map_failed = false;          /* the last fetch, for that signature       */

/*  When each was last tried and how long to wait after that: right across the wrap of
 *  millis(), however long the page has been closed. */
static uint32_t fl_tried = 0, fl_wait = 0, map_tried = 0;
static bool due(uint32_t tried, uint32_t wait) { return wait == 0 || millis() - tried >= wait; }
static uint32_t log_n   = 0;                  /* every fetch logs a line at first         */

void flights_lock(void)   { if (fl_mux) xSemaphoreTake(fl_mux, portMAX_DELAY); }
void flights_unlock(void) { if (fl_mux) xSemaphoreGive(fl_mux); }

void flights_begin(void)
{
  fl_mux = xSemaphoreCreateMutex();
  fm = (fl_mem_t *)heap_caps_calloc(1, sizeof(fl_mem_t), MALLOC_CAP_SPIRAM);
  if (!fl_mux || !fm) Log.println("flights: no PSRAM for the buffers");
}

bool flights_active(void)
{
  return fm && page_on(PAGE_FLIGHTS) && page_current == PAGE_FLIGHTS && ui_seen() && !ota_active;
}

static map_sig_t sig_now(void)
{
  map_sig_t s = { MAP_MAGIC, (int32_t)lround(radar_lat * 1e4), (int32_t)lround(radar_lon * 1e4),
                  (int32_t)lroundf(cfg.radar_m_per_px * 100), SCREEN_W, SCREEN_H, 0 };
  return s;
}

/*  The same scale and size, and the same place to within a pixel of the map: the position is
 *  measured again now and then (LOC_REFRESH_DAYS) and comes out some metres elsewhere each
 *  time, which is no reason for another download. 1e-4 degrees are 11.13 m. */
static bool sig_same(const map_sig_t &a, const map_sig_t &b)
{
  if (a.magic != b.magic || a.mpp_cm != b.mpp_cm || a.w != b.w || a.h != b.h) return false;
  const float north = (a.lat_e4 - b.lat_e4) * 11.13f;
  const float east  = (a.lon_e4 - b.lon_e4) * 11.13f * cosf(a.lat_e4 * 1e-4f * (float)(M_PI / 180.0));
  return hypotf(north, east) * 100 < a.mpp_cm;
}

const uint8_t *flights_map(size_t *len)
{
  if (!map_png || !map_sig.len || !sig_same(map_sig, sig_now())) return nullptr;
  *len = map_sig.len;
  return map_png;
}

/*  The first call sign somebody is waiting for; false if none. */
static bool route_wanted(char cs[9])
{
  bool yes = false;
  flights_lock();
  for (int i = 0; i < FL_ROUTES && !yes; i++)
    if (fm->route[i].state == FL_ROUTE_WAIT) { memcpy(cs, fm->route[i].cs, 9); yes = true; }
  flights_unlock();
  return yes;
}

static bool map_due(void)
{
  size_t l;
  flights_lock();
  const bool ok = flights_map(&l) != nullptr;
  flights_unlock();
  return !ok && (!map_failed || due(map_tried, flights_active() ? FL_MAP_RETRY : FL_MAP_RETRY_BG));
}

bool flights_due(void)
{
  if (!flights_active()) return false;
  char cs[9];
  return due(fl_tried, fl_wait) || route_wanted(cs) || map_due();
}

void flights_get(flight_t out[FL_MAX], flights_info_t *info)
{
  memset(info, 0, sizeof(*info));
  if (!fm) return;
  flights_lock();
  memcpy(out, fm->live, live_n * sizeof(flight_t));
  info->n      = live_n;
  info->have   = have;
  info->at     = live_at;
  info->age_ms = have ? millis() - live_ms : 0;
  strlcpy(info->msg, fl_msg, sizeof(info->msg));
  flights_unlock();
}

void flights_route(const char *cs, fl_route_t *out)
{
  memset(out, 0, sizeof(*out));
  if (!fm) return;
  flights_lock();
  int k = -1;
  for (int i = 0; i < FL_ROUTES; i++)
    if (fm->route[i].state != FL_ROUTE_UNASKED && !strcmp(fm->route[i].cs, cs)) k = i;
  if (k < 0) {
    k = route_i;
    route_i = (route_i + 1) % FL_ROUTES;
    memset(&fm->route[k], 0, sizeof(fl_route_t));
    strlcpy(fm->route[k].cs, cs, sizeof(fm->route[k].cs));
    fm->route[k].state = FL_ROUTE_WAIT;
  }
  *out = fm->route[k];
  flights_unlock();
}

static void fetch_flights(void)
{
  /*  Out to the corners of the picture, plus what the rounding of the position can be
   *  off by: 0.05 degrees each way, 3 and 2 nautical miles. */
  const float half_km = hypotf(SCREEN_W, SCREEN_H) / 2 * cfg.radar_m_per_px / 1000.0f;
  int nm = (int)ceilf(half_km / 1.852f) + 4;
  if (nm > FL_RADIUS_NM) nm = FL_RADIUS_NM;

  char     url[96], err[64];
  NetReply r;
  snprintf(url, sizeof(url), FL_URL, radar_lat, radar_lon, nm);
  const uint32_t t0 = millis();
  const bool     ok = net_get({ "flights", FL_BUF_MAX, 10000 }, url, r, err, sizeof(err));
  const uint32_t t1 = millis();
  int n = -1;
  if (ok) {
    n = flights_parse(r.data, r.len, radar_lat, radar_lon, t1, fm->stage);
    if (n < 0) strlcpy(err, "unexpected reply", sizeof(err));
  }

  flights_lock();
  strlcpy(fl_msg, err, sizeof(fl_msg));
  if (n >= 0) {
    memcpy(fm->live, fm->stage, n * sizeof(flight_t));
    live_n  = n;
    have    = true;
    live_ms = t1;
    live_at = (uint32_t)time(nullptr);
  }
  flights_unlock();

  fl_tried = millis();
  fl_wait  = n >= 0 ? FL_PERIOD_MS : FL_RETRY_MS;
  page_stale[PAGE_FLIGHTS] = true;
  if (n < 0)
    Log.printf("[flights] %s\n", err);
  else if (log_n++ < 5 || log_n % 30 == 0)                   /* every five minutes after that */
    Log.printf("[flights] %d in the air within %d NM, %u B, %lu ms, parsed in %lu ms\n",
               n, nm, (unsigned)r.len, (unsigned long)(t1 - t0), (unsigned long)(millis() - t1));
}

/*  Where the aircraft with that call sign is now and which way it flies; false if it is no
 *  longer in the list. */
static bool route_where(const char *cs, float *lat, float *lon, float *track, char *reg, size_t reglen)
{
  bool found = false;
  flights_lock();
  for (int i = 0; i < live_n && !found; i++) {
    const flight_t &f = fm->live[i];
    if (!f.has_cs || strcmp(f.cs, cs)) continue;
    fl_position(&f, millis(), lat, lon);
    *track = f.track;
    strlcpy(reg, f.reg, reglen);
    found  = true;
  }
  flights_unlock();
  return found;
}

/*  The name of the airline that flies under this call sign, by its first three letters;
 *  "" if they are not letters or adsbdb.com does not know them. An answer is kept, a
 *  failure is not. */
static void airline_of(const char *cs, char *out, size_t n)
{
  char code[4];
  out[0] = '\0';
  for (int i = 0; i < 3; i++) if (!isalpha((unsigned char)cs[i])) return;
  memcpy(code, cs, 3);
  code[3] = '\0';
  for (int i = 0; i < FL_AIRLINES; i++)
    if (!strcmp(fm->line[i].code, code)) { strlcpy(out, fm->line[i].name, n); return; }

  char         url[64], err[64];
  NetReply     reply;
  fl_airline_t &l = fm->line[line_i];
  line_i = (line_i + 1) % FL_AIRLINES;
  memset(&l, 0, sizeof(l));
  snprintf(url, sizeof(url), FL_LINE_URL, code);
  const bool ok = net_get({ "airline", FL_ROUTE_MAX, 8000, nullptr, FL_AGENT }, url, reply, err, sizeof(err));
  if (ok) fl_airline_parse(reply.data, reply.len, l.name, sizeof(l.name));
  if (ok || reply.code == 404) memcpy(l.code, code, sizeof(l.code));
  strlcpy(out, l.name, n);
}

/*----- FlightAware AeroAPI --------------------------------------------------------------*/

static uint32_t local_day(void)
{
  const time_t t = time(nullptr);
  struct tm    tm;
  if (t < 1700000000) return 0;                              /* no NTP time yet           */
  localtime_r(&t, &tm);
  return (uint32_t)days_from_civil(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

/*  Today's counts: read from NVS the first time, back to zero on a new day. net_task. */
static void aero_roll(void)
{
  const uint32_t day = local_day();
  if (!day || day == aero_day) return;
  Preferences p;
  uint32_t    stored = 0;
  uint8_t     n = 0, hit = 0;
  if (p.begin(FL_AERO_NVS, false)) {
    stored = p.getULong("day", 0);
    n      = p.getUChar("n", 0);
    hit    = p.getUChar("hit", 0);
    p.end();
  }
  aero_used  = stored == day ? n : 0;
  aero_found = stored == day ? hit : 0;
  aero_day   = day;
}

static void aero_note(bool found)
{
  if (aero_used < 255) aero_used++;
  if (found && aero_found < 255) aero_found++;
  Preferences p;
  if (p.begin(FL_AERO_NVS, false)) {
    p.putULong("day", aero_day);
    p.putUChar("n", aero_used);
    p.putUChar("hit", aero_found);
    p.end();
  }
}

void flights_aero_today(uint8_t *used, uint8_t *found)
{
  const bool today = aero_day && aero_day == local_day();
  *used  = today ? aero_used : 0;
  *found = today ? aero_found : 0;
}

/*  The route from FlightAware, by the aircraft's registration (FlightAware writes it
 *  without the dash: SE-RXB is SERXB), else by its call sign. Every query sent counts
 *  against today's limit, whatever came of it: FlightAware bills one that reached it,
 *  found or not, and one that did not is too rare to tell apart. The key goes in a
 *  header, never into the URL or the log. */
static bool aero_fetch(const char *cs, const char *reg, fl_route_t *r, char *op, size_t oplen,
                       char *err, size_t errlen)
{
  aero_roll();
  if (!cfg.fa_day)                { strlcpy(err, "off (0 a day)", errlen); return false; }
  if (!aero_day)                  { strlcpy(err, "no time yet", errlen);   return false; }
  if (aero_used >= cfg.fa_day)    { snprintf(err, errlen, "today's %u used", (unsigned)cfg.fa_day); return false; }
  if (WiFi.status() != WL_CONNECTED) { strlcpy(err, "no WiFi", errlen);    return false; }
  char key[72];
  if (!sec_get(SEC_AERO, key, sizeof(key)) || !key[0]) {
    sec_wipe(key, sizeof(key));
    strlcpy(err, "key does not decrypt", errlen);
    return false;
  }

  char        id[16];
  const char *type = "registration";
  size_t      k = 0;
  for (const char *p = reg; *p && k + 1 < sizeof(id); p++)
    if (isalnum((unsigned char)*p)) id[k++] = (char)toupper((unsigned char)*p);
  id[k] = '\0';
  if (k < 3) { strlcpy(id, cs, sizeof(id)); type = "designator"; }

  const time_t now = time(nullptr);
  const time_t t0 = now - (time_t)FL_AERO_AIR_S, t1 = now + (time_t)FL_AERO_AHEAD_S;
  char         a[24], b[24], url[200];
  struct tm    tm;
  gmtime_r(&t0, &tm); strftime(a, sizeof(a), "%Y-%m-%dT%H:%M:%SZ", &tm);
  gmtime_r(&t1, &tm); strftime(b, sizeof(b), "%Y-%m-%dT%H:%M:%SZ", &tm);
  snprintf(url, sizeof(url), FL_AERO_URL, id, type, a, b);

  NetReply   reply;
  const bool ok = net_get({ "aeroapi", FL_AERO_MAX, 10000, "application/json", FL_AGENT, "x-apikey", key,
                            FL_AERO_ERR_MAX }, url, reply, err, errlen);
  if (!ok && reply.data && strstr(reply.data, key)) reply.drop();   /* never into the log */
  sec_wipe(key, sizeof(key));
  bool found = false;
  if (!ok && reply.code > 0) {
    char why[140] = "";
    if (reply.data) fl_aero_error(reply.data, reply.len, why, sizeof(why));
    snprintf(err, errlen, "HTTP %d for %s %s%s%s", reply.code, type, id, *why ? ": " : "", why);
  }
  if (ok) {
    char why[200];
    found = fl_aero_parse(reply.data, reply.len, (uint32_t)now, r, op, oplen, why, sizeof(why));
    if (!found) snprintf(err, errlen, "%s %s: %s (%u B)", type, id, why, (unsigned)reply.len);
  }
  aero_note(found);
  return found;
}

/*  Into the slot that waits for it; with `line`, only the airline into the one that has
 *  the route already. */
static void route_put(const fl_route_t &r, bool line)
{
  flights_lock();
  for (int i = 0; i < FL_ROUTES; i++) {
    fl_route_t &s = fm->route[i];
    if (strcmp(s.cs, r.cs)) continue;
    if (!line && s.state == FL_ROUTE_WAIT) s = r;
    else if (line && s.state == FL_ROUTE_KNOWN) strlcpy(s.airline, r.airline, sizeof(s.airline));
  }
  flights_unlock();
  page_stale[PAGE_FLIGHTS] = true;
}

/*  hexdb.io first, adsbdb.com if hexdb has no route the aircraft is on, FlightAware if
 *  neither has and a key is stored (flights.h). Three requests at most for the route and
 *  one for the airline, which adsbdb's route brings along and which is kept for the next
 *  aircraft of the same airline. */
static void fetch_route(const char *cs)
{
  static const char *const SRC[] = { "hexdb", "adsbdb", "aeroapi" };
  char       url[80], e1[64] = "", e2[64] = "", e3[256] = "no key", reg[12] = "", op[8] = "";
  NetReply   reply;
  fl_route_t r, b;
  float      lat = NAN, lon = NAN, track = NAN;
  int        src = 3;                                        /* hexdb, adsbdb, AeroAPI, none */
  static bool told = false;
  if (!told) {                                               /* once: the cities there?   */
    told = true;
    const int c = fl_city_count();
    if (c > 0) Log.printf("[flights] cities of %d airports from %s\n", c, FL_CITY_FILE);
    else       Log.printf("[flights] %s missing or damaged - airport names instead of cities "
                          "until the filesystem image is uploaded\n", FL_CITY_FILE);
  }
  memset(&r, 0, sizeof(r));
  route_where(cs, &lat, &lon, &track, reg, sizeof(reg));

  snprintf(url, sizeof(url), FL_HEXDB_URL, cs);
  if (net_get({ "route", FL_ROUTE_MAX, 8000, nullptr, FL_AGENT }, url, reply, e1, sizeof(e1))) {
    fl_stop_t s[FL_STOPS_MAX];
    const int n = fl_hexdb_parse(reply.data, reply.len, s, FL_STOPS_MAX);
    if (n >= 2 && fl_route_pick(s, n, lat, lon, track, &r)) src = 0;
    else strlcpy(e1, n >= 2 ? "not on its route" : "no route in the reply", sizeof(e1));
  }
  if (src == 3) {
    memset(&b, 0, sizeof(b));
    snprintf(url, sizeof(url), FL_ROUTE_URL, cs);
    if (net_get({ "route", FL_ROUTE_MAX, 8000, nullptr, FL_AGENT }, url, reply, e2, sizeof(e2)) &&
        fl_route_parse(reply.data, reply.len, &b)) {
      if (isnan(lat) || fl_route_fits(&b, lat, lon, track)) { r = b; src = 1; }
      else {
        strlcpy(r.airline, b.airline, sizeof(r.airline));    /* right all the same        */
        strlcpy(e2, "not on its route", sizeof(e2));
      }
    }
    else if (!e2[0]) strlcpy(e2, "no route in the reply", sizeof(e2));
  }
  if (src == 3 && sec_has(SEC_AERO)) {
    memset(&b, 0, sizeof(b));
    e3[0] = '\0';
    if (aero_fetch(cs, reg, &b, op, sizeof(op), e3, sizeof(e3))) {
      strlcpy(b.airline, r.airline, sizeof(b.airline));      /* adsbdb's, if it had one   */
      r   = b;
      src = 2;
    }
  }
  strlcpy(r.cs, cs, sizeof(r.cs));
  r.state = src < 3 ? FL_ROUTE_KNOWN : FL_ROUTE_NONE;
  route_put(r, false);
  route_n[src]++;

  if (src == 0 || src == 2) {
    char al[32];
    airline_of(src == 2 && op[0] ? op : cs, al, sizeof(al));
    if (al[0]) { strlcpy(r.airline, al, sizeof(r.airline)); route_put(r, true); }
  }
  char aero[40] = "";
  if (src == 2 || (e3[0] && strcmp(e3, "no key")))
    snprintf(aero, sizeof(aero), ", aeroapi today %u of %u", (unsigned)aero_used, (unsigned)cfg.fa_day);
  if (src < 3)
    Log.printf("[flights] %s: %s, %s - %s, from %s (so far hexdb %u, adsbdb %u, aeroapi %u, none %u%s)\n",
               cs, r.airline[0] ? r.airline : "?", r.from, r.to, SRC[src],
               route_n[0], route_n[1], route_n[2], route_n[3], aero);
  else
    Log.printf("[flights] %s: no route (hexdb: %s; adsbdb: %s; aeroapi: %s) "
               "(so far hexdb %u, adsbdb %u, aeroapi %u, none %u%s)\n",
               cs, e1, e2, e3, route_n[0], route_n[1], route_n[2], route_n[3], aero);
}

/*  Makes `png` the map; takes the buffer over. */
static void map_set(uint8_t *png, const map_sig_t &s)
{
  flights_lock();
  uint8_t *old = map_png;
  map_png = png;
  map_sig = s;
  flights_unlock();
  if (old) heap_caps_free(old);
  page_stale[PAGE_FLIGHTS] = true;
}

static bool map_load(const map_sig_t &want)
{
  File f = LittleFS.open(FL_MAP_FILE, "r");
  if (!f) return false;
  map_sig_t s;
  uint8_t  *b = nullptr;
  bool ok = f.read((uint8_t *)&s, sizeof(s)) == sizeof(s) && sig_same(s, want) &&
            s.len > 100 && s.len <= FL_PNG_MAX &&
            (b = (uint8_t *)heap_caps_malloc(s.len, MALLOC_CAP_SPIRAM)) != nullptr &&
            f.read(b, s.len) == s.len;
  f.close();
  if (!ok) { if (b) heap_caps_free(b); return false; }
  map_set(b, s);
  Log.printf("[flights] map from %s, %u B\n", FL_MAP_FILE, (unsigned)s.len);
  return true;
}

static void fetch_map(void)
{
  map_sig_t want = sig_now();
  char      err[64];
  NetReply  r;
  radar_map_url(fm->url, sizeof(fm->url));
  bool ok = net_get({ "map", FL_PNG_MAX, 30000 }, fm->url, r, err, sizeof(err));
  if (ok && (r.len < 100 || memcmp(r.data, "\x89PNG\r\n\x1a\n", 8) != 0)) {
    ok = false;
    strlcpy(err, "not a PNG", sizeof(err));
  }
  map_failed = !ok;
  if (!ok) {
    map_tried = millis();
    Log.printf("[flights] map: %s\n", err);
    return;
  }
  want.len = (uint32_t)r.len;
  File f = LittleFS.open(FL_MAP_FILE, "w");
  if (f) {
    ok = f.write((const uint8_t *)&want, sizeof(want)) == sizeof(want) &&
         f.write((const uint8_t *)r.data, r.len) == r.len;
    f.close();
    if (!ok) LittleFS.remove(FL_MAP_FILE);
  }
  Log.printf("[flights] map fetched, %u B\n", (unsigned)want.len);
  map_set((uint8_t *)r.take(), want);
}

/*  The map from the file, tried once per place and scale. */
static void map_from_file(void)
{
  const map_sig_t want = sig_now();
  if (file_tried && sig_same(file_for, want)) return;
  file_tried = true;
  file_for   = want;
  map_failed = false;
  if (map_due()) map_load(want);
}

void flights_map_begin(void)
{
  if (fm && page_on(PAGE_FLIGHTS)) map_from_file();
}

/*  The file as it is, header and PNG, whether it fits the position now or not: map_load()
 *  decides that later, as it does at every start. */
static uint8_t *held     = nullptr;
static size_t   held_len = 0;

void flights_map_hold(void)
{
  if (held) heap_caps_free(held);                            /* an earlier try's          */
  held = nullptr;
  held_len = 0;
  File f = LittleFS.open(FL_MAP_FILE, "r");
  if (!f) return;
  const size_t n = f.size();
  if (n > sizeof(map_sig_t) && n <= sizeof(map_sig_t) + FL_PNG_MAX &&
      (held = (uint8_t *)heap_caps_malloc(n, MALLOC_CAP_SPIRAM)) != nullptr) {
    if (f.read(held, n) == n) held_len = n;
    else { heap_caps_free(held); held = nullptr; }
  }
  f.close();
  Log.printf("[flights] map %s for the new filesystem, %u B\n", held ? "held" : "NOT held", (unsigned)n);
}

void flights_map_put_back(void)
{
  if (!held) return;
  File f = LittleFS.open(FL_MAP_FILE, "w");
  bool ok = false;
  if (f) {
    ok = f.write(held, held_len) == held_len;
    f.close();
    if (!ok) LittleFS.remove(FL_MAP_FILE);
  }
  Log.printf("[flights] map written back, %u B%s\n", (unsigned)held_len, ok ? "" : " - FAILED");
  heap_caps_free(held);
  held = nullptr;
  held_len = 0;
}

void flights_poll(void)
{
  aero_roll();                                 /* for the status page; once a day at most */
  if (!fm || !page_on(PAGE_FLIGHTS) || ota_active) return;

  /*  The map does not wait for the page: after a new place or scale it is fetched here, once,
   *  so that it is there when the page is opened. */
  map_from_file();
  if (!flights_active()) {
    if (map_due()) fetch_map();
    return;
  }

  char cs[9];
  /*  The window first, somebody is looking at it; then a map that has not been tried yet,
   *  then the aircraft. After a failure the map gets the turn after each fetch of the
   *  aircraft: while the radar waits for a slow DWD server, net_task comes here once in 15
   *  to 30 s, the aircraft are due every time, and the map would never come. */
  static bool map_next = false;
  if (have && route_wanted(cs))                fetch_route(cs);
  else if ((!map_failed || map_next) && map_due()) { map_next = false; fetch_map(); }
  else if (due(fl_tried, fl_wait))             { fetch_flights(); map_next = true; }
  else if (map_due())                          fetch_map();
}

#endif /* FLIGHTS_HOST_TEST */

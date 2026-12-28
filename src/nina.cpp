/*======================================================================================
 *  nina — see include/nina.h
 *====================================================================================*/
#include "nina.h"
#include "flights.h"                                         /* fl_latin1()               */

#include "iso_time.h"
#include "psram_json.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifndef NINA_HOST_TEST
#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include "logring.h"
#include "net_get.h"
#include "settings.h"
#include "tasks.h"
#include "tls.h"
#else
#include <Arduino.h>                                         /* the stand-in: strlcpy()  */
#include "settings.h"
#endif

/*--------------------------------------------------------------------------------------
 *  Text
 *------------------------------------------------------------------------------------*/

namespace {
/*  Collects the cleaned text: white space is held back until something follows it. */
struct Out {
  char  *p;
  size_t n;
  bool   para;
  size_t o = 0;
  bool   space = false, full = false;
  int    nl = 0;

  Out(char *buf, size_t size, bool paragraphs) : p(buf), n(size), para(paragraphs) {}
  void raw(const char *s, size_t l)
  {
    if (full || o + l + 4 > n) { full = true; return; }      /* room for "..." and the 0  */
    memcpy(p + o, s, l);
    o += l;
  }
  void put(const char *s)
  {
    if (o && nl)         raw("\n\n", nl > 1 ? 2 : 1);
    else if (o && space) raw(" ", 1);
    nl = 0;
    space = false;
    raw(s, strlen(s));
  }
  void ws(bool line) { if (line && para) nl++; else space = true; }
};
}

/*  One character of the text, as the display can draw it. */
static void clean_char(Out &o, uint32_t c)
{
  char s[8] = { 0 };

  if (c == '\n' || c == 0x2028 || c == 0x2029)              { o.ws(true); return; }
  if (c == ' ' || c == '\t' || c == 0xA0 || (c >= 0x2000 && c <= 0x200A) ||
      c == 0x202F || c == 0x205F || c == 0x3000)            { o.ws(false); return; }
  if (c < 0x20 || (c >= 0x7F && c < 0xA0) || c == 0xAD || (c >= 0x200B && c <= 0x200F) ||
      (c >= 0x202A && c <= 0x202E) || c == 0x2060 || c == 0xFEFF || (c >= 0xFE00 && c <= 0xFE0F) ||
      (c >= 0x2600 && c <= 0x27BF) || c >= 0x10000)         return;      /* invisible, pictures */
  if (c >= 0x300 && c <= 0x36F) {
    /*  An umlaut in two characters, as text from a Mac has it. The other marks go. */
    static const char from[] = "aouAOU";
    static const char *const to[] = { "ä", "ö", "ü", "Ä", "Ö", "Ü" };
    const char *f = (c == 0x308 && o.o && !o.nl && !o.space) ? strchr(from, o.p[o.o - 1]) : nullptr;
    if (f && *f) { o.o--; o.raw(to[f - from], 2); }
    return;
  }
  if (c < 0x80)                                             s[0] = (char)c;
  else if ((c >= 0x2010 && c <= 0x2015) || c == 0x2212)     s[0] = '-';
  else if ((c >= 0x2018 && c <= 0x201B) || c == 0x2032)     s[0] = '\'';
  else if ((c >= 0x201C && c <= 0x201F) || c == 0x2033)     s[0] = '"';
  else if (c == 0x2026)                                     strcpy(s, "...");
  else if (c == 0x2022 || c == 0x2023 || c == 0x2219 || c == 0x25A0 || c == 0x25AA || c == 0x25BA ||
           c == 0x25CB || c == 0x25CF || c == 0x25E6 || c == 0xF0B7 || (c == 0xB7 && (!o.o || o.nl))) {
    o.put("-");                                              /* a bullet                  */
    o.ws(false);
    return;
  }
  else if (c == 0x2192)                                     strcpy(s, "->");
  else if (c == 0x2264 || c == 0x2265)                      { s[0] = c == 0x2264 ? '<' : '>'; s[1] = '='; }
  else if (c >= 0x2080 && c <= 0x2089)                      s[0] = (char)('0' + (c - 0x2080));
  else if (c == 0x20AC)                                     strcpy(s, "€");
  else {
    char u[5] = { 0 };
    if (c < 0x800) { u[0] = (char)(0xC0 | (c >> 6)); u[1] = (char)(0x80 | (c & 0x3F)); }
    else { u[0] = (char)(0xE0 | (c >> 12)); u[1] = (char)(0x80 | ((c >> 6) & 0x3F)); u[2] = (char)(0x80 | (c & 0x3F)); }
    fl_latin1(u, s, sizeof(s));
  }
  o.put(s);
}

/*  "&quot;" at `p`: its character, and behind it; 0 if it is just an ampersand. */
static uint32_t char_ref(const char *p, const char **end)
{
  static const struct { const char *name; uint16_t c; } REF[] = {
    { "quot", '"' }, { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "apos", '\'' }, { "nbsp", 0xA0 },
    { "auml", 0xE4 }, { "ouml", 0xF6 }, { "uuml", 0xFC }, { "Auml", 0xC4 }, { "Ouml", 0xD6 }, { "Uuml", 0xDC },
    { "szlig", 0xDF }, { "deg", 0xB0 }, { "sect", 0xA7 }, { "middot", 0xB7 }, { "eacute", 0xE9 },
    { "ndash", 0x2013 }, { "mdash", 0x2014 }, { "bdquo", 0x201E }, { "ldquo", 0x201C }, { "rdquo", 0x201D },
    { "sbquo", 0x201A }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "hellip", 0x2026 }, { "bull", 0x2022 },
    { "euro", 0x20AC },
  };
  const char *e = p + 1;
  while (*e && *e != ';' && e - p < 10) e++;
  if (*e != ';') return 0;
  const size_t l = (size_t)(e - p - 1);
  *end = e + 1;
  if (p[1] == '#') {
    const bool hex = p[2] == 'x' || p[2] == 'X';
    char *stop;
    const unsigned long v = strtoul(p + (hex ? 3 : 2), &stop, hex ? 16 : 10);
    return stop == e && v > 0 && v < 0x110000 ? (uint32_t)v : 0;
  }
  for (const auto &r : REF) if (strlen(r.name) == l && !strncmp(p + 1, r.name, l)) return r.c;
  return 0;
}

void nina_clean(const char *in, char *out, size_t n, bool para)
{
  Out o{ out, n, para };
  if (!n) return;
  const uint8_t *p = (const uint8_t *)(in ? in : "");
  while (*p && !o.full) {
    if (*p == '<' && (isalpha(p[1]) || p[1] == '/' || p[1] == '!')) {
      const uint8_t *e = p + 1;
      while (*e && *e != '>' && e - p < 400) e++;
      if (*e == '>') {                                       /* a tag                     */
        const uint8_t *t = p + (p[1] == '/' ? 2 : 1);
        char name[6] = { 0 };
        for (int i = 0; i < 5 && isalnum(t[i]); i++) name[i] = (char)tolower(t[i]);
        if (!strcmp(name, "li") && p[1] != '/') { o.ws(true); o.put("-"); o.ws(false); }
        else if (!strcmp(name, "br") || !strcmp(name, "p") || !strcmp(name, "div") || !strcmp(name, "ul") ||
                 !strcmp(name, "ol") || !strcmp(name, "tr") || (name[0] == 'h' && isdigit((unsigned char)name[1])))
          o.ws(true);
        p = e + 1;
        continue;
      }
    }
    if (*p == '&') {
      const char *end;
      const uint32_t c = char_ref((const char *)p, &end);
      if (c) { clean_char(o, c); p = (const uint8_t *)end; continue; }
    }
    if (*p < 0x80) { clean_char(o, *p++); continue; }
    int more = (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 : (*p & 0xF8) == 0xF0 ? 3 : -1;
    if (more < 0) { p++; continue; }
    uint32_t c = *p++ & (0x3F >> more);
    for (; more > 0 && (*p & 0xC0) == 0x80; more--) c = (c << 6) | (*p++ & 0x3F);
    if (more == 0) clean_char(o, c);
  }
  if (o.full) {                                              /* cut at the last word      */
    size_t k = o.o;
    while (k > 0 && k + 60 > o.o && out[k - 1] != ' ' && out[k - 1] != '\n') k--;
    if (k > 0 && k + 60 > o.o) o.o = k;
    while (o.o && (out[o.o - 1] == ' ' || out[o.o - 1] == '\n')) o.o--;
    if (n >= 4) { memcpy(out + o.o, "...", 3); o.o += 3; }
  }
  out[o.o] = '\0';
}

/*--------------------------------------------------------------------------------------
 *  The replies
 *------------------------------------------------------------------------------------*/

static uint8_t severity_of(const char *s)
{
  static const char *const name[] = { "", "minor", "moderate", "severe", "extreme" };
  for (uint8_t i = NINA_MINOR; i <= NINA_EXTREME; i++) if (!strcasecmp(s, name[i])) return i;
  return NINA_UNKNOWN;
}

static uint32_t key_of(const char *id, const char *sent)
{
  uint32_t h = 2166136261u;                                  /* FNV-1a                    */
  for (const char *p = id; *p; p++)   h = (h ^ (uint8_t)*p) * 16777619u;
  h = (h ^ '|') * 16777619u;
  for (const char *p = sent; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
  return h ? h : 1;
}

int nina_list_add(nina_item_t *list, int n, const nina_item_t &in)
{
  for (int i = 0; i < n; i++) {
    if (strcmp(list[i].id, in.id)) continue;
    if (list[i].sent >= in.sent) return n;                   /* in two counties' lists    */
    memmove(list + i, list + i + 1, (size_t)(n - i - 1) * sizeof(*list));
    n--;
    break;
  }
  int k = 0;
  while (k < n && (list[k].sev > in.sev || (list[k].sev == in.sev && list[k].sent >= in.sent))) k++;
  if (k == NINA_LIST_MAX) return n;
  if (n == NINA_LIST_MAX) n--;
  memmove(list + k + 1, list + k, (size_t)(n - k) * sizeof(*list));
  list[k] = in;
  return n + 1;
}

int nina_list_parse(const char *json, size_t len, bool en, uint32_t now, nina_item_t out[NINA_LIST_MAX])
{
  PSRAM_DOC(filter);
  JsonObject f = filter.add<JsonObject>();
  for (const char *k : { "id", "sent", "startDate", "expiresDate", "expires" }) f[k] = true;
  f["i18nTitle"]["de"] = true;
  f["i18nTitle"]["en"] = true;
  f["payload"]["type"] = true;
  for (const char *k : { "headline", "provider", "severity", "msgType", "valid" }) f["payload"]["data"][k] = true;

  PSRAM_DOC(d);
  if (deserializeJson(d, json, len, DeserializationOption::Filter(filter)) != DeserializationError::Ok ||
      !d.is<JsonArray>()) return -1;

  int n = 0;
  for (JsonObject e : d.as<JsonArray>()) {
    JsonObject  data = e["payload"]["data"];
    const char *id   = e["id"] | "", *src = data["provider"] | "";
    const char *type = data["msgType"] | (e["payload"]["type"] | "");
    if (!id[0] || strlen(id) >= sizeof(out->id)) continue;
    if (!strcasecmp(type, "Cancel") || !(data["valid"] | true)) continue;
    if (!strcasecmp(src, "DWD") || !strncasecmp(id, "dwd", 3)) continue;
    const char *sent = e["sent"] | (e["startDate"] | "");
    const uint32_t expires = iso_time(e["expiresDate"] | (e["expires"] | ""));
    if (expires && now >= expires) continue;

    nina_item_t it;
    memset(&it, 0, sizeof(it));
    strlcpy(it.id, id, sizeof(it.id));
    strlcpy(it.source, src, sizeof(it.source));
    it.key     = key_of(id, sent);
    it.sev     = severity_of(data["severity"] | "");
    it.sent    = iso_time(sent);
    it.expires = expires;
    nina_clean(e["i18nTitle"][en ? "en" : "de"] | "", it.title, sizeof(it.title), false);
    if (!it.title[0]) nina_clean(data["headline"] | "", it.title, sizeof(it.title), false);
    n = nina_list_add(out, n, it);
  }
  return n;
}

/*  How well a text in `have` serves somebody who wants `want`, "de" or "en". "de-LS" is the
 *  version in simple language, a few words without the details. */
static int language_fit(const char *have, const char *want)
{
  if (!have[0])                            return 2;
  if (!strcasecmp(have, want))             return 5;
  if (strstr(have, "-LS") || strstr(have, "-ls")) return 0;
  if (!strncasecmp(have, want, 2))         return 4;
  if (!strncasecmp(have, "de", 2))         return 3;
  return 1;
}

int nina_detail_parse(const char *json, size_t len, bool en, nina_warn_t *w)
{
  PSRAM_DOC(filter);
  for (const char *k : { "status", "msgType", "sender" }) filter[k] = true;
  JsonObject f = filter["info"].add<JsonObject>();
  for (const char *k : { "language", "headline", "description", "instruction", "severity", "expires",
                         "responseType", "senderName" }) f[k] = true;
  f["area"][0]["areaDesc"] = true;
  f["parameter"][0]["valueName"] = true;
  f["parameter"][0]["value"] = true;

  PSRAM_DOC(d);
  if (deserializeJson(d, json, len, DeserializationOption::Filter(filter)) != DeserializationError::Ok) return -1;
  JsonObject best;
  int        fit = -1;
  for (JsonObject i : d["info"].as<JsonArray>()) {
    const int q = language_fit(i["language"] | "", en ? "en" : "de");
    if (q > fit) { fit = q; best = i; }
  }
  if (fit < 0) return -1;

  const char *status = d["status"] | "";
  for (const char *k : { "Test", "Draft", "System" }) if (!strcasecmp(status, k)) return 0;
  if (!strcasecmp(d["msgType"] | "", "Cancel")) return 0;
  for (JsonVariant r : best["responseType"].as<JsonArray>()) if (!strcasecmp(r | "", "AllClear")) return 0;

  const char *from = best["senderName"] | (d["sender"] | ""), *advice = best["instruction"] | "";
  for (JsonObject p : best["parameter"].as<JsonArray>()) {
    const char *name = p["valueName"] | "", *v = p["value"] | "";
    if (!strcmp(name, "sender_langname") && *v)                 from   = v;
    if (!strcmp(name, "instructionText") && *v && !advice[0])   advice = v;
  }
  char t[sizeof(w->it.title)];
  nina_clean(best["headline"] | "", t, sizeof(t), false);
  if (t[0]) memcpy(w->it.title, t, sizeof(t));
  nina_clean(from, w->sender, sizeof(w->sender), false);
  nina_clean(best["description"] | "", w->text, sizeof(w->text), true);
  nina_clean(advice, w->advice, sizeof(w->advice), true);
  w->area[0] = '\0';
  for (JsonObject a : best["area"].as<JsonArray>()) {
    const size_t l = strlen(w->area);
    char desc[sizeof(w->area)];
    nina_clean(a["areaDesc"] | "", desc, sizeof(desc), false);
    if (!desc[0] || strstr(w->area, desc) || l + 4 >= sizeof(w->area)) continue;
    snprintf(w->area + l, sizeof(w->area) - l, "%s%s", l ? ", " : "", desc);
    size_t k = strlen(w->area);                              /* not in mid-character      */
    if (k == sizeof(w->area) - 1) {
      while (k && ((uint8_t)w->area[k - 1] & 0xC0) == 0x80) k--;
      if (k && (uint8_t)w->area[k - 1] >= 0xC0) k--;
      w->area[k] = '\0';
    }
  }
  const uint8_t sev = severity_of(best["severity"] | "");
  if (sev) w->it.sev = sev;
  const uint32_t exp = iso_time(best["expires"] | "");
  if (exp) w->it.expires = exp;
  w->detail = true;
  return 1;
}

int nina_counties_parse(const char *json, size_t len, nina_county_t out[NINA_COUNTIES])
{
  PSRAM_DOC(filter);
  filter["features"][0]["properties"]["ars"] = true;
  filter["features"][0]["properties"]["gen"] = true;
  PSRAM_DOC(d);
  if (deserializeJson(d, json, len, DeserializationOption::Filter(filter)) != DeserializationError::Ok ||
      !d["features"].is<JsonArray>()) return -1;
  int n = 0;
  for (JsonObject f : d["features"].as<JsonArray>()) {
    const char *ars = f["properties"]["ars"] | "";
    if (n == NINA_COUNTIES || strspn(ars, "0123456789") < 5) continue;
    nina_county_t c;
    memset(&c, 0, sizeof(c));
    memcpy(c.ars, ars, 5);
    nina_clean(f["properties"]["gen"] | "", c.name, sizeof(c.name), false);
    bool dup = false;                                        /* land and water of a county */
    for (int i = 0; i < n; i++) if (!strcmp(out[i].ars, c.ars)) dup = true;
    if (!dup) out[n++] = c;
  }
  return n;
}

/*--------------------------------------------------------------------------------------
 *  The area
 *------------------------------------------------------------------------------------*/

void nina_area_begin(nina_area_t *a, double lat, double lon)
{
  memset(a, 0, sizeof(*a));
  a->lat0 = lat;
  a->lon0 = lon;
  a->ky   = 111.2f;
  a->kx   = 111.32f * cosf((float)(lat * M_PI / 180.0));
  a->best = INFINITY;
}

static void area_segment(nina_area_t *a, float x1, float y1, float x2, float y2)
{
  const float dx = x2 - x1, dy = y2 - y1, l2 = dx * dx + dy * dy;
  float t = l2 > 0 ? -(x1 * dx + y1 * dy) / l2 : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  const float x = x1 + t * dx, y = y1 + t * dy, q = x * x + y * y;
  if (q < a->best) a->best = q;
  /*  Does a ray from here to the east cross it? */
  if ((y1 > 0) != (y2 > 0) && x1 - y1 * dx / dy > 0) a->odd = !a->odd;
}

static void area_point(nina_area_t *a)
{
  const float x = a->xy[0], y = a->xy[1];
  a->points++;
  if (a->ring) area_segment(a, a->xp, a->yp, x, y);
  else {
    a->x0 = x; a->y0 = y;
    if (x * x + y * y < a->best) a->best = x * x + y * y;
  }
  a->ring = a->pos > 1;                                      /* a lone point has no ring  */
  a->xp = x; a->yp = y;
}

static void area_number(nina_area_t *a)
{
  if (!a->ntok) return;
  a->tok[a->ntok] = '\0';
  a->ntok = 0;
  if (!a->pos) a->pos = a->depth;
  if (a->depth != a->pos) { a->bad = true; return; }
  const double v = strtod(a->tok, nullptr);
  if (a->idx == 0) a->xy[0] = (float)(v - a->lon0) * a->kx;
  if (a->idx == 1) a->xy[1] = (float)(v - a->lat0) * a->ky;
  if (a->idx < 3) a->idx++;
}

/*  A closing bracket: of a position, of a ring (or line), of a polygon, of a set. */
static void area_close(nina_area_t *a)
{
  if (a->pos && a->depth == a->pos) {
    if (a->idx < 2) a->bad = true;
    else            area_point(a);
  }
  else if (a->pos && a->depth == a->pos - 1) {
    if (a->pos >= 3 && a->ring) area_segment(a, a->xp, a->yp, a->x0, a->y0);
    a->ring = false;
  }
  else if (a->pos >= 3 && a->depth == a->pos - 2) {          /* holes cancel out          */
    if (a->odd) a->inside = true;
    a->odd = false;
  }
  if (--a->depth <= 0) { a->on = false; a->depth = 0; }
}

void nina_area_feed(nina_area_t *a, const char *p, size_t n)
{
  for (; n; n--, p++) {
    const char c = *p;
    if (a->str) {
      if (a->esc)         a->esc = false;
      else if (c == '\\') a->esc = true;
      else if (c == '"')  { a->str = false; a->tok[a->ntok] = '\0'; a->key = !strcmp(a->tok, "coordinates"); a->ntok = 0; }
      else if (a->ntok < sizeof(a->tok) - 1) a->tok[a->ntok++] = c;
      continue;
    }
    switch (c) {
      case '"': a->str = true; a->ntok = 0; break;
      case '{': a->braces++; a->seen = true; a->key = false; break;
      case '}': a->braces--; a->on = false; break;
      case ':':
        if (a->key) { a->on = true; a->depth = a->pos = a->idx = 0; a->ring = a->odd = false; }
        a->key = false;
        break;
      case '[':
        if (a->on) { if (a->depth < 8) a->depth++; else a->bad = true; a->idx = 0; a->ntok = 0; }
        break;
      case ']':
        if (a->on) { area_number(a); area_close(a); a->idx = 0; }
        break;
      case ',':
        if (a->on) { area_number(a); if (!a->depth) a->on = false; }
        break;
      default:
        if (a->on && (isdigit((unsigned char)c) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') &&
            a->ntok < sizeof(a->tok) - 1) a->tok[a->ntok++] = c;
        break;
    }
  }
}

bool nina_area_end(const nina_area_t *a, float *dist_km)
{
  if (a->bad || !a->seen || a->braces != 0 || a->str || !a->points) return false;
  *dist_km = a->inside ? 0.0f : sqrtf(a->best);
  return true;
}

const char *nina_severity(uint8_t sev)
{
  switch (sev) {
    case NINA_EXTREME:  return L("Extreme Gefahr",     "Extreme danger");
    case NINA_SEVERE:   return L("Erhebliche Gefahr",  "Severe danger");
    case NINA_MODERATE: return L("Gefahr",             "Danger");
    default:            return L("Gefahreninformation", "Hazard information");
  }
}

/*======================================================================================
 *  Fetching - net_task
 *====================================================================================*/
#ifndef NINA_HOST_TEST

#define NINA_RETRY_MS     (45UL * 1000UL)         /* after a failure, and for what is missing */
#define NINA_TRIES        4                       /* then at the usual pace               */
#define COUNTY_RETRY_MS   (5UL * 60UL * 1000UL)
#define COUNTY_AGAIN_MS   (24UL * 60UL * 60UL * 1000UL)      /* not in Germany            */

#define API_URL      "https://warnung.bund.de/api31"
#define COUNTY_URL   "https://sgx.geodatenzentrum.de/wfs_vg250?service=WFS&version=2.0.0&request=GetFeature" \
                     "&typeNames=vg250:vg250_krs&propertyName=ars,gen&outputFormat=application/json&srsName=EPSG:4326" \
                     "&CQL_FILTER=DWITHIN(geom,SRID=4326;POINT(%.2f%%20%.2f),6000,meters)"

#define LIST_BUF_MAX    (96 * 1024)
#define DETAIL_BUF_MAX  (128 * 1024)
#define COUNTY_BUF_MAX  (8 * 1024)

#define NINA_NVS_NS  "nina"
#define ACK_MAX      16
#define FAR_MAX      24

typedef struct {
  nina_warn_t live[NINA_MAX];                     /* guarded by nina_mux                  */
  nina_warn_t work;                               /* net_task: the one being put together */
  nina_item_t list[NINA_LIST_MAX];                /* net_task: from all counties          */
  nina_item_t part[NINA_LIST_MAX];                /* ... and from one                     */
} nina_mem_t;

static SemaphoreHandle_t nina_mux = nullptr;
static nina_mem_t       *nm       = nullptr;
static int               live_n   = 0;            /* guarded                              */
static uint32_t          ack[ACK_MAX];            /* guarded; closed on the display, newest first */
static volatile bool     ack_dirty = false;       /* to be written by net_task            */
static uint32_t          checked  = 0;            /* guarded                              */
static char              nina_msg[80] = "";       /* guarded                              */

volatile uint32_t        nina_gen = 0;

/*  net_task's own */
static nina_county_t     county[NINA_COUNTIES];
static int               county_n  = -1;          /* -1: to be looked up                  */
static int32_t           pos_lat = 0, pos_lon = 0;   /* for where, 0.01 degrees            */
static uint32_t          far_key[FAR_MAX];        /* on a list, but not for here          */
static int               far_i = 0;
static uint32_t          tried = 0, wait_ms = 0;
static int               fails = 0;
static uint8_t           lang_was = 0xFF;

static void lock(void)   { xSemaphoreTake(nina_mux, portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(nina_mux); }

static void changed(void)
{
  nina_gen = nina_gen + 1;
  page_stale[PAGE_WEATHER] = true;
}

static bool acked(uint32_t key)                   /* locked */
{
  for (uint32_t k : ack) if (k == key) return true;
  return false;
}

void nina_begin(void)
{
  nina_mux = xSemaphoreCreateMutex();
  nm = (nina_mem_t *)heap_caps_calloc(1, sizeof(nina_mem_t), MALLOC_CAP_SPIRAM);
  if (!nina_mux || !nm) {
    Log.println("nina: no PSRAM for the buffers, no warnings");
    nm = nullptr;
    return;
  }
  Preferences p;
  if (!p.begin(NINA_NVS_NS, true)) return;        /* nothing stored yet */
  if (p.getBytesLength("ack") == sizeof(ack)) p.getBytes("ack", ack, sizeof(ack));
  int32_t pos[2];
  if (p.getBytesLength("pos") == sizeof(pos) && p.getBytesLength("krs") == sizeof(county) &&
      p.getBytes("pos", pos, sizeof(pos)) && p.getBytes("krs", county, sizeof(county))) {
    pos_lat = pos[0];
    pos_lon = pos[1];
    for (county_n = 0; county_n < NINA_COUNTIES && county[county_n].ars[0]; county_n++) {
      county[county_n].ars[5] = '\0';
      county[county_n].name[sizeof(county[0].name) - 1] = '\0';
    }
    if (!county_n) county_n = -1;
  }
  p.end();
}

/*  A warning's area can be large; it goes straight through the scanner. */
class AreaSink : public BufSink {
public:
  explicit AreaSink(nina_area_t *a) : BufSink(nullptr, 0), _area(a) {}
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *d, size_t n) override { nina_area_feed(_area, (const char *)d, n); return n; }
private:
  nina_area_t *_area;
};

/*  One connection for everything a round asks of the same server. */
struct NinaHttp {
  TlsProbe         probe;                         /* first: see tls.h                     */
  TlsClient        tls;
  HTTPClient       h;
  char             err[64] = "";

  explicit NinaHttp(const char *name) : probe(name)
  {
    tls_trust(tls);
    h.setConnectTimeout(8000);
    h.setTimeout(10000);
    h.setReuse(true);
  }
  ~NinaHttp() { h.setReuse(false); h.end(); tls.stop(); }

  /*  The HTTP code; 0 if the reply did not arrive whole. */
  int get(const char *url, BufSink &sink)
  {
    err[0] = '\0';
    if (!h.begin(tls, url)) { strlcpy(err, "begin() failed", sizeof(err)); return 0; }
    const int code = h.GET();
    probe.result(code, &tls);
    if (code != HTTP_CODE_OK) {
      snprintf(err, sizeof(err), "HTTP %d", code);
      h.end();
      return code;
    }
    const int got = h.writeToStream(&sink);
    h.end();
    if (sink.overflowed()) { strlcpy(err, sink.starved() ? "no PSRAM for the reply" : "reply too large", sizeof(err)); return 0; }
    if (got < 0)   { snprintf(err, sizeof(err), "read error %d", got); return 0; }
    return code;
  }
};

static void set_msg(const char *m)
{
  lock();
  strlcpy(nina_msg, m, sizeof(nina_msg));
  unlock();
}

/*  Which counties lie here or close by. */
static bool fetch_counties(void)
{
  char url[400], err[80] = "";
  snprintf(url, sizeof(url), COUNTY_URL, pos_lon / 100.0, pos_lat / 100.0);
  char *buf = (char *)heap_caps_malloc(COUNTY_BUF_MAX, MALLOC_CAP_SPIRAM);
  if (!buf) return false;
  int n = -1;
  {
    NinaHttp http("krs");
    BufSink  sink(buf, COUNTY_BUF_MAX);
    memset(county, 0, sizeof(county));
    if (http.get(url, sink) == HTTP_CODE_OK) {
      n = nina_counties_parse(buf, sink.length(), county);
      if (n < 0) strlcpy(err, "unexpected reply", sizeof(err));
    }
    else strlcpy(err, http.err, sizeof(err));
  }
  heap_caps_free(buf);
  county_n = n;
  if (n < 0) {
    char m[80];
    snprintf(m, sizeof(m), L("Landkreis nicht ermittelt: %s", "county not found out: %s"), err);
    set_msg(m);
    Log.printf("[nina] county: %s\n", err);
    return false;
  }
  if (n == 0) {
    set_msg(L("Standort außerhalb Deutschlands", "position outside Germany"));
    Log.println("[nina] no county here: no warnings");
    return false;
  }
  Preferences p;
  if (p.begin(NINA_NVS_NS, false)) {
    const int32_t pos[2] = { pos_lat, pos_lon };
    p.putBytes("pos", pos, sizeof(pos));
    p.putBytes("krs", county, sizeof(county));
    p.end();
  }
  Log.printf("[nina] %d count%s:", n, n == 1 ? "y" : "ies");
  for (int i = 0; i < n; i++) Log.printf(" %s %s", county[i].ars, county[i].name);
  Log.println();
  return true;
}

/*  Takes out of `live` what `keep` does not hold on to; how many. */
template <class F> static int drop_unless(F keep)
{
  int gone = 0;
  lock();
  for (int i = 0; i < live_n; ) {
    if (keep(nm->live[i].it)) { i++; continue; }
    Log.printf("[nina] gone: %s\n", nm->live[i].it.id);
    memmove(&nm->live[i], &nm->live[i + 1], (size_t)(live_n - i - 1) * sizeof(nina_warn_t));
    live_n--;
    gone++;
  }
  unlock();
  if (gone) changed();
  return gone;
}

/*  Puts nm->work into `live`, in the place of its older self or in order of severity. */
static void publish(void)
{
  const nina_warn_t &w = nm->work;
  lock();
  for (int i = 0; i < live_n; i++) {
    if (nm->live[i].it.key != w.it.key) continue;
    nm->work.told = nm->live[i].told;
    memmove(&nm->live[i], &nm->live[i + 1], (size_t)(live_n - i - 1) * sizeof(nina_warn_t));
    live_n--;
    break;
  }
  int k = 0;
  while (k < live_n && (nm->live[k].it.sev > w.it.sev ||
                        (nm->live[k].it.sev == w.it.sev && nm->live[k].it.sent >= w.it.sent))) k++;
  if (k < NINA_MAX) {
    if (live_n == NINA_MAX) live_n--;
    memmove(&nm->live[k + 1], &nm->live[k], (size_t)(live_n - k) * sizeof(nina_warn_t));
    nm->live[k] = w;
    live_n++;
  }
  unlock();
  changed();
}

/*  One entry of the lists: is it for here, and what does it say? False: to be asked again. */
static bool look_into(NinaHttp &http, const nina_item_t &it)
{
  for (uint32_t k : far_key) if (k == it.key) return true;

  nina_warn_t &w = nm->work;
  bool known = false;
  lock();
  for (int i = 0; i < live_n; i++) if (nm->live[i].it.key == it.key) { w = nm->live[i]; known = true; }
  unlock();
  if (known && w.detail) return true;

  char url[160];
  if (!known) {
    memset(&w, 0, sizeof(w));
    w.it      = it;
    w.dist_km = NAN;
    nina_area_t a;
    nina_area_begin(&a, latitude, longitude);
    AreaSink sink(&a);
    snprintf(url, sizeof(url), API_URL "/warnings/%s.geojson", it.id);
    const int code = http.get(url, sink);
    if (code == HTTP_CODE_OK && nina_area_end(&a, &w.dist_km) && w.dist_km > NINA_NEAR_KM) {
      far_key[far_i] = it.key;
      far_i = (far_i + 1) % FAR_MAX;
      Log.printf("[nina] not for here, %.1f km away: %s\n", (double)w.dist_km, it.id);
      return true;
    }
    /*  Without a usable area it is shown: the county is right, and a warning too many is
     *  better than one too few. Only a failed request is repeated first. */
    if (code != HTTP_CODE_OK && code != HTTP_CODE_NOT_FOUND && fails + 1 < NINA_TRIES) return false;
  }

  int ok = -1;
  {
    GrowSink sink(DETAIL_BUF_MAX);
    snprintf(url, sizeof(url), API_URL "/warnings/%s.json", it.id);
    if (http.get(url, sink) == HTTP_CODE_OK)
      ok = nina_detail_parse(sink.text(), sink.length(), cfg.lang == LANG_EN, &w);
  }
  if (ok == 0) {                                             /* an all-clear after all    */
    far_key[far_i] = it.key;
    far_i = (far_i + 1) % FAR_MAX;
    drop_unless([&](const nina_item_t &o) { return o.key != it.key; });
    return true;
  }
  /*  With the headline from the list alone if need be; the rest follows. */
  publish();
  if (!known || ok > 0)
    Log.printf("[nina] %s: %s, %.1f km, \"%.80s\"%s\n", known ? "text" : "new", nina_severity(w.it.sev),
               (double)w.dist_km, w.it.title, ok > 0 ? "" : " (no text yet)");
  return ok > 0;
}

static void store_acks(void)
{
  uint32_t a[ACK_MAX];
  lock();
  memcpy(a, ack, sizeof(a));
  ack_dirty = false;
  unlock();
  Preferences p;
  if (!p.begin(NINA_NVS_NS, false)) return;
  p.putBytes("ack", a, sizeof(a));
  p.end();
}

bool nina_due(void)
{
  return nm && cfg.nina_on && (latitude != 0.0 || longitude != 0.0) && (!wait_ms || millis() - tried >= wait_ms);
}

void nina_poll(void)
{
  static uint32_t rounds = 0, exp_ms = 0;
  if (!nm) return;
  if (ack_dirty) store_acks();

  if (!cfg.nina_on) {
    if (live_n) drop_unless([](const nina_item_t &) { return false; });
    if (checked || nina_msg[0]) { lock(); checked = 0; nina_msg[0] = '\0'; unlock(); }
    data_at[DATA_WARN] = 0;
    wait_ms = 0;                                             /* at once when switched on  */
    fails   = 0;
    return;
  }

  const uint32_t now = (uint32_t)time(nullptr);
  if (live_n && millis() - exp_ms >= 10000) {
    exp_ms = millis();
    drop_unless([&](const nina_item_t &it) { return !it.expires || now < it.expires; });
  }

  /*  Another language: the same warnings, their texts again. */
  if (lang_was != cfg.lang) {
    if (lang_was != 0xFF) {
      lock();
      for (int i = 0; i < live_n; i++) nm->live[i].detail = false;
      unlock();
      wait_ms = 0;
    }
    lang_was = cfg.lang;
  }

  /*  Another place: everything again. */
  const int32_t la = (int32_t)lround(latitude * 100.0), lo = (int32_t)lround(longitude * 100.0);
  if (!la && !lo) return;                                    /* no position yet           */
  if (la != pos_lat || lo != pos_lon) {
    pos_lat  = la;
    pos_lon  = lo;
    county_n = -1;
    wait_ms  = 0;
    memset(far_key, 0, sizeof(far_key));
    drop_unless([](const nina_item_t &) { return false; });
  }

  if ((wait_ms && millis() - tried < wait_ms) || WiFi.status() != WL_CONNECTED) return;
  if (county_n <= 0 && !fetch_counties()) {
    tried   = millis();
    wait_ms = county_n == 0 ? COUNTY_AGAIN_MS : COUNTY_RETRY_MS;
    return;
  }

  const uint32_t t0 = millis();
  int  n = 0, lists = 0;
  bool all = true;
  char err[64] = "";
  {
    NinaHttp http("nina");
    for (int c = 0; c < county_n; c++) {
      char     url[96];
      GrowSink sink(LIST_BUF_MAX);                           /* mostly 2 bytes: "[]"      */
      wdt_feed();                                            /* six slow lists add up     */
      snprintf(url, sizeof(url), API_URL "/dashboard/%s0000000.json", county[c].ars);
      const int k = http.get(url, sink) == HTTP_CODE_OK
                  ? nina_list_parse(sink.text(), sink.length(), cfg.lang == LANG_EN, now, nm->part) : -1;
      if (k < 0) {
        strlcpy(err, http.err[0] ? http.err : "unexpected reply", sizeof(err));
        if (http.err[0] && !lists) break;                    /* no connection: not five times */
        continue;
      }
      lists++;
      for (int i = 0; i < k; i++) n = nina_list_add(nm->list, n, nm->part[i]);
    }
    wdt_feed();

    /*  Off the list is over - but only if every list has been read. */
    if (lists == county_n)
      drop_unless([&](const nina_item_t &it) {
        for (int i = 0; i < n; i++) if (nm->list[i].key == it.key) return true;
        return false;
      });
    for (int i = 0; i < n; i++) {
      if (!look_into(http, nm->list[i])) { all = false; if (http.err[0]) strlcpy(err, http.err, sizeof(err)); }
      wdt_feed();
    }
  }

  const bool ok = lists == county_n && all;
  lock();
  if (lists == county_n) checked = (uint32_t)time(nullptr);
  strlcpy(nina_msg, ok ? "" : err, sizeof(nina_msg));
  unlock();
  if (lists == county_n) data_fetched(DATA_WARN);
  fails   = ok ? 0 : fails + 1;
  tried   = millis();
  wait_ms = ok || fails >= NINA_TRIES ? NINA_PERIOD_MS : NINA_RETRY_MS;
  if (!ok)                                       Log.printf("[nina] %s\n", err);
  else if (rounds++ < 3 || rounds % 20 == 0)                 /* once an hour after that   */
    Log.printf("[nina] %d on the list%s of %d count%s, %d for here, %lu ms\n", n, county_n == 1 ? "" : "s",
               county_n, county_n == 1 ? "y" : "ies", live_n, (unsigned long)(millis() - t0));
}

/*--------------------------------------------------------------------------------------
 *  For the other tasks
 *------------------------------------------------------------------------------------*/

bool nina_top(nina_item_t *out, int *more)
{
  int n = 0;
  if (!nm) return false;
  lock();
  for (int i = 0; i < live_n; i++)
    if (!acked(nm->live[i].it.key) && n++ == 0) *out = nm->live[i].it;
  unlock();
  *more = n - 1;
  return n > 0;
}

bool nina_get(uint32_t key, nina_warn_t *out)
{
  bool ok = false;
  if (!nm) return false;
  lock();
  for (int i = 0; i < live_n; i++) if (nm->live[i].it.key == key) { *out = nm->live[i]; ok = true; }
  unlock();
  return ok;
}

int nina_news(void)
{
  int sev = -1;
  if (!nm) return sev;
  lock();
  for (int i = 0; i < live_n; i++) {
    nina_warn_t &w = nm->live[i];
    if (w.told) continue;
    w.told = true;
    if (!acked(w.it.key) && w.it.sev > sev) sev = w.it.sev;
  }
  unlock();
  return sev;
}

void nina_close(uint32_t key)
{
  if (!nm) return;
  lock();
  if (!acked(key)) {
    memmove(ack + 1, ack, sizeof(ack) - sizeof(ack[0]));
    ack[0]    = key;
    ack_dirty = true;
  }
  unlock();
  changed();
}

void nina_state(nina_state_t *out)
{
  memset(out, 0, sizeof(*out));
  if (!nm) { strlcpy(out->msg, "no PSRAM", sizeof(out->msg)); return; }
  lock();
  out->n       = live_n;
  out->checked = checked;
  for (int i = 0; i < live_n; i++) if (!acked(nm->live[i].it.key)) out->open++;
  if (live_n) {
    out->sev = nm->live[0].it.sev;
    strlcpy(out->title, nm->live[0].it.title, sizeof(out->title));
  }
  strlcpy(out->msg, nina_msg, sizeof(out->msg));
  unlock();
  /*  Written by net_task once per place, a torn name is gone at the next look. */
  for (int i = 0; i < county_n && i < NINA_COUNTIES; i++) {
    if (i) strlcat(out->places, ", ", sizeof(out->places));
    strlcat(out->places, county[i].name, sizeof(out->places));
  }
}

namespace {
struct Json {                                     /* into a buffer; stops when it is full */
  char  *p;
  size_t cap, n = 0;
  void c(char x) { if (n + 1 < cap) p[n++] = x; }
  void s(const char *t) { while (*t) c(*t++); }
  void str(const char *key, const char *t)
  {
    c('"'); s(key); s("\":\"");
    for (; *t; t++) {
      if (*t == '\n')                   s("\\n");
      else if (*t == '"' || *t == '\\') { c('\\'); c(*t); }
      else if ((uint8_t)*t >= 0x20)     c(*t);
    }
    s("\",");
  }
  void num(const char *key, uint32_t v) { char b[40]; snprintf(b, sizeof(b), "\"%s\":%lu,", key, (unsigned long)v); s(b); }
};
}

char *nina_json(size_t *len)
{
  const size_t cap = 2 * NINA_MAX * sizeof(nina_warn_t);   /* every character escaped */
  char *buf = (char *)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
  if (!buf) return nullptr;
  Json j{ buf, cap };
  j.c('[');
  lock();
  for (int i = 0; nm && i < live_n; i++) {
    const nina_warn_t &w = nm->live[i];
    if (i) j.c(',');
    j.c('{');
    j.str("id", w.it.id);
    j.str("source", w.it.source);
    j.num("severity", w.it.sev);
    j.str("severity_txt", nina_severity(w.it.sev));
    j.str("title", w.it.title);
    j.str("sender", w.sender);
    j.str("area", w.area);
    j.num("sent", w.it.sent);
    j.num("expires", w.it.expires);
    if (isnan(w.dist_km)) j.s("\"km\":null,");
    else { char b[24]; snprintf(b, sizeof(b), "\"km\":%.1f,", (double)w.dist_km); j.s(b); }
    j.str("text", w.text);
    j.str("advice", w.advice);
    j.s(acked(w.it.key) ? "\"closed\":true}" : "\"closed\":false}");
  }
  unlock();
  j.c(']');
  *len = j.n;
  return buf;
}

#endif /* NINA_HOST_TEST */

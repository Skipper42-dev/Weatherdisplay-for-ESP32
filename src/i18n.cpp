/*======================================================================================
 *  i18n — see include/i18n.h
 *====================================================================================*/
#include "i18n.h"
#include "settings.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

/*  The DWD's warning vocabulary, German and English, as the DWD itself words its
 *  English warnings. The dative forms after "mit" ("mit HEFTIGEM STARKREGEN") are
 *  entries of their own and stand before the nominative, which is the one to come
 *  back to from the English. Matching ignores case, so "Frost" and "FROST" are the
 *  same entry. */
static const char *const PHRASES[][2] = {
  { "Amtliche EXTREMUNWETTERWARNUNG vor", "Official EXTREME WEATHER WARNING of" },
  { "Amtliche UNWETTERWARNUNG vor",       "Official SEVERE WEATHER WARNING of" },
  { "Amtliche VORABINFORMATION UNWETTER vor", "Official SEVERE WEATHER PRE-INFORMATION of" },
  { "Amtliche WARNUNG vor",               "Official WARNING of" },
  { "Amtliche WARNUNG",                   "Official WARNING" },

  { "EXTREM HEFTIGEM STARKREGEN",  "EXTREMELY HEAVY RAIN" },
  { "EXTREM HEFTIGER STARKREGEN",  "EXTREMELY HEAVY RAIN" },
  { "HEFTIGEM STARKREGEN",         "VERY HEAVY RAIN" },
  { "HEFTIGER STARKREGEN",         "VERY HEAVY RAIN" },
  { "STARKREGEN",                  "HEAVY RAIN" },
  { "EXTREM ERGIEBIGER DAUERREGEN","EXTREMELY HEAVY PERSISTENT RAIN" },
  { "ERGIEBIGER DAUERREGEN",       "HEAVY PERSISTENT RAIN" },
  { "DAUERREGEN",                  "PERSISTENT RAIN" },

  { "EXTREMEN ORKANBÖEN",          "EXTREME HURRICANE-FORCE GUSTS" },
  { "EXTREME ORKANBÖEN",           "EXTREME HURRICANE-FORCE GUSTS" },
  { "ORKANBÖEN",                   "HURRICANE-FORCE GUSTS" },
  { "ORKANARTIGEN BÖEN",           "VIOLENT STORM GUSTS" },
  { "ORKANARTIGE BÖEN",            "VIOLENT STORM GUSTS" },
  { "SCHWERE STURMBÖEN",           "STORM-FORCE GUSTS" },
  { "SCHWEREN STURMBÖEN",          "SEVERE GALE-FORCE GUSTS" },
  { "SCHWERE STURMBÖEN",           "SEVERE GALE-FORCE GUSTS" },
  { "STURMBÖEN",                   "GALE-FORCE GUSTS" },
  { "WINDBÖEN",                    "WIND GUSTS" },
  { "STARKWIND",                   "STRONG WIND" },
  { "STURM",                       "STORM" },

  { "EXTREMEM GEWITTER",           "EXTREME THUNDERSTORMS" },
  { "SCHWEREM GEWITTER",           "SEVERE THUNDERSTORMS" },
  { "STARKEM GEWITTER",            "STRONG THUNDERSTORMS" },
  { "EXTREMES GEWITTER",           "EXTREME THUNDERSTORMS" },
  { "SCHWERES GEWITTER",           "SEVERE THUNDERSTORMS" },
  { "STARKES GEWITTER",            "STRONG THUNDERSTORMS" },
  { "GEWITTER",                    "THUNDERSTORMS" },
  { "HEFTIGEM HAGEL",              "HEAVY HAIL" },
  { "HAGEL",                       "HAIL" },

  { "EXTREM STARKER SCHNEEFALL",   "EXTREMELY HEAVY SNOWFALL" },
  { "STARKER SCHNEEFALL",          "HEAVY SNOWFALL" },
  { "LEICHTER SCHNEEFALL",         "LIGHT SNOWFALL" },
  { "SCHNEEFALL",                  "SNOWFALL" },
  { "EXTREM STARKE SCHNEEVERWEHUNG", "EXTREMELY HEAVY SNOW DRIFTS" },
  { "STARKE SCHNEEVERWEHUNG",      "HEAVY SNOW DRIFTS" },
  { "SCHNEEVERWEHUNG",             "SNOW DRIFTS" },
  { "EXTREME GLÄTTE",              "EXTREME ICY SURFACES" },
  { "MARKANTE GLÄTTE",             "SIGNIFICANT ICY SURFACES" },
  { "GLÄTTE",                      "ICY SURFACES" },
  { "GLATTEIS",                    "BLACK ICE" },
  { "STRENGER FROST",              "SEVERE FROST" },
  { "FROST",                       "FROST" },
  { "STARKES TAUWETTER",           "STRONG THAW" },
  { "TAUWETTER",                   "THAW" },
  { "NEBEL",                       "FOG" },
  { "EXTREME HITZE",               "EXTREME HEAT" },
  { "STARKE HITZE",                "SEVERE HEAT" },
  { "HITZE",                       "HEAT" },
  { "UV-INDEX",                    "UV INDEX" },
  { "LEITERSEILSCHWINGUNGEN",      "CONDUCTOR CABLE VIBRATION" },
  { "WARNUNG",                     "WARNING" },
  { "mit",                         "with" },
  { "und",                         "and" },
};

/*  Lower-cases one character of UTF-8 for the comparison: ASCII, and the three
 *  umlauts as the two bytes they are (C3 84/96/9C -> C3 A4/B6/BC). */
static int fold(const unsigned char *p, int *len)
{
  if (p[0] == 0xC3 && p[1]) {
    *len = 2;
    unsigned c = p[1];
    if (c == 0x84 || c == 0x96 || c == 0x9C) c += 0x20;
    return 0xC300 | c;
  }
  *len = 1;
  return (p[0] >= 'A' && p[0] <= 'Z') ? p[0] + 32 : p[0];
}

static bool isalpha_utf8(const unsigned char *p)
{
  return (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || *p >= 0xC0;
}

/*  Length in bytes of `pat` matched at `s`, or 0. A match has to end at a word
 *  boundary, so that "STURM" does not take the front off "STURMFLUT". */
static size_t match(const char *s, const char *pat)
{
  const unsigned char *a = (const unsigned char *)s;
  const unsigned char *b = (const unsigned char *)pat;
  size_t used = 0;

  while (*b) {
    int la, lb;
    if (!*a || fold(a, &la) != fold(b, &lb)) return 0;
    a += la; b += lb; used += la;
  }
  if (*a && isalpha_utf8(a)) return 0;
  return used;
}

static bool has_lower(const char *s, size_t n)
{
  for (size_t i = 0; i < n; i++) if (s[i] >= 'a' && s[i] <= 'z') return true;
  return false;
}

/*  Copies `phrase` in capitals as it stands, or in running text ("Severe gale-force
 *  gusts", "Schwere Sturmböen"): a capital at the start, and in German at the noun,
 *  which is the last word of every entry. Returns the bytes written. */
static size_t put_phrase(char *out, size_t n, const char *phrase, bool running, bool german)
{
  const char *noun = strrchr(phrase, ' ');
  size_t      o = 0;

  for (const char *p = phrase; *p && o < n; p++) {
    char c = *p;
    if (running && p != phrase && !(german && noun && p == noun + 1)) {
      if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
      /*  the second byte of an umlaut, see fold() */
      if ((uint8_t)p[-1] == 0xC3 && (c == '\x84' || c == '\x96' || c == '\x9C')) c = (char)(c + 32);
    }
    out[o++] = c;
  }
  return o;
}

const char *alert_event_text(const char *event, char *out, size_t n)
{
  if (!out || !n) return "";
  out[0] = 0;
  if (!event) return out;

  const bool  german = cfg.lang != LANG_EN;
  const int   to     = german ? 0 : 1;
  size_t      o = 0;
  bool        word_start = true, left_over = false;
  const char *s = event;

  while (*s && o + 1 < n) {
    /*  The longest one, so that "SCHWERE STURMBÖEN" is not taken for "STURMBÖEN". */
    size_t      hit = 0;
    const char *const *entry = nullptr;
    if (word_start) {
      for (const auto &p : PHRASES) {
        const size_t len = match(s, p[1 - to]);
        if (len && len >= hit) { hit = len; entry = p; }
      }
    }
    if (entry) {
      /*  An entry in mixed case ("Amtliche WARNUNG vor") is right as it is; one in
       *  capitals follows the text it came for. */
      const char *t = entry[to];
      const bool  running = has_lower(s, hit) && !has_lower(t, strlen(t));
      o += put_phrase(out + o, n - 1 - o, t, running, german);
      s += hit;
      word_start = false;
      continue;
    }
    word_start = (*s == ' ' || *s == '(' || *s == '-' || *s == '/');
    left_over |= isalpha_utf8((const unsigned char *)s);
    out[o++] = *s++;
  }
  out[o] = 0;
  /*  A German headline is all left over, and so are English words between German ones. */
  if (german && left_over) snprintf(out, n, "%s", event);    /* also on the PC (manual_tools) */
  if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
  return out;
}

const char *city_name(const char *en)
{
  static const char *const de[][2] = {
    { "Athens", "Athen" },           { "Beijing", "Peking" },
    { "Belgrade", "Belgrad" },       { "Brussels", "Brüssel" },       { "Bucharest", "Bukarest" },
    { "Cairo", "Kairo" },            { "Cologne", "Köln" },           { "Copenhagen", "Kopenhagen" },
    { "Dusseldorf", "Düsseldorf" },  { "Florence", "Florenz" },       { "Gdansk", "Danzig" },
    { "Geneva", "Genf" },            { "Gothenburg", "Göteborg" },    { "Hanover", "Hannover" },
    { "Krakow", "Krakau" },          { "Lisbon", "Lissabon" },        { "Luxembourg", "Luxemburg" },
    { "Milan", "Mailand" },          { "Moscow", "Moskau" },
    { "Munich", "München" },         { "Naples", "Neapel" },          { "Nice", "Nizza" },
    { "Nuremberg", "Nürnberg" },     { "Poznan", "Posen" },           { "Prague", "Prag" },
    { "Rome", "Rom" },               { "Strasbourg", "Straßburg" },   { "Tenerife", "Teneriffa" },
    { "Tenerife Island", "Teneriffa" }, { "Gran Canaria Island", "Gran Canaria" },
    { "Venice", "Venedig" },         { "Vienna", "Wien" },
    { "Warsaw", "Warschau" },        { "Wroclaw", "Breslau" },        { "Zurich", "Zürich" },
    { "Palma De Mallorca", "Palma de Mallorca" }, { "Singapore", "Singapur" }, { "Tokyo", "Tokio" },
  };
  if (cfg.lang != LANG_EN)
    for (const auto &c : de)
      if (!strcmp(en, c[0])) return c[1];
  return en;
}

const char *weekday_name(uint32_t wday)
{
  static const char *const de[7] = { "Sonntag", "Montag", "Dienstag", "Mittwoch",
                                     "Donnerstag", "Freitag", "Samstag" };
  static const char *const en[7] = { "Sunday", "Monday", "Tuesday", "Wednesday",
                                     "Thursday", "Friday", "Saturday" };
  return (cfg.lang == LANG_EN ? en : de)[wday % 7];
}

const char *month_name(uint32_t mon)
{
  static const char *const de[12] = { "Januar", "Februar", "März", "April", "Mai", "Juni", "Juli",
                                      "August", "September", "Oktober", "November", "Dezember" };
  static const char *const en[12] = { "January", "February", "March", "April", "May", "June", "July",
                                      "August", "September", "October", "November", "December" };
  return (cfg.lang == LANG_EN ? en : de)[mon % 12];
}

const char *compass_point(uint32_t deg)
{
  static const char *const en[16] = { "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                      "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW" };
  static const char *const de[16] = { "N", "NNO", "NO", "ONO", "O", "OSO", "SO", "SSO",
                                      "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW" };
  return (cfg.lang == LANG_EN ? en : de)[(uint32_t)roundf((float)deg / 22.5f) % 16];
}

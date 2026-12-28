/*======================================================================================
 *  time_zone — the zone the display shows its times in
 *
 *  Everything on the glass that is a time of day goes through localtime_r(), and that follows
 *  the environment variable TZ. So the zone is set in one place, tz_apply(): at the start and
 *  when the setting changes. The servers' times are UTC or carry their offset (iso_time.h).
 *
 *  THE SETTING (cfg.tz) is one text of two words:
 *
 *      Europe/Berlin CET-1CEST,M3.5.0,M10.5.0/3
 *      the name       the rule, as POSIX writes it for TZ
 *
 *  The status page has the list of names with their rules (tools/make_time_zones.py); the
 *  firmware keeps the name only to show it again. It has no list of its own, so whatever
 *  arrives is checked here: the C library takes a rule it cannot read for UTC, silently.
 *
 *  No Arduino in here, so that the check can be tried on the PC.
 *====================================================================================*/
#ifndef TIME_ZONE_H
#define TIME_ZONE_H

#include <stdlib.h>
#include <string.h>
#include <time.h>

/*----- reading a rule: each takes what it knows off *s and says whether it was there ----*/
static inline bool tz_alpha(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static inline bool tz_digit(char c) { return c >= '0' && c <= '9'; }

/*  A number of one to `digits` digits, lo .. hi. */
static inline bool tz_number(const char **s, int digits, int lo, int hi)
{
  int v = 0, n = 0;
  while (n < digits && tz_digit(**s)) { v = v * 10 + (**s - '0'); (*s)++; n++; }
  return n && !tz_digit(**s) && v >= lo && v <= hi;
}

/*  "CEST" or "<+0330>": three to ten characters, as many as the C library keeps. */
static inline bool tz_abbr(const char **s)
{
  const bool q = **s == '<';
  int        n = 0;
  if (q) (*s)++;
  while (tz_alpha(**s) || (q && (tz_digit(**s) || **s == '+' || **s == '-'))) { (*s)++; n++; }
  if (q && *(*s)++ != '>') return false;
  return n >= 3 && n <= 10;
}

/*  "5", "5:30" or "5:30:00", the hours up to `most`. */
static inline bool tz_clock(const char **s, int most)
{
  if (!tz_number(s, 3, 0, most)) return false;
  for (int i = 0; i < 2 && **s == ':'; i++) {
    (*s)++;
    if (!tz_number(s, 2, 0, 59)) return false;
  }
  return true;
}

static inline bool tz_offset(const char **s)
{
  if (**s == '+' || **s == '-') (*s)++;
  return tz_clock(s, 24);
}

/*  ",M3.5.0/2": month, week, day of the week, hour. The hour may lie beyond the day (up to 167),
 *  not before it: this C library reads it without a sign. */
static inline bool tz_change(const char **s)
{
  if (*(*s)++ != ',') return false;
  if (*(*s)++ != 'M') return false;
  if (!tz_number(s, 2, 1, 12) || *(*s)++ != '.') return false;
  if (!tz_number(s, 1, 1, 5)  || *(*s)++ != '.') return false;
  if (!tz_number(s, 1, 0, 6)) return false;
  if (**s != '/') return true;
  (*s)++;
  return tz_clock(s, 167);
}

/*  The rule in the setting: what follows the space, or "" without one. */
static inline const char *tz_rule(const char *text)
{
  const char *sp = strchr(text, ' ');
  return sp ? sp + 1 : "";
}

/*  Whether `text` is a name and a rule the C library will understand. */
static inline bool tz_ok(const char *text)
{
  const char *s = text;
  while (tz_alpha(*s) || tz_digit(*s) || *s == '/' || *s == '_' || *s == '-' || *s == '+') s++;
  if (s == text || *s++ != ' ') return false;
  if (!tz_abbr(&s) || !tz_offset(&s)) return false;
  if (!*s) return true;                                    /* no summer time            */
  if (!tz_abbr(&s)) return false;
  if (*s != ',' && !tz_offset(&s)) return false;           /* without one: an hour more */
  return tz_change(&s) && tz_change(&s) && !*s;
}

/*  From here on every localtime_r() answers in this zone, in all tasks: it looks at TZ each
 *  time and reads the rule again when the text has changed. */
static inline void tz_apply(const char *text)
{
  setenv("TZ", tz_rule(text), 1);
  tzset();
}

#endif

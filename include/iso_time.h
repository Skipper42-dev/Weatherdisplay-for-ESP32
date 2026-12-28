/*======================================================================================
 *  iso_time - the time stamps of the data sources, into unix time
 *
 *  Written out instead of using mktime(), which depends on the TZ setting.
 *====================================================================================*/
#pragma once
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>

/*  Days since 1970-01-01 (Howard Hinnant's days_from_civil). */
static inline int32_t days_from_civil(int y, int m, int d)
{
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

/*  "2026-10-17T12:00:00+02:00", also with a space instead of the T, without the
 *  seconds, with a fraction of a second; "Z" or no zone at all is UTC. 0 if it cannot
 *  be read. */
static inline uint32_t iso_time(const char *s)
{
  int y, mo, d, h, mi, sec = 0, n = 0, oh = 0, om = 0;
  if (!s || sscanf(s, "%4d-%2d-%2d%*c%2d:%2d%n", &y, &mo, &d, &h, &mi, &n) != 5) return 0;
  s += n;
  if (*s == ':') {
    if (sscanf(s, ":%2d%n", &sec, &n) != 1) return 0;
    s += n;
  }
  if (y < 2000 || y > 2100 || mo < 1 || mo > 12 || d < 1 || d > 31 ||
      h < 0 || h > 24 || mi < 0 || mi > 59 || sec < 0 || sec > 60) return 0;
  if (*s == '.') do s++; while (isdigit((unsigned char)*s));
  if ((*s == '+' || *s == '-') && sscanf(s + 1, "%2d:%2d", &oh, &om) != 2) return 0;
  const int off = (*s == '-' ? -1 : 1) * (oh * 60 + om) * 60;
  return (uint32_t)((int64_t)days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec - off);
}

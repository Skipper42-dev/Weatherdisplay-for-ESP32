/*======================================================================================
 *  i18n — the few translations that are more than a pair of strings
 *
 *  Most texts are chosen where they are drawn, with L("deutsch", "english") from
 *  settings.h. What is here works on text that arrives from outside: the DWD's
 *  weather warnings, which OpenWeather passes on in German or in English whatever
 *  language is asked for, and the names of days and compass points.
 *====================================================================================*/
#ifndef I18N_H
#define I18N_H

#include <stddef.h>
#include <stdint.h>

/*  A DWD weather warning in the display's language. The parts the DWD uses are replaced
 *  phrase by phrase - "Amtliche WARNUNG vor STURMBÖEN" becomes "Official WARNING of
 *  GALE-FORCE GUSTS", and "icy surfaces" becomes "Glätte". Anything not in the table is
 *  left as it came rather than guessed at: in English the part, in German the whole
 *  text. The result is written to `out` and returned. */
const char *alert_event_text(const char *event, char *out, size_t n);

/*  A city as the sources of the flight routes write it ("Munich") in the display's
 *  language. The common ones; the rest, and all of them in English, come back as they
 *  are. */
const char *city_name(const char *en);

/*  Day of the week, 0 = Sunday as in struct tm. */
const char *weekday_name(uint32_t wday);

/*  The month in full, 0 = January as in struct tm. */
const char *month_name(uint32_t mon);

/*  One of the 16 compass points for a wind direction in degrees: "NO" in German,
 *  "NE" in English. */
const char *compass_point(uint32_t deg);

#endif /* I18N_H */

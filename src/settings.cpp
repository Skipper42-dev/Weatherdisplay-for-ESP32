/*======================================================================================
 *  settings — see include/settings.h
 *====================================================================================*/
#include "settings.h"
#include "main.h"
#include "logring.h"
#include "scd4x.h"
#include "time_zone.h"

#include <Preferences.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>

#define SET_NVS_NS   "cfg"

settings_t cfg;

/*  How many radar frames exist to be filled; see settings_begin(). Starts at the
 *  compile-time ceiling, so a clamp that runs before settings_begin() is still
 *  safe against the frame array. */
static int frames_cap = SET_RADAR_FRAMES_MAX;

static_assert(PAGE_COUNT <= 8, "settings_t::pages_off has one bit per page");

void settings_defaults(settings_t *s)
{
  s->pollen_region  = 10;        /* Schleswig-Holstein und Hamburg */
  s->pollen_part    = 12;        /* Geest, which is the one Hamburg sits in */
  s->radar_m_per_px = 300.0f;
  s->radar_step_min = 5;
  s->radar_span_min = 60;
  s->radar_frame_ms = 200;
  s->radar_hold_ms  = 1200;
  s->hourly_smooth  = 0;         /* the curve passes through every hourly value */
  s->sky_anim       = 1;
  s->sky_speed      = 100;
  s->sky_guests     = 2;         /* normal: one every three to five minutes */
  s->lang           = LANG_DE;
  s->mirror         = 0;         /* off until someone wants it */
  s->night_on       = 0;         /* off until someone asks for it */
  s->night_start    = 23 * 60;
  s->night_end      =  7 * 60;
  s->night_wake_min = 2;

  /*  Exactly no correction: raw * 1 + 0. */
  s->bme_t_gain = 1.0f;  s->bme_t_off = 0.0f;
  s->bme_h_gain = 1.0f;  s->bme_h_off = 0.0f;
  s->bme_p_gain = 1.0f;  s->bme_p_off = 0.0f;
  s->co2_warn   = SET_CO2_WARN_DEFAULT;
  s->co2_alarm  = SET_CO2_ALARM_DEFAULT;
  s->altitude_m = 0;
  s->scd_t_off  = SCD4X_T_OFFSET_DEFAULT;
  memset(s->elbe_station, 0, sizeof(s->elbe_station));
  strlcpy(s->elbe_station, SET_ELBE_STATION_DEFAULT, sizeof(s->elbe_station));
  s->star_mag = 4.0f;
  s->sat_set  = SAT_BRIGHT;
  memset(s->sat_extra, 0, sizeof(s->sat_extra));
  memset(s->tz, 0, sizeof(s->tz));
  strlcpy(s->tz, SET_TZ_DEFAULT, sizeof(s->tz));
  s->pages_off  = 0;             /* every page */
  s->nina_on    = 1;
  s->nina_night = NINA_WAKE_SEVERE;
  s->fa_day     = SET_FA_DAY_DEFAULT;
}

/*  Appends "name: why" to err, comma-separated, without ever overrunning it. */
static void note(char *err, size_t errlen, const char *fmt, ...)
{
  size_t used = strlen(err);
  if (used + 2 >= errlen) return;

  if (used) { err[used++] = ','; err[used++] = ' '; err[used] = '\0'; }

  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err + used, errlen - used, fmt, ap);
  va_end(ap);
}

void settings_clamp(settings_t *s, char *err, size_t errlen)
{
  if (err && errlen) err[0] = '\0';

  /*----- pollen -----------------------------------------------------------------
   *  DWD numbers its regions 10, 20 ... 120 and its subdivisions region+1 upward.
   *  A region that is not a multiple of ten never matches anything in the file,
   *  and the failure is silent apart from one line in the log, so it is worth
   *  catching here rather than three hours later. */
  if (s->pollen_region < 10)  s->pollen_region = 10;
  if (s->pollen_region > 120) s->pollen_region = 120;
  if (s->pollen_region % 10) {
    s->pollen_region = (int16_t)((s->pollen_region / 10) * 10);
    if (s->pollen_region < 10) s->pollen_region = 10;
    note(err, errlen, L("Region auf %d gerundet", "region rounded to %d"), s->pollen_region);
  }
  if (s->pollen_part != -1 &&
      (s->pollen_part <= s->pollen_region ||
       s->pollen_part >  s->pollen_region + 9)) {
    s->pollen_part = -1;
    note(err, errlen, L("Teilregion passt nicht zur Region, auf -1 gesetzt", "subregion does not belong to the region, set to -1"));
  }

  /*----- radar scale ------------------------------------------------------------
   *  50 m/px is about 24 km across the panel, 2000 is 960 km — beyond that in
   *  either direction the WMS request stops being a useful picture. */
  if (isnan(s->radar_m_per_px) || s->radar_m_per_px < 50.0f) {
    s->radar_m_per_px = 50.0f;
    note(err, errlen, L("Maßstab auf 50 m/px begrenzt", "scale limited to 50 m/px"));
  }
  if (s->radar_m_per_px > 2000.0f) {
    s->radar_m_per_px = 2000.0f;
    note(err, errlen, L("Maßstab auf 2000 m/px begrenzt", "scale limited to 2000 m/px"));
  }

  /*----- radar timing -----------------------------------------------------------
   *  The DWD grid is on 5-minute boundaries and the WMS layer has
   *  nearestValue="0", so a step that is not a multiple of five asks for frames
   *  that cannot exist. */
  if (s->radar_step_min < 5)  s->radar_step_min = 5;
  if (s->radar_step_min > 30) s->radar_step_min = 30;
  if (s->radar_step_min % 5) {
    s->radar_step_min = (uint8_t)((s->radar_step_min / 5) * 5);
    if (s->radar_step_min < 5) s->radar_step_min = 5;
    note(err, errlen, L("Schritt auf %u min gerundet", "step rounded to %u min"), (unsigned)s->radar_step_min);
  }

  if (s->radar_span_min < s->radar_step_min) s->radar_span_min = s->radar_step_min;
  if (s->radar_span_min % 5) {
    s->radar_span_min = (uint16_t)((s->radar_span_min / 5) * 5);
    if (s->radar_span_min < 5) s->radar_span_min = 5;
    note(err, errlen, L("Zeitraum auf %u min gerundet", "span rounded to %u min"), (unsigned)s->radar_span_min);
  }

  /*  The hard one: the frames are allocated once at boot, so the span can
   *  never ask for more of them than exist. Shortening the span rather than
   *  lengthening the step keeps the resolution the user asked for and gives up
   *  reach instead, which is the better trade for a nowcast. */
  int frames = s->radar_span_min / s->radar_step_min + 1;
  if (frames > frames_cap) {
    s->radar_span_min = (uint16_t)((frames_cap - 1) * s->radar_step_min);
    note(err, errlen, L("Zeitraum auf %u min gekürzt (max %d Bilder)", "span shortened to %u min (max %d frames)"),
         (unsigned)s->radar_span_min, frames_cap);
  }

  if (s->radar_frame_ms < 50)   s->radar_frame_ms = 50;
  if (s->radar_frame_ms > 5000) s->radar_frame_ms = 5000;
  if (s->radar_hold_ms  > 10000) s->radar_hold_ms = 10000;

  if (s->hourly_smooth > SET_HOURLY_SMOOTH_MAX) s->hourly_smooth = SET_HOURLY_SMOOTH_MAX;
  s->sky_anim = s->sky_anim ? 1 : 0;
  if (s->sky_guests > SET_SKY_GUESTS_MAX) s->sky_guests = SET_SKY_GUESTS_MAX;
  if (s->sky_speed < SET_SKY_SPEED_MIN) s->sky_speed = SET_SKY_SPEED_MIN;
  if (s->sky_speed > SET_SKY_SPEED_MAX) s->sky_speed = SET_SKY_SPEED_MAX;
  if (s->lang > LANG_EN) s->lang = LANG_DE;
  s->mirror = s->mirror ? 1 : 0;

  s->night_on = s->night_on ? 1 : 0;
  if (s->night_start >= 24 * 60) s->night_start = 23 * 60;
  if (s->night_end   >= 24 * 60) s->night_end   =  7 * 60;
  /*  0 was "until the next tap" up to firmware 3.5. A tap no longer darkens the panel. */
  if (s->night_wake_min == 0) {
    s->night_wake_min = 2;
    note(err, errlen, L("Nachtmodus: wieder dunkel nach %u min", "night mode: dark again after %u min"),
         (unsigned)s->night_wake_min);
  }
  if (s->night_wake_min > SET_NIGHT_WAKE_MAX) s->night_wake_min = SET_NIGHT_WAKE_MAX;

  /*----- SCD4x ------------------------------------------------------------------
   *  The two limits have to stay in order with room between them, or the amber
   *  band disappears and the page jumps from green to red. */
  if (s->co2_warn < SET_CO2_MIN + 100) {
    s->co2_warn = SET_CO2_MIN + 100;
    note(err, errlen, L("CO2-Grenze 1 auf %u ppm angehoben", "CO2 limit 1 raised to %u ppm"), (unsigned)s->co2_warn);
  }
  if (s->co2_warn > SET_CO2_MAX - 100) {
    s->co2_warn = SET_CO2_MAX - 100;
    note(err, errlen, L("CO2-Grenze 1 auf %u ppm begrenzt", "CO2 limit 1 limited to %u ppm"), (unsigned)s->co2_warn);
  }
  if (s->co2_alarm > SET_CO2_MAX) {
    s->co2_alarm = SET_CO2_MAX;
    note(err, errlen, L("CO2-Grenze 2 auf %u ppm begrenzt", "CO2 limit 2 limited to %u ppm"), (unsigned)s->co2_alarm);
  }
  if (s->co2_alarm < s->co2_warn + 100) {
    s->co2_alarm = (uint16_t)(s->co2_warn + 100);
    note(err, errlen, L("CO2-Grenze 2 auf %u ppm angehoben", "CO2 limit 2 raised to %u ppm"), (unsigned)s->co2_alarm);
  }
  if (s->altitude_m < -400) { s->altitude_m = -400; note(err, errlen, L("Höhe auf -400 m begrenzt", "altitude limited to -400 m")); }
  if (s->altitude_m > 4000) { s->altitude_m = 4000; note(err, errlen, L("Höhe auf 4000 m begrenzt", "altitude limited to 4000 m")); }
  if (isnan(s->scd_t_off)) {
    s->scd_t_off = 4.0f;
    note(err, errlen, L("SCD-Temperatur-Offset ungültig, zurückgesetzt", "SCD temperature offset invalid, reset"));
  }
  else if (s->scd_t_off < 0.0f)  { s->scd_t_off = 0.0f;  note(err, errlen, L("SCD-Temperatur-Offset auf 0 begrenzt", "SCD temperature offset limited to 0")); }
  else if (s->scd_t_off > 20.0f) { s->scd_t_off = 20.0f; note(err, errlen, L("SCD-Temperatur-Offset auf 20 begrenzt", "SCD temperature offset limited to 20")); }

  /*----- water level gauge -----------------------------------------------------
   *  It goes into a URL path, so anything but the characters the BSH ids are made
   *  of is dropped rather than escaped; upper case is folded. Then the tail of
   *  the array is zeroed for the memcmp() in settings_apply(). */
  {
    char   clean[sizeof(s->elbe_station)];
    size_t k = 0;
    bool   dropped = false;
    s->elbe_station[sizeof(s->elbe_station) - 1] = '\0';
    for (const char *c = s->elbe_station; *c && k < sizeof(clean) - 1; c++) {
      char ch = (char)tolower((unsigned char)*c);
      if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')
        clean[k++] = ch;
      else if (ch != ' ')
        dropped = true;
    }
    memset(clean + k, 0, sizeof(clean) - k);
    memcpy(s->elbe_station, clean, sizeof(clean));
    if (dropped) note(err, errlen, L("Pegel-ID: ungültige Zeichen entfernt", "gauge id: invalid characters removed"));
  }

  /*----- star map ---------------------------------------------------------------*/
  if (!(s->star_mag >= 1.0f && s->star_mag <= 5.5f)) {
    s->star_mag = (s->star_mag < 1.0f) ? 1.0f : 5.5f;
    note(err, errlen, L("Sterne: Grenzgröße auf 1 bis 5,5 begrenzt", "stars: magnitude limited to 1 .. 5.5"));
  }
  s->pages_off &= (uint8_t)(((1u << PAGE_COUNT) - 1u) & ~(1u << PAGE_WEATHER));
  s->nina_on = s->nina_on ? 1 : 0;
  if (s->nina_night > NINA_WAKE_ALL) s->nina_night = NINA_WAKE_SEVERE;
  if (s->fa_day > SET_FA_DAY_MAX) {
    s->fa_day = SET_FA_DAY_MAX;
    note(err, errlen, L("FlightAware: höchstens %u Abfragen am Tag", "FlightAware: at most %u queries a day"),
         (unsigned)SET_FA_DAY_MAX);
  }
  if (s->sat_set > SAT_VISUAL) s->sat_set = SAT_BRIGHT;
  {
    /*  digits and commas only, at most SAT_EXTRA_MAX numbers */
    char   clean[sizeof(s->sat_extra)];
    size_t k = 0;
    int    nums = 0;
    bool   in_num = false;
    s->sat_extra[sizeof(s->sat_extra) - 1] = '\0';
    for (const char *c = s->sat_extra; *c && k < sizeof(clean) - 1; c++) {
      if (*c >= '0' && *c <= '9') {
        if (!in_num) { if (nums == SAT_EXTRA_MAX) break; if (k) clean[k++] = ','; nums++; in_num = true; }
        if (k < sizeof(clean) - 1) clean[k++] = *c;
      }
      else in_num = false;
    }
    memset(clean + k, 0, sizeof(clean) - k);
    memcpy(s->sat_extra, clean, sizeof(clean));
  }

  /*----- time zone ----------------------------------------------------------------
   *  A rule the C library cannot read would be UTC without a word, so it is not kept. */
  s->tz[sizeof(s->tz) - 1] = '\0';
  if (!tz_ok(s->tz)) {
    strlcpy(s->tz, SET_TZ_DEFAULT, sizeof(s->tz));
    note(err, errlen, L("Zeitzone ungültig, zurückgesetzt", "time zone invalid, reset"));
  }
  {
    const size_t k = strlen(s->tz);
    memset(s->tz + k, 0, sizeof(s->tz) - k);
  }

  /*----- BME280 correction ------------------------------------------------------
   *  A gain of zero or NaN would silently turn the indoor readings into a constant
   *  or into nothing, and unlike a bad radar setting there is no visual cue that
   *  the number on the screen is wrong - it just looks like weather. So the gains
   *  are held to 0.5..2.0 and the offsets to a span wider than any real part error
   *  but narrower than nonsense.
   *
   *  The offset limits are deliberately generous against the specified +-0.5 degC,
   *  +-3 %RH and +-1 hPa: a part damaged by soldering heat can be much further out
   *  than its datasheet, and refusing to let the user correct it would be the wrong
   *  kind of safety. */
  struct { float *v; float lo, hi; const char *name; } lim[] = {
    { &s->bme_t_gain,  0.5f,   2.0f, L("Temperatur-Faktor", "temperature factor") },
    { &s->bme_t_off,  -20.0f, 20.0f, L("Temperatur-Offset", "temperature offset") },
    { &s->bme_h_gain,  0.5f,   2.0f, L("Feuchte-Faktor",    "humidity factor")    },
    { &s->bme_h_off,  -50.0f, 50.0f, L("Feuchte-Offset",    "humidity offset")    },
    { &s->bme_p_gain,  0.5f,   2.0f, L("Druck-Faktor",      "pressure factor")    },
    { &s->bme_p_off,  -50.0f, 50.0f, L("Druck-Offset",      "pressure offset")    },
  };
  for (size_t i = 0; i < sizeof(lim) / sizeof(lim[0]); i++) {
    if (isnan(*lim[i].v)) {
      /*  A gain defaults to 1 and an offset to 0, which is the no-correction
       *  value in both cases - so a field that arrives unparseable restores the
       *  behaviour of a device that was never calibrated. */
      *lim[i].v = (lim[i].lo > 0.0f) ? 1.0f : 0.0f;
      note(err, errlen, L("%s ungültig, zurückgesetzt", "%s invalid, reset"), lim[i].name);
    }
    else if (*lim[i].v < lim[i].lo) {
      *lim[i].v = lim[i].lo;
      note(err, errlen, L("%s auf %.2f begrenzt", "%s limited to %.2f"), lim[i].name, (double)lim[i].lo);
    }
    else if (*lim[i].v > lim[i].hi) {
      *lim[i].v = lim[i].hi;
      note(err, errlen, L("%s auf %.2f begrenzt", "%s limited to %.2f"), lim[i].name, (double)lim[i].hi);
    }
  }
}

int settings_frames(void)
{
  int n = cfg.radar_span_min / cfg.radar_step_min + 1;

  if (n < 1) n = 1;
  if (n > frames_cap) n = frames_cap;
  return n;
}

int settings_frames_max(void)
{
  return frames_cap;
}

void settings_begin(int frames_max)
{
  Preferences p;
  settings_t  d;

  /*  At least two, so "span >= step" and "frames <= cap" can both hold; the
   *  fetch clamps to the frames that really got allocated in any case. */
  if (frames_max < 2)                    frames_max = 2;
  if (frames_max > SET_RADAR_FRAMES_MAX) frames_max = SET_RADAR_FRAMES_MAX;
  frames_cap = frames_max;

  settings_defaults(&d);
  cfg = d;

  if (!p.begin(SET_NVS_NS, true)) {          /* read-only; absent on a fresh chip */
    /*  The defaults are clamped too: an hour at 5-minute steps is 13 frames,
     *  which is more than the 1024 x 600 panel has. */
    char err0[96];
    settings_clamp(&cfg, err0, sizeof(err0));
    Log.printf("cfg: no stored settings, using defaults%s%s\n",
               err0[0] ? "  adjusted: " : "", err0);
    return;
  }

  cfg.pollen_region  = (int16_t) p.getShort ("preg",  d.pollen_region);
  cfg.pollen_part    = (int16_t) p.getShort ("ppart", d.pollen_part);
  cfg.radar_m_per_px =           p.getFloat ("rmpp",  d.radar_m_per_px);
  cfg.radar_step_min = (uint8_t) p.getUChar ("rstep", d.radar_step_min);
  cfg.radar_span_min = (uint16_t)p.getUShort("rspan", d.radar_span_min);
  cfg.radar_frame_ms = (uint16_t)p.getUShort("rfms",  d.radar_frame_ms);
  cfg.radar_hold_ms  = (uint16_t)p.getUShort("rhold", d.radar_hold_ms);
  cfg.hourly_smooth  = (uint8_t) p.getUChar ("hsmooth", d.hourly_smooth);
  cfg.sky_anim       = (uint8_t) p.getUChar ("skyan",   d.sky_anim);
  cfg.sky_speed      = (uint8_t) p.getUChar ("skysp",   d.sky_speed);
  cfg.sky_guests     = (uint8_t) p.getUChar ("skygu",   d.sky_guests);
  cfg.lang           = (uint8_t) p.getUChar ("lang",    d.lang);
  cfg.mirror         = (uint8_t) p.getUChar ("mirror",  d.mirror);
  cfg.night_on       = (uint8_t) p.getUChar ("nton",  d.night_on);
  cfg.night_start    = (uint16_t)p.getUShort("ntst",  d.night_start);
  cfg.night_end      = (uint16_t)p.getUShort("nten",  d.night_end);
  cfg.night_wake_min = (uint8_t) p.getUChar ("ntwk",  d.night_wake_min);
  cfg.bme_t_gain     =           p.getFloat ("btg",   d.bme_t_gain);
  cfg.bme_t_off      =           p.getFloat ("bto",   d.bme_t_off);
  cfg.bme_h_gain     =           p.getFloat ("bhg",   d.bme_h_gain);
  cfg.bme_h_off      =           p.getFloat ("bho",   d.bme_h_off);
  cfg.bme_p_gain     =           p.getFloat ("bpg",   d.bme_p_gain);
  cfg.bme_p_off      =           p.getFloat ("bpo",   d.bme_p_off);
  cfg.co2_warn       = (uint16_t)p.getUShort("co2w",  d.co2_warn);
  cfg.co2_alarm      = (uint16_t)p.getUShort("co2a",  d.co2_alarm);
  cfg.altitude_m     = (int16_t) p.getShort ("alt",   d.altitude_m);
  cfg.scd_t_off      =           p.getFloat ("scdto", d.scd_t_off);
  if (p.isKey("elbe"))
    p.getString("elbe", cfg.elbe_station, sizeof(cfg.elbe_station));
  cfg.star_mag       =           p.getFloat ("smag",  d.star_mag);
  cfg.sat_set        =           p.getUChar ("sats",  d.sat_set);
  cfg.pages_off      =           p.getUChar ("pgoff", d.pages_off);
  cfg.nina_on        =           p.getUChar ("nina",  d.nina_on);
  cfg.nina_night     =           p.getUChar ("ninan", d.nina_night);
  cfg.fa_day         =           p.getUChar ("faday", d.fa_day);
  if (p.isKey("satx"))
    p.getString("satx", cfg.sat_extra, sizeof(cfg.sat_extra));
  if (p.isKey("tz"))
    p.getString("tz", cfg.tz, sizeof(cfg.tz));
  p.end();

  /*  Clamp what came back as well as what comes in over HTTP: a namespace written
   *  by another build must not be able to ask for more radar frames than there are. */
  char err[96];
  settings_clamp(&cfg, err, sizeof(err));

  Log.printf("cfg: pollen %d/%d  radar %.0f m/px  %u min steps over %u min "
             "(%d frames)  %u/%u ms  hourly smoothing %u%s%s\n",
             cfg.pollen_region, cfg.pollen_part, (double)cfg.radar_m_per_px,
             (unsigned)cfg.radar_step_min, (unsigned)cfg.radar_span_min,
             settings_frames(), (unsigned)cfg.radar_frame_ms,
             (unsigned)cfg.radar_hold_ms, (unsigned)cfg.hourly_smooth,
             err[0] ? "  adjusted: " : "", err);
  if (cfg.night_on) {
    Log.printf("cfg: night mode %02u:%02u to %02u:%02u, a tap lights it for %u min\n",
               (unsigned)(cfg.night_start / 60), (unsigned)(cfg.night_start % 60),
               (unsigned)(cfg.night_end / 60), (unsigned)(cfg.night_end % 60),
               (unsigned)cfg.night_wake_min);
  }
  else {
    Log.printf("cfg: night mode off\n");
  }
  if (cfg.pages_off) Log.printf("cfg: pages switched off: mask 0x%02x\n", cfg.pages_off);
}

bool settings_apply(const settings_t *in, char *err, size_t errlen)
{
  settings_t s = *in;
  Preferences p;

  settings_clamp(&s, err, errlen);

  if (!memcmp(&s, &cfg, sizeof(s))) return false;

  cfg = s;

  if (p.begin(SET_NVS_NS, false)) {
    p.putShort ("preg",  cfg.pollen_region);
    p.putShort ("ppart", cfg.pollen_part);
    p.putFloat ("rmpp",  cfg.radar_m_per_px);
    p.putUChar ("rstep", cfg.radar_step_min);
    p.putUShort("rspan", cfg.radar_span_min);
    p.putUShort("rfms",  cfg.radar_frame_ms);
    p.putUShort("rhold", cfg.radar_hold_ms);
    p.putUChar ("hsmooth", cfg.hourly_smooth);
    p.putUChar ("skyan",   cfg.sky_anim);
    p.putUChar ("skysp",   cfg.sky_speed);
    p.putUChar ("skygu",   cfg.sky_guests);
    p.putUChar ("lang",    cfg.lang);
    p.putUChar ("mirror",  cfg.mirror);
    p.putUChar ("nton",  cfg.night_on);
    p.putUShort("ntst",  cfg.night_start);
    p.putUShort("nten",  cfg.night_end);
    p.putUChar ("ntwk",  cfg.night_wake_min);
    p.putFloat ("btg",   cfg.bme_t_gain);
    p.putFloat ("bto",   cfg.bme_t_off);
    p.putFloat ("bhg",   cfg.bme_h_gain);
    p.putFloat ("bho",   cfg.bme_h_off);
    p.putFloat ("bpg",   cfg.bme_p_gain);
    p.putFloat ("bpo",   cfg.bme_p_off);
    p.putUShort("co2w",  cfg.co2_warn);
    p.putUShort("co2a",  cfg.co2_alarm);
    p.putShort ("alt",   cfg.altitude_m);
    p.putFloat ("scdto", cfg.scd_t_off);
    p.putString("elbe",  cfg.elbe_station);
    p.putFloat ("smag",  cfg.star_mag);
    p.putUChar ("sats",  cfg.sat_set);
    p.putUChar ("pgoff", cfg.pages_off);
    p.putUChar ("nina",  cfg.nina_on);
    p.putUChar ("ninan", cfg.nina_night);
    p.putUChar ("faday", cfg.fa_day);
    p.putString("satx",  cfg.sat_extra);
    p.putString("tz",    cfg.tz);
    p.end();
  }
  else Log.println("cfg: NVS write failed, change is live but not stored");

  Log.printf("cfg: now pollen %d/%d  radar %.0f m/px  %u/%u min  %d frames\n",
             cfg.pollen_region, cfg.pollen_part, (double)cfg.radar_m_per_px,
             (unsigned)cfg.radar_step_min, (unsigned)cfg.radar_span_min,
             settings_frames());
  return true;
}

void settings_forget(void)
{
  Preferences p;

  if (p.begin(SET_NVS_NS, false)) {
    p.clear();
    p.end();
  }
  /*  Clamped like any other: the default radar span is more than the large panel's
   *  memory has frames for. */
  settings_t d;
  char       err[128];
  memset(&d, 0, sizeof(d));
  settings_defaults(&d);
  settings_clamp(&d, err, sizeof(err));
  cfg = d;
  Log.println("cfg: cleared, defaults are live");
}

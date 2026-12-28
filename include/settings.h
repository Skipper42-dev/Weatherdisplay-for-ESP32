/*======================================================================================
 *  settings — the tunables that live in NVS and are changed on the status page
 *
 *  What is worth changing without a rebuild: the pollen region, the radar's scale, time
 *  span and animation speed, night mode, the sensor corrections, which pages there are.
 *
 *  Deliberately NOT here: anything the display cannot survive a bad value of.
 *  Pin assignments, buffer sizes and the layout of the pages stay in code, where a
 *  mistake is caught by the compiler rather than by a device that no longer boots
 *  and has no screen left to tell you why.
 *
 *  A device with an empty NVS namespace runs on settings_defaults().
 *====================================================================================*/
#ifndef SETTINGS_H
#define SETTINGS_H

#include <Arduino.h>

/*  The ceiling on the radar animation, and the size of the frame array in
 *  radar.cpp. span/step + 1 is clamped to this, so the two settings can never ask
 *  for more frames than were allocated at boot. 24 steps of 5 minutes reach 120
 *  minutes, the whole horizon the DWD's RV nowcast publishes.
 *
 *  All of them are allocated at boot whatever the span setting, so this number is
 *  what the firmware commits, not what it currently uses. Boards with less memory
 *  hold fewer - PANEL_RADAR_FRAMES in panel_geom.h - and setup() passes the smaller
 *  of the two to settings_begin(). */
#define SET_RADAR_FRAMES_MAX   25

/*  The most the hourly traces may be smoothed; see hourly_smooth below. Six passes
 *  average each value over roughly the two hours either side of it, and beyond that
 *  a warm afternoon and the night after it start to run into each other. */
#define SET_HOURLY_SMOOTH_MAX   6

#define SET_SKY_SPEED_MIN      25      /* percent */
#define SET_SKY_SPEED_MAX     200
#define SET_SKY_GUESTS_MAX    3

/*  CO2 limits, in ppm, for a device with an SCD4x. Below the first the air counts
 *  as good, from the second on as bad. The defaults are the German
 *  Umweltbundesamt's guide values for indoor air. */
#define SET_CO2_WARN_DEFAULT   1000
#define SET_CO2_ALARM_DEFAULT  2000
#define SET_CO2_MIN             400      /* outdoor air; a limit below it never clears */
#define SET_CO2_MAX            5000

/*  The longest a touch may light the panel during the night, in minutes. */
#define SET_NIGHT_WAKE_MAX     60

typedef struct {
  int16_t  pollen_region;      /* DWD region id, 10..120 in steps of 10       */
  int16_t  pollen_part;        /* partregion id, or -1 for "the first match"  */
  float    radar_m_per_px;     /* ground metres per screen pixel              */
  uint8_t  radar_step_min;     /* minutes between animation frames            */
  uint16_t radar_span_min;     /* minutes from now to the last frame          */
  uint16_t radar_frame_ms;     /* dwell per frame                             */
  uint16_t radar_hold_ms;      /* extra dwell on the last frame               */

  /*  How much the temperature and probability traces of the hourly page are
   *  smoothed before they are drawn: the number of times each value is averaged
   *  with its two neighbours. 0 draws the curve through every hourly value exactly.
   *  The figures printed under the plot always come from the unsmoothed values. */
  uint8_t  hourly_smooth;

  /*  The sky behind the arc of the sun (weather_sky.h, panels with PANEL_SKY): whether it moves,
   *  and how fast, in percent. */
  uint8_t  sky_anim;
  uint8_t  sky_speed;
  uint8_t  sky_guests;           /* birds, balloons, ships ... (sky_guests.h): GUESTS_OFF .. _OFTEN */

  /*  The language of the display, the status page, the setup portal and the names
   *  Home Assistant is given: LANG_DE or LANG_EN. Texts that come from outside -
   *  place names, the DWD pollen region - stay as they are sent. */
  uint8_t  lang;

  /*  The display in a browser at /mirror, to look at and to operate (web_mirror.cpp). */
  uint8_t  mirror;

  /*----- night mode: the backlight off for a time range every day --------------
   *  Minutes after local midnight. A range may run across midnight (23:00 to 07:00
   *  is start 1380, end 420); equal start and end is no range at all. During it a
   *  tap lights the panel, which then works as by day and goes dark again after
   *  night_wake_min minutes without a touch. */
  uint8_t  night_on;
  uint16_t night_start;
  uint16_t night_end;
  uint8_t  night_wake_min;

  /*----- BME280 correction, applied in read_bme() -------------------------------
   *  corrected = raw * gain + offset, per channel, so the defaults of 1.0 and 0.0
   *  are exactly no correction and an untouched device reads what it always did.
   *
   *  These exist because the factory calibration cannot help here. Bosch trims
   *  every die and the driver applies those coefficients on every read - there is
   *  nothing left to switch on - and two parts still disagreed by 3 degC and, after
   *  the temperature was accounted for, 13 %RH. That is outside the +-0.5 degC and
   *  +-3 %RH the part is specified for, so it is a per-unit error and a per-unit
   *  correction is the only thing that removes it.
   *
   *  Gain as well as offset because one point only fixes one point. A single
   *  reference - a jar of saturated table salt, which holds 75.5 %RH at 20 degC -
   *  gives an offset. Two references apart in the range, say salt at 75.5 % and
   *  magnesium chloride at 33.1 %, separate a gain error from an offset one, and
   *  the humidity channel is where that distinction usually matters.
   *
   *  Gains are clamped to 0.5..2.0 and the offsets to a range that cannot produce
   *  a nonsense reading, because a typed-in factor is the one input here that could
   *  otherwise make the display lie convincingly. */
  float    bme_t_gain, bme_t_off;    /* degC   */
  float    bme_h_gain, bme_h_off;    /* %RH    */
  float    bme_p_gain, bme_p_off;    /* hPa    */

  /*----- SCD4x: only used on a device that has one ------------------------------
   *  co2_warn and co2_alarm are where the CO2 figure turns amber and red and where
   *  the ventilation advice changes; warn is always below alarm.
   *
   *  altitude_m is the height of the place above sea level. The sensor needs the
   *  air pressure it works in, there is no barometer on such a device, and
   *  OpenWeather's pressure is reduced to sea level - so the station pressure is
   *  worked back from that figure and this height.
   *
   *  scd_t_off is the sensor's own temperature offset in degC: what it subtracts
   *  for its self-heating and the warmth of the case. Raising it lowers the
   *  temperature shown, and the sensor corrects its humidity to match. */
  uint16_t co2_warn;
  uint16_t co2_alarm;
  int16_t  altitude_m;
  float    scd_t_off;

  /*----- water level page ------------------------------------------------------
   *  The BSH id of the tide gauge, as in its page address wasserstand.bsh.de/<id>:
   *  "hamburg_st-pauli" by default. Lower-case letters, digits, '_' and '-' only;
   *  empty switches the fetch off. The array is kept zero-filled past the terminator, because
   *  settings_apply() compares whole structs with memcmp(). */
  char     elbe_station[40];

  /*----- star map --------------------------------------------------------------
   *  star_mag is the faintest star drawn (magnitude, 1.0 .. 5.5; a town sky shows
   *  about 4). sat_set picks the satellites: SAT_NONE, SAT_ISS, SAT_BRIGHT (ISS,
   *  Tiangong, Hubble) or SAT_VISUAL (CelesTrak's ~160 brightest). sat_extra adds
   *  up to SAT_EXTRA_MAX NORAD catalogue numbers, comma-separated; kept
   *  zero-filled past the terminator like elbe_station. */
  float    star_mag;
  uint8_t  sat_set;
  char     sat_extra[48];

  /*----- time zone -------------------------------------------------------------------
   *  The name and the rule, "Europe/Berlin CET-1CEST,M3.5.0,M10.5.0/3"; time_zone.h says
   *  more. The longest on the status page's list has 60 characters. Zero-filled past the
   *  terminator like elbe_station. */
  char     tz[80];

  /*----- which pages there are -----------------------------------------------------
   *  Bit n set: page n (PAGE_* in main.h) is switched off. It is then skipped when
   *  swiping, Home Assistant cannot call it up, and whatever is fetched for that page
   *  alone is not fetched (net_task.cpp). The weather page is always on. Kept as
   *  "off", so that 0 - what a device without the setting has - is every page, and a
   *  page added later starts switched on. */
  uint8_t  pages_off;

  /*----- official warnings of the population (nina.h) ------------------------------
   *  nina_night: what may light a dark panel, NINA_WAKE_*. */
  uint8_t  nina_on;
  uint8_t  nina_night;

  /*----- aircraft page ----------------------------------------------------------------
   *  fa_day: how many FlightAware AeroAPI queries a day the route lookup may make
   *  (flights.h), 0 .. SET_FA_DAY_MAX; 0 = none. Only with a key in the secret store,
   *  and only for a call sign hexdb.io and adsbdb.com have no route for. A query costs
   *  US$ 0.005 of the US$ 5 FlightAware gives a personal account each month: 30 a day
   *  stay inside it. */
  uint8_t  fa_day;
} settings_t;

#define SET_FA_DAY_DEFAULT  30
#define SET_FA_DAY_MAX      100

#define NINA_WAKE_NEVER   0
#define NINA_WAKE_SEVERE  1      /* severe and extreme ones */
#define NINA_WAKE_ALL     2

#define SAT_NONE      0
#define SAT_ISS       1
#define SAT_BRIGHT    2
#define SAT_VISUAL    3
#define SAT_EXTRA_MAX 8

#define SET_ELBE_STATION_DEFAULT  "hamburg_st-pauli"
#define SET_TZ_DEFAULT            "Europe/Berlin CET-1CEST,M3.5.0,M10.5.0/3"

#define LANG_DE  0
#define LANG_EN  1

/*  The live copy. Read it directly; write it only through settings_apply(). */
extern settings_t cfg;

/*  Whether `page` (PAGE_* in main.h) is in use. */
static inline bool page_on(uint8_t page)
{
  return page < 8 && !((cfg.pages_off >> page) & 1u);
}

/*  A text in the language of the settings: L("Wind", "Wind"). Both strings stay
 *  in flash; the choice is one compare where it is drawn. */
#define L(de, en)  (cfg.lang == LANG_EN ? (en) : (de))

/*  Loads from NVS, filling anything absent from the defaults. Safe to call before
 *  WiFi is up; it only touches flash.
 *
 *  `frames_max` is how many radar frames this build actually has - the smaller of
 *  SET_RADAR_FRAMES_MAX and what the panel's PSRAM holds, RADAR_FRAMES in radar.h
 *  - and becomes the ceiling settings_clamp() holds the span to. */
void settings_begin(int frames_max);

void settings_defaults(settings_t *s);

/*  Forces `s` into the range each field is allowed, and writes a human-readable
 *  note into `err` for every value it had to change (empty if none). Always
 *  succeeds — the point is that no input can produce an unusable configuration,
 *  so the web form never has to reject anything outright. */
void settings_clamp(settings_t *s, char *err, size_t errlen);

/*  Clamps `s`, stores it, and makes it live. Returns true if anything actually
 *  changed, which is how the caller knows whether to refetch the radar. */
bool settings_apply(const settings_t *s, char *err, size_t errlen);

/*  Wipes the namespace so the next boot comes up on the defaults. */
void settings_forget(void);

/*  How many animation frames the current step and span imply, 1..settings_frames_max(). */
int settings_frames(void);

/*  The ceiling settings_begin() was given: the frames this panel can hold. */
int settings_frames_max(void);

#endif /* SETTINGS_H */

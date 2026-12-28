/*  Draws the data pages - hourly, climate, air, water level, radar - and the ventilation window
 *  with the firmware's own code: its pages, its painter and its LVGL, into a page buffer of
 *  plain memory in the panel's byte order. All values are made up; the radar frame is the map
 *  the other figures use, with a few showers painted on. Built by lv_host.py:
 *
 *      pages_shot <page> <de|en> <frame.raw> <out.ppm>
 *
 *  <page>: hourly, hourly48, climate, climate7, climate365, air, air2, elbe, elbewide, radar,
 *  radaralert, vent, wait. frame.raw: SCREEN_W x SCREEN_H palette indices, then 256 RGB565
 *  words. */
#include <Arduino.h>
#include "ui.h"
#include "radar.h"
#include "elbe.h"
#include "climate_log.h"
#include "net_get.h"
#include "lv_ui.h"

uint32_t mock_now = 1797843600, mock_ms = 1;                 /* 21 Dec 2026, 10:20 */

/*----- what the pages read (app.h, tasks.h, ui.h) -------------------------------------------*/
settings_t        cfg = {};
SemaphoreHandle_t data_mux, radar_mux;
bme_var_t         bme_var = { 21.3f, 47.3f, 1005.2f };
bool              bme_ok = true, scd_ok = true, ow_have = true;
volatile float    in_co2 = 912;
ow_var_t          ow_var;
float             ow_minutely[OW_MINUTES];
uint8_t           ow_min_n = OW_MINUTES, ow_alert_n = 0, ow_hour_n = OW_HOURS;
ow_alert_t        ow_alert[OW_ALERTS];
ow_hour_t         ow_hour[OW_HOURS];
ow_forecast_t     ow_forecast[OW_DAYS];
volatile bool     ow_key_missing = false, page_stale[PAGE_COUNT];
air_t             air_data;
pollen_t          pollen_data;
char              air_msg[80] = "", pollen_msg[96] = "";
volatile uint8_t  page_current = 0, page_request = 0, radar_shown = 3, radar_state = RADAR_OK;
volatile bool     radar_rebake, radar_stale, radar_paused, radar_dirty;
volatile int      radar_valid = 7, radar_busy = -1;
char              radar_msg[160] = "";
int32_t           radar_lag_min = 5;
uint32_t          radar_decode_ms = 52;
double            radar_lat = 53.55, radar_lon = 10.0;
char              address[192] = "Rathausmarkt 1, 20095 Hamburg, Deutschland";
radar_frame_t    *radar_frame;
volatile bool     hourly_48h, pollen_tomorrow, elbe_wide, alert_detail;
volatile uint8_t  climate_view;

uint32_t ow_minutes_origin(void) { return mock_now; }
int ow_minutes_shift(void) { return 0; }
int ow_minutes_now(float *out) { memcpy(out, ow_minutely, sizeof(ow_minutely)); return OW_MINUTES; }
bool net_get(const NetGet &, const char *, NetReply &, char *, size_t) { return false; }
void NetReply::drop(void) {}
int  lvh_write_ppm(int b, const char *path);

/*----- the values -----------------------------------------------------------------------------*/
static void fill(void)
{
  cfg.radar_m_per_px = 300; cfg.radar_step_min = 5; cfg.radar_span_min = 30; cfg.hourly_smooth = 1;
  cfg.co2_warn = 1000; cfg.co2_alarm = 2000; cfg.altitude_m = 12;
  strcpy(cfg.elbe_station, "hamburg_st-pauli");
  ow_var.temperature = 4; ow_var.humidity = 88; ow_var.pressure = 1008; ow_var.sun_rise = mock_now - 6500;
  ow_var.sun_set = mock_now + 20400; ow_var.wind_speed = 4;
  for (int i = 0; i < OW_HOURS; i++) {
    const float h = (float)((10 + i) % 24);
    ow_hour[i] = { mock_now / 3600 * 3600 + i * 3600, 3.5f + 3 * cosf((h - 14) * 2 * (float)M_PI / 24) - i * 0.12f,
                   (float)(i > 5 && i < 16 ? 0.35f + 0.06f * (i - 5) : i > 30 ? 0.5f : 0.05f),
                   (float)(i > 6 && i < 15 ? 0.4f * (i - 6) * (15 - i) / 6 : i > 32 && i < 37 ? 1.1f : 0), 500, 80, 1, 5 };
  }
  for (int i = 0; i < OW_DAYS; i++) { ow_forecast[i].sunrise = ow_var.sun_rise + i * 86400; ow_forecast[i].sunset = ow_var.sun_set + i * 86400; }
  for (int i = 0; i < OW_MINUTES; i++) ow_minutely[i] = i < 12 ? 0 : 2.6f * sinf((i - 12) * 0.075f);
  air_data = { true, mock_now, 2, 16.8f, 21.1f, 36.3f, 4.3f, 2.1f, 290, 3.2f };
  pollen_data.valid = true;
  static const int8_t T[POLLEN_TYPES] = { 0, 3, 5, 2, 0, 6, 1, 4 };
  for (int i = 0; i < POLLEN_TYPES; i++) { pollen_data.today[i] = T[i]; pollen_data.tomorrow[i] = T[(i + 3) % POLLEN_TYPES]; }
  strcpy(pollen_data.region, "Schleswig-Holstein und Hamburg"); strcpy(pollen_data.partregion, "Geest");
  strcpy(pollen_data.last_update, "2026-12-21 11:00 Uhr");

  elbe_data = (elbe_t *)calloc(1, sizeof(elbe_t));
  elbe_t &e = *elbe_data;
  e.valid = true; e.fetched = mock_now - 600; e.forecast_run = mock_now - 7200; e.mhw_cm = 214; e.n = 336;
  strcpy(e.label, "Hamburg, St. Pauli, Elbe");
  e.t0 = mock_now / 900 * 900 - 21 * 3600;
  for (int i = 0; i < e.n; i++) {
    const float   h = (float)i / 4, v = 25 + 195 * sinf(h * 2 * (float)M_PI / 12.42f) + 150 * expf(-(h - 46) * (h - 46) / 60);
    e.meas[i] = i <= 84 ? (int16_t)(v + 6 * sinf(h)) : ELBE_NONE;
    e.fc[i]   = i >= 78 ? (int16_t)v : ELBE_NONE;
  }
  elbe_derive(&e);

  clim_begin();
  for (uint32_t t = mock_now - 365u * 86400; t <= mock_now; t += (t < mock_now - 86400 ? 1200 : 60)) {
    const float d = (float)(t % 86400) / 86400, y = (float)((t - mock_now) / 86400.0 / 365);
    const float out = 10 - 9 * cosf(y * 2 * (float)M_PI) * 1 + 4 * sinf((d - 0.35f) * 2 * (float)M_PI) + 2 * sinf(t / 200000.0f);
    clim_tick(t, 21 + 0.8f * sinf((d - 0.4f) * 2 * (float)M_PI), 46 + 6 * sinf(t / 90000.0f), NAN, out,
              78 - 12 * sinf((d - 0.35f) * 2 * (float)M_PI), 1012 + 14 * sinf(t / 260000.0f), 650 + 380 * fabsf(sinf(d * 9)));
  }
}

static bool frame(const char *path)
{
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  radar_frame = (radar_frame_t *)calloc(8, sizeof(radar_frame_t));
  uint8_t *img = (uint8_t *)malloc(SCREEN_W * SCREEN_H);
  uint16_t pal[256];
  const bool ok = fread(img, 1, SCREEN_W * SCREEN_H, f) == SCREEN_W * SCREEN_H && fread(pal, 2, 256, f) == 256;
  fclose(f);
  for (int i = 0; i < 8; i++) {
    radar_frame[i].img = img; radar_frame[i].t = mock_now / 300 * 300 - 300 + i * 300; radar_frame[i].future = i > 0;
    memcpy(radar_frame[i].pal, pal, sizeof(pal));
  }
  return ok;
}

/*----- one screen with one object that draws the page, as ui.cpp has it -------------------------*/
static std::string what;

static void page_draw(lv_event_t *ev)
{
  LvPaint p(ev);
  if (what.rfind("hourly", 0) == 0)       draw_page_hourly(p);
  else if (what.rfind("climate", 0) == 0) draw_page_climate(p);
  else if (what.rfind("air", 0) == 0)     draw_page_air(p);
  else if (what.rfind("elbe", 0) == 0)    draw_page_elbe(p);
  else if (what.rfind("radar", 0) == 0)   radar_compose(p);
  else if (what == "vent")                draw_vent_detail(p);
  else if (what == "wait")                { ow_have = false; draw_page_hourly(p); }
}

int main(int argc, char **argv)
{
  if (argc != 5) { fprintf(stderr, "see the top of pages_shot.cpp\n"); return 2; }
  what     = argv[1];
  cfg.lang = strcmp(argv[2], "en") ? LANG_DE : LANG_EN;
  fill();
  if (!frame(argv[3])) { fprintf(stderr, "no radar frame\n"); return 2; }
  hourly_48h      = what == "hourly48";
  climate_view    = what == "climate7" ? 1 : what == "climate365" ? 2 : 0;
  pollen_tomorrow = what == "air2";
  elbe_wide       = what == "elbewide";
  if (what == "vent") in_co2 = 1650;
  if (what == "radaralert") {
    ow_alert_n = 2;
    ow_alert[0] = { "Amtliche WARNUNG vor GLATTEIS", "Deutscher Wetterdienst", mock_now - 3600, mock_now + 36000 };
    ow_alert[1] = { "Amtliche WARNUNG vor WINDB\xC3\x96" "EN", "Deutscher Wetterdienst", mock_now + 7200, mock_now + 50000 };
  }
  lvp_begin();
  lv_obj_t *scr = lvu_screen();
  lvu_canvas(scr, 0, 0, SCREEN_W, SCREEN_H, page_draw, nullptr);
  lvp_render(scr, 0);
  return lvh_write_ppm(0, argv[4]);
}

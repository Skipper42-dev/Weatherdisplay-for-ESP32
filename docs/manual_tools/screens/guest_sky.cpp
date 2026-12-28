/*  A weather page and the layers of its sky for the simulation of the guests, tools/guest_sim/build.py:
 *
 *      guest_sky <weather> <de|en> <out>      <out>_page.ppm, _sky.ppm, _mul.ppm, _top.ppm
 *
 *  The weathers are the now_... of wx_shot.cpp, "hot": a day in July with 33 degrees, and those of MORE[]. */
#define main wx_main
#include "wx_shot.cpp"
#undef main

void sky_layers(const char *pre);

static void hot(void)
{
  static const struct { float lo, hi, mm; uint32_t id; } D[4] = { { 19, 34, 0, 800 }, { 21, 35, 0, 800 }, { 20, 32, 0, 801 }, { 17, 26, 7, 211 } };
  scene("storm");                          /* for its date                                    */
  mock_now += (15 * 60 + 10 - (14 * 60 + 37)) * 60;
  for (float &m : minutes) m = 0;
  ow_var.id = 800; ow_var.clouds = 3; ow_var.temperature = 33.4f; ow_var.humidity = 29; ow_var.visibility = 10000;
  ow_var.wind_speed = 3; ow_var.wind_speed_bft = calc_beaufort(3);
  bme_var.temperature = 26.3f;
  for (int i = 0; i < OW_HOURS; i++) {
    const float t = 27 + 6.5f * cosf((float)(((mock_now + mock_zone) / 3600 + i) % 24 - 15.0f) * 2 * (float)M_PI / 24);
    ow_hour[i] = { mock_now / 3600 * 3600 + i * 3600, t, 0, 0, 800, 3, 12, 0 };
  }
  for (int i = 0; i < OW_DAYS; i++) {
    ow_forecast[i].temp_min = D[i % 4].lo; ow_forecast[i].temp_max = D[i % 4].hi;
    ow_forecast[i].rain     = D[i % 4].mm; ow_forecast[i].id       = D[i % 4].id;
    ow_forecast[i].wind_speed = 3 + i % 3;
  }
}

/*  Weathers for the guests that come in rain, storm, frost, snow, fog or below a grey night sky: a scene for the date, and
 *  what is different. */
static const struct more_t { const char *name, *scene; int h, m; uint32_t id; float mm, clouds, wind, temp, sight; } MORE[] = {
  { "rain", "now_rain2", 13, 40, 501, 2.5f, 100, 6, 12, 6000 },        { "rainnight", "now_nightrain", 23, 30, 501, 2.5f, 100, 6, 11, 6000 },
  { "wind", "now_wind", 11, 20, 803, 0, 60, 15, 11, 10000 },           { "frost", "now_xmas", 12, 40, 801, 0, 20, 2.5f, -6, 10000 },
  { "snow", "now_xmas", 13, 10, 601, 2.5f, 100, 4, -2, 1000 },         { "snownight", "now_xmas", 21, 10, 601, 2.5f, 100, 4, -3, 1000 },
  { "overcastnight", "now_cloudynight", 23, 40, 804, 0, 100, 4, 7, 10000 },
  { "fog", "now_halloween", 9, 40, 741, 0, 90, 1.5f, 5, 200 },         { "fognight", "now_halloween", 23, 0, 741, 0, 90, 1.5f, 4, 200 } };
static bool more(const std::string &name)
{
  for (const more_t &w : MORE) {
    if (name != w.name) continue;
    scene(w.scene);
    mock_now = (mock_now + mock_zone) / 86400 * 86400 - mock_zone + w.h * 3600 + w.m * 60;
    for (float &m : minutes) m = w.mm;
    if (w.mm > 0) for (int i = 0; i < 4; i++) wet(i, w.mm, w.id);
    ow_var.id = w.id; ow_var.clouds = w.clouds; ow_var.temperature = w.temp; ow_var.visibility = w.sight;
    ow_var.wind_speed = w.wind; ow_var.wind_speed_bft = calc_beaufort(w.wind); ow_var.wind_dir = 247;
    for (int i = 0; i < OW_HOURS; i++) {
      ow_hour[i].dt = mock_now / 3600 * 3600 + i * 3600;
      if (w.temp < 0) { ow_hour[i].temp = w.temp - 1 + 2 * cosf(i * 0.26f); ow_hour[i].dew_point = ow_hour[i].temp - 2; }
    }
    return true;
  }
  return false;
}

int main(int argc, char **argv)
{
  if (argc < 4) { fprintf(stderr, "see the top of guest_sky.cpp\n"); return 2; }
  const std::string n = argv[1];
  cfg.lang = strcmp(argv[2], "en") ? LANG_DE : LANG_EN;
  cfg.co2_warn = 1000; cfg.co2_alarm = 2000; cfg.altitude_m = 12;
  if (n == "hot") hot(); else if (!more(n)) scene("now_" + n);
  lvp_begin();
  cfg.sky_guests = GUESTS_OFF;
  lvp_render(page_weather_lv(), 0);
  sky_layers(argv[3]);
  lvh_write_ppm(0, (std::string(argv[3]) + "_page.ppm").c_str());
  fflush(stdout);
  _Exit(0);
}

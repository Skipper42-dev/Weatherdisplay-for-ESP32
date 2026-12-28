/*  Draws the star map with the project's own src/sky.cpp and writes it as a PPM.
 *
 *      sky_shot <elements.txt> <unix time> <de|en> now  <satellite name>  <out.ppm>
 *      sky_shot <elements.txt> <unix time> <de|en> pass <number, from 0>  <out.ppm>
 *
 *  "now" selects a satellite, "pass" opens the preview of a visible ISS pass. Built and
 *  called by make_screens.py. sky.cpp is included rather than linked, so that the
 *  selection can be set without working out where to tap. */
#include <Arduino.h>
#include "ui.h"
#include "../../../src/sky.cpp"
#if defined(PANEL_ILI9488)
#include "NotoSansBold15.h"
#define SHOT_FONT NotoSansBold15
#elif defined(PANEL_RGB800)
#include "NotoSansBold20.h"
#define SHOT_FONT NotoSansBold20
#else
#include "NotoSansBold26.h"
#define SHOT_FONT NotoSansBold26
#endif

mock_cfg cfg = { 4.0f, SAT_VISUAL, "", LANG_DE };
double   latitude = 53.55, longitude = 10.0;              /* the middle of Hamburg */
uint32_t mock_now, mock_ms;
volatile bool    page_stale[7];
volatile uint8_t page_request = PAGE_WEATHER;
char     sat_msg[64];

static std::vector<Sgp4> sats;
void     sat_lock(void)   {}
void     sat_unlock(void) {}
int      sat_count(void)  { return (int)sats.size(); }
Sgp4    *sat_get(int i)   { return i >= 0 && i < (int)sats.size() ? &sats[i] : nullptr; }
uint32_t sat_generation(void) { return 1; }
Sgp4    *sat_find(uint32_t id) { for (Sgp4 &s : sats) if ((uint32_t)s.satrec.satnum == id) return &s; return nullptr; }

static void load(const char *path)
{
  FILE *f = fopen(path, "r");
  if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
  char n[130], a[130], b[130];
  sats.reserve(SAT_MAX);                                   /* the map keeps pointers */
  while ((int)sats.size() < SAT_MAX && fgets(n, 130, f) && fgets(a, 130, f) && fgets(b, 130, f)) {
    n[strcspn(n, "\r\n")] = a[strcspn(a, "\r\n")] = b[strcspn(b, "\r\n")] = 0;
    for (int k = (int)strlen(n) - 1; k >= 0 && n[k] == ' '; k--) n[k] = 0;
    sats.emplace_back();
    sats.back().site(latitude, longitude, 10.0);
    if (!sats.back().init(n, a, b)) sats.pop_back();
  }
  fclose(f);
}

int main(int argc, char **argv)
{
  if (argc != 7) { fprintf(stderr, "see the top of sky_shot.cpp\n"); return 2; }
  load(argv[1]);
  mock_now = (uint32_t)strtoul(argv[2], nullptr, 10);
  cfg.lang = strcmp(argv[3], "en") ? LANG_DE : LANG_EN;
  for (int i = 0; i < 2000; i++) sat_pass_poll(mock_now);  /* the whole search at once */

  sky_show();
  if (!strcmp(argv[4], "pass")) {
    sat_pass_list(sky_pass, &sky_pass_n, mock_now);
    const int k = atoi(argv[5]);
    if (k >= sky_pass_n) { fprintf(stderr, "only %d passes\n", sky_pass_n); return 3; }
    sky_pv = sky_pass[k];
    sky_pv_on = true;
  }
  else {
    for (int i = 0; i < sat_count(); i++)
      if (!strcmp(sat_get(i)->satName, argv[5])) { sky_sel_kind = SKY_K_SAT; sky_sel_idx = (uint8_t)i; }
    if (sky_sel_kind < 0) { fprintf(stderr, "no satellite \"%s\"\n", argv[5]); return 3; }
  }

  LvPaint s(SCREEN_W, SCREEN_H);
  s.f.load(SHOT_FONT);
  draw_sky(s);

  FILE *o = fopen(argv[6], "wb");
  if (!o) { fprintf(stderr, "cannot write %s\n", argv[6]); return 2; }
  fprintf(o, "P6 %d %d 255\n", s.W, s.H);
  for (uint16_t c : s.px) {
    const uint8_t b[3] = { (uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31) };
    fwrite(b, 1, 3, o);
  }
  fclose(o);
  return 0;
}

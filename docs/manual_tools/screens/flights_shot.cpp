/*  Draws the flights page with the project's own src/page_flights.cpp and flights.cpp and
 *  writes it as a PPM.
 *
 *      flights_shot <aircraft.json> <map.rgb> <unix time> <de|en> <call sign or -> <out.ppm>
 *
 *  The map is the PNG of the DWD, unpacked by make_screens.py. With a call sign its window
 *  is open, with a made-up airline and route. */
#include <Arduino.h>
#include "ui.h"
#include "../../../src/page_flights.cpp"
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

mock_cfg cfg = { 4.0f, SAT_BRIGHT, "", LANG_DE, 0, 300.0f };
double   latitude = 53.55, longitude = 10.0, radar_lat = 53.55, radar_lon = 10.0;   /* the middle of Hamburg */
uint32_t mock_now, mock_ms = 1000000;
volatile bool    page_stale[7];
volatile uint8_t page_request = PAGE_FLIGHTS, page_current = PAGE_FLIGHTS;
volatile bool    backlight_on = true;

static std::vector<uint8_t> map_rgb;
static flight_t all[FL_MAX];
static int      all_n;

static std::vector<uint8_t> slurp(const char *path)
{
  FILE *f = fopen(path, "rb");
  if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
  std::vector<uint8_t> b;
  for (int c; (c = fgetc(f)) != EOF; ) b.push_back((uint8_t)c);
  fclose(f);
  return b;
}

void flights_lock(void)   {}
void flights_unlock(void) {}
const uint8_t *flights_map(size_t *len) { *len = map_rgb.size(); return map_rgb.data(); }
bool radar_draw_map(LvPaint &s, const uint8_t *p, size_t, uint16_t dim)
{
  for (size_t i = 0; i < s.px.size(); i++, p += 3) s.px[i] = rgb565(p[0] * dim >> 8, p[1] * dim >> 8, p[2] * dim >> 8);
  return true;
}
void flights_get(flight_t out[FL_MAX], flights_info_t *in)
{
  memcpy(out, all, sizeof(all));
  *in = {};
  in->n = all_n; in->have = true; in->at = mock_now;
}
void flights_route(const char *cs, fl_route_t *r)
{
  *r = {};
  strlcpy(r->cs, cs, sizeof(r->cs));
  r->state = FL_ROUTE_KNOWN;
  strlcpy(r->airline, cfg.lang == LANG_EN ? "Example Air" : "Beispiel-Air", sizeof(r->airline));
  strlcpy(r->from, "Copenhagen", sizeof(r->from)); r->from_lat = 55.62f; r->from_lon = 12.65f;
  strlcpy(r->to, "Munich", sizeof(r->to));         r->to_lat   = 48.35f; r->to_lon   = 11.79f;
}

int main(int argc, char **argv)
{
  if (argc != 7) { fprintf(stderr, "see the top of flights_shot.cpp\n"); return 2; }
  const std::vector<uint8_t> json = slurp(argv[1]);
  map_rgb  = slurp(argv[2]);
  mock_now = (uint32_t)strtoul(argv[3], nullptr, 10);
  cfg.lang = strcmp(argv[4], "en") ? LANG_DE : LANG_EN;
  all_n = flights_parse((const char *)json.data(), json.size(), radar_lat, radar_lon, mock_ms, all);
  if (all_n < 1 || map_rgb.size() != (size_t)SCREEN_W * SCREEN_H * 3) { fprintf(stderr, "bad input\n"); return 3; }
  for (int i = 0; i < all_n; i++) if (!strcmp(all[i].cs, argv[5])) sel_hex = all[i].hex;

  LvPaint s(SCREEN_W, SCREEN_H);
  s.f.load(SHOT_FONT);
  draw_page_flights(s);
  if (argv[5][0] != '-' && !sel_hex) { fprintf(stderr, "no %s on the map\n", argv[5]); return 3; }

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

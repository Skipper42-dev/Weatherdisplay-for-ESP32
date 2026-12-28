/*  Draws the four aircraft symbols with the project's own draw_aircraft() from
 *  src/page_flights.cpp, side by side on the dimmed map, and writes the screen as a PPM.
 *
 *      symbols_shot <map.rgb> <out.ppm>
 *
 *  The symbols stand on a row at y = SCREEN_H / 2, at x = (2k + 1) * SCREEN_W / 8 for kind k
 *  (fl_kind_t order: jet, long-range, small, helicopter), all yellow (6 km) and flying north.
 *  make_screens.py cuts them out. */
#include <Arduino.h>
#include "ui.h"
#include "../../../src/page_flights.cpp"

mock_cfg cfg = { 4.0f, SAT_BRIGHT, "", LANG_DE, 0, 300.0f };
double   latitude = 53.55, longitude = 10.0, radar_lat = 53.55, radar_lon = 10.0;
uint32_t mock_now, mock_ms = 1000000;
volatile bool    page_stale[7];
volatile uint8_t page_request = PAGE_FLIGHTS, page_current = PAGE_FLIGHTS;
volatile bool    backlight_on = true;

void flights_lock(void)   {}
void flights_unlock(void) {}
const uint8_t *flights_map(size_t *len) { *len = 0; return nullptr; }
bool radar_draw_map(LvPaint &, const uint8_t *, size_t, uint16_t) { return false; }
void flights_get(flight_t *, flights_info_t *in) { *in = {}; }
void flights_route(const char *, fl_route_t *r) { *r = {}; }

int main(int argc, char **argv)
{
  if (argc != 3) { fprintf(stderr, "see the top of symbols_shot.cpp\n"); return 2; }
  FILE *f = fopen(argv[1], "rb");
  if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 2; }
  LvPaint s(SCREEN_W, SCREEN_H);
  std::vector<uint8_t> m((size_t)SCREEN_W * SCREEN_H * 3);
  const size_t got = fread(m.data(), 1, m.size(), f);
  fclose(f);
  if (got != m.size()) { fprintf(stderr, "bad map\n"); return 3; }
  for (size_t i = 0; i < s.px.size(); i++)        /* the page's dimmed map, as radar_draw_map() makes it */
    s.px[i] = rgb565(m[3 * i] * FL_MAP_DIM >> 8, m[3 * i + 1] * FL_MAP_DIM >> 8, m[3 * i + 2] * FL_MAP_DIM >> 8);

  flight_t fl = {};
  fl.alt_m = 6000;
  for (int k = 0; k < FL_KINDS; k++)
    draw_aircraft(s, (2 * k + 1) * SCREEN_W / 8, SCREEN_H / 2, 0.0f, (uint8_t)k, alt_colour(fl));

  FILE *o = fopen(argv[2], "wb");
  if (!o) { fprintf(stderr, "cannot write %s\n", argv[2]); return 2; }
  fprintf(o, "P6 %d %d 255\n", s.W, s.H);
  for (uint16_t c : s.px) {
    const uint8_t b[3] = { (uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31) };
    fwrite(b, 1, 3, o);
  }
  fclose(o);
  return 0;
}

/*  Draws the red band or the window of an official warning with the project's own
 *  src/nina_ui.cpp and nina.cpp and writes it as a PPM.
 *
 *      nina_shot <warning.json> <unix time> <de|en> <km|-> <more> <page> <out.ppm>
 *
 *  The warning is one of warnung.bund.de/api31/warnings/<id>.json. `km` is how far its area
 *  is away (- = none given), `more` how many other warnings there are. Page 0 is the band
 *  alone, 1 and up are the pages of the window; the number of pages goes to stdout. */
#include <Arduino.h>
#include "ui.h"
#include "../../../src/nina_ui.cpp"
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
uint32_t mock_now, mock_ms = 1000000;
volatile bool     page_stale[7];
volatile uint8_t  page_request = PAGE_WEATHER, page_current = PAGE_WEATHER;
volatile bool     sky_open = false, aurora_open = false, vent_open = false, outlook_open = false, info_open = false;
volatile uint32_t nina_gen = 1;

static nina_warn_t warn;
static int         others;
static uint32_t    closed = 0;

bool nina_top(nina_item_t *out, int *more)
{
  if (closed == warn.it.key) return false;
  *out  = warn.it;
  *more = others;
  return true;
}
bool nina_get(uint32_t key, nina_warn_t *out)
{
  if (key != warn.it.key) return false;
  *out = warn;
  return true;
}
void nina_close(uint32_t key) { closed = key; }

static std::string slurp(const char *path)
{
  FILE *f = fopen(path, "rb");
  if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
  std::string b;
  for (int c; (c = fgetc(f)) != EOF; ) b.push_back((char)c);
  fclose(f);
  return b;
}

int main(int argc, char **argv)
{
  if (argc != 8) { fprintf(stderr, "see the top of nina_shot.cpp\n"); return 2; }
  const std::string json = slurp(argv[1]);
  mock_now = (uint32_t)strtoul(argv[2], nullptr, 10);
  cfg.lang = strcmp(argv[3], "en") ? LANG_DE : LANG_EN;
  warn.it.key  = 1;
  warn.it.sent = mock_now;
  warn.dist_km = argv[4][0] == '-' ? NAN : (float)atof(argv[4]);
  others       = atoi(argv[5]);
  if (nina_detail_parse(json.data(), json.size(), cfg.lang == LANG_EN, &warn) < 0) { fprintf(stderr, "not a warning\n"); return 3; }

  LvPaint s(SCREEN_W, SCREEN_H);
  s.f.load(SHOT_FONT);
  const int want = atoi(argv[6]);
  if (!want) {
    if (!nina_draw_band(s)) return 3;
    s.H = NINA_BAND_H;                                   /* only its rows are written    */
  }
  else {
    if (!nina_tap(0) || !nina_open) return 3;
    draw_nina_detail(s);
    for (int i = 1; i < want; i++) nina_turn(1);
    draw_nina_detail(s);
    printf("page %d of %d, %d lines\n", page + 1, pages, lines);
  }

  FILE *o = fopen(argv[7], "wb");
  if (!o) { fprintf(stderr, "cannot write %s\n", argv[7]); return 2; }
  fprintf(o, "P6 %d %d 255\n", s.W, s.H);
  for (int i = 0; i < s.W * s.H; i++) {
    const uint16_t c    = s.px[i];
    const uint8_t  b[3] = { (uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31) };
    fwrite(b, 1, 3, o);
  }
  fclose(o);
  return 0;
}

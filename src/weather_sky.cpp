/*======================================================================================
 *  weather_sky - the weather now, painted behind the arc of the sun
 *
 *  Four layers, from the back:
 *
 *    sky      the clouds with haze, night and fog worked in, as a lap: its end goes over into its
 *             beginning, and the wind moves it round. Made by build() in a task of its own whenever
 *             the weather changes (some tenths of a second).
 *    ground   the sky as it is seen now, shifted by the wind, with the drops that stand still and
 *             the top layer: what a picture starts from. The next one is made on the side, a part
 *             for each picture, and takes its place as a whole, so that all clouds go on at once.
 *             Where a drop has come, gone or run, it is made anew at once.
 *    moving   rain behind the pane, running drops, flakes, leaves, stars, lightning: drawn into
 *             the page for each picture.
 *    top      the arc, sun or moon, clock and date, with their transparency. Once a minute.
 *
 *  What now and then crosses the sky is drawn with what moves (sky_guests.h).
 *
 *  With SKY_LEAN 1 (panel_geom.h) the clouds stand still, and there is memory for one picture only:
 *
 *    ground   the sky with the top layer over it, finished. build() makes it row by row, without ever
 *             holding a whole picture; lay_over() puts the arc, the clock and the date on it.
 *    seen     how much of what moves is to be seen at each pixel, and whether a drop at rest is there.
 *    moving   drawn into the page and copied to the glass in tiles of 8 x 8 pixels: only those where
 *             something was or is. Drops at rest stay in the page as they are.
 *
 *  Lengths are pixels of the 800 x 480 page, as in weather_arc.cpp, up to where pixels are set;
 *  K turns them into this panel's.
 *====================================================================================*/
#include "weather_sky.h"

#if PANEL_SKY
#include <Arduino.h>
#include <math.h>
#include "weather_parts.h"
#include "astro.h"
#include "outlook.h"
#include "guest_store.h"
#include "logring.h"
#include "test_build.h"
#include "esp_heap_caps.h"
#include "src/draw/lv_draw_private.h"
#include "src/libs/tjpgd/tjpgd.h"
#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

#if SKY_LEAN
#define FRAME_MS        83                 /* 12 pictures a second at most                */
#define TILE            8                  /* the page is drawn anew in squares of so many pixels */
#define LATE_MS         300                /* a picture that comes later than that moves no further */
#else
#define FRAME_MS        33                 /* 30 pictures a second at most                */
#define LATE_MS         150
#endif
#ifdef LVGL_TEST
#define RATE_MS         5000               /* how long the pictures are timed for the log */
#else
#define RATE_MS         30000
#endif

static const int   W = ARC_W, H = ARC_HZ;
static constexpr float K = SCREEN_H / 480.0f, PW = W / K, PH = H / K;         /* PW x PH on the page  */

/*  The pictures' size, as tools/sky/make_skies.py makes them. */
static const int   IW = SKY_IMG_W, TREE_H = SKY_TREE_H;
static const int   PAD = SKY_WIDE ? 33 : (int)(32 * K);     /* and so much wider than the page to each side */
static_assert(SKY_IMG_H == H && (SKY_LEAN ? IW == W : IW >= W + 2 * PAD), "tools/sky/make_skies.py and the page disagree");
#if !SKY_LEAN
static const int   STRIDE = (W + 31) & ~31;                                /* rows on a cache line */
/*  The wind moves the sky round and round: a lap is as wide as the page, and where it ends the picture
 *  goes over into its own beginning. The page's width once more behind it saves turning back in
 *  the middle of a row. */
static const int   LAP = W + 2, JOIN = IW - LAP;
static const int   SW = (LAP + W + 2 + 15) & ~15;
#define PARTS_MIN       2                  /* the next ground is made in so many parts ... */
#define PARTS_MAX       6                  /* ... one for each picture, then shown at once */
#define SKY_STEP        0.25f              /* pixels the clouds go on each time, about    */
#define BANDS           8                  /* fog: pictures until all of the ground is new */
#endif

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float smooth(float a, float b, float v) { v = clampf((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }
static inline float mixf(float a, float b, float t)   { return a + (b - a) * t; }

static uint32_t seed = 2463534242u;
static inline float rnd(void)              /* 0 .. 1 */
{
  seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
  return (float)(seed >> 8) * (1.0f / 16777216);
}

/*----- which sky -------------------------------------------------------------------------*/

enum { DRY, RAIN, SNOW, FOG };
enum { P_CLEAR, P_CLOUDS, P_WIND, P_RAIN, P_DOWNPOUR, P_STORM, P_SNOW, P_NIGHT, P_TREES };
static const char *const PIC[] = { "clear", "clouds", "wind", "rain", "downpour", "storm", "snow", "night", "trees" };

/*  In coarse steps, because each change makes a new sky. Compared as a whole. */
typedef struct {
  uint8_t  kind, pic;
  uint8_t  amount;                         /* 0 .. 17 sixteenths, see amount_of()         */
  uint8_t  night;                          /* 0 day .. 8 night                            */
  uint8_t  warm;                           /* 0 .. 4: the sun near the horizon            */
  uint8_t  bft;
  int8_t   side;                           /* eighths of the wind blow to the right       */
  uint8_t  spare;
  uint16_t sight;                          /* metres, in fog                              */
} look_t;

/*  mm/h to 0 .. 1: 0.3 is drizzle, 2.5 rain, 15 a downpour, and all three have to look
 *  different. */
static float amount_of(float mm)
{
  return clampf(logf(1 + mm / 0.15f) / logf(1 + 20 / 0.15f), 0, 1.05f);
}
/*  And back, for the guests: in the steps of look_t, so 2.5 is told as 2.2. */
static float rate_of(uint8_t amount)
{
  return 0.15f * (expf(amount / 16.0f * logf(1 + 20 / 0.15f)) - 1);
}

#ifdef LVGL_TEST
static int8_t test = 0;                    /* GET /api/lvtest?sky=N, 0 = the real weather */
void wsky_test(int n) { test = (int8_t)n; }

static bool look_test(look_t *l)
{
  static const look_t T[] = {
    { DRY, P_CLEAR, 0, 0, 0, 3, 5, 0, 0 },    { DRY, P_WIND, 0, 0, 0, 8, 8, 0, 0 },
    { DRY, P_CLEAR, 0, 8, 0, 3, 5, 0, 0 },    { RAIN, P_RAIN, 4, 0, 0, 3, 5, 0, 0 },
    { RAIN, P_RAIN, 9, 0, 0, 4, 5, 0, 0 },    { RAIN, P_RAIN, 15, 0, 0, 5, 5, 0, 0 },
    { RAIN, P_STORM, 12, 0, 0, 5, 5, 0, 0 },  { SNOW, P_SNOW, 4, 0, 0, 2, 5, 0, 0 },
    { SNOW, P_SNOW, 15, 0, 0, 4, 5, 0, 0 },   { FOG, P_CLOUDS, 0, 0, 0, 1, 3, 0, 200 },
    { RAIN, P_RAIN, 9, 8, 0, 4, 5, 0, 0 },    { RAIN, P_RAIN, 9, 0, 0, 9, 7, 0, 0 },
    { DRY, P_CLOUDS, 0, 0, 0, 4, 5, 0, 0 },   { DRY, P_CLEAR, 0, 0, 4, 2, 5, 0, 0 },
    { RAIN, P_RAIN, 15, 8, 0, 5, 5, 0, 0 },   { SNOW, P_SNOW, 15, 8, 0, 4, 5, 0, 0 },
    { FOG, P_CLOUDS, 0, 8, 0, 1, 3, 0, 200 }, { DRY, P_RAIN, 0, 8, 0, 3, 5, 0, 0 } };
  if (test < 1 || test > (int)(sizeof(T) / sizeof(T[0]))) return false;
  *l = T[test - 1];
  return true;
}
#endif

static bool look_now(look_t *l)
{
#ifdef LVGL_TEST
  if (look_test(l)) return true;
#endif
  const uint32_t now = (uint32_t)time(NULL);
  static float   mins[OW_MINUTES];
  ow_var_t       v;
  ow_hour_t      h = {};
  float          mm = 0;
  if (!ow_have || now < 1700000000UL || xSemaphoreTake(data_mux, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  v = ow_var;
  for (int i = 0; i < (int)ow_hour_n; i++)
    if (ow_hour[i].dt <= now && now < ow_hour[i].dt + 3600) h = ow_hour[i];
  const int mn = ow_minutes_now(mins);
  mm = outlook_rate(now, ow_hour, ow_hour_n, mins, mn);
  xSemaphoreGive(data_mux);

  const uint32_t said   = v.id ? v.id : h.id;
  const float    clouds = isnan(v.clouds) ? (said == 800 ? 0 : 60) : v.clouds;
  const bool     cold   = v.temperature < 1, storm = said >= 200 && said < 300;
  const uint32_t code   = wx_code(said, mm, cold, clouds);

  memset(l, 0, sizeof(*l));
  l->bft = (uint8_t)min<uint32_t>(v.wind_speed_bft, 12);
  /*  The page looks south: a west wind blows to the left. */
  const float to = sinf(v.wind_dir * (float)M_PI / 180);
  l->side = (int8_t)lroundf(8 * (fabsf(to) < 0.3f ? (to < 0 ? -0.3f : 0.3f) : to));

  astro_pos_t sun;
  astro_body(BODY_SUN, now, latitude, longitude, &sun);
  const float alt = (float)sun.alt;
  l->night = (uint8_t)lroundf(8 * clampf((3 - alt) / 11, 0, 1));

  if (storm && mm <= 0) l->pic = P_STORM;                  /* lightning, but nothing falls */
  else if (mm > 0 || (code >= 300 && code < 700)) {
    const bool snow = !storm && (code >= 600 && code < 700 ? !(code >= 611 && code <= 616) || cold : code >= 700 && cold);
    l->kind   = snow ? SNOW : RAIN;
    l->pic    = storm ? P_STORM : snow ? P_SNOW : P_RAIN;
    l->amount = (uint8_t)lroundf(16 * amount_of(max(mm, 0.15f)));
  }
  else if (code >= 701 && code <= 762) {
    float far = isnan(v.visibility) ? (code == 741 ? 250 : 1500) : clampf(v.visibility, 40, 5000);
    const float step = far < 200 ? 20 : far < 1000 ? 100 : 500;
    l->kind  = FOG;
    l->pic   = P_CLOUDS;
    l->sight = (uint16_t)(max(1.0f, roundf(far / step)) * step);
  }
  else {
    l->pic  = clouds >= 85 ? P_RAIN : l->bft >= 6 && clouds >= 25 ? P_WIND : clouds >= 40 ? P_CLOUDS : P_CLEAR;
    if (clouds < 85) l->warm = (uint8_t)lroundf(4 * expf(-(alt * alt) / 25));
  }
  return true;
}

/*----- memory ------------------------------------------------------------------------------*/

typedef struct { int16_t x0, y0, x1, y1; } rect_t;                 /* x1, y1 outside         */
typedef struct { float x, y, r, a, v, go, s; bool run; } drop_t;   /* on the pane            */
typedef struct { float x, y, size, light, turn; } fall_t;          /* x, y 0..1: streak, flake, leaf */
#define DROPS           900
static rect_t   *reach;                    /* DROPS: how far each of them is to be seen, see set_reach() */
static uint16_t *runs;                     /* DROPS: those that run                       */
#if SKY_LEAN
static const int LAYER_N[4] = { 400, 180, 68, 24 };                /* at most in each layer   */

static const int QW = (W + 3) / 4, QH = (H + 3) / 4;
static uint16_t *ground = NULL;            /* W x H, as the page wants its words          */
static uint16_t *under;                    /* TEXT of it, without the arc, the clock and their shadow */
static uint8_t  *seen;                     /* W x H, even: what the arc and the clock leave to see of what
                                              moves, 254 all of it; bit 0: a drop at rest is there */
static uint32_t *small;                    /* QW x QH: the sky alone, for the drops       */
static uint8_t  *in_arc;                   /* QW x QH: inside the arc                     */
static bool      shown = false;            /* there is a sky in all that                  */
#else
static const int LAYER_N[4] = { 920, 420, 160, 48 };               /* at most in each layer   */

static uint32_t *sky = NULL;               /* SW x H, 0x00RRGGBB; SKY_LEAN: not used      */
static uint16_t *ground;                   /* STRIDE x H, RGB565 in the CPU's order       */
static uint16_t *next_ground;              /* the one in work, it takes the place of `ground` */
static uint8_t  *trail;                    /* W x H: where a drop has wiped the pane      */
static uint8_t  *in_arc, *edge, *shade;    /* W x H: inside the arc; darker at its line and to the
                                              right; the same with the shadow of the clock */
static uint32_t *top;                      /* W x H, alpha and colour, multiplied already */
static uint32_t *dimmed;                   /* W x H: what is left of the sky's red, green and blue
                                              behind all that, and in the high byte top's alpha */
#endif
static drop_t   *drop;
static fall_t   *fall;

/*  Tables that are read now and then only: not worth internal memory. */
#define STARS           150
#define NX              16
#define NY              7
typedef struct { int16_t x, y; uint8_t bright; float at, speed; } star_t;
static const int GLOW_STEPS = 4;           /* for each pixel                              */
static const int GLOW_N = (int)(150 * K * GLOW_STEPS) + 2;
static float   *glow;                      /* GLOW_N: the light around the sun or the moon, by the distance */
static star_t  *star;                      /* STARS                                       */
static float   *flash_gx;                  /* W: how much the flash lights each column    */
static float  (*bank)[NY][NX];             /* two layers of noise: the banks of the fog   */

static const rect_t ALL = { 0, 0, W, H };
/*  The clock and the date, with room for their shadow. */
static const rect_t CLOCK = { (int16_t)(145 * K), (int16_t)(98 * K), (int16_t)(385 * K), (int16_t)(198 * K) };
static constexpr rect_t TEXT = { (int16_t)(112 * K), (int16_t)(100 * K), (int16_t)(418 * K), (int16_t)(226 * K) };

static look_t cur;                         /* what is shown                               */
static int    drops = 0;
#if !SKY_LEAN
static bool   all_new = true;              /* the ground has to be made from scratch      */

/*  Most of a row lies clear of the arc's line, the clock and their shadows and takes the same share of
 *  the sky, and that goes faster than pixel by pixel with `dimmed` and `top`. */
#define RUNS            16                 /* in a row at most                            */
#define RUN_MIN         32                 /* shorter ones are not worth it               */
#define SHARES          8                  /* different ones: outside the arc, inside ... */
typedef struct { int16_t end, share; } run_t;                              /* share: -1 = pixel by pixel */
typedef struct {
  run_t    run[H][RUNS];
  uint32_t share[SHARES], to[SHARES][3][256];                               /* as in `dimmed`; colours in place */
  int      shares;
} plain_t;
static plain_t *plain;
#endif

static void *psram(size_t n) { return heap_caps_aligned_calloc(64, 1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

#ifdef ESP_PLATFORM
static void half_begin(void);
#endif
static bool begin(void)
{
  static int8_t ok = -1;
  if (ok < 0) {
    const size_t n = (size_t)W * H;
#if SKY_LEAN
    ok = (ground = (uint16_t *)psram(n * 2)) && (seen = (uint8_t *)psram(n)) &&
         (under = (uint16_t *)psram((size_t)(TEXT.x1 - TEXT.x0) * (TEXT.y1 - TEXT.y0) * 2)) &&
         (small = (uint32_t *)psram((size_t)QW * QH * 4)) && (in_arc = (uint8_t *)psram((size_t)QW * QH)) &&
#else
    ok = (ground = (uint16_t *)psram((size_t)STRIDE * H * 2)) && (next_ground = (uint16_t *)psram((size_t)STRIDE * H * 2)) &&
         (plain = (plain_t *)psram(sizeof(plain_t))) &&
         (trail = (uint8_t *)psram(n)) && (in_arc = (uint8_t *)psram(n)) && (edge = (uint8_t *)psram(n)) &&
         (shade = (uint8_t *)psram(n)) && (top = (uint32_t *)psram(n * 4)) && (dimmed = (uint32_t *)psram(n * 4)) &&
#endif
         (drop = (drop_t *)psram(DROPS * sizeof(drop_t))) && (reach = (rect_t *)psram(DROPS * sizeof(rect_t))) &&
         (runs = (uint16_t *)psram(DROPS * sizeof(uint16_t))) &&
         (glow = (float *)psram(GLOW_N * sizeof(float))) && (star = (star_t *)psram(STARS * sizeof(star_t))) &&
         (flash_gx = (float *)psram(W * sizeof(float))) && (bank = (float (*)[NY][NX])psram(2 * sizeof(*bank))) &&
         (fall = (fall_t *)psram((LAYER_N[0] + LAYER_N[1] + LAYER_N[2] + LAYER_N[3]) * sizeof(fall_t)));
    if (!ok) {
#if SKY_LEAN                               /* what there is of it is for others            */
      for (void *p : { (void *)ground, (void *)seen, (void *)under, (void *)small, (void *)in_arc, (void *)drop, (void *)reach, (void *)runs,
                       (void *)glow, (void *)star, (void *)flash_gx, (void *)bank, (void *)fall }) heap_caps_free(p);
#endif
      Log.println("sky: no memory, the page stays without");
    }
    else {
      for (int k = 0; k < 2; k++)
        for (int j = 0; j < NY; j++)
          for (int i = 0; i < NX; i++) { const float s = sinf((j * NX + i + k * 131) * 91.7f + 1.3f) * 27183.13f; bank[k][j][i] = s - floorf(s); }
#ifdef ESP_PLATFORM
      half_begin();
#endif
    }
  }
  return ok;
}

/*  What stays is taken before the network is there. Taken with the first sky, in the middle of the
 *  first replies, it left the free memory in pieces, differently after each start. */
void wsky_begin(void)
{
  if (begin() && cfg.sky_guests != GUESTS_OFF) guests_begin();
}

/*----- both cores -------------------------------------------------------------------------*/

/*  Runs f(0) and f(1) side by side, the first on core 0, where nothing of the page runs otherwise.
 *  The halves must not write to the same pixels. */
static void (*half_of)(int) = NULL;
#ifdef ESP_PLATFORM
static SemaphoreHandle_t half_go = NULL, half_done = NULL;

static void half_task(void *)
{
  for (;;) {
    xSemaphoreTake(half_go, portMAX_DELAY);
    half_of(0);
    xSemaphoreGive(half_done);
  }
}

static void half_begin(void)
{
  half_go   = xSemaphoreCreateBinary();
  half_done = xSemaphoreCreateBinary();
  if (half_go && half_done && xTaskCreatePinnedToCore(half_task, "Sky half", 4096, NULL, 2, NULL, 0) == pdPASS) return;
  Log.println("sky: no second core");
  half_go = NULL;
}
#endif

static void both(void (*f)(int))
{
  half_of = f;
#ifdef ESP_PLATFORM
  if (half_go) {
    xSemaphoreGive(half_go);
    f(1);
    xSemaphoreTake(half_done, portMAX_DELAY);
    return;
  }
#endif
  f(0);
  f(1);
}

/*----- making a sky ------------------------------------------------------------------------*/

typedef struct {
  look_t     look;
  wsky_arc_t arc;
  uint8_t   *file[2];                      /* the picture, and one to mix in              */
  uint32_t   size[2];
  uint32_t  *out;                          /* NULL: it did not work                       */
  bool       again;                        /* for want of memory: worth another try       */
  uint32_t   ms;
} build_t;
enum { IDLE, WORKING, READY };
static build_t          job;
static volatile uint8_t job_state = IDLE;

typedef struct { const uint8_t *p, *end; uint32_t *out; int w, h, y0; } jpg_t;       /* y0: the row at `out` */

static size_t jpg_in(JDEC *jd, uint8_t *b, size_t n)
{
  jpg_t *j = (jpg_t *)jd->device;
  n = min(n, (size_t)(j->end - j->p));
  if (b) memcpy(b, j->p, n);
  j->p += n;
  return n;
}

static int jpg_out(JDEC *jd, void *px, JRECT *r)
{
  const jpg_t   *j = (const jpg_t *)jd->device;
  const uint8_t *s = (const uint8_t *)px;                          /* blue, green, red    */
  for (int y = r->top; y <= r->bottom; y++)
    for (int x = r->left; x <= r->right; x++, s += 3)
      if (x < j->w && y < j->h) j->out[(y - j->y0) * j->w + x] = (uint32_t)s[2] << 16 | s[1] << 8 | s[0];
  return 1;
}

/*  A box of 2 r + 1 pixels: out of focus, behind the drops. Red and blue are added up in one word; 15
 *  pixels of 255 still fit. `part` is 65536 / (2 r + 1), rounded up. */
static inline uint32_t box_out(uint32_t rb, uint32_t g, uint32_t part)
{
  return ((rb >> 16) * part & 0xFF0000) | (g * part >> 16) << 8 | (rb & 0xFFFF) * part >> 16;
}

/*  Along a row of IW, from s to d. */
static void box_row(const uint32_t *s, uint32_t *d, int r)
{
  const uint32_t part = 65536 / (2 * r + 1) + 1, RB = 0xFF00FF;
  uint32_t       rb = 0, g = 0;
  for (int i = -r; i <= r; i++) { const uint32_t c = s[max(i, 0)]; rb += c & RB; g += c >> 8 & 255; }
  for (int x = 0; x < IW; x++) {
    d[x] = box_out(rb, g, part);
    const uint32_t a = s[min(x + r + 1, IW - 1)], b = s[max(x - r, 0)];
    rb += (a & RB) - (b & RB);
    g  += (a >> 8 & 255) - (b >> 8 & 255);
  }
}

#if !SKY_LEAN
static bool decode(const uint8_t *file, uint32_t size, uint32_t *out, int w, int h)
{
  static const size_t POOL = 5120;
  JDEC  jd;
  jpg_t j = { file, file + size, out, w, h, 0 };
  void *pool = malloc(POOL);
  const bool ok = pool && jd_prepare(&jd, jpg_in, pool, POOL, &j) == JDR_OK && jd.width == w && jd.height == h &&
                  jd_decomp(&jd, jpg_out, 0) == JDR_OK;
  free(pool);
  return ok;
}

/*  That box twice each way. */
static void blur_sky(uint32_t *px, uint32_t *t, uint32_t *sums, int r)
{
  const uint32_t part = 65536 / (2 * r + 1) + 1, RB = 0xFF00FF;
  for (int pass = 0; pass < 2; pass++) {
    for (int y = 0; y < H; y++) box_row(px + y * IW, t + y * IW, r);
    uint32_t *rb = sums, *g = sums + IW;
    memset(sums, 0, 2 * IW * sizeof(*sums));
    for (int i = -r; i <= r; i++) {
      const uint32_t *s = t + max(i, 0) * IW;
      for (int x = 0; x < IW; x++) { rb[x] += s[x] & RB; g[x] += s[x] >> 8 & 255; }
    }
    for (int y = 0; y < H; y++) {
      const uint32_t *a = t + min(y + r + 1, H - 1) * IW, *b = t + max(y - r, 0) * IW;
      uint32_t       *d = px + y * IW;
      for (int x = 0; x < IW; x++) {
        d[x] = box_out(rb[x], g[x], part);
        rb[x] += (a[x] & RB) - (b[x] & RB);
        g[x]  += (a[x] >> 8 & 255) - (b[x] >> 8 & 255);
      }
    }
  }
}
#endif

/*  How far the rain is blown sideways for each pixel down. */
static float slope(const look_t &l)
{
  return l.side / 8.0f * tanf(clampf(0.33f * powf(l.bft, 1.5f) / 9, 0, 0.78f));
}

static uint8_t mix_pic(const look_t &l)    /* the second picture, P_TREES + 1: none      */
{
  if (l.kind == FOG) return P_TREES;
  if (l.pic == P_RAIN && l.kind == RAIN && l.amount > 7) return P_DOWNPOUR;
  if (l.pic == P_CLEAR && l.night) return P_NIGHT;
  return P_TREES + 1;
}

/*  The rows y0 .. y1 - 1, of which the first is at px; so for the second picture, but the trees
 *  begin at their own first row. Colours are 0 .. 255. The night dims the day's picture to a bluish
 *  rest of the light. */
static void build_sky(const look_t &l, uint32_t *px, const uint32_t *px2, float *line, int y0, int y1)
{
  static const float NIGHT[3] = { 0.15f, 0.19f, 0.33f }, NIGHT_SNOW[3] = { 0.24f, 0.28f, 0.42f };
  static const float HAZE[4][3] = { { 150, 158, 166 }, { 92, 92, 112 }, { 166, 176, 196 }, { 26, 32, 50 } };
  static const float WARM[3] = { 255, 158, 92 };

  const float am = l.amount / 16.0f, n = l.night / 8.0f, tan = slope(l);
  const bool  rain = l.kind == RAIN, snow = l.kind == SNOW, clear = l.pic == P_CLEAR;
  const float lum  = rain ? 1.22f - 0.60f * am : snow ? 1.05f + 0.1f * am : l.pic == P_RAIN ? 1.22f : 1;
  const float k    = rain ? 0.04f + 0.62f * am * am : snow ? 0.05f + 0.95f * am * am : 0;
  const float two  = !px2 ? 0 : clear ? n : 0.86f * smooth(0.45f, 0.9f, am);
  const float one  = !px2 ? 1 : clear ? 1 - n : 1 - smooth(0.45f, 0.9f, am);
  const float warm = l.warm / 4.0f * 0.62f * (1 - 0.6f * n);
  float night[3], haze[3], curtain[16];
  for (int c = 0; c < 3; c++) {
    night[c] = mixf(1, (snow ? NIGHT_SNOW : NIGHT)[c], n);
    haze[c]  = mixf(HAZE[snow ? 2 : l.pic == P_STORM ? 1 : 0][c] * (rain ? lum : 1), HAZE[3][c] * (snow ? 2 : 1), n);
  }
  for (int i = 0; i < 16; i++) { const float s = sinf(i * 127.1f + 3.3f) * 43758.5453f; curtain[i] = s - floorf(s); }

  /*  Fog: the grey a thing at the distance D (metres) keeps of its own colour; the three rows of
   *  trees stand at 35, 110 and 260 m. */
  static const float D[3] = { 35, 110, 260 };
  const float V = l.sight;
  float see[3] = { 0, 0, 0 };
  if (l.kind == FOG) for (int c = 0; c < 3; c++) see[c] = expf(-2.2f * D[c] / V) / 255;

  for (int y = y0; y < y1; y++) {
    const float down = (float)y / H;
    uint32_t   *p    = px + (y - y0) * IW;
    if (l.kind == FOG) {
      const float e = 1 - down, F = 138 + 20 * e, thick = 1.5f * min(1.0f, 1500 / V);
      const float base = clampf(1 - expf(-(thick + 3.2f * sqrtf(150 / V)) * (1.2f - 0.62f * e)), 0, 1);
      const uint32_t *t = y >= H - TREE_H ? px2 + (y - max(y0, H - TREE_H)) * IW : NULL;
      for (int x = 0; x < IW; x++) {
        const uint32_t s = p[x];
        const float    g = ((s >> 16) * 0.30f + (s >> 8 & 255) * 0.59f + (s & 255) * 0.11f) * 0.72f + 26;
        float          v = g + (F - g) * base;
        if (t && t[x]) {
          v -= (t[x] & 255) * see[2] * (v - 64);
          v -= (t[x] >> 8 & 255) * see[1] * (v - 52);
          v -= (t[x] >> 16) * see[0] * (v - 40);
        }
        p[x] = (uint32_t)(v * 0.985f * night[0]) << 16 | (uint32_t)(v * night[1]) << 8 | (uint32_t)(v * 1.022f * night[2]);
      }
      continue;
    }
    /*  Rain and snow veil the clouds, in curtains and more towards the horizon; near sunrise and
     *  sunset the horizon glows. */
    const float  low = powf(down, 1.4f), glow = warm * powf(down, 2.2f);
    const float *veil = haze;
    if (k > 0)
      for (int x = 0; x < IW; x++) {
        const float u = clampf((x - (y - H / 2) * tan) / IW * 12 + 1, 0, 14.99f);
        const int   i = (int)u;
        line[x] = clampf(k * low * (0.6f + 0.8f * mixf(curtain[i], curtain[i + 1], u - i)) + k * (snow ? 0.55f : 0.22f), 0, 0.93f);
      }
    else {
      veil = WARM;
      for (int x = 0; x < IW; x++) line[x] = glow;
    }
    const uint32_t *q = px2 ? px2 + (y - y0) * IW : NULL;
    for (int x = 0; x < IW; x++) {
      const uint32_t s = p[x], t = q ? q[x] : 0;
      const float    v = line[x];
      uint32_t       o = 0;
      for (int c = 0; c < 3; c++) {
        const int sh = 16 - 8 * c;
        float     f  = (s >> sh & 255) * one * lum * night[c] + (t >> sh & 255) * two * (clear ? 1 : lum * night[c]);
        f += (veil[c] - f) * v;
        if (rain) f = f * 1.03f + 7;       /* a little mist on the pane                   */
        o |= (uint32_t)clampf(f, 0, 255) << sh;
      }
      p[x] = o;
    }
  }
}

static void drop_files(build_t *b)
{
  for (uint8_t *&f : b->file) { heap_caps_free(f); f = NULL; }
}

#if SKY_LEAN
static bool build_rows(build_t *b);
static void build(build_t *b)
{
  const uint32_t t0 = millis();
  b->out = build_rows(b) ? small : NULL;
  drop_files(b);
  b->ms = millis() - t0;
}
#else
/*  The finished picture as a lap. Fog stands still, and trees must not run into each other. */
static uint32_t *make_lap(const uint32_t *px, bool still)
{
  uint32_t *o = (uint32_t *)psram((size_t)SW * H * 4);
  if (!o) return NULL;
  const uint32_t RB = 0xFF00FF, G = 0xFF00;
  for (int y = 0; y < H; y++) {
    const uint32_t *s = px + y * IW;
    uint32_t       *d = o + y * SW;
    memcpy(d, s, (size_t)(still ? IW : LAP) * 4);
    if (still) continue;
    for (int x = 0; x < JOIN; x++) {
      const uint32_t w = (uint32_t)lroundf(256 * smooth(0, JOIN, x)), v = 256 - w, a = s[x], b = s[LAP + x];
      d[x] = (((a & RB) * w + (b & RB) * v) >> 8 & RB) | (((a & G) * w + (b & G) * v) >> 8 & G);
    }
    memcpy(d + LAP, d, (size_t)(SW - LAP) * 4);
  }
  return o;
}

static void build(build_t *b)
{
  const uint32_t t0 = millis();
  const look_t  &l  = b->look;
  uint32_t *px  = (uint32_t *)psram((size_t)IW * H * 4), *px2 = (uint32_t *)psram((size_t)IW * H * 4);
  uint32_t *sums = (uint32_t *)malloc(2 * IW * 4);
  const bool ok = px && px2 && sums && decode(b->file[0], b->size[0], px, IW, H) &&
                  (!b->file[1] || decode(b->file[1], b->size[1], px2, IW, l.kind == FOG ? TREE_H : H));
  if (ok) build_sky(l, px, b->file[1] ? px2 : NULL, (float *)sums, 0, H);
  if (ok && l.kind == RAIN) blur_sky(px, px2, sums, (int)lroundf((1 + 4.5f * l.amount / 16) * K));
  heap_caps_free(px2);
  free(sums);
  drop_files(b);
  b->out = ok ? make_lap(px, l.kind == FOG) : NULL;
  heap_caps_free(px);
  b->ms = millis() - t0;
}
#endif

/*  A file whole. In ui_task, not in the one that builds: an update of the filesystem waits for
 *  ui_task to have none open. */
static bool no_room = false;               /* the last one is there, only the memory for it not */

static uint8_t *load(const char *name, uint32_t *size)
{
  char         path[64];
  lv_fs_file_t f;
  uint32_t     n = 0;
  snprintf(path, sizeof(path), "L:%s/sky/%s.jpg", PIX_DIR, name);
  if (lv_fs_open(&f, path, LV_FS_MODE_RD) != LV_FS_RES_OK) return NULL;
  uint8_t *b = NULL;
  if (lv_fs_seek(&f, 0, LV_FS_SEEK_END) == LV_FS_RES_OK && lv_fs_tell(&f, size) == LV_FS_RES_OK && *size &&
      lv_fs_seek(&f, 0, LV_FS_SEEK_SET) == LV_FS_RES_OK && !(no_room = !(b = (uint8_t *)psram(*size))) &&
      (lv_fs_read(&f, b, *size, &n) != LV_FS_RES_OK || n != *size)) { heap_caps_free(b); b = NULL; }
  lv_fs_close(&f);
  return b;
}

#ifdef ESP_PLATFORM
static void build_task(void *)
{
  build(&job);
  __sync_synchronize();
  job_state = READY;
  vTaskDelete(NULL);
}
#endif

/*  Starts on another sky, one at a time. False if a picture is missing: then there will be none. */
static bool build_start(const look_t &l, const wsky_arc_t &a)
{
  const uint8_t second = mix_pic(l);
  job = {};
  no_room     = false;
  job.look    = l;
  job.arc     = a;
  job.file[0] = load(PIC[l.pic], &job.size[0]);
  if (job.file[0] && second <= P_TREES) job.file[1] = load(PIC[second], &job.size[1]);
  if (!job.file[0] || (second <= P_TREES && !job.file[1])) {
    drop_files(&job);
    return false;
  }
  job_state = WORKING;
#ifdef ESP_PLATFORM
  /*  Core 0, where nothing of the page runs, and behind everything else there. */
  if (xTaskCreatePinnedToCore(build_task, "Sky", 6144, NULL, 1, NULL, 0) == pdPASS) return true;
  Log.println("sky: no task");
  drop_files(&job);
  job_state = IDLE;
#else
  build(&job);
  job_state = READY;
#endif
  return true;
}

/*----- the arc's shape, and what stands before the sky -----------------------------------------*/

#if !SKY_LEAN
/*  Once for each height of the arc. Inside it the sky is darker, so that the clock can be read. */
static void shape(int ry)
{
  const float rx = ARC_RX, soft = 12 * K, near = 7 * K;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      const float dx = x - ARC_CX, dy = ARC_HZ - y, u = dx / rx, v = dy / ry, q = sqrtf(u * u + v * v);
      const float s = (1 - q) * ry, fade = 1 - smooth(W - 1 - SKY_FADE, W - 1, x);
      float       e = 1;
      if (fabsf(s) < 3 * near) {
        const float a = u / rx, b = v / ry, d = fabsf(q - 1) * q / max(sqrtf(a * a + b * b), 1e-6f);
        e = 1 - 0.35f * clampf(1 - d / near, 0, 1);
      }
      in_arc[y * W + x] = (uint8_t)(255 * smooth(-soft, soft, s));
      edge[y * W + x]   = (uint8_t)(255 * e * fade);
    }
}
#endif

/*  `r` of what `paint` draws, on a plain ground, into a buffer of its own. */
static void capture(uint16_t *b, const rect_t &r, uint16_t ground_col, void (*paint)(LvPaint &))
{
  const int     w = r.x1 - r.x0, h = r.y1 - r.y0;
  lv_draw_buf_t buf;
  lv_layer_t    layer;
  for (int i = 0; i < w * h; i++) b[i] = ground_col;
  if (lv_draw_buf_init(&buf, w, h, LVP_COLOR_FORMAT, w * 2, b, (uint32_t)w * h * 2) != LV_RESULT_OK) return;
  lv_layer_init(&layer);
  layer.draw_buf      = &buf;
  layer.color_format  = LVP_COLOR_FORMAT;
  layer.buf_area      = { r.x0, r.y0, r.x1 - 1, r.y1 - 1 };
  layer._clip_area    = layer.buf_area;
  layer.phy_clip_area = layer.buf_area;
  layer.display       = lv_display_get_default();
  LvPaint p(&layer);
  paint(p);
  layer.all_tasks_added = true;
  for (int guard = 0; layer.draw_task_head && guard < 1000; guard++) {      /* the text          */
    lv_draw_dispatch_wait_for_request();
    lv_draw_dispatch_layer(layer.display, &layer);
  }
}

/*  Of what is drawn once on black and once on white: what the two differ by is what the ground shines
 *  through with, the rest covers it. 0 .. 255. */
static inline int cover_of(uint16_t black, uint16_t white)
{
  if (!black && white == 0xFFFF) return 0;
  const int c = lvp_word(black), d = lvp_word(white);
  const int through = min(max((d >> 11) - (c >> 11) + (d >> 5 & 63) - (c >> 5 & 63) + (d & 31) - (c & 31), 0), 125);
  return 255 - through * 255 / 125;
}

/*  0x00RRGGBB of a page's word. */
static inline uint32_t rgb_of(uint16_t word)
{
  const uint32_t c = lvp_word(word);
  return ((c >> 8 & 0xF8) | c >> 13) << 16 | ((c >> 3 & 0xFC) | (c >> 9 & 3)) << 8 | (c << 3 & 0xF8) | (c >> 2 & 7);
}

/*  A line of n, `step` apart, softened by a box of 2 r + 1. */
static void blur_line(const uint8_t *s, uint8_t *d, int n, int r, int step = 1)
{
  const uint32_t part = 65536 / (2 * r + 1);
  uint32_t       sum = 0;
  for (int i = 0; i < r; i++) sum += s[min(i, n - 1) * step];
  for (int i = 0; i < n; i++) {
    if (i + r < n) sum += s[(i + r) * step];
    d[i * step] = (uint8_t)(sum * part >> 16);
    if (i - r >= 0) sum -= s[(i - r) * step];
  }
}

#if !SKY_LEAN
/*  `a` w x h, softened by such boxes, `passes` times each way. */
static void blur8(uint8_t *a, uint8_t *t, int w, int h, int r, int passes)
{
  while (passes--) {
    for (int y = 0; y < h; y++) blur_line(a + y * w, t + y * w, w, r);
    for (int x = 0; x < w; x++) blur_line(t + x, a + x, h, r, w);
  }
}
#endif

/*  The light around the sun or the moon: in rain and fog little of the sun is left; the moon keeps
 *  its picture. */
static float glow_far, glow_col[3];

static void set_glow(uint8_t body, const look_t &l)
{
  const bool  moon = body == WSKY_MOON, fog = l.kind == FOG;
  const float strong = l.pic == P_CLEAR ? 1 : l.pic == P_STORM ? 0.35f : l.pic >= P_RAIN ? 0.5f : 0.95f;
  const float low = l.warm / 4.0f;
  glow_far    = (body == WSKY_NONE ? 0 : fog || moon ? 90 : strong > 0.9f ? 150 : 80) * K;
  glow_col[0] = moon ? 158 : fog ? 219 : 255;
  glow_col[1] = moon ? 178 : fog ? 219 : 247 - 30 * low;
  glow_col[2] = moon ? 235 : fog ? 214 : 224 - 70 * low;
  for (int i = 0; i < GLOW_N; i++) {
    const float q = i / (GLOW_STEPS * K);
    float       g;
    if (moon)     g = q < 37 ? 0 : 0.30f * (expf(-q / 42) - 0.117f);
    else if (fog) g = 0.42f * clampf(9.5f - q, 0, 1) + 0.16f * (expf(-q / 26) - 0.031f);
    else {
      g = q < 80 ? expf(-(q * q) / 121) + 0.55f * (expf(-q / 24) - 0.036f) : 0;
      if (strong > 0.9f) g += 0.22f * (expf(-q / 70) - 0.117f);
      g *= strong * 1.05f;
    }
    glow[i] = clampf(g, 0, 1);
  }
}

/*  How much of the light it is at x, y. */
static float glow_at(const wsky_arc_t &a, int x, int y)
{
  const float dx = x - a.x, dy = y - a.y;
  if (fabsf(dx) >= glow_far || fabsf(dy) >= glow_far) return 0;
  const float q = sqrtf(dx * dx + dy * dy);
  if (q >= glow_far) return 0;
  const float right = x < W - 1 - 16 * K ? 1 : 1 - smooth(W - 1 - 16 * K, W - 1, x);
  return glow[(int)(q * GLOW_STEPS + 0.5f)] * right;
}

#if !SKY_LEAN
/*  The rectangle r of all that stands before the sky. */
static bool make_top(const wsky_arc_t &a, const rect_t &r, void (*paint)(LvPaint &))
{
  const int w = r.x1 - r.x0, h = r.y1 - r.y0;
  uint16_t *black = (uint16_t *)psram((size_t)w * h * 4), *white = black + w * h;
  if (!black) return false;
  capture(black, r, 0x0000, paint);
  capture(white, r, 0xFFFF, paint);
  for (int y = r.y0; y < r.y1; y++) {
    const uint16_t *b = black + (y - r.y0) * w, *q = white + (y - r.y0) * w;
    uint32_t       *o = top + y * W + r.x0;
    for (int x = 0; x < w; x++) o[x] = (uint32_t)cover_of(b[x], q[x]) << 24 | rgb_of(b[x]);
  }
  heap_caps_free(black);
  return true;
}

/*  The clock and the date throw a wide shadow and a narrow one: here within r, whose outer `margin`
 *  pixels only cast. Before the glow, which throws none. */
static bool make_shadow(const rect_t &r, int margin)
{
  const int w = r.x1 - r.x0, h = r.y1 - r.y0;
  uint8_t  *s = (uint8_t *)psram((size_t)w * h * 3), *s2 = s + w * h, *t = s2 + w * h;
  if (!s) return false;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) s[y * w + x] = s2[y * w + x] = (uint8_t)(top[(y + r.y0) * W + x + r.x0] >> 24);
  blur8(s, t, w, h, 6, 3);
  blur8(s2, t, w, h, 2, 2);
  for (int y = 1 + margin; y < h - margin; y++)
    for (int x = 1 + margin; x < w - margin; x++) {
      const int i = (y + r.y0) * W + x + r.x0, wide = min(s[y * w + x] * 282 >> 8, 140), close = min(s2[(y - 1) * w + x - 1] * 333 >> 8, 255);
      shade[i] = (uint8_t)(edge[i] * (255 - wide) * (1020 - 3 * close) / (255 * 1020));
    }
  heap_caps_free(s);
  return true;
}

static void add_glow(const wsky_arc_t &a, const rect_t &r)
{
  const int far = (int)glow_far;
  for (int y = max<int>(r.y0, a.y - far); y < min<int>(r.y1, a.y + far); y++)
    for (int x = max<int>(r.x0, a.x - far); x < min<int>(r.x1, a.x + far); x++) {
      const float g = glow_at(a, x, y);
      if (g <= 0) continue;
      uint32_t &o = top[y * W + x];
      uint32_t  n = (uint32_t)((o >> 24) * (1 - g) + 255 * g + 0.5f) << 24;
      for (int c = 0; c < 3; c++) n |= (uint32_t)((o >> (16 - 8 * c) & 255) * (1 - g) + glow_col[c] * g + 0.5f) << (16 - 8 * c);
      o = n;
    }
}
#endif

/*----- the ground ----------------------------------------------------------------------------*/

#if !SKY_LEAN
/*  How far the wind has moved the sky, to the right, and from it the first of the three pixels that make
 *  the page's first, with their weights in 256ths. Three and not two: a sky between two pixels is as
 *  sharp as one that stands on them, else all of it would pulse as it goes. */
static float travel = 0;
typedef struct { int at; uint32_t w[3]; } lap_t;
static lap_t        lap = { PAD, { 0, 256, 0 } }, next_lap;             /* of `ground` and of `next_ground` */
static const lap_t *with = &lap;           /* the one that is being drawn with ...        */
static uint16_t    *into;                  /* ... and where to                            */
static int          part = 0;              /* so many parts of `next_ground` are made     */

static void draw_into(bool next)
{
  with = next ? &next_lap : &lap;
  into = next ? next_ground : ground;
}

static void set_lap(lap_t &l)
{
  if (cur.kind == FOG || travel == 0) {
    l = { (cur.kind == FOG ? PAD : JOIN) - 1, { 0, 256, 0 } };
    return;
  }
  const float u = JOIN - travel, i = floorf(u + 0.5f), d = u - i;
  l.at   = ((int)i - 1 + 2 * LAP) % LAP;
  l.w[0] = (uint32_t)lroundf(128 * (0.5f - d) * (0.5f - d));
  l.w[2] = (uint32_t)lroundf(128 * (0.5f + d) * (0.5f + d));
  l.w[1] = 256 - l.w[0] - l.w[2];
}

static inline uint32_t sky_at(int x, int y) { return sky[y * SW + with->at + 1 + x]; }       /* to the pixel */

#else
static inline uint32_t sky_at(int x, int y) { return small[(y >> 2) * QW + (x >> 2)]; }
#endif

/*  How the picture is seen through the arc's darker inside: 256ths of each colour. */
static uint16_t tint[3];
static void set_tint(const look_t &l, uint16_t out[3])
{
  static const uint8_t TINT[P_NIGHT + 1][3] = { { 92, 118, 169 }, { 82, 108, 154 }, { 82, 108, 148 }, { 113, 133, 169 },
                                                { 113, 133, 169 }, { 154, 159, 192 }, { 133, 148, 184 }, { 230, 230, 243 } };
  static const uint8_t TINT_FOG[3] = { 102, 115, 133 };
  /*  At night it is dark enough for the clock without. */
  for (int c = 0; c < 3; c++) out[c] = (uint16_t)mixf((l.kind == FOG ? TINT_FOG : TINT[l.pic])[c], TINT[P_NIGHT][c], l.night / 8.0f);
}
#if SKY_LEAN
static inline int arc_at(int x, int y) { return in_arc[(y >> 2) * QW + (x >> 2)]; }
#else
static inline int arc_at(int x, int y) { return in_arc[y * W + x]; }
static inline void dim(int i, int m[3])
{
  const int in = in_arc[i], sh = shade[i] + (shade[i] >> 7);
  for (int c = 0; c < 3; c++) m[c] = (256 - (in * (256 - tint[c]) >> 8)) * sh >> 8;
}
#endif

/*  RGB565 has 32 steps of red and blue: a 4 x 4 pattern mixes neighbouring ones. */
static const uint16_t BAYER[4][4] = { { 0, 2048, 512, 2560 }, { 3072, 1024, 3584, 1536 },
                                      { 768, 2816, 256, 2304 }, { 3840, 1792, 3328, 1280 } };
static inline uint16_t pack(uint32_t r, uint32_t g, uint32_t b, int x, int y)
{
  const uint32_t d = BAYER[y & 3][x & 3];
  return (uint16_t)((r * 498 + d) >> 12 << 11 | (g * 1012 + d) >> 12 << 5 | (b * 498 + d) >> 12);
}

/*----- a drop on the pane: a small lens that shows the sky upside down --------------------------*/

static float light[3];                     /* the colour of drops, streaks and flakes     */
static float gleam = 1;                    /* more of it where the sky is dark            */

/*  `a` of 256 parts of a colour over what is there, dimmed like the sky and hidden by the arc and
 *  the clock; `keep` of 256 parts of `a` is taken from what is there. In the steps of the buffer,
 *  so that nothing changes where nothing is added. */
#if SKY_LEAN
static uint8_t arc_tint[3][33];            /* 256ths less one, by arc_at() in steps of 8   */
template <bool DROP> static inline void blend_(const lvp_raw_t &p, int x, int y, int r, int g, int b, int a, int keep)
{
  const uint32_t is = seen[y * W + x];
  if (!DROP && (is & 1)) return;           /* behind a drop                               */
  uint16_t      *o = p.px + y * p.stride + x;
  const int      in = (arc_at(x, y) + 1) >> 3, n = a * (int)((is & 254) + (is >> 7) * 2) >> 8;
  const uint32_t c = p.swap ? (uint16_t)(*o >> 8 | *o << 8) : *o;
  const int      k = 256 - (n * keep >> 8), d = BAYER[y & 3][x & 3] >> 4;
  const int      R = (int)(c >> 11) * k + ((r * 31 * arc_tint[0][in] >> 8) * n >> 8) + d,
                 G = (int)(c >> 5 & 63) * k + ((g * 63 * arc_tint[1][in] >> 8) * n >> 8) + d,
                 B = (int)(c & 31) * k + ((b * 31 * arc_tint[2][in] >> 8) * n >> 8) + d;
  const uint32_t q = min(R >> 8, 31) << 11 | min(G >> 8, 63) << 5 | min(B >> 8, 31);
  *o = (uint16_t)(p.swap ? q >> 8 | q << 8 : q);
}
static inline void blend(const lvp_raw_t &p, int x, int y, int r, int g, int b, int a, int keep) { blend_<false>(p, x, y, r, g, b, a, keep); }
static inline void blend_drop(const lvp_raw_t &p, int x, int y, int r, int g, int b, int a, bool rests)
{
  blend_<true>(p, x, y, r, g, b, a, 256);
  if (rests) seen[y * W + x] |= 1;
}
#else
static inline void blend(const lvp_raw_t &p, int x, int y, int r, int g, int b, int a, int keep)
{
  uint16_t      *o = p.px + y * p.stride + x;
  const uint32_t m = dimmed[y * W + x], A = m >> 24, c = p.swap ? (uint16_t)(*o >> 8 | *o << 8) : *o;
  const int      k = 256 - ((a * (int)(256 - A - (A >> 7)) >> 8) * keep >> 8), d = BAYER[y & 3][x & 3] >> 4;
  const int      R = (int)(c >> 11) * k + ((r * 31 * (int)(m >> 16 & 255) >> 8) * a >> 8) + d,
                 G = (int)(c >> 5 & 63) * k + ((g * 63 * (int)(m >> 8 & 255) >> 8) * a >> 8) + d,
                 B = (int)(c & 31) * k + ((b * 31 * (int)(m & 255) >> 8) * a >> 8) + d;
  const uint32_t n = min(R >> 8, 31) << 11 | min(G >> 8, 63) << 5 | min(B >> 8, 31);
  *o = (uint16_t)(p.swap ? n >> 8 | n << 8 : n);
}
static inline void blend_drop(const lvp_raw_t &p, int x, int y, int r, int g, int b, int a, bool) { blend(p, x, y, r, g, b, a, 256); }
#endif

/*----- guests: the shapes of sky_guests.cpp ----------------------------------------------------*/

static wsky_arc_t drawn;                   /* what stands before the sky now              */

/*  How much of what flies behind the clouds is to be seen at x, y: 256ths. By day where the sky is
 *  blue, at night where it is dark. */
static int behind(int x, int y)
{
#if SKY_LEAN                               /* between the points of `small`, no squares    */
  const int       X = max(2 * x - 3, 0), Y = max(2 * y - 3, 0), i = min(X >> 3, QW - 2), j = min(Y >> 3, QH - 2);
  const int       u = min(X - i * 8, 8), v = min(Y - j * 8, 8);
  const uint32_t *s = small + j * QW + i, *t2 = s + QW, RB = 0xFF00FF, G = 0xFF00;
  const uint32_t  w[4] = { (uint32_t)((8 - u) * (8 - v)), (uint32_t)(u * (8 - v)), (uint32_t)((8 - u) * v), (uint32_t)(u * v) };
  const uint32_t  q = (((s[0] & RB) * w[0] + (s[1] & RB) * w[1] + (t2[0] & RB) * w[2] + (t2[1] & RB) * w[3]) >> 6 & RB) |
                      (((s[0] & G) * w[0] + (s[1] & G) * w[1] + (t2[0] & G) * w[2] + (t2[1] & G) * w[3]) >> 6 & G);
#else
  const uint32_t q = sky_at(x, y);
#endif
  const int      r = q >> 16, g = q >> 8 & 255, b = q & 255;
  if (cur.night > 4) return min(max(256 - ((r + g + b) * 1092 >> 8) + 410, 0), 256);
  const int t = min(max(b - r - 12 + cur.warm * 14, 0), 40) * 256 / 40;        /* the evening is less blue */
  return t * t * (768 - 2 * t) >> 16;
}

/*  How much of the sky the arc and the clock leave there, 0 .. 255 of each colour. */
#if SKY_LEAN
static inline uint32_t left_at(int x, int y, int m[3])
{
  const int is = seen[y * W + x], in = (arc_at(x, y) + 1) >> 3, open = (is & 254) + (is >> 7) * 2;
  for (int c = 0; c < 3; c++) m[c] = arc_tint[c][in] * open >> 8;
  return open;
}
#else
static inline uint32_t left_at(int x, int y, int m[3])
{
  const uint32_t q = dimmed[y * W + x], A = q >> 24;
  m[0] = q >> 16 & 255;
  m[1] = q >> 8 & 255;
  m[2] = q & 255;
  return 256 - A - (A >> 7);
}
#endif

/*  They are darkened less than the sky inside the arc: 255 (m / 255)^0.42. */
static uint8_t lift[256];

/*  All shapes. `only`: the tiles of this row that are drawn anew, NULL = all. In the others the parts of
 *  something wide stand already. */
static void draw_shapes(const lvp_raw_t &p, const uint8_t *only)
{
  const shape_t *s;
  uint32_t       run[SHAPE_RUN];
  const float    disc = 38.5f * K;         /* the moon's                                  */
  for (int n = guests_shapes(&s, NULL); n > 0; n--, s++) {
    if (s->y1 < p.y0 || s->y0 > p.y1 || s->x1 < p.x0 || s->x0 > p.x1) continue;
    const int  xa = max<int>(p.x0, s->x0), xb = min<int>(p.x1, s->x1);
    const bool front = (s->flags & SHF_FRONT) && drawn.body == WSKY_MOON;
    for (int y = max<int>(p.y0, s->y0); y <= min<int>(p.y1, s->y1); y++)
      for (int x0 = xa, x1; x0 <= xb; x0 = x1 + 1) {
        x1 = min(x0 + SHAPE_RUN - 1, xb);
#if SKY_LEAN
        if (only && (s->flags & SHF_PART)) {
          int i = x0 / TILE;
          if (!only[i]) { x1 = i * TILE + TILE - 1; continue; }
          while (i < x1 / TILE && only[i + 1]) i++;
          x1 = min(x1, i * TILE + TILE - 1);
        }
#endif
        if (!shape_row(*s, y, x0, x1, run)) continue;
        int last_x = -1, far = 0;
        for (int x = x0; x <= x1; x++) {
          const uint32_t c = run[x - x0];
          int            a = c >> 24, m[3];
          if (!a) continue;
#if SKY_LEAN
          if (seen[y * W + x] & 1) continue;                             /* behind a drop         */
#endif
          a += a >> 7;
          if (s->flags & SHF_FAR) {        /* the same for two pixels                      */
            if (last_x != (x & ~1)) far = behind(last_x = x & ~1, y);
            a = a * far >> 8;
          }
          if (a < 2) continue;
          int open = left_at(x, y, m);
          for (int &v : m) v = lift[v];
          if (front) {                     /* before the moon only an outline             */
            const float dx = x + 0.5f - drawn.x, dy = y + 0.5f - drawn.y, dd = dx * dx + dy * dy;
            if (dd < disc * disc) {
              const int e = (int)(256 * min(disc - sqrtf(dd), 1.0f));
              open += (256 - open) * e >> 8;
              for (int &v : m) v += (77 - v) * e >> 8;
            }
          }
          uint16_t      *o = p.px + y * p.stride + x;
          const uint32_t w = p.swap ? (uint16_t)(*o >> 8 | *o << 8) : *o;
          const int      k = s->flags & SHF_ADD ? 256 : 256 - (a * open >> 8), d = BAYER[y & 3][x & 3] >> 4;
          const int      R = (int)(w >> 11) * k + ((int)((c >> 16 & 255) * 31 * m[0] >> 8) * a >> 8) + d,
                         G = (int)(w >> 5 & 63) * k + ((int)((c >> 8 & 255) * 63 * m[1] >> 8) * a >> 8) + d,
                         B = (int)(w & 31) * k + ((int)((c & 255) * 31 * m[2] >> 8) * a >> 8) + d;
          const uint32_t q = min(R >> 8, 31) << 11 | min(G >> 8, 63) << 5 | min(B >> 8, 31);
          *o = (uint16_t)(p.swap ? q >> 8 | q << 8 : q);
        }
      }
  }
}

/*  In fog a guest pales as a whole, not shape by shape: they would show through each other. So it is
 *  drawn as ever, and then mixed with the ground, which is all there was before it. */
static void draw_guests(const lvp_raw_t &p, const uint8_t *only)
{
  const int      see = guests_seen();
  const shape_t *s;
  draw_shapes(p, only);
  if (see > 255 || cur.kind != FOG) return;
  int x0 = p.x1 + 1, x1 = p.x0 - 1;
  for (int n = guests_shapes(&s, NULL); n > 0; n--, s++) {
    if (s->y1 < p.y0 || s->y0 > p.y1) continue;
    x0 = min<int>(x0, s->x0);
    x1 = max<int>(x1, s->x1);
  }
  x0 = max<int>(x0, p.x0);
  x1 = min<int>(x1, p.x1);
  for (int y = p.y0; y <= p.y1; y++) {
#if SKY_LEAN
    const uint16_t *g = ground + y * W;
#else
    const uint16_t *g = ground + y * STRIDE;
#endif
    uint16_t       *o = p.px + y * p.stride;
    for (int x = x0; x <= x1; x++) {
#if SKY_LEAN
      if (only && !only[x / TILE]) { x |= TILE - 1; continue; }          /* stands from before    */
      const uint32_t b = p.swap ? (uint16_t)(g[x] >> 8 | g[x] << 8) : g[x];
#else
      const uint32_t b = g[x];
#endif
      const uint32_t a = p.swap ? (uint16_t)(o[x] >> 8 | o[x] << 8) : o[x];
      if (a == b) continue;
      const int      k = 256 - see, d = BAYER[y & 3][x & 3] >> 4;
      const uint32_t q = ((a >> 11) * see + (b >> 11) * k + d) >> 8 << 11 | ((a >> 5 & 63) * see + (b >> 5 & 63) * k + d) >> 8 << 5 |
                         ((a & 31) * see + (b & 31) * k + d) >> 8;
      o[x] = (uint16_t)(p.swap ? q >> 8 | q << 8 : q);
    }
  }
}

/*  ... and what they want to know of the sky. */
static float guest_open(float x, float y, bool far)
{
  const int X = (int)lroundf(x * K), Y = (int)lroundf(y * K);
  int       m[3];
  if (X < 0 || Y < 0 || X >= W || Y >= H) return 0;
  left_at(X, Y, m);
  return (m[1] < 40 ? 0 : min(1.0f, m[1] / 110.0f)) * (far ? behind(X, Y) / 256.0f : 1);
}
static float guest_glare(float x, float y)
{
  const int X = (int)clampf(x * K, 0, W - 1), Y = (int)clampf(y * K, 0, H - 1);
  int       m[3];
  if (cur.night > 4) return 0;
  left_at(X, Y, m);
  const uint32_t q = sky_at(X, Y);
  return (1 - smooth(12, 70, (int)(q & 255) - (int)(q >> 16))) * smooth(130, 220, m[1]) * smooth(120, 200, q >> 8 & 255);
}

static void tell_guests(void)
{
  if (!lift[255]) for (int i = 0; i < 256; i++) lift[i] = (uint8_t)(255 * powf(i / 255.0f, 0.42f) + 0.5f);
  guest_sky_t s = {};
  s.dry      = cur.kind == DRY && cur.pic != P_STORM;
  s.rain     = cur.kind == RAIN && cur.pic != P_STORM;
  s.snow     = cur.kind == SNOW;
  s.fog      = cur.kind == FOG;
  s.sight    = cur.sight;
  s.rate     = s.rain ? rate_of(cur.amount) : 0;
  s.clear    = cur.pic == P_CLEAR;
  s.overcast = cur.pic == P_RAIN;
  s.night    = cur.night / 8.0f;
  s.warm     = cur.warm / 4.0f;
  s.bft      = cur.bft;
  s.side     = cur.side / 8.0f;
  s.temp     = ow_var.temperature;
  s.aurora   = s.clear && s.night > 0.6f && aurora_to_see();
  s.moon     = drawn.body == WSKY_MOON;
  s.moon_x   = drawn.x / K;
  s.moon_y   = drawn.y / K;
  s.open     = guest_open;
  s.glare    = guest_glare;
  guests_sky(s);
}

/*  The planets as they stand now: with each new minute, and at once with a new sky. */
static void set_planets(bool anew)
{
  static uint32_t minute = 0;
  static bool     with = false;
  const uint32_t  now = (uint32_t)time(NULL);
  if (!anew && now / 60 == minute && with == (cfg.sky_guests != 0)) return;
  minute = now / 60;
  with   = cfg.sky_guests != 0;
  tell_guests();
  planets_update(with ? now : 0);
}

/*  Their names, drawn once for guest_mask. */
static const char *name_text = "";
static void paint_name(LvPaint &s)
{
  s.setFont(LVF_SMALL);
  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_WHITE);
  s.drawString(name_text, 0, 0);
}
static bool make_names(void)
{
  const planet_t *p;
  const int       n = planets_list(&p);
  for (int i = 0; i < n; i++) {
    guest_mask_t &m = guest_mask[i];
    name_text = astro_body_name((astro_body_t)p[i].body);
    const int w = min((int)lvp_text_width(LVF_SMALL, name_text) + 2, W / 2), h = (int)LVF_SMALL->line_height;
    heap_caps_free(m.px);
    m = { (uint8_t *)psram((size_t)w * h), (int16_t)w, (int16_t)h };
    uint16_t *b = (uint16_t *)psram((size_t)w * h * 2);
    if (!m.px || !b) { heap_caps_free(b); return false; }
    capture(b, { 0, 0, (int16_t)w, (int16_t)h }, 0x0000, paint_name);
    for (int k = 0; k < w * h; k++) m.px[k] = (uint8_t)(rgb_of(b[k]) >> 8 & 255);
    heap_caps_free(b);
  }
  return n > 0;
}

#ifdef LVGL_TEST
static char test_guest[GUEST_ID] = "";     /* GET /api/lvtest?guest=ID: this one again and again */
void wsky_guest(const char *id) { strlcpy(test_guest, id, sizeof(test_guest)); guests_clear(); }
#endif

/*  With each picture: whether a guest comes, and its next step. `real` seconds since the last one. */
static void move_guests(uint32_t now, float dt, float real)
{
  static uint32_t next = 0;
  if ((int32_t)(now - next) >= 0) {
    next = now + 1000;
    tell_guests();
    uint8_t often = cfg.sky_guests;
#ifdef LVGL_TEST
    if (*test_guest) { often = GUESTS_OFF; if (guests_now() == G_NONE) guest_ask(test_guest, true); }
#endif
    const guest_t g = guests_due(now, often);
    if (g != G_NONE && (g != G_NAMES || make_names()) && guests_start(g)) {
      Log.printf("sky: %s\n", guests_name());
      dt = real = 0;
    }
  }
  guests_step(dt, real);
}

/*----- where the drops are -----------------------------------------------------------------------*/

/*  Where the drops are, once for each picture: it is drawn in many strips, and each of them asks for
 *  all the drops. `reach` has both ends within; a running drop's is empty, those are in `runs`. */
static int n_runs = 0;

static inline rect_t reach_of(const drop_t &o)
{
  const float e = (o.r * 1.6f + 2) * K, x = o.x * K, y = o.y * K, far = o.r * 2.1f * K + 2;
  return { (int16_t)ceilf(x - e), (int16_t)ceilf(y - far), (int16_t)floorf(x + e), (int16_t)floorf(y + far) };
}

static void set_reach(void)
{
  n_runs = 0;
  for (int i = 0; i < drops; i++) {
    reach[i] = reach_of(drop[i]);
    if (!drop[i].run) continue;
    runs[n_runs++] = (uint16_t)i;
    reach[i].y1    = INT16_MIN;
  }
}

/*  Whether it reaches into those rows and columns. */
static inline bool touches(const rect_t &r, const lvp_raw_t &p)
{
  return r.y1 >= p.y0 && r.y0 <= p.y1 && r.x1 >= p.x0 && r.x0 <= p.x1;
}

static void draw_drop(const lvp_raw_t &p, const drop_t &o)
{
  /*  One that dries up gets smaller in steps, see wet(). */
  const float size = SKY_LEAN && !o.run && o.r < 2.4f ? ((int)(o.r * 5) + 0.5f) / 5 : o.r;
  const float cx = o.x * K, cy = o.y * K, R = size * K, e = R * 1.1f + 1.5f;
  const float ry = R * (o.run ? 1.38f : 1.08f + 0.10f * sinf(o.a)), far = (16 + size * 5) * K, tight = size > 2 ? 11 : 7;
  const int   ya = max((int)p.y0, (int)(cy - ry - 1.5f)), yb = min((int)p.y1, (int)(cy + ry * 1.45f + 1));
  const int   xa = max((int)p.x0, (int)(cx - e)), xb = min((int)p.x1, (int)(cx + e));
  if (xa > xb || ya > yb) return;
  /*  Inside the arc they stand back a little, for the clock. */
  const float strength = 256 * (0.95f - 0.33f / 255 * arc_at((int)clampf(cx, 0, W - 1), (int)clampf(cy, 0, H - 1)));
  const float r1 = 1 / ry, whole = R > 0.6f ? 0.999f * (1 - 0.5f / R) * (1 - 0.5f / R) : -1;     /* no edge up to there */
  for (int y = ya; y <= yb; y++) {
    const float v = (y + 0.5f - cy) * r1, w1 = 1 / (R * (o.run ? 1 - 0.38f * max(0.0f, -v) : 1 + 0.09f * sinf(3 * v + o.a)));
    const float t = smooth(0, 1, v * 0.5f + 0.5f), dark = 0.42f + 0.86f * t;
    const float hv = (v + 0.42f) * (v + 0.42f), lv = (v - 0.66f) * (v - 0.66f) * 14;
    const int   sy = (int)clampf(y - v * far, 0, H - 1);
    for (int x = xa; x <= xb; x++) {
      const float u = (x + 0.5f - cx) * w1, dd = u * u + v * v;
      if (dd >= 2.1f) continue;
      float d = 0, a = 1;
      if (dd >= whole) { d = sqrtf(dd); a = min((1 - d) * R + 0.5f, 1.0f); }
      if (a <= 0) {                        /* its shadow                                  */
        if (v > 0) blend_drop(p, x, y, 0, 0, 0, (int)(91 * (1.45f - d)), !o.run);
        continue;
      }
      const float    z = sqrtf(max(0.0f, 1 - dd)), sh = dark * (0.62f + 0.42f * z);
      const uint32_t q = sky_at((int)clampf(x - u * far, 0, W - 1), sy);
      float g = max(0.0f, 1 - ((u + 0.34f) * (u + 0.34f) + hv) * tight) * 0.62f;
      if (size > 1.8f) g += max(0.0f, 1 - ((u - 0.12f) * (u - 0.12f) * 2.2f + lv)) * 0.30f;
      g = min(1.0f, g * gleam);
      const float rim = (gleam - 1) * 34 * t * z, s = sh * (1 - g);
      blend_drop(p, x, y, min((int)((q >> 16) * s + light[0] * g + rim), 255), min((int)((q >> 8 & 255) * s + light[1] * g + rim), 255),
                 min((int)((q & 255) * s + light[2] * g + rim), 255), (int)(strength * a), !o.run);
    }
  }
}

/*  Two layers of smooth noise that drift past each other: the banks of the fog. */
static float bank_at(int k, float u, float v)
{
  const float (*n)[NX] = bank[k];
  u -= floorf(u / NX) * NX;
  const int   i = min((int)u, NX - 1), j = min((int)v, NY - 2), i1 = (i + 1) % NX;
  const float a = smooth(0, 1, u - i), b = smooth(0, 1, v - j);
  return mixf(mixf(n[j][i], n[j][i1], a), mixf(n[j + 1][i], n[j + 1][i1], a), b);
}

static float fog_way = 0;                  /* how far the banks have drifted              */

static void fog_row(uint32_t *t, int y, int x0, int x1, const look_t &l)
{
  static const int STEP = 16;
  const float n = l.night / 8.0f, thick = clampf(1.25f - l.sight / 900.0f, 0.25f, 1.1f) * powf(0.25f + 0.75f * y / H, 0.8f);
  const float nr = mixf(1, 0.15f, n) * 0.985f, ng = mixf(1, 0.19f, n), nb = mixf(1, 0.33f, n) * 1.022f;
  auto bank = [&](int x) {
    const float px = x / K, py = y / K;
    return 1.35f * bank_at(0, px / 104 - fog_way, py / 62) + 0.9f * bank_at(1, px / 53 - 1.7f * fog_way, py / 50);
  };
  int   x = x0;
  float b = bank(x0);
  while (x < x1) {
    const int   to = min(x1, x + STEP);
    const float bn = bank(x + STEP), db = (bn - b) / STEP;
    for (; x < to; x++, t++, b += db) {
      const int   a = (int)(256 * clampf(thick * (b - 0.55f), 0, 0.9f));
      const float F = 147 + 34 * (b - 1.1f);
      const uint32_t s = *t;
      const int r = s >> 16, g = s >> 8 & 255, bl = s & 255;
      *t = (uint32_t)(r + (((int)(F * nr) - r) * a >> 8)) << 16 | (uint32_t)(g + (((int)(F * ng) - g) * a >> 8)) << 8 |
           (uint32_t)(bl + (((int)(F * nb) - bl) * a >> 8));
    }
    b = bn;
  }
}

#if SKY_LEAN
/*----- ... made row by row --------------------------------------------------------------------*/

#define AT_ONCE 16                         /* rows of a picture: the decoder's largest block */
static_assert((H - TREE_H) % AT_ONCE == 0, "the trees have to begin with a block of the sky");

typedef struct { JDEC jd; jpg_t in; void *pool; int y; } pic_t;

static bool pic_open(pic_t *p, const uint8_t *file, uint32_t size, uint32_t *out, int h)
{
  static const size_t POOL = 5120;
  p->in = { file, file + size, out, W, h, 0 };
  p->y  = 0;
  if (!(p->pool = malloc(POOL)) || jd_prepare(&p->jd, jpg_in, p->pool, POOL, &p->in) != JDR_OK) return false;
  p->jd.scale  = 0;
  p->jd.dcv[0] = p->jd.dcv[1] = p->jd.dcv[2] = 0;
  return p->jd.width == W && p->jd.height == h && !p->jd.nrst;
}

/*  The next AT_ONCE rows of it: what jd_decomp() does with all of them. */
static bool pic_rows(pic_t *p)
{
  JDEC     &d  = p->jd;
  const int to = min(p->y + AT_ONCE, p->in.h);
  p->in.y0 = p->y;
  for (; p->y < to; p->y += d.msy * 8)
    for (int x = 0; x < W; x += d.msx * 8)
      if (jd_mcu_load(&d) != JDR_OK || jd_mcu_output(&d, jpg_out, x, p->y) != JDR_OK) return false;
  return true;
}

/*  A box of 2 r + 1 rows down the picture, for rows that come one by one: rows_add() has a row in
 *  `out` once r more have come. */
typedef struct { int r, n; uint32_t *keep, *rb, *g; } rows_t;

static bool rows_add(rows_t *b, const uint32_t *s, uint32_t *out)
{
  const int      r = b->r, m = 2 * r + 1, n = b->n++;
  const uint32_t part = 65536 / m + 1, times = n ? 1 : r + 1;
  memcpy(b->keep + n % m * W, s, W * 4);
  for (int x = 0; x < W; x++) { b->rb[x] += (s[x] & 0xFF00FF) * times; b->g[x] += (s[x] >> 8 & 255) * times; }
  if (n < r) return false;
  const uint32_t *gone = b->keep + max(n - 2 * r, 0) % m * W;
  for (int x = 0; x < W; x++) {
    out[x] = box_out(b->rb[x], b->g[x], part);
    b->rb[x] -= gone[x] & 0xFF00FF;
    b->g[x]  -= gone[x] >> 8 & 255;
  }
  return true;
}

static inline bool inside(const rect_t &r, int x, int y) { return x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1; }

/*  Row y of the sky as it is to be seen: with the banks of the fog, darker inside the arc and at its
 *  line, and lit by the sun or the moon. A small copy of the row alone is for the drops. */
static void finish_row(const build_t &b, const uint16_t dark[3], int y, uint32_t *s)
{
  for (int x = 0; x < W; x += 4) {         /* the mean of 4 x 4                           */
    uint32_t rb = 0, g = 0;
    for (int i = x; i < min(x + 4, W); i++) { rb += s[i] & 0xFF00FF; g += s[i] & 0xFF00; }
    uint32_t &o = small[(y >> 2) * QW + (x >> 2)];
    if (!(y & 3)) o = 0;
    o += (rb >> 4 & 0xFF00FF) | (g >> 4 & 0xFF00);
  }
  if (b.look.kind == FOG) fog_row(s, y, 0, W, b.look);

  const float  soft = 12 * K, near = 7 * K, rx = ARC_RX, ry = b.arc.ry, v = (ARC_HZ - y) / ry, vv = v * v;
  uint16_t    *g = ground + y * W, *t = under + (y - TEXT.y0) * (TEXT.x1 - TEXT.x0) - TEXT.x0;
  for (int x = 0; x < W; x++) {
    const float u = (x - ARC_CX) / rx, q = sqrtf(u * u + vv), d = (1 - q) * ry;
    float       e = x < W - 1 - SKY_FADE ? 1 : 1 - smooth(W - 1 - SKY_FADE, W - 1, x);
    if (fabsf(d) < 3 * near) {
      const float i = u / rx, j = v / ry, far = fabsf(q - 1) * q / max(sqrtf(i * i + j * j), 1e-6f);
      e *= 1 - 0.35f * clampf(1 - far / near, 0, 1);
    }
    const int   in = (int)(255 * smooth(-soft, soft, d)), sh = (int)(256 * e);
    const float light = glow_at(b.arc, x, y);
    int         c[3];
    for (int k = 0; k < 3; k++) {
      c[k] = (int)(s[x] >> (16 - 8 * k) & 255) * ((256 - (in * (256 - dark[k]) >> 8)) * sh >> 8) >> 8;
      if (light > 0) c[k] = (int)(c[k] * (1 - light) + glow_col[k] * light + 0.5f);
    }
    (inside(TEXT, x, y) ? t : g)[x] = lvp_word(pack(c[0], c[1], c[2], x, y));
    if ((y & 3) == 2 && (x & 3) == 2) in_arc[(y >> 2) * QW + (x >> 2)] = (uint8_t)in;
  }
}

static bool build_rows(build_t *b)
{
  const look_t &l    = b->look;
  const bool    two  = b->file[1] != NULL, rain = l.kind == RAIN;
  const int     r    = rain ? (int)lroundf((1 + 4.5f * l.amount / 16) * K) : 0, keep = 2 * r + 1, first2 = l.kind == FOG ? H - TREE_H : 0;
  /*  Rows of the two pictures, one to work on and one for a box along it, and what the boxes down
   *  need. Each by itself: the memory may be free in pieces only. */
  uint32_t     *px   = (uint32_t *)psram((size_t)W * 4 * AT_ONCE), *px2 = two ? (uint32_t *)psram((size_t)W * 4 * AT_ONCE) : NULL;
  uint32_t     *row  = (uint32_t *)psram((size_t)W * 4 * 3), *box[2] = { NULL, NULL };
  if (rain) for (uint32_t *&m : box) m = (uint32_t *)psram((size_t)W * 4 * (keep + 2));
  pic_t        *pic  = (pic_t *)calloc(2, sizeof(pic_t));
  uint16_t      dark[3];
  bool          ok   = px && (!two || px2) && row && (!rain || (box[0] && box[1])) && pic;
  if (ok) {
    uint32_t *tmp = row + W, *mid = tmp + W;
    rows_t    down[2] = { { r, 0, box[0], box[0] + keep * W, box[0] + (keep + 1) * W }, { r, 0, box[1], box[1] + keep * W, box[1] + (keep + 1) * W } };
    int       y  = 0;                      /* the next row to come out                    */
    set_tint(l, dark);
    set_glow(b->arc.body, l);
    pic_t *p = pic;
    ok = pic_open(p, b->file[0], b->size[0], px, H);
    if (ok && two) { p++; ok = pic_open(p, b->file[1], b->size[1], px2, H - first2); }
    b->again = !p->pool;
    for (int y0 = 0; ok && y0 < H; y0 += AT_ONCE) {
      const int y1 = min(y0 + AT_ONCE, H);
      ok = pic_rows(&pic[0]) && (y0 < first2 || !two || pic_rows(&pic[1]));
      if (!ok) break;
      build_sky(l, px, px2, (float *)tmp, y0, y1);
      for (int j = y0; j < y1; j++) {
        uint32_t *s = px + (j - y0) * W;
        if (!rain) { finish_row(*b, dark, y++, s); continue; }
        box_row(s, tmp, r);
        box_row(tmp, s, r);
        /*  The last row stands for those below it. */
        for (int i = 0; i <= (j == H - 1 ? r : 0); i++)
          if (rows_add(&down[0], s, mid) && rows_add(&down[1], mid, row)) finish_row(*b, dark, y++, row);
        if (j == H - 1)
          for (int i = 0; i < r; i++) if (rows_add(&down[1], mid, row)) finish_row(*b, dark, y++, row);
      }
    }
  }
  else b->again = true;
  if (pic) for (int i = 0; i < 2; i++) free(pic[i].pool);
  free(pic);
  for (uint32_t *m : { px, px2, row, box[0], box[1] }) heap_caps_free(m);
  return ok;
}

/*----- ... and what stands before it ----------------------------------------------------------*/

/*  What lay_over() needs for a while: two shadows, a byte a pixel, and a strip on black and on white.
 *  In small pieces, 5 kB for some rows of a shadow and 33 kB for a strip, or with narrower ones 17 or 8:
 *  of a memory in use for days much may be free and hardly any of it in one piece. The clock depends
 *  on this. Before, it took 77 and 67 kB, and in December 2026 a clock stood still for want of them. */
struct lay_t {
  static const int PIECE = 16, PIECES = (TEXT.y1 - TEXT.y0 + PIECE - 1) / PIECE;
  struct line_t { uint8_t t[TEXT.x1 - TEXT.x0], u[TEXT.y1 - TEXT.y0], *row[TEXT.y1 - TEXT.y0]; };
  uint8_t  *shade[2][PIECES] = {};
  line_t   *line = NULL;                   /* for blur()                                  */
  uint16_t *black = NULL, *white = NULL;
  int       w = 0, rows = 0;               /* a shadow's width; the rows of a strip       */
  ~lay_t() { drop(); }
  static void *piece(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
  uint8_t *at(int which, int y) { return shade[which][y / PIECE] + y % PIECE * w; }
  bool take(int sw, int sh, int strip_w)
  {
    w = sw;
    if (!(line = (line_t *)piece(sizeof(line_t)))) return false;
    for (auto &s : shade)
      for (int i = 0; i * PIECE < sh; i++) if (!(s[i] = (uint8_t *)piece((size_t)w * PIECE))) return false;
    /*  Wide strips are a little faster, but leave some memory to the reply that is just being read. */
    const size_t left = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    for (rows = left > 160 * 1024 ? 32 : left > 96 * 1024 ? 16 : 8; rows >= 8; rows /= 2) {
      black = (uint16_t *)piece((size_t)strip_w * rows * 2);
      white = (uint16_t *)piece((size_t)strip_w * rows * 2);
      if (black && white) return true;
      heap_caps_free(black);
      heap_caps_free(white);
      black = white = NULL;
    }
    return false;
  }
  void drop()
  {
    for (auto &s : shade) for (uint8_t *&p : s) { heap_caps_free(p); p = NULL; }
    heap_caps_free(line);
    heap_caps_free(black);
    heap_caps_free(white);
    line  = NULL;
    black = white = NULL;
  }
  /*  blur8() for one of them, a line at a time: it needs no second one. */
  void blur(int which, int h, int r, int passes)
  {
    uint8_t *t = line->t, *u = line->u, **row = line->row;
    for (int y = 0; y < h; y++) row[y] = at(which, y);
    while (passes--) {
      for (int y = 0; y < h; y++) { memcpy(t, row[y], w); blur_line(t, row[y], w, r); }
      for (int x = 0; x < w; x++) {
        for (int y = 0; y < h; y++) t[y] = row[y][x];
        blur_line(t, u, h, r);
        for (int y = 0; y < h; y++) row[y][x] = u[y];
      }
    }
  }
};

/*  Lays what `paint` draws over the rectangle r of the ground, and the light of `a` over that. `cast`
 *  is what throws a shadow there, all of it but its outer `margin` pixels. In strips: a whole picture
 *  of it is not worth its memory. */
static bool lay_over(const wsky_arc_t &a, const rect_t &r, const rect_t &cast, int margin, void (*paint)(LvPaint &))
{
  const int w = cast.x1 - cast.x0, h = cast.y1 - cast.y0, rw = r.x1 - r.x0;
  lay_t     m;
  if (!m.take(w, h, max(w, rw))) return false;
  const int       ROWS = m.rows;
  uint16_t *const black = m.black, *const white = m.white;

  for (int y = cast.y0; y < cast.y1; y += ROWS) {
    const rect_t part = { cast.x0, (int16_t)y, cast.x1, (int16_t)min(y + ROWS, (int)cast.y1) };
    capture(black, part, 0x0000, paint);
    capture(white, part, 0xFFFF, paint);
    for (int j = y, i = 0; j < part.y1; j++) {
      uint8_t *a = m.at(0, j - cast.y0), *b = m.at(1, j - cast.y0);
      for (int x = 0; x < w; x++, i++) a[x] = b[x] = (uint8_t)cover_of(black[i], white[i]);
    }
  }
  m.blur(0, h, 6, 3);                      /* a wide shadow and a narrow one              */
  m.blur(1, h, 2, 2);
  for (int y = 0; y < h; y++) {
    uint8_t       *wide_row = m.at(0, y);
    const uint8_t *above    = y ? m.at(1, y - 1) : NULL;
    for (int x = 0; x < w; x++) {
      uint8_t &o = wide_row[x];
      if (y < 1 + margin || y >= h - margin || x < 1 + margin || x >= w - margin) { o = 255; continue; }
      const int wide = min(o * 282 >> 8, 140), close = min(above[x - 1] * 333 >> 8, 255);
      o = (uint8_t)((255 - wide) * (1020 - 3 * close) / 1020);
    }
  }

  for (int y0 = r.y0; y0 < r.y1; y0 += ROWS) {
    const rect_t part = { r.x0, (int16_t)y0, r.x1, (int16_t)min(y0 + ROWS, (int)r.y1) };
    capture(black, part, 0x0000, paint);
    capture(white, part, 0xFFFF, paint);
    for (int y = y0; y < part.y1; y++)
      for (int x = r.x0; x < r.x1; x++) {
        const int   i = (y - y0) * rw + x - r.x0, A = cover_of(black[i], white[i]);
        const int   lit = inside(cast, x, y) ? m.at(0, y - cast.y0)[x - cast.x0] : 255;
        const int   k = (lit + (lit >> 7)) * (256 - A - (A >> 7)) >> 8;                     /* what is left of the sky */
        const float g = glow_at(a, x, y), right = x < W - 1 - SKY_FADE ? 1 : 1 - smooth(W - 1 - SKY_FADE, W - 1, x);
        uint16_t   &o = ground[y * W + x];
        if (inside(TEXT, x, y)) o = under[(y - TEXT.y0) * (TEXT.x1 - TEXT.x0) + x - TEXT.x0];
        if (k < 256) {
          const int      c = lvp_word(o), d = BAYER[y & 3][x & 3] >> 4;
          const uint32_t over = rgb_of(black[i]);
          int            add[3];
          for (int q = 0; q < 3; q++) add[q] = (int)((over >> (16 - 8 * q) & 255) * (1 - g) + glow_col[q] * g * A / 255 + 0.5f);
          const int R = (c >> 11) * k + (add[0] * 31 * 257 >> 8) + d, G = (c >> 5 & 63) * k + (add[1] * 63 * 257 >> 8) + d,
                    B = (c & 31) * k + (add[2] * 31 * 257 >> 8) + d;
          o = lvp_word((uint16_t)(min(R >> 8, 31) << 11 | min(G >> 8, 63) << 5 | min(B >> 8, 31)));
        }
        seen[y * W + x] = (uint8_t)min((int)(k * (1 - g) * right), 254) & 254;
      }
  }
  return true;
}

/*----- which tiles of the page change ----------------------------------------------------------*/

static const int TW = (W + TILE - 1) / TILE, TH = (H + TILE - 1) / TILE;
enum { MOVES = 1, RUNS = 2,                /* something that moves is there; a running drop */
       WAS = 4, REST = 8 };                /* ... was in the picture before; drops at rest changed */
static uint8_t tile[TH][TW];

/*  In pixels, both ends within. */
static void touch(float x0, float y0, float x1, float y1, uint8_t what)
{
  if (x1 < 0 || y1 < 0 || x0 >= W || y0 >= H) return;
  const int a = max((int)x0, 0) / TILE, b = min((int)x1, W - 1) / TILE;
  for (int j = max((int)y0, 0) / TILE; j <= min((int)y1, H - 1) / TILE; j++)
    for (int i = a; i <= b; i++) tile[j][i] |= what;
}

/*  All that draw_drop() may draw of it. */
static void touch(const drop_t &o, uint8_t what)
{
  const float x = o.x * K, y = o.y * K, R = o.r * K;
  touch(x - 1.1f * R - 2, y - 1.4f * R - 2, x + 1.1f * R + 2, y + 2.05f * R + 2, what);
}
static void mark(const drop_t &o) { touch(o, REST); }
#else
/*  Finds the runs of a row that take only their share of the sky, all of them the same one. */
static void set_runs(int y)
{
  const uint32_t *m = dimmed + y * W;
  run_t          *o = plain->run[y];
  int             n = 0, from = 0;
  for (int x = 0, e; x < W && n < RUNS - 2; x = e) {
    for (e = x + 1; e < W && m[e] == m[x]; e++) { }
    if (e - x < RUN_MIN || m[x] >> 24) continue;
    int k = 0;
    while (k < plain->shares && plain->share[k] != m[x]) k++;
    if (k == SHARES) continue;
    if (k == plain->shares) {              /* a new one: what each step of a colour gives */
      plain->share[plain->shares++] = m[x];
      for (int v = 0; v < 256; v++) {
        plain->to[k][0][v] = (uint32_t)((v * (int)(m[x] >> 16 & 255) >> 8) * 31 * 32 / 255) << 22;
        plain->to[k][1][v] = (uint32_t)((v * (int)(m[x] >> 8 & 255) >> 8) * 63 * 16 / 255) << 12;
        plain->to[k][2][v] = (uint32_t)((v * (int)(m[x] & 255) >> 8) * 31 * 32 / 255) << 2;
      }
    }
    if (x > from) o[n++] = { (int16_t)x, -1 };
    o[n++] = { (int16_t)e, (int16_t)k };
    from   = e;
  }
  if (from < W) o[n] = { (int16_t)W, -1 };
}

/*  What the ground takes from the arc, the clock and the sky's kind, put together once: after each
 *  change of one of them. */
static void set_dimmed(const rect_t &r)
{
  for (int y = r.y0; y < r.y1; y++)
    for (int i = y * W + r.x0; i < y * W + r.x1; i++) {
      int            m[3];
      const uint32_t A = top[i] >> 24;
      const int      open = 256 - A - (A >> 7);
      dim(i, m);
      dimmed[i] = A << 24 | (uint32_t)min(m[0] * open >> 8, 255) << 16 | (uint32_t)min(m[1] * open >> 8, 255) << 8 |
                  (uint32_t)min(m[2] * open >> 8, 255);
    }
  for (int y = r.y0; y < r.y1; y++) set_runs(y);
}

/*  A run of the same share, x0 .. x1 - 1: the sky mixed, its share looked up, the pattern of pack() added
 *  to all three colours at once. */
static void plain_run(uint16_t *d, const uint32_t *a, int x0, int x1, int y, int k, const uint32_t w[3])
{
  const uint32_t RB = 0xFF00FF, G = 0xFF00, *r = plain->to[k][0], *g = plain->to[k][1], *b = plain->to[k][2], w0 = w[0], w1 = w[1], w2 = w[2];
  uint32_t       dots[4];
  for (int i = 0; i < 4; i++) { const uint32_t v = BAYER[y & 3][i] >> 7; dots[i] = v << 22 | (v >> 1) << 12 | v << 2; }
  uint32_t p = a[x0], q = a[x0 + 1], prb = p & RB, pg = p & G, qrb = q & RB, qg = q & G;
  for (int x = x0; x < x1; x++) {
    const uint32_t u = a[x + 2], urb = u & RB, ug = u & G, rb = prb * w0 + qrb * w1 + urb * w2, gg = pg * w0 + qg * w1 + ug * w2;
    const uint32_t s = r[rb >> 24] + g[gg >> 16] + b[rb >> 8 & 255] + dots[x & 3];
    d[x] = (uint16_t)((s >> 16 & 0xF800) | (s >> 11 & 0x07E0) | (s >> 7 & 0x1F));
    prb = qrb; pg = qg; qrb = urb; qg = ug;
  }
}

/*  A pixel of the sky as it stands now. */
static inline uint32_t sky_mix(const uint32_t *a, const uint32_t w[3])
{
  const uint32_t p = a[0], q = a[1], u = a[2], RB = 0xFF00FF, G = 0xFF00;
  return (((p & RB) * w[0] + (q & RB) * w[1] + (u & RB) * w[2]) >> 8 & RB) | (((p & G) * w[0] + (q & G) * w[1] + (u & G) * w[2]) >> 8 & G);
}

template <bool GLASS, bool BANKS> static void ground_rows(int x0, int y0, int x1, int y1)
{
  uint32_t line[BANKS ? W : 1];
  const uint32_t w[3] = { with->w[0], with->w[1], with->w[2] };
  for (int y = y0; y < y1; y++) {
    const uint32_t *a = sky + y * SW + with->at, *m = dimmed + y * W, *o = top + y * W;
    const uint8_t  *wiped = trail + y * W;
    const run_t    *run = plain->run[y];
    uint16_t       *d = into + y * STRIDE;
    if (BANKS) {
      for (int x = x0; x < x1; x++) line[x] = sky_mix(a + x, w);
      fog_row(line + x0, y, x0, x1, cur);
    }
    for (int x = x0; x < x1; x++) {
      if (!GLASS && !BANKS) {
        while (run->end <= x) run++;
        if (run->share >= 0) {
          const int e = min<int>(run->end, x1);
          plain_run(d, a, x, e, y, run->share, w);
          x = e - 1;
          continue;
        }
      }
      const uint32_t t = BANKS ? line[x] : sky_mix(a + x, w), k = m[x];
      int            rr = t >> 16, g = t >> 8 & 255, bl = t & 255;
      if (GLASS && wiped[x]) {             /* no mist in a trail                          */
        const int q = 256 - (wiped[x] * 25 >> 8), h = wiped[x] * 6 >> 8;
        rr = max((rr * q >> 8) - h, 0);
        g  = max((g * q >> 8) - h, 0);
        bl = max((bl * q >> 8) - h, 0);
      }
      rr = rr * (int)(k >> 16 & 255) >> 8;
      g  = g * (int)(k >> 8 & 255) >> 8;
      bl = bl * (int)(k & 255) >> 8;
      if (k >> 24) {                       /* the arc, the clock, the sun                 */
        const uint32_t f = o[x];
        rr += f >> 16 & 255;
        g  += f >> 8 & 255;
        bl += f & 255;
      }
      d[x] = pack(rr, g, bl, x, y);
    }
  }
}

/*  x0 .. x1 - 1, y0 .. y1 - 1 of the ground: the sky, all that stands before it and the drops at
 *  rest. */
static void ground_rect(int x0, int y0, int x1, int y1)
{
  x0 = max(x0, 0); y0 = max(y0, 0); x1 = min(x1, W); y1 = min(y1, H);
  if (x0 >= x1 || y0 >= y1) return;
  if (cur.kind == FOG) { ground_rows<false, true>(x0, y0, x1, y1); return; }
  if (cur.kind != RAIN) { ground_rows<false, false>(x0, y0, x1, y1); return; }
  ground_rows<true, false>(x0, y0, x1, y1);
  const lvp_raw_t p = { into, STRIDE, x0, y0, x1 - 1, y1 - 1, false };
  for (int i = 0; i < drops; i++) if (touches(reach[i], p)) draw_drop(p, drop[i]);
}

/*  Places of the ground that have to be made anew at once. With the list full the rest waits for
 *  its band. */
#define SPOTS 128
static rect_t spot[SPOTS];
static int    spots = 0;

static void mark(float x0, float y0, float x1, float y1)
{
  if (spots < SPOTS) spot[spots++] = { (int16_t)(x0 * K - 2), (int16_t)(y0 * K - 2), (int16_t)(x1 * K + 3), (int16_t)(y1 * K + 3) };
}
static void mark(const drop_t &o)
{
  const float e = o.r * 1.2f + 1;
  mark(o.x - e, o.y - e, o.x + e, o.y + e);
}

static int band_y0, band_y1;
static void ground_band(int half)
{
  const int mid = (band_y0 + band_y1) / 2;
  ground_rect(0, half ? mid : band_y0, W, half ? band_y1 : mid);
}
static int  spots_y1 = H;                  /* no further than here                        */
static void ground_spots(int half)
{
  for (int i = 0; i < spots; i++) {
    const rect_t &r = spot[i];
    ground_rect(r.x0, half ? max<int>(r.y0, H / 2) : r.y0, r.x1, min<int>(half ? r.y1 : min<int>(r.y1, H / 2), spots_y1));
  }
}
#endif

/*----- rain on the pane ------------------------------------------------------------------------*/

static struct { float cap, big, more, most, dry; } wet_now;        /* from the amount       */

static drop_t *new_drop(float x, float y, float r)
{
  if (drops >= DROPS) return NULL;
  drop_t *o = &drop[drops++];
  *o = { x, y, r, rnd() * 6.28f, 0, 1, 0, false };
  return o;
}

static inline float joined(float a, float b) { return cbrtf(a * a * a + b * b * b); }

/*  Drops hit the pane and join the one they touch; a heavy one runs down, wipes a trail, takes
 *  others with it and leaves small ones behind; small ones dry up. A drop with r = 0 is gone. */
static void wet(float dt)
{
  const float hits = dt * wet_now.cap / 9;
  int         n = (int)hits + (rnd() < hits - (int)hits);
  if (rnd() < dt * wet_now.more) {         /* water that comes down from above            */
    drop_t *o = new_drop(rnd() * PW, rnd() * PH * 0.5f - 20, 5.4f + 1.6f * rnd());
    if (o) { o->run = true; o->v = 30; }
  }
  while (n-- > 0) {
    const float r = (0.8f + 1.5f * rnd() * rnd() + (rnd() < 0.10f ? 1.3f + 2.0f * rnd() : 0)) * wet_now.big;
    const float x = rnd() * PW, y = rnd() * PH;
    drop_t     *hit = NULL;
    for (int i = 0; i < drops && !hit; i++) {
      const float m = drop[i].r + r * 0.4f;
      if (fabsf(drop[i].x - x) < m && fabsf(drop[i].y - y) < m) hit = &drop[i];
    }
    if (hit) hit->r = joined(hit->r, r);
    else     hit = new_drop(x, y, r);
    if (hit && !hit->run) mark(*hit);
  }

  const float blow = cur.side / 8.0f * cur.bft * 0.018f;
  const int   were = drops;
  for (int i = 0; i < were; i++) {
    drop_t &o = drop[i];
    if (!o.run) {
      if (o.r > 5.1f + 0.8f * sinf(o.a)) { mark(o); o.run = true; }
      else if (o.r < 2.4f) {
        const float less = o.r - dt * (0.012f + (drops > wet_now.cap ? 0.25f : 0));
#if SKY_LEAN                               /* drawn again before it is much smaller than what is there */
        if (less < 0.6f || (int)(less * 5) != (int)(o.r * 5)) mark(o);
#endif
        o.r = less;
      }
      if (o.r < 0.6f) { o.r = 0; continue; }
    }
    if (!o.run) continue;
    o.go = clampf(o.go + (rnd() - 0.5f) * dt * 9, 0.12f, 1.5f);
    o.v += ((30 + (o.r - 3.5f) * 42) * o.go - o.v) * min(1.0f, dt * 6);
    const float dy = o.v * dt;
    o.y += dy;
    o.x += (rnd() - 0.5f) * dy * 0.5f + blow * dy;
    o.s += dy;
    o.r -= dy * 0.0045f;

#if !SKY_LEAN                              /* the trail that it wipes                     */
    const float tw = o.r * 0.95f, cx = o.x * K;
    for (int y = max(0, (int)((o.y - dy - 2) * K)); y < min(H, (int)(o.y * K)); y++)
      for (int x = max(0, (int)(cx - tw * K)); x <= min(W - 1, (int)(cx + tw * K)); x++) {
        const float u = (x + 0.5f - cx) / (tw * K), f = 1 - u * u;
        if (f > 0 && f * f * 255 > trail[y * W + x]) trail[y * W + x] = (uint8_t)(f * f * 255);
      }
    mark(o.x - tw, o.y - dy - 2, o.x + tw, o.y);
#endif

    if (o.s > 6 + 9 * rnd()) {
      o.s = 0;
      const float q = 0.8f + 0.8f * rnd();
      drop_t     *left = new_drop(o.x + (rnd() - 0.5f) * 2, o.y - o.r * 1.9f, q);
      if (left) mark(*left);
      o.r = cbrtf(max(1.0f, o.r * o.r * o.r - q * q * q));
    }
    if (o.r < 3.3f) { o.run = false; mark(o); }
    if (o.y > PH + 9) o.r = 0;
  }

  for (int i = 0; i < drops; i++) {
    drop_t &o = drop[i];
    if (!o.run || o.r <= 0) continue;
    for (int j = 0; j < drops; j++) {
      drop_t &q = drop[j];
      if (j == i || q.r <= 0 || q.r > o.r || q.y < o.y - o.r) continue;
      const float m = o.r + q.r * 0.6f;
      if (fabsf(q.x - o.x) >= m || fabsf(q.y - o.y) >= m * 1.1f) continue;
      if (!q.run) mark(q);
      o.r = min(wet_now.most, joined(o.r, q.r));
      q.r = 0;
    }
  }
  int k = 0;
  for (int i = 0; i < drops; i++) if (drop[i].r > 0) { if (k != i) drop[k] = drop[i]; k++; }
  drops = k;
}

/*----- what falls, and what the wind carries -----------------------------------------------------*/

/*  Up to four layers, from far and small to near and large. For streaks `len` is their length and
 *  `w` their width, for flakes `w` is the radius. */
typedef struct { int n; float len, w, alpha, speed; } layer_t;
static layer_t layer[4];

static fall_t *falls_of(int k)
{
  fall_t *p = fall;
  while (k--) p += LAYER_N[k];
  return p;
}

static void set_stars(void)
{
  for (int i = 0; i < STARS; i++) {
    const float far = rnd();
    star[i] = { (int16_t)(rnd() * W), (int16_t)(powf(rnd(), 1.3f) * H * 0.94f), (uint8_t)(60 + 190 * far * far), rnd() * 6.28f, 1 + 3 * rnd() };
  }
}

/*  How a flake fades towards its edge: for each layer eight sizes, by the square of the distance
 *  from its middle in 64ths of that to its edge. Near ones are blurred. */
static uint16_t soft[4][8][64];
static float    flake_r[4][8];             /* to its edge                                 */

static void set_flakes(void)
{
  for (int k = 0; k < 4; k++)
    for (int q = 0; q < 8; q++) {
      const float r = layer[k].w * (0.65f + 0.7f * (q + 0.5f) / 8), R = r * K, e = R + (r > 3 ? 1 : 0.5f);
      flake_r[k][q] = e;
      for (int i = 0; i < 64; i++) {
        const float d = e * sqrtf((i + 0.5f) / 64);
        soft[k][q][i] = (uint16_t)(256 * clampf(r > 3 ? 1.15f * (1 - d / e) : R + 0.5f - d, 0, 1));
      }
    }
}

/*  How many of what, for the sky that is shown now. */
static void set_layers(bool anew)
{
  const float am = cur.amount / 16.0f;
  layer_t     l[4] = {};
  if (cur.kind == RAIN) {                  /* behind the pane, out of focus               */
    const float f = 0.8f + 1.1f * am, m = 520 * powf(clampf(am - 0.42f, 0, 1), 1.2f);
#if SKY_LEAN                               /* fewer, and to make up for it plainer        */
    l[0] = { (int)(m * 0.32f), 34 * f, 2.2f, 0.18f + 0.20f * am, 700 };
    l[1] = { (int)(m * 0.10f), 64 * f, 3.4f, 0.12f + 0.12f * am, 1000 };
#else
    l[0] = { (int)(m * 0.95f), 34 * f, 2.2f, 0.14f + 0.16f * am, 700 };
    l[1] = { (int)(m * 0.20f), 64 * f, 3.6f, 0.10f + 0.10f * am, 1000 };
#endif
  }
  else if (cur.kind == SNOW) {
#if SKY_LEAN                               /* fewer and larger                            */
    const float z = 0.85f + 0.85f * am, m = 24 + 560 * powf(am, 1.9f);
#else
    const float z = 0.8f + 0.75f * am, m = 26 + 1500 * powf(am, 2.1f);
#endif
    l[0] = { (int)(m * 0.60f), 0, 0.80f * z, 0.62f, 26 };
    l[1] = { (int)(m * 0.27f), 0, 1.35f * z, 0.80f, 40 };
    l[2] = { (int)(m * 0.10f), 0, 2.30f * z, 0.80f, 58 };
    l[3] = { (int)(m * 0.028f), 0, 5.0f * z, 0.45f, 84 };
  }
  else if (cur.kind == DRY && cur.bft > 4) l[3] = { min(24, (cur.bft - 4) * 3), 0, 3, 1, 0 };   /* leaves */
  for (int k = 0; k < 4; k++) {
    fall_t *p = falls_of(k);
    l[k].n = min(l[k].n, LAYER_N[k]);
    for (int i = anew ? 0 : layer[k].n; i < l[k].n; i++) p[i] = { rnd() * 1.6f - 0.3f, rnd(), rnd(), rnd(), rnd() * 6.28f };
    layer[k] = l[k];
  }

  wet_now.cap  = 34 + 760 * powf(am, 2.3f);
  wet_now.big  = 0.78f + powf(am, 1.4f);
  wet_now.more = 14 * powf(clampf(am - 0.5f, 0, 1), 1.4f);
  wet_now.most = 5.6f + 2.8f * am;
  wet_now.dry  = 0.34f - 0.2f * am;
  if (cur.kind != RAIN) drops = 0;
  else if (anew) {                         /* as it is after a while of this rain         */
    drops = 0;
#if !SKY_LEAN
    memset(trail, 0, (size_t)W * H);
#endif
    for (int i = 0; i < 220; i++) wet(0.1f);
  }
  set_reach();
  if (cur.kind == SNOW) set_flakes();
  if (!star[0].bright) set_stars();
#if !SKY_LEAN
  spots = 0;
#endif
}

static float tempo = 0;                    /* seconds of movement so far, for the stars   */

static void move_layers(float dt)
{
  const float side = cur.side / 8.0f;
  for (int k = 0; k < 4; k++) {
    const layer_t &l = layer[k];
    fall_t        *p = falls_of(k);
    for (int i = 0; i < l.n; i++) {
      fall_t &o = p[i];
      if (cur.kind == RAIN) o.y += dt * l.speed * (0.88f + 0.24f * o.size) / (PH + l.len);
      else if (cur.kind == SNOW) {
        o.y    += dt * l.speed * (0.75f + 0.5f * o.size) / (PH + 16);
        o.turn += dt * (0.6f + o.light);
        o.x    += dt * side * cur.bft * (l.speed / 26) * (3.4f + 2 * o.size) / PW;
      }
      else {
        const float s = 3 + 6.5f * o.size * o.size;
        o.x    += dt * (side < 0 ? -1 : 1) * (26 + cur.bft * (9 + s * 2.2f)) / PW;
        o.turn += dt * (2.2f + 4 * o.light);
        if (o.x > 1.3f || o.x < -0.3f) { o.x = side > 0 ? -0.05f : 1.05f; o.y = rnd(); }
        continue;
      }
      if (o.y >= 1) { o.y -= floorf(o.y); o.x = rnd() * 1.6f - 0.3f; }
      if (o.x > 1.3f) o.x -= 1.6f;
      if (o.x < -0.3f) o.x += 1.6f;
    }
  }
}

/*----- lightning -------------------------------------------------------------------------------------*/

static const int BOLT_W = SKY_LEAN ? (int)(240 * K) : W;
static uint8_t *bolt = NULL;               /* BOLT_W x H, made when the first one strikes  */
static int      bolt_x = 0;                /* its first column                            */
static struct { bool on; float t, next, x, f; } flash = { false, 0, 2.5f, 0, 0 };

static void bolt_dab(float x, float y, float w)
{
  const float far = 13 * K;
  for (int j = max(0, (int)(y - far)); j < min(H, (int)(y + far) + 1); j++)
    for (int i = max(bolt_x, (int)(x - far)); i < min(bolt_x + BOLT_W, (int)(x + far) + 1); i++) {
      const float d = sqrtf((i - x) * (i - x) + (j - y) * (j - y)) / K;
      const float a = max(clampf(w + 0.4f - d, 0, 1), min(w, 1.0f) * (0.45f * expf(-d * d / 7) + 0.30f * expf(-d * d / 45)));
      uint8_t    &o = bolt[j * BOLT_W + i - bolt_x];
      o = max(o, (uint8_t)(a * 255));
    }
}

/*  A crooked way from a to b: halved, and the middle moved aside, down to single dabs. */
static void bolt_way(float ax, float ay, float bx, float by, float d, float w, int depth)
{
  if (d < 2.5f || depth > 9) { bolt_dab(ax * K, ay * K, w); return; }
  const float mx = (ax + bx) / 2 + (rnd() - 0.5f) * d * 0.34f, my = (ay + by) / 2 + (rnd() - 0.5f) * d * 0.1f;
  bolt_way(ax, ay, mx, my, d / 2, w, depth + 1);
  bolt_way(mx, my, bx, by, d / 2, w, depth + 1);
  if (w > 1 && d > 16 && rnd() < 0.6f)
    bolt_way(mx, my, mx + (rnd() - 0.5f) * d * 1.3f, my + d * (0.4f + 0.4f * rnd()), d * 0.55f, 0.6f, depth + 1);
}

static void move_flash(float dt)
{
  static const float glow[] = { 1, 0.9f, 0.25f, 0.8f, 0.55f, 0.3f, 0.12f };
  flash.f = 0;
  if (cur.pic != P_STORM) {
    flash.on = false;
#if SKY_LEAN
    heap_caps_free(bolt);
    bolt = NULL;
#endif
    return;
  }
  if (!flash.on) {
    flash.next -= dt;
    if (flash.next > 0 || (!bolt && !(bolt = (uint8_t *)psram((size_t)BOLT_W * H)))) return;
    memset(bolt, 0, (size_t)BOLT_W * H);
    flash = { true, 0, 5 + rnd() * 9, 50 + rnd() * 410, 0 };
    if (BOLT_W < W) bolt_x = (int)clampf(flash.x * K - BOLT_W / 2, 0, W - BOLT_W);
    bolt_way(flash.x, 6, flash.x + (rnd() - 0.5f) * 110, PH, PH, 1.3f, 0);
  }
  const int i = (int)(flash.t / 0.065f);
  flash.t += dt;
  if (i >= (int)(sizeof(glow) / sizeof(glow[0]))) flash.on = false;
  else flash.f = glow[i];
  for (int x = 0; x < W; x++) flash_gx[x] = 256 * flash.f * expf(-((x / K - flash.x) * (x / K - flash.x)) / 22500);
}

/*----- drawing the moving layer into the page ----------------------------------------------------------*/

static void draw_streaks(const lvp_raw_t &p)
{
  const float tan = slope(cur), wide = sqrtf(1 + tan * tan);
  const int   step = (int)(tan * 65536), r = (int)light[0], g = (int)light[1], b = (int)light[2];
  for (int k = 0; k < 2; k++) {
    const layer_t &l = layer[k];
    const fall_t  *f = falls_of(k);
    const float    hw = l.w / 2 * K * wide + 0.5f;
    const int      HW = (int)(hw * 256), n = min(HW >> 4, 95);
    uint16_t       across[96];             /* by the distance from its middle, 1/16 pixel */
    for (int i = 0; i <= n; i++) { const float d = (i + 0.5f) / 16; across[i] = (uint16_t)(256 * max(0.0f, min(hw - d, 1.0f) * (1 - d / hw))); }
    for (int i = 0; i < l.n; i++) {
      const fall_t &o = f[i];
      const float   y0 = o.y * (PH + l.len) - l.len, len = l.len * (0.6f + 0.8f * o.size) * K;
      if (y0 * K > p.y1 || y0 * K + len < p.y0) continue;
      const float   part = 1 / len;
      const float   X = (o.x * PW + (y0 - PH / 2) * tan) * K, Y = y0 * K, al = l.alpha * (0.35f + 0.65f * o.light) * 0.8f * 256;
      const int     ya = max((int)p.y0, (int)ceilf(Y)), yb = min((int)p.y1, (int)(Y + len));
      int           way = (int)((X - Y * tan) * 65536) + ya * step;
      for (int y = ya; y <= yb; y++, way += step) {
        const int   cx = way >> 8;
        const float t = (y - Y) * part;
        const int   a0 = (int)(al * (t < 0.75f ? 0.25f + t : 4 * (1 - t)));
        const int   xa = max((int)p.x0, (cx - HW + 128) >> 8), xb = min((int)p.x1, (cx + HW - 128) >> 8);
        for (int x = xa; x <= xb; x++) {
          const int a = a0 * across[min(abs(x * 256 + 128 - cx) >> 4, n)] >> 8;
          if (a > 1) blend(p, x, y, r, g, b, a, 141);
        }
      }
    }
  }
}

static void draw_flakes(const lvp_raw_t &p)
{
  const int r = (int)light[0], g = (int)light[1], b = (int)light[2];
  for (int k = 0; k < 4; k++) {
    const layer_t &l = layer[k];
    const fall_t  *f = falls_of(k);
    for (int i = 0; i < l.n; i++) {
      const fall_t   &o = f[i];
      const int       q = min((int)(o.size * 8), 7), al = (int)(l.alpha * (0.5f + 0.5f * o.light) * 256);
      const float     e = flake_r[k][q], cy = (o.y * (PH + 16) - 8) * K;
      if (cy + e < p.y0 || cy - e >= p.y1 + 1) continue;
      const float     cx = (o.x * PW + sinf(o.turn) * (2 + l.w * 2)) * K;
      const uint16_t *fade = soft[k][q];
      const int       xa = max((int)p.x0, (int)floorf(cx - e)), xb = min((int)p.x1, (int)(cx + e));
      const int       ya = max((int)p.y0, (int)floorf(cy - e)), yb = min((int)p.y1, (int)(cy + e));
      const int       X = (int)floorf(cx * 16), Y = (int)floorf(cy * 16);          /* 1/16 pixel  */
      const uint32_t  part = (uint32_t)(64 * 256 / (e * e));
      for (int y = ya; y <= yb; y++) {
        const int dy = y * 16 + 8 - Y;
        for (int x = xa; x <= xb; x++) {
          const int      dx = x * 16 + 8 - X;
          const uint32_t d = (uint32_t)(dx * dx + dy * dy) * part >> 16;
          if (d < 64 && fade[d]) blend(p, x, y, r, g, b, al * fade[d] >> 8, 256);
        }
      }
    }
  }
}

static void draw_leaves(const lvp_raw_t &p)
{
  static const uint8_t COL[5][3] = { { 158, 84, 26 }, { 184, 115, 31 }, { 115, 61, 23 }, { 140, 107, 36 }, { 153, 56, 20 } };
  const layer_t &l = layer[3];
  const fall_t  *f = falls_of(3);
  const float    dark = 1 - 0.75f * cur.night / 8;
  for (int i = 0; i < l.n; i++) {
    const fall_t &o = f[i];
    const float   s = (3 + 6.5f * o.size * o.size) * K, b = s * (0.18f + 0.26f * fabsf(sinf(o.turn * 1.3f)));
    const float   cx = o.x * W, cy = (0.08f + 0.84f * o.y) * H + sinf(o.turn * 0.8f) * 9 * K, ca = cosf(o.turn), sa = sinf(o.turn);
    const uint8_t *col = COL[min(4, (int)(o.light * 5))];
    for (int y = max((int)p.y0, (int)(cy - s - 1)); y <= min((int)p.y1, (int)(cy + s + 1)); y++)
      for (int x = max((int)p.x0, (int)(cx - s - 1)); x <= min((int)p.x1, (int)(cx + s + 1)); x++) {
        const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, u = (dx * ca + dy * sa) / s, v = fabsf(dy * ca - dx * sa);
        if (u <= -1 || u >= 1 || v > b + 0.5f) continue;
        const float w = b * powf(1 - u * u, 0.8f), c = clampf(w + 0.5f - v, 0, 1);
        const float q = (v < 0.5f * K ? 0.72f : 1 + 0.18f * u) * dark;                    /* its rib is darker */
        if (c > 0) blend(p, x, y, (int)(col[0] * q), (int)(col[1] * q), (int)(col[2] * q), (int)(256 * c), 256);
      }
  }
}

#if SKY_LEAN
static bool in_tiles = false;              /* only the tiles are drawn, not all of the page */
static bool digits_new = false;            /* the ground has the clock of now, the page not yet */
#endif

/*  Where the picture leaves the night sky dark; some twinkle. */
static void draw_stars(const lvp_raw_t &p)
{
  const float n = clampf(cur.night / 8.0f * 2 - 1, 0, 1);
  for (int k = 0; k < STARS; k++) {
    const star_t &s = star[k];
    if (s.x + 1 < p.x0 || s.x > p.x1 || s.y + 1 < p.y0 || s.y > p.y1) continue;
#if SKY_LEAN                               /* where the ground is not new it is still there */
    if (in_tiles && !tile[s.y / TILE][s.x / TILE]) continue;
#endif
    const uint32_t q = sky_at(s.x, s.y);
    const float    l = ((q >> 16) + (q >> 8 & 255) + (q & 255)) / 3.0f;
    const float    b = s.bright * n * clampf(1 - (l - 24) * 0.06f, 0, 1) * (0.72f + 0.28f * sinf(tempo * s.speed + s.at));
    const int      big = K > 1.1f ? 2 : 1;
    for (int j = 0; j < big; j++)
      for (int i = 0; i < big; i++) {
        const int a = (int)(b * (i | j ? 0.45f : 1));
        const int x = s.x + i, y = s.y + j;
        if (a > 3 && x >= p.x0 && x <= p.x1 && y >= p.y0 && y <= p.y1) blend(p, x, y, 235, 242, 255, a, 0);
      }
  }
}

/*  The flash lights the clouds around it; the bolt stands behind the pane. */
static void draw_flash(const lvp_raw_t &p)
{
  for (int y = p.y0; y <= p.y1; y++) {
    const float gy = expf(-((y / K - 12) * (y / K - 12)) / 7225);
    for (int x = p.x0; x <= p.x1; x++) {
#if SKY_LEAN
      const int open = seen[y * W + x];
      if (open & 1) continue;              /* the drops at rest stay dark before it        */
#else
      const int open = 255 - (dimmed[y * W + x] >> 24);
#endif
      const int g = (int)(flash_gx[x] * gy) * open >> 8;
      const int b = x < bolt_x || x >= bolt_x + BOLT_W ? 0 : (int)(bolt[y * BOLT_W + x - bolt_x] * flash.f * 0.75f) * open >> 8;
      if (g < 5 && b < 5) continue;
      uint16_t *o = p.px + y * p.stride + x, c = p.swap ? (uint16_t)(*o >> 8 | *o << 8) : *o;
      const int k = 256 + (g * 666 >> 8);
      int       r = ((c >> 11) * 264 >> 5) * k + 24 * g, gr = ((c >> 5 & 63) * 130 >> 5) * k + 22 * g, bl = ((c & 31) * 264 >> 5) * k + 40 * g;
      r  = min(r >> 8, 255);
      gr = min(gr >> 8, 255);
      bl = min(bl >> 8, 255);
      r  += (225 - r) * b >> 8;
      gr += (228 - gr) * b >> 8;
      bl += (252 - bl) * b >> 8;
      c  = pack(max(r, 0), max(gr, 0), max(bl, 0), x, y);
      *o = p.swap ? (uint16_t)(c >> 8 | c << 8) : c;
    }
  }
}

/*  Of all that moves what lies in p. `only`: as in draw_guests(). */
static void draw_moving(const lvp_raw_t &p, const uint8_t *only = NULL)
{
  if (cur.pic == P_CLEAR && cur.night > 4) draw_stars(p);
  draw_guests(p, only);
  if (cur.kind == SNOW) draw_flakes(p);
  if (cur.kind == DRY && layer[3].n) draw_leaves(p);
  if (cur.kind == RAIN) draw_streaks(p);
  if (flash.f > 0) draw_flash(p);
  if (cur.kind == RAIN) for (int i = 0; i < n_runs; i++) if (touches(reach_of(drop[runs[i]]), p)) draw_drop(p, drop[runs[i]]);
}

static lvp_raw_t page;                     /* what of the page is being drawn            */

#if SKY_LEAN
#define MANY 200                           /* drops at rest that reach into one row of tiles */

/*  The drops at rest that reach into p: those of `at`, or with n < 0 any. */
static void draw_rest(const lvp_raw_t &p, const uint16_t *at, int n)
{
  for (int i = 0; i < (n < 0 ? drops : n); i++) {
    const int k = n < 0 ? i : at[i];
    if (touches(reach[k], p)) draw_drop(p, drop[k]);
  }
}

/*  All of the picture that lies in `page`, from the ground up. */
static void draw_whole(int half)
{
  const int mid = (page.y0 + page.y1 + 1) / 2, from = half ? mid : page.y0, to = half ? page.y1 : mid - 1, w = page.x1 - page.x0 + 1;
  lvp_raw_t p = page;
  for (int y = from; y <= to; y += TILE) {
    p.y0 = y;
    p.y1 = min(y + TILE - 1, to);
    for (int j = p.y0; j <= p.y1; j++) {
      uint8_t *s = seen + j * W;
      for (int x = p.x0; x <= p.x1; x++) s[x] &= 254;
      memcpy(p.px + j * p.stride + p.x0, ground + j * W + p.x0, w * 2);
    }
    if (cur.kind == RAIN) draw_rest(p, NULL, -1);
    draw_moving(p);
  }
}

/*  Notes in which tiles something moves now. */
static void note(void)
{
  for (auto &r : tile) for (uint8_t &t : r) t &= ~(MOVES | RUNS);
  if (cur.kind == RAIN) {
    const float tan = slope(cur), wide = sqrtf(1 + tan * tan);           /* as in draw_streaks() */
    for (int k = 0; k < 2; k++) {
      const layer_t &l  = layer[k];
      const fall_t  *f  = falls_of(k);
      const float    hw = l.w / 2 * K * wide + 1.5f;
      for (int i = 0; i < l.n; i++) {
        const float y0 = f[i].y * (PH + l.len) - l.len, X = (f[i].x * PW + (y0 - PH / 2) * tan) * K;
        const float ya = max(y0 * K, 0.0f), yb = min(y0 * K + l.len * (0.6f + 0.8f * f[i].size) * K, H - 1.0f);
        for (int y = (int)ya; y <= (int)yb; y = (y / TILE + 1) * TILE) {
          const float a = X + (y - y0 * K) * tan, b = a + min(TILE - y % TILE, (int)yb + 1 - y) * tan;
          touch(min(a, b) - hw, y, max(a, b) + hw, y, MOVES);
        }
      }
    }
    for (int i = 0; i < n_runs; i++) touch(drop[runs[i]], MOVES | RUNS);
  }
  if (cur.kind == SNOW)
    for (int k = 0; k < 4; k++) {                                        /* as in draw_flakes()  */
      const fall_t *f = falls_of(k);
      for (int i = 0; i < layer[k].n; i++) {
        const float e = flake_r[k][min((int)(f[i].size * 8), 7)] + 1, y = (f[i].y * (PH + 16) - 8) * K;
        const float x = (f[i].x * PW + sinf(f[i].turn) * (2 + layer[k].w * 2)) * K;
        touch(x - e, y - e, x + e, y + e, MOVES);
      }
    }
  if (cur.kind == DRY) {                                                 /* as in draw_leaves()  */
    const fall_t *f = falls_of(3);
    for (int i = 0; i < layer[3].n; i++) {
      const float e = (3 + 6.5f * f[i].size * f[i].size) * K + 2, x = f[i].x * W;
      const float y = (0.08f + 0.84f * f[i].y) * H + sinf(f[i].turn * 0.8f) * 9 * K;
      touch(x - e, y - e, x + e, y + e, MOVES);
    }
  }
  static bool    parts = false;            /* something wide of which a part goes on at a time */
  const bool     had = parts;
  const shape_t *s;
  parts = false;
  for (int n = guests_shapes(&s, NULL); n > 0; n--, s++) {
    if (s->flags & SHF_PART) parts = true;
    if (!(s->flags & SHF_STILL)) touch(s->x0, s->y0, s->x1, s->y1, s->flags & SHF_PART ? WAS : MOVES);
  }
  if (had && !parts) touch(0, 0, W, H, WAS);                             /* it has gone          */
  if (flash.f > 0) for (auto &r : tile) for (uint8_t &t : r) t |= MOVES;
}

/*  What moves now was there in the next picture's past. */
static void turn_tiles(void)
{
  for (auto &r : tile) for (uint8_t &t : r) t = (t & MOVES ? WAS : 0) | (t & RUNS ? REST : 0);
}

void wsky_draw(LvPaint &s)
{
  if (!s.raw(&page)) return;
  page.x1 = min<int32_t>(page.x1, W - 1);
  page.y1 = min<int32_t>(page.y1, H - 1);
  if (page.x0 > page.x1 || page.y0 > page.y1) return;
  both(draw_whole);
  digits_new = false;
  memset(tile, 0, sizeof(tile));
  note();
}

/*  The tiles of a row that change: from the ground up in the page, then to the glass. Two rows side by
 *  side share no pixels, so each core takes every other one. */
static void draw_tiles(int half)
{
  for (int j = half; j < TH; j += 2) {
    const uint8_t *t = tile[j];
    lvp_raw_t      p = page;
    p.y0 = max<int32_t>(page.y0, j * TILE);
    p.y1 = min<int32_t>(page.y1, j * TILE + TILE - 1);
    if (p.y0 > p.y1) continue;
    bool any = false, rest = false;
    for (int i = 0; i < TW; i++) {
      if (!t[i]) continue;
      const int x0 = i * TILE, n = min(TILE, W - x0);
      any = true;
      for (int y = p.y0; y <= p.y1; y++) {
        uint8_t        *s = seen + y * W + x0;
        const uint16_t *g = ground + y * W + x0;
        uint16_t       *o = p.px + y * p.stride + x0;
        if (t[i] & REST) { rest = true; for (int x = 0; x < n; x++) s[x] &= 254; }
        else if (cur.kind == RAIN) {       /* a drop at rest stays as it is                */
          for (int x = 0; x < n; x++) if (!(s[x] & 1)) o[x] = g[x];
          continue;
        }
        memcpy(o, g, n * 2);
      }
    }
    if (!any) continue;
    if (rest && cur.kind == RAIN) {
      uint16_t at[MANY];
      int      n = 0;
      for (int i = 0; i < drops && n >= 0; i++)
        if (touches(reach[i], p)) { if (n < MANY) at[n++] = (uint16_t)i; else n = -1; }
      for (int i = 0; i < TW; i++) {
        if (!(t[i] & REST)) continue;
        lvp_raw_t q = p;
        q.x0 = i * TILE;
        while (i + 1 < TW && (t[i + 1] & REST)) i++;
        q.x1 = min(i * TILE + TILE, W) - 1;
        draw_rest(q, at, n);
      }
    }
    draw_moving(p, t);
    for (int i = 0; i < TW; i++) {
      if (!t[i]) continue;
      const int from = i;
      while (i + 1 < TW && t[i + 1]) i++;
      lvp_show(from * TILE, p.y0, min((i + 1) * TILE, W) - from * TILE, p.y1 - p.y0 + 1);
    }
  }
}
#else
static void draw_moving(int half)
{
  static const int ROWS = 8;               /* what is drawn into stays in the cache       */
  const int        mid = (page.y0 + page.y1 + 1) / 2, from = half ? mid : page.y0, to = half ? page.y1 : mid - 1;
  lvp_raw_t        p = page;
  for (int y = from; y <= to; y += ROWS) {
    p.y0 = y;
    p.y1 = min(y + ROWS - 1, to);
    draw_moving(p);
  }
}

void wsky_draw(LvPaint &s)
{
  s.pushImage(0, 0, STRIDE, H, ground);
  if (!s.raw(&page)) return;
  page.x1 = min<int32_t>(page.x1, W - 1);
  page.y1 = min<int32_t>(page.y1, H - 1);
  if (page.x0 <= page.x1 && page.y0 <= page.y1) both(draw_moving);
}
#endif

/*----- from outside ------------------------------------------------------------------------------------------*/

static look_t   asked;                     /* the sky in work, or the last one made       */
static bool     any_asked = false, missing = false;
static uint32_t next_ms = 0, last_ms = 0;
static struct { uint32_t from, n, all, ground; bool said; } rate;            /* for the log; `ground`: its
                                              microseconds, or the tiles that were drawn  */
static uint32_t began = 0, top_ms = 0;     /* the picture in work; the last clock         */

static bool moving(void) { return cfg.sky_anim != 0; }

/*  Takes over a sky that is ready. */
static bool take_over(void)
{
  if (job_state != READY) return false;
  __sync_synchronize();
  uint32_t *px = job.out;
  job_state = IDLE;
  if (!px && job.again) {                  /* the old one stays; asked for again at the next minute */
    Log.println("sky: no memory to make it");
    any_asked = false;
    return false;
  }
  if (!px) { Log.println("sky: could not be made"); missing = true; return false; }

  static const float LIGHT[4][3] = { { 226, 234, 245 }, { 208, 213, 250 }, { 247, 250, 255 }, { 150, 166, 205 } };
  const look_t was = cur;
#if SKY_LEAN
  const bool   first = !shown;
#else
  const bool   first = !sky;
  heap_caps_free(sky);
  sky = px;
#endif
  cur = job.look;
  const float n = cur.night / 8.0f;
  for (int c = 0; c < 3; c++) {
    const float *day = LIGHT[cur.kind == SNOW ? 2 : cur.pic == P_STORM ? 1 : 0];
    light[c] = mixf(day[c], cur.kind == SNOW ? day[c] * 0.62f : LIGHT[3][c], n);
  }
  set_tint(cur, tint);
  gleam = mixf(cur.pic == P_STORM ? 1.45f : 1, 1.75f, n);
  const bool other = first || cur.kind != was.kind || cur.pic != was.pic;
#if SKY_LEAN
  for (int c = 0; c < 3; c++) for (int i = 0; i <= 32; i++) arc_tint[c][i] = (uint8_t)(255 - (i * (256 - tint[c]) >> 5));
  if (!other && !memcmp(&cur, &was, sizeof(cur))) return true;            /* only the sun went on */
#else
  if (other) travel = 0;
  set_lap(lap);
  all_new = true;
#endif
  set_layers(other || abs(cur.amount - was.amount) > 3);
  rate = {};
  Log.printf("sky: %s, amount %u/16, night %u/8, %u Bft, made in %lu ms\n", cur.kind == FOG ? "fog" : cur.kind == DRY && cur.pic == P_RAIN ? "overcast" : PIC[cur.pic],
             (unsigned)cur.amount, (unsigned)cur.night, (unsigned)cur.bft, (unsigned long)job.ms);
  return true;
}

#if SKY_LEAN
/*  Whether there is anything in this sky that ever moves. */
static bool lively(void)
{
  return cur.kind == RAIN || cur.kind == SNOW || (cur.kind == DRY && layer[3].n) || cur.pic == P_STORM || (cur.pic == P_CLEAR && cur.night > 4);
}

/*  What lay_over() needs may be missing for the second or two that a fetch takes. Then a sky that is
 *  made is kept, and what stands before it is laid over it as soon as there is room. */
static bool     bare = false;              /* the ground is made, and nothing laid over it yet */
static bool     late = false;              /* that or the clock's minute is still to be done   */
static uint32_t late_ms = 0;               /* since when                                  */

static bool     told = false;              /* the log knows of it                         */

static void lay_failed(void)
{
  if (!late) { late_ms = millis(); told = false; }
  late = true;
#ifdef ESP_PLATFORM
  if (told || millis() - late_ms < 5000) return;
  told = true;
  Log.printf("sky: waits for memory, %u kB free, the largest piece %u kB\n", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024));
#endif
}
static void lay_done(void)
{
  if (late) Log.printf("sky: finished %lu ms later, memory was short\n", (unsigned long)(millis() - late_ms));
  late = false;
}
/*  Whether there is room for it now. While there is not, it is looked for five times a second. */
static bool room(void)
{
  static bool     none = false;
  static uint32_t looked = 0;
  if (none && millis() - looked < 200) return false;
  looked = millis();
  none = !lay_t().take(TEXT.x1 - TEXT.x0, TEXT.y1 - TEXT.y0, W);
  if (none) lay_failed();
  return !none;
}

static const int    EDGE = 23;             /* of CLOCK: only the shadow reaches there     */
static const rect_t DIGITS = { (int16_t)(CLOCK.x0 + EDGE), (int16_t)(CLOCK.y0 + EDGE), (int16_t)(CLOCK.x1 - EDGE), (int16_t)(CLOCK.y1 - EDGE) };

bool wsky_prepare(const wsky_arc_t &a, void (*paint)(LvPaint &))
{
  look_t want;
  if (missing || !begin()) return false;
  if (job_state == IDLE) {
    if (!look_now(&want)) { if (!any_asked) return shown; want = asked; }
    if (any_asked && want.kind == asked.kind && abs(want.amount - asked.amount) == 1) want.amount = asked.amount;
    /*  The sun and the moon are part of the ground: a step of theirs makes it anew, too. All that
     *  moves stands still meanwhile, so with much of that the steps are longer. */
    if (!any_asked || memcmp(&want, &asked, sizeof(want)) || a.ry != drawn.ry || a.body != drawn.body || a.key != drawn.key ||
        abs(a.x - drawn.x) + abs(a.y - drawn.y) >= (lively() ? 16 : 6) * K) {
      if (build_start(want, a)) {
        asked     = want;
        any_asked = true;
        drawn     = a;
        bare      = late = false;          /* what was still to be done is made anew      */
      }
      else if (no_room) any_asked = false; /* the old one stays; again at the next minute */
      else {
        missing = true;
        shown   = false;
        Log.println("sky: pictures missing, the page stays without (update the data on the status page)");
        return false;
      }
    }
  }
  const uint32_t t0 = millis();
  if (job_state == READY && room()) {      /* until then the old one stays                */
    if (take_over()) bare = true;
    else {
      late         = false;
      drawn.minute = 0;                    /* the clock goes on over the old one          */
      if (missing) shown = false;
    }
  }
  if (bare) {
    shown = lay_over(drawn, ALL, TEXT, 0, paint);
    if (shown) {
      bare         = false;
      drawn.minute = a.minute;
      top_ms       = millis() - t0;
      lay_done();
      set_planets(true);
    }
    else lay_failed();
  }
  else if (job_state == IDLE && shown && a.minute != drawn.minute) {
    if (lay_over(drawn, DIGITS, CLOCK, EDGE - 1, paint)) {
      drawn.minute = a.minute;
      digits_new   = true;
      top_ms       = millis() - t0;
      lay_done();
    }
    else lay_failed();
  }
  if (job_state == IDLE && !bare && a.minute == drawn.minute) late = false;
  if (shown) set_planets(false);
  return shown;
}

/*  The tiles that are marked, in the page on the glass. */
static bool show_tiles(int y0)
{
  page = { lvp_page(), SCREEN_W, 0, y0, W - 1, H - 1, PANEL_SWAPPED };
  if (!page.px) return false;
  in_tiles = true;
  both(draw_tiles);
  in_tiles = false;
  return true;
}

bool wsky_show(int y0)
{
  if (!shown) return false;
  if (job_state != IDLE) return true;      /* the sky in work brings the clock along      */
  if (!digits_new) return false;
  digits_new = false;
  turn_tiles();                            /* the planets may have gone on                */
  note();
  touch(DIGITS.x0, DIGITS.y0, DIGITS.x1 - 1, DIGITS.y1 - 1, REST);
  return show_tiles(y0);
}

bool wsky_step(bool *anew, int *y0, int *)
{
  *anew = !missing && (job_state == READY || (late && job_state == IDLE)) && room();
  if (*anew) return true;
  const uint32_t now = millis();
  if (!shown || job_state != IDLE || !moving() || (int32_t)(now - next_ms) < 0) return false;
  next_ms = now + FRAME_MS;
  const uint32_t t0 = micros();
  const float    real = (now - last_ms) / 1000.0f, dt = min(real, LATE_MS / 1000.0f) * cfg.sky_speed / 100;
  const bool     had = guests_now() != G_NONE;
  last_ms = now;
  move_guests(now, dt, real);
  if (!lively() && !had && guests_now() == G_NONE) { next_ms = now + 1000; return false; }

  turn_tiles();
  tempo += dt;
  move_layers(dt);
  move_flash(dt);
  if (cur.kind == RAIN) { wet(dt); set_reach(); }
  note();
  if (cur.pic == P_CLEAR && cur.night > 4) {                              /* a third of the stars twinkle */
    static int turn = 0;
    turn = (turn + 1) % 3;
    for (int i = turn; i < STARS; i += 3) tile[star[i].y / TILE][star[i].x / TILE] |= WAS;
  }

  if (!show_tiles(*y0)) return false;

  if (!rate.from) rate.from = now;
  if (!rate.said) for (auto &r : tile) for (uint8_t t : r) rate.ground += t != 0;
  began = t0;
  wsky_done();
  return false;
}
#else
bool wsky_prepare(const wsky_arc_t &a, void (*paint)(LvPaint &))
{
  static bool have_top = false;
  look_t      want;
  if (missing || !begin()) return false;
  if (job_state == IDLE && look_now(&want) && (!any_asked || memcmp(&want, &asked, sizeof(want)))) {
    asked     = want;
    any_asked = true;
    if (!build_start(want, a)) {
      missing = true;
      Log.println("sky: pictures missing, the page stays without (update the data on the status page)");
      return false;
    }
  }
  take_over();
  if (!sky) return false;

  static bool was_moving = true;
  if (moving() != was_moving) {            /* the status page has stopped it, or started  */
    was_moving = moving();
    all_new    = true;
    flash.on   = false;
    flash.f    = 0;
  }
  /*  Mostly only the clock has changed. The sun or the moon goes on in steps of some pixels, for
   *  each of them takes longer than the clock. */
  draw_into(false);
  const uint32_t t0    = millis();
  const bool     other = !have_top || a.ry != drawn.ry, whole = other || all_new || a.body != drawn.body || a.key != drawn.key;
  if (other) shape(a.ry);
  if (whole) {
    set_glow(a.body, cur);
    if (!make_top(a, ALL, paint)) return false;
    memcpy(shade, edge, (size_t)W * H);
    if (!make_shadow(TEXT, 0)) return false;
    add_glow(a, ALL);
    plain->shares = 0;
    set_dimmed(ALL);
    have_top = all_new = true;
    drawn    = a;
  }
  else {
    if (a.minute != drawn.minute) {
      if (!make_top(drawn, CLOCK, paint) || !make_shadow(CLOCK, 22)) return false;
      add_glow(drawn, CLOCK);
      set_dimmed(CLOCK);
      part = 0;                            /* the next ground has the old clock           */
      ground_rect(CLOCK.x0, CLOCK.y0, CLOCK.x1, CLOCK.y1);
      drawn.minute = a.minute;
      top_ms       = millis() - t0;
    }
    if (abs(a.x - drawn.x) + abs(a.y - drawn.y) >= 4 * K) {
      const int    e = max((int)glow_far, (int)ceilf(8 * K)) + 2;             /* without a glow the dot itself: weather_arc.cpp */
      const rect_t r = { (int16_t)max(min(a.x, drawn.x) - e, 0), (int16_t)max(min(a.y, drawn.y) - e, 0),
                         (int16_t)min(max(a.x, drawn.x) + e, W), (int16_t)min(max(a.y, drawn.y) + e, H) };
      if (!make_top(a, r, paint)) return false;
      add_glow(a, r);
      set_dimmed(r);
      part = 0;
      ground_rect(r.x0, r.y0, r.x1, r.y1);
      drawn  = a;
      top_ms = millis() - t0;
    }
  }
  if (all_new) {
    band_y0 = 0;
    band_y1 = H;
    both(ground_band);
    all_new = false;
    part    = 0;
  }
  set_planets(whole);
  return true;
}

bool wsky_show(int) { return false; }

bool wsky_step(bool *anew, int *y0, int *y1)
{
  *anew = false;
  if (job_state == READY) { *anew = take_over(); return *anew; }
  const uint32_t now = millis();
  if (!sky || !moving() || (int32_t)(now - next_ms) < 0) return false;
  const uint32_t t0 = micros();
  next_ms = now + FRAME_MS;
  const float real = (now - last_ms) / 1000.0f, dt = min(real, LATE_MS / 1000.0f) * cfg.sky_speed / 100;
  last_ms = now;

  const bool  still = cur.pic == P_CLEAR && cur.night == 8;              /* a starry sky     */
  const float drift = cur.side / 8.0f * (still ? 0.35f : 1) * (0.5f + 0.62f * cur.bft);         /* pixels of 480 a second */
  tempo += dt;
  const float speed = 0.8f * drift * K;
  travel = fmodf(travel + dt * speed, (float)LAP);
  fog_way += dt * cur.side / 8.0f * (0.07f + 0.035f * cur.bft);
  move_layers(dt);
  move_flash(dt);
  move_guests(now, dt, real);
  if (cur.kind == RAIN) { wet(dt); set_reach(); }

  /*  Drops that have come or gone, also where the next ground is made already. */
  static int parts = PARTS_MAX;
  if (spots) {
    both(ground_spots);
    if (part) {
      draw_into(true);
      spots_y1 = H * part / parts;
      both(ground_spots);
      spots_y1 = H;
      draw_into(false);
    }
  }
  spots = 0;
  /*  The clouds go on all at once and in steps too small to be seen, so the next ground is made on
   *  the side; the slower they are the more time there is for it. In rain it takes longest and the
   *  steps show least, for the sky is blurred. The banks of the fog move so softly that a band of
   *  them after the other will do. */
  static bool lit = false;               /* a flash in the picture before           */
  const bool  fog = cur.kind == FOG;
  if (!part || fog) {
    parts = fog ? BANDS : (int)clampf(SKY_STEP * 1000 / FRAME_MS / max(fabsf(speed) * cfg.sky_speed / 100, 0.1f), PARTS_MIN, PARTS_MAX);
    if (cur.kind == RAIN) parts = max(parts, 4 + cur.amount / 4);
    part %= parts;
    if (!fog) set_lap(next_lap);
  }
  band_y0 = H * part / parts;
  band_y1 = H * (part + 1) / parts;
  if (cur.kind == RAIN) {
    const int keep = (int)(256 * expf(-dt * parts * wet_now.dry));
    for (int i = band_y0 * W; i < band_y1 * W; i++) trail[i] = (uint8_t)(trail[i] * keep >> 8);
  }
  if (!fog) draw_into(true);
  both(ground_band);
  part = (part + 1) % parts;
  *y0 = fog ? band_y0 : H;
  *y1 = fog ? band_y1 : 0;
  if (!fog && !part) {                   /* it is ready                             */
    uint16_t *was = ground;
    ground      = next_ground;
    next_ground = was;
    lap         = next_lap;
    *y0 = 0;
    *y1 = H;
  }
  draw_into(false);
  /*  With nothing before the clouds there is no more to draw; the stars twinkle with them. */
  if (cur.kind == RAIN || cur.kind == SNOW || (cur.kind == DRY && layer[3].n) || flash.f > 0 || lit) { *y0 = 0; *y1 = H; }
  lit = flash.f > 0;
  /*  A guest: the rows where it is and those where it was. */
  static int     was_y0 = H, was_y1 = 0;
  const shape_t *s;
  int            moving_from, is_y0 = H, is_y1 = 0;
  for (int n = guests_shapes(&s, &moving_from), i = moving_from; i < n; i++) { is_y0 = min<int>(is_y0, s[i].y0); is_y1 = max<int>(is_y1, s[i].y1 + 1); }
  *y0 = max(min(*y0, min(is_y0, was_y0)), 0);
  *y1 = min(max(*y1, max(is_y1, was_y1)), H);
  was_y0 = is_y0;
  was_y1 = is_y1;

  if (!rate.from) rate.from = now;
  began        = t0;
  rate.ground += micros() - t0;
  if (*y0 < *y1) return true;
  wsky_done();
  return false;
}
#endif

/*  Once for each sky the log says how fast it runs. */
void wsky_done(void)
{
  if (!began) return;
  const uint32_t us = micros() - began, rest = millis() + us / 4000;
  if ((int32_t)(rest - next_ms) > 0) next_ms = rest;         /* net_task and loop() share the core */
  began = 0;
#ifdef LVGL_TEST                           /* what each guest takes, once it has gone, and the sky without one */
  static struct { char id[GUEST_ID]; look_t look; uint32_t n, all, most, from; } of = {};
  if (strcmp(guests_name(), of.id) || memcmp(&cur, &of.look, sizeof(cur))) {
    if (of.n)
      Log.printf("guest: %s in %s %d/16%s, %.1f s, %.1f pictures/s, %.1f ms each, at most %.1f ms\n", *of.id ? of.id : "nobody",
                 PIC[of.look.pic], of.look.kind == FOG ? 0 : of.look.amount, of.look.night > 4 ? " at night" : "", (millis() - of.from) / 1000.0f,
                 of.n * 1000.0f / max<uint32_t>(millis() - of.from, 1), of.all / 1000.0f / of.n, of.most / 1000.0f);
    of = {};
    of.from = millis();
    of.look = cur;
    strlcpy(of.id, guests_name(), sizeof(of.id));
  }
  of.n++;
  of.all += us;
  of.most = max(of.most, us);
#endif
  if (rate.said) return;
  rate.n++;
  rate.all += us;
  const uint32_t ms = millis() - rate.from;
  if (ms < RATE_MS) return;
  rate.said = true;
#if SKY_LEAN
  Log.printf("sky: %.1f pictures/s, %.1f ms each, %.1f %% of the sky drawn; %d drops, %d falling; the clock or the sun last took %lu ms\n",
             rate.n * 1000.0f / ms, rate.all / 1000.0f / rate.n, rate.ground * 100.0f / rate.n / (TW * TH), drops,
             layer[0].n + layer[1].n + layer[2].n + layer[3].n, (unsigned long)top_ms);
#else
  Log.printf("sky: %.1f pictures/s, %.1f ms each, %.1f of them for the ground; %d drops, %d falling; the "
             "clock or the sun last took %lu ms\n", rate.n * 1000.0f / ms, rate.all / 1000.0f / rate.n,
             rate.ground / 1000.0f / rate.n, drops, layer[0].n + layer[1].n + layer[2].n + layer[3].n, (unsigned long)top_ms);
#endif
}

uint32_t wsky_wait(uint32_t most)
{
#if SKY_LEAN
  if (!shown || job_state != IDLE || !moving()) return most;
#else
  if (!sky || !moving()) return most;
#endif
  const int32_t left = (int32_t)(next_ms - millis());
  return left < 5 ? 5 : min<uint32_t>(left, most);
}
#endif /* PANEL_SKY */

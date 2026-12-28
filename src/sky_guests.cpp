/*======================================================================================
 *  sky_guests - see include/sky_guests.h
 *
 *  From the top: the light, the list of shapes and the pen that fills it, the guests of the
 *  firmware, the one from a file, which of them comes when, and last the rows of the shapes.
 *====================================================================================*/
#include "sky_shapes.h"

#if PANEL_SKY
#include <new>
#include "app.h"
#include "astro.h"
#include "guest_store.h"
#include "logring.h"
#include "sat_pass.h"
#include "esp_heap_caps.h"

#define STORE_BYTES 6144                   /* the guest itself: nine rockets              */

static uint32_t seed = 0;
static float rnd(void)                     /* 0 .. 1 */
{
#ifdef ESP_PLATFORM
  if (!seed) seed = esp_random() | 1;
#else
  if (!seed) seed = 88172645u;
#endif
  seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
  return (float)(seed >> 8) * (1.0f / 16777216);
}
static float between(float a, float b) { return a + (b - a) * rnd(); }
static int   pick(int n)               { return min((int)(rnd() * n), n - 1); }

/*----- memory --------------------------------------------------------------------------*/

static shapes_t list = {};                 /* the planets, then the guest                 */
static int      first = 0;                 /* where the guest begins                      */
static float   *hash;                      /* 256 of them, 0 .. 1                         */
static uint8_t *store;                     /* where the guest is built                    */
typedef struct { int32_t foot, step, light; } ray_t;                    /* in 65536ths of a colour of curtain[] */
static ray_t   *ray;                       /* the northern lights: 2 x ARC_W              */
#define AURORA_PARTS (SKY_LEAN ? 4 : 1)    /* one of them is made anew for each picture   */

static void make_curtain(void);
#define CURTAIN     256
static uint8_t (*curtain)[4];              /* the northern lights' colours, from below upwards */
static uint8_t  *fade;                     /* 256: how a glow fades, by the square of the distance */

static bool begin(void)
{
  static int8_t ok = -1;
  if (ok < 0) {
    auto get = [](size_t n) { return heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); };
    ok = (list.shape = (shape_t *)get(SHAPES_MAX * sizeof(shape_t))) && (list.point = (pt_t *)get(POINTS_MAX * sizeof(pt_t))) &&
         (hash = (float *)get(256 * sizeof(float))) && (store = (uint8_t *)get(STORE_BYTES)) &&
         (ray = (ray_t *)get(2 * ARC_W * sizeof(ray_t))) && (curtain = (uint8_t (*)[4])get(CURTAIN * 4)) &&
         (fade = (uint8_t *)get(256));
    if (!ok) Log.println("sky: no memory for guests");
    else {
      list.max_shapes = SHAPES_MAX;
      list.max_points = POINTS_MAX;
      for (int i = 0; i < 256; i++) { const float x = sinf(i * 127.1f + 3.3f) * 43758.5453f; hash[i] = x - floorf(x); }
      for (int i = 0; i < 256; i++) fade[i] = (uint8_t)(255 * (1 - sqrtf((i + 0.5f) / 256)));
      make_curtain();
    }
  }
  return ok;
}

void guests_begin(void) { begin(); }

/*  Smooth noise along a line, 0 .. 1. */
static float noise(float v)
{
  const float i = floorf(v), f = v - i;
  return mixf(hash[(int)i & 255], hash[((int)i + 1) & 255], f * f * (3 - 2 * f));
}

/*----- the light ---------------------------------------------------------------------------*/

static guest_sky_t sky = {};
sky_light_t light = {};

col_t lit(col_t c, vec_t n, float through, bool high)
{
  const float d = dot(n, light.dir), s = d > 0 ? d : -d * through;
  const col_t a = high ? col_t{ max(light.all.r, 0.74f), max(light.all.g, 0.66f), max(light.all.b, 0.62f) } : light.all, l = a + light.sun * s;
  return c * col_t{ min(l.r, 1.15f), min(l.g, 1.15f), min(l.b, 1.15f) };
}

void guests_sky(const guest_sky_t &s)
{
  static const col_t DAY[3] = { { 0.70f, 0.75f, 0.84f }, { 0.68f, 0.71f, 0.77f }, { 0.70f, 0.73f, 0.78f } };
  static const col_t SUN[3] = { { 0.42f, 0.40f, 0.35f }, { 0.30f, 0.29f, 0.26f }, { 0, 0, 0 } };
  const int    k  = s.clear ? 0 : s.overcast || !s.dry ? 2 : 1;
  const time_t t  = time(NULL);
  struct tm    lt;
  localtime_r(&t, &lt);
  sky = s;
  const float dim = s.rain ? 0.82f : s.snow ? 1.05f : s.fog ? mixf(0.93f, 0.86f, s.night) : 1;           /* snow throws light back */
  guest_store_sky({ s.temp, lt.tm_hour + lt.tm_min / 60.0f, s.bft, (uint8_t)(s.rain ? GW_RAIN : s.snow ? GW_SNOW : s.fog ? GW_FOG : !s.dry ? 0 : s.clear ? GW_CLEAR : s.overcast ? GW_OVERCAST : GW_CLOUDS),
                    (int8_t)(s.night < 0.4f ? 1 : s.night > 0.6f ? -1 : 0), (uint8_t)(lt.tm_mon + 1), (uint8_t)lt.tm_mday,
                    (int16_t)easter_day(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday), s.rate });
  light.all = mix(mix(DAY[k], { 0.36f, 0.37f, 0.46f }, s.warm), { 0.52f, 0.56f, 0.72f }, s.night) * dim;
  light.sun = mix(SUN[k], { 0.72f, 0.46f, 0.24f }, s.warm) * (1 - s.night);
  light.dir = s.warm > 0.3f ? unit({ lt.tm_hour < 12 ? -1.0f : 1.0f, 0.16f, 0.10f }) : unit({ 0.10f, 0.85f, 0.35f });
}

/*----- the list of shapes ------------------------------------------------------------------*/

shape_t *shape_new(shapes_t &l, uint8_t kind, uint8_t flags, int n)
{
  if (l.shapes >= l.max_shapes || l.points + n > l.max_points) { l.cut = true; return NULL; }
  shape_t &s = l.shape[l.shapes];
  s = {};
  s.kind  = kind;
  s.flags = flags;
  s.at    = (uint16_t)l.points;
  s.n     = (uint16_t)n;
  return &s;
}
void shape_done(shapes_t &l, shape_t *s, int n, float more)
{
  int x0 = INT16_MAX, y0 = INT16_MAX, x1 = INT16_MIN, y1 = INT16_MIN;
  for (int i = 0; i < n; i++) {
    const pt_t &p = l.point[s->at + i];
    x0 = min<int>(x0, p.x); x1 = max<int>(x1, p.x);
    y0 = min<int>(y0, p.y); y1 = max<int>(y1, p.y);
  }
  const int m = (int)ceilf(more * 16);
  s->x0 = (int16_t)((x0 - m) >> 4); s->x1 = (int16_t)((x1 + m) >> 4);
  s->y0 = (int16_t)((y0 - m) >> 4); s->y1 = (int16_t)((y1 + m) >> 4);
  if (s->x1 < 0 || s->y1 < 0 || s->x0 >= ARC_W || s->y0 >= ARC_HZ) return;
  l.points += s->n;
  l.shapes++;
}

/*----- the pen -------------------------------------------------------------------------------*/

static uint8_t  how = 0;                   /* SHF_* of what is drawn now                  */
static shape_t *shape_new(uint8_t kind, int n) { return shape_new(list, kind, how, n); }
static void     shape_done(shape_t *s, int n, float more) { shape_done(list, s, n, more); }

/*  From the page of 800 x 480 to pixels. */
static inline pt_t at_page(float x, float y) { return { fine(K * x), fine(K * y) }; }

/*  A line with round ends, `w` wide, from the colour c to `end`, fading from `a0` to `a1`. */
static void line(float x0, float y0, float x1, float y1, col_t c, col_t end, float w, float a0, float a1)
{
  shape_t *s = shape_new(SH_LINE, 3);
  if (!s) return;
  const float half = w * K / 2;
  list.point[s->at]     = at_page(x0, y0);
  list.point[s->at + 1] = at_page(x1, y1);
  list.point[s->at + 2] = { fine(half), 0 };
  s->a  = part8(a0);
  s->a2 = part8(a1);
  set_col(s->c, c);
  set_col(s->c2, end);
  shape_done(s, 2, half + 1);
}
static void line(float x0, float y0, float x1, float y1, col_t c, float w, float a0 = 1, float a1 = -1)
{
  line(x0, y0, x1, y1, c, c, w, a0, a1 < 0 ? a0 : a1);
}
static void round_one(uint8_t kind, float x, float y, col_t c, float r, float a)
{
  shape_t *s = a > 0.01f ? shape_new(kind, 2) : NULL;
  if (!s) return;
  list.point[s->at]     = at_page(x, y);
  list.point[s->at + 1] = { fine(r * K), 0 };
  s->a = part8(a);
  set_col(s->c, c);
  shape_done(s, 1, r * K);
}
/*  A light: nearly white in the middle, its colour around that. */
static void lamp(float x, float y, col_t c, float r, float a = 1) { round_one(SH_GLOW, x, y, c, r * 3.2f, a); }
/*  Its light on the air around. */
static void wash(float x, float y, col_t c, float r, float a)     { round_one(SH_WASH, x, y, c, r, a); }

/*----- models ------------------------------------------------------------------------------------*/

frame_t frame(float psi, float bank, float e)
{
  const float c = cosf(psi), s = sinf(psi), cb = cosf(bank), sb = sinf(bank), ce = cosf(e), se = sinf(e);
  return { { c, 0, s }, { s * cb, -sb, -c * cb }, { s * sb, cb, -c * sb }, { 0, -se, -ce }, ce, se };
}
vec_t facing(const frame_t &f, const vec_t *p, int n)
{
  const vec_t v = unit(cross(p[1] - p[0], p[n - 1] - p[0]));
  return dot(v, f.eye) < 0 ? v * -1 : v;
}
int outline(const frame_t &f, float x, float y, float s, const float (*axis)[2], int n, float *px, float *py)
{
  float dx, dy;
  flat(f, f.h, &dx, &dy);
  const float l = max(sqrtf(dx * dx + dy * dy), 1e-3f), side = dy / l > 0 ? 1 : -1, nx = -dy / l * side, ny = dx / l * side;
  for (int i = 0; i < n; i++) {
    const float e = max(axis[i][1], 0.28f / s) * s;
    float       qx, qy;
    flat(f, at(f, axis[i][0], 0, 0), &qx, &qy);
    px[i] = x + qx * s - nx * e; px[2 * n - 1 - i] = x + qx * s + nx * e;
    py[i] = y + qy * s - ny * e; py[2 * n - 1 - i] = y + qy * s + ny * e;
  }
  return 2 * n;
}

/*----- the guests -------------------------------------------------------------------------------------*/

struct Guest {
  bool    done = false;
  uint8_t flags = 0;                       /* SHF_*                                       */
  virtual ~Guest() {}
  virtual void step(float dt, float real) = 0;
  virtual void draw(void) = 0;
};

#include "sky_guests_night.h"

/*  One from a file: how it looks and moves, and when it is over, is written there. */
static guest_file_t *file = NULL;          /* has been read and comes next                */
struct FileGuest : Guest {
  guest_file_t *f = file;
  guest_run_t  *r = NULL;
  float         t = 0;
  FileGuest()
  {
    const time_t n = time(NULL);
    struct tm    lt;
    localtime_r(&n, &lt);
    file = NULL;
    if (f) r = guest_start(f, { (float)sky.bft, sky.side, isnan(sky.temp) ? 15 : sky.temp, sky.night > 0.5f ? 1.0f : 0.0f, lt.tm_mon + 1, sky.moon, sky.moon_x, sky.moon_y, rnd, sky.open, sky.glare });
    done = !r;
  }
  ~FileGuest() { guest_run_free(r); guest_free(f); }
  void step(float dt, float) override { t += dt; done = !r || guest_ends(r, t); }
  void draw(void) override            { if (r) guest_picture(r, t, &list); }
};

/*----- which of them comes, and when -----------------------------------------------------------------------*/

static Guest   *guest = NULL;
static guest_t  here = G_NONE;
static char     last[GUEST_ID] = "";       /* the latest one                              */
static bool     waits = false;             /* due_ms is set                               */
static uint32_t due_ms = 0;
static int      seen = 256;                /* the same for a whole visit                  */

guest_t     guests_now(void)  { return here; }
const char *guests_name(void) { return here == G_NONE ? "" : last; }
int         guests_seen(void) { return seen; }

/*  The list of shapes: the planets, then the guest. */
static void make_list(void)
{
  list.shapes = list.points = first = 0;
  if (!list.shape) return;
  draw_planets();
  first = list.shapes;
  if (!guest) return;
  how = guest->flags;
  guest->draw();
}

int guests_shapes(const shape_t **s, int *moving)
{
  *s = list.shape;
  if (moving) *moving = first;
  return list.shapes;
}

template <class T> static Guest *make(void)
{
  static_assert(sizeof(T) <= STORE_BYTES, "STORE_BYTES is too small");
  return new (store) T();
}

void guests_clear(void)
{
  if (guest) guest->~Guest();
  guest = NULL;
  here  = G_NONE;
  waits = false;
  make_list();
}

bool guests_start(guest_t g)
{
  static Guest *(*const MAKE[G_COUNT])(void) = { NULL, make<Iss>, make<Names>, make<Aurora>, make<Fireworks>, make<FileGuest> };
  if (g == G_NONE || g >= G_COUNT || (g == G_FILE && !file) || !begin()) return false;
  guests_clear();
  strlcpy(last, g == G_FILE ? guest_head(file).id : guest_id(g), sizeof(last));
  /*  As the trees in fog, make() in weather_sky.cpp; but in the thickest one something is left to be seen. */
  seen  = g == G_FILE && sky.fog ? (int)(256 * max(expf(-2.2f * guest_head(file).distance / max(sky.sight, 1.0f)), 0.4f)) : 256;
  guest = MAKE[g]();
  here  = g;
  return true;
}

void guests_step(float dt, float real)
{
  if (!guest) return;
  guest->step(dt, real);
  if (guest->done) guests_clear();
  else make_list();
}

/*  How often each of the firmware's comes in this sky, at this hour of this day; 0: not at all. */
static void chances(const struct tm &lt, float *c)
{
  const float h = lt.tm_hour + lt.tm_min / 60.0f;
  const int   m = lt.tm_mon + 1, d = lt.tm_mday;
  const bool  dark = sky.night > 0.6f;
  if (sky.clear && sky.dry && dark) {
    if (planet_n)   c[G_NAMES]  = 2;
    if (sky.aurora) c[G_AURORA] = 10;
  }
  if (dark && ((m == 12 && d == 31 && h >= 18) || (m == 1 && d == 1 && h < 2))) c[G_FIREWORKS] = 6;
  for (int g = 1; g < G_FILE; g++) if (!guest_on((guest_t)g)) c[g] = 0;
}

static uint32_t pause_ms(uint8_t often)
{
  static const uint16_t S[][2] = { { 480, 900 }, { 180, 300 }, { 60, 120 } };                      /* seconds */
  const uint16_t *p = S[often >= GUESTS_OFTEN ? 2 : often - 1];
  return (uint32_t)(1000 * between(p[0], p[1]));
}

guest_t guests_due(uint32_t now_ms, uint8_t often)
{
  static uint32_t looked = 0, passed = 0;
  static uint8_t  was = GUESTS_OFF;
  const time_t    t = time(NULL);
  const uint32_t  now = (uint32_t)t;
  struct tm       lt;
  guest_t         g;
  guest_file_t   *f;
  bool            show;
  if (often == GUESTS_OFF && was != GUESTS_OFF) { was = GUESTS_OFF; guests_clear(); }
  if (guest_get(&g, &f, &show)) {          /* one that has been asked for is ready        */
    if (show || (here == G_NONE && often != GUESTS_OFF)) { guest_free(file); file = f; return g; }
    guest_free(f);
  }
  if (here != G_NONE || often == GUESTS_OFF || now < 1700000000UL) return G_NONE;
  localtime_r(&t, &lt);

  /*  The space station keeps to its own times. */
  if (now - looked >= 60) {
    sat_pass_t l[SAT_PASS_MAX];
    int        n = 0;
    looked = now;
    pass   = {};
    if (sat_pass_list(l, &n, now) == SAT_PASS_READY && n) pass = l[0];
  }
  if (pass.from && now >= pass.from && now + 20 < pass.to && pass.from != passed && sky.dry && !sky.overcast && guest_on(G_ISS)) { passed = pass.from; return G_ISS; }

  /*  Around midnight on New Year's Eve one firework follows the other. */
  const int  minute = lt.tm_hour * 60 + lt.tm_min;
  const bool newyear = guest_on(G_FIREWORKS) && ((lt.tm_mon == 11 && lt.tm_mday == 31 && minute >= 23 * 60 + 50) || (lt.tm_mon == 0 && lt.tm_mday == 1 && minute < 30));
  if (!waits || often != was) {
    was    = often;
    waits  = true;
    due_ms = now_ms + (newyear ? (uint32_t)(1000 * between(1, 5)) : pause_ms(often));
  }
  if (newyear && (int32_t)(due_ms - now_ms) > 5000) due_ms = now_ms + 1000;
  if ((int32_t)(now_ms - due_ms) < 0) return G_NONE;
  if (newyear) return G_FIREWORKS;

  /*  Not the same one twice, if there are others. */
  float c[G_FILE] = {}, sum = 0;
  chances(lt, c);
  for (int i = 1; i < G_FILE; i++) if (strcmp(guest_id((guest_t)i), last)) sum += c[i]; else c[i] = 0;
  const float files = guest_files(last);
  if (sum + files <= 0) { due_ms = now_ms + (*last ? 0 : 60000); *last = '\0'; return G_NONE; }
  float at = rnd() * (sum + files);
  for (int i = 1; i < G_FILE; i++) if (c[i] > 0 && (at -= c[i]) < 0) return (guest_t)i;
  /*  A file: it is read by another task, and comes by guest_get(). If it cannot be played, another one. */
  char id[GUEST_ID] = "";
  guest_files(last, at, id);
  if (*id) guest_ask(id);
  due_ms = now_ms + 10000;
  return G_NONE;
}

/*----- the rows of the shapes, on both cores ------------------------------------------------------------------*/

static inline uint32_t argb(float a, float r, float g, float b)
{
  return (uint32_t)clampf(a, 0, 255) << 24 | (uint32_t)clampf(r, 0, 255) << 16 | (uint32_t)clampf(g, 0, 255) << 8 | (uint32_t)clampf(b, 0, 255);
}

/*  A polygon: four lines to a row of pixels, on each to the sixteenth of a pixel. */
static bool fill_row(const shape_t &s, int y, int x0, int x1, uint32_t *out)
{
  const pt_t *p = list.point + s.at;
  const int   lo = x0 * 16, hi = (x1 + 1) * 16, n = x1 - x0 + 1;
  uint8_t     cov[SHAPE_RUN + 1] = {};
  bool        any = false;
  for (int k = 0; k < 4; k++) {
    int32_t   at[PATH_MAX_PTS];            /* where the edges cross, a bit for the direction */
    const int Y = y * 16 + 2 + 4 * k;
    int       m = 0;
    for (int i = 0; i < s.n; i++) {
      const pt_t &a = p[i], &b = p[i + 1 < s.n ? i + 1 : 0];
      if ((a.y <= Y) == (b.y <= Y)) continue;
      const int32_t v = (a.x + (int32_t)(b.x - a.x) * (Y - a.y) / (b.y - a.y)) * 2 + (a.y <= Y);
      int           j = m++;
      for (; j > 0 && at[j - 1] > v; j--) at[j] = at[j - 1];
      at[j] = v;
    }
    for (int i = 0, wind = 0; i + 1 < m; i++) {
      wind += at[i] & 1 ? 1 : -1;
      if (!wind) continue;
      const int a = max<int>(at[i] >> 1, lo) - lo, b = min<int>(at[i + 1] >> 1, hi) - lo;
      if (a >= b) continue;
      int       j = a >> 4;
      const int e = b >> 4;
      any = true;
      if (j == e) { cov[j] += b - a; continue; }
      cov[j] += 16 - (a & 15);
      while (++j < e) cov[j] += 16;
      cov[e] += b & 15;
    }
  }
  if (!any) return false;
  const int q = 256 * (y - s.y0) / max(s.y1 - s.y0, 1), alpha = s.a + ((s.a2 - s.a) * q >> 8);
  uint32_t  c = 0;
  for (int i = 0; i < 3; i++) c = c << 8 | (uint32_t)(s.c[i] + ((s.c2[i] - s.c[i]) * q >> 8));
  for (int i = 0; i < n; i++) out[i] = (uint32_t)(min<int>(cov[i], 64) * alpha >> 6) << 24 | c;
  return true;
}

static bool line_row(const shape_t &s, int y, int x0, int x1, uint32_t *out)
{
  const pt_t *p = list.point + s.at;
  const float ax = p[0].x / 16.0f, ay = p[0].y / 16.0f, dx = p[1].x / 16.0f - ax, dy = p[1].y / 16.0f - ay, l = 1 / max(dx * dx + dy * dy, 1e-4f);
  const float thin = p[2].x / 16.0f, half = max(thin, 0.5f), full = thin / half, far = (half + 0.5f) * (half + 0.5f), v = y + 0.5f - ay;
  /*  The piece of it that comes near this row, and the pixels around that. */
  float       from = 0, to = 1;
  if (fabsf(dy) > 0.01f) {
    const float a = (v - half - 0.6f) / dy, b = (v + half + 0.6f) / dy;
    from = max(min(a, b), 0.0f);
    to   = min(max(a, b), 1.0f);
    if (from > to) return false;
  }
  const int   xa = max(x0, (int)(ax + min(from * dx, to * dx) - half) - 2), xb = min(x1, (int)(ax + max(from * dx, to * dx) + half) + 2);
  bool        any = false;
  if (xa > xb) return false;
  memset(out, 0, (size_t)(x1 - x0 + 1) * sizeof(*out));
  /*  Most lines have one colour, and are full in their middle: no roots there. */
  const bool     plain = s.a == s.a2 && !memcmp(s.c, s.c2, sizeof(s.c));
  const float    mid = half > 0.5f ? (half - 0.5f) * (half - 0.5f) : 0;
  const uint32_t col = (uint32_t)s.c[0] << 16 | (uint32_t)s.c[1] << 8 | s.c[2];
  for (int x = xa; x <= xb; x++) {
    const float u = x + 0.5f - ax, t = clampf((u * dx + v * dy) * l, 0, 1), ex = u - t * dx, ey = v - t * dy, q = ex * ex + ey * ey;
    if (q >= far) continue;
    any = true;
    const float in = q < mid ? 1 : min(half + 0.5f - sqrtf(q), 1.0f);
    out[x - x0] = plain ? (uint32_t)(in * full * s.a) << 24 | col : argb(in * full * mixf(s.a, s.a2, t), mixf(s.c[0], s.c2[0], t), mixf(s.c[1], s.c2[1], t), mixf(s.c[2], s.c2[2], t));
  }
  return any;
}

static bool round_row(const shape_t &s, int y, int x0, int x1, uint32_t *out)
{
  const pt_t *p = list.point + s.at;
  const float cx = p[0].x / 16.0f, v = y + 0.5f - p[0].y / 16.0f, r1 = 16.0f / max<int>(p[1].x, 1), vv = v * v * r1 * r1;
  if (vv >= 1) return false;
  if (s.kind == SH_WASH) {                 /* wide and soft: the same for two pixels      */
    const uint32_t c = (uint32_t)s.c[0] << 16 | (uint32_t)s.c[1] << 8 | s.c[2];
    uint32_t       o = 0;
    for (int x = x0; x <= x1; x++) {
      if (!(x & 1) || x == x0) {
        const float u = ((x & ~1) + 1 - cx) * r1, dd = u * u + vv;
        o = dd < 1 ? (uint32_t)(fade[(int)(dd * 256)] * s.a >> 8) << 24 | c : 0;
      }
      out[x - x0] = o;
    }
    return true;
  }
  for (int x = x0; x <= x1; x++) {
    const float u = (x + 0.5f - cx) * r1, dd = u * u + vv;
    uint32_t   &o = out[x - x0];
    o = 0;
    if (dd >= 1) continue;
    const float q = sqrtf(dd);
    const float w = q < 0.2f ? 0.65f : q < 0.36f ? (0.36f - q) * (0.65f / 0.16f) : 0;
    const float a = q < 0.2f ? 1 : q < 0.36f ? mixf(1, 0.62f, (q - 0.2f) / 0.16f) : q < 0.6f ? mixf(0.62f, 0.16f, (q - 0.36f) / 0.24f) : (1 - q) * 0.4f;
    o = argb(s.a * a, mixf(s.c[0], 255, w), mixf(s.c[1], 255, w), mixf(s.c[2], 255, w));
  }
  return true;
}

static bool mask_row(const shape_t &s, int y, int x0, int x1, uint32_t *out)
{
  const guest_mask_t &m = guest_mask[s.a2];
  const int           v = y - s.y0;
  if (!m.px || v >= m.h) return false;
  for (int x = x0; x <= x1; x++)
    out[x - x0] = x - s.x0 < m.w ? (uint32_t)(m.px[v * m.w + x - s.x0] * s.a / 255) << 24 | (uint32_t)s.c[0] << 16 | (uint32_t)s.c[1] << 8 | s.c[2] : 0;
  return true;
}

/*  A part of an airliner's trail (guest_file.cpp): two lines that spread into one and break up. */
static bool trail_row(const shape_t &o, int y, int x0, int x1, uint32_t *out)
{
  const pt_t *p = list.point + o.at;
  const float k1 = 2048.0f / max<int>(p[4].x, 1), len = p[4].y / 16.0f, ux = p[3].x / 30000.0f, uy = p[3].y / 30000.0f, off = o.c2[0] * 0.8f;
  const float X0 = p[2].x / 16.0f, v = y + 0.5f - p[2].y / 16.0f, per = TRAIL_PARTS / len;
  bool        any = false;
  for (int x = x0; x <= x1; x++) {
    const float u = x + 0.5f - X0, s = -(u * ux + v * uy) * k1, q = (v * ux - u * uy) * k1;
    out[x - x0] = 0;
    if (s < 0 || (int)(s * per) != o.a2) continue;
    const float w = 0.62f + s * 0.0125f, half = 1.45f * expf(-s / 60), i = 1 / (2 * w * w), a = (q - half) * (q - half) * i, b = (q + half) * (q + half) * i;
    if (min(a, b) > 5) continue;
    const float left = 1 - s / len, X = off + x / K, n = noise(X / 15 + q * 0.12f) * 0.65f + noise(X / 6 + 7) * 0.35f;
    const float l = min(1.0f, (expf(-a) + expf(-b)) * 0.80f) * smooth(0, 7, s) * left * (0.85f + 0.15f * left) * mixf(1, 0.45f + n, smooth(20, 150, s)) * (0.72f / (0.62f + s * 0.0042f));
    if (l < 0.01f) continue;
    any = true;
    out[x - x0] = argb(o.a * l, o.c[0], o.c[1], o.c[2]);
  }
  return any;
}

/*  Green below, violet above. */
static bool aurora_row(int y, int x0, int x1, uint32_t *out)
{
  bool any = false;
  for (int x = x0; x <= x1; x++) {
    if ((x & 1) && x > x0) { out[x - x0] = out[x - x0 - 1]; continue; }                         /* its rays are wider than that */
    int r = 0, g = 0, b = 0;
    for (int k = 0; k < 2; k++) {
      const ray_t &o = ray[k * ARC_W + (x & ~1)];
      const int    i = (o.foot - y * o.step) >> 16;
      if (i < 0 || i >= CURTAIN) continue;
      const uint8_t *c = curtain[i];
      r += o.light * c[0];
      g += o.light * c[1];
      b += o.light * c[2];
    }
    const bool seen = g >= 256;
    out[x - x0] = seen ? 0xFF000000 | min(r >> 8, 255) << 16 | min(g >> 8, 255) << 8 | min(b >> 8, 255) : 0;
    any |= seen;
  }
  return any;
}

bool shape_row(const shape_t &s, int y, int x0, int x1, uint32_t *out)
{
  switch (s.kind) {
    case SH_FILL:    return fill_row(s, y, x0, x1, out);
    case SH_LINE:    return line_row(s, y, x0, x1, out);
    case SH_GLOW:
    case SH_WASH:    return round_row(s, y, x0, x1, out);
    case SH_MASK:    return mask_row(s, y, x0, x1, out);
    case SH_TRAIL:   return trail_row(s, y, x0, x1, out);
    case SH_AURORA:  return aurora_row(y, x0, x1, out);
  }
  return false;
}
#endif /* PANEL_SKY */

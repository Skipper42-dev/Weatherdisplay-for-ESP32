/*======================================================================================
 *  guest_file - see include/guest_file.h; the format: docs/GUEST_FILES.md
 *
 *  From the top: the programs that expressions become and the machine that runs them, when a
 *  guest may come, the reader, the player, the trial.
 *
 *  Nothing is kept from one picture to the next but the values of "start": a picture depends on
 *  them and on the time alone. That is what makes a trial possible, and a file unable to run away.
 *  tools/guest_sim/player.js does the same in the browser; both give the same shapes, and whoever
 *  changes one of them changes the other.
 *====================================================================================*/
#include "guest_file.h"
#include "sky_shapes.h"

#if PANEL_SKY
#include <ctype.h>
#include <stdarg.h>
#include "psram_json.h"
#include "settings.h"

#define MAX_NAMES    160
#define MAX_OPS      3000                  /* of all expressions together                 */
#define MAX_FUNCS    64
#define MAX_TIMES    64
#define MAX_DEPTH    8                     /* groups in groups                            */
#define MAX_NESTED   10                    /* ... with the parts they use                 */
#define MAX_JSON     24                    /* lists and objects in one another            */
#define MAX_SORTED   128
#define MAX_STEPS    30000                 /* for one picture                             */
#define MAX_SECONDS  300
#define MAX_MEMORY   65536
#define STACK        256                   /* 24 for an expression, 8 functions deep      */

/*----- programs ------------------------------------------------------------------------------*/

enum op_t : uint8_t {
  O_NUM, O_VAR, O_NEG, O_NOT, O_JZ, O_JMP, O_RND, O_HASH, O_OPEN, O_GLARE, O_CALL,
  O_OR, O_AND, O_EQ, O_NE, O_LT, O_GT, O_LE, O_GE, O_ADD, O_SUB, O_MUL, O_DIV, O_MOD,
  O_SIN, O_COS, O_ACOS, O_ATAN2, O_SQRT, O_ABS, O_FLOOR, O_MIN, O_MAX, O_CLAMP, O_MIX, O_LINEAR, O_SMOOTH, O_NOISE,
  O_SHADE, O_BLEND, O_PICK
};
/*  An operation, or the number behind O_NUM. */
typedef union { struct { uint8_t op, n; int16_t a; }; float f; } word_t;
typedef struct { const word_t *w; uint16_t n; } code_t;                  /* n 0: there is none */

struct set_t   { set_t *next; code_t code; uint8_t slot; };              /* a name gets a value */
struct spot_t  { spot_t *next; code_t x, y, from, to; uint8_t slot, n; };            /* n 0: one point, else a curve of n */
struct fn_t    { char name[17]; uint8_t slot, args, deep; code_t code; };
struct bird_t  {
  bird_t *next;
  char    name[17];
  uint8_t n, m;                            /* stations of the wing, of the body           */
  float   s[6], fwd[6], aft[6], wrist, axis[9][2], fan, fan_wide, glide[2], flap[2], through;
  col_t   part[5], body, under, fan_col;
};
enum kind_t : uint8_t { I_FILL, I_OVAL, I_LINE, I_GLOW, I_WASH, I_TRAIL, I_BIRD, I_GROUP, I_SOLID, I_REPEAT, I_USE, I_FACE, I_BODY, I_ROD };
enum { TONE_LIT, TONE_OWN, TONE_SHADE, TONE_HIGH };
struct part_t;
struct item_t  {
  item_t *next, *draw;                     /* the next one; what is in it                 */
  set_t  *set;
  spot_t *path;
  code_t *pts;                             /* of a face, body or rod: n times 2 or 3      */
  union { const part_t *part; const bird_t *bird; };
  code_t  cond, alpha[2], color[2], v[9];
  float   through;
  kind_t  kind;
  uint8_t tone, round, n, slot;
  bool    sort, tumble;
};
struct part_t  { part_t *next; char name[17]; uint8_t slot, args, deep; set_t *set; item_t *draw; };

struct chunk_t { chunk_t *next; uint32_t used, size; };

/*  What a T takes on the display. A pointer of the PC, where the tests run, is twice as long, but MAX_MEMORY has
 *  to mean the same there, and in the browser: take() in tools/guest_sim/player.js. */
template <class T> constexpr size_t on_display = sizeof(T);
#if UINTPTR_MAX > UINT32_MAX
template <> constexpr size_t on_display<code_t> = 8;
template <> constexpr size_t on_display<set_t>  = 16;
template <> constexpr size_t on_display<spot_t> = 40;
template <> constexpr size_t on_display<fn_t>   = 28;
template <> constexpr size_t on_display<bird_t> = 296;
template <> constexpr size_t on_display<item_t> = 148;
template <> constexpr size_t on_display<part_t> = 32;
#else
static_assert(sizeof(code_t) == 8 && sizeof(set_t) == 16 && sizeof(spot_t) == 40 && sizeof(fn_t) == 28 &&
              sizeof(bird_t) == 296 && sizeof(item_t) == 148 && sizeof(part_t) == 32, "here, above and in player.js");
#endif
struct guest_file {
  guest_head_t head;
  chunk_t     *mem;                        /* everything below lies in there              */
  size_t       bytes;
  set_t       *start, *each;
  code_t       best, end;
  item_t      *draw;
  part_t      *parts;
  bird_t      *birds;
  fn_t        *fn;
  uint8_t      fns, tries;
};

struct guest_run {
  const guest_file *f;
  guest_env_t env;
  shapes_t   *out;
  int         steps, sp;
  bool        cut;                         /* it was too much for one picture             */
  int32_t     seed;
  float       v[MAX_NAMES], best[MAX_NAMES], stack[STACK];
  float       px[PATH_MAX_PTS], py[PATH_MAX_PTS], qx[PATH_MAX_PTS], qy[PATH_MAX_PTS], z[MAX_SORTED];
};

static void *psram0(size_t n)
{
  void *p = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) guest_starved = true;
  return p;
}

/*  The same numbers here and in the browser. */
static float hash(float v)
{
  uint32_t n = (uint32_t)(int32_t)clampf(v, -1e9f, 1e9f) * 0x9E3779B1u;
  n = (n ^ n >> 15) * 0x85EBCA77u;
  return (float)((n ^ n >> 13) >> 8) * (1.0f / 16777216);
}
static float noise(float v)
{
  const float i = floorf(v), f = v - i, a = hash(i);
  return a + (hash(i + 1) - a) * f * f * (3 - 2 * f);
}
static float linear(float a, float b, float v) { const float d = b - a; return clampf((v - a) / (d ? d : 1e-6f), 0, 1); }
static inline col_t bytes(float c)
{
  const uint32_t n = (uint32_t)clampf(c, 0, 16777215);
  return { (float)(n >> 16), (float)(n >> 8 & 255), (float)(n & 255) };
}
static float packed(col_t c)
{
  auto b = [](float v) { return floorf(clampf(v, 0, 255) + 0.5f); };
  return b(c.r) * 65536 + b(c.g) * 256 + b(c.b);
}

static float run(guest_run &m, code_t c)
{
  if (m.steps > MAX_STEPS) { m.cut = true; return 0; }
  if (m.sp > STACK - 26) return 0;         /* the reader does not let it come to that     */
  float        *s = m.stack + m.sp;        /* the next free place                         */
  const word_t *w = c.w, *end = w + c.n;
  while (w < end) {
    const word_t o = *w++;
    m.steps++;
    switch (o.op) {
      case O_NUM:    *s++ = (w++)->f; continue;
      case O_VAR:    *s++ = m.v[o.a]; continue;
      case O_NEG:    s[-1] = -s[-1]; continue;
      case O_NOT:    s[-1] = !s[-1]; continue;
      case O_JZ:     if (!*--s) w += o.a; continue;
      case O_JMP:    w += o.a; continue;
      case O_RND:    s--; s[-1] += (s[0] - s[-1]) * m.env.random(); break;
      case O_HASH:   s[-1] = hash(floorf(s[-1]) + m.seed); continue;
      case O_OPEN:   s--; s[-1] = m.env.open ? m.env.open(s[-1], s[0], m.f->head.flags & SHF_FAR) : 1; break;
      case O_GLARE:  s--; s[-1] = m.env.glare ? m.env.glare(s[-1], s[0]) : 0; break;
      case O_CALL: {
        const fn_t &f = m.f->fn[o.a];
        s -= o.n;
        for (int i = 0; i < o.n; i++) m.v[f.slot + i] = s[i];
        const int was = m.sp;
        m.sp = s - m.stack;
        *s++ = run(m, f.code);
        m.sp = was;
        continue;
      }
      case O_OR:     s--; s[-1] = s[-1] || s[0]; continue;
      case O_AND:    s--; s[-1] = s[-1] && s[0]; continue;
      case O_EQ:     s--; s[-1] = s[-1] == s[0]; continue;
      case O_NE:     s--; s[-1] = s[-1] != s[0]; continue;
      case O_LT:     s--; s[-1] = s[-1] <  s[0]; continue;
      case O_GT:     s--; s[-1] = s[-1] >  s[0]; continue;
      case O_LE:     s--; s[-1] = s[-1] <= s[0]; continue;
      case O_GE:     s--; s[-1] = s[-1] >= s[0]; continue;
      case O_ADD:    s--; s[-1] += s[0]; break;
      case O_SUB:    s--; s[-1] -= s[0]; break;
      case O_MUL:    s--; s[-1] *= s[0]; break;
      case O_DIV:    s--; s[-1] = s[0] ? s[-1] / s[0] : 0; break;
      case O_MOD:    s--; s[-1] = s[0] ? s[-1] - floorf(s[-1] / s[0]) * s[0] : 0; break;
      case O_SIN:    s[-1] = sinf(rad(s[-1])); break;
      case O_COS:    s[-1] = cosf(rad(s[-1])); break;
      case O_ACOS:   s[-1] = acosf(clampf(s[-1], -1, 1)) * (360 / TAU); break;
      case O_ATAN2:  s--; s[-1] = atan2f(s[-1], s[0]) * (360 / TAU); break;
      case O_SQRT:   s[-1] = sqrtf(max(s[-1], 0.0f)); break;
      case O_ABS:    s[-1] = fabsf(s[-1]); continue;
      case O_FLOOR:  s[-1] = floorf(s[-1]); continue;
      case O_MIN:    s--; s[-1] = min(s[-1], s[0]); continue;
      case O_MAX:    s--; s[-1] = max(s[-1], s[0]); continue;
      case O_CLAMP:  s -= 2; s[-1] = clampf(s[-1], s[0], s[1]); break;
      case O_MIX:    s -= 2; s[-1] += (s[0] - s[-1]) * s[1]; break;
      case O_LINEAR: s -= 2; s[-1] = linear(s[-1], s[0], s[1]); break;
      case O_SMOOTH: { s -= 2; const float q = linear(s[-1], s[0], s[1]); s[-1] = q * q * (3 - 2 * q); break; }
      case O_NOISE:  s[-1] = noise(s[-1]); break;
      case O_SHADE:  s--; s[-1] = packed(bytes(s[-1]) * s[0]); break;
      case O_BLEND:  s -= 2; s[-1] = packed(mix(bytes(s[-1]), bytes(s[0]), clampf(s[1], 0, 1))); break;
      case O_PICK: {
        const int n = o.n - 1, i = (int)floorf(clampf(s[-o.n], -1e6f, 1e6f)) % n;
        s -= o.n;
        s[0] = s[1 + (i < 0 ? i + n : i)];
        s++;
        continue;
      }
    }
    if (!isfinite(s[-1])) s[-1] = 0;
  }
  return s[-1];
}

static void assign(guest_run &m, const set_t *l) { for (; l; l = l->next) m.v[l->slot] = run(m, l->code); }

/*----- when it may come --------------------------------------------------------------------------*/

static bool on_date(const guest_dates_t *d, int n, int month, int day)
{
  const int q = month * 100 + day;
  for (; n > 0; n--, d++) if (d->from <= d->to ? q >= d->from && q <= d->to : q >= d->from || q <= d->to) return true;
  return false;
}

/*  Easter Sunday is the first one after the full moon of spring (Gauss, as Butcher wrote it down). */
int easter_day(int year, int month, int day)
{
  const int a = year % 19, b = year / 100, c = year % 100, d = (19 * a + b - b / 4 - (b - (b + 8) / 25 + 1) / 3 + 15) % 30;
  const int e = (32 + 2 * (b % 4) + 2 * (c / 4) - d - c % 4) % 7, f = d + e - 7 * ((a + 11 * d + 22 * e) / 451) + 114;
  static const int16_t BEFORE[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
  const int leap = (!(year % 4) && year % 100) || !(year % 400);
  auto at = [&](int m, int q) { return BEFORE[m - 1] + (m > 2 ? leap : 0) + q; };
  return at(month, day) - at(f / 31, f % 31 + 1);
}

float guest_weight(const guest_head_t &h, const guest_now_t &n)
{
  return h.n_peak && on_date(h.peak_on, h.n_peak, n.month, n.day) ? h.peak : h.weight;
}

bool guest_may(const guest_when_t &w, const guest_now_t &n, char *why, size_t cap)
{
  static const char *const SKY[2][6] = { { "klar", "wolkig", "bedeckt", "Regen", "Schnee", "Nebel" }, { "clear", "cloudy", "overcast", "rain", "snow", "fog" } };
  bool   ok = true;
  size_t at = 0;
  if (why && cap) *why = '\0';
  auto no = [&](const char *f, ...) {
    ok = false;
    if (!why || at + 4 >= cap) return;
    if (at) at += strlcpy(why + at, "; ", cap - at);
    va_list v;
    va_start(v, f);
    at = min(at + vsnprintf(why + at, cap - at, f, v), cap - 1);
    va_end(v);
  };
  /*  A number as it is written in the page's language. */
  struct txt_t { char s[16]; };
  auto num = [](float v) {
    txt_t t;
    snprintf(t.s, sizeof(t.s), "%.4g", v);
    if (cfg.lang != LANG_EN) if (char *p = strchr(t.s, '.')) *p = ',';
    return t;
  };
  auto range = [&](const float *r, float v, const char *name, const char *u) {
    if (!(v >= r[0]) && r[0] > -INFINITY)     no(L("%s %s%s, nötig ab %s%s", "%s %s%s, needed from %s%s"), name, isnan(v) ? "?" : num(v).s, u, num(r[0]).s, u);
    else if (!(v <= r[1]) && r[1] < INFINITY) no(L("%s %s%s, erlaubt bis %s%s", "%s %s%s, allowed up to %s%s"), name, isnan(v) ? "?" : num(v).s, u, num(r[1]).s, u);
  };
  range(w.temp, n.temp, L("Temperatur", "temperature"), " °C");
  range(w.wind, n.wind, "Wind", " Bft");
  if (w.sky & n.sky & GW_RAIN) range(w.rain, roundf(n.rain * 10) / 10, L("Regen", "rain"), " mm/h");
  if (!(w.sky & n.sky)) {
    char  need[80] = "";
    const char *now = L("anders", "different");
    for (int i = 0; i < 6; i++) {
      const char *s = SKY[cfg.lang == LANG_EN][i];
      if (n.sky == 1 << i) now = s;
      if (!(w.sky & 1 << i)) continue;
      if (*need) strlcat(need, L(" oder ", " or "), sizeof(need));
      strlcat(need, s, sizeof(need));
    }
    no(L("Himmel %s, nötig: %s", "sky %s, needed: %s"), now, need);
  }
  if (w.light && w.light != n.light) no("%s", w.light > 0 ? L("nur am Tag", "only by day") : L("nur in der Nacht", "only by night"));
  const float a = w.hours[0], b = w.hours[1];
  if (!(a <= b ? n.hour >= a && n.hour < b : n.hour >= a || n.hour < b)) {
    auto clock = [](float h) {             /* 17.5 is 17:30                               */
      const int m = (int)lroundf(h * 60);
      txt_t     t;
      if (m % 60) snprintf(t.s, sizeof(t.s), "%d:%02d", m / 60, m % 60); else snprintf(t.s, sizeof(t.s), "%d", m / 60);
      return t;
    };
    /*  Past midnight, but by day only: a morning and an evening. */
    if (a > b && w.light > 0) no(L("nur bis %s und ab %s Uhr", "only until %s and from %s on"), clock(b).s, clock(a).s);
    else                      no(L("nur von %s bis %s Uhr", "only from %s to %s h"), clock(a).s, clock(b).s);
  }
  const int c = w.months[0], d = w.months[1];
  if (c && !(c <= d ? n.month >= c && n.month <= d : n.month >= c || n.month <= d))
    no(L("nur in den Monaten %d bis %d", "only in the months %d to %d"), c, d);
  if (w.easter[0] <= w.easter[1] && (n.easter < w.easter[0] || n.easter > w.easter[1]))
    no(L("nur um Ostern (Tag %+d bis %+d, 0 = Ostersonntag)", "only around Easter (day %+d to %+d, 0 = Easter Sunday)"), w.easter[0], w.easter[1]);
  if (w.n_dates && !on_date(w.dates, w.n_dates, n.month, n.day)) {
    char   s[120] = "";
    size_t k = 0;
    for (int i = 0; i < w.n_dates && k + 24 < sizeof(s); i++) {
      const guest_dates_t &q = w.dates[i];
      k += snprintf(s + k, sizeof(s) - k, "%s%d.%d.", i ? ", " : "", q.from % 100, q.from / 100);
      if (q.to != q.from) k += snprintf(s + k, sizeof(s) - k, L(" bis %d.%d.", " to %d.%d."), q.to % 100, q.to / 100);
    }
    no(L("nur am %s", "only on %s"), s);
  }
  return ok;
}

/*----- the reader ---------------------------------------------------------------------------------*/

/*  Where the text stops being JSON, n if nowhere; ArduinoJson takes more than JSON, and does not say
 *  where it gave up. */
static size_t json_breaks(const char *s, size_t n, bool *deep)
{
  enum { VALUE, FIRST_VALUE, KEY, FIRST_KEY, COLON, NEXT, DONE } want = VALUE;
  char   open[MAX_JSON];
  int    depth = 0;
  size_t i = 0;
  auto digits = [&]() { const size_t from = i; while (i < n && isdigit((uint8_t)s[i])) i++; return i > from; };
  auto text = [&]() {                      /* false: it does not end                      */
    for (i++; i < n && s[i] != '"'; i++) {
      if ((uint8_t)s[i] < 0x20) return false;
      if (s[i] != '\\') continue;
      if (++i >= n || !strchr("\"\\/bfnrtu", s[i]) || !s[i]) return false;
      if (s[i] == 'u') for (int k = 0; k < 4; k++) if (++i >= n || !isxdigit((uint8_t)s[i])) return false;
    }
    if (i >= n) return false;
    i++;
    return true;
  };
  for (;;) {
    while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
    if (i >= n) return want == DONE ? n : i ? i - 1 : 0;
    const char c = s[i];
    if ((want == NEXT || want == FIRST_VALUE || want == FIRST_KEY) && c == open[depth - 1] + 2) {      /* '[' + 2 is ']', '{' + 2 is '}' */
      i++;
      want = --depth ? NEXT : DONE;
      continue;
    }
    switch (want) {
      case DONE:  return i;
      case COLON: if (c != ':') return i; i++; want = VALUE; continue;
      case NEXT:  if (c != ',') return i; i++; want = open[depth - 1] == '{' ? KEY : VALUE; continue;
      case KEY: case FIRST_KEY:
        if (c != '"' || !text()) return i < n ? i : n - 1;
        want = COLON;
        continue;
      default: break;
    }
    if (c == '{' || c == '[') {
      if (depth >= MAX_JSON) { *deep = true; return i; }
      open[depth++] = c;
      want = c == '{' ? FIRST_KEY : FIRST_VALUE;
      i++;
      continue;
    }
    if (c == '"') { if (!text()) return i < n ? i : n - 1; }
    else if (c == '-' || isdigit((uint8_t)c)) {
      if (c == '-') i++;
      if (i < n && s[i] == '0') i++;
      else if (!digits()) return min(i, n - 1);
      if (i < n && s[i] == '.') { i++; if (!digits()) return min(i, n - 1); }
      if (i < n && (s[i] == 'e' || s[i] == 'E')) { i++; if (i < n && (s[i] == '+' || s[i] == '-')) i++; if (!digits()) return min(i, n - 1); }
    }
    else {
      const char *lit3 = c == 't' ? "true" : c == 'f' ? "false" : c == 'n' ? "null" : NULL;
      if (!lit3 || n - i < strlen(lit3) || memcmp(s + i, lit3, strlen(lit3))) return i;
      i += strlen(lit3);
    }
    want = depth ? NEXT : DONE;
  }
}

static const char *const KNOWN[] = { "t", "W", "H", "wind", "side", "temp", "night", "month", "moon", "moon_x", "moon_y" };
#define KNOWNS 11
/*  n 0: from 2 to 9 of them. */
static const struct { const char *name; uint8_t op, n; } FUNC[] = {
  { "sin", O_SIN, 1 }, { "cos", O_COS, 1 }, { "acos", O_ACOS, 1 }, { "atan2", O_ATAN2, 2 }, { "sqrt", O_SQRT, 1 }, { "abs", O_ABS, 1 }, { "floor", O_FLOOR, 1 },
  { "min", O_MIN, 2 }, { "max", O_MAX, 2 }, { "clamp", O_CLAMP, 3 }, { "mix", O_MIX, 3 }, { "linear", O_LINEAR, 3 }, { "smooth", O_SMOOTH, 3 }, { "noise", O_NOISE, 1 },
  { "shade", O_SHADE, 2 }, { "blend", O_BLEND, 3 }, { "pick", O_PICK, 0 }, { "rnd", O_RND, 2 }, { "hash", O_HASH, 1 }, { "open", O_OPEN, 2 }, { "glare", O_GLARE, 2 } };

/*  What may stand in an item, by the kind it is; a solid has kinds of its own. */
static const struct { const char *name; kind_t kind; const char *more; } KIND[] = {
  { "fill", I_FILL, "color light round alpha" }, { "oval", I_OVAL, "color light alpha" }, { "line", I_LINE, "color light width round alpha" },
  { "glow", I_GLOW, "color light alpha" }, { "wash", I_WASH, "color light alpha" }, { "trail", I_TRAIL, "color light length alpha" }, { "bird", I_BIRD, "at span heading bank view beat flap shade alpha" },
  { "group", I_GROUP, "at scale turn set warp alpha" }, { "solid", I_SOLID, "at size heading bank view tumble sort set alpha" },
  { "repeat", I_REPEAT, "times as set" }, { "use", I_USE, "with" } },
  SOLID[] = { { "face", I_FACE, "color light through alpha" }, { "body", I_BODY, "color light alpha" }, { "rod", I_ROD, "color light width alpha" },
  { "glow", I_GLOW, "color light alpha" }, { "repeat", I_REPEAT, "times as set" } };

/*  Whether `k` is one of the words of `list`. */
static bool among(const char *list, const char *k)
{
  const size_t n = strlen(k);
  if (!n || strchr(k, ' ')) return false;
  for (const char *p = list; (p = strstr(p, k)) != NULL; p += n)
    if ((p == list || p[-1] == ' ') && (!p[n] || p[n] == ' ')) return true;
  return false;
}
static int colour_of(const char *s)        /* "#d8dce3"; -1: it is none                   */
{
  if (!s || *s != '#' || strlen(s) != 7) return -1;
  for (int i = 1; i < 7; i++) if (!isxdigit((uint8_t)s[i])) return -1;
  return (int)strtol(s + 1, NULL, 16);
}

typedef JsonVariantConst json_t;

/*  The first thing that is wrong ends the reading: `bad` is set, everything else returns at once. */
struct reader_t {
  guest_file *f;
  char       *why;
  size_t      cap;
  bool        bad = false, solid = false;
  char        where[120] = "";             /* "draw[2].fill": what is read now            */
  int         len = 0, names = 0, slots = 0, program = 0, deepest = 0;
  struct name_t { char s[17]; uint8_t slot; } *name;     /* known here, the latest last     */
  guest_run  *calc;                        /* for expressions without a name              */
  word_t     *code;                        /* the expression that is read                 */
  const char *src, *at;
  struct { char t; float n; const char *s; int l; } tok;                 /* t: 'n' a number, 'i' a name, 0 the end, else an operator */
  int         words, ops, height, nested;
  bool        varies, random;

  bool fail(const char *fmt, ...) __attribute__((format(printf, 2, 3)))
  {
    if (bad) return false;
    bad = true;
    if (!why || !cap) return false;
    size_t n = len ? snprintf(why, cap, "%s: ", where) : 0;
    if (n >= cap) return false;
    va_list v;
    va_start(v, fmt);
    vsnprintf(why + n, cap - n, fmt, v);
    va_end(v);
    return false;
  }
#define FAIL(de, en, ...) fail(cfg.lang == LANG_EN ? (en) : (de), ##__VA_ARGS__)

  /*  Goes to a place in the file, and back at the end of the block. */
  struct step_t {
    reader_t &r;
    int       was;
    step_t(reader_t &r, const char *key, int i = -1) : r(r), was(r.len)
    {
      const int room = sizeof(r.where) - r.len;
      const int n = key ? snprintf(r.where + r.len, room, "%s%.24s", r.len ? "." : "", key) : snprintf(r.where + r.len, room, "[%d]", i);
      r.len += min(n, room - 1);
    }
    ~step_t() { r.len = was; r.where[was] = '\0'; }
  };

  void *mem(size_t n, size_t counts)
  {
    n = (n + 7) & ~(size_t)7;
    f->bytes += (counts + 7) & ~(size_t)7;
    const bool more = !f->mem || f->mem->used + n > f->mem->size, ok = f->bytes <= MAX_MEMORY;
    if (more || !ok) {
      const size_t size = max(n, (size_t)4096);
      chunk_t     *c = ok ? (chunk_t *)psram0(sizeof(chunk_t) + size) : NULL;
      if (!ok) { FAIL("zu viel für den Speicher", "too much for the memory"); return NULL; }
      if (!c)  { FAIL("kein Speicher frei", "no memory left"); return NULL; }
      c->next = f->mem;
      c->size = size;
      f->mem = c;
    }
    void *p = (uint8_t *)(f->mem + 1) + f->mem->used;
    f->mem->used += n;
    return p;
  }
  template <class T> T *make(int n = 1) { return (T *)mem(sizeof(T) * n, on_display<T> * n); }

  /*--- values ---*/

  bool keys(json_t v, const char *may, const char *must = "")
  {
    if (bad) return false;
    if (!v.is<JsonObjectConst>()) return FAIL("hier gehört ein Objekt { … } hin", "an object { … } belongs here");
    for (JsonPairConst p : v.as<JsonObjectConst>()) {
      if (!among(may, p.key().c_str())) return FAIL("unbekannter Eintrag \"%.24s\" (erlaubt: %s)", "unknown entry \"%.24s\" (allowed: %s)", p.key().c_str(), may);
      if (p.value().isNull())           return FAIL("\"%s\" ist leer", "\"%s\" is empty", p.key().c_str());
    }
    for (const char *k = must; *k; ) {
      const int n = strcspn(k, " ");
      char      s[17];
      snprintf(s, sizeof(s), "%.*s", n, k);
      if (v[s].isNull()) return FAIL("\"%s\" fehlt", "\"%s\" is missing", s);
      k += n;
      while (*k == ' ') k++;
    }
    return true;
  }
  /*  A plain number from a to b. */
  static bool is_num(json_t v, float a, float b) { return v.is<float>() && v.as<float>() >= a && v.as<float>() <= b; }
  static bool is_whole(json_t v, int a, int b)   { return is_num(v, a, b) && v.as<float>() == floorf(v.as<float>()); }
  static int  count(json_t v)                    { return v.is<JsonArrayConst>() ? (int)v.size() : -1; }

  bool dates(json_t v, guest_dates_t *out, uint8_t *n)
  {
    if (v.isNull()) return !bad;
    step_t w(*this, "dates");
    auto   one = [](const char *s, uint16_t *o) {
      if (!isdigit((uint8_t)s[0]) || !isdigit((uint8_t)s[1]) || s[2] != '-' || !isdigit((uint8_t)s[3]) || !isdigit((uint8_t)s[4])) return false;
      const int m = (s[0] - '0') * 10 + s[1] - '0', d = (s[3] - '0') * 10 + s[4] - '0';
      *o = (uint16_t)(m * 100 + d);
      return m >= 1 && m <= 12 && d >= 1 && d <= 31;
    };
    const int k = count(v);
    bool      ok = k >= 1 && k <= GUEST_DATES;
    if (ok) for (json_t d : v.as<JsonArrayConst>()) {
      const char  *s = d.as<const char *>();
      const size_t l = s ? strlen(s) : 0;
      guest_dates_t &o = out[*n];
      ok = ok && (l == 5 || (l == 12 && s[5] == '.' && s[6] == '.')) && one(s, &o.from) && one(s + (l == 12 ? 7 : 0), &o.to);
      if (!ok) break;
      ++*n;
    }
    return ok || FAIL("eine Liste wie \"12-24\" oder \"08-10..08-14\", höchstens %d", "a list like \"12-24\" or \"08-10..08-14\", at most %d", GUEST_DATES);
  }

  bool range(json_t o, const char *key, float a, float b, bool open, float *out)
  {
    json_t v = o[key];
    if (v.isNull()) return !bad;
    step_t w(*this, key);
    if (count(v) != 2) return FAIL("zwei Zahlen: [von, bis]", "two numbers: [from, to]");
    for (int i = 0; i < 2; i++) {
      if (open && v[i].isNull()) out[i] = i ? INFINITY : -INFINITY;
      else if (is_num(v[i], a, b)) out[i] = v[i].as<float>();
      else if (v[i].isNull()) return FAIL("braucht beide Zahlen", "needs both numbers");
      else return FAIL("zwei Zahlen von %g bis %g%s", "two numbers from %g to %g%s", a, b, open ? L(", null lässt eine Seite offen", ", null leaves a side open") : "");
    }
    return !bad;
  }

  bool when(json_t o, guest_when_t &w)
  {
    static const char *const SKY[6] = { "clear", "clouds", "overcast", "rain", "snow", "fog" };
    float m[2] = { 0, 0 };
    w = { { -INFINITY, INFINITY }, { -INFINITY, INFINITY }, { -INFINITY, INFINITY }, GW_CLEAR | GW_CLOUDS | GW_OVERCAST, 0, { 0, 24 }, { 0, 0 }, { 1, 0 }, 0, {} };
    if (o.isNull()) return !bad;
    step_t at_(*this, "when");
    if (!keys(o, "temp wind rain sky light hours months easter dates")) return false;
    range(o, "temp", -50, 60, true, w.temp);
    range(o, "wind", 0, 12, true, w.wind);
    range(o, "rain", 0, 50, true, w.rain);
    range(o, "hours", 0, 24, false, w.hours);
    range(o, "months", 1, 12, false, m);
    w.months[0] = (uint8_t)m[0];
    w.months[1] = (uint8_t)m[1];
    if (!o["easter"].isNull()) {
      step_t s(*this, "easter");
      json_t v = o["easter"];
      if (count(v) != 2 || !is_whole(v[0], -60, 60) || !is_whole(v[1], -60, 60) || v[0].as<int>() > v[1].as<int>())
        return FAIL("zwei Tage von -60 bis 60, 0 ist Ostersonntag", "two days from -60 to 60, 0 is Easter Sunday");
      w.easter[0] = (int8_t)v[0].as<int>();
      w.easter[1] = (int8_t)v[1].as<int>();
    }
    if (!o["sky"].isNull()) {
      step_t s(*this, "sky");
      w.sky = 0;
      for (json_t v : o["sky"].as<JsonArrayConst>()) {
        int i = 0;
        while (i < 6 && !(v == SKY[i])) i++;
        w.sky |= i < 6 ? 1 << i : 0x80;
      }
      if (!w.sky || w.sky & 0x80) return FAIL("eine Liste aus \"clear\", \"clouds\", \"overcast\", \"rain\", \"snow\", \"fog\"", "a list of \"clear\", \"clouds\", \"overcast\", \"rain\", \"snow\", \"fog\"");
    }
    if (!o["rain"].isNull() && !(w.sky & GW_RAIN)) {
      step_t s(*this, "rain");
      return FAIL("braucht \"rain\" in \"sky\"", "needs \"rain\" in \"sky\"");
    }
    if (!o["light"].isNull()) {
      step_t s(*this, "light");
      if (!(o["light"] == "day") && !(o["light"] == "night")) return FAIL("\"day\" oder \"night\"", "\"day\" or \"night\"");
      w.light = o["light"] == "day" ? 1 : -1;
    }
    return dates(o["dates"], w.dates, &w.n_dates);
  }

  bool weight(json_t v, float *out)
  {
    if (v.isNull()) return !bad;
    step_t w(*this, "weight");
    if (!is_num(v, 0, 20) || v.as<float>() <= 0) return FAIL("eine Zahl über 0 bis 20", "a number above 0 up to 20");
    *out = v.as<float>();
    return !bad;
  }

  bool head(json_t j, guest_head_t &h)
  {
    if (!keys(j, "format id name note when weight peak behind distance start choose each functions birds parts draw end", "format id name")) return false;
    if (!(j["format"] == 1)) { step_t w(*this, "format"); return FAIL("muss 1 sein", "must be 1"); }
    const char *id = j["id"].as<const char *>();
    size_t      n = id ? strlen(id) : 0;
    bool        ok = n >= 1 && n < GUEST_ID;
    for (size_t i = 0; ok && i < n; i++) ok = (id[i] >= 'a' && id[i] <= 'z') || isdigit((uint8_t)id[i]) || id[i] == '-';
    if (!ok) { step_t w(*this, "id"); return FAIL("1 bis %d Zeichen aus a-z, 0-9 und -", "1 to %d characters of a-z, 0-9 and -", GUEST_ID - 1); }
    strlcpy(h.id, id, sizeof(h.id));
    {
      step_t w(*this, "name");
      if (!keys(j["name"], "de en", "de en")) return false;
      for (int i = 0; i < 2; i++) {
        const char *k = i ? "en" : "de", *s = j["name"][k].as<const char *>();
        if (!s || strspn(s, " \t") == strlen(s) || strlen(s) >= GUEST_NAME) {
          step_t q(*this, k);
          return FAIL("ein Text mit höchstens %d Byte (Umlaute zählen doppelt)", "a text of at most %d bytes", GUEST_NAME - 1);
        }
        strlcpy(h.name[i], s, GUEST_NAME);
      }
    }
    h.weight = 3;
    if (!when(j["when"], h.when) || !weight(j["weight"], &h.weight)) return false;
    if (!j["peak"].isNull()) {
      step_t w(*this, "peak");
      if (!keys(j["peak"], "dates weight", "dates weight") || !dates(j["peak"]["dates"], h.peak_on, &h.n_peak) || !weight(j["peak"]["weight"], &h.peak)) return false;
    }
    h.distance = 40;
    if (!j["distance"].isNull()) {
      step_t w(*this, "distance");
      if (!is_num(j["distance"], 5, 500)) return FAIL("eine Zahl von 5 bis 500 (Meter)", "a number from 5 to 500 (metres)");
      h.distance = j["distance"].as<float>();
    }
    if (!j["behind"].isNull()) {
      step_t w(*this, "behind");
      if (j["behind"] == "clouds")          h.flags = SHF_FAR;
      else if (j["behind"] == "moon-front") h.flags = SHF_FRONT;
      else return FAIL("\"clouds\" oder \"moon-front\"", "\"clouds\" or \"moon-front\"");
    }
    return !bad;
  }

  /*--- names ---*/

  int find(const char *s, int l) const
  {
    for (int i = names - 1; i >= 0; i--) if (!strncmp(name[i].s, s, l) && !name[i].s[l]) return name[i].slot;
    return -1;
  }
  static bool taken(const char *n)
  {
    for (const char *k : KNOWN) if (!strcmp(k, n)) return true;
    for (const auto &q : FUNC) if (!strcmp(q.name, n)) return true;
    return false;
  }
  /*  A new one; its slot, -1 if it cannot be. */
  int add(const char *n)
  {
    if (bad) return -1;
    size_t l = 0;
    if (isalpha((uint8_t)n[0]) || n[0] == '_') while (isalnum((uint8_t)n[l]) || n[l] == '_') l++;
    if (!l || n[l] || l > 16)  { FAIL("\"%.24s\" ist kein Name (Buchstaben, Ziffern und _, höchstens 16)", "\"%.24s\" is no name (letters, digits and _, at most 16)", n); return -1; }
    if (taken(n))              { FAIL("\"%s\" ist schon vergeben", "\"%s\" is taken already", n); return -1; }
    if (slots >= MAX_NAMES)    { FAIL("mehr als %d Namen", "more than %d names", MAX_NAMES); return -1; }
    strlcpy(name[names].s, n, 17);
    name[names++].slot = (uint8_t)slots;
    return slots++;
  }
  /*  { name: expression, ... }: each may use those before it. */
  set_t *sets(json_t o, const char *key, bool rnd = false, bool again = false)
  {
    set_t *first = NULL, **link = &first;
    if (bad || o.isUnbound()) return NULL;
    step_t w(*this, key);
    if (!o.is<JsonObjectConst>()) { FAIL("hier gehört ein Objekt { … } hin", "an object { … } belongs here"); return NULL; }
    for (JsonPairConst p : o.as<JsonObjectConst>()) {
      const char  *k = p.key().c_str();
      code_t       c;
      { step_t q(*this, k); c = expr(p.value(), rnd); }
      const int    known = again && !taken(k) ? find(k, strlen(k)) : -1, slot = known >= 0 ? known : add(k);
      set_t       *s = bad ? NULL : make<set_t>();
      if (!s) return NULL;
      s->slot = (uint8_t)slot;
      s->code = c;
      *link = s;
      link  = &s->next;
    }
    return first;
  }

  /*--- expressions ---*/

  /*  Something wrong with the expression that is read. */
  bool wrong(const char *fmt, ...) __attribute__((format(printf, 2, 3)))
  {
    char    m[96];
    va_list v;
    va_start(v, fmt);
    vsnprintf(m, sizeof(m), fmt, v);
    va_end(v);
    return fail("\"%.47s%s\": %s", src, strlen(src) > 47 ? "…" : "", m);
  }
#define WRONG(de, en, ...) wrong(cfg.lang == LANG_EN ? (en) : (de), ##__VA_ARGS__)
  void next(void)
  {
    while (*at == ' ' || *at == '\t' || *at == '\n' || *at == '\r') at++;
    tok = { 0, 0, at, 0 };
    if (!*at || bad) return;
    auto in_name = [](char c) { return isalnum((uint8_t)c) || c == '_'; };
    const char *e = at;
    if (*e == '#') {
      for (e++; isxdigit((uint8_t)*e); e++) {}
      if (e - at == 7 && !in_name(*e)) { tok.t = 'n'; tok.n = (float)strtol(at + 1, NULL, 16); }
    }
    else if (isdigit((uint8_t)*e) || (*e == '.' && isdigit((uint8_t)e[1]))) {
      char b[32];
      while (isdigit((uint8_t)*e)) e++;
      if (*e == '.') for (e++; isdigit((uint8_t)*e); e++) {}
      if (e - at < (int)sizeof(b)) { snprintf(b, sizeof(b), "%.*s", (int)(e - at), at); tok.t = 'n'; tok.n = strtof(b, NULL); }
    }
    else if (in_name(*e)) { while (in_name(*e)) e++; tok.t = 'i'; }
    else {
      static const char TWO[6][3] = { "<=", ">=", "==", "!=", "&&", "||" };
      for (int i = 0; i < 6; i++) if (e[0] == TWO[i][0] && e[1] == TWO[i][1]) { tok.t = "LGENAO"[i]; e += 2; }
      if (!tok.t && strchr("-+*/%<>!?:(),", *e)) tok.t = *e++;
    }
    if (!tok.t) { WRONG("unerwartet bei \"%.8s\"", "unexpected at \"%.8s\"", at); return; }
    tok.l = e - at;
    at = e;
  }
  void emit(uint8_t op, int n = 0, int a = 0)
  {
    if (bad) return;
    if (program + ++ops > MAX_OPS) { FAIL("die Datei rechnet zu viel", "the file calculates too much"); return; }
    code[words] = {};
    code[words].op = op;
    code[words].n  = (uint8_t)n;
    code[words++].a = (int16_t)a;
    height += op <= O_VAR ? 1 : op == O_NEG || op == O_NOT || op == O_HASH ? 0 : op == O_CALL || op >= O_SIN ? 1 - n : -1;
    if (height > 24) WRONG("zu viele Zwischenwerte", "too many values at once");
    varies |= op == O_VAR || (op >= O_RND && op <= O_CALL);
  }
  void number(float v) { emit(O_NUM); if (!bad) code[words++].f = v; }
  bool need(char t)
  {
    if (bad) return false;
    if (tok.t != t) return WRONG("\"%c\" fehlt", "\"%c\" is missing", t);
    next();
    return !bad;
  }
  void choice(void)                        /* a ? b : c                                   */
  {
    if (bad) return;
    if (++nested > 12) { WRONG("zu tief verschachtelt", "nested too deeply"); return; }
    binary(0);
    if (tok.t == '?' && !bad) {
      next();
      const int j = words;
      emit(O_JZ);
      choice();
      if (!need(':')) return;
      const int e = words;
      emit(O_JMP);
      code[j].a = (int16_t)(words - j - 1);
      choice();
      code[e].a = (int16_t)(words - e - 1);
    }
    nested--;
  }
  void binary(int least)
  {
    static const struct { char t; uint8_t level, op; } OP[] = { { 'O', 0, O_OR }, { 'A', 1, O_AND }, { 'E', 2, O_EQ }, { 'N', 2, O_NE }, { '<', 3, O_LT }, { '>', 3, O_GT },
      { 'L', 3, O_LE }, { 'G', 3, O_GE }, { '+', 4, O_ADD }, { '-', 4, O_SUB }, { '*', 5, O_MUL }, { '/', 5, O_DIV }, { '%', 5, O_MOD } };
    primary();
    while (!bad) {
      int i = 0;
      while (i < 13 && OP[i].t != tok.t) i++;
      if (i == 13 || OP[i].level < least) return;
      next();
      binary(OP[i].level + 1);
      emit(OP[i].op);
    }
  }
  void primary(void)
  {
    char sign[4];
    int  n = 0;
    for (; !bad && (tok.t == '-' || tok.t == '!'); next()) {
      if (n == 4) { WRONG("zu viele Vorzeichen", "too many signs"); return; }
      sign[n++] = tok.t;
    }
    value();
    while (n) emit(sign[--n] == '-' ? O_NEG : O_NOT);
  }
  void value(void)
  {
    if (bad) return;
    const auto k = tok;
    if (!k.t) { WRONG("bricht mittendrin ab", "breaks off"); return; }
    next();
    if (k.t == 'n') { number(k.n); return; }
    if (k.t == '(') { choice(); need(')'); return; }
    if (k.t != 'i') { WRONG("\"%.*s\" steht an der falschen Stelle", "\"%.*s\" stands in the wrong place", k.l, k.s); return; }
    const int l = min(k.l, 24);
    if (tok.t != '(') {
      const int slot = find(k.s, k.l);
      if (slot < 0) WRONG("der Name \"%.*s\" ist hier nicht bekannt", "the name \"%.*s\" is not known here", l, k.s);
      else emit(O_VAR, 0, slot);
      return;
    }
    next();
    int n = 0;
    if (tok.t != ')') for (;;) {
      choice();
      n++;
      if (bad || tok.t != ',') break;
      next();
    }
    if (!need(')')) return;
    int op = -1, args = 0, a = 0;
    for (const auto &q : FUNC) if ((int)strlen(q.name) == k.l && !strncmp(q.name, k.s, k.l)) { op = q.op; args = q.n; }
    for (int i = 0; op < 0 && i < f->fns; i++) if ((int)strlen(f->fn[i].name) == k.l && !strncmp(f->fn[i].name, k.s, k.l)) { op = O_CALL; args = f->fn[i].args; a = i; }
    if (op < 0) { WRONG("die Funktion \"%.*s\" gibt es nicht", "there is no function \"%.*s\"", l, k.s); return; }
    if (op == O_RND && !random) { WRONG("rnd() gibt es nur in \"start\"; für viele gleiche Teile nimm hash(n)", "rnd() only works in \"start\"; for many equal parts take hash(n)"); return; }
    if (op == O_PICK ? n < 2 || n > 9 : n != args) {
      if (op == O_PICK) WRONG("pick() braucht 2 bis 9 Werte, nicht %d", "pick() needs 2 to 9 values, not %d", n);
      else WRONG("%.*s() braucht %d Wert%s, nicht %d", "%.*s() needs %d value%s, not %d", l, k.s, args, args == 1 ? "" : L("e", "s"), n);
      return;
    }
    emit(op, n, a);
  }
  code_t expr(json_t v, bool rnd = false)
  {
    const code_t none = { NULL, 0 };
    if (bad) return none;
    words = ops = height = nested = 0;
    varies = false;
    random = rnd;
    if (v.is<float>()) {
      if (!isfinite(v.as<float>())) { FAIL("keine Zahl", "not a number"); return none; }
      number(v.as<float>());
    }
    else if (v.is<const char *>()) {
      src = at = v.as<const char *>();
      next();
      if (!tok.t) WRONG("leer", "empty");
      choice();
      if (!bad && tok.t) WRONG("unerwartet: \"%.*s\"", "unexpected: \"%.*s\"", min(tok.l, 24), tok.s);
      if (!bad && !varies && ops > 1) {    /* always the same: worked out here             */
        calc->steps = calc->sp = 0;
        const float r = run(*calc, { code, (uint16_t)words });
        words = ops = 0;
        number(r);
      }
    }
    else FAIL("hier gehört eine Zahl oder ein Ausdruck in Anführungszeichen hin", "a number or an expression in quotation marks belongs here");
    word_t *w = bad ? NULL : make<word_t>(words);
    if (!w) return none;
    memcpy(w, code, words * sizeof(word_t));
    program += ops;
    return { w, (uint16_t)words };
  }
  code_t plain(float v)                    /* what stands there if the file says nothing  */
  {
    word_t *w = bad ? NULL : make<word_t>(2);
    if (!w) return { NULL, 0 };
    w[0].op = O_NUM;
    w[1].f  = v;
    return { w, 2 };
  }
  code_t expr(json_t o, const char *key, float otherwise)
  {
    json_t v = o[key];
    if (v.isUnbound()) return plain(otherwise);
    step_t w(*this, key);
    return expr(v);
  }
  code_t must(json_t o, const char *key)
  {
    if (o[key].isUnbound()) { FAIL("\"%s\" fehlt", "\"%s\" is missing", key); return { NULL, 0 }; }
    step_t w(*this, key);
    return expr(o[key]);
  }
  /*  n values in a list; `one`: a single one stands for both. */
  bool list(json_t v, int n, code_t *out, bool one = false)
  {
    if (bad) return false;
    if (one && count(v) < 0) { out[0] = out[1] = expr(v); return !bad; }
    if (count(v) != n) return FAIL("hier gehören %d Werte in einer Liste hin", "a list of %d values belongs here", n);
    int i = 0;
    for (json_t q : v.as<JsonArrayConst>()) { step_t w(*this, NULL, i); out[i++] = expr(q); }
    return !bad;
  }
  bool list(json_t o, const char *key, int n, code_t *out, bool one = false) { step_t w(*this, key); return list(o[key], n, out, one); }

  /*--- birds, functions and parts ---*/

  bird_t *bird(json_t o, const char *id)
  {
    if (!keys(o, "note wing wrist wing_color body color tail tail_color glide flap through", "wing wrist wing_color body color glide flap")) return NULL;
    bird_t *b = make<bird_t>();
    if (!b) return NULL;
    strlcpy(b->name, id, sizeof(b->name));
    auto rows = [&](const char *key, int least, int most, int each, auto put) {
      step_t w(*this, key);
      const int n = count(o[key]);
      bool      ok = n >= least && n <= most;
      if (ok) {
        int i = 0;
        for (json_t r : o[key].as<JsonArrayConst>()) {
          ok = ok && count(r) == each;
          for (int k = 0; ok && k < each; k++) ok = is_num(r[k], -360, 360);
          if (!ok) break;
          put(i++, r);
        }
      }
      if (!ok) FAIL("%d bis %d Zeilen mit je %d Zahlen", "%d to %d rows of %d numbers", least, most, each);
      return n;
    };
    auto two = [&](const char *key, float *out) {
      step_t w(*this, key);
      if (count(o[key]) != 2 || !is_num(o[key][0], -360, 360) || !is_num(o[key][1], -360, 360)) { FAIL("zwei Zahlen", "two numbers"); return; }
      out[0] = o[key][0].as<float>(); out[1] = o[key][1].as<float>();
    };
    auto part = [&](const char *key, float *out) {
      if (o[key].isNull()) return;
      step_t w(*this, key);
      if (!is_num(o[key], 0, 1)) { FAIL("eine Zahl von 0 bis 1", "a number from 0 to 1"); return; }
      *out = o[key].as<float>();
    };
    auto colour = [&](json_t v) {
      const int c = colour_of(v.as<const char *>());
      if (c < 0) FAIL("eine Farbe wie \"#d8dce3\"", "a colour like \"#d8dce3\"");
      return bytes(max(c, 0));
    };
    auto colours = [&](const char *key, int n, col_t *out) {
      step_t w(*this, key);
      if (count(o[key]) != n) { FAIL("%d Farben", "%d colours", n); return; }
      for (int i = 0; i < n; i++) { step_t q(*this, NULL, i); out[i] = colour(o[key][i]); }
    };
    b->n = (uint8_t)rows("wing", 3, 6, 3, [&](int i, json_t r) { b->s[i] = r[0].as<float>(); b->fwd[i] = r[1].as<float>(); b->aft[i] = r[2].as<float>(); });
    b->m = (uint8_t)rows("body", 2, 9, 2, [&](int i, json_t r) { b->axis[i][0] = r[0].as<float>(); b->axis[i][1] = r[1].as<float>(); });
    if (bad) return NULL;
    b->through = 0.35f;
    two("glide", b->glide);
    two("flap", b->flap);
    part("wrist", &b->wrist);
    part("through", &b->through);
    colours("wing_color", b->n - 1, b->part);
    col_t c[2] = {};
    colours("color", 2, c);
    b->body = c[0]; b->under = c[1];
    if (!o["tail"].isNull()) {
      float t[2] = {};
      two("tail", t);
      b->fan = t[0]; b->fan_wide = t[1];
      step_t w(*this, "tail_color");
      b->fan_col = colour(o["tail_color"]);
    }
    return bad ? NULL : b;
  }

  /*  "name(x, y)": "expression" */
  void function(const char *key, json_t v)
  {
    step_t w(*this, key);
    fn_t  &q = f->fn[f->fns];
    char   s[17];
    const char *p = key;
    auto   name_next = [&]() {                  /* the next name, "" if there is none          */
      while (*p == ' ') p++;
      int l = 0;
      if (isalpha((uint8_t)*p) || *p == '_') while (isalnum((uint8_t)p[l]) || p[l] == '_') l++;
      snprintf(s, sizeof(s), "%.*s", l, p);
      const bool ok = l > 0 && l <= 16;
      p += l;
      while (*p == ' ') p++;
      return ok;
    };
    auto shape = [&]() { FAIL("der Name muss wie \"f(x)\" oder \"f(x, y)\" aussehen", "the name must look like \"f(x)\" or \"f(x, y)\""); };
    if (f->fns >= MAX_FUNCS) { FAIL("mehr als %d Funktionen", "more than %d functions", MAX_FUNCS); return; }
    q = {};
    if (!name_next() || *p++ != '(') { shape(); return; }
    bool there = false;
    for (const auto &k : FUNC) there |= !strcmp(k.name, s);
    for (int i = 0; i < f->fns; i++) there |= !strcmp(f->fn[i].name, s);
    if (there) { FAIL("\"%s\" gibt es schon", "\"%s\" exists already", s); return; }
    strlcpy(q.name, s, sizeof(q.name));
    const int was = names;
    q.slot = (uint8_t)slots;
    for (;;) {
      if (!name_next()) { shape(); return; }
      if (q.args == 8) { FAIL("höchstens 8 Werte", "at most 8 values"); return; }
      if (add(s) < 0) return;
      q.args++;
      if (*p != ',') break;
      p++;
    }
    if (*p != ')' || p[1]) { shape(); return; }
    q.code = expr(v);
    names  = was;
    if (bad) return;
    int deep = 0;
    for (const word_t *c = q.code.w, *end = c + q.code.n; c < end; c += c->op == O_NUM ? 2 : 1) if (c->op == O_CALL) deep = max<int>(deep, f->fn[c->a].deep);
    q.deep = (uint8_t)(deep + 1);
    if (q.deep > 8) { FAIL("zu viele Funktionen ineinander", "too many functions within one another"); return; }
    f->fns++;
  }

  void part(const char *id, json_t v)
  {
    step_t w(*this, id);
    if (!keys(v, "with set draw note", "draw")) return;
    part_t *p = make<part_t>();
    if (!p) return;
    strlcpy(p->name, id, sizeof(p->name));
    const int was = names;
    p->slot = (uint8_t)slots;
    if (!v["with"].isNull()) {
      step_t q(*this, "with");
      if (count(v["with"]) < 0 || count(v["with"]) > 12) { FAIL("eine Liste von höchstens 12 Namen", "a list of at most 12 names"); return; }
      for (json_t a : v["with"].as<JsonArrayConst>()) { add(a.is<const char *>() ? a.as<const char *>() : ""); p->args++; }
    }
    p->set  = sets(v["set"], "set");
    deepest = 1;
    { step_t q(*this, "draw"); p->draw = items(v["draw"], 1); }
    p->deep  = (uint8_t)deepest;
    names    = was;
    p->next  = f->parts;
    f->parts = p;
  }

  /*--- what is drawn ---*/

  item_t *items(json_t a, int depth)
  {
    item_t *first = NULL, **link = &first;
    if (bad) return NULL;
    if (count(a) < 0)      { FAIL("hier gehört eine Liste [ … ] hin", "a list [ … ] belongs here"); return NULL; }
    if (depth > MAX_DEPTH) { FAIL("zu tief verschachtelt", "nested too deeply"); return NULL; }
    deepest = max(deepest, depth);
    int i = 0;
    for (json_t o : a.as<JsonArrayConst>()) {
      step_t  w(*this, NULL, i++);
      item_t *n = item(o, depth);
      if (!n) return NULL;
      *link = n;
      link  = &n->next;
    }
    return first;
  }
  item_t *item(json_t o, int depth)
  {
    const auto *k = solid ? SOLID : KIND, *found = k;
    const int   kinds = solid ? sizeof(SOLID) / sizeof(SOLID[0]) : sizeof(KIND) / sizeof(KIND[0]);
    int         n = 0;
    if (!o.is<JsonObjectConst>()) { FAIL("hier gehört ein Objekt { … } hin", "an object { … } belongs here"); return NULL; }
    for (int i = 0; i < kinds; i++) if (!o[k[i].name].isUnbound()) { found = &k[i]; n++; }
    if (n != 1) {
      char s[80] = "";
      for (int i = 0; i < kinds; i++) { if (i) strlcat(s, ", ", sizeof(s)); strlcat(s, k[i].name, sizeof(s)); }
      FAIL("braucht genau eines von: %s", "needs exactly one of: %s", s);
      return NULL;
    }
    char may[96];
    snprintf(may, sizeof(may), "%s note if %s", found->name, found->more);
    if (!keys(o, may)) return NULL;
    item_t *q = make<item_t>();
    if (!q) return NULL;
    q->kind = found->kind;
    if (!o["if"].isNull() && q->kind != I_REPEAT) q->cond = must(o, "if");
    switch (q->kind) {
      case I_GROUP: case I_SOLID: case I_REPEAT: nest(*q, o, depth); break;
      case I_USE:  use(*q, o, depth); break;
      case I_BIRD: flier(*q, o); break;
      default:     shape(*q, o, found->name);
    }
    return bad ? NULL : q;
  }
  /*  What has a list of items of its own. */
  __attribute__((noinline)) void nest(item_t &q, json_t o, int depth)
  {
    const int  was = names;
    const bool in_solid = solid;
    if (q.kind == I_REPEAT) {
      if (!is_whole(o["times"], 1, MAX_TIMES)) { step_t w(*this, "times"); FAIL("eine ganze Zahl von 1 bis %d", "a whole number from 1 to %d", MAX_TIMES); return; }
      q.n = (uint8_t)o["times"].as<int>();
      { step_t w(*this, "as"); q.slot = (uint8_t)add(o["as"].isNull() ? "i" : o["as"].is<const char *>() ? o["as"].as<const char *>() : ""); }
      q.set = sets(o["set"], "set");
      if (!o["if"].isNull()) q.cond = must(o, "if");
    }
    else {
      q.set = sets(o["set"], "set");
      if (!o["alpha"].isNull()) q.alpha[0] = must(o, "alpha");
      if (!o["at"].isNull())    list(o, "at", 2, q.v);
      else if (q.kind == I_SOLID) FAIL("\"at\" fehlt", "\"at\" is missing");
    }
    if (q.kind == I_GROUP) {
      if (!o["scale"].isNull()) list(o, "scale", 2, q.v + 2, true);
      if (!o["turn"].isNull())  q.v[4] = must(o, "turn");
      if (!o["warp"].isNull() && !bad) {
        const int inner = names;
        q.slot = (uint8_t)slots;
        if (slots + 2 > MAX_NAMES) { FAIL("mehr als %d Namen", "more than %d names", MAX_NAMES); return; }
        for (const char *s : { "x", "y" }) { strlcpy(name[names].s, s, 17); name[names++].slot = (uint8_t)slots++; }
        list(o, "warp", 2, q.v + 5);
        names = inner;
      }
    }
    if (q.kind == I_SOLID) {
      q.v[2]   = must(o, "size");
      q.tumble = !o["tumble"].isNull();
      if (q.tumble) list(o, "tumble", 3, q.v + 3);
      else { q.v[3] = expr(o, "heading", 0); q.v[4] = expr(o, "bank", 0); q.v[5] = expr(o, "view", 40); }
      if (!o["sort"].isNull() && !o["sort"].is<bool>()) { step_t w(*this, "sort"); FAIL("true oder false", "true or false"); }
      q.sort = o["sort"].as<bool>();
      solid  = true;
    }
    const char *key = q.kind == I_GROUP ? "group" : q.kind == I_SOLID ? "solid" : "repeat";
    { step_t w(*this, key); q.draw = items(o[key], depth + 1); }
    solid = in_solid;
    names = was;
  }
  __attribute__((noinline)) void use(item_t &q, json_t o, int depth)
  {
    const char *id = o["use"].is<const char *>() ? o["use"].as<const char *>() : "?";
    const part_t *p = f->parts;
    while (p && strcmp(p->name, id)) p = p->next;
    if (!p) { step_t w(*this, "use"); FAIL("das Teil \"%.24s\" gibt es nicht (oder erst weiter unten)", "there is no part \"%.24s\" (or only further down)", id); return; }
    if (depth + p->deep > MAX_NESTED) { FAIL("zu tief verschachtelt", "nested too deeply"); return; }
    deepest = max(deepest, depth + p->deep);
    q.part  = p;
    json_t  with = o["with"];
    step_t  w(*this, "with");
    if (!with.isNull() && !with.is<JsonObjectConst>()) { FAIL("hier gehört ein Objekt { … } hin", "an object { … } belongs here"); return; }
    const int n = with.isNull() ? 0 : (int)with.size();
    q.pts = p->args ? make<code_t>(p->args) : NULL;
    for (int i = 0; i < p->args && !bad; i++) {
      const char *a = arg(*p, i);
      if (with[a].isUnbound()) { FAIL("\"%s\" fehlt", "\"%s\" is missing", a); return; }
      q.pts[i] = must(with, a);
    }
    if (n > p->args && !bad) FAIL("mehr Werte, als das Teil kennt", "more values than the part knows");
  }
  /*  The names of a part's values are gone from `name` by now, but stand in the file still. */
  json_t      top;
  const char *arg(const part_t &p, int i) const { return top["parts"][(const char *)p.name]["with"][i].as<const char *>(); }

  __attribute__((noinline)) void flier(item_t &q, json_t o)
  {
    static const struct { const char *key; float other; } V[6] = { { "heading", 0 }, { "bank", 0 }, { "view", 40 }, { "beat", 0 }, { "flap", 1 }, { "shade", 1 } };
    const char *id = o["bird"].is<const char *>() ? o["bird"].as<const char *>() : "?";
    const bird_t *b = f->birds;
    while (b && strcmp(b->name, id)) b = b->next;
    if (!b) { step_t w(*this, "bird"); FAIL("den Vogel \"%.24s\" gibt es nicht in \"birds\"", "there is no \"%.24s\" in \"birds\"", id); return; }
    q.bird = b;
    list(o, "at", 2, q.v);
    q.v[2] = must(o, "span");
    for (int i = 0; i < 6; i++) q.v[3 + i] = expr(o, V[i].key, V[i].other);
    if (!o["alpha"].isNull()) q.alpha[0] = must(o, "alpha");
  }
  __attribute__((noinline)) void shape(item_t &q, json_t o, const char *key)
  {
    if (o["color"].isNull()) { FAIL("\"color\" fehlt", "\"color\" is missing"); return; }
    list(o, "color", 2, q.color, true);
    if (!o["alpha"].isNull()) list(o, "alpha", 2, q.alpha, true);
    if (!o["light"].isNull()) {
      if (o["light"] == "own")        q.tone = TONE_OWN;
      else if (o["light"] == "shade") q.tone = TONE_SHADE;
      else if (o["light"] == "high")  q.tone = TONE_HIGH;
      else { step_t w(*this, "light"); FAIL("\"own\": leuchtet selbst, \"shade\": liegt im Schatten, \"high\": so hoch, dass abends noch die Sonne scheint", "\"own\": it shines, \"shade\": it lies in the shade, \"high\": so high that the sun still shines in the evening"); return; }
    }
    if (q.kind == I_GLOW || q.kind == I_WASH) { q.tone = TONE_OWN; list(o, key, solid ? 4 : 3, q.v); return; }
    if (q.kind == I_TRAIL) { list(o, key, 3, q.v); q.v[3] = must(o, "length"); return; }
    if (q.kind == I_LINE || q.kind == I_ROD) q.v[0] = must(o, "width");
    q.round = 1;
    if (!o["round"].isNull()) {
      step_t w(*this, "round");
      if (!is_whole(o["round"], 1, 4)) { FAIL("1 bis 4", "1 to 4"); return; }
      q.round = (uint8_t)o["round"].as<int>();
    }
    json_t v = o[key];
    if (q.kind == I_OVAL) {
      const int n = count(v);
      if (n != 4 && n != 5) { step_t w(*this, key); FAIL("[x, y, Radius x, Radius y] oder dazu die Drehung in Grad", "[x, y, radius x, radius y] or with a turn in degrees"); return; }
      list(o, key, n, q.v);
      return;
    }
    if (q.kind == I_FACE || q.kind == I_BODY || q.kind == I_ROD) {
      const int least = q.kind == I_FACE ? 3 : 2, most = q.kind == I_BODY ? 9 : 8, each = q.kind == I_BODY ? 2 : 3, n = count(v);
      q.through = 0.35f;
      if (!o["through"].isNull()) {
        step_t w(*this, "through");
        if (!is_num(o["through"], 0, 1)) { FAIL("eine Zahl von 0 bis 1", "a number from 0 to 1"); return; }
        q.through = o["through"].as<float>();
      }
      step_t w(*this, key);
      if (n < least || n > most) { FAIL("%d bis %d Punkte", "%d to %d points", least, most); return; }
      q.n   = (uint8_t)n;
      q.pts = make<code_t>(n * each);
      int i = 0;
      if (!bad) for (json_t p : v.as<JsonArrayConst>()) { step_t s(*this, NULL, i); list(p, each, q.pts + each * i++); }
      return;
    }
    step_t w(*this, key);
    const int n = path(q, v), all = q.kind == I_FILL ? n * q.round : (n - 1) * q.round + 1;
    if (bad) return;
    if (n < (q.kind == I_FILL ? 3 : 2)) FAIL("zu wenige Punkte", "too few points");
    else if (all > PATH_MAX_PTS) FAIL("%d Punkte, erlaubt sind %d", "%d points, allowed are %d", all, PATH_MAX_PTS);
  }
  /*  Points one by one, x, y, x, y ..., or curves { "v": [from, to, how many], "x": .., "y": .. }. */
  int path(item_t &q, json_t v)
  {
    spot_t **link = &q.path;
    int      n = 0, i = 0;
    auto     curve = [&](json_t c) {
      if (!keys(c, "v x y", "v x y")) return;
      spot_t *s = make<spot_t>();
      if (!s) return;
      const int was = names;
      {
        step_t w(*this, "v");
        if (count(c["v"]) != 3 || !is_whole(c["v"][2], 2, PATH_MAX_PTS)) { FAIL("[von, bis, Anzahl], Anzahl 2 bis %d", "[from, to, how many], 2 to %d of them", PATH_MAX_PTS); return; }
        s->n = (uint8_t)c["v"][2].as<int>();
        { step_t e(*this, NULL, 0); s->from = expr(c["v"][0]); }
        { step_t e(*this, NULL, 1); s->to   = expr(c["v"][1]); }
      }
      s->slot = (uint8_t)add("v");
      s->x = must(c, "x");
      s->y = must(c, "y");
      names = was;
      n += s->n;
      *link = s;
      link  = &s->next;
    };
    if (v.is<JsonObjectConst>()) { curve(v); return n; }
    if (count(v) < 0) { FAIL("hier gehört eine Liste [ … ] hin", "a list [ … ] belongs here"); return 0; }
    spot_t *half = NULL;                   /* has its x, waits for the y                  */
    for (json_t p : v.as<JsonArrayConst>()) {
      step_t w(*this, NULL, i++);
      if (bad) return 0;
      if (p.is<JsonObjectConst>() && !half) { curve(p); continue; }
      if (p.is<JsonObjectConst>()) break;
      if (half) { half->y = expr(p); half = NULL; n++; continue; }
      half = make<spot_t>();
      if (!half) return 0;
      half->x = expr(p);
      *link = half;
      link  = &half->next;
    }
    if (half) FAIL("zu einem x fehlt das y", "an x is without its y");
    return n;
  }

  bool all(json_t j)
  {
    top = j;
    for (const char *k : KNOWN) { strlcpy(name[names].s, k, 17); name[names++].slot = (uint8_t)slots++; }
    if (!head(j, f->head)) return false;
    if (j["draw"].isNull() || j["end"].isNull()) return FAIL("\"%s\" fehlt", "\"%s\" is missing", j["draw"].isNull() ? "draw" : "end");
    f->start = sets(j["start"], "start", true);
    f->fn    = make<fn_t>(MAX_FUNCS);
    auto each_of = [&](const char *key, auto what) {
      json_t o = j[key];
      if (bad || o.isNull()) return;
      step_t w(*this, key);
      if (!o.is<JsonObjectConst>()) { FAIL("hier gehört ein Objekt { … } hin", "an object { … } belongs here"); return; }
      for (JsonPairConst p : o.as<JsonObjectConst>()) if (!bad) what(p.key().c_str(), p.value());
    };
    each_of("functions", [&](const char *k, json_t v) { function(k, v); });
    f->tries = 1;
    if (!j["choose"].isNull()) {
      step_t w(*this, "choose");
      if (!keys(j["choose"], "tries best", "tries best")) return false;
      if (!is_whole(j["choose"]["tries"], 2, 24)) { step_t q(*this, "tries"); return FAIL("eine ganze Zahl von 2 bis 24", "a whole number from 2 to 24"); }
      f->tries = (uint8_t)j["choose"]["tries"].as<int>();
      f->best  = must(j["choose"], "best");
    }
    f->each = sets(j["each"], "each", false, true);
    each_of("birds", [&](const char *k, json_t v) { step_t w(*this, k); if (bird_t *b = bird(v, k)) { b->next = f->birds; f->birds = b; } });
    each_of("parts", [&](const char *k, json_t v) { part(k, v); });
    if (!bad) { step_t w(*this, "draw"); f->draw = items(j["draw"], 0); }
    f->end = must(j, "end");
    return !bad;
  }
};

guest_file_t *guest_read(const char *text, size_t len, char *why, size_t cap)
{
  guest_file *f = (guest_file *)psram0(sizeof(guest_file));
  reader_t   *r = (reader_t *)psram0(sizeof(reader_t));
  bool        ok = f && r;
  if (ok) {
    new (r) reader_t();
    r->f     = f;
    r->why   = why;
    r->cap   = cap;
    r->name  = (reader_t::name_t *)psram0((MAX_NAMES + 1) * sizeof(reader_t::name_t));
    r->calc  = (guest_run *)psram0(sizeof(guest_run));
    r->code  = (word_t *)psram0((2 * MAX_OPS + 4) * sizeof(word_t));
    ok = r->name && r->calc && r->code;
  }
  if (!ok) snprintf(why, cap, "%s", L("kein Speicher frei", "no memory left"));
  else if (len > GUEST_BYTES) ok = r->fail(L("Datei zu groß: %u Byte, erlaubt sind %u", "file too large: %u bytes, allowed are %u"), (unsigned)len, (unsigned)GUEST_BYTES);
  else {
    bool         deep = false;
    const size_t at = json_breaks(text, len, &deep);
    if (at < len || !len) {
      int line = 1, col = 1;
      for (size_t i = 0; i < at; i++) if (text[i] == '\n') { line++; col = 1; } else if ((text[i] & 0xC0) != 0x80) col++;
      ok = deep ? r->fail(L("Zeile %d, Spalte %d: zu tief verschachtelt", "line %d, column %d: nested too deeply"), line, col)
                : r->fail(L("Zeile %d, Spalte %d: kein gültiges JSON (oft fehlt ein Komma, eine Klammer oder ein Anführungszeichen)",
                            "line %d, column %d: not valid JSON (often a comma, a bracket or a quotation mark is missing)"), line, col);
    }
    else {
      PSRAM_DOC(doc);
      const DeserializationError e = deserializeJson(doc, text, len, DeserializationOption::NestingLimit(MAX_JSON + 1));
      ok = e ? r->fail("%s", e.c_str()) : r->all(doc.as<json_t>());
    }
  }
  if (r) { heap_caps_free(r->name); heap_caps_free(r->calc); heap_caps_free(r->code); }
  heap_caps_free(r);
  if (ok) return f;
  guest_free(f);
  return NULL;
}

const guest_head_t &guest_head(const guest_file_t *f) { return f->head; }

void guest_free(guest_file_t *f)
{
  if (!f) return;
  for (chunk_t *c = f->mem; c; ) { chunk_t *n = c->next; heap_caps_free(c); c = n; }
  heap_caps_free(f);
}

/*----- the player -----------------------------------------------------------------------------------*/

/*  Where a group stands within the one it is in; the page is the last of them. */
struct place_t { float a, b, c, d, e, f, size; const place_t *up; const item_t *warp; };
typedef struct { frame_t f; float x, y, s; } pose_t;

static void place(guest_run &m, const place_t *p, float x, float y, float *ox, float *oy)
{
  for (; p; p = p->up) {
    if (p->warp) {
      const int s = p->warp->slot;
      m.v[s] = x; m.v[s + 1] = y;
      x = run(m, p->warp->v[5]);
      y = run(m, p->warp->v[6]);
    }
    const float u = p->a * x + p->c * y + p->e;
    y = p->b * x + p->d * y + p->f;
    x = u;
  }
  *ox = clampf(x * K, -1900, 1900);
  *oy = clampf(y * K, -1900, 1900);
}

/*  How much of `alpha` is left with the strength `c` of an item, if it has one. */
static float dimmed(guest_run &m, const code_t &c, float alpha) { return c.n ? alpha * clampf(run(m, c), 0, 1) : alpha; }

static col_t tone(col_t c, uint8_t how, vec_t n = UP, float through = 0.35f)
{
  return how == TONE_OWN ? c : how == TONE_SHADE ? dull(c) : lit(c, n, through, how == TONE_HIGH);
}

static shape_t *new_shape(guest_run &m, uint8_t kind, int n, col_t c, col_t c2, float a, float a2)
{
  if (m.steps > MAX_STEPS) { m.cut = true; return NULL; }
  shape_t *s = shape_new(*m.out, kind, m.f->head.flags, n);
  if (!s) return NULL;
  s->a  = part8(a);
  s->a2 = part8(a2);
  set_col(s->c, c);
  set_col(s->c2, c2);
  return s;
}
static void polygon(guest_run &m, const place_t &f, const float *x, const float *y, int n, col_t c, col_t c2, float a, float a2)
{
  shape_t *s = new_shape(m, SH_FILL, n, c, c2, a, a2);
  if (!s) return;
  for (int i = 0; i < n; i++) {
    float u, v;
    place(m, &f, x[i], y[i], &u, &v);
    m.out->point[s->at + i] = { fine(u), fine(v) };
  }
  shape_done(*m.out, s, n, 0);
}
/*  Along n points, from the colour and strength at its start to those at its end. */
static void polyline(guest_run &m, const place_t &f, const float *x, const float *y, int n, float width, col_t c, col_t c2, float a, float a2)
{
  const float half = max(width, 0.0f) * f.size * K / 2, d = 1.0f / (n - 1);
  float       u, v, u1, v1;
  place(m, &f, x[0], y[0], &u, &v);
  for (int i = 0; i + 1 < n; i++, u = u1, v = v1) {
    place(m, &f, x[i + 1], y[i + 1], &u1, &v1);
    shape_t *s = new_shape(m, SH_LINE, 3, mix(c, c2, i * d), mix(c, c2, (i + 1) * d), mixf(a, a2, i * d), mixf(a, a2, (i + 1) * d));
    if (!s) return;
    pt_t *p = m.out->point + s->at;
    p[0] = { fine(u), fine(v) };
    p[1] = { fine(u1), fine(v1) };
    p[2] = { fine(half), 0 };
    shape_done(*m.out, s, 2, half + 1);
  }
}
static void disc(guest_run &m, const place_t &f, uint8_t kind, float x, float y, float r, col_t c, float a)
{
  shape_t *s = new_shape(m, kind, 2, c, c, a, a);
  if (!s) return;
  float u, v;
  place(m, &f, x, y, &u, &v);
  r = max(r, 0.0f) * f.size * K * (kind == SH_GLOW ? 3.2f : 1);
  m.out->point[s->at]     = { fine(u), fine(v) };
  m.out->point[s->at + 1] = { fine(r), 0 };
  shape_done(*m.out, s, 1, r);
}

/*  What an airliner leaves behind it, from x, y back against the direction it flies: ten parts, so that
 *  each reaches over few pixels. trail_row() in sky_guests.cpp draws them. */
static __attribute__((noinline)) void trail(guest_run &m, const place_t &f, const float *v, col_t c, float a)
{
  float x, y, x1, y1;
  place(m, &f, v[0], v[1], &x, &y);
  place(m, &f, v[0] - cosf(rad(v[2])), v[1] - sinf(rad(v[2])), &x1, &y1);
  const float k = max(sqrtf((x - x1) * (x - x1) + (y - y1) * (y - y1)), 1e-3f), ux = (x - x1) / k, uy = (y - y1) / k, len = clampf(v[3], 10, 1000);
  for (int i = 0; i < TRAIL_PARTS; i++) {
    const float from = len * i / TRAIL_PARTS * k, to = len * (i + 1) / TRAIL_PARTS * k;
    shape_t *s = new_shape(m, SH_TRAIL, 5, c, {}, a, 0);
    if (!s) return;
    pt_t *p = m.out->point + s->at;
    p[0] = { fine(x - ux * from), fine(y - uy * from) };
    p[1] = { fine(x - ux * to), fine(y - uy * to) };
    p[2] = { fine(x), fine(y) };
    p[3] = { (int16_t)lroundf(ux * 30000), (int16_t)lroundf(uy * 30000) };
    p[4] = { (int16_t)lroundf(clampf(k, 0, 15) * 2048), (int16_t)lroundf(len * 16) };
    s->a2    = (uint8_t)i;
    s->c2[0] = (uint8_t)(hash((float)m.seed) * 255);
    shape_done(*m.out, s, 2, (3.6f + 0.0275f * to / k) * k);
  }
}

static void face(guest_run &m, const place_t &f, const pose_t &q, const vec_t *p, int n, col_t c, float through, uint8_t how, float a)
{
  float x[8], y[8];
  for (int i = 0; i < n; i++) { flat(q.f, p[i], &x[i], &y[i]); x[i] = q.x + x[i] * q.s; y[i] = q.y + y[i] * q.s; }
  c = tone(c, how, facing(q.f, p, n), through);
  polygon(m, f, x, y, n, c, c, a, a);
}

static __attribute__((noinline)) void bird(guest_run &m, const place_t &f, const item_t &o, float alpha)
{
  float v[9];
  for (int i = 0; i < 9; i++) v[i] = run(m, o.v[i]);
  const bird_t &B = *o.bird;
  const float   a = dimmed(m, o.alpha[0], alpha), t = rad(v[6]), beat = v[7], k = v[8];
  if (a <= 0.004f || v[2] <= 0) return;
  const pose_t  q = { frame(rad(v[3]), rad(v[4]), rad(v[5])), v[0], v[1], v[2] };
  const float   a1 = rad(B.glide[0] + beat * B.flap[0] * sinf(t)), a2 = rad(B.glide[1] + beat * B.flap[1] * sinf(t - 1.25f));
  const float   c1 = cosf(a1), s1 = sinf(a1), c2 = cosf(a1 + a2), s2 = sinf(a1 + a2);
  auto wing = [&](float side) {
    vec_t fore[6], rear[6];
    for (int i = 0; i < B.n; i++) {
      const float in = min(B.s[i], B.wrist) / 2, out = max(0.0f, B.s[i] - B.wrist) / 2, w = in * c1 + out * c2, h = in * s1 + out * s2 + 0.012f;
      fore[i] = at(q.f, B.fwd[i], side * w, h);
      rear[i] = at(q.f, B.aft[i], side * w, h);
    }
    for (int i = 0; i < B.n - 1; i++) {
      const vec_t p[4] = { fore[i], fore[i + 1], rear[i + 1], rear[i] };
      face(m, f, q, p, 4, B.part[i] * k, B.through, TONE_LIT, a);
    }
  };
  const float near = q.f.r.z < 0 ? 1 : -1;
  const bool  over = a1 < -0.05f;          /* the near wing stands before the body        */
  wing(-near);
  if (B.fan > 0) {
    const float b = B.fan, w = B.fan_wide;
    const vec_t p[7] = { at(q.f, -.10f, .03f, .004f), at(q.f, -b * .89f, w, .004f), at(q.f, -b * .975f, w * .53f, .004f), at(q.f, -b, 0, .004f),
                         at(q.f, -b * .975f, -w * .53f, .004f), at(q.f, -b * .89f, -w, .004f), at(q.f, -.10f, -.03f, .004f) };
    face(m, f, q, p, 7, B.fan_col * k, B.through, TONE_LIT, a);
  }
  if (!over) wing(near);
  const int n = outline(q.f, q.x, q.y, q.s, B.axis, B.m, m.px, m.py);
  polygon(m, f, m.px, m.py, n, lit(B.body * k, q.f.u, 0.6f), lit(B.under * k, { 0, 0, -1 }, 0.3f), a, a);
  if (over) wing(near);
}

/*  The parts of a solid; returns how far away its middle is. */
static __attribute__((noinline)) float solid_part(guest_run &m, const place_t &f, const pose_t &q, const item_t &o, float a)
{
  const col_t c = bytes(run(m, o.color[0])), c2 = bytes(run(m, o.color[1]));
  auto        deep = [&](vec_t v) { return v.y * q.f.se + v.z * q.f.ce; };
  float       z = 0;
  if (o.kind == I_GLOW) {
    float v[4], x, y;
    for (int i = 0; i < 4; i++) v[i] = run(m, o.v[i]);
    const vec_t p = at(q.f, v[0], v[1], v[2]);
    flat(q.f, p, &x, &y);
    disc(m, f, SH_GLOW, q.x + x * q.s, q.y + y * q.s, v[3], c, a);
    return deep(p);
  }
  if (o.kind == I_BODY) {
    float axis[9][2];
    for (int i = 0; i < o.n; i++) {
      for (int k = 0; k < 2; k++) axis[i][k] = run(m, o.pts[2 * i + k]);
      z += deep(at(q.f, axis[i][0], 0, 0)) / o.n;
    }
    const int n = outline(q.f, q.x, q.y, q.s, axis, o.n, m.px, m.py);
    polygon(m, f, m.px, m.py, n, tone(c, o.tone, q.f.u, 0.6f), tone(c2, o.tone, { 0, 0, -1 }, 0.3f), a, a);
    return z;
  }
  vec_t p[8];
  for (int i = 0; i < o.n; i++) {
    float v[3];
    for (int k = 0; k < 3; k++) v[k] = run(m, o.pts[3 * i + k]);
    p[i] = at(q.f, v[0], v[1], v[2]);
    z += deep(p[i]) / o.n;
  }
  if (o.kind == I_FACE) { face(m, f, q, p, o.n, c, o.through, o.tone, a); return z; }
  for (int i = 0; i < o.n; i++) { flat(q.f, p[i], &m.px[i], &m.py[i]); m.px[i] = q.x + m.px[i] * q.s; m.py[i] = q.y + m.py[i] * q.s; }
  const col_t l = tone(c, o.tone, { 0, 0, -1 });
  polyline(m, f, m.px, m.py, o.n, run(m, o.v[0]), l, l, a, a);
  return z;
}
/*  A "repeat": `body` for each of its turns that is to be drawn. */
template <class F> static inline __attribute__((always_inline)) void repeated(guest_run &m, const item_t &l, F body)
{
  for (int i = 0; i < l.n; i++) {
    if (++m.steps > MAX_STEPS) { m.cut = true; return; }
    m.v[l.slot] = i;
    assign(m, l.set);
    if (!l.cond.n || run(m, l.cond)) body();
  }
}

static void solid_parts(guest_run &m, const place_t &f, const pose_t &q, const item_t *l, float alpha, int from)
{
  for (; l; l = l->next) {
    if (++m.steps > MAX_STEPS) { m.cut = true; return; }
    if (l->kind == I_REPEAT) { repeated(m, *l, [&]() { solid_parts(m, f, q, l->draw, alpha, from); }); continue; }
    if (l->cond.n && !run(m, l->cond)) continue;
    const float a = dimmed(m, l->alpha[0], alpha);
    if (a <= 0.004f) continue;
    const int   n = m.out->shapes;
    const float z = solid_part(m, f, q, *l, a);
    for (int i = n; i < m.out->shapes; i++) if (i - from < MAX_SORTED) m.z[i - from] = z;
  }
}
static __attribute__((noinline)) void solid(guest_run &m, const place_t &f, const item_t &o, float alpha)
{
  float     v[6];
  const int from = m.out->shapes;
  for (int i = 0; i < 6; i++) v[i] = run(m, o.v[i]);
  if (v[2] <= 0) return;
  pose_t q = { {}, v[0], v[1], v[2] };
  if (o.tumble) {                          /* turned about three axes, seen from the front */
    const float ca = cosf(rad(v[3])), sa = sinf(rad(v[3])), cb = cosf(rad(v[4])), sb = sinf(rad(v[4])), cc = cosf(rad(v[5])), sc = sinf(rad(v[5]));
    auto turned = [&](vec_t p) {
      p = { p.x * cc - p.z * sc, p.y, p.x * sc + p.z * cc };
      p = { p.x, p.y * cb - p.z * sb, p.y * sb + p.z * cb };
      return vec_t{ p.x * ca - p.y * sa, p.x * sa + p.y * ca, p.z };
    };
    q.f = { turned({ 1, 0, 0 }), turned({ 0, 0, 1 }), turned(UP), { 0, 0, -1 }, 1, 0 };
  }
  else q.f = frame(rad(v[3]), rad(v[4]), rad(v[5]));
  solid_parts(m, f, q, o.draw, alpha, from);
  if (!o.sort) return;
  const int n = m.out->shapes - from;
  if (n > MAX_SORTED) { m.cut = true; return; }
  shape_t  *s = m.out->shape + from;
  for (int i = 1; i < n; i++)              /* the farthest first                          */
    for (int j = i; j > 0 && m.z[j] > m.z[j - 1]; j--) { m.steps++; std::swap(s[j], s[j - 1]); std::swap(m.z[j], m.z[j - 1]); }
}

/*  Smooth through the points: `round` pieces from each to the next. */
static int rounded(guest_run &m, int n, int round, bool shut)
{
  int  k = 0;
  auto i_ = [&](int i) { return shut ? (i + n) % n : i < 0 ? 0 : i >= n ? n - 1 : i; };
  auto bend = [](const float *p, int a, int b, int c, int e, float t) {
    return 0.5f * (2 * p[b] + (p[c] - p[a]) * t + (2 * p[a] - 5 * p[b] + 4 * p[c] - p[e]) * t * t + (3 * p[b] - p[a] - 3 * p[c] + p[e]) * t * t * t);
  };
  for (int i = 0; i < (shut ? n : n - 1); i++)
    for (int j = 0; j < round; j++, k++) {
      const float t = (float)j / round;
      m.qx[k] = bend(m.px, i_(i - 1), i, i_(i + 1), i_(i + 2), t);
      m.qy[k] = bend(m.py, i_(i - 1), i, i_(i + 1), i_(i + 2), t);
    }
  if (!shut) { m.qx[k] = m.px[n - 1]; m.qy[k++] = m.py[n - 1]; }
  return k;
}
static __attribute__((noinline)) void shape(guest_run &m, const place_t &f, const item_t &o, float alpha)
{
  const float a = dimmed(m, o.alpha[0], alpha), a2 = dimmed(m, o.alpha[1], alpha);
  if (a <= 0.004f && a2 <= 0.004f) return;
  const col_t c = tone(bytes(run(m, o.color[0])), o.tone), c2 = tone(bytes(run(m, o.color[1])), o.tone);
  float       v[5];
  if (o.kind == I_GLOW || o.kind == I_WASH) {
    for (int i = 0; i < 3; i++) v[i] = run(m, o.v[i]);
    disc(m, f, o.kind == I_GLOW ? SH_GLOW : SH_WASH, v[0], v[1], v[2], c, a);
    return;
  }
  if (o.kind == I_TRAIL) {
    for (int i = 0; i < 4; i++) v[i] = run(m, o.v[i]);
    trail(m, f, v, c, a);
    return;
  }
  int n = 0;
  if (o.kind == I_OVAL) {
    for (int i = 0; i < 5; i++) v[i] = o.v[i].n ? run(m, o.v[i]) : 0;
    const float big = max(fabsf(v[2]), fabsf(v[3])) * f.size * K, co = cosf(rad(v[4])), si = sinf(rad(v[4]));
    for (const int all = big < 3 ? 10 : big < 12 ? 14 : 24; n < all; n++) {
      const float e = TAU * n / all, p = v[2] * cosf(e), q = v[3] * sinf(e);
      m.px[n] = v[0] + p * co - q * si;
      m.py[n] = v[1] + p * si + q * co;
    }
    polygon(m, f, m.px, m.py, n, c, c2, a, a2);
    return;
  }
  for (const spot_t *s = o.path; s; s = s->next) {
    if (!s->n) { m.px[n] = run(m, s->x); m.py[n++] = run(m, s->y); continue; }
    const float from = run(m, s->from), to = run(m, s->to);
    for (int i = 0; i < s->n; i++) {
      m.v[s->slot] = from + (to - from) * i / (s->n - 1);
      m.px[n]   = run(m, s->x);
      m.py[n++] = run(m, s->y);
    }
  }
  const bool   shut = o.kind == I_FILL;
  const float *x = m.px, *y = m.py;
  if (o.round > 1) { n = rounded(m, n, o.round, shut); x = m.qx; y = m.qy; }
  if (shut) polygon(m, f, x, y, n, c, c2, a, a2);
  else      polyline(m, f, x, y, n, run(m, o.v[0]), c, c2, a, a2);
}

static void items(guest_run &m, const place_t &f, const item_t *l, float alpha);
static __attribute__((noinline)) void group(guest_run &m, const place_t &f, const item_t &o, float alpha)
{
  const float x = o.v[0].n ? run(m, o.v[0]) : 0, y = o.v[1].n ? run(m, o.v[1]) : 0;
  const float sx = o.v[2].n ? run(m, o.v[2]) : 1, sy = o.v[3].n ? run(m, o.v[3]) : 1, w = o.v[4].n ? rad(run(m, o.v[4])) : 0;
  const float c = cosf(w), s = sinf(w);
  /*  First turned, then scaled. */
  const place_t g = { sx * c, sy * s, -sx * s, sy * c, x, y, f.size * sqrtf(fabsf(sx * sy)), &f, o.v[5].n ? &o : NULL };
  items(m, g, o.draw, alpha);
}
static void items(guest_run &m, const place_t &f, const item_t *l, float alpha)
{
  for (; l; l = l->next) {
    if (++m.steps > MAX_STEPS) { m.cut = true; return; }
    if (l->kind == I_REPEAT) { repeated(m, *l, [&]() { items(m, f, l->draw, alpha); }); continue; }
    if (l->cond.n && !run(m, l->cond)) continue;
    if (l->kind == I_GROUP || l->kind == I_SOLID) {
      assign(m, l->set);
      const float a = dimmed(m, l->alpha[0], alpha);
      if (a <= 0.004f) continue;
      if (l->kind == I_GROUP) group(m, f, *l, a); else solid(m, f, *l, a);
    }
    else if (l->kind == I_USE) {
      const part_t &p = *l->part;
      float         v[12];
      for (int i = 0; i < p.args; i++) v[i] = run(m, l->pts[i]);
      for (int i = 0; i < p.args; i++) m.v[p.slot + i] = v[i];
      assign(m, p.set);
      items(m, f, p.draw, alpha);
    }
    else if (l->kind == I_BIRD) bird(m, f, *l, alpha);
    else shape(m, f, *l, alpha);
  }
}

guest_run_t *guest_start(const guest_file_t *f, const guest_env_t &env)
{
  guest_run *m = (guest_run *)psram0(sizeof(guest_run));
  if (!m) return NULL;
  m->f    = f;
  m->env  = env;
  m->seed = (int32_t)(env.random() * 4096);
  const float known[KNOWNS] = { 0, PW, PH, env.wind, env.side, env.temp, env.night, (float)env.month, (float)env.moon, env.moon ? env.moon_x : 0, env.moon ? env.moon_y : 0 };
  memcpy(m->v, known, sizeof(known));
  float best = -INFINITY;
  for (int i = 0; i < f->tries; i++) {
    m->steps = 0;
    assign(*m, f->start);
    if (f->tries == 1) break;
    const float q = run(*m, f->best);
    if (q > best) { best = q; memcpy(m->best, m->v, sizeof(m->v)); }
  }
  if (f->tries > 1) memcpy(m->v, m->best, sizeof(m->v));
  return m;
}
void guest_run_free(guest_run_t *r) { heap_caps_free(r); }

static void set_time(guest_run_t &m, float t)
{
  m.v[0]  = t;
  m.steps = m.sp = 0;
  m.cut   = false;
  assign(m, m.f->each);
}
bool guest_ends(guest_run_t *r, float t)
{
  set_time(*r, t);
  return run(*r, r->f->end) != 0 || t > MAX_SECONDS;
}
void guest_picture(guest_run_t *r, float t, shapes_t *out)
{
  static const place_t PAGE = { 1, 0, 0, 1, 0, 0, 1, NULL, NULL };
  r->out = out;
  set_time(*r, t);
  items(*r, PAGE, r->f->draw, 1);
}

/*----- the trial --------------------------------------------------------------------------------------*/

static uint32_t trial_seed;
static float trial_rnd(void) { trial_seed = (uint32_t)((uint64_t)trial_seed * 16807 % 2147483647); return trial_seed / 2147483647.0f; }

bool guest_trial(const guest_file_t *f, char *why, size_t cap, guest_needs_t *needs)
{
  const guest_when_t &w = f->head.when;
  guest_needs_t       o = {};
  bool                ok = true, seen = false;
  shapes_t            l = { (shape_t *)psram0(800 * sizeof(shape_t)), (pt_t *)psram0(2000 * sizeof(pt_t)), 800, 2000, 0, 0, false };
  auto no = [&](const char *fmt, float t, int a, int b) { snprintf(why, cap, fmt, t, a, b); return false; };
  if (!l.shape || !l.point) ok = no(L("kein Speicher frei", "no memory left"), 0, 0, 0);
  for (int n = 0; n < 4 && ok; n++) {
    trial_seed = 1 + n * 7919;
    for (int i = 0; i < 9; i++) trial_rnd();
    guest_env_t e = {};
    e.wind   = n & 1 ? min(w.wind[1], 12.0f) : max(w.wind[0], 0.0f);
    e.side   = n & 2 ? 0.9f : -0.9f;
    e.temp   = isfinite(w.temp[0]) ? w.temp[0] : 20;
    e.night  = w.light ? w.light < 0 : n >> 1;
    e.month  = w.months[0] ? w.months[0] : 7;
    e.moon   = n & 1;
    e.moon_x = 300;
    e.moon_y = 70;
    e.random = trial_rnd;
    guest_run_t *r = guest_start(f, e);
    if (!r) { ok = no(L("kein Speicher frei", "no memory left"), 0, 0, 0); break; }
    int T = 0;
    while (T <= MAX_SECONDS && !guest_ends(r, T) && !r->cut) if (++T % 32 == 0) delay(1);
    if (r->cut) ok = no(L("rechnet nach %.0f s zu viel für ein Bild (mehr als %d Schritte)", "calculates too much for a picture after %.0f s (more than %d steps)"), T, MAX_STEPS, 0);
    else if (T > MAX_SECONDS) ok = no(L("end: wird in %.0f s nicht erreicht", "end: is not reached within %.0f s"), MAX_SECONDS, 0, 0);
    o.lasts = max(o.lasts, T);
    for (int i = 0; i < 40 && ok; i++) {
      const float t = T * (i + 0.5f) / 40;
      l.shapes = l.points = 0;
      l.cut = false;
      guest_picture(r, t, &l);
      seen    |= l.shapes > 0;
      o.shapes = max(o.shapes, l.shapes);
      o.points = max(o.points, l.points);
      o.steps  = max(o.steps, r->steps);
      if (r->steps > MAX_STEPS) ok = no(L("rechnet nach %.0f s zu viel für ein Bild (mehr als %d Schritte)", "calculates too much for a picture after %.0f s (more than %d steps)"), t, MAX_STEPS, 0);
      else if (r->cut || l.cut) ok = no(L("braucht nach %.0f s zu viele Formen (erlaubt: %d Formen mit %d Punkten)", "needs too many shapes after %.0f s (allowed: %d shapes with %d points)"), t, l.max_shapes, l.max_points);
      if (i % 8 == 7) delay(1);
    }
    guest_run_free(r);
  }
  if (ok && !seen) ok = no(L("draw: es ist nie etwas zu sehen", "draw: there is never anything to be seen"), 0, 0, 0);
  heap_caps_free(l.shape);
  heap_caps_free(l.point);
  if (needs) *needs = o;
  return ok;
}
#endif /* PANEL_SKY */

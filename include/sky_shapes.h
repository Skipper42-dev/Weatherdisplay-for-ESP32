/*======================================================================================
 *  sky_shapes - what the guests of the firmware (sky_guests.cpp) and those from files
 *  (guest_file.cpp) draw with: the list of shapes of a picture, the light in the sky, and
 *  the small 3D models of what flies. Nobody else needs it.
 *
 *  The world of the models: x to the right, y up, z away from the viewer, who looks up at
 *  an angle. Lengths are pixels of the 800 x 480 page.
 *====================================================================================*/
#ifndef SKY_SHAPES_H
#define SKY_SHAPES_H

#include "sky_guests.h"

#if PANEL_SKY
#include <Arduino.h>
#include <math.h>
#include "weather_parts.h"

static const float K = SCREEN_H / 480.0f, PW = ARC_W / K, PH = ARC_HZ / K;
static const float TAU = 6.2831853f;

/*  Also for what is not a number: that becomes `a`. */
static inline float clampf(float v, float a, float b) { return !(v > a) ? a : v > b ? b : v; }
static inline float smooth(float a, float b, float v) { v = clampf((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }
static inline float mixf(float a, float b, float t)   { return a + (b - a) * t; }
static inline float rad(float deg)                    { return deg * (TAU / 360); }

/*----- the list of shapes ----------------------------------------------------------------*/

/*  Fewer sparks, and a trail in fewer pieces, where each tile counts. */
#define SHAPES_MAX    (SKY_LEAN ? 800 : 1300)
#define POINTS_MAX    (SKY_LEAN ? 2000 : 3000)
#define PATH_MAX_PTS  48                   /* corners of a shape                          */
#define TRAIL_PARTS   10

typedef struct { int16_t x, y; } pt_t;     /* 1/16 pixel                                  */

typedef struct shapes_t {
  shape_t *shape;
  pt_t    *point;
  int      max_shapes, max_points, shapes, points;
  bool     cut;                            /* there was no room for all                   */
} shapes_t;

/*  Room for a shape with n points; NULL with the list full. */
shape_t *shape_new(shapes_t &l, uint8_t kind, uint8_t flags, int n);
/*  It is in the list if its first n points can be seen at all. `more`: pixels around them. */
void     shape_done(shapes_t &l, shape_t *s, int n, float more);

static inline int16_t fine(float px)  { return (int16_t)lroundf(clampf(px, -1900, 1900) * 16); }
static inline uint8_t part8(float a)  { return (uint8_t)(255 * clampf(a, 0, 1) + 0.5f); }

/*----- the light ---------------------------------------------------------------------------*/

typedef struct { float x, y, z; } vec_t;
typedef struct { float r, g, b; } col_t;

static inline vec_t operator+(vec_t a, vec_t b)  { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static inline vec_t operator-(vec_t a, vec_t b)  { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static inline vec_t operator*(vec_t a, float s)  { return { a.x * s, a.y * s, a.z * s }; }
static inline float dot(vec_t a, vec_t b)        { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline vec_t cross(vec_t a, vec_t b)      { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static inline vec_t unit(vec_t a)                { return a * (1 / max(sqrtf(dot(a, a)), 1e-6f)); }
static inline col_t operator*(col_t c, float s)  { return { c.r * s, c.g * s, c.b * s }; }
static inline col_t operator*(col_t a, col_t b)  { return { a.r * b.r, a.g * b.g, a.b * b.b }; }
static inline col_t operator+(col_t a, col_t b)  { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
static inline col_t mix(col_t a, col_t b, float t) { return a * (1 - t) + b * t; }

static const vec_t UP = { 0, 1, 0 };
static const col_t WHITE = { 255, 255, 255 };

static inline void set_col(uint8_t *o, col_t c)
{
  o[0] = (uint8_t)clampf(c.r + 0.5f, 0, 255);
  o[1] = (uint8_t)clampf(c.g + 0.5f, 0, 255);
  o[2] = (uint8_t)clampf(c.b + 0.5f, 0, 255);
}

/*  From all sides, from the sun, and where the sun stands: set by guests_sky(). */
typedef struct { col_t all, sun; vec_t dir; } sky_light_t;
extern sky_light_t light;

/*  A surface that faces `n`; `through`: how much comes through it from behind; `high`: so far up that the
 *  sun still shines there in the evening. */
col_t lit(col_t c, vec_t n, float through = 0.35f, bool high = false);
static inline col_t dull(col_t c) { return c * light.all; }          /* where no sun comes    */

/*----- models ------------------------------------------------------------------------------*/

/*  Where something points: forward, to its right, up, and how the viewer looks at it. */
typedef struct { vec_t h, r, u, eye; float ce, se; } frame_t;
/*  Heading psi (0 to the right, 90 degrees away), bank to its right, seen from below at the angle e. */
frame_t frame(float psi, float bank, float e);
static inline vec_t at(const frame_t &f, float x, float y, float z) { return f.h * x + f.r * y + f.u * z; }
static inline void  flat(const frame_t &f, vec_t v, float *x, float *y) { *x = v.x; *y = -(v.y * f.ce - v.z * f.se); }

/*  Which way the side of a surface looks that is seen. */
vec_t facing(const frame_t &f, const vec_t *p, int n);
/*  The outline of a body turned about its axis, `s` large, at x, y: how thick it is at n places along
 *  it. Gives 2 n points. */
int   outline(const frame_t &f, float x, float y, float s, const float (*axis)[2], int n, float *px, float *py);

#endif /* PANEL_SKY */
#endif /* SKY_SHAPES_H */

/*  Part of sky_guests.cpp: the planets, and the guests that come at night. */

/*----- the planets ---------------------------------------------------------------------------------*/

static void     make_list(void);
static planet_t planet[PLANETS];
static int      planet_n = 0;
guest_mask_t    guest_mask[PLANETS] = {};

/*  Where the star map has it, on the page that looks south: the east on the left, the west on the right. */
static void sky_place(float alt, float az, float *x, float *y)
{
  *x = 265 + 2.93f * (az - 180);
  *y = PH - 3.45f * alt;
}

void planets_update(uint32_t now)
{
  const int was = planet_n;
  planet_n = 0;
  if (!now || !sky.clear || !sky.dry || sky.night < 0.6f || !begin()) { if (was) make_list(); return; }
  for (int b = BODY_MERCURY; b <= BODY_SATURN; b++) {
    astro_pos_t p;
    astro_body((astro_body_t)b, now, latitude, longitude, &p);
    float x, y;
    if (p.alt < 5 || p.az < 90 || p.az > 270) continue;
    sky_place((float)p.alt, (float)p.az, &x, &y);
    x = clampf(x, 14, PW - 40);
    y = clampf(y, 12, PH - 12);
    /*  Not behind the moon, nor behind the clock or the line of the arc: as near as it can be seen. */
    if (sky.moon) {
      const float dx = x - sky.moon_x, dy = y - sky.moon_y, d = sqrtf(dx * dx + dy * dy);
      if (d < 54) { x = sky.moon_x + (d < 1 ? -54 : dx * 54 / d); y = max(12.0f, sky.moon_y + (d < 1 ? 0 : dy * 54 / d)); }
    }
    static const int8_t OFF[] = { 0, 8, -8, 16, -16, 26, -26, 38, -38, 52, -52, 68, -68 };
    for (const int8_t o : OFF)
      if (y + o > 10 && y + o < PH - 8 && sky.open(x, y + o, false) > 0.6f && sky.open(x, y + o - 4, false) > 0.5f && sky.open(x, y + o + 4, false) > 0.5f) { y += o; break; }
    planet[planet_n++] = { x, y, clampf(1.35f - 0.22f * (isnan(p.mag) ? 1 : (float)p.mag), 0.85f, 2.1f), (uint8_t)b };
  }
  make_list();
}
int planets_list(const planet_t **p) { *p = planet; return planet_n; }

static void draw_planets(void)
{
  static const col_t COL[] = { { 235, 225, 210 }, { 255, 255, 250 }, { 255, 176, 120 }, { 255, 240, 214 }, { 250, 226, 170 } };
  how = SHF_FAR;
  for (int i = 0; i < planet_n; i++) lamp(planet[i].x, planet[i].y, COL[planet[i].body - BODY_MERCURY], planet[i].r, clampf(sky.night * 2 - 1, 0, 1));
}

/*  Their names, for some seconds. */
struct Names : Guest {
  float t = 0;
  void step(float dt, float) override { t += dt; done = t > 16 || !planet_n; }
  void draw(void) override
  {
    float at[PLANETS][2];                  /* where one stands already                      */
    int   n = 0;
    for (int i = 0; i < planet_n; i++) {
      const guest_mask_t &m = guest_mask[i];
      const planet_t     &p = planet[i];
      const float w = m.w / K, h = m.h / K;
      if (!m.px) continue;
      float room = 0;                      /* on the side where more of it is to be seen   */
      for (int k = 1; k < 8; k++) room += sky.open(p.x + 8 + w * k / 8, p.y, false) - sky.open(p.x - 8 - w * k / 8, p.y, false);
      const bool left = room < 0 || p.x + 8 + w > PW - 26;
      if (shape_t *s = shape_new(SH_MASK, 2)) {
        const float x = left ? p.x - 8 - w : p.x + 8;
        float       y = p.y - h / 2;
        for (int j = 0; j < n; j++)        /* two planets side by side: the second name below */
          if (fabsf(at[j][0] - x) < 70 && fabsf(at[j][1] - y) < h) { y = at[j][1] + h; j = -1; }
        at[n][0]   = x;
        at[n++][1] = y;
        list.point[s->at]     = at_page(x, y);
        list.point[s->at + 1] = at_page(x + w, y + h);
        s->a  = part8(0.92f * smooth(0, 1.5f, t) * (1 - smooth(13.5f, 16, t)));
        s->a2 = (uint8_t)i;
        set_col(s->c, { 174, 196, 226 });
        shape_done(s, 2, 0);
      }
    }
  }
};

/*  The space station on its way across the south, as the star map has it: in real time, some minutes,
 *  until the earth's shadow takes it. */
static sat_pass_t pass;                    /* the next one that is to be seen here, 0: none */
static vec_t to_sky(float el, float az) { return { cosf(rad(el)) * sinf(rad(az)), sinf(rad(el)), cosf(rad(el)) * cosf(rad(az)) }; }

struct Iss : Guest {
  float now;                               /* seconds of the pass so far                   */
  float whole = (float)(pass.to - pass.from), mid = (float)(pass.best - pass.from), x = 0, y = 0, b = 0;
  vec_t a0 = to_sky(pass.el_from, pass.az_from), a1 = to_sky(pass.el_best, pass.az_best), a2 = to_sky(pass.el_to, pass.az_to);
  Iss()
  {
    const uint32_t n = (uint32_t)time(NULL);
    flags = SHF_FAR;
    now   = n > pass.from ? (float)(n - pass.from) : 0;
    if (whole < 1 || !pass.from) { whole = 40; mid = 20; now = 0; a0 = to_sky(12, 250); a1 = to_sky(48, 180); a2 = to_sky(20, 110); }        /* to show it */
  }
  void step(float, float real) override
  {
    now += real;
    const bool  late = now > mid;
    const float q = late ? (now - mid) / max(whole - mid, 1.0f) : now / max(mid, 1.0f);
    const vec_t p = late ? a1 : a0, r = late ? a2 : a1, v = unit(p * (1 - q) + r * q);
    float       az = atan2f(v.x, v.z) * 360 / TAU;
    if (az < 0) az += 360;
    sky_place(asinf(clampf(v.y, -1, 1)) * 360 / TAU, az, &x, &y);
    y    = max(y, 10.0f);
    b    = (0.55f + 0.45f * sinf(clampf(now / whole, 0, 1) * TAU / 2)) * smooth(0, 3, now) * (1 - smooth(whole - 4, whole, now));
    done = now >= whole || x < -10;
  }
  void draw(void) override
  {
    if (b > 0.01f) lamp(x, y, now > whole - 4 ? col_t{ 255, 214, 170 } : col_t{ 255, 250, 238 }, 2 * (0.75f + 0.4f * b), min(1.0f, b * 1.1f));
  }
};

/*  Northern lights: two curtains of rays, sharp below, fading upwards. What each column of the picture
 *  shows is worked out here, aurora_row() does the rest. The page looks south, where there are none. */
#define AURORA_FADE 7.0f
#define CURTAIN_V   (CURTAIN / 1.75f)      /* a ray from -0.05 to 1.7 of its height       */

static void make_curtain(void)
{
  for (int i = 0; i < CURTAIN; i++) {
    const float v = i / CURTAIN_V - 0.05f, m = 255 * smooth(-0.05f, 0.05f, v) * expf(-max(v, 0.0f) * 2.3f), q = smooth(0.35f, 1.1f, v);
    curtain[i][0] = (uint8_t)(m * mixf(0.20f, 0.62f, q));
    curtain[i][1] = (uint8_t)(m * mixf(1, 0.30f, q));
    curtain[i][2] = (uint8_t)(m * mixf(0.46f, 0.72f, q));
  }
}

struct Aurora : Guest {
  float t = rnd() * 200, age = 0, top[AURORA_PARTS], foot[AURORA_PARTS];
  int   part = 0;
  Aurora()
  {
    memset(ray, 0, 2 * ARC_W * sizeof(ray_t));
    for (int p = 0; p < AURORA_PARTS; p++) { top[p] = PH * K; foot[p] = 0; }
  }
  void step(float dt, float) override { t += dt; age += dt; done = age > 46; }
  void draw(void) override
  {
    const float a = smooth(0, AURORA_FADE, age) * (1 - smooth(46 - AURORA_FADE, 46, age));
    const int   wide = (ARC_W / AURORA_PARTS + 7) & ~7;
    float       y0 = PH * K, y1 = 0;
    part = (part + 1) % AURORA_PARTS;
    for (int k = 0; k < 2; k++)
      for (int i = part * wide; i < min((part + 1) * wide, ARC_W); i += 2) {
        const float u = i / K, w = u / (k ? 58 : 83) + t * (k ? 0.13f : -0.10f) + k, b = (k ? 118 : 168) + (k ? 15 : 24) * sinf(w) + 18 * (noise(u / 46 + t * 0.10f + k * 50) - 0.5f);
        const float strand = 0.30f + 0.70f * noise(u / 4.6f + t * 0.55f + k * 90) * (0.45f + 0.55f * noise(u / 13 - t * 0.32f + k * 31));
        const float patch = smooth(0.22f, 0.72f, noise(u / 105 - t * 0.055f + k * 17)), h = (k ? 66 : 96) * (0.65f + 0.7f * noise(u / 21 + t * 0.2f + k * 77));
        ray_t &r = ray[k * ARC_W + i];
        const float per = 1 / (h * K), glow = a * (k ? 70 : 112) * strand * (0.25f + 0.75f * patch) * (1 + 0.5f * (1 - fabsf(cosf(w))));
        r = { (int32_t)((b * K * per + 0.05f) * CURTAIN_V * 65536), (int32_t)(per * CURTAIN_V * 65536), (int32_t)glow };
        y0 = min(y0, (b - 1.7f * h) * K);
        y1 = max(y1, (b + 0.05f * h) * K);
      }
    for (int p = 0; p < AURORA_PARTS; p++) {
      const float was0 = top[p], was1 = foot[p];
      if (p == part) { top[p] = max(y0, 0.0f); foot[p] = y1; }
      shape_t *s = top[p] < foot[p] ? shape_new(SH_AURORA, 2) : NULL;
      if (!s) continue;
      list.point[s->at]     = { fine(p * wide), fine(min(top[p], was0)) };
      list.point[s->at + 1] = { fine(min((p + 1) * wide, ARC_W) - 1), fine(max(foot[p], was1)) };
      s->flags = SHF_FAR | SHF_ADD | (AURORA_PARTS > 1 ? SHF_PART : 0) | (p == part ? 0 : SHF_STILL);
      shape_done(s, 2, 0);
    }
  }
};

/*  Fireworks: a rocket climbs, bursts, and its sparks slow down and fall. */
struct Fireworks : Guest {
  enum { BALL, WILLOW, RING, CRACKLE };
  static const int ROCKETS = 9, SPARKS = 110;
  struct rocket_t { float x, dx, top, t, up, life, R; col_t c, c2; uint8_t kind, n; int8_t dir[SPARKS][2]; uint8_t own[SPARKS]; } r[ROCKETS];
  float t = 0, T = 40, next = 0.1f;
  Fireworks() { for (rocket_t &o : r) o.t = -1; }
  void launch(void)
  {
    static const col_t HUE[7] = { { 255, 70, 60 }, { 90, 255, 120 }, { 90, 150, 255 }, { 255, 206, 80 }, { 255, 110, 220 }, { 120, 240, 255 }, { 255, 255, 240 } };
    static const uint8_t KIND[6] = { BALL, BALL, BALL, WILLOW, RING, CRACKLE };
    rocket_t *o = NULL;
    for (rocket_t &q : r) if (q.t < 0) o = &q;
    if (!o) return;
    const int   kind = KIND[pick(6)], n = kind == WILLOW ? 60 : kind == RING ? 38 : (int)between(80, SPARKS);
    const float tilt = between(-0.6f, 0.6f);
    *o = {};
    o->x = between(46, 474);   o->dx = between(-14, 14);  o->top = between(30, 112);  o->up = between(0.95f, 1.35f);
    o->c = HUE[pick(7)];       o->c2 = rnd() < 0.4f ? HUE[pick(7)] : o->c;
    o->kind = (uint8_t)kind;   o->n  = (uint8_t)(SKY_LEAN ? n * 2 / 3 : n);
    o->R    = kind == WILLOW ? between(44, 58) : between(34, 62);
    o->life = kind == WILLOW ? 3.1f : kind == CRACKLE ? 2.3f : 1.9f;
    for (int i = 0; i < o->n; i++) {
      const float a = kind == RING ? TAU * i / o->n : rnd() * TAU, u = between(-1, 1), q = sqrtf(1 - u * u) * between(0.86f, 1.04f);
      const float x = kind == RING ? cosf(a) : cosf(a) * q, y = kind == RING ? sinf(a) * 0.42f * cosf(tilt) + cosf(a) * sinf(tilt) * 0.5f : u * between(0.9f, 1.04f);
      o->dir[i][0] = (int8_t)(x * 120);
      o->dir[i][1] = (int8_t)(y * 120);
      o->own[i]    = (uint8_t)(rnd() * 255);
    }
  }
  void step(float dt, float) override
  {
    bool any = false;
    t    += dt;
    next -= dt;
    if (next < 0 && t < T - 4) {
      const bool end = t > T - 10;
      launch();
      if (rnd() < (end ? 0.6f : 0.25f)) launch();
      next = end ? between(0.25f, 0.6f) : between(0.55f, 1.5f);
    }
    for (rocket_t &o : r) {
      if (o.t < 0) continue;
      o.t += dt;
      if (o.t >= o.up + o.life) o.t = -1; else any = true;
    }
    done = t > T - 4 && !any;
  }
  void draw(void) override
  {
    how = SHF_ADD;
    for (const rocket_t &o : r) {
      if (o.t < 0) continue;
      const float bx = o.x + o.dx;
      if (o.t < o.up) {
        auto way = [&](float s, float *x, float *y) { const float q = 1 - clampf(s / o.up, 0, 1), k = 1 - q * q; *x = o.x + o.dx * k; *y = PH - (PH - o.top) * k; };
        float x0, y0, x1, y1;
        way(o.t, &x0, &y0);
        for (int i = 1; i <= 4; i++) { way(o.t - i * 0.04f, &x1, &y1); line(x1, y1, x0, y0, { 255, 206, 130 }, 1.1f, 0.8f * (1 - i / 4.0f), 0.8f * (1 - (i - 1) / 4.0f)); x0 = x1; y0 = y1; }
        continue;
      }
      const float s = o.t - o.up, q = s / o.life;
      const bool  willow = o.kind == WILLOW;
      const float drag = willow ? 1.9f : 2.7f, fall = willow ? 11 : 6.5f, before = max(0.0f, s - (willow ? 0.42f : 0.22f)), flash = 1 - smooth(0, 0.22f, s);
      const float d1 = (1 - expf(-s * drag)) * o.R / 120, d0 = (1 - expf(-before * drag)) * o.R / 120, fade = 1 - smooth(0.62f, 1, q), hot = max(0.0f, 0.55f - s * 1.1f);
      const float glow = SKY_LEAN ? 0.6f : 1.1f;                          /* its light in the sky */
      if (s < glow) wash(bx, o.top, o.c, o.R * (SKY_LEAN ? 1.1f : 1.8f), 0.26f * (1 - s / glow));
      if (flash > 0) lamp(bx, o.top, { 255, 250, 235 }, 4.2f * flash, flash);
      const col_t c0 = mix(willow ? col_t{ 255, 204, 110 } : o.c, WHITE, hot), c1 = mix(willow ? col_t{ 255, 204, 110 } : o.c2, WHITE, hot);
      for (int i = 0; i < o.n; i++) {
        const float own  = o.own[i] / 255.0f, lit = o.kind == CRACKLE && q > 0.35f ? (noise(s * 23 + own * 90) > 0.55f ? 1.25f : 0.12f) : 1;
        const float b    = fade * lit * (0.75f + 0.25f * own);
        if (b < 0.03f) continue;
        line(bx + o.dir[i][0] * d0, o.top + o.dir[i][1] * d0 + fall * before * before, bx + o.dir[i][0] * d1, o.top + o.dir[i][1] * d1 + fall * s * s, own > 0.5f ? c0 : c1,
             mix(own > 0.5f ? c0 : c1, WHITE, 0.45f), willow ? 1.3f : 1.6f, 0, min(1.0f, b));
      }
    }
  }
};

/*======================================================================================
 *  astro — see include/astro.h
 *====================================================================================*/
#include "astro.h"
#include "settings.h"
#include <math.h>

static const double RAD = M_PI / 180.0;
static const double DEG = 180.0 / M_PI;

static double rev(double x) { x = fmod(x, 360.0); return x < 0 ? x + 360.0 : x; }
static double sind(double x) { return sin(x * RAD); }
static double cosd(double x) { return cos(x * RAD); }
static double atan2d(double y, double x) { return atan2(y, x) * DEG; }

/*  Schlyter's day number: days since 2000 Jan 0.0 UT. */
static double dayno(uint32_t t) { return (double)t / 86400.0 - 10956.0; }

/*  Solve Kepler's equation and return the position in the orbital plane. */
static void kepler(double M, double e, double a, double *xv, double *yv)
{
  double E = M + e * DEG * sind(M) * (1.0 + e * cosd(M));
  for (int i = 0; i < 8; i++) {
    double dE = (E - e * DEG * sind(E) - M) / (1.0 - e * cosd(E));
    E -= dE;
    if (fabs(dE) < 1e-6) break;
  }
  *xv = a * (cosd(E) - e);
  *yv = a * sqrt(1.0 - e * e) * sind(E);
}

typedef struct { double N, i, w, a, e, M; } elems_t;

static void elements(astro_body_t b, double d, elems_t *o)
{
  switch (b) {
    case BODY_MOON:
      *o = { 125.1228 - 0.0529538083 * d, 5.1454, 318.0634 + 0.1643573223 * d,
             60.2666, 0.054900, 115.3654 + 13.0649929509 * d }; break;
    case BODY_MERCURY:
      *o = { 48.3313 + 3.24587E-5 * d, 7.0047 + 5.00E-8 * d, 29.1241 + 1.01444E-5 * d,
             0.387098, 0.205635 + 5.59E-10 * d, 168.6562 + 4.0923344368 * d }; break;
    case BODY_VENUS:
      *o = { 76.6799 + 2.46590E-5 * d, 3.3946 + 2.75E-8 * d, 54.8910 + 1.38374E-5 * d,
             0.723330, 0.006773 - 1.302E-9 * d, 48.0052 + 1.6021302244 * d }; break;
    case BODY_MARS:
      *o = { 49.5574 + 2.11081E-5 * d, 1.8497 - 1.78E-8 * d, 286.5016 + 2.92961E-5 * d,
             1.523688, 0.093405 + 2.516E-9 * d, 18.6021 + 0.5240207766 * d }; break;
    case BODY_JUPITER:
      *o = { 100.4542 + 2.76854E-5 * d, 1.3030 - 1.557E-7 * d, 273.8777 + 1.64505E-5 * d,
             5.20256, 0.048498 + 4.469E-9 * d, 19.8950 + 0.0830853001 * d }; break;
    case BODY_SATURN:
      *o = { 113.6634 + 2.38980E-5 * d, 2.4886 - 1.081E-7 * d, 339.3939 + 2.97661E-5 * d,
             9.55475, 0.055546 - 9.499E-9 * d, 316.9670 + 0.0334442282 * d }; break;
    case BODY_URANUS:
      *o = { 74.0005 + 1.3978E-5 * d, 0.7733 + 1.9E-8 * d, 96.6612 + 3.0565E-5 * d,
             19.18171 - 1.55E-8 * d, 0.047318 + 7.45E-9 * d, 142.5905 + 0.011725806 * d }; break;
    case BODY_NEPTUNE:
      *o = { 131.7806 + 3.0173E-5 * d, 1.7700 - 2.55E-7 * d, 272.8461 - 6.027E-6 * d,
             30.05826 + 3.313E-8 * d, 0.008606 + 2.15E-9 * d, 260.2471 + 0.005995147 * d }; break;
    default:   /* the sun */
      *o = { 0.0, 0.0, 282.9404 + 4.70935E-5 * d, 1.0, 0.016709 - 1.151E-9 * d,
             356.0470 + 0.9856002585 * d }; break;
  }
  o->M = rev(o->M);
}

/*  Heliocentric ecliptic rectangular coordinates of a planet (geocentric for the
 *  moon, in earth radii), plus its ecliptic longitude and latitude. */
static void ecliptic(astro_body_t b, double d, double *x, double *y, double *z,
                     double *lon, double *lat, double *r)
{
  elems_t o;
  elements(b, d, &o);
  double xv, yv;
  kepler(o.M, o.e, o.a, &xv, &yv);
  double v = atan2d(yv, xv);
  *r = sqrt(xv * xv + yv * yv);
  *x = *r * (cosd(o.N) * cosd(v + o.w) - sind(o.N) * sind(v + o.w) * cosd(o.i));
  *y = *r * (sind(o.N) * cosd(v + o.w) + cosd(o.N) * sind(v + o.w) * cosd(o.i));
  *z = *r * (sind(v + o.w) * sind(o.i));
  *lon = rev(atan2d(*y, *x));
  *lat = atan2d(*z, sqrt(*x * *x + *y * *y));

  /*  The perturbations that matter at this precision. */
  if (b == BODY_MOON || b == BODY_JUPITER || b == BODY_SATURN || b == BODY_URANUS) {
    elems_t s, j, sa;
    elements(BODY_SUN, d, &s);
    elements(BODY_JUPITER, d, &j);
    elements(BODY_SATURN, d, &sa);
    const double Mj = j.M, Ms = sa.M, Mu = rev(142.5905 + 0.011725806 * d);
    if (b == BODY_MOON) {
      const double Ls = rev(s.M + s.w), Lm = rev(o.M + o.w + o.N);
      const double D = rev(Lm - Ls), F = rev(Lm - o.N), Mm = o.M, Msun = s.M;
      *lon += -1.274 * sind(Mm - 2 * D) + 0.658 * sind(2 * D) - 0.186 * sind(Msun)
              - 0.059 * sind(2 * Mm - 2 * D) - 0.057 * sind(Mm - 2 * D + Msun)
              + 0.053 * sind(Mm + 2 * D) + 0.046 * sind(2 * D - Msun)
              + 0.041 * sind(Mm - Msun) - 0.035 * sind(D) - 0.031 * sind(Mm + Msun)
              - 0.015 * sind(2 * F - 2 * D) + 0.011 * sind(Mm - 4 * D);
      *lat += -0.173 * sind(F - 2 * D) - 0.055 * sind(Mm - F - 2 * D)
              - 0.046 * sind(Mm + F - 2 * D) + 0.033 * sind(F + 2 * D)
              + 0.017 * sind(2 * Mm + F);
      *r += -0.58 * cosd(Mm - 2 * D) - 0.46 * cosd(2 * D);
    }
    else if (b == BODY_JUPITER) {
      *lon += -0.332 * sind(2 * Mj - 5 * Ms - 67.6) - 0.056 * sind(2 * Mj - 2 * Ms + 21)
              + 0.042 * sind(3 * Mj - 5 * Ms + 21) - 0.036 * sind(Mj - 2 * Ms)
              + 0.022 * cosd(Mj - Ms) + 0.023 * sind(2 * Mj - 3 * Ms + 52)
              - 0.016 * sind(Mj - 5 * Ms - 69);
    }
    else if (b == BODY_SATURN) {
      *lon += 0.812 * sind(2 * Mj - 5 * Ms - 67.6) - 0.229 * cosd(2 * Mj - 4 * Ms - 2)
              + 0.119 * sind(Mj - 2 * Ms - 3) + 0.046 * sind(2 * Mj - 6 * Ms - 69)
              + 0.014 * sind(Mj - 3 * Ms + 32);
      *lat += -0.020 * cosd(2 * Mj - 4 * Ms - 2) + 0.018 * sind(2 * Mj - 6 * Ms - 49);
    }
    else {
      *lon += 0.040 * sind(Ms - 2 * Mu + 6) + 0.035 * sind(Ms - 3 * Mu + 33)
              - 0.015 * sind(Mj - Mu + 20);
    }
    *x = *r * cosd(*lon) * cosd(*lat);
    *y = *r * sind(*lon) * cosd(*lat);
    *z = *r * sind(*lat);
  }
}

double astro_lst(uint32_t t, double lon)
{
  const double d = dayno(t);
  elems_t s;
  elements(BODY_SUN, d, &s);
  const double L  = rev(s.M + s.w);
  const double ut = fmod((double)t / 3600.0, 24.0);
  return rev(L + 180.0 + ut * 15.0 + lon);
}

void astro_eq2hor(float ra, float dec, float lst, float sinlat, float coslat, float *alt, float *az)
{
  const float r  = (float)RAD;
  const float H  = (lst - ra) * r;
  const float sd = sinf(dec * r), cd = cosf(dec * r);
  const float ch = cosf(H), sh = sinf(H);
  const float sa = sinlat * sd + coslat * cd * ch;
  *alt = asinf(sa) / r;
  /*  az from north through east */
  float a = atan2f(-cd * sh, sd * coslat - cd * sinlat * ch) / r;
  *az = a < 0 ? a + 360.0f : a;
}

void astro_precess(double ra2000, double dec2000, uint32_t t, double *ra, double *dec)
{
  const double yrs = (double)t / 31557600.0 - 30.0;          /* years since J2000 */
  const double m = 46.1 / 3600.0, n = 20.04 / 3600.0;        /* degrees per year  */
  double dd = dec2000;
  if (dd > 89.0) dd = 89.0;
  if (dd < -89.0) dd = -89.0;
  *ra  = rev(ra2000 + (m + n * sind(ra2000) * tan(dd * RAD)) * yrs);
  *dec = dec2000 + n * cosd(ra2000) * yrs;
}

void astro_body(astro_body_t b, uint32_t t, double lat, double lon, astro_pos_t *p)
{
  const double d   = dayno(t);
  const double ecl = 23.4393 - 3.563E-7 * d;

  /*  the sun, geocentric */
  elems_t so;
  elements(BODY_SUN, d, &so);
  double xv, yv;
  kepler(so.M, so.e, 1.0, &xv, &yv);
  const double sv = atan2d(yv, xv);
  const double sunlon = rev(sv + so.w);
  const double rs = sqrt(xv * xv + yv * yv);
  const double xs = rs * cosd(sunlon), ys = rs * sind(sunlon);

  double xg, yg, zg, dist, ph = NAN, mag = NAN;
  if (b == BODY_SUN) {
    xg = xs; yg = ys; zg = 0; dist = rs; ph = 1.0;
  }
  else if (b == BODY_MOON) {
    double x, y, z, l, la, r;
    ecliptic(b, d, &x, &y, &z, &l, &la, &r);
    xg = x; yg = y; zg = z; dist = r;
    /*  phase from the elongation */
    const double elong = acos(cosd(sunlon - l) * cosd(la)) * DEG;
    const double fv = 180.0 - elong;
    ph = (1.0 + cosd(fv)) / 2.0;
    mag = -12.7 + 0.026 * fabs(fv) + 4E-9 * pow(fv, 4);
  }
  else {
    double x, y, z, l, la, r;
    ecliptic(b, d, &x, &y, &z, &l, &la, &r);
    xg = x + xs; yg = y + ys; zg = z;
    dist = sqrt(xg * xg + yg * yg + zg * zg);
    /*  phase angle and magnitude (Schlyter's formulae) */
    const double FV = acos((r * r + dist * dist - rs * rs) / (2 * r * dist)) * DEG;
    ph = (1.0 + cosd(FV)) / 2.0;
    const double lg = 5 * log10(r * dist);
    switch (b) {
      case BODY_MERCURY: mag = -0.36 + lg + 0.027 * FV + 2.2E-13 * pow(FV, 6); break;
      case BODY_VENUS:   mag = -4.34 + lg + 0.013 * FV + 4.2E-7 * pow(FV, 3); break;
      case BODY_MARS:    mag = -1.51 + lg + 0.016 * FV; break;
      case BODY_JUPITER: mag = -9.25 + lg + 0.014 * FV; break;
      case BODY_SATURN:  mag = -9.0 + lg + 0.044 * FV; break;   /* rings ignored */
      case BODY_URANUS:  mag = -7.15 + lg + 0.001 * FV; break;
      default:           mag = -6.90 + lg + 0.001 * FV; break;
    }
  }

  /*  ecliptic to equatorial */
  const double xe = xg;
  const double ye = yg * cosd(ecl) - zg * sind(ecl);
  const double ze = yg * sind(ecl) + zg * cosd(ecl);
  p->ra  = rev(atan2d(ye, xe));
  p->dec = atan2d(ze, sqrt(xe * xe + ye * ye));
  p->dist = dist;
  p->phase = ph;
  p->mag = (b == BODY_SUN) ? -26.7 : mag;

  float alt, az;
  const double lst = astro_lst(t, lon);
  astro_eq2hor((float)p->ra, (float)p->dec, (float)lst, (float)sind(lat), (float)cosd(lat), &alt, &az);
  p->alt = alt;
  p->az  = az;
  if (b == BODY_MOON) {
    /*  topocentric: the moon stands lower than seen from the earth's centre */
    const double mpar = asin(1.0 / dist) * DEG;
    p->alt -= mpar * cosd(p->alt);
  }
}

const char *astro_body_name(astro_body_t b)
{
  switch (b) {
    case BODY_SUN:     return L("Sonne", "Sun");
    case BODY_MOON:    return L("Mond", "Moon");
    case BODY_MERCURY: return L("Merkur", "Mercury");
    case BODY_VENUS:   return L("Venus", "Venus");
    case BODY_MARS:    return L("Mars", "Mars");
    case BODY_JUPITER: return L("Jupiter", "Jupiter");
    case BODY_SATURN:  return L("Saturn", "Saturn");
    case BODY_URANUS:  return L("Uranus", "Uranus");
    default:           return L("Neptun", "Neptune");
  }
}

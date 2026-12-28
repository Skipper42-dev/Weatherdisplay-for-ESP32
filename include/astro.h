/*======================================================================================
 *  astro — where the sun, the moon and the planets are, for the star map
 *
 *  Paul Schlyter's "How to compute planetary positions" (stjarnhimlen.se), the
 *  classic low-precision method: orbital elements of date, the main perturbations
 *  of Jupiter, Saturn, Uranus and the moon, and a parallax correction for the
 *  moon. Good to a few arc minutes, far below what a 3-pixel dot can show.
 *
 *  Everything takes unix time and returns degrees.
 *====================================================================================*/
#ifndef ASTRO_H
#define ASTRO_H

#include <stdint.h>

typedef enum {
  BODY_SUN = 0, BODY_MOON, BODY_MERCURY, BODY_VENUS, BODY_MARS,
  BODY_JUPITER, BODY_SATURN, BODY_URANUS, BODY_NEPTUNE, BODY_COUNT
} astro_body_t;

typedef struct {
  double ra, dec;        /* equatorial, of date, degrees                    */
  double alt, az;        /* horizontal, degrees; az from north through east */
  double dist;           /* AU (moon: earth radii)                          */
  double mag;            /* apparent magnitude, NAN where not computed      */
  double phase;          /* illuminated fraction 0..1 (moon and planets)    */
} astro_pos_t;

/*  Local sidereal time in degrees. */
double astro_lst(uint32_t t, double lon);

/*  Position of one body for an observer at lat/lon. */
void astro_body(astro_body_t b, uint32_t t, double lat, double lon, astro_pos_t *p);

/*  Name in the display language. */
const char *astro_body_name(astro_body_t b);

/*  J2000 coordinates to those of date (first-order precession), degrees. */
void astro_precess(double ra2000, double dec2000, uint32_t t, double *ra, double *dec);

/*  Equatorial (of date) to horizontal, for a given local sidereal time. Float, for
 *  the thousands of stars. */
void astro_eq2hor(float ra, float dec, float lst, float sinlat, float coslat, float *alt, float *az);

#endif

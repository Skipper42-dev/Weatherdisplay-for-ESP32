/*  The layers of the sky behind the arc (src/weather_sky.cpp) as pictures, for the simulation of the
 *  guests: tools/guest_sim/build.py builds it with guest_sky.cpp. The 800 x 480 keeps no layers in the
 *  display (SKY_LEAN); here it is drawn the way the CrowPanel P4 does it, which needs pictures with
 *  margins: build.py makes them. */
#include "panel_geom.h"
#if SKY_LEAN
  #undef  SKY_LEAN
  #define SKY_LEAN  0
  #undef  SKY_IMG_W
  #define SKY_IMG_W 590
  #undef  PIX_DIR
  #define PIX_DIR   "/../.pio/host_sky"
#endif
#include "../../../src/weather_sky.cpp"
#include <stdio.h>

static void put(const char *pre, const char *what, const uint32_t *px, int stride, int w)
{
  char f[400];
  snprintf(f, sizeof(f), "%s_%s.ppm", pre, what);
  FILE *o = fopen(f, "wb");
  if (!o) return;
  fprintf(o, "P6 %d %d 255\n", w, H);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < w; x++) {
      const uint32_t c = px[y * stride + x];
      const uint8_t  b[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
      fwrite(b, 1, 3, o);
    }
  fclose(o);
}
/*  <pre>_sky.ppm the sky with its margins, _mul what the arc and the clock leave of it, _top what they add. */
void sky_layers(const char *pre)
{
  put(pre, "sky", sky, SW, IW);
  put(pre, "mul", dimmed, W, W);
  put(pre, "top", top, W, W);
}

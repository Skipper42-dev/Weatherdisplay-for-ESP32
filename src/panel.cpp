/*======================================================================================
 *  panel - the display of this board; see include/panel.h
 *
 *  The only file that includes a board driver header (panel_rgb.h, panel_dsi.h or
 *  panel_ili9488.h): they keep driver state in file-scope statics.
 *====================================================================================*/
#include <Arduino.h>
#include <string.h>
#include "panel.h"
#include "accel.h"

#if defined(PANEL_ILI9488)
  #include "panel_ili9488.h"
#elif defined(PANEL_DSI1024)
  #include "panel_dsi.h"
#else
  #include "panel_rgb.h"
#endif

int panel_i2c_sda(void) { return BME_I2C_SDA; }
int panel_i2c_scl(void) { return BME_I2C_SCL; }

/*  The part of a SCREEN_W x SCREEN_H rectangle placed at x, y that lies on the screen:
 *  false if none. The source offset is where that part starts in the rectangle. */
static bool clip(int &x, int &y, int &w, int &h, int &sx, int &sy)
{
  sx = sy = 0;
  if (x < 0) { sx = -x; w += x; x = 0; }
  if (y < 0) { sy = -y; h += y; y = 0; }
  if (x + w > SCREEN_W) w = SCREEN_W - x;
  if (y + h > SCREEN_H) h = SCREEN_H - y;
  return w > 0 && h > 0;
}

#if defined(PANEL_ILI9488)

bool panel_begin(void)
{
  if (!ili_begin()) return false;
  panel_fill(0x0000);
  return true;
}

void panel_push(const uint16_t *buf, int x, int y, int w, int h)
{
  int sx, sy;
  if (!buf || !clip(x, y, w, h, sx, sy)) return;
  ili_window(x, y, x + w - 1, y + h - 1);
  ili_send(buf + (size_t)y * SCREEN_W + x, SCREEN_W, w, h);
}

void panel_blit(const uint16_t *buf, int dx, int dy)
{
  int x = dx, y = dy, w = SCREEN_W, h = SCREEN_H, sx, sy;
  if (!buf || !clip(x, y, w, h, sx, sy)) return;
  ili_window(x, y, x + w - 1, y + h - 1);
  ili_send(buf + (size_t)sy * SCREEN_W + sx, SCREEN_W, w, h);
}

void panel_fill(uint16_t px)
{
  ili_window(0, 0, SCREEN_W - 1, SCREEN_H - 1);
  ili_send(&px, 0, SCREEN_W, SCREEN_H, true);
}

void panel_flip(void) { }

const uint16_t *panel_framebuffer(void) { return nullptr; }

#elif defined(PANEL_DSI1024)

bool panel_begin(void)
{
  return dsi_panel_begin();                  /* its framebuffer starts black */
}

/*  A change goes straight into the framebuffer on the glass, like the other boards'. From half
 *  a screen on - a radar frame, a window opening - the whole page takes the way of a page
 *  change instead, which costs 8 ms and shows no edge moving down the picture.
 *
 *  Small ones go by DMA too, although the CPU would be quicker at them (130 us at least): then
 *  nothing but the DMA writes a framebuffer, and a cache line that GET /api/screen.bmp read
 *  while it was being written cannot find its way back into the picture. */
void panel_push(const uint16_t *buf, int x, int y, int w, int h)
{
  int sx, sy;
  if (!buf || !dsi_fb[0] || !clip(x, y, w, h, sx, sy)) return;
  if (w * h >= SCREEN_W * SCREEN_H / 2) { panel_show(buf); return; }
  if (accel_copy(buf, SCREEN_W, x, y, dsi_fb[dsi_shown], SCREEN_W, x, y, w, h)) return;
  esp_lcd_panel_draw_bitmap_2d(dsi_panel, x, y, x + w, y + h, buf, SCREEN_W, SCREEN_H, x, y, x + w, y + h);
}

void panel_blit(const uint16_t *buf, int dx, int dy)
{
  int x = dx, y = dy, w = SCREEN_W, h = SCREEN_H, sx, sy;
  if (!buf || !dsi_fb[0] || !clip(x, y, w, h, sx, sy)) return;
  uint16_t *fb = dsi_hidden();
  if (accel_copy(buf, SCREEN_W, sx, sy, fb, SCREEN_W, x, y, w, h)) return;
  for (int r = 0; r < h; r++) {
    memcpy(fb + (size_t)(y + r) * SCREEN_W + x, buf + (size_t)(sy + r) * SCREEN_W + sx, (size_t)w * 2);
  }
  dsi_write_back(fb, y, h);
}

void panel_flip(void) { dsi_flip(); }

void panel_fill(uint16_t px)
{
  if (!dsi_fb[0]) return;
  uint16_t *fb = dsi_hidden();
  for (size_t i = 0; i < (size_t)SCREEN_W * SCREEN_H; i++) fb[i] = px;
  dsi_write_back(fb, 0, SCREEN_H);
  dsi_flip();
}

const uint16_t *panel_framebuffer(void) { return dsi_fb[dsi_shown]; }

#else /* the RGB boards */

bool panel_begin(void)
{
  if (!rgb_panel_begin()) return false;
  panel_fill(0x0000);
  return true;
}

/*  Row by row into the framebuffer the scanout reads: a copy out of PSRAM into PSRAM. */
void panel_push(const uint16_t *buf, int x, int y, int w, int h)
{
  int sx, sy;
  if (!buf || !rgb_fb || !clip(x, y, w, h, sx, sy)) return;
  for (int r = 0; r < h; r++) {
    memcpy(rgb_fb + (size_t)(y + r) * SCREEN_W + x, buf + (size_t)(y + r) * SCREEN_W + x,
           (size_t)w * 2);
  }
}

void panel_blit(const uint16_t *buf, int dx, int dy)
{
  int x = dx, y = dy, w = SCREEN_W, h = SCREEN_H, sx, sy;
  if (!buf || !rgb_fb || !clip(x, y, w, h, sx, sy)) return;
  for (int r = 0; r < h; r++) {
    memcpy(rgb_fb + (size_t)(y + r) * SCREEN_W + x, buf + (size_t)(sy + r) * SCREEN_W + sx,
           (size_t)w * 2);
  }
}

void panel_fill(uint16_t px)
{
  if (!rgb_fb) return;
  for (size_t i = 0; i < (size_t)SCREEN_W * SCREEN_H; i++) rgb_fb[i] = px;
}

void panel_flip(void) { }

const uint16_t *panel_framebuffer(void) { return rgb_fb; }

#endif

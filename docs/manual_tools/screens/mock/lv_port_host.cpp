/*  lv_port.h on the PC (LV_HOST): LVGL renders into two page buffers of plain memory, in the
 *  byte order the device uses (LVP_COLOR_FORMAT), and lvh_write_ppm() turns one into
 *  a picture. The interface is the device's (src/lv_port.cpp), so a page's LVGL code draws
 *  here unchanged. Built by ../lv_host.py. */
#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include "lv_port.h"

static uint16_t     *buf[2];
static lv_display_t *disp   = NULL;
static int           target = -1;
uint32_t             lvp_flush_px = 0, lvp_flush_us = 0;

extern "C" {
void          lv_mem_init(void) {}
void          lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes) { (void)mem; (void)bytes; return NULL; }
void          lv_mem_remove_pool(lv_mem_pool_t pool) { (void)pool; }
lv_result_t   lv_mem_test_core(void) { return LV_RESULT_OK; }
void         *lv_malloc_core(size_t size) { return malloc(size); }
void         *lv_realloc_core(void *p, size_t size) { return realloc(p, size); }
void          lv_free_core(void *p) { free(p); }
void          lv_mem_monitor_core(lv_mem_monitor_t *mon) { lv_memzero(mon, sizeof(*mon)); }
}

size_t lvp_heap_used(void) { return 0; }

void *ui_lv_buffer(int b) { return buf[b & 1]; }
void  ui_lv_push(int, int, int, int, int) {}

static uint32_t tick_cb(void) { return millis(); }

static void log_cb(lv_log_level_t, const char *txt) { fputs(txt, stderr); }

static void flush_cb(lv_display_t *d, const lv_area_t *, uint8_t *) { lv_display_flush_ready(d); }

static void set_target(int b)
{
  if (b == target) return;
  target = b;
  lv_display_set_buffers(disp, buf[b], NULL, (uint32_t)SCREEN_W * SCREEN_H * 2,
                         LV_DISPLAY_RENDER_MODE_DIRECT);
}

uint16_t *lvp_page(void) { return target < 0 ? NULL : buf[target]; }
void      lvp_show(int, int, int, int) {}

void lvp_begin(void)
{
  for (int i = 0; i < 2; i++) buf[i] = (uint16_t *)calloc((size_t)SCREEN_W * SCREEN_H, 2);
  lv_init();
  lv_tick_set_cb(tick_cb);
  lv_log_register_print_cb(log_cb);
  disp = lv_display_create(SCREEN_W, SCREEN_H);
  lv_display_set_color_format(disp, LVP_COLOR_FORMAT);
  lv_display_set_flush_cb(disp, flush_cb);
  set_target(0);
  lv_timer_t *refr = lv_display_get_refr_timer(disp);
  if (refr) lv_timer_pause(refr);
}

uint32_t lvp_render(lv_obj_t *scr, int b)
{
  set_target(b);
  if (lv_screen_active() != scr) lv_screen_load(scr);
  lv_obj_invalidate(scr);
  lv_refr_now(disp);
  return 0;
}

void lvp_handler(void)
{
  lv_timer_handler();
  lv_refr_now(disp);
}

/*  This panel's set, or the root set when data/ has none for it (the 480 x 320 panel). */
const char *lvp_img(const char *name, char *out, size_t len)
{
  static const char *dir = NULL;
  if (!dir) {
    FILE *f = fopen(LV_FS_STDIO_PATH PIX_DIR "/weather/symb01.bin", "rb");
    dir     = f ? PIX_DIR : "";
    if (f) fclose(f);
  }
  snprintf(out, len, "L:%s%s.bin", dir, name);
  return out;
}

/*  Page buffer `b` as a binary PPM. */
int lvh_write_ppm(int b, const char *path)
{
  FILE *f = fopen(path, "wb");
  if (!f) return 1;
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    const uint16_t c = lvp_word(buf[b][i]);
    const uint8_t  r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, bl = c & 0x1F;
    const uint8_t  px[3] = { (uint8_t)((r << 3) | (r >> 2)), (uint8_t)((g << 2) | (g >> 4)),
                             (uint8_t)((bl << 3) | (bl >> 2)) };
    fwrite(px, 1, 3, f);
  }
  fclose(f);
  return 0;
}

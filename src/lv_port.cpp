/*======================================================================================
 *  lv_port - LVGL's connection to this firmware; see include/lv_port.h
 *====================================================================================*/
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "lv_port.h"
#include "logring.h"

/*----- LVGL's heap: PSRAM -----------------------------------------------------------------
 *  LV_STDLIB_CUSTOM in lv_conf.h: LVGL keeps no pool of its own and asks for every block
 *  here. Internal DRAM is what this firmware runs short of (docs/CONTEXT.md, section 3);
 *  PSRAM has megabytes, and LVGL's objects and layers are not touched by DMA. */
#define LVP_CAPS  (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

/*  What LVGL holds, by the heap's own block sizes; only ui_task allocates for LVGL. */
static size_t heap_used = 0;

size_t lvp_heap_used(void) { return heap_used; }

extern "C" {
void          lv_mem_init(void) {}
void          lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes) { (void)mem; (void)bytes; return NULL; }
void          lv_mem_remove_pool(lv_mem_pool_t pool) { (void)pool; }
lv_result_t   lv_mem_test_core(void) { return LV_RESULT_OK; }

void *lv_malloc_core(size_t size)
{
  void *p = heap_caps_malloc(size, LVP_CAPS);
  if (p) heap_used += heap_caps_get_allocated_size(p);
  return p;
}

void *lv_realloc_core(void *p, size_t size)
{
  const size_t old = p ? heap_caps_get_allocated_size(p) : 0;
  void        *q   = heap_caps_realloc(p, size, LVP_CAPS);
  if (q) heap_used = heap_used - old + heap_caps_get_allocated_size(q);
  return q;
}

void lv_free_core(void *p)
{
  if (!p) return;
  heap_used -= heap_caps_get_allocated_size(p);
  heap_caps_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon)
{
  multi_heap_info_t i;
  heap_caps_get_info(&i, LVP_CAPS);
  lv_memzero(mon, sizeof(*mon));
  mon->total_size        = i.total_free_bytes + i.total_allocated_bytes;
  mon->free_size         = i.total_free_bytes;
  mon->free_biggest_size = i.largest_free_block;
  mon->used_pct          = mon->total_size
                         ? 100 - (uint8_t)(100ULL * i.total_free_bytes / mon->total_size) : 0;
}
}

/*----- state -------------------------------------------------------------------------------*/
static lv_display_t *disp   = NULL;
static int           target = -1;         /* the page buffer LVGL renders into          */
static bool          hold   = false;      /* lvp_render(): render, but not to the glass */

uint32_t lvp_flush_px = 0, lvp_flush_us = 0;

/*----- the callbacks --------------------------------------------------------------------------*/
static uint32_t tick_cb(void) { return millis(); }

/*  LVGL's warnings into the log ring, so they show in /api/log with everything else. Its
 *  lines end in a newline already. */
static void log_cb(lv_log_level_t level, const char *txt)
{
  (void)level;
  Log.printf("lvgl: %s", txt);
}

/*  DIRECT mode: the area is already in place in the page buffer; only the glass is left.
 *  ui_lv_push() copies the rectangle out of the full-width buffer. */
static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
  (void)px;
  if (!hold && target >= 0) {
    const uint32_t t0 = micros();
    const int      w  = lv_area_get_width(a), h = lv_area_get_height(a);
    ui_lv_push(target, a->x1, a->y1, w, h);
    lvp_flush_us += micros() - t0;
    lvp_flush_px += (uint32_t)w * (uint32_t)h;
  }
  lv_display_flush_ready(d);
}

/*  Points LVGL at page buffer `buf`. DIRECT mode with one buffer: LVGL takes the buffer
 *  to hold the previous frame and redraws only what changed in it. */
static void set_target(int buf)
{
  if (buf == target) return;
  target = buf;
  lv_display_set_buffers(disp, ui_lv_buffer(buf), NULL, (uint32_t)SCREEN_W * SCREEN_H * 2,
                         LV_DISPLAY_RENDER_MODE_DIRECT);
}

/*----- the interface ----------------------------------------------------------------------------*/
void lvp_begin(void)
{
  lv_init();
  lv_tick_set_cb(tick_cb);
  lv_log_register_print_cb(log_cb);

  disp = lv_display_create(SCREEN_W, SCREEN_H);
  lv_display_set_color_format(disp, LVP_COLOR_FORMAT);
  lv_display_set_flush_cb(disp, flush_cb);
  /*  Under every screen lies LVGL's bottom layer, and it fills what a screen leaves open. Ours
   *  leave nothing open: they have a black ground or paint every pixel (lvu_screen()). */
  lv_obj_set_style_bg_opa(lv_display_get_layer_bottom(disp), LV_OPA_TRANSP, 0);
  set_target(0);

  /*  Not refreshed by a timer of its own: LVGL draws only when ui_task asks, through
   *  lvp_render() and lvp_handler(), because ui.cpp decides which buffer is whose - the
   *  spare one may hold the outgoing page in the middle of a slide. */
  lv_timer_t *refr = lv_display_get_refr_timer(disp);
  if (refr) lv_timer_pause(refr);

  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  Log.printf("lvgl: %d.%d.%d up, %d x %d RGB565%s in DIRECT mode on the page buffers, "
             "heap in PSRAM (%u B largest free block)\n",
             LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH, SCREEN_W, SCREEN_H,
             PANEL_SWAPPED ? " swapped" : "",
             (unsigned)m.free_biggest_size);
}

uint32_t lvp_render(lv_obj_t *scr, int buf)
{
  const uint32_t t0 = micros();
  set_target(buf);
  if (lv_screen_active() != scr) lv_screen_load(scr);
  lv_obj_invalidate(scr);
  hold = true;
  lv_refr_now(disp);
  hold = false;
  return micros() - t0;
}

void lvp_handler(void)
{
  lvp_flush_px = lvp_flush_us = 0;
  lv_timer_handler();
  lv_refr_now(disp);
}

uint16_t *lvp_page(void)                     { return target < 0 ? NULL : (uint16_t *)ui_lv_buffer(target); }
void      lvp_show(int x, int y, int w, int h) { ui_lv_push(target, x, y, w, h); }

const char *lvp_img(const char *name, char *out, size_t len)
{
  snprintf(out, len, "L:%s%s.bin", asset_dir(), name);
  return out;
}

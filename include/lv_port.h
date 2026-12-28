/*======================================================================================
 *  lv_port - LVGL's connection to this firmware
 *
 *  LVGL draws everything on the glass, into ui.cpp's two page buffers, in the byte order
 *  the panel takes (LVP_COLOR_FORMAT): RGB565 with the high byte first on the S3 boards, as
 *  the CPU has it on the P4.
 *
 *  It renders in DIRECT mode into one of the page buffers. lvp_render() draws a whole
 *  screen into the buffer it is given, without touching the glass - the next page, before
 *  ui.cpp slides it in. lvp_handler(), when something on the screen has changed, redraws
 *  just that in the front buffer and copies only those areas to the panel (ui_lv_push(),
 *  the only way to the panel, which ui.cpp owns).
 *
 *  Touches do not go through LVGL: ui.cpp reads taps and swipes itself (poll_touch()).
 *
 *  Only ui_task calls any of this.
 *====================================================================================*/
#ifndef LV_PORT_H
#define LV_PORT_H

#include <stddef.h>
#include <stdint.h>
#include "lvgl.h"
#include "panel_geom.h"

#if PANEL_SWAPPED
  #define LVP_COLOR_FORMAT  LV_COLOR_FORMAT_RGB565_SWAPPED
#else
  #define LVP_COLOR_FORMAT  LV_COLOR_FORMAT_RGB565
#endif

/*  A page buffer's word as plain RGB565, and the other way round. */
static inline uint16_t lvp_word(uint16_t w)
{
  return PANEL_SWAPPED ? (uint16_t)((w >> 8) | (w << 8)) : w;
}

/*----- this panel's two fonts -------------------------------------------------------------
 *  Noto Sans Bold in LVGL's format (src/lv_fonts/, made by tools/vlw_to_lvgl.py from the
 *  .vlw cuts in tools/fonts/), compiled in for this panel only:
 *
 *      panel        LVF_SMALL    LVF_LARGE
 *      480 x 320       15 px        15 px     (one font; the small panel has no room)
 *      800 x 480       20 px        34 px
 *     1024 x 600       26 px        44 px        */
#if PANEL_FONT_SMALL_PX == 15
  #define LVF_SMALL  (&lv_font_noto_15)
  #define LVF_LARGE  (&lv_font_noto_15)
#elif PANEL_FONT_SMALL_PX == 20
  #define LVF_SMALL  (&lv_font_noto_20)
  #define LVF_LARGE  (&lv_font_noto_34)
#else
  #define LVF_SMALL  (&lv_font_noto_26)
  #define LVF_LARGE  (&lv_font_noto_44)
#endif
/*  Digits, colon, comma, point, minus and degree sign alone, for the large figures of the
 *  weather page (tools/make_digit_font.py). LVF_DAY: a day's highest temperature. */
#if PANEL_FONT_HUGE_PX == 32
  #define LVF_HUGE   (&lv_font_noto_32d)
  #define LVF_DAY    (&lv_font_noto_22d)
#elif PANEL_FONT_HUGE_PX == 60
  #define LVF_HUGE   (&lv_font_noto_60d)
  #define LVF_FIG    (&lv_font_noto_40d)
  #define LVF_DAY    LVF_LARGE
#elif PANEL_FONT_HUGE_PX == 75
  #define LVF_HUGE   (&lv_font_noto_75d)
  #define LVF_FIG    (&lv_font_noto_50d)
  #define LVF_DAY    LVF_LARGE
#endif

/*  The firmware's colour words (ui_style.h's COL_*) are plain RGB565; LVGL wants lv_color_t. */
static inline lv_color_t lvp_col(uint16_t c565)
{
  return lv_color_make((uint8_t)((c565 >> 8) & 0xF8), (uint8_t)((c565 >> 3) & 0xFC),
                       (uint8_t)((c565 << 3) & 0xF8));
}

/*  display_begin(), once the two page buffers exist. */
void lvp_begin(void);

/*  Draws `scr` whole into page buffer `buf` (0 or 1) and loads it as LVGL's screen;
 *  nothing reaches the glass. From here LVGL renders into `buf`, so call it for the
 *  buffer that is about to become the front one. Returns the microseconds it took. */
uint32_t lvp_render(lv_obj_t *scr, int buf);

/*  Redraws what has been invalidated since, straight to the panel. */
void lvp_handler(void);

/*  "L:/pix800/weather/symb01.bin" for "/weather/symb01": an image in this panel's set
 *  (asset_dir(), gfx.cpp), as LVGL's file system driver wants the path. Into `out`. */
const char *lvp_img(const char *name, char *out, size_t len);

/*  The same image held whole in LVGL's heap (lv_assets.cpp): loaded the first time, kept
 *  while there is room. NULL if there is no such file. The pages draw their images from
 *  here. */
const lv_image_dsc_t *lvp_img_cached(const char *name);
size_t                lvp_img_cache_bytes(void);

/*  Bytes LVGL holds on its heap (PSRAM), by the heap's block sizes. */
size_t lvp_heap_used(void);

/*  The flush of the last lvp_handler(), for the test sheets: pixels, and microseconds. */
extern uint32_t lvp_flush_px, lvp_flush_us;

/*  For what draws past LVGL (weather_sky.cpp): the page buffer that LVGL last rendered into, and a
 *  rectangle of it to the glass. ui_task only, and only while that page is the one on the glass. */
uint16_t *lvp_page(void);
void      lvp_show(int x, int y, int w, int h);

/*----- ui.cpp, the only file that may touch the panel -----------------------------------*/
void *ui_lv_buffer(int buf);                           /* the page buffer's pixels       */
void  ui_lv_push(int buf, int x, int y, int w, int h); /* that area of it to the glass   */
const uint16_t *ui_glass(void);                        /* what the glass shows, SCREEN_W x
                                                          SCREEN_H words (lvp_word())    */

/*----- gfx.cpp ----------------------------------------------------------------------------*/
const char *asset_dir(void);        /* PIX_DIR, or "" for the set at the root (draw.h) */

#endif /* LV_PORT_H */

/*======================================================================================
 *  lv_ui - the toolkit of the LVGL screens
 *
 *  A bare screen, an object to draw on, labels - and the screens that are not pages: the
 *  boot screen, the centred messages (WiFi, update, radar, "loading weather data") and the
 *  WiFi setup screen with its QR codes.
 *
 *  A label is placed as the painter's drawString() places text (lv_paint.h): anchored by a
 *  datum (ui_style.h's DAT_*) at x, y, with the same width rule. The labels keep LVGL's
 *  default long mode: in it a label draws a glyph that reaches past its box ("J", "€", an
 *  accent) into the extra draw area LVGL gives every label, where the "clip" mode would cut
 *  it off at the box.
 *
 *  ui.cpp puts the screens on the glass; nothing here touches the panel. ui_task only, or
 *  setup() before ui_task starts.
 *====================================================================================*/
#ifndef LV_UI_H
#define LV_UI_H

#include <stddef.h>
#include <stdint.h>
#include "lvgl.h"
#include "lv_port.h"
#include "lv_paint.h"
#include "panel_geom.h"
#include "layout.h"

/*----- screens and text -------------------------------------------------------------------*/

/*  A black screen without padding, border or scrolling. `ground` false: without the black, for
 *  one whose drawing paints every pixel anyway: the second fill of the whole screen took 17 of
 *  the 48 to 64 ms such a page cost on the P4. */
lv_obj_t *lvu_screen(bool ground = true);

/*  A label with `text`, its datum at x, y. */
lv_obj_t *lvu_label(lv_obj_t *parent, const lv_font_t *f, uint16_t colour, uint8_t datum,
                    int x, int y, const char *text);
void      lvu_text(lv_obj_t *label, const char *text);        /* new text, same anchor */
void      lvu_colour(lv_obj_t *label, uint16_t colour);

/*  `in`, cut until it fits `w` pixels with "..." after it, into `out` (fit_text() of draw.h
 *  without a painter). */
const char *lvu_fit(const lv_font_t *f, const char *in, int w, char *out, size_t n);

/*  An object for a draw event: no style of its own, not clickable, x, y, w x h. */
lv_obj_t *lvu_canvas(lv_obj_t *parent, int x, int y, int w, int h, lv_event_cb_t draw,
                     void *user);

/*----- the screens that are not pages -----------------------------------------------------*/

/*  The boot screen: BOOT_ROWS steps, each with its result on the right. */
lv_obj_t *lvu_boot(void);
void      lvu_boot_line(int row, const char *text);
void      lvu_boot_status(int row, const char *text);
void      lvu_boot_clear(void);

/*  A screen of up to LVU_MSG_LINES centred lines, each its own colour and height: the WiFi
 *  and update messages, the radar's, "loading weather data". lvu_msg_line() with NULL or
 *  "" hides a line; lvu_msg_clear() hides them all. */
#define LVU_MSG_LINES   4
lv_obj_t *lvu_msg(void);
void      lvu_msg_clear(void);
void      lvu_msg_line(int i, uint16_t colour, int y, const char *text);

/*  The WiFi setup screen of wifi_ui_ap(): two QR codes of `frame` pixels, modules of `px`,
 *  with their captions. `pass_line` is the second line under the left code. */
lv_obj_t *lvu_portal(const char *join, const char *url, const char *ssid, const char *pass_line,
                     int frame, int px);

#endif /* LV_UI_H */

/*======================================================================================
 *  panel - the display and its touch controller, one firmware, seven boards
 *
 *  Implemented in src/panel.cpp, the only file that includes a board's driver header:
 *  they keep driver state in file-scope statics. Exactly one PANEL_* macro is defined on
 *  the command line; platformio.ini has one environment per board:
 *
 *      PANEL_ILI9488    480 x 320   8-bit i80 parallel, FT6236 touch, own GRAM
 *                                   (panel_ili9488.h)
 *      PANEL_RGB800     800 x 480   16-bit RGB, GT911 touch, no GRAM (panel_rgb.h)
 *      PANEL_RGB1024   1024 x 600   the same
 *      PANEL_DSI1024   1024 x 600   MIPI DSI, GT911 touch, no GRAM, ESP32-P4 (panel_dsi.h)
 *
 *  plus BOARD_LCD_7C with PANEL_RGB800 for the same panel on Waveshare's -7C board, and
 *  BOARD_CROWPANEL7 with PANEL_RGB800 for Elecrow's CrowPanel Advance 7".
 *
 *  The drivers sit directly on ESP-IDF's esp_lcd.
 *  The UI composes whole screens in two page buffers of its own (ui.cpp) - RGB565 in the
 *  order LVGL renders in, the high byte first except on the P4 (PANEL_SWAPPED) - and this
 *  layer only copies from them to the glass: into the framebuffer the panel scans out, or
 *  over the i80 bus into the ILI9488's GRAM.
 *
 *  ui_task only, apart from setup() before it starts.
 *====================================================================================*/
#ifndef PANEL_API_H
#define PANEL_API_H

#include <stdint.h>
#include "panel_geom.h"

/*----- bring-up, in this order (display_begin() in ui.cpp) ------------------------------*/
void panel_pre_init(void);      /* before panel_begin(): expander, resets, touch address */
bool panel_begin(void);         /* the bus, the panel, a black picture                   */
void panel_power_on(void);      /* with the pixel clock running: the -7C's panel supply  */
void panel_report(void);        /* what the bring-up found, for the boot log             */

/*----- the picture ---------------------------------------------------------------------*/
/*  `w` x `h` pixels at x, y out of `buf`, a SCREEN_W x SCREEN_H page buffer, to the same
 *  place on the glass. Clipped to the screen. */
void panel_push(const uint16_t *buf, int x, int y, int w, int h);

/*  The whole page buffer `buf` placed with its top left corner at dx, dy - partly off
 *  the screen during a slide; what hangs off is not copied. */
void panel_blit(const uint16_t *buf, int dx, int dy);

/*  Ends a picture made with panel_blit(), which has to have covered the whole screen. The P4
 *  has two framebuffers: panel_blit() writes into the one that is not on the glass, and this
 *  switches over at the next frame change, so nothing half-way is ever seen. The other boards
 *  have one, and there it does nothing. */
void panel_flip(void);

/*  A page as it is. */
static inline void panel_show(const uint16_t *buf) { panel_blit(buf, 0, 0); panel_flip(); }

/*  The whole glass in one colour, given as a page buffer word (PANEL_SWAPPED). */
void panel_fill(uint16_t px);

/*  What the glass shows, for GET /api/screen.bmp: the framebuffer, or NULL on the
 *  ILI9488, which keeps its picture in its own GRAM. */
const uint16_t *panel_framebuffer(void);

/*----- backlight and touch ---------------------------------------------------------------*/
void panel_backlight(bool on);
bool panel_touch_begin(void);              /* the controller answers                 */
bool panel_touch(int32_t *x, int32_t *y);  /* one contact in screen coordinates      */

/*----- the indoor sensor's I2C bus (board_i2c_begin() in ui.cpp) ------------------------*/
int panel_i2c_sda(void);
int panel_i2c_scl(void);

#endif /* PANEL_API_H */

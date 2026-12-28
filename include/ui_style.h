/*======================================================================================
 *  ui_style - the colours, text datums and page row every screen uses
 *
 *  Plain definitions, shared by the painter's pages (draw.h) and the labels (lv_ui.h).
 *====================================================================================*/
#ifndef UI_STYLE_H
#define UI_STYLE_H

#include <stdint.h>

/*----- RGB565 colours ------------------------------------------------------------------*/
#define COL_BLACK           0x0000
#define COL_WHITE           0xFFFF
#define COL_YELLOW          0xFFE0
#define COL_SKYBLUE         0x867D
#define COL_ORANGE          0xFDA0
#define COL_GREY            0x7BEF
#define COL_GREEN           0x07E0
#define COL_LIME            0xAFE0
#define COL_AMBER           0xFD40
#define COL_RED             0xF800
#define COL_DKGREY          0x39C7       /* chart frames and grid            */
#define COL_DKBLUE          0x10C7       /* night shading on the hourly plot */
#define COL_DKRED           0xC000       /* warning bar background           */

/*  An RGB565 word from 8-bit red, green and blue, by truncation. */
static constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

/*  The band of a CO2 reading (co2_level(), app.h); green for a missing one. */
static inline uint16_t co2_colour(int level)
{
  return level > 1 ? COL_RED : level == 1 ? COL_AMBER : COL_GREEN;
}

/*----- text datums ---------------------------------------------------------------------
 *  Where a text's x, y is in its box. The bits count: 1 centre, 2 right, 4 middle,
 *  8 bottom (lv_paint.cpp, lv_ui.cpp). */
#define DAT_TL               0
#define DAT_TC               1
#define DAT_TR               2
#define DAT_ML               4
#define DAT_MC               5
#define DAT_MR               6
#define DAT_BL               8
#define DAT_BC               9
#define DAT_BR              10

/*----- the page row ----------------------------------------------------------------------
 *  The pages of the row that are switched on, from left to right, into `row`; their
 *  number, at least 1 (the weather page). gfx.cpp. */
#define PAGE_ROW_MAX  5
int page_row(uint8_t row[PAGE_ROW_MAX]);

#endif /* UI_STYLE_H */

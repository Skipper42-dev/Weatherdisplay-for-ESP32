/*======================================================================================
 *  lv_conf.h - LVGL 9.6 configuration
 *
 *  Found by LVGL through -DLV_CONF_INCLUDE_SIMPLE. Everything not set here keeps LVGL's
 *  default (lv_conf_internal.h).
 *
 *  Only what the screens need - labels, images, custom drawing, QR codes, the binary
 *  images on LittleFS. Widgets that are not used are off.
 *====================================================================================*/
#ifndef LV_CONF_H
#define LV_CONF_H

#include "panel_geom.h"           /* the fonts below are this panel's pair */

/*----- colour and memory ---------------------------------------------------------------*/
/*  The display itself renders in the byte order of the page buffers and the panel
 *  (LVP_COLOR_FORMAT, lv_port.h); this is only the default for other buffers. */
#define LV_COLOR_FORMAT_DEFAULT     LV_COLOR_FORMAT_RGB565   /* replaces LV_COLOR_DEPTH 16 (deprecated in 9.6) */

/*  LVGL's heap and every buffer it allocates (layers, decoded images, objects) go to
 *  PSRAM through heap_caps_malloc(), in src/lv_port.cpp: internal DRAM is the scarce
 *  resource of this firmware (docs/CONTEXT.md, section 3). */
#define LV_USE_STDLIB_MALLOC        LV_STDLIB_CUSTOM
#define LV_USE_STDLIB_STRING        LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF       LV_STDLIB_BUILTIN

/*  All LVGL calls happen on ui_task. */
#define LV_USE_OS                   LV_OS_NONE

/*----- rendering ------------------------------------------------------------------------*/
#define LV_DEF_REFR_PERIOD          20
#define LV_DPI_DEF                  130
#define LV_USE_DRAW_SW              1
#define LV_DRAW_SW_DRAW_UNIT_CNT    1
#define LV_DRAW_SW_COMPLEX          1
#define LV_USE_DRAW_SW_ASM          LV_DRAW_SW_ASM_NONE
#define LV_DRAW_LAYER_SIMPLE_BUF_SIZE    (24 * 1024)

/*  The colour formats the renderer can read and write. Used are the page buffers'
 *  (RGB565_SWAPPED, plain RGB565 on the P4), the images' (RGB565_SWAPPED, and RGB565A8 for
 *  the wind arrow, which is turned) and RGB565, which LVGL makes of the turned one. The others are 39 kB of code at
 *  -Os and twice that at -O2. An image or a layer in one of them would not be drawn, with a
 *  warning in the log. */
#define LV_DRAW_SW_SUPPORT_RGB565                   1
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED           1
#define LV_DRAW_SW_SUPPORT_RGB565A8                 1
#define LV_DRAW_SW_SUPPORT_RGB888                   0
#define LV_DRAW_SW_SUPPORT_XRGB8888                 0
#define LV_DRAW_SW_SUPPORT_ARGB8888                 0
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED   0
#define LV_DRAW_SW_SUPPORT_L8                       0
#define LV_DRAW_SW_SUPPORT_AL88                     0
#define LV_DRAW_SW_SUPPORT_A8                       0
#define LV_DRAW_SW_SUPPORT_I1                       0

/*  No decoded-image cache: the images are RGB565 as the panel wants it, and the pages hold
 *  them in a cache of their own (lv_assets.cpp). */
#define LV_CACHE_DEF_SIZE           0

/*  LVGL 9.6 checks the arguments of about 2 900 public functions at run time by default.
 *  Off: it costs code, and code costs PSRAM on the boards that run it from there. */
#define LV_USE_CHECK_ARG            0

/*----- logging --------------------------------------------------------------------------*/
#define LV_USE_LOG                  1
#define LV_LOG_LEVEL                LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF               0        /* lv_log_register_print_cb() instead */

/*----- fonts: the firmware's own, converted from the VLW files (tools/vlw_to_lvgl.py) ----*/
#define LV_FONT_MONTSERRAT_14       0
#if PANEL_FONT_SMALL_PX == 15
  #define LV_FONT_CUSTOM_DECLARE    LV_FONT_DECLARE(lv_font_noto_15) \
                                    LV_FONT_DECLARE(lv_font_noto_22d) LV_FONT_DECLARE(lv_font_noto_32d)
  #define LV_FONT_DEFAULT           &lv_font_noto_15
#elif PANEL_FONT_SMALL_PX == 20
  #define LV_FONT_CUSTOM_DECLARE    LV_FONT_DECLARE(lv_font_noto_20) LV_FONT_DECLARE(lv_font_noto_34) \
                                    LV_FONT_DECLARE(lv_font_noto_40d) LV_FONT_DECLARE(lv_font_noto_60d)
  #define LV_FONT_DEFAULT           &lv_font_noto_20
#else
  #define LV_FONT_CUSTOM_DECLARE    LV_FONT_DECLARE(lv_font_noto_26) LV_FONT_DECLARE(lv_font_noto_44) \
                                    LV_FONT_DECLARE(lv_font_noto_50d) LV_FONT_DECLARE(lv_font_noto_75d)
  #define LV_FONT_DEFAULT           &lv_font_noto_26
#endif

/*----- themes: none, every style is set by the firmware ---------------------------------*/
#define LV_USE_THEME_DEFAULT        0
#define LV_USE_THEME_SIMPLE         0
#define LV_USE_THEME_MONO           0

/*----- widgets ----------------------------------------------------------------------------*/
#define LV_USE_LABEL                1
#define LV_USE_IMAGE                1
#define LV_USE_LINE                 1
#define LV_USE_CANVAS               1        /* the QR code draws into one */

#define LV_USE_ANIMIMG              0
#define LV_USE_ARC                  0
#define LV_USE_ARCLABEL             0
#define LV_USE_BAR                  0
#define LV_USE_BUTTON               0
#define LV_USE_BUTTONMATRIX         0
#define LV_USE_CALENDAR             0
#define LV_USE_CHART                0
#define LV_USE_CHECKBOX             0
#define LV_USE_DROPDOWN             0
#define LV_USE_IMAGEBUTTON          0
#define LV_USE_KEYBOARD             0
#define LV_USE_LED                  0
#define LV_USE_LIST                 0
#define LV_USE_LOTTIE               0
#define LV_USE_MENU                 0
#define LV_USE_MSGBOX               0
#define LV_USE_ROLLER               0
#define LV_USE_SCALE                0
#define LV_USE_SLIDER               0
#define LV_USE_SPAN                 0
#define LV_USE_SPINBOX              0
#define LV_USE_SPINNER              0
#define LV_USE_SWITCH               0
#define LV_USE_TABLE                0
#define LV_USE_TABVIEW              0
#define LV_USE_TEXTAREA             0
#define LV_USE_TILEVIEW             0
#define LV_USE_WIN                  0

/*----- extras ------------------------------------------------------------------------------*/
#define LV_USE_QRCODE               1        /* the info window's code */
#define LV_USE_SNAPSHOT             0
#define LV_USE_SYSMON               0
#define LV_USE_PERF_MONITOR         0
#define LV_USE_MEM_MONITOR          0
#define LV_USE_FLEX                 0
#define LV_USE_GRID                 0
#define LV_USE_OBSERVER             0
#define LV_USE_IME_PINYIN           0
#define LV_USE_FILE_EXPLORER        0
#define LV_USE_FONT_MANAGER         0
#define LV_USE_TRANSLATION          0
#define LV_USE_XML                  0

/*  The images: LVGL's binary format on LittleFS (tools/bmp_to_lvgl.py, D6 of the plan),
 *  read through the POSIX calls of ESP-IDF's VFS from where main.cpp mounts LittleFS, as
 *  "L:/pix800/weather/symb01.bin". Not LVGL's Arduino LittleFS driver: that one mounts
 *  the filesystem itself in lv_init(), ahead of main.cpp's own mount and its error
 *  handling. The bin decoder is always built in; no other decoder is needed. */
#ifndef LV_HOST
  #define LV_USE_FS_POSIX           1
  #define LV_FS_POSIX_LETTER        'L'
  #define LV_FS_POSIX_PATH          "/littlefs"
  #define LV_FS_POSIX_CACHE_SIZE    0        /* LittleFS caches itself */
#else
  /*  The PC renderer (docs/manual_tools/screens/lv_host.py): the same paths, read from the
   *  project's data/ (LV_FS_STDIO_PATH on its command line). stdio rather than POSIX,
   *  because LVGL's POSIX driver opens without O_BINARY, which Windows reads as text. */
  #define LV_USE_FS_STDIO           1
  #define LV_FS_STDIO_LETTER        'L'
  #define LV_FS_STDIO_CACHE_SIZE    0
#endif
#define LV_USE_LODEPNG              0
#define LV_USE_LIBPNG               0
#define LV_USE_BMP                  0
#define LV_USE_TJPGD                PANEL_SKY   /* the skies of the weather page */
#define LV_USE_LIBJPEG_TURBO        0
#define LV_USE_GIF                  0
#define LV_USE_TINY_TTF             0
#define LV_USE_FREETYPE             0

#define LV_BUILD_EXAMPLES           0
#define LV_BUILD_DEMOS              0

#endif /* LV_CONF_H */

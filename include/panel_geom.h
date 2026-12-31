/*======================================================================================
 *  panel_geom — which panel this build is for, as plain numbers
 *
 *  Exactly one PANEL_* macro is defined on the command line by the PlatformIO
 *  environment. This header turns it into the per-panel constants and nothing else:
 *  no graphics library, no driver, no pins. panel.h and lv_port.h include it; app.h
 *  includes it on its own, so the web server can know the screen size without the
 *  display stack. The panel drivers (panel_rgb.h, panel_dsi.h, panel_ili9488.h) keep state
 *  in file-scope statics and are included by panel.cpp alone.
 *
 *      SCREEN_W / SCREEN_H      landscape pixel dimensions the UI is laid out for
 *      PANEL_ROTATION           the ILI9488's rotation to reach that landscape
 *      PANEL_RADAR_FRAMES       decoded radar frames the PSRAM holds at this size
 *      PANEL_LOG_KB             the log ring /api/log serves, in PSRAM (logring.h)
 *      PANEL_FONT_*             the two font cuts and their real line heights
 *      PANEL_NAME               for the boot log
 *      PANEL_SHORT              the same without the interface, for the info window
 *      PANEL_BOARD              the build environment's short name; stands in the image
 *                               and is checked before an update (webserver.cpp)
 *      PIX_DIR                  where this panel's bitmaps live on the filesystem
 *      PANEL_HOSTNAME           the mDNS name: http://<PANEL_HOSTNAME>.local/
 *                               One per panel, so two displays on one network do
 *                               not claim the same name.
 *      PANEL_SWAPPED            1: a page buffer's RGB565 words have their high byte first
 *                               (lv_port.h); 0: as the CPU has them
 *      PANEL_SLIDE_FRAMES       animation frames in a page slide. A frame costs one
 *                               full-screen push, and on the RGB panels a push
 *                               shares PSRAM with the scanout: about 105 ms at
 *                               1024 x 600 (the boot log's "full-screen push"
 *                               line says what it is on the panel in hand). 15
 *                               frames is about half a second on the ILI9488
 *                               and 1.6 s there, so the RGB panels take 8. The P4
 *                               shows one per frame of the panel (55.9 Hz) and takes 12.
 *====================================================================================*/
#ifndef PANEL_GEOM_H
#define PANEL_GEOM_H

/*----- exactly one panel ------------------------------------------------------------*/
#if (defined(PANEL_ILI9488) + defined(PANEL_RGB800) + defined(PANEL_RGB1024) + defined(PANEL_DSI1024)) != 1
#error "Define exactly one of PANEL_ILI9488, PANEL_RGB800, PANEL_RGB1024, PANEL_DSI1024 (see platformio.ini)"
#endif

/*  BOARD_LCD_7C: the same 800 x 480 ST7262 panel on Waveshare's ESP32-S3-Touch-LCD-7C
 *  (-BOX), whose board differs from the -LCD-5's - another expander, two data lines
 *  and the I2C pins swapped round, and a module with 32 MB of flash and 16 MB of
 *  PSRAM. The geometry is PANEL_RGB800's, so it is a modifier of that, not a panel
 *  of its own; panel_rgb.h and io_ext.h hold what differs. */
#if defined(BOARD_LCD_7C) && !defined(PANEL_RGB800)
#error "BOARD_LCD_7C is the 800 x 480 panel on another board: build it with PANEL_RGB800"
#endif

/*  BOARD_CROWPANEL7: Elecrow's CrowPanel Advance 7" (hardware V1.3 - V1.5), another
 *  800 x 480 RGB board with the N16R8 module. Pins, panel driver (Sitronix SC7277),
 *  timing and the board-control MCU differ; panel_rgb.h and crow_stc.h hold that. */
#if defined(BOARD_CROWPANEL7) && !defined(PANEL_RGB800)
#error "BOARD_CROWPANEL7 is an 800 x 480 board: build it with PANEL_RGB800"
#endif
#if defined(BOARD_CROWPANEL7) && defined(BOARD_LCD_7C)
#error "BOARD_CROWPANEL7 and BOARD_LCD_7C are two different boards: set one of them"
#endif

/*  PANEL_DSI1024: 1024 x 600 over MIPI DSI, so far Elecrow's CrowPanel Advanced 7" and 9"
 *  with an ESP32-P4 (docs/P4_PORT_PLAN.md). Their boards V1.x and V2.0 have different revisions of the
 *  chip, and a firmware for one does not start on the other: BOARD_P4_V1 stands for the
 *  first, and the check before an update tells them apart (PANEL_BOARD). */
#if defined(BOARD_P4_V1) && !defined(PANEL_DSI1024)
#error "BOARD_P4_V1 is a CrowPanel with an ESP32-P4: build it with PANEL_DSI1024"
#endif

/*----- geometry, fonts and the radar budget -----------------------------------------
 *  PANEL_RADAR_FRAMES is measured, not guessed. Of 8 MB of PSRAM the two page buffers
 *  take SCREEN_W * SCREEN_H * 4 bytes between them, the climate log takes 124 kB,
 *  and about 1.5 MB is left as headroom for the heap, the TLS session and the buffers
 *  of the downloads. What remains, divided by SCREEN_W * SCREEN_H (one byte a pixel,
 *  because the frames are 8-bit indexed), is this:
 *
 *      480 x 320    25 frames   x 150 kB   capped at the 2-hour nowcast horizon
 *      800 x 480    13 frames   x 375 kB
 *     1024 x 600     6 frames   x 600 kB
 *
 *  The cap at 25 is the DWD's own horizon: 24 steps of 5 minutes reaches +120 min
 *  and there is nothing beyond it to fetch. main.cpp hands the figure to
 *  settings_begin(), so settings_clamp() keeps the span within whatever this allows.
 *
 *  RUNNING FROM PSRAM LOWERS IT. The main environments build the ESP-IDF libraries
 *  with CONFIG_SPIRAM_FETCH_INSTRUCTIONS / _RODATA (see platformio.ini for why):
 *  the firmware's code and constants are then copied into PSRAM at boot, in whole
 *  64 kB MMU pages, and that copy is PSRAM the frames cannot have. Measured on the
 *  800 x 480 board with an image of 1 859 915 bytes, after the first forecast and
 *  radar cycle:
 *
 *      code in PSRAM,  9 frames      0.37 MB free    too tight
 *      code in PSRAM,  8 frames     ~0.74 MB free    used until 17 Dec 2026
 *
 *  Too tight, because the water level, the largest of the brief borrowers, takes
 *  288 kB. With the firmware of 4 Dec 2026 the 8 frames left 541 kB, 428 kB at the
 *  lowest. By 17 Dec 2026 the firmware had grown (image 2.18 MB, and its copy in PSRAM
 *  with it): on the CrowPanel the 8 frames left 162 - 229 kB, 147 kB at the lowest
 *  ("Total PSRAM" 6 304 232), and the water level and the aircraft
 *  list, which ask for 192 kB at once, found no PSRAM. So 7 frames since then
 *  (30 min of nowcast), which gives the 375 kB back.
 *
 *  1024 x 600 measured on the board on 23 Dec 2026 (image 2.22 MB, "Total PSRAM"
 *  6 225 920, no OpenWeather key yet). A third full-size buffer, esp_lcd's framebuffer,
 *  comes on top of the two page buffers, 1 200 kB each. After the first radar round:
 *
 *      code in PSRAM,  3 frames       74 kB free    too tight, used until 23 Dec 2026
 *      code in PSRAM,  2 frames      633 kB free
 *
 *  With 3 the water level (192 kB), the aircraft map (150 kB) and at times the NINA list
 *  (96 kB) found no PSRAM, and the forecast, which asks for 256 kB, could not have been
 *  fetched. Two is the least settings_begin() allows.
 *
 *  If the firmware grows by a few hundred kB these have to be looked at again; "PSRAM
 *  frei" on the status page is the figure to watch. */
#if defined(__has_include)
#  if __has_include("sdkconfig.h")
#    include "sdkconfig.h"
#  endif
#endif
#if defined(CONFIG_SPIRAM_FETCH_INSTRUCTIONS) && defined(CONFIG_SPIRAM_RODATA)
#  define PANEL_CODE_IN_PSRAM 1
#else
#  define PANEL_CODE_IN_PSRAM 0
#endif

#if defined(PANEL_ILI9488)
  #define SCREEN_W              480
  #define SCREEN_H              320
  #define PANEL_ROTATION          1     /* 320x480 portrait glass -> landscape */
  /*  25 with the code in PSRAM too. Measured on 1 Dec 2026 with a 1 977 344-byte image:
   *  "Total PSRAM" 6 488 064 (the copy is 1 856 kB), 1 686 600 (1.61 MB) free in steady
   *  running after 20 min. One frame is 150 kB. */
  #define PANEL_RADAR_FRAMES     25
  #define PANEL_LOG_KB          512     /* of the 1.61 MB free                    */
  #define PANEL_FONT_SMALL_PX    15
  #define PANEL_FONT_LARGE_PX    15     /* one font; the small panel has no room */
  #define PANEL_FONT_SMALL_H     16     /* ascent + descent, as the file reports */
  #define PANEL_FONT_HUGE_PX     32     /* digits only, for the weather page */
  #define PANEL_FONT_DAY_PX      22
  #define PANEL_NAME         "ILI9488 480x320 i80"
  #define PANEL_SHORT        "ILI9488"            /* no room for the resolution */
  #define PANEL_BOARD        "ili9488"
  #define PIX_DIR            "/pix480"
  #define PANEL_HOSTNAME     "wetterdisplay-480"
  #define PANEL_SLIDE_FRAMES     15
#elif defined(PANEL_RGB800)
  #define SCREEN_W              800
  #define SCREEN_H              480
  #define PANEL_ROTATION          0     /* natively landscape */
  #if defined(BOARD_LCD_7C)
    /*  16 MB of PSRAM: 25 is the cap, the DWD's +120 min horizon. With these frames, the
     *  log and the code in PSRAM 1.3 MB stay free (21 Dec 2026), and some 0.5 MB with the
     *  sky behind the arc (PANEL_SKY, below; reckoned on 27 Dec, not measured yet). */
    #define PANEL_RADAR_FRAMES   25
    #define PANEL_LOG_KB        768
  #elif defined(BOARD_CROWPANEL7) && defined(CONFIG_SPIRAM_SPEED_120M) && PANEL_CODE_IN_PSRAM
    /*  8 MB like the -5, but at 120 MHz the running PSRAM check (psram_watch.h) holds
     *  a block of its own. With 7 frames (and that block at 256 kB) the lowest free PSRAM
     *  came to 156 kB within 10 min on 20 Dec 2026 - the margin of 17 Dec, when the water
     *  level and the aircraft found none - so 6 frames (25 min of nowcast) and a 128 kB
     *  block. Since 29 Dec 2026 the sky behind the arc (PANEL_SKY, below) takes one more: with 5
     *  (20 min) and the sky 414 kB were free after the first forecast, 399 kB at the lowest of the
     *  start, so with 6 it would have been some 25 kB.
     *  The 80 MHz fallback (rgb800e) has neither check nor sky and keeps 7. */
    #define PANEL_RADAR_FRAMES    5
    #define PANEL_LOG_KB         64
  #elif PANEL_CODE_IN_PSRAM && defined(BOARD_CROWPANEL7)
    #define PANEL_RADAR_FRAMES    7     /* 8 left too little, see above           */
    #define PANEL_LOG_KB         64
  #elif PANEL_CODE_IN_PSRAM
    /*  7 without the sky behind the arc (PANEL_SKY, below), which takes 530 kB. */
    #define PANEL_RADAR_FRAMES    6
    #define PANEL_LOG_KB         64
  #elif defined(BOARD_CROWPANEL7)
    #define PANEL_RADAR_FRAMES   13
    #define PANEL_LOG_KB         64
  #else
    #define PANEL_RADAR_FRAMES   11     /* 13 without the sky                     */
    #define PANEL_LOG_KB         64
  #endif
  #define PANEL_FONT_SMALL_PX    20
  #define PANEL_FONT_LARGE_PX    34
  #define PANEL_FONT_SMALL_H     24
  #define PANEL_FONT_HUGE_PX     60     /* digits only, for the weather page */
  #define PANEL_FONT_FIG_PX      40
  #if defined(BOARD_LCD_7C)
    #define PANEL_NAME       "ST7262 800x480 RGB (7C)"
    #define PANEL_SHORT      "ST7262 800x480 (7C)"
    #define PANEL_BOARD      "rgb800c"
    #define PANEL_HOSTNAME   "wetterdisplay-800c"   /* both boards may share a network */
  #elif defined(BOARD_CROWPANEL7)
    /*  8 MB of PSRAM like the -5; its radar figure is above. */
    #define PANEL_NAME       "SC7277 800x480 RGB (CrowPanel 7)"
    #define PANEL_SHORT      "SC7277 800x480 (CrowPanel 7)"
    #define PANEL_BOARD      "rgb800e"
    #define PANEL_HOSTNAME   "wetterdisplay-800e"
  #else
    #define PANEL_NAME       "ST7262 800x480 RGB"
    #define PANEL_SHORT      "ST7262 800x480"
    #define PANEL_BOARD      "rgb800"
    #define PANEL_HOSTNAME   "wetterdisplay-800"
  #endif
  #define PIX_DIR            "/pix800"
  #define PANEL_SLIDE_FRAMES      8
#else                                      /* 1024 x 600, over RGB (S3) or DSI (P4) */
  #define SCREEN_W             1024
  #define SCREEN_H              600
  #define PANEL_ROTATION          0
  #if defined(PANEL_DSI1024)
    /*  Now and one hour ahead in steps of 5 min: the user's choice (23 Dec 2026), not a limit
     *  of the 32 MB, which hold the 25 of the full two hours as well. */
    #define PANEL_RADAR_FRAMES   13
    #define PANEL_LOG_KB        768
  #elif PANEL_CODE_IN_PSRAM
    #define PANEL_RADAR_FRAMES    2     /* 3 left too little, see above           */
    #define PANEL_LOG_KB         64
  #else
    #define PANEL_RADAR_FRAMES    6
    #define PANEL_LOG_KB         64
  #endif
  #define PANEL_FONT_SMALL_PX    26
  #define PANEL_FONT_LARGE_PX    44
  #define PANEL_FONT_SMALL_H     32
  #define PANEL_FONT_HUGE_PX     75
  #define PANEL_FONT_FIG_PX      50
  #if defined(PANEL_DSI1024)
    #define PANEL_NAME       "EK79007 1024x600 DSI (CrowPanel P4)"
    #define PANEL_SHORT      "EK79007 1024x600"
    #if defined(BOARD_P4_V1)
      #define PANEL_BOARD    "dsi1024p4_v1"
    #else
      #define PANEL_BOARD    "dsi1024p4"
    #endif
    #define PANEL_HOSTNAME   "wetterdisplay-p4"
  #else
    #define PANEL_NAME       "ST7262 1024x600 RGB"
    #define PANEL_SHORT      "ST7262 1024x600"
    #define PANEL_BOARD      "rgb1024"
    #define PANEL_HOSTNAME   "wetterdisplay-1024"
  #endif
  #define PIX_DIR            "/pix1024"
  #if defined(PANEL_DSI1024)
    #define PANEL_SLIDE_FRAMES   16     /* one a frame of the panel, 14 ms: 0.23 s */
  #else
    #define PANEL_SLIDE_FRAMES    8
  #endif
#endif

/*  The weather page's layout: with the arc of the sun (weather_arc.cpp), or on the small
 *  panel, which has no room for the arc, the days above four columns (weather_small.cpp). */
#define WX_ARC                    1
#define WX_SMALL                  2
#ifndef PANEL_WX_LAYOUT
  #if defined(PANEL_ILI9488)
    #define PANEL_WX_LAYOUT       WX_SMALL
  #else
    #define PANEL_WX_LAYOUT       WX_ARC
  #endif
#endif

/*  The weather painted behind the arc of the sun (weather_sky.h): in full on the P4, which has the
 *  memory (some 5 MB) and the computing power for it, and with SKY_LEAN 1 in half a megabyte, where
 *  the clouds stand still and only what falls, blows or flashes is drawn anew. SKY_IMG_* are the
 *  sizes of the pictures that tools/sky/make_skies.py makes. Not on the CrowPanel S3 at 80 MHz
 *  (rgb800e): its panel alone needs more of the PSRAM than 80 MHz has been shown to carry. */
#if defined(PANEL_DSI1024)
  #define PANEL_SKY               1
  #define SKY_IMG_W             755
  #define SKY_IMG_H             295
  #define SKY_TREE_H             95
  #define SKY_WIDE                1        /* as far to the right of the arc as to the left    */
#elif defined(PANEL_RGB800) && (!defined(BOARD_CROWPANEL7) || defined(CONFIG_SPIRAM_SPEED_120M))
  #define PANEL_SKY               1
  #define SKY_LEAN                1
  #define SKY_IMG_W             520
  #define SKY_IMG_H             236
  #define SKY_TREE_H             76
#else
  #define PANEL_SKY               0
#endif
#if !defined(SKY_WIDE)
  #define SKY_WIDE                0
#endif
#if !defined(SKY_LEAN)
  #define SKY_LEAN                0
#endif

/*  High byte first on the S3: the ILI9488's bus sends a pixel in that order, and the RGB
 *  boards' pin mapping expects it (panel_rgb.h). The P4's DSI reads plain words. */
#if defined(PANEL_DSI1024)
  #define PANEL_SWAPPED           0
#else
  #define PANEL_SWAPPED           1
#endif

#endif /* PANEL_GEOM_H */

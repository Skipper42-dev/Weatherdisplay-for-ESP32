/*======================================================================================
 *  The RGB boards — ST7262-class 16-bit RGB panel, ESP32-S3, through esp_lcd
 *
 *  Included by panel.cpp, and only there, for PANEL_RGB800 and PANEL_RGB1024. The two
 *  boards are
 *  the Waveshare ESP32-S3-Touch-LCD-5 (800 x 480) and -5B (1024 x 600): same MCU
 *  module (N16R8), same dumb RGB sink, same CH422G expander, same twenty GPIOs.
 *  Only the resolution and the blanking differ, so one class covers both.
 *
 *  A third board, the ESP32-S3-Touch-LCD-7C(-BOX), has an 800 x 480 panel too and
 *  is built as PANEL_RGB800 with BOARD_LCD_7C. What differs: G5 and G6 swap GPIO 8
 *  and 9 with the I2C bus, which moves to GPIO 47/48; the expander is Waveshare's
 *  own "IO EXTENSION" chip (io_ext.h) with the panel supply on one of its pins;
 *  and its 7" IPS glass needs a shorter line period than the 5" one, so it has its
 *  own timing below (and a higher refill rate, which its 120 MHz PSRAM carries).
 *  docs/LCD-7C_bring-up.md has the whole story. Everything else is shared.
 *
 *  A fourth, Elecrow's CrowPanel Advance 7" (hardware V1.3 - V1.5), is built as
 *  PANEL_RGB800 with BOARD_CROWPANEL7. Same N16R8 module as the -5, but every LCD
 *  pin is somewhere else, the I2C bus is on GPIO 15/16, the panel is driven by a
 *  Sitronix SC7277, and backlight and touch reset belong to an STC8H1K28 MCU
 *  (crow_stc.h) instead of an expander. The panel's reset is an RC on the board.
 *  Its timing below is a first guess against two limits that pull apart - see
 *  there - and has not been on the glass yet.
 *
 *  HOW THIS DIFFERS FROM THE ILI9488, WHICH IS THE WHOLE POINT
 *
 *  An RGB panel has no GRAM. The S3 scans a framebuffer out of PSRAM continuously,
 *  forever, and every pixel the firmware writes has to share that same PSRAM with
 *  the scanout. There is no "transfer finished" moment; the memory is live.
 *
 *  So the whole design is a PSRAM bandwidth budget, and the numbers that set it
 *  were measured on these boards, with the 32-byte data cache lines of the precompiled
 *  ESP-IDF:
 *
 *    * PSRAM delivers about 48 MB/s in total with the scanout running - under a
 *      third of the 160 MB/s the octal DDR bus signals at, because every cache line
 *      pays command, address and read latency (PSRAM_BENCH in main.cpp);
 *    * the scanout's share is fixed by the timing below, and 23.9 MB/s is the most
 *      it may take: clean on both 5" panels through radar decodes, page pushes and
 *      web requests. See "THE BUDGET" beside RGB_FREQ_WRITE. (The -7C's panel
 *      forces 25.6 MB/s; it has its own limit and runs its PSRAM at 120 MHz.)
 *    * a full-screen 8-bit indexed blit at 800 x 480 took 169 ms at -Os and 89 ms
 *      at -O2. The optimisation level was worth 1.9x on that loop and 3.1x on the
 *      PNG decode; platformio.ini says which one is in force.
 *
 *  WHY ESP-IDF'S RGB DRIVER, WITH BOUNCE BUFFERS
 *
 *  Without a bounce buffer the LCD DMA reads the framebuffer straight from PSRAM and has
 *  nothing to absorb a latency spike with; on these boards that gave a horizontally
 *  jittering picture as soon as the UI ran. So esp_lcd's RGB panel runs with
 *  bounce_buffer_size_px set: the DMA reads internal SRAM while the CPU stages the
 *  framebuffer into it (rgb_panel_begin() below).
 *
 *  Cache coherency needs nothing added: with bounce buffers the CPU does the framebuffer
 *  read during the refill, so it sees its own cache. The framebuffer is RGB565.
 *====================================================================================*/
#ifndef PANEL_RGB_H
#define PANEL_RGB_H

/*  Lines of framebuffer staged through internal SRAM per bounce buffer, or 0 for
 *  none. ESP-IDF allocates two of them.
 *
 *  TEN IS NOT A PREFERENCE, IT IS A MEASUREMENT. With 0 the picture jitters
 *  horizontally within seconds of the UI starting. The underlying cause is PSRAM
 *  latency: with no bounce buffer the LCD DMA reads the framebuffer directly, and a
 *  full-screen push — 1200 kB of writes plus 1200 kB of reads in 80 ms — stalls
 *  it long enough to underrun the scanout FIFO. With 20 the extra 32 kB of internal
 *  SRAM kept the first forecast fetch on the -7C from ever finishing.
 *
 *  What it costs:
 *
 *    * 2 x SCREEN_W x 10 px x 2 B of INTERNAL SRAM, the scarce kind: 40 kB at
 *      1024 wide, 32 kB at 800. mbedtls's record buffers are in PSRAM to make room
 *      for it - see tls_calloc() in main.cpp.
 *    * the refill is a memcpy the CPU performs in an interrupt and it never
 *      stops: about 24 MB/s at the timings below, a sizeable slice of core 1.
 *    * the refill ISR is not in internal RAM (CONFIG_LCD_RGB_ISR_IRAM_SAFE is off). The
 *      main environments run the code from PSRAM, and there a flash write does not
 *      disturb it. In the *_stock ones it runs from flash: any flash WRITE disables the
 *      cache on both cores, the refill stops for its duration, and the picture can stay
 *      shifted until the next restart (platformio.ini, above [idf]).
 *
 *  A bigger bounce buffer does not buy bandwidth: it lengthens the deadline and
 *  the amount due in equal measure, so the required RATE is unchanged. Lowering it
 *  to 5 would halve the SRAM and halve the latency slack; that is the experiment to
 *  run if the SRAM is ever needed badly enough. Setting it to 0 is not. */
#define RGB_BOUNCE_LINES  10

/*  ESP-IDF requires the frame to divide evenly into bounce buffers. Both panels do
 *  at ten lines — 614400/10240 = 60 and 384000/8000 = 48 — but the check is here
 *  because getting it wrong makes esp_lcd_new_rgb_panel() fail at runtime with an
 *  argument error and a blank screen, which is a poor way to learn it. */
#if RGB_BOUNCE_LINES > 0
#if ((SCREEN_W * SCREEN_H) % (SCREEN_W * RGB_BOUNCE_LINES)) != 0
#error "SCREEN_H must be a whole multiple of RGB_BOUNCE_LINES: ESP-IDF requires the \
frame to divide evenly into bounce buffers, or esp_lcd_new_rgb_panel() refuses the \
configuration and nothing is displayed."
#endif
#endif

#include <Wire.h>
#include <sdkconfig.h>      /* CONFIG_SPIRAM_SPEED_120M, for the refill limit */
#if defined(BOARD_LCD_7C)
#include "io_ext.h"
#elif defined(BOARD_CROWPANEL7)
#include "crow_stc.h"
#else
#include "ch422g.h"
#endif
/*  panel_report() logs through the ring; included here rather than depending on
 *  the order of the includes in ui.cpp. */
#include "logring.h"

#if !__has_include(<esp_lcd_panel_rgb.h>)
#error "esp_lcd_panel_rgb.h is missing: the RGB boards are driven through ESP-IDF's RGB \
panel driver. Check that the board is an ESP32-S3 and that the platform brings ESP-IDF 5 \
or later."
#endif

/*  ESP-IDF's own RGB panel driver (rgb_panel_begin() below). */
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_panel_ops.h>
#include <esp_idf_version.h>

/*----- RGB565 data lines ------------------------------------------------------------
 *  Confirmed against Waveshare's waveshare_lcd_port.h and then on the hardware.
 *  Five blue, six green, five red — the low bits of each channel are not wired,
 *  which is what makes it 16-bit rather than 24.
 *
 *  rgb_panel_begin() lists them in RGB565 bit order: five blue, six green, five red. Do
 *  not reorder that list to match the schematic's channel names; the mapping below is
 *  already the translation. */
#if defined(BOARD_CROWPANEL7)
/*  The CrowPanel: Elecrow's LovyanGFX_Driver.h for V1.3 - V1.5 (pin_d0..d15), checked
 *  against the net names of the V1.5 schematic (IO21_B3 ... IO46_R7, IO39_CLK_DCLK,
 *  IO40_HSYNC, IO41_VSYNC, IO42_DE), 10 Dec 2026. Their comments count the RGB565
 *  bits (B0..B4); the names here count the panel's eight-bit channels, as above. */
#define RGB_PIN_B3   21
#define RGB_PIN_B4   47
#define RGB_PIN_B5   48
#define RGB_PIN_B6   45
#define RGB_PIN_B7   38
#define RGB_PIN_G2    9
#define RGB_PIN_G3   10
#define RGB_PIN_G4   11
#define RGB_PIN_G5   12
#define RGB_PIN_G6   13
#define RGB_PIN_G7   14
#define RGB_PIN_R3    7
#define RGB_PIN_R4   17
#define RGB_PIN_R5   18
#define RGB_PIN_R6    3
#define RGB_PIN_R7   46

#define RGB_PIN_VSYNC  41
#define RGB_PIN_HSYNC  40
#define RGB_PIN_DE     42
#define RGB_PIN_PCLK   39
#else
#define RGB_PIN_B3   14
#define RGB_PIN_B4   38
#define RGB_PIN_B5   18
#define RGB_PIN_B6   17
#define RGB_PIN_B7   10
#define RGB_PIN_G2   39
#define RGB_PIN_G3    0
#define RGB_PIN_G4   45
#if defined(BOARD_LCD_7C)
/*  The -7C has G5/G6 on GPIO 9/8, where the -5 has its I2C bus (docs.waveshare.com
 *  pin table, and Waveshare's rgb_lcd_port.h for this board). */
#define RGB_PIN_G5    9
#define RGB_PIN_G6    8
#else
#define RGB_PIN_G5   48
#define RGB_PIN_G6   47
#endif
#define RGB_PIN_G7   21
#define RGB_PIN_R3    1
#define RGB_PIN_R4    2
#define RGB_PIN_R5   42
#define RGB_PIN_R6   41
#define RGB_PIN_R7   40

#define RGB_PIN_VSYNC   3
#define RGB_PIN_HSYNC  46
#define RGB_PIN_DE      5
#define RGB_PIN_PCLK    7
#endif /* BOARD_CROWPANEL7 */

/*----- I2C: CH422G, GT911 and the BME280, all on one bus ----------------------------
 *  GPIO 41 and 42, where the BME280 sat on the ILI9488 board, are R6 and R5 here.
 *  The sensor moves onto this bus; there is no address clash (BME280 0x76/0x77,
 *  CH422G 0x24/0x38, GT911 0x14/0x5D) and every access is on ui_task, so the bus
 *  has exactly one user at a time. */
#if defined(BOARD_LCD_7C)
/*  On the -7C the bus also carries the RTC (PCF85063A, 0x51), the battery gauge
 *  (BQ27220, 0x55) and the audio codecs - no address clashes with the above. */
#define RGB_PIN_I2C_SDA   47
#define RGB_PIN_I2C_SCL   48
#elif defined(BOARD_CROWPANEL7)
/*  The CrowPanel's bus carries the STC board MCU (0x30), the GT911 (0x5D) and the
 *  RTC (PCF8563, 0x51); the BME280 goes on the I2C socket J13 beside them. Its
 *  speed may drop to 100 kHz if the STC wants it (crow_stc.h). */
#define RGB_PIN_I2C_SDA   15
#define RGB_PIN_I2C_SCL   16
#else
#define RGB_PIN_I2C_SDA    8
#define RGB_PIN_I2C_SCL    9
#endif
#define RGB_I2C_FREQ  400000

#define BME_I2C_PORT       0
#define BME_I2C_SDA        RGB_PIN_I2C_SDA
#define BME_I2C_SCL        RGB_PIN_I2C_SCL

/*  Touch interrupt. Also the pin whose level at the rising edge of TP_RST selects
 *  the GT911's I2C address: low gives 0x5D, which is what panel_pre_init() forces. */
#if defined(BOARD_CROWPANEL7)
#define TOUCH_PIN_INT      1          /* IO1_TP_INT in the V1.5 schematic */
#else
#define TOUCH_PIN_INT      4
#endif

/*----- timing -----------------------------------------------------------------------
 *  esp_lcd takes these as uint16_t, so the vendor's 145 and 170 for the 1024 x 600
 *  panel go in as they are.
 *
 *  THE BUDGET
 *
 *  The refill ISR must copy pixels out of PSRAM as fast as the panel consumes them,
 *  and a line of TIME includes the horizontal blanking while a line of DATA does
 *  not. So the rate it has to sustain is
 *
 *      refill = SCREEN_W * 2 bytes * pclk / RGB_TOTAL_W
 *
 *  and there are two knobs: the pixel clock and the line length. Measured:
 *
 *      1024 x 600, 21 MHz, 1369 total    31.4 MB/s   lines flicker on an idle panel
 *       800 x 480, 16 MHz,  820 total    31.2 MB/s   the same (Waveshare's own 4/8/8)
 *       800 x 480, 16 MHz,  900 total    28.4 MB/s   clean when idle; any web request
 *                                                    shifts the frame a few pixels up
 *                                                    and jitters the top third
 *       800 x 480, 16 MHz,  980 total    26.1 MB/s   idle not judged; after a web request
 *                                                    horizontal lines and the picture
 *                                                    shifted vertically, worse with the
 *                                                    radar image loaded
 *      1024 x 600, 16 MHz, 1369 total    23.9 MB/s   clean under load, 18 Hz
 *       800 x 480, 16 MHz, 1070 total    23.9 MB/s   clean under load, 30 Hz
 *
 *  "Under load" is radar decodes (18.5 MB/s of PSRAM writes each), full-screen
 *  pushes, and the web server streaming a radar image. PSRAM delivers about 48 MB/s
 *  in total, so 23.9 leaves room, and 26.1 and 28.4 do not: the limit lies between
 *  23.9 and 26.1, and nothing in between has been tried. RGB_REFILL_MAX_KBPS below
 *  turns that into a compile error.
 *
 *  The 28.4 MB/s row is the trap: flawless on an idle panel, and the disturbance shows
 *  up only when something else is using PSRAM. If the picture ever shifts or jitters
 *  when the device is busy, come here first. Restarting the scanout or the panel does not
 *  cure it; both were tried.
 *
 *  THE CLOCK IS THE PANEL'S, NOT OURS. Both panels want 16 MHz; the 800 panel was
 *  tried at 12 MHz to meet the budget and showed plain white. A panel tolerates a
 *  wide range of porch lengths, since they only stretch the line, but not a clock
 *  outside its range. So the budget is met with blanking, at the cost of refresh
 *  rate. Nothing on this display moves fast enough to mind, and the backlight is a
 *  plain on/off line, so there is no PWM for a low refresh to beat against.
 *
 *  ALL OF THE 800 PANEL'S EXTRA BLANKING IS IN THE FRONT PORCH (8 / 32 / 230). A first
 *  attempt at a 1070-pclk line split it 30 / 30 / 210 and showed a slight background
 *  flicker; this split does not. A long back porch delays the active data relative
 *  to HSYNC; a long front porch is idle time after the line. Keep the pulse and back
 *  porch short and spend the slack on the front.
 *
 *  Vertical timing does not enter the refill rate at all, only the refresh rate, so
 *  both panels keep the vendor's figures there.
 *
 *  The only way to a higher refresh is more PSRAM throughput. The main environments
 *  already use 64-byte data cache lines ([xip] in platformio.ini), which amortise the
 *  per-line overhead over twice the payload; the table above was made without. The other
 *  lever is PSRAM at 120 MHz, as on the -7C. PSRAM_BENCH in main.cpp measures what there
 *  is. */
#if defined(BOARD_CROWPANEL7)
  /*  The CrowPanel's panel, driven by a Sitronix SC7277. Its datasheet (V1.0, table
   *  7.2.4, in Elecrow's repository) asks for DCLK 23 - 27 MHz, a line of 808 - 848
   *  clocks (30 - 37 us) and 496 - 528 lines, about 50 - 60 Hz, and notes that "the
   *  minimum blanking time depends on the GIP timing of the panel". Elecrow's examples
   *  run 16 - 21 MHz with 820 clocks (51 - 39 us).
   *
   *  MEASURED on the board (17 Dec 2026, PSRAM 120 MHz, line 872 clocks, the pixel
   *  clock switched at runtime and judged by eye):
   *      65.4 us  13.3 MHz   the bottom third jumps and its lines shift, the top two
   *                          thirds stay steady - at power-on and after switching back
   *      59.9 us  14.5 MHz   steady
   *      54.5 us  16.0 MHz   steady
   *      43.6 us  20.0 MHz   steady, also with a radar round decoding, two radar-image
   *                          downloads and page changes at the same time (4 min)
   *  So the line period has a limit between 60 and 65 us, at room temperature. Why the
   *  failure starts part-way down is not known for certain; the likely reason is that
   *  the rows are switched by a gate shift register on the glass (GIP), whose pulse
   *  weakens from stage to stage when a line lasts too long. A warm panel may give up
   *  sooner, which is why this keeps well clear of the limit.
   *
   *  Chosen: 17.78 MHz, 872 clocks = 49.1 us, 40.8 Hz - 18 % below the longest line
   *  seen steady, and 32.6 MB/s of refill, 11 % below the 36.7 MB/s seen clean under
   *  load. That needs the PSRAM at 120 MHz (rgb800e_120M); see RGB_REFILL_MAX_KBPS.
   *  esp_lcd divides the 160 MHz source by 4.5 for twice the pixel clock, so every
   *  pixel clock lasts exactly 9 source cycles; only its duty cycle is 4:5. The -7C's
   *  13.33 MHz pair (65.4 us), with which this board was first built, is the failing
   *  row above. */
  #define RGB_FREQ_WRITE     17777778
  #define RGB_HSYNC_FRONT          60
  #define RGB_HSYNC_PULSE           4
  #define RGB_HSYNC_BACK            8
  #define RGB_VSYNC_PULSE           4
  #define RGB_VSYNC_BACK            8
  #define RGB_VSYNC_FRONT           8
#elif defined(BOARD_LCD_7C)
  /*  The -7C's 7" IPS panel. What it needs is a LINE PERIOD (line length divided
   *  by the pixel clock) of at most ~66 us - a line rate above ~15.2 kHz. Longer,
   *  and it shows a picture for a moment, then decides there is no valid signal
   *  and runs its colour-cycling self test (white if it was just reset). Measured
   *  on the board at power-on, after 2.6 s powered without a clock as the app
   *  starts it (bare esp_lcd test, this bus):
   *      51.3 us  16 MHz / 820   ok        65.4 us  13.3 MHz / 872   ok
   *      53.8 us  16 MHz / 860   ok        65.5 us  14.5 MHz / 952   ok
   *      59.5 us  16 MHz / 952   ok        66.9 us  13.3 MHz / 892   SELF TEST
   *      61.5 us  13.3 MHz / 820 ok        66.9 us  16 MHz / 1070    SELF TEST
   *                                        68.3 us  12 MHz / 820     SELF TEST
   *  The 5" board's 1070-clock line is exactly the 66.9 us case, and Waveshare's
   *  12 MHz Arduino example the 68.3 us one. Sync polarity, the power-up order and
   *  the reset sequence made no difference.
   *
   *  The refill per line is 1600 bytes whatever the clock, so the panel's limit
   *  sets a FLOOR on the refill rate: 1600 B / 65.5 us = 24.4 MB/s, right at the
   *  5" board's proven 23.9 - 24.5. Sitting on both edges at once is not an option,
   *  and losing the panel is worse than a rare one-frame shift (esp_lcd resyncs at
   *  every VSYNC), so the margin goes to the panel: 16 MHz, line 1000 = 62.5 us,
   *  5% inside its limit, between two measured good points; 25.6 MB/s, 32 Hz.
   *  The -7C has its own refill limit (RGB_REFILL_MAX_KBPS) for this. */
  #define RGB_FREQ_WRITE     16000000
  #define RGB_HSYNC_PULSE           4
  #define RGB_HSYNC_BACK            8
  #define RGB_HSYNC_FRONT         188
  #define RGB_VSYNC_PULSE           4
  #define RGB_VSYNC_BACK            8
  #define RGB_VSYNC_FRONT           8
#elif defined(PANEL_RGB1024)
  #define RGB_FREQ_WRITE     16000000
  #define RGB_HSYNC_PULSE          30
  #define RGB_HSYNC_BACK          145
  #define RGB_HSYNC_FRONT         170
  #define RGB_VSYNC_PULSE           2
  #define RGB_VSYNC_BACK           23
  #define RGB_VSYNC_FRONT          12
#elif defined(PANEL_RGB800)
  #define RGB_FREQ_WRITE     16000000
  /*  Total horizontal blanking, in pixel clocks: the one number to change, with the
   *  front porch derived from it. 270 gives the 1070-pclk line in the table above.
   *  100 is the trap described there, and 180 (26.1 MB/s, 32.7 Hz) was tried for the
   *  higher refresh rate and fails the same way under web load. Anything shorter than 270 has
   *  to be judged with the status page open and the radar image reloading, not on
   *  an idle panel - and has to get past RGB_REFILL_MAX_KBPS below first. */
  #define RGB_800_HBLANK          270
  #if RGB_800_HBLANK < 48
    #error "RGB_800_HBLANK must be at least 48: the pulse and back porch take 40 of it, \
and a front porch of zero is not a timing any panel accepts"
  #endif
  #define RGB_HSYNC_PULSE           8
  #define RGB_HSYNC_BACK           32
  #define RGB_HSYNC_FRONT         (RGB_800_HBLANK - 40)
  #define RGB_VSYNC_PULSE           4
  #define RGB_VSYNC_BACK            8
  #define RGB_VSYNC_FRONT           8
#else
  #error "panel_rgb.h: no RGB panel selected, so there is no timing to pick"
#endif

/*  Sync polarity: the level HSYNC and VSYNC rest at. The 5"
 *  boards run their ST7262 in DE mode, where the sync lines are not looked at, so
 *  the 0 (idle low) they have always had never mattered. Waveshare's code for the
 *  -7C leaves esp_lcd's hsync_idle_low / vsync_idle_low at 0, i.e. idle HIGH with
 *  low-going pulses, and that is copied here for that board only - although the
 *  -7C panel, in DE mode as well, was measured to accept either level. Elecrow's
 *  code for the CrowPanel has both idle low, as here. */
#if defined(BOARD_LCD_7C)
  #define RGB_SYNC_IDLE_HIGH  1
#else
  #define RGB_SYNC_IDLE_HIGH  0
#endif

/*  The frame rate those numbers imply, for the log to compare against the VSYNC
 *  count. Integer arithmetic on purpose — it is a sanity figure, not a spec. */
#define RGB_TOTAL_W   (SCREEN_W + RGB_HSYNC_PULSE + RGB_HSYNC_BACK + RGB_HSYNC_FRONT)
#define RGB_TOTAL_H   (SCREEN_H + RGB_VSYNC_PULSE + RGB_VSYNC_BACK + RGB_VSYNC_FRONT)
#define RGB_EXPECT_FPS (RGB_FREQ_WRITE / (RGB_TOTAL_W * RGB_TOTAL_H))

/*  What the refill has to sustain, in kB/s, and the most it may: see THE BUDGET
 *  above. 24500 is 23.9 MB/s, the highest rate proven clean under load, with a
 *  little rounding room; the next rate tried, 26.1 MB/s, already fails. Raise it
 *  only against a measurement taken with the web server busy - an idle panel runs
 *  happily well above it and proves nothing. */
#define RGB_REFILL_KBPS      (SCREEN_W * 2 * (RGB_FREQ_WRITE / 1000) / RGB_TOTAL_W)
#if defined(BOARD_LCD_7C)
  /*  The -7C panel forces at least 24.4 MB/s (see its timing); 25.6 is what it
   *  runs at. Clean with the radar running and the status page open, with the PSRAM at
   *  120 MHz (rgb800c); at 80 MHz (rgb800c_80) this is the first place to look if the
   *  picture shifts or jitters. */
  #define RGB_REFILL_MAX_KBPS  26000
#elif defined(BOARD_CROWPANEL7)
  /*  The CrowPanel's panel forces at least ~27 MB/s (its line may not be much longer
   *  than 60 us, see its timing); 32.6 is what it runs at. With the PSRAM at 120 MHz,
   *  36.7 MB/s stayed clean under load on 17 Dec 2026. At 80 MHz (rgb800e) the -5
   *  showed the limit below 26.1 MB/s, so there it is a guess: it builds, with a
   *  warning, as the fallback for a module that will not start at 120 MHz. */
  #if defined(CONFIG_SPIRAM_SPEED_120M)
    #define RGB_REFILL_MAX_KBPS  37000
  #else
    #warning "CrowPanel with PSRAM at 80 MHz: its panel needs 32.6 MB/s of refill, above \
the 24.5 MB/s proven clean at that speed - use rgb800e_120M, or judge it under load"
    #define RGB_REFILL_MAX_KBPS  33000
  #endif
#else
  #define RGB_REFILL_MAX_KBPS  24500
#endif
#if RGB_REFILL_KBPS > RGB_REFILL_MAX_KBPS
#error "The bounce-buffer refill would need more than RGB_REFILL_MAX_KBPS of PSRAM \
bandwidth (SCREEN_W * 2 * pclk / RGB_TOTAL_W). Above that the picture is clean on an \
idle panel and shifts or jitters whenever anything else uses PSRAM. Lengthen the \
line (more horizontal blanking) rather than lowering the pixel clock."
#endif

/*======================================================================================
 *  The RGB panel through ESP-IDF's esp_lcd driver
 *
 *  One framebuffer in PSRAM, which the LCD peripheral scans out continuously; bounce
 *  buffers in internal SRAM between the two (RGB_BOUNCE_LINES, above). ui.cpp's page
 *  buffers are copied into it by panel_push() and panel_blit() (panel.cpp).
 *====================================================================================*/
/*  Written by rgb_panel_begin(), read by panel_report(). */
static esp_err_t              _rgb_bus_err = ESP_OK;
static esp_lcd_panel_handle_t rgb_panel    = nullptr;
static uint16_t              *rgb_fb       = nullptr;

static bool rgb_panel_begin(void)
{
  esp_lcd_rgb_panel_config_t cfg = {};

  cfg.clk_src        = LCD_CLK_SRC_DEFAULT;
  cfg.data_width     = 16;                    /* RGB565 across sixteen lines */
#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(6, 0, 0)
  cfg.bits_per_pixel = 16;
#endif
  /*  ESP-IDF 6 removed bits_per_pixel; the framebuffer depth now comes from
   *  in_color_format. Left at zero it follows data_width (16 -> RGB565), as in
   *  Espressif's own RGB examples, so nothing needs setting on either IDF. */
  cfg.num_fbs        = 1;                     /* one buffer; the UI composes in its
                                               * page buffers and copies, so a second
                                               * would cost 1200 kB for nothing */
  /*  0 is how esp_lcd is told "no bounce buffer"; spelled out so the intent
   *  is visible rather than implied by the arithmetic. */
  cfg.bounce_buffer_size_px = (RGB_BOUNCE_LINES > 0)
                              ? (size_t)SCREEN_W * RGB_BOUNCE_LINES : 0;

  /*  ESP-IDF 6 types these as gpio_num_t (int before). The casts compile on
   *  both versions. */
  cfg.hsync_gpio_num = (gpio_num_t)RGB_PIN_HSYNC;
  cfg.vsync_gpio_num = (gpio_num_t)RGB_PIN_VSYNC;
  cfg.de_gpio_num    = (gpio_num_t)RGB_PIN_DE;
  cfg.pclk_gpio_num  = (gpio_num_t)RGB_PIN_PCLK;
  cfg.disp_gpio_num  = GPIO_NUM_NC;           /* backlight is on the expander */

  /*  ROTATED BY EIGHT, AND THIS IS NOT A TYPO.
   *
   *  The page buffers hold each RGB565 word with its HIGH byte first - LVGL renders in
   *  LV_COLOR_FORMAT_RGB565_SWAPPED - so a 16-bit little-endian read of the framebuffer
   *  returns the two halves the wrong way round: bits 0..7 carry RRRRRGGG
   *  where the panel wants BBBBB and the bottom of G. The correction is in the pin
   *  mapping rather than in the pixels: in RGB565 bit order (d0 the least significant
   *  blue bit, d15 the most significant red one) signal n gets pin d[(n + 8) & 15], a
   *  rotation by eight.
   *
   *  Without it the panel is perfectly stable and perfectly wrong - pure red
   *  0xF800 arrives as 0x00F8 and displays as a pale blue-green. */
  static const int8_t d[16] = {
    RGB_PIN_B3, RGB_PIN_B4, RGB_PIN_B5, RGB_PIN_B6, RGB_PIN_B7,               /* B0..B4 */
    RGB_PIN_G2, RGB_PIN_G3, RGB_PIN_G4, RGB_PIN_G5, RGB_PIN_G6, RGB_PIN_G7,   /* G0..G5 */
    RGB_PIN_R3, RGB_PIN_R4, RGB_PIN_R5, RGB_PIN_R6, RGB_PIN_R7,               /* R0..R4 */
  };
  for (int i = 0; i < 16; i++) {
    cfg.data_gpio_nums[i] = (gpio_num_t)d[(i + 8) & 15];
  }

  cfg.timings.pclk_hz           = RGB_FREQ_WRITE;
  cfg.timings.h_res             = SCREEN_W;
  cfg.timings.v_res             = SCREEN_H;
  cfg.timings.hsync_pulse_width = RGB_HSYNC_PULSE;
  cfg.timings.hsync_back_porch  = RGB_HSYNC_BACK;
  cfg.timings.hsync_front_porch = RGB_HSYNC_FRONT;
  cfg.timings.vsync_pulse_width = RGB_VSYNC_PULSE;
  cfg.timings.vsync_back_porch  = RGB_VSYNC_BACK;
  cfg.timings.vsync_front_porch = RGB_VSYNC_FRONT;
  cfg.timings.flags.pclk_active_neg = 1;      /* data latched on the falling edge */
  cfg.timings.flags.hsync_idle_low  = RGB_SYNC_IDLE_HIGH ? 0 : 1;
  cfg.timings.flags.vsync_idle_low  = RGB_SYNC_IDLE_HIGH ? 0 : 1;
  cfg.timings.flags.de_idle_high    = 0;

  cfg.flags.fb_in_psram = true;               /* 1200 kB has nowhere else to go */

  _rgb_bus_err = esp_lcd_new_rgb_panel(&cfg, &rgb_panel);
  if (_rgb_bus_err != ESP_OK) return false;
  _rgb_bus_err = esp_lcd_panel_reset(rgb_panel);
  if (_rgb_bus_err != ESP_OK) return false;
  _rgb_bus_err = esp_lcd_panel_init(rgb_panel);
  if (_rgb_bus_err != ESP_OK) return false;

  /*  The framebuffer the scanout reads - through the bounce buffers, which the CPU
   *  refills, so it sees the CPU's own cache and needs no write-back after a copy. */
  _rgb_bus_err = esp_lcd_rgb_panel_get_frame_buffer(rgb_panel, 1, (void **)&rgb_fb);
  return (_rgb_bus_err == ESP_OK) && (rgb_fb != nullptr);
}

#include "gt911.h"

/*----- the hooks panel.h promises --------------------------------------------------*/

/*  State the probe leaves behind for panel_report() to print once the log is up.
 *  setup() calls panel_pre_init() before anything can be printed usefully, so the
 *  findings are stashed rather than logged here. */
static bool  panel_expander_ok = false;   /* the expander or board MCU answered     */
static bool  panel_touch_ok  = false;
static char  panel_touch_id[8] = { 0 };

/*  Everything that has to happen before panel_begin().
 *
 *  Three things hang on this, and all three fail silently if it is skipped:
 *
 *    1. LCD_RST is on the expander, not a GPIO, so esp_lcd cannot release it.
 *       Held in reset, the panel takes the RGB timing and shows nothing — which
 *       looks exactly like a wrong pin map.
 *    2. the GT911's I2C address is latched from INT on the rising edge of TP_RST.
 *       Driving INT low across the pulse is what makes it 0x5D every time instead
 *       of whatever the power-up race picked.
 *    3. the backlight stays off until the first frame is in the framebuffer, so
 *       boot does not flash a screenful of uninitialised PSRAM.
 */
#if defined(BOARD_CROWPANEL7)
/*  The CrowPanel follows Elecrow's own start-up instead (lesson-03/05 for V1.3 -
 *  V1.5): the panel needs nothing (its reset is an RC), the STC switches the
 *  backlight, and the touch is reset only if it does not answer - Elecrow sends
 *  command 250 and pulls INT (GPIO 1) low for 120 ms, then waits 100 ms. INT is
 *  pulled low here BEFORE the command, so that the GT911 sees it low at the end of
 *  its reset and takes 0x5D. Elecrow retries without a limit; three tries here, and
 *  the boot log says how many were needed. */
#define CROW_TOUCH_TRIES  3
static uint8_t panel_touch_resets = 0;

void panel_pre_init(void)
{
  Wire.begin(RGB_PIN_I2C_SDA, RGB_PIN_I2C_SCL, RGB_I2C_FREQ);
  panel_expander_ok = stc_begin(RGB_I2C_FREQ / 1000);   /* also: backlight off */

  panel_touch_ok = gt911_begin(panel_touch_id, sizeof(panel_touch_id));
  while (!panel_touch_ok && panel_touch_resets < CROW_TOUCH_TRIES) {
    panel_touch_resets++;
    pinMode(TOUCH_PIN_INT, OUTPUT);
    digitalWrite(TOUCH_PIN_INT, LOW);
    stc_cmd(STC_TOUCH_RESET);
    delay(120);
    gpio_reset_pin((gpio_num_t)TOUCH_PIN_INT);       /* see the note below */
    pinMode(TOUCH_PIN_INT, INPUT);
    delay(100);
    panel_touch_ok = gt911_begin(panel_touch_id, sizeof(panel_touch_id));
  }
}
#else
void panel_pre_init(void)
{
  Wire.begin(RGB_PIN_I2C_SDA, RGB_PIN_I2C_SCL, RGB_I2C_FREQ);

#if defined(BOARD_LCD_7C)
  panel_expander_ok = iox_begin();         /* panel stays off and in reset */
#else
  panel_expander_ok = ch422g_begin();
#endif

  /*  INT low across the reset, then handed back as an input. The GT911 drives it
   *  as an output afterwards to signal a new sample, so it must not be left as a
   *  push-pull output here. */
#if TOUCH_PIN_INT >= 0
  pinMode(TOUCH_PIN_INT, OUTPUT);
  digitalWrite(TOUCH_PIN_INT, LOW);
#endif

#if defined(BOARD_LCD_7C)
  iox_reset_pulse();
#else
  ch422g_reset_pulse();
#endif

#if TOUCH_PIN_INT >= 0
  /*  gpio_reset_pin() first. ESP-IDF 6 reserves a pin once it is used as an
   *  output and warns "conflict found for GPIO[n]" when it is configured as an
   *  input again; its source says a later version may skip such a pin instead,
   *  which would leave INT driven low and the touch dead. Resetting the pin
   *  releases the reservation, so the input configuration is a clean one. */
  gpio_reset_pin((gpio_num_t)TOUCH_PIN_INT);
  pinMode(TOUCH_PIN_INT, INPUT);
#endif

  panel_touch_ok = gt911_begin(panel_touch_id, sizeof(panel_touch_id));
}
#endif /* BOARD_CROWPANEL7 */

/*  After panel_begin(), with the RGB clock running. On the 7C the panel only gets its
 *  supply and leaves reset here (the conservative order; see io_ext.h).
 *  The CH422G boards release their panel in panel_pre_init() and need nothing. */
#if defined(BOARD_LCD_7C)
/*  Expander pin levels before and after the panel is released, for the boot log. */
static uint32_t panel_iox_in_pre  = 0xFFFFFFFFu;
static uint32_t panel_iox_in_post = 0xFFFFFFFFu;
#endif

void panel_power_on(void)
{
#if defined(BOARD_LCD_7C)
  panel_iox_in_pre = iox_read_in();
  iox_panel_power_on();
  panel_iox_in_post = iox_read_in();
#endif
}

void panel_backlight(bool on)
{
#if defined(BOARD_LCD_7C)
  iox_set_bits(IOX_LCD_BL, on);
#elif defined(BOARD_CROWPANEL7)
  stc_backlight(on);
#else
  ch422g_set_bits(CH422G_LCD_BL, on);
#endif
}

/*  One point from the GT911. The panel is natively landscape and the controller
 *  reports in panel pixels, so there is no rotation to undo.
 *
 *  INT is deliberately not used as a gate, even though it is wired. The GT911
 *  pulses that line rather than holding it, so a sample can be ready with the line
 *  already back high — gating on it drops touches. Its real job on this board is
 *  selecting the I2C address during reset, which panel_pre_init() uses it for.
 *
 *  Polling the status register instead costs a two-register I2C exchange, about
 *  100 us at 400 kHz, every UI_POLL_MS (5 ms behind a moving sky): half a percent of one
 *  core, up to two, for a reading that is never missed. */
bool panel_touch(int32_t *x, int32_t *y)
{
  return gt911_read(x, y);
}

/*  Confirms the touch controller is answering, for the boot screen's progress row.
 *
 *  panel_pre_init() already probed it — it had to, because the reset pulse that
 *  latches the I2C address happens there — so this normally just reports what that
 *  found. The retry is for the case where the GT911 was still powering up: it is
 *  specified at up to 100 ms after reset and the pulse only waits 60.
 *
 *  The ILI9488 build does the opposite and re-runs its FT6236's start-up up to twenty
 *  times, because there this is the first time the controller is asked, and it is usually
 *  not ready yet. */
bool panel_touch_begin(void)
{
  if (!panel_touch_ok) {
    for (int i = 0; i < 10 && !panel_touch_ok; i++) {
      delay(20);
      panel_touch_ok = gt911_begin(panel_touch_id, sizeof(panel_touch_id));
    }
  }
  return panel_touch_ok;
}

/*  What the pre-init probe found, printed once the serial log is usable. The three
 *  lines here are the ones to read first on a board that shows nothing. */
void panel_report(void)
{
#if defined(BOARD_LCD_7C)
  Log.printf("IO EXTENSION at 0x%02X: %s\n", IOX_ADDR,
             panel_expander_ok ? "ok" : "NO RESPONSE - wrong I2C pins, or not this board");
#elif defined(BOARD_CROWPANEL7)
  if (panel_expander_ok)
    Log.printf("Board MCU (STC) at 0x%02X: ok, I2C %u kHz\n", STC_ADDR, (unsigned)stc_bus_khz);
  else
    Log.printf("Board MCU (STC) at 0x%02X: NO RESPONSE - no backlight; wrong I2C pins, "
               "or not this board\n", STC_ADDR);
  Log.printf("GT911 touch resets needed: %u of %u\n",
             (unsigned)panel_touch_resets, (unsigned)CROW_TOUCH_TRIES);
#else
  Log.printf("CH422G at 0x%02X: %s\n", CH422G_REG_MODE,
             panel_expander_ok ? "ok" : "NO RESPONSE - wrong I2C pins, or not this board");
#endif
  if (panel_touch_ok) {
    Log.printf("GT911 at 0x%02X, id \"%s\", INT on GPIO %d\n",
               (unsigned)gt911_addr, panel_touch_id, (int)TOUCH_PIN_INT);
  }
  else {
    Log.println("GT911: no response at 0x5D or 0x14 - touch will not work");
  }
  /*  Whether the bus came up. A failure here is the difference between a blank
   *  panel and a working one, so it gets a line rather than a silent false. */
  if (_rgb_bus_err == ESP_OK) {
#if RGB_BOUNCE_LINES > 0
    Log.printf("RGB bus: esp_lcd, 1 framebuffer in PSRAM, bounce %d lines "
               "(2 x %u kB of INTERNAL SRAM)\n",
               RGB_BOUNCE_LINES,
               (unsigned)(SCREEN_W * RGB_BOUNCE_LINES * 2 / 1024));
#else
    Log.println("RGB bus: esp_lcd, 1 framebuffer in PSRAM, no bounce buffer "
                "(the DMA reads PSRAM directly; set RGB_BOUNCE_LINES if it jitters)");
#endif
  }
  else {
    Log.printf("RGB bus: esp_lcd FAILED, error 0x%x - the panel will stay blank\n",
               (unsigned)_rgb_bus_err);
  }
  Log.printf("RGB panel: %s, %d x %d, pclk %u MHz, total %d x %d -> ~%u Hz\n",
             PANEL_NAME, SCREEN_W, SCREEN_H, (unsigned)(RGB_FREQ_WRITE / 1000000),
             RGB_TOTAL_W, RGB_TOTAL_H, (unsigned)RGB_EXPECT_FPS);
#if defined(BOARD_LCD_7C)
  Log.printf("Panel EXIO levels 0x%04X before panel release, 0x%04X after "
             "(bit0 LCD_RST, bit2 DISP, bit5 LCD_VDD_EN; now 0x%04X)\n",
             (unsigned)panel_iox_in_pre, (unsigned)panel_iox_in_post,
             (unsigned)iox_read_in());
#endif
  /*  The figure the whole timing is chosen for; see THE BUDGET. */
  Log.printf("RGB refill: %u kB/s of PSRAM reads needed, %u allowed\n",
             (unsigned)RGB_REFILL_KBPS, (unsigned)RGB_REFILL_MAX_KBPS);
}

#endif /* PANEL_RGB_H */

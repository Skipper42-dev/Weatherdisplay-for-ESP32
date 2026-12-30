/*======================================================================================
 *  The MIPI DSI boards - Elecrow CrowPanel Advanced 7" and 9", ESP32-P4, 1024 x 600
 *
 *  Included by panel.cpp, and only there, when PANEL_DSI1024 is defined.
 *
 *  On the glass since 23 Dec 2026 on the 7", board V1.3, and since 30 Dec, unchanged, on the
 *  9", board V1.2. Pins are read from Elecrow's examples and
 *  the hardware guide of board V1.2 (docs/P4_PORT_PLAN.md has the sources and what was
 *  measured); the display part is the same for V1.0, V1.2 and V2.0 there. The timing is the
 *  panel's datasheet's.
 *
 *  The panel (EK79007) has no memory of its own: the DSI peripheral sends it a framebuffer
 *  in PSRAM over and over, fed by DMA. That is less delicate than on the S3's RGB boards -
 *  PSRAM is 200 MHz wide by 16 lines and on a bus of its own, flash writes do not touch it,
 *  and no interrupt has to copy pixels - so there are no bounce buffers and no budget here.
 *  The scanout reads 77 MB/s.
 *
 *  There are two of those framebuffers, 1.2 MB each: a page change and every frame of a slide is
 *  composed in the one that is not on the glass, and the scanout goes over to it between two
 *  frames (dsi_flip()). With one, the edge of the copy ran visibly down a moving picture.
 *
 *  Its start sequence is from Espressif's driver esp_lcd_ek79007 (esp-iot-solution):
 *  Copyright 2023-2024 Espressif Systems (Shanghai) CO LTD, Apache License 2.0.
 *====================================================================================*/
#ifndef PANEL_DSI_H
#define PANEL_DSI_H

#include <Arduino.h>
#include <Wire.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_io.h>
#include <esp_ldo_regulator.h>
#include <esp_cache.h>
#include "gt911.h"
#include "logring.h"

#ifndef CONFIG_IDF_TARGET_ESP32P4
#error "PANEL_DSI1024 is an ESP32-P4 board: build it with one of the dsi1024p4 environments"
#endif

/*----- pins ----------------------------------------------------------------------------
 *  The DSI lanes have pins of their own. The touch controller and the connector for a
 *  sensor (I2C_OUT, 3.3 V) share one bus. IO41 is the panel's reset in the schematic; the
 *  examples leave it alone and reset over DSI, as here. */
#define DSI_PIN_BL        31           /* backlight: PWM                         */
#define DSI_PIN_SDA       45
#define DSI_PIN_SCL       46
#define TOUCH_PIN_RST     40
#define TOUCH_PIN_INT     42
#define DSI_I2C_FREQ      400000UL

/*  What board_i2c_begin() (ui.cpp) asks for, as on the RGB boards. */
#define BME_I2C_SDA       DSI_PIN_SDA
#define BME_I2C_SCL       DSI_PIN_SCL

/*----- supplies -------------------------------------------------------------------------
 *  Two of the chip's own regulators: channel 3 feeds the DSI PHY, channel 4 the pins 39 to
 *  48 - touch and sensor among them, so it has to be on before the first I2C access. The
 *  Arduino core switches it on by itself when such a pin is taken; asking again is allowed
 *  at the same voltage. */
#define DSI_LDO_PHY       3
#define DSI_LDO_PHY_MV    2500
#define DSI_LDO_IO        4
#define DSI_LDO_IO_MV     3300

/*----- timing ---------------------------------------------------------------------------
 *  The datasheet's typical frame (EK79007AD2 rev. 1.7, 10.5, two lanes, 1024 x 600): 1344 x 635
 *  clocks. Its blanking of 160 and 23 includes the sync pulse; the driver wants the back porch
 *  without it. Elecrow's example counts the pulses twice: 1414 x 645, and 1400 is the maximum.
 *
 *  ESP-IDF divides the clock's source by a whole number and says nothing when that misses the
 *  clock asked for: Elecrow's 51 MHz became 240 / 5 = 48 MHz, 52.6 Hz and not 55.9, and large
 *  bright areas flickered faintly (25 Dec 2026). So source and divider are written down here.
 *
 *  An LCD swaps the polarity of its pixels with every frame and flickers a little at half the
 *  frame rate, large areas of medium brightness most. 160 / 3 = 53.3 MHz, 62.5 Hz, was calm until the
 *  sky behind the arc was such an area. So the fastest whole divider the datasheet allows (44.9 to
 *  63 MHz): 240 / 4 = 60 MHz, 70.3 Hz. dsi_flip() logs the measured rate. */
#define DSI_LANES         2
#define DSI_LANE_MBPS     900
#define DSI_PCLK_SRC      MIPI_DSI_DPI_CLK_SRC_PLL_F240M
#define DSI_PCLK_MHZ      (240.0f / 4)
#define DSI_HSYNC_BACK    90
#define DSI_HSYNC_PULSE   70
#define DSI_HSYNC_FRONT   160
#define DSI_VSYNC_BACK    13
#define DSI_VSYNC_PULSE   10
#define DSI_VSYNC_FRONT   12
#define DSI_TOTAL_W       (SCREEN_W + DSI_HSYNC_BACK + DSI_HSYNC_PULSE + DSI_HSYNC_FRONT)
#define DSI_TOTAL_H       (SCREEN_H + DSI_VSYNC_BACK + DSI_VSYNC_PULSE + DSI_VSYNC_FRONT)

/*----- backlight ------------------------------------------------------------------------
 *  A PWM into the backlight driver's enable input, so it could be dimmed; so far it is on
 *  or off, like the other boards'. On is 1000 of 1024, Elecrow's 100 % (2000 of 2048): their
 *  guide warns against holding the pin high for good. Ten bits and not their eleven: the
 *  Arduino core runs the PWM from the 40 MHz crystal, and 30 kHz x 2048 would need 61 MHz.
 *  The driver (MT9201, U6 in the schematic of V1.2) takes 20 kHz to 1 MHz at EN and smooths
 *  it inside: the LEDs get a steady current. 100 kHz would leave 8 bits. */
#define DSI_BL_HZ         30000
#define DSI_BL_BITS       10
#define DSI_BL_ON         1000

/*----- state, written during the bring-up and read by panel_report() -----------------------*/
static esp_lcd_panel_handle_t dsi_panel = nullptr;
static uint16_t              *dsi_fb[2] = {};
static uint8_t                dsi_shown = 0;           /* the one on the glass, or about to be */
static volatile uint32_t      dsi_frames = 0;          /* scanned out so far, by the interrupt */
static uint32_t               dsi_flip_frame = 0;
static uint32_t               dsi_t0         = 0;      /* millis() when the count began        */
static bool                   dsi_flipping   = false;  /* the switch may still be to come      */
static esp_err_t              dsi_err   = ESP_OK, dsi_io_err = ESP_OK;
static const char            *dsi_step  = "";          /* where it stopped */
static bool                   panel_touch_ok = false;
static char                   panel_touch_id[8] = "";

static esp_err_t dsi_ldo(int chan, int mv)
{
  esp_ldo_channel_config_t c = {};
  c.chan_id    = chan;
  c.voltage_mv = mv;
  esp_ldo_channel_handle_t h = nullptr;                /* kept on for good */
  return esp_ldo_acquire_channel(&c, &h);
}

/*  The EK79007's registers: two lanes, then the vendor's values, then out of sleep. */
static esp_err_t ek_start(esp_lcd_panel_io_handle_t io)
{
  static const uint8_t SEQ[][2] = { { 0xB2, 0x10 }, { 0x80, 0x8B }, { 0x81, 0x78 }, { 0x82, 0x84 },
                                    { 0x83, 0x88 }, { 0x84, 0xA8 }, { 0x85, 0xE3 }, { 0x86, 0x88 } };
  esp_err_t e = esp_lcd_panel_io_tx_param(io, 0x01, nullptr, 0);        /* software reset */
  delay(20);
  for (size_t i = 0; i < sizeof(SEQ) / sizeof(SEQ[0]) && e == ESP_OK; i++)
    e = esp_lcd_panel_io_tx_param(io, SEQ[i][0], &SEQ[i][1], 1);
  if (e == ESP_OK) e = esp_lcd_panel_io_tx_param(io, 0x11, nullptr, 0); /* sleep out */
  delay(120);
  return e;
}

/*----- two framebuffers -------------------------------------------------------------------*/

/*  At the end of every frame, after the driver has started the DMA on the framebuffer for the
 *  next one. It runs with the flash cache off as well, so no more than a count. */
static bool IRAM_ATTR dsi_on_frame(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t *, void *)
{
  dsi_frames = dsi_frames + 1;
  return false;
}

/*  Rows y .. y + h - 1 of a framebuffer the CPU has written, out of the cache into PSRAM. */
static void dsi_write_back(uint16_t *fb, int y, int h)
{
  esp_cache_msync(fb + (size_t)y * SCREEN_W, (size_t)h * SCREEN_W * 2,
                  ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

/*  The framebuffer to compose in. After a flip the scanout still reads it until the frame ends,
 *  at most 14 ms: waited for here, where it matters, and not in dsi_flip(). */
static uint16_t *dsi_hidden(void)
{
  if (dsi_flipping) {
    const uint32_t t0 = millis();
    while (dsi_frames == dsi_flip_frame && millis() - t0 < 50) vTaskDelay(1);
    dsi_flipping = false;
  }
  return dsi_fb[dsi_shown ^ 1];
}

/*  Handed one of its own framebuffers the driver copies nothing and scans that one out from
 *  the next frame on; the one row only keeps its cache write-back short.
 *
 *  The count is read after the driver has been told: a frame that ends in between already
 *  took the new one, and then the wait is one frame longer than it had to be, never shorter. */
static void dsi_flip(void)
{
  if (!dsi_fb[0]) return;
  dsi_shown ^= 1;
  esp_lcd_panel_draw_bitmap(dsi_panel, 0, 0, SCREEN_W, 1, dsi_fb[dsi_shown]);
  dsi_flip_frame = dsi_frames;
  dsi_flipping   = true;

  static bool measured = false;
  const uint32_t ms = millis() - dsi_t0;
  if (!measured && ms >= 4000) {
    measured = true;
    Log.printf("DSI panel: %.1f Hz measured, %u frames in %u ms\n", dsi_frames * 1000.0f / ms,
               (unsigned)dsi_frames, (unsigned)ms);
  }
}

static bool dsi_panel_begin(void)
{
  dsi_step = "PHY supply";
  dsi_err  = dsi_ldo(DSI_LDO_PHY, DSI_LDO_PHY_MV);
  if (dsi_err != ESP_OK) return false;

  dsi_step = "DSI bus";
  esp_lcd_dsi_bus_config_t bc = {};
  bc.bus_id             = 0;
  bc.num_data_lanes     = DSI_LANES;
  bc.lane_bit_rate_mbps = DSI_LANE_MBPS;
  esp_lcd_dsi_bus_handle_t bus = nullptr;
  dsi_err = esp_lcd_new_dsi_bus(&bc, &bus);
  if (dsi_err != ESP_OK) return false;

  dsi_step = "command channel";
  esp_lcd_dbi_io_config_t ic = {};
  ic.virtual_channel = 0;
  ic.lcd_cmd_bits    = 8;
  ic.lcd_param_bits  = 8;
  esp_lcd_panel_io_handle_t io = nullptr;
  dsi_err = esp_lcd_new_panel_io_dbi(bus, &ic, &io);
  if (dsi_err != ESP_OK) return false;

  dsi_step = "framebuffer";
  esp_lcd_dpi_panel_config_t pc = {};
  pc.virtual_channel    = 0;
  pc.dpi_clk_src        = DSI_PCLK_SRC;
  pc.dpi_clock_freq_mhz = DSI_PCLK_MHZ;
  pc.in_color_format    = LCD_COLOR_FMT_RGB565;
  pc.num_fbs            = 2;
  pc.video_timing.h_size            = SCREEN_W;
  pc.video_timing.v_size            = SCREEN_H;
  pc.video_timing.hsync_back_porch  = DSI_HSYNC_BACK;
  pc.video_timing.hsync_pulse_width = DSI_HSYNC_PULSE;
  pc.video_timing.hsync_front_porch = DSI_HSYNC_FRONT;
  pc.video_timing.vsync_back_porch  = DSI_VSYNC_BACK;
  pc.video_timing.vsync_pulse_width = DSI_VSYNC_PULSE;
  pc.video_timing.vsync_front_porch = DSI_VSYNC_FRONT;
  dsi_err = esp_lcd_new_panel_dpi(bus, &pc, &dsi_panel);
  if (dsi_err != ESP_OK) return false;

  dsi_step = "EK79007 registers";
  dsi_err  = ek_start(io);
  if (dsi_err != ESP_OK) return false;

  dsi_step = "video";
  dsi_err  = esp_lcd_panel_init(dsi_panel);
  if (dsi_err != ESP_OK) return false;

  dsi_step = "frame count";
  esp_lcd_dpi_panel_event_callbacks_t cb = {};
  cb.on_frame_buf_complete = dsi_on_frame;
  dsi_err = esp_lcd_dpi_panel_register_event_callbacks(dsi_panel, &cb, nullptr);
  dsi_t0  = millis();
  if (dsi_err == ESP_OK)
    dsi_err = esp_lcd_dpi_panel_get_frame_buffer(dsi_panel, 2, (void **)&dsi_fb[0], (void **)&dsi_fb[1]);
  return dsi_err == ESP_OK && dsi_fb[0] && dsi_fb[1];
}

/*----- the hooks panel.h promises ----------------------------------------------------------*/

/*  The touch controller's reset with INT held low, so that it takes the address 0x5D; the
 *  panel itself needs nothing here. Backlight off until there is a picture. */
void panel_pre_init(void)
{
  pinMode(DSI_PIN_BL, OUTPUT);
  digitalWrite(DSI_PIN_BL, LOW);

  dsi_io_err = dsi_ldo(DSI_LDO_IO, DSI_LDO_IO_MV);
  delay(10);
  Wire.begin(DSI_PIN_SDA, DSI_PIN_SCL, DSI_I2C_FREQ);

  pinMode(TOUCH_PIN_INT, OUTPUT);
  digitalWrite(TOUCH_PIN_INT, LOW);
  pinMode(TOUCH_PIN_RST, OUTPUT);
  digitalWrite(TOUCH_PIN_RST, LOW);
  delay(20);
  digitalWrite(TOUCH_PIN_RST, HIGH);
  delay(60);
  gpio_reset_pin((gpio_num_t)TOUCH_PIN_INT);     /* an output no longer: panel_rgb.h says why */
  pinMode(TOUCH_PIN_INT, INPUT);

  panel_touch_ok = gt911_begin(panel_touch_id, sizeof(panel_touch_id));
}

void panel_power_on(void) { }

void panel_backlight(bool on)
{
  static bool pwm = false;
  if (!pwm) pwm = ledcAttach(DSI_PIN_BL, DSI_BL_HZ, DSI_BL_BITS);
  if (pwm) ledcWrite(DSI_PIN_BL, on ? DSI_BL_ON : 0);
  else     Log.println("backlight: no PWM channel, it stays off");
}

/*  The controller's picture of the glass is a little too large: 22 taps on 11 crosses came in
 *  by the lines x = 1.0166 X and y = 1.0567 Y - 13, up to 24 px too far out (23 Dec 2026, board
 *  V1.3, docs/P4_PORT_PLAN.md). Undone here; a row of the sky page's lists is only 33 px high. */
bool panel_touch(int32_t *x, int32_t *y)
{
  if (!gt911_read(x, y)) return false;
  *x = constrain((int32_t)lroundf(*x / 1.0166f), 0, SCREEN_W - 1);
  *y = constrain((int32_t)lroundf((*y + 13) / 1.0567f), 0, SCREEN_H - 1);
  return true;
}

bool panel_touch_begin(void)
{
  for (int i = 0; i < 10 && !panel_touch_ok; i++) {
    delay(20);
    panel_touch_ok = gt911_begin(panel_touch_id, sizeof(panel_touch_id));
  }
  return panel_touch_ok;
}

void panel_report(void)
{
  if (panel_touch_ok)
    Log.printf("GT911 at 0x%02X, id \"%s\", INT on GPIO %d\n", (unsigned)gt911_addr, panel_touch_id,
               (int)TOUCH_PIN_INT);
  else
    Log.println("GT911: no response at 0x5D or 0x14 - touch will not work");
  if (dsi_io_err != ESP_OK)
    Log.printf("supply of pins 39-48: %s - touch and sensor may be dead\n", esp_err_to_name(dsi_io_err));
  if (dsi_err != ESP_OK) Log.printf("DSI panel: FAILED at \"%s\", %s\n", dsi_step, esp_err_to_name(dsi_err));
  Log.printf("DSI panel: %s, %d lanes at %d Mbit/s, pclk %.1f MHz, total %d x %d -> %.1f Hz\n", PANEL_NAME,
             DSI_LANES, DSI_LANE_MBPS, DSI_PCLK_MHZ, DSI_TOTAL_W, DSI_TOTAL_H,
             DSI_PCLK_MHZ * 1e6f / DSI_TOTAL_W / DSI_TOTAL_H);
}

#endif /* PANEL_DSI_H */

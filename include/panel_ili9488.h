/*======================================================================================
 *  The ILI9488 board — 480 x 320 on an 8-bit i80 parallel bus, FT6236 touch, ESP32-S3
 *
 *  Included by panel.cpp, and only there, when PANEL_ILI9488 is defined. The whole
 *  configuration is here; nothing of it comes from -D flags.
 *
 *  This panel has its own GRAM, which is the whole difference from the RGB boards: a
 *  push is a one-off transfer over the bus and the panel refreshes itself from then on.
 *  Nothing here has to share PSRAM bandwidth with a scanout.
 *
 *  Driven through ESP-IDF's esp_lcd i80 bus (LCD_CAM with GDMA). What the panel is sent -
 *  the power-up sequence, inversion, 16-bit colour, the scan direction for the landscape
 *  rotation - and how a touch is turned to the screen are taken from LovyanGFX:
 *  Copyright (c) 2020 lovyan03 (https://github.com/lovyan03/LovyanGFX), FreeBSD licence;
 *  the licence text is in src/lv_paint.cpp.
 *
 *  The page buffers live in PSRAM. Pixels go out through a small staging buffer in
 *  internal RAM, two halves in turn, so the DMA never reads PSRAM and the CPU fills one
 *  half while the bus sends the other.
 *====================================================================================*/
#ifndef PANEL_ILI9488_H
#define PANEL_ILI9488_H

#include <Arduino.h>
#include <Wire.h>
#include <esp_lcd_panel_io.h>
#if __has_include(<esp_lcd_io_i80.h>)
#include <esp_lcd_io_i80.h>
#endif
#include <freertos/semphr.h>
#include "logring.h"

/*----- display wiring ---------------------------------------------------------------*/
#define LCD_PIN_WR      7
#define LCD_PIN_RD      6
#define LCD_PIN_DC      8          /* "RS" on some boards */
#define LCD_PIN_CS      9
#define LCD_PIN_RST    47

/*  Backlight. GPIO 48 is also the onboard addressable RGB LED on the
 *  ESP32-S3-DevKitC-1 (v1.1 and later; v1.0 put it on GPIO 38), and this panel's
 *  backlight is wired to the same pin. A WS2812 latches whatever edge pattern arrives
 *  on its data line, so PWM on the pin makes it read a stream of 1-bits and light up
 *  full white. So panel_backlight() holds the pin high or low and does nothing else;
 *  real dimming needs the backlight moved to its own pin. */
#define LCD_PIN_BL     48

#define LCD_PIN_D0     12
#define LCD_PIN_D1     13
#define LCD_PIN_D2     14
#define LCD_PIN_D3     15
#define LCD_PIN_D4     16
#define LCD_PIN_D5     21
#define LCD_PIN_D6      5
#define LCD_PIN_D7      4

/*  The ILI9488 8080 write cycle is about 50 ns, so 20 MHz is the practical ceiling.
 *  LCD_CAM divides 160 MHz by an integer; drop to 16000000 if the panel shows torn or
 *  speckled pixels. */
#define LCD_FREQ_WRITE  20000000

#define LCD_INVERT      true

/*----- BME280 -----------------------------------------------------------------------
 *  Its own I2C bus on port 0 (Wire), clear of everything else: the display is parallel
 *  and the touch controller has port 1 (Wire1) to itself. */
#define BME_I2C_PORT             0
#define BME_I2C_SDA             41
#define BME_I2C_SCL             42

/*----- FT6236 capacitive touch ------------------------------------------------------
 *  These match the wiring as built. TOUCH_PIN_INT is wired: the controller pulls it low
 *  while a finger is down, so panel_touch() skips the I2C read while it is high. If the
 *  axes ever come out exchanged, step TOUCH_OFFSET_ROTATION through 0..7 until a
 *  horizontal swipe reports a large dx and a small dy.
 *
 *  GPIO 3 is a strapping pin on the S3 (JTAG signal source), but it is only sampled when
 *  the JTAG_SEL_ENABLE eFuse is burned, which it is not by default. Worth remembering if
 *  external JTAG is ever attached.
 *----------------------------------------------------------------------------------*/
#define TOUCH_PIN_SDA           17
#define TOUCH_PIN_SCL           18
#define TOUCH_PIN_INT            3     /* -1 would poll instead */
#define TOUCH_I2C_ADDR        0x38
#define TOUCH_I2C_FREQ      400000
#define TOUCH_OFFSET_ROTATION    0

/*----- the panel's commands -----------------------------------------------------------*/
#define ILI_SLPOUT   0x11
#define ILI_INVON    0x21
#define ILI_DISPON   0x29
#define ILI_CASET    0x2A
#define ILI_RASET    0x2B
#define ILI_RAMWR    0x2C
#define ILI_MADCTL   0x36
#define ILI_IDMOFF   0x38
#define ILI_COLMOD   0x3A
#define ILI_DELAY    0x80          /* in a length byte: a delay in ms follows the data */

/*  The power-up list: command, length (| ILI_DELAY), data, [ms].
 *  0xFF 0xFF ends it. */
static const uint8_t ili_init[] = {
  0xC0, 2, 0x17, 0x15,                       /* PWCTR1: VRH1, VRH2        */
  0xC1, 1, 0x41,                             /* PWCTR2: VGH, VGL          */
  0xC5, 3, 0x00, 0x12, 0x80,                 /* VMCTR: nVM, VCM_REG, _EN  */
  0xB1, 1, 0xA0,                             /* FRMCTR1: 60 Hz            */
  0xB4, 1, 0x02,                             /* INVCTR: 2 dot             */
  0xB6, 3, 0x02, 0x22, 0x3B,                 /* DFUNCTR: normal scan      */
  0xB7, 1, 0xC6,                             /* ETMOD                     */
  0xF7, 4, 0xA9, 0x51, 0x2C, 0x82,           /* ADJCTL3                   */
  ILI_SLPOUT, 0 | ILI_DELAY, 120,
  ILI_IDMOFF, 0,
  ILI_DISPON, 0 | ILI_DELAY, 100,
  0xFF, 0xFF,
};

/*  MADCTL for each of the eight rotations (4 and up mirrored); BGR order comes on top. */
#define ILI_MAD_MY   0x80
#define ILI_MAD_MX   0x40
#define ILI_MAD_MV   0x20
#define ILI_MAD_ML   0x10
#define ILI_MAD_BGR  0x08
#define ILI_MAD_MH   0x04
static const uint8_t ili_madctl[8] = {
  0,
  ILI_MAD_MV | ILI_MAD_MX | ILI_MAD_MH,
  ILI_MAD_MX | ILI_MAD_MH | ILI_MAD_MY | ILI_MAD_ML,
  ILI_MAD_MV | ILI_MAD_MY | ILI_MAD_ML,
  ILI_MAD_MY | ILI_MAD_ML,
  ILI_MAD_MV,
  ILI_MAD_MX | ILI_MAD_MH,
  ILI_MAD_MV | ILI_MAD_MX | ILI_MAD_MY | ILI_MAD_MH | ILI_MAD_ML,
};

/*----- the bus ---------------------------------------------------------------------------*/
/*  The staging buffer: two halves of ILI_STAGE_PX pixels in internal, DMA-capable RAM.
 *  Sixteen lines of 480 is 15 kB in all; a transfer of one half takes about 0.8 ms at
 *  20 MHz, so the CPU's copy out of PSRAM keeps up. */
#define ILI_STAGE_PX   (SCREEN_W * 8)

static esp_lcd_i80_bus_handle_t  ili_bus   = nullptr;
static esp_lcd_panel_io_handle_t ili_io    = nullptr;
static uint16_t                 *ili_stage = nullptr;     /* 2 x ILI_STAGE_PX           */
static SemaphoreHandle_t         ili_free  = nullptr;     /* halves not on the bus      */
static esp_err_t                 ili_err   = ESP_OK;

static bool IRAM_ATTR ili_sent(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *ev,
                               void *ctx)
{
  (void)io; (void)ev; (void)ctx;
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(ili_free, &woken);
  return woken == pdTRUE;
}

static void ili_param(uint8_t cmd, const uint8_t *data, size_t len)
{
  esp_lcd_panel_io_tx_param(ili_io, cmd, data, len);
}

/*  Sets the window x0..x1, y0..y1 and opens the memory write. */
static void ili_window(int x0, int y0, int x1, int y1)
{
  const uint8_t c[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
  const uint8_t r[4] = { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 };
  ili_param(ILI_CASET, c, 4);
  ili_param(ILI_RASET, r, 4);
}

/*  The pixels of the open window, in rows of `w` taken from `src` at `stride` words per
 *  row, `h` rows: copied through the staging halves in turn. The first half goes with
 *  RAMWR, the rest continue it. Waits until the last has left. */
static void ili_send(const uint16_t *src, int stride, int w, int h, bool fill = false)
{
  int  half = 0;
  bool cmd  = true;
  int  row = 0, col = 0;
  while (row < h) {
    xSemaphoreTake(ili_free, portMAX_DELAY);            /* this half is free again */
    uint16_t *dst = ili_stage + half * ILI_STAGE_PX;
    int       n   = 0;
    while (n < ILI_STAGE_PX && row < h) {
      const int k = (w - col < ILI_STAGE_PX - n) ? w - col : ILI_STAGE_PX - n;
      if (fill) for (int i = 0; i < k; i++) dst[n + i] = src[0];
      else      memcpy(dst + n, src + (size_t)row * stride + col, (size_t)k * 2);
      n += k;
      col += k;
      if (col == w) { col = 0; row++; }
    }
    esp_lcd_panel_io_tx_color(ili_io, cmd ? ILI_RAMWR : -1, dst, (size_t)n * 2);
    cmd  = false;
    half ^= 1;
  }
  for (int i = 0; i < 2; i++) xSemaphoreTake(ili_free, portMAX_DELAY);   /* both back */
  for (int i = 0; i < 2; i++) xSemaphoreGive(ili_free);
}

static bool ili_begin(void)
{
  /*  RD is not used for writing and has to rest high. */
  pinMode(LCD_PIN_RD, OUTPUT);
  digitalWrite(LCD_PIN_RD, HIGH);

  /*  Reset: low for 8 ms while the bus comes up, then 64 ms to settle. */
  pinMode(LCD_PIN_RST, OUTPUT);
  digitalWrite(LCD_PIN_RST, LOW);
  delay(8);

  esp_lcd_i80_bus_config_t bc = {};
  bc.dc_gpio_num        = (gpio_num_t)LCD_PIN_DC;      /* int before ESP-IDF 6 */
  bc.wr_gpio_num        = (gpio_num_t)LCD_PIN_WR;
  bc.clk_src            = LCD_CLK_SRC_DEFAULT;
  const int d[8] = { LCD_PIN_D0, LCD_PIN_D1, LCD_PIN_D2, LCD_PIN_D3,
                     LCD_PIN_D4, LCD_PIN_D5, LCD_PIN_D6, LCD_PIN_D7 };
  for (int i = 0; i < 8; i++) bc.data_gpio_nums[i] = (gpio_num_t)d[i];
  bc.bus_width          = 8;
  bc.max_transfer_bytes = ILI_STAGE_PX * 2;
  ili_err = esp_lcd_new_i80_bus(&bc, &ili_bus);
  if (ili_err != ESP_OK) return false;

  ili_free  = xSemaphoreCreateCounting(2, 2);
  ili_stage = (uint16_t *)heap_caps_malloc(2 * ILI_STAGE_PX * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!ili_free || !ili_stage) { ili_err = ESP_ERR_NO_MEM; return false; }

  esp_lcd_panel_io_i80_config_t ic = {};
  ic.cs_gpio_num         = (gpio_num_t)LCD_PIN_CS;
  ic.pclk_hz             = LCD_FREQ_WRITE;
  ic.trans_queue_depth   = 4;
  ic.on_color_trans_done = ili_sent;
  ic.lcd_cmd_bits        = 8;
  ic.lcd_param_bits      = 8;
  ic.dc_levels.dc_idle_level  = 0;
  ic.dc_levels.dc_cmd_level   = 0;
  ic.dc_levels.dc_dummy_level = 0;
  ic.dc_levels.dc_data_level  = 1;
  ili_err = esp_lcd_new_panel_io_i80(ili_bus, &ic, &ili_io);
  if (ili_err != ESP_OK) return false;

  digitalWrite(LCD_PIN_RST, HIGH);
  delay(64);

  for (const uint8_t *p = ili_init; !(p[0] == 0xFF && p[1] == 0xFF);) {
    const uint8_t cmd = p[0], len = p[1] & 0x7F;
    const bool    wait = p[1] & ILI_DELAY;
    ili_param(cmd, len ? p + 2 : NULL, len);
    p += 2 + len;
    if (wait) delay(*p++);
  }
  /*  After the list: inversion on (this glass is inverted),
   *  16-bit colour - the bus is 8 bits wide, a pixel two bytes, high byte first, which
   *  is the page buffers' order - and the scan direction for the rotation. With the
   *  panel's offsets at 0 the window needs no shift in any rotation. */
  ili_param(LCD_INVERT ? ILI_INVON : 0x20, NULL, 0);
  const uint8_t colmod = 0x55;
  ili_param(ILI_COLMOD, &colmod, 1);
  const uint8_t mad = ili_madctl[PANEL_ROTATION & 7] | ILI_MAD_BGR;
  ili_param(ILI_MADCTL, &mad, 1);
  return true;
}

/*----- the hooks panel.h promises ----------------------------------------------------------*/

/*  Nothing to release before panel_begin() on this board: the ILI9488's reset is a GPIO
 *  ili_begin() drives, and the touch controller shares no bus with anything. */
void panel_pre_init(void) { }
void panel_power_on(void) { }

/*  The WS2812 on the shared line has to be told to go dark first, and it only latches
 *  after a long low period - so send it an explicit "off" frame and then hold the line
 *  high, which is both "LED off" and "backlight on". */
void panel_backlight(bool on)
{
#ifdef RGB_BUILTIN
  if (on) rgbLedWrite(RGB_BUILTIN, 0, 0, 0);
#endif
  pinMode(LCD_PIN_BL, OUTPUT);
  digitalWrite(LCD_PIN_BL, on ? HIGH : LOW);
}

/*----- FT6236 -------------------------------------------------------------------------------
 *  On I2C port 1 (Wire1). A contact is registers 0x02 (count) and 0x03..0x06 (x and y,
 *  12 bits each) in the panel's native portrait frame; panel_touch() turns them to the
 *  screen. */
static bool ft_ok = false;

static bool ft_write(uint8_t reg, uint8_t val)
{
  Wire1.beginTransmission(TOUCH_I2C_ADDR);
  Wire1.write(reg);
  Wire1.write(val);
  return Wire1.endTransmission() == 0;
}

static bool ft_read(uint8_t reg, uint8_t *buf, size_t n)
{
  Wire1.beginTransmission(TOUCH_I2C_ADDR);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) return false;
  if (Wire1.requestFrom((uint8_t)TOUCH_I2C_ADDR, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; i++) buf[i] = (uint8_t)Wire1.read();
  return true;
}

/*  Whether the chip answers, reports a vendor ID, and takes polling mode for its INT
 *  line. An FT6236 needs a while after power-up to
 *  finish its own start, so the first tries usually fail; panel_touch_begin() retries. */
static bool ft_begin(void)
{
  uint8_t id[6] = { 0 };
  return ft_write(0x00, 0x00) && ft_read(0xA3, id, 6) && ft_write(0xA4, 0x00) && id[5];
}

bool panel_touch_begin(void)
{
  Wire1.begin(TOUCH_PIN_SDA, TOUCH_PIN_SCL, TOUCH_I2C_FREQ);
#if TOUCH_PIN_INT >= 0
  pinMode(TOUCH_PIN_INT, INPUT_PULLUP);
#endif
  for (int i = 0; i < 20 && !ft_ok; i++) {
    ft_ok = ft_begin();
    if (!ft_ok) delay(50);
  }
  return ft_ok;
}

bool panel_touch(int32_t *x, int32_t *y)
{
  if (!ft_ok) return false;
#if TOUCH_PIN_INT >= 0
  if (digitalRead(TOUCH_PIN_INT)) return false;        /* released: nothing to read */
#endif
  uint8_t b[5];
  if (!ft_read(0x02, b, 5) || (b[0] & 0x0F) == 0) return false;
  int32_t tx = ((b[1] & 0x0F) << 8) | b[2];             /* native portrait */
  int32_t ty = ((b[3] & 0x0F) << 8) | b[4];

  /*  From the native frame through the panel's rotation and the touch's offset rotation. */
  const int  r0    = PANEL_ROTATION & 7, off = TOUCH_OFFSET_ROTATION;
  const int  r     = ((r0 + off) & 3) | ((r0 & 4) ^ (off & 4));
  const bool vflip = (1 << r) & 0b10010110;
  if (r) {
    if (r & 1) { const int32_t t = tx; tx = ty; ty = t; }
    if (r & 2) tx = (SCREEN_W - 1) - tx;
    if (vflip) ty = (SCREEN_H - 1) - ty;
  }
  *x = tx;
  *y = ty;
  return true;
}

void panel_report(void)
{
  if (ili_err != ESP_OK) Log.printf("panel: ILI9488 bring-up failed, %s\n", esp_err_to_name(ili_err));
}

#endif /* PANEL_ILI9488_H */

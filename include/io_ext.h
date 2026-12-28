/*======================================================================================
 *  Waveshare "IO EXTENSION" — the expander of the ESP32-S3-Touch-LCD-7C(-BOX)
 *
 *  Not a CH422G, although it answers at the same address. It is a small MCU with a
 *  register interface of its own, taken from Waveshare's example code for this
 *  board (example/arduino/03_LCD/src/io_extension, Nov 2024):
 *
 *      address 0x24, then a register byte and the data, low byte first
 *
 *      0x02  mode      16 bits, one per pin: 1 = output, 0 = input
 *      0x03  output    16 bits, the output latch
 *      0x04  input     16 bits, read
 *      0x05  PWM       8 bits, backlight brightness (0..255)
 *      0x06  ADC       16 bits, read
 *
 *  So the CH422G driver must never be pointed at this board: its "write 0x01 to
 *  address 0x24" would land in this chip as a register number.
 *
 *  Pins, from the board's documentation (docs.waveshare.com, pin tables):
 *
 *      EXIO0  LCD_RST     panel reset, active low
 *      EXIO1  CTP_RST     touch controller reset, active low
 *      EXIO2  DISP        backlight enable, active high
 *      EXIO3  PA_CTRL     speaker amplifier enable - kept off until there is audio
 *      EXIO4  SD_CS       microSD chip select, active low - held high
 *      EXIO5  LCD_VDD_EN  SHDN of the AP3012 boost that makes AVDD (9.85 V), VGH
 *                         and VGL for the panel; 10k pull-down, so off by default
 *
 *  Power-up order. Measured on the board: the panel comes up whether supply and reset
 *  are released before or after the pixel clock starts, with or without a reset pulse,
 *  and with gaps up to 300 ms; a white screen or the colour-cycling self test comes from
 *  a line period that is too long (panel_rgb.h), not from the order. The order kept here
 *  is the conservative one: iox_begin() keeps the panel off and in reset, the touch
 *  reset is pulsed on its own, and iox_panel_power_on() releases the panel once
 *  panel_begin() has the RGB bus running.
 *
 *  Written from the vendor's code (the -7C repository's io_extension.c) and pin
 *  tables; the boot log line "IO EXTENSION at 0x24" says whether it answered.
 *====================================================================================*/
#ifndef IO_EXT_H
#define IO_EXT_H

#include <Arduino.h>
#include <Wire.h>

#define IOX_ADDR        0x24
#define IOX_REG_MODE    0x02
#define IOX_REG_OUT     0x03
#define IOX_REG_IN      0x04
#define IOX_REG_PWM     0x05

#define IOX_LCD_RST     (1u << 0)
#define IOX_TP_RST      (1u << 1)
#define IOX_LCD_BL      (1u << 2)
#define IOX_PA_EN       (1u << 3)
#define IOX_LCD_VDD     (1u << 5)

/*  Every pin an output, as in Waveshare's code. Until the RGB clock runs: panel
 *  supply off, panel in reset, backlight off, speaker amplifier off (no audio yet,
 *  and an idle amplifier only adds hiss); touch out of reset, SD deselected. */
#define IOX_MODE_ALL_OUT  0xFFFFu
#define IOX_OUT_DARK      ((uint16_t)(0xFFFFu & ~(IOX_LCD_BL | IOX_PA_EN | IOX_LCD_RST | IOX_LCD_VDD)))

static uint16_t iox_shadow = IOX_OUT_DARK;

static inline bool iox_write16(uint8_t reg, uint16_t v)
{
  Wire.beginTransmission(IOX_ADDR);
  Wire.write(reg);
  Wire.write((uint8_t)(v & 0xFF));
  Wire.write((uint8_t)(v >> 8));
  return Wire.endTransmission() == 0;
}

/*  All pins to outputs, panel off and in reset, backlight off. False if nothing
 *  answered at 0x24. */
static inline bool iox_begin(void)
{
  if (!iox_write16(IOX_REG_MODE, IOX_MODE_ALL_OUT)) return false;
  iox_shadow = IOX_OUT_DARK;
  bool ok = iox_write16(IOX_REG_OUT, iox_shadow);
  /*  Backlight brightness to full, as Waveshare's examples do after the panel
   *  init (IO_EXTENSION_Pwm_Output(100)); the on/off itself stays on EXIO2. */
  Wire.beginTransmission(IOX_ADDR);
  Wire.write(IOX_REG_PWM);
  Wire.write((uint8_t)255);
  Wire.endTransmission();
  delay(10);
  return ok;
}

static inline bool iox_set_bits(uint16_t mask, bool high)
{
  if (high) iox_shadow |= mask;
  else      iox_shadow &= (uint16_t)~mask;
  return iox_write16(IOX_REG_OUT, iox_shadow);
}

/*  Touch reset only; the GT911 latches its I2C address from INT at the rising
 *  edge, which panel_pre_init() holds low. The panel reset is left alone here. */
static inline void iox_reset_pulse(void)
{
  iox_set_bits(IOX_TP_RST, false);
  delay(20);
  iox_set_bits(IOX_TP_RST, true);
  delay(60);
}

/*  Panel supply on and reset released, as Waveshare's bl_on() does, but with the
 *  backlight still off. Call only once the RGB bus is clocking. Supply
 *  first, reset released 50 ms later: the panel then leaves reset with clock,
 *  supply and rails all stable. */
static inline void iox_panel_power_on(void)
{
  iox_set_bits(IOX_LCD_VDD, true);
  delay(50);            /* boost rails (AVDD, VGH, VGL) up, clock already running */
  iox_set_bits(IOX_LCD_RST, true);
  delay(120);           /* panel through its own reset before the backlight */
}

/*  The pin levels as the expander reads them back (register 0x04, low byte
 *  first), for the boot log: shows whether the output writes really took effect.
 *  0xFFFFFFFF if the read failed. */
static inline uint32_t iox_read_in(void)
{
  Wire.beginTransmission(IOX_ADDR);
  Wire.write(IOX_REG_IN);
  if (Wire.endTransmission(false) != 0) return 0xFFFFFFFFu;
  if (Wire.requestFrom((int)IOX_ADDR, 2) != 2) return 0xFFFFFFFFu;
  uint32_t lo = Wire.read(), hi = Wire.read();
  return lo | (hi << 8);
}

#endif /* IO_EXT_H */

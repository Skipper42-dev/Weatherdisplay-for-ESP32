/*======================================================================================
 *  CH422G I/O expander — the Waveshare RGB boards' reset and backlight lines
 *
 *  Confirmed against Waveshare's own waveshare_lcd_port.h and then on the hardware.
 *
 *  The part is addressed oddly: the I2C address selects the register rather than
 *  being followed by a register byte. 0x24 is the system parameter register, whose
 *  bit 0 enables IO0..IO7 as outputs, and 0x38 is the output latch for those pins.
 *  So a "write to register" is a one-byte transaction to a different address.
 *
 *  Bit map, as wired on the ESP32-S3-Touch-LCD boards:
 *
 *      bit 1   TP_RST     touch controller reset, active low
 *      bit 2   LCD_BL     backlight enable, active high
 *      bit 3   LCD_RST    panel reset, active low
 *      bit 4   SD_CS      microSD chip select, active low — held high
 *      bit 5   USB_SEL    MUST STAY LOW. High switches the USB lines away from the
 *                         native USB device, which takes the serial log with it
 *
 *  Hence 0xDF as the all-released pattern: every bit high except 5. The panel shows
 *  nothing unless LCD_RST and LCD_BL are high *at the same time*, so change bits
 *  cumulatively, not singly.
 *====================================================================================*/
#ifndef CH422G_H
#define CH422G_H

#include <Arduino.h>
#include <Wire.h>

#define CH422G_REG_MODE      0x24
#define CH422G_REG_OUT       0x38
#define CH422G_MODE_OUTPUT   0x01

#define CH422G_TP_RST        (1u << 1)
#define CH422G_LCD_BL        (1u << 2)
#define CH422G_LCD_RST       (1u << 3)
#define CH422G_USB_SEL       (1u << 5)

/*  Everything released, backlight off. USB_SEL stays clear. */
#define CH422G_OUT_DARK      (0xFFu & ~(CH422G_USB_SEL | CH422G_LCD_BL))

/*  Shadow of the output latch. The part cannot be read back usefully, so the
 *  firmware remembers what it last wrote; every change goes through
 *  ch422g_set_bits() so the shadow cannot drift. */
static uint8_t ch422g_shadow = CH422G_OUT_DARK;

static inline bool ch422g_raw(uint8_t reg_addr, uint8_t value)
{
  Wire.beginTransmission(reg_addr);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

/*  Puts IO0..IO7 into output mode and drives the released pattern with the
 *  backlight still off. Returns false if nothing answered at 0x24, which means
 *  either the wrong I2C pins or a board without the expander. */
static inline bool ch422g_begin(void)
{
  if (!ch422g_raw(CH422G_REG_MODE, CH422G_MODE_OUTPUT)) return false;
  ch422g_shadow = CH422G_OUT_DARK;
  return ch422g_raw(CH422G_REG_OUT, ch422g_shadow);
}

static inline bool ch422g_set_bits(uint8_t mask, bool high)
{
  if (high) ch422g_shadow |= mask;
  else      ch422g_shadow &= (uint8_t)~mask;
  return ch422g_raw(CH422G_REG_OUT, ch422g_shadow);
}

/*  Both resets are active low, so this pulses them low and releases them.
 *
 *  The ST7262 needs no init commands — it is a dumb RGB sink — but it does need its
 *  reset released before the RGB timing generator starts, or the first frames go
 *  nowhere. The GT911 is the one that matters for timing: its I2C address is
 *  latched from the INT line at the rising edge of reset, so the 10 ms here is what
 *  makes the address deterministic rather than whatever the power-up race gave.   */
static inline void ch422g_reset_pulse(void)
{
  ch422g_set_bits(CH422G_LCD_RST | CH422G_TP_RST, false);
  delay(20);
  ch422g_set_bits(CH422G_LCD_RST | CH422G_TP_RST, true);
  delay(60);                       /* GT911 needs ~50 ms before it answers */
}

#endif /* CH422G_H */

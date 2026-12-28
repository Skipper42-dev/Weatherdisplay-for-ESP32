/*======================================================================================
 *  GT911 capacitive touch — a small driver over Arduino Wire
 *
 *  WHY ITS OWN DRIVER, ON Wire
 *
 *  Because of who owns the I2C bus. On the Waveshare RGB boards the GT911, the
 *  CH422G expander and the BME280 all hang off one bus on GPIO 8/9, and Wire configures
 *  the peripheral for the other two. A touch library with an I2C layer of its own would
 *  configure it again: two drivers owning one I2C controller is the kind of fault that
 *  shows up as intermittent touch AND intermittent sensor reads, which is the worst
 *  possible thing to debug through someone else's serial log.
 *
 *  The ILI9488 board does not have this problem — there the touch controller has
 *  I2C port 1 (Wire1) entirely to itself; its FT6236 driver is in panel_ili9488.h.
 *  This file is compiled only for the RGB panels.
 *
 *  It costs nothing in concurrency: once setup() is through, every I2C access in this
 *  firmware happens on ui_task — the sensor on the 1 Hz tick, the touch poll every
 *  5 to 20 ms, the expander when the backlight is switched — so there is no bus
 *  contention to arbitrate and no mutex needed. If that ever stops being true, this is
 *  the place to add one.
 *
 *  REGISTER MAP
 *
 *  Taken from the Goodix programming guide and cross-checked against Zephyr's
 *  input_gt911.c, which is a maintained production driver:
 *
 *      0x8140   product ID, four bytes, "911\0"
 *      0x814E   status: bit 7 = a new sample is ready, bits 3:0 = points held
 *      0x814F   first point, 8 bytes: track id, x lo, x hi, y lo, y hi,
 *               size lo, size hi, reserved — coordinates LITTLE-endian
 *
 *  The register address itself goes out big-endian (0x81 then 0x4E), which is the
 *  one easy thing to get backwards.
 *
 *  Writing 0 to 0x814E acknowledges the sample. Until that happens the controller
 *  holds the same reading, so a missed acknowledge looks exactly like a finger that
 *  will not lift.
 *
 *  I2C ADDRESS
 *
 *  Latched from the INT line on the rising edge of reset: INT low gives 0x5D, INT
 *  high gives 0x14. That is why panel_pre_init() drives INT low across the reset
 *  pulse rather than leaving it floating — otherwise the address is whatever the
 *  power-up race decided, and it can differ between cold boot and reflash.
 *====================================================================================*/
#ifndef GT911_H
#define GT911_H

#include <Arduino.h>
#include <Wire.h>

#define GT911_ADDR_INT_LOW    0x5D     /* INT held low across reset  */
#define GT911_ADDR_INT_HIGH   0x14     /* INT high or floating       */

#define GT911_REG_ID          0x8140
#define GT911_REG_STATUS      0x814E
#define GT911_REG_POINT1      0x814F

#define GT911_STAT_READY      0x80
#define GT911_STAT_COUNT      0x0F

#define GT911_HOLD_MS         100      /* no new sample for this long: the finger is gone */

/*  Whichever address answered at boot. Starts at the address the reset sequence
 *  should have selected and is corrected by gt911_begin() if the other one
 *  answers, so a board wired the other way round still works — the log says which. */
static uint8_t gt911_addr = GT911_ADDR_INT_LOW;

static inline bool gt911_read_reg(uint16_t reg, uint8_t *dst, size_t len)
{
  Wire.beginTransmission(gt911_addr);
  Wire.write((uint8_t)(reg >> 8));          /* address is big-endian on the wire */
  Wire.write((uint8_t)(reg & 0xFF));
  if (Wire.endTransmission(false) != 0) return false;   /* no stop: repeated start */

  if (Wire.requestFrom((int)gt911_addr, (int)len) != len) return false;
  for (size_t i = 0; i < len; i++) dst[i] = (uint8_t)Wire.read();
  return true;
}

static inline bool gt911_write_reg(uint16_t reg, uint8_t value)
{
  Wire.beginTransmission(gt911_addr);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)(reg & 0xFF));
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

/*  Looks for the controller at both addresses and reports what it found. Returns
 *  false only if neither answered with a plausible product ID.
 *
 *  `id` receives the four ID bytes as a printable string, which is "911" on a
 *  GT911 and "1158" or similar on the GT1158 some panels ship instead — worth
 *  seeing in the log rather than silently treating as a failure, since the
 *  coordinate registers are the same across the family. */
static inline bool gt911_begin(char *id, size_t idlen)
{
  const uint8_t tries[2] = { GT911_ADDR_INT_LOW, GT911_ADDR_INT_HIGH };

  for (int t = 0; t < 2; t++) {
    uint8_t raw[4] = { 0, 0, 0, 0 };
    gt911_addr = tries[t];
    if (!gt911_read_reg(GT911_REG_ID, raw, sizeof(raw))) continue;
    /*  Accept anything that looks like printable digits. A NACKed read comes back
     *  as 0xFF and an idle bus as 0x00, and neither passes this. */
    if (raw[0] < '0' || raw[0] > '9') continue;

    if (id && idlen) {
      size_t n = 0;
      for (; n < sizeof(raw) && n + 1 < idlen; n++) {
        if (raw[n] < 0x20 || raw[n] > 0x7E) break;
        id[n] = (char)raw[n];
      }
      id[n] = '\0';
    }
    gt911_write_reg(GT911_REG_STATUS, 0);    /* start from a clean slate */
    return true;
  }

  if (id && idlen) id[0] = '\0';
  return false;
}

/*  One touch point, in panel pixels. Returns false when nothing is down.
 *
 *  "No new sample" is not "no finger": the controller measures every 10 to 15 ms, and
 *  behind the moving sky ui_task asks as often as every 5 ms. Until the next sample the
 *  last one stands; taking the gap for a lifted finger cut every swipe into pieces of
 *  6 ms. A lift is a sample of its own, with no points in it. Should that one never
 *  come, the contact ends after GT911_HOLD_MS.
 *
 *  The controller's own configuration already reports in panel coordinates, so
 *  there is nothing to scale — but it is clamped anyway, because a controller
 *  configured for a different panel variant would otherwise hand poll_touch() a
 *  coordinate off the end of the screen and the swipe arithmetic would follow it.
 *
 *  Multi-touch is read and discarded: the UI is swipes and taps, and the first
 *  point is the one the finger is on. */
static inline bool gt911_read(int32_t *x, int32_t *y)
{
  static bool     held = false;                        /* the last sample had a finger */
  static int32_t  hx = 0, hy = 0;
  static uint32_t seen = 0;                            /* when it came                 */

  uint8_t    st    = 0;
  const bool fresh = gt911_read_reg(GT911_REG_STATUS, &st, 1) && (st & GT911_STAT_READY);

  if (!fresh) {
    if (held && millis() - seen > GT911_HOLD_MS) held = false;
  }
  else if ((st & GT911_STAT_COUNT) == 0) {
    held = false;
  }
  else {
    uint8_t p[8];
    if (gt911_read_reg(GT911_REG_POINT1, p, sizeof(p))) {
      int32_t px = (int32_t)((uint16_t)p[1] | ((uint16_t)p[2] << 8));
      int32_t py = (int32_t)((uint16_t)p[3] | ((uint16_t)p[4] << 8));

      if (px < 0) px = 0; else if (px > SCREEN_W - 1) px = SCREEN_W - 1;
      if (py < 0) py = 0; else if (py > SCREEN_H - 1) py = SCREEN_H - 1;

      hx   = px;
      hy   = py;
      held = true;
      seen = millis();
    }
  }

  /*  Acknowledged whether or not the point read succeeded. Skipping this on the
   *  failure path would leave the ready flag set forever and every later poll
   *  would return the same stale sample. */
  if (fresh) gt911_write_reg(GT911_REG_STATUS, 0);

  if (held) {
    if (x) *x = hx;
    if (y) *y = hy;
  }
  return held;
}

#endif /* GT911_H */

/*======================================================================================
 *  scd4x — see include/scd4x.h
 *====================================================================================*/
#include "scd4x.h"
#include "logring.h"

#include <math.h>

#define CMD_START_PERIODIC    0x21B1
#define CMD_READ_MEASUREMENT  0xEC05
#define CMD_STOP_PERIODIC     0x3F86      /* then 500 ms before the next command */
#define CMD_SET_T_OFFSET      0x241D
#define CMD_SET_PRESSURE      0xE000
#define CMD_DATA_READY        0xE4B8
#define CMD_SERIAL            0x3682
#define CMD_VARIANT           0x202F

static TwoWire    *bus     = NULL;
static bool        present = false;
static const char *variant = "SCD4x";

uint8_t scd4x_crc(const uint8_t *d, size_t n)
{
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < n; i++) {
    crc ^= d[i];
    for (int b = 0; b < 8; b++) {
      crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
  }
  return crc;
}

/*  A command with no argument. */
static bool cmd(uint16_t c)
{
  bus->beginTransmission(SCD4X_I2C_ADDR);
  bus->write((uint8_t)(c >> 8));
  bus->write((uint8_t)(c & 0xFF));
  return bus->endTransmission() == 0;
}

/*  A command with one 16-bit argument and its checksum. */
static bool cmd_arg(uint16_t c, uint16_t arg)
{
  uint8_t a[2] = { (uint8_t)(arg >> 8), (uint8_t)(arg & 0xFF) };

  bus->beginTransmission(SCD4X_I2C_ADDR);
  bus->write((uint8_t)(c >> 8));
  bus->write((uint8_t)(c & 0xFF));
  bus->write(a[0]);
  bus->write(a[1]);
  bus->write(scd4x_crc(a, 2));
  return bus->endTransmission() == 0;
}

/*  A command that answers with `words` 16-bit words, each followed by its checksum.
 *  The sensor wants a millisecond between the command and the read. Every word's
 *  checksum is verified; one bad one fails the whole read. */
static bool cmd_read(uint16_t c, uint16_t *out, int words)
{
  uint8_t raw[9];
  int     need = words * 3;

  if (need > (int)sizeof(raw)) return false;
  if (!cmd(c)) return false;
  delay(1);

  if ((int)bus->requestFrom((uint8_t)SCD4X_I2C_ADDR, (uint8_t)need) != need) {
    while (bus->available()) (void)bus->read();
    return false;
  }
  for (int i = 0; i < need; i++) raw[i] = (uint8_t)bus->read();

  for (int w = 0; w < words; w++) {
    if (scd4x_crc(&raw[w * 3], 2) != raw[w * 3 + 2]) return false;
    out[w] = (uint16_t)(((uint16_t)raw[w * 3] << 8) | raw[w * 3 + 1]);
  }
  return true;
}

static uint16_t t_offset_raw(float c)
{
  if (isnan(c) || c < 0.0f) c = 0.0f;
  if (c > 20.0f) c = 20.0f;
  return (uint16_t)lroundf(c * 65535.0f / 175.0f);
}

bool scd4x_begin(TwoWire *w, float t_offset_c)
{
  uint16_t r[3];

  bus     = w;
  present = false;
  if (!bus) return false;

  /*  Does anything answer at the address at all? This is the only step a board
   *  without the sensor pays for. */
  bus->beginTransmission(SCD4X_I2C_ADDR);
  if (bus->endTransmission() != 0) return false;

  /*  After a reset of the ESP32 alone the sensor is still in periodic measurement
   *  from the last run, and in that state it ignores the serial-number command.
   *  Stopping is harmless when it was idle. */
  cmd(CMD_STOP_PERIODIC);
  delay(500);

  /*  The serial number, three checksummed words: that they arrive with valid
   *  checksums is what tells an SCD4x from some other part at 0x62. */
  if (!cmd_read(CMD_SERIAL, r, 3)) {
    Log.println("scd4x: something answers at 0x62 but not with a valid serial number");
    return false;
  }
  const uint64_t serial = ((uint64_t)r[0] << 32) | ((uint64_t)r[1] << 16) | (uint64_t)r[2];

  variant = "SCD4x";
  if (cmd_read(CMD_VARIANT, r, 1)) {
    switch (r[0] & 0xF000) {
      case 0x0000: variant = "SCD40"; break;
      case 0x1000: variant = "SCD41"; break;
      case 0x5000: variant = "SCD43"; break;
      default:     break;
    }
  }

  bool ok_off = cmd_arg(CMD_SET_T_OFFSET, t_offset_raw(t_offset_c));
  delay(1);

  if (!cmd(CMD_START_PERIODIC)) {
    Log.println("scd4x: found, but the measurement would not start");
    return false;
  }

  present = true;
  Log.printf("scd4x: %s found, serial %04x%04x%04x, temperature offset %.1f degC%s, "
             "measuring every 5 s\n",
             variant, (unsigned)((serial >> 32) & 0xFFFF),
             (unsigned)((serial >> 16) & 0xFFFF), (unsigned)(serial & 0xFFFF),
             (double)t_offset_c, ok_off ? "" : " (NOT accepted)");
  return true;
}

bool scd4x_read(float *co2_ppm, float *t_c, float *rh_pct)
{
  uint16_t r[3];

  if (!present) return false;

  /*  The low eleven bits are zero while there is nothing new. Reading a
   *  measurement that is not there is answered with a NACK, so ask first. */
  if (!cmd_read(CMD_DATA_READY, r, 1)) return false;
  if ((r[0] & 0x07FF) == 0) return false;

  if (!cmd_read(CMD_READ_MEASUREMENT, r, 3)) return false;

  /*  0 ppm is what the first sample after a start can carry; it is not a reading. */
  if (r[0] == 0) return false;

  if (co2_ppm) *co2_ppm = (float)r[0];
  if (t_c)     *t_c     = -45.0f + 175.0f * (float)r[1] / 65535.0f;
  if (rh_pct)  *rh_pct  = 100.0f * (float)r[2] / 65535.0f;
  return true;
}

bool scd4x_set_pressure(float hpa)
{
  if (!present || isnan(hpa)) return false;
  if (hpa < 700.0f)  hpa = 700.0f;         /* the range the sensor accepts */
  if (hpa > 1200.0f) hpa = 1200.0f;
  return cmd_arg(CMD_SET_PRESSURE, (uint16_t)lroundf(hpa));
}

bool scd4x_set_t_offset(float t_offset_c)
{
  if (!present) return false;

  cmd(CMD_STOP_PERIODIC);
  delay(500);
  bool ok = cmd_arg(CMD_SET_T_OFFSET, t_offset_raw(t_offset_c));
  delay(1);
  if (!cmd(CMD_START_PERIODIC)) ok = false;

  Log.printf("scd4x: temperature offset %.1f degC %s\n", (double)t_offset_c,
             ok ? "set" : "NOT accepted");
  return ok;
}

const char *scd4x_variant(void) { return variant; }

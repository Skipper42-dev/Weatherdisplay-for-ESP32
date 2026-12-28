/*======================================================================================
 *  sensors — the indoor readings: an SCD4x (CO2, temperature, humidity) or a BME280
 *  (temperature, humidity, pressure), whichever is fitted
 *
 *  Read once a second by ui_task into bme_var and in_co2. The pin map of the bus is
 *  the board's (BME_I2C_SDA / SCL in the panel header); ui.cpp opens it.
 *====================================================================================*/
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include "tasks.h"
#include "settings.h"
#include "scd4x.h"
#include "logring.h"

/*  The BME280's address is set by its SDO pin: 0x76 low, 0x77 high. The library
 *  and the raw calibration read both use this one define. */
#define BME_I2C_ADDR        0x76

/*  How long the last values stand when the sensor has stopped delivering. */
#define INDOOR_STALE_MS     60000UL

static Adafruit_BME280 bme;
bme_var_t        bme_var;
bool             bme_ok = false;
bool             scd_ok = false;        /* an SCD4x was found; it then replaces the BME280 */
volatile float   in_co2 = NAN;          /* ppm from the SCD4x */

/*--------------------------------------------------------------------------------------
 *  The BME280's factory calibration, printed at boot as a diagnostic
 *
 *  Bosch trims every die and stores the coefficients in its NVM (0x88..0xA1 and
 *  0xE1..0xE7); the library applies them on every read. Two genuine parts cannot
 *  carry the same coefficients. Read over I2C directly, because the library keeps
 *  them private.
 *------------------------------------------------------------------------------------*/
static bool bme_read_block(uint8_t reg, uint8_t *dst, size_t n)
{
  Wire.beginTransmission((uint8_t)BME_I2C_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;      /* repeated start */
  if (Wire.requestFrom((uint8_t)BME_I2C_ADDR, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; i++) dst[i] = (uint8_t)Wire.read();
  return true;
}

static void bme_dump_calib(void)
{
  uint8_t a[26], b[7];          /* 0x88..0xA1 and 0xE1..0xE7 */
  char    hex[3 * 26 + 1];

  if (!bme_read_block(0x88, a, sizeof(a)) || !bme_read_block(0xE1, b, sizeof(b))) {
    Log.println("BME280 calib: could not be read");
    return;
  }

  for (size_t i = 0; i < sizeof(a); i++) sprintf(hex + 3 * i, "%02X ", a[i]);
  Log.printf("BME280 calib: 0x88 %s\n", hex);
  for (size_t i = 0; i < sizeof(b); i++) sprintf(hex + 3 * i, "%02X ", b[i]);
  Log.printf("BME280 calib: 0xE1 %s\n", hex);

  /*  H4 and H5 are signed 12-bit values sharing the middle byte 0xE5, hence the
   *  int8_t casts on the high bytes - they are what sign-extends them. */
  Log.printf("BME280 calib: T1=%u T2=%d T3=%d   H1=%u H2=%d H3=%u H4=%d H5=%d H6=%d\n",
             (unsigned)(a[0] | (a[1] << 8)),
             (int)(int16_t)(a[2] | (a[3] << 8)),
             (int)(int16_t)(a[4] | (a[5] << 8)),
             (unsigned)a[25],
             (int)(int16_t)(b[0] | (b[1] << 8)),
             (unsigned)b[2],
             (int)(int16_t)(((int8_t)b[3] << 4) | (b[4] & 0x0F)),
             (int)(int16_t)(((int8_t)b[5] << 4) | (b[4] >> 4)),
             (int)(int8_t)b[6]);
}

/*  Adafruit's defaults (normal mode, x16 oversampling on every channel, 0.5 ms
 *  standby) keep the die converting about 100 % of the time, and the heat
 *  reads as temperature high and - since RH is computed at the die temperature
 *  - humidity several per cent low. One conversion a second with modest
 *  oversampling is about 1.8 % duty; the noise it adds stays far below the
 *  part's absolute accuracy (+-0.5 degC, +-3 %RH, +-1 hPa). */
static void bme_start(void)
{
  bme.setSampling(Adafruit_BME280::MODE_NORMAL,
                  Adafruit_BME280::SAMPLING_X2,     /* temperature */
                  Adafruit_BME280::SAMPLING_X4,     /* pressure, for the history */
                  Adafruit_BME280::SAMPLING_X1,     /* humidity    */
                  Adafruit_BME280::FILTER_OFF,
                  Adafruit_BME280::STANDBY_MS_1000);
}

static uint32_t bme_last_ms = 0;           /* when it last delivered a measurement   */

/*  Whether the sensor is there and measuring. The library does not notice: without an
 *  answer it makes a temperature out of whatever is in its buffer, and one that has lost
 *  its supply for a moment is asleep and returns the same value for ever. Asleep, it is
 *  started again here; the calibration the library has is still the right one. */
static bool bme_measuring(void)
{
  static bool lost = false;
  uint8_t     r[3];                        /* ctrl_hum, status, ctrl_meas */

  const bool there = bme_read_block(0xF2, r, sizeof(r));
  if (there && (r[2] & 3) == Adafruit_BME280::MODE_NORMAL) {
    if (lost) Log.println("BME280: measuring again");
    lost = false;
    bme_last_ms = millis();
    return true;
  }
  if (!lost) Log.println(there ? "BME280: has been reset, starting it again" : "BME280: does not answer");
  lost = true;
  if (there) bme_start();
  return false;
}

/*  The per-unit correction from the settings (raw * gain + offset, default 1 and 0)
 *  is applied here, at the one point the sensor is read, so every consumer sees the
 *  same figure. Humidity is clamped to 0..100 % after it. */
void read_bme(void)
{
  float f;
  if (!bme_ok) return;

  if (!bme_measuring()) {
    /*  As for the SCD4x below: no value is better than an old one. */
    if (!isnan(bme_var.temperature) && millis() - bme_last_ms > INDOOR_STALE_MS) {
      Log.println("BME280: no measurement for a minute, indoor values withdrawn");
      bme_var.temperature = NAN;
      bme_var.pressure    = NAN;
      bme_var.humidity    = NAN;
    }
    return;
  }

  f = bme.readTemperature();
  if (!isnan(f)) bme_var.temperature = f * cfg.bme_t_gain + cfg.bme_t_off;

  f = bme.readPressure() / 100.0F;
  if (!isnan(f)) bme_var.pressure    = f * cfg.bme_p_gain + cfg.bme_p_off;

  f = bme.readHumidity();
  if (!isnan(f)) {
    f = f * cfg.bme_h_gain + cfg.bme_h_off;
    bme_var.humidity = (f < 0.0f) ? 0.0f : (f > 100.0f) ? 100.0f : f;
  }
}

/*--------------------------------------------------------------------------------------
 *  The SCD4x, on a device that has one instead of the BME280
 *
 *  Called once a second like read_bme(). The sensor has a new measurement every
 *  five seconds; in between this costs one three-byte status read.
 *
 *  The sensor has to be told the air pressure, because what it measures is how
 *  many CO2 molecules are in its cell and the same share of CO2 is fewer molecules
 *  in thinner air - about 1 % of the reading per 10 hPa. There is no barometer on
 *  such a device, so the pressure comes from OpenWeather. That figure is reduced
 *  to sea level; the barometric formula and the altitude from the settings turn it
 *  back into the pressure at the house. Without weather data yet, the standard
 *  atmosphere at that altitude is the best available and already most of the
 *  correction: altitude is worth 12 hPa per 100 m, the weather +-30 hPa in all.
 *------------------------------------------------------------------------------------*/
static float    scd_off_applied = NAN;     /* the temperature offset the sensor has  */
static uint32_t scd_last_ms     = 0;       /* when it last delivered a measurement   */

static float station_pressure_hpa(void)
{
  float p0 = (ow_have && !isnan(ow_var.pressure) && ow_var.pressure > 800.0f)
             ? ow_var.pressure : 1013.25f;
  return p0 * powf(1.0f - 2.25577e-5f * (float)cfg.altitude_m, 5.25588f);
}

void read_scd(void)
{
  static float p_sent = NAN;

  if (!scd_ok) return;

  /*  The offset was changed on the status page. Carried out here, not in the web
   *  handler, because this task owns the I2C bus; it stops the measurement for
   *  half a second, once. */
  if (cfg.scd_t_off != scd_off_applied) {
    scd4x_set_t_offset(cfg.scd_t_off);
    scd_off_applied = cfg.scd_t_off;
    p_sent = NAN;                          /* send the pressure again as well */
    return;
  }

  float p = station_pressure_hpa();
  if (isnan(p_sent) || fabsf(p - p_sent) >= 1.0f) {
    if (scd4x_set_pressure(p)) {
      Log.printf("scd4x: ambient pressure set to %.0f hPa (altitude %d m)\n",
                 (double)p, (int)cfg.altitude_m);
      p_sent = p;
    }
  }

  float co2, t, h;
  if (scd4x_read(&co2, &t, &h)) {
    bme_var.temperature = t;
    bme_var.humidity    = (h < 0.0f) ? 0.0f : (h > 100.0f) ? 100.0f : h;
    in_co2              = co2;
    scd_last_ms         = millis();
  }
  else if (!isnan(in_co2) && millis() - scd_last_ms > INDOOR_STALE_MS) {
    /*  Twelve measurements missed in a row: the sensor has gone. Showing the last
     *  figure for ever would be worse than showing none. */
    Log.println("scd4x: no measurement for a minute, indoor values withdrawn");
    bme_var.temperature = NAN;
    bme_var.humidity    = NAN;
    in_co2              = NAN;
  }
}

/*  The bus is already open (board_i2c_begin()); the SCD4x is specified for the
 *  400 kHz it runs at. */
void sensors_begin(void)
{
  bme_var.temperature = NAN;
  bme_var.pressure    = NAN;
  bme_var.humidity    = NAN;

  /*  An SCD4x is looked for first: with one, the weather and the climate page show
   *  CO2. Only without one is a BME280 looked for. */
  scd_ok          = scd4x_begin(&Wire, cfg.scd_t_off);
  scd_off_applied = cfg.scd_t_off;
  scd_last_ms     = millis();
  if (scd_ok) {
    Log.printf("Indoor sensor: %s (CO2, temperature, humidity); a BME280 is not "
               "looked for.\n", scd4x_variant());
  }
  else {
    bme_ok = bme.begin(BME_I2C_ADDR, &Wire);
  }

  /* A missing sensor only costs the indoor readings. */
  if (scd_ok) return;
  if (!bme_ok) {
    Log.print("No SCD4x and no BME280 found, BME280 sensor ID 0x");
    Log.println(bme.sensorID(), 16);
    Log.println("Continuing without indoor values.");
  }
  else {
    bme_start();
    bme_last_ms = millis();
    Log.printf("BME280 found, chip id 0x%02lX, one conversion a second\n",
               (unsigned long)bme.sensorID());
    bme_dump_calib();
    Log.println("");
  }
}

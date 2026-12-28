/*======================================================================================
 *  scd4x — Sensirion SCD40 / SCD41 / SCD43 CO2 sensor on I2C
 *
 *  A photoacoustic CO2 sensor that also reports temperature and relative humidity.
 *  The firmware prefers it over the BME280 when both are fitted: sensors.cpp looks for
 *  this part first and only then for the BME280.
 *
 *  Written out here rather than pulled in as a library because the part of the
 *  command set this needs is eight commands, each a 16-bit word with CRC-protected
 *  16-bit arguments, and a library would bring its own I2C framing layer for that.
 *  The command words and the scalings are those of the Sensirion data sheet.
 *
 *  The sensor measures by itself every five seconds once started ("periodic
 *  measurement"). While it does so it accepts only a handful of commands, which
 *  is why changing the temperature offset has to stop it first.
 *
 *  NOT thread-safe, like everything else on this bus: call it from the task that
 *  owns the I2C bus, which is ui_task.
 *====================================================================================*/
#ifndef SCD4X_H
#define SCD4X_H

#include <Arduino.h>
#include <Wire.h>

#define SCD4X_I2C_ADDR        0x62

/*  The offset the part ships with. It is what the sensor subtracts from its raw
 *  temperature to account for its own heat and that of the board around it. */
#define SCD4X_T_OFFSET_DEFAULT  4.0f

/*  Looks for the sensor, and if it answers with a valid serial number sets the
 *  temperature offset and starts the periodic measurement. Takes a little over half
 *  a second when a sensor is present, because a sensor that is still measuring from
 *  before a reset has to be stopped before it will identify itself; a few
 *  milliseconds when nothing answers at the address. */
bool scd4x_begin(TwoWire *w, float t_offset_c);

/*  Fetches a measurement if the sensor has a new one. Returns true and fills all
 *  three when it did; false (and leaves them alone) when there is nothing new yet
 *  or the transfer failed its checksum. A new one arrives every five seconds. */
bool scd4x_read(float *co2_ppm, float *t_c, float *rh_pct);

/*  Tells the sensor the air pressure it is working in, in hPa, which it needs to
 *  turn what it measures into ppm. Allowed while it is measuring. */
bool scd4x_set_pressure(float hpa);

/*  Changes the temperature offset. Stops the measurement, writes it and starts
 *  again, so it blocks for about half a second and the next reading is five
 *  seconds away. */
bool scd4x_set_t_offset(float t_offset_c);

/*  "SCD40", "SCD41", "SCD43", or "SCD4x" for one this code does not know. */
const char *scd4x_variant(void);

/*  The checksum over one 16-bit word: CRC-8, polynomial 0x31, start value 0xFF.
 *  Public so that a test can check it against the data sheet's example. */
uint8_t scd4x_crc(const uint8_t *d, size_t n);

#endif /* SCD4X_H */

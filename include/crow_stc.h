/*======================================================================================
 *  The board-control MCU of the Elecrow CrowPanel Advance 7" (hardware V1.3 - V1.5)
 *
 *  An STC8H1K28 on the shared I2C bus (GPIO 15/16) at address 0x30. It does what
 *  the Waveshare boards leave to an expander: the backlight (it switches the MT9201
 *  boost that drives the LED strings), the GT911's reset line (its P1.7), the
 *  speaker amplifier and the buzzer, and it reads the charger's status pins.
 *
 *  The protocol is one byte per write, no register address. Elecrow publishes no
 *  firmware and no command table; what is known comes from their own example code
 *  for these board versions (example/V1.3_and_V1.4_and_V1.5/Arduino, lesson-03 and
 *  lesson-05) and the readme beside the V1.5 schematic:
 *
 *      0 .. 245   backlight, 0 the brightest, 245 off - the opposite way round to
 *                 a PWM duty
 *      248        speaker amplifier on (not sent: the firmware has no audio)
 *      250        "activate touch": the touch reset, used by Elecrow's examples
 *                 only when the GT911 does not answer
 *
 *  Nothing else is sent. A byte outside that list may mean something the STC's
 *  firmware does not document.
 *
 *  Bus speed. Elecrow's examples send these bytes with Wire at its default
 *  100 kHz, before their touch driver takes the bus to 400 kHz. The STC's
 *  behaviour at 400 kHz is not documented, so stc_begin() tries 400 kHz first and
 *  falls back to 100 kHz for the whole bus if the STC does not answer; the boot log
 *  says which (panel_report()).
 *
 *  Written from the vendor's code and the V1.5 schematic (net names IO15_SDA_P2_4,
 *  IO16_SCL_P2_5, P1_7/TP_RST, P1_1/LED_BK_EN) on 10 Dec 2026, NOT yet run on the
 *  board.
 *====================================================================================*/
#ifndef CROW_STC_H
#define CROW_STC_H

#include <Arduino.h>
#include <Wire.h>

#define STC_ADDR            0x30
#define STC_BL_BRIGHTEST    0       /* backlight full                              */
#define STC_BL_OFF          245     /* backlight off                               */
#define STC_TOUCH_RESET     250     /* the GT911 reset Elecrow's recovery sends    */

/*  The STC is a second MCU: it starts with the board and may still be booting when
 *  setup() reaches the bus. Elecrow's examples wait 50 ms and then poll for it
 *  without a limit; this waits at most this long at each bus speed. */
#define STC_WAIT_MS         600

/*  The bus speed the STC answered at, in kHz; 0 until stc_begin() found it. */
static uint16_t stc_bus_khz = 0;

static inline bool stc_present(void)
{
  Wire.beginTransmission(STC_ADDR);
  return Wire.endTransmission() == 0;
}

static inline bool stc_cmd(uint8_t cmd)
{
  Wire.beginTransmission(STC_ADDR);
  Wire.write(cmd);
  return Wire.endTransmission() == 0;
}

static inline bool stc_wait(uint32_t ms)
{
  const uint32_t t0 = millis();
  do {
    if (stc_present()) return true;
    delay(10);
  } while (millis() - t0 < ms);
  return false;
}

/*  Finds the STC and switches the backlight off, so nothing lights the panel before
 *  the first frame is in the framebuffer. `khz` is the speed Wire was started at.
 *  False if the STC answered at neither speed. */
static inline bool stc_begin(uint16_t khz)
{
  delay(50);                                  /* as Elecrow's examples */
  if (stc_wait(STC_WAIT_MS)) {
    stc_bus_khz = khz;
  }
  else if (khz > 100) {
    Wire.setClock(100000);
    if (stc_wait(STC_WAIT_MS)) stc_bus_khz = 100;
  }
  if (!stc_bus_khz) return false;
  return stc_cmd(STC_BL_OFF);
}

static inline bool stc_backlight(bool on)
{
  return stc_cmd(on ? STC_BL_BRIGHTEST : STC_BL_OFF);
}

#endif /* CROW_STC_H */

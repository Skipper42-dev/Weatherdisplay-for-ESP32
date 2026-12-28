/*======================================================================================
 *  logring — the serial log, tee'd into a ring buffer so it can be read over HTTP
 *
 *  `Log` is a drop-in for `Serial`: it is a Print, so printf(), print() and
 *  println() all work, and it forwards every byte to Serial unchanged. The point
 *  is the copy it keeps on the side — the last LOG_RING_BYTES of output, in PSRAM
 *  — which /api/log serves. That turns "why did the fetch fail at four in the
 *  morning" from a question needing a USB cable into one needing a browser.
 *
 *  Every file in this project prints through `Log` rather than `Serial`. There is
 *  nothing stopping a direct Serial.print() from working, it simply will not show
 *  up in the ring, which makes the ring quietly incomplete — so don't.
 *
 *  People show this log to others when they ask for help. So it never says where the
 *  display stands or how its network is reached: no name of a WiFi network, no address of
 *  the display, the router or the MQTT server, no coordinates, no county, and distances in
 *  whole kilometres only. The display and the status page show all of that. What gives away
 *  the region stays: the gauge, the pollen region, the text of a warning.
 *
 *  If the PSRAM allocation fails the object degrades to a plain pass-through to
 *  Serial: printing keeps working and /api/log reports an empty ring. Logging must
 *  never be the thing that stops the display from starting.
 *====================================================================================*/
#ifndef LOGRING_H
#define LOGRING_H

#include <Arduino.h>
#include "panel_geom.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/*  How far back the log reaches: this firmware writes 75 to 95 kB an hour (measured on
 *  the -7C), so 768 kB are 8 to 10 hours, a night; 512 kB 5 to 7 hours; 64 kB 40 to 50
 *  minutes. The size is set per board by the PSRAM it has to spare (panel_geom.h). It is
 *  RAM, not a file: a restart empties it. */
#define LOG_RING_BYTES  ((size_t)PANEL_LOG_KB * 1024)

/*  Is `Serial` a USB CDC endpoint rather than a UART on this build?
 *
 *  It matters because the two fail in opposite directions. A UART always drains, so
 *  a write can wait safely. A CDC endpoint is drained by the host, so with no host
 *  attached a write waits for a timeout and the firmware stops being a weather
 *  display and becomes a thing that needs a PC plugged into it. The RGB builds set
 *  -DARDUINO_USB_CDC_ON_BOOT=1 in platformio.ini because the panel may not come up
 *  and the boot log is then the only thing you have; the ILI9488 build uses UART0.
 *
 *  Both HWCDC and USBCDC carry setTxTimeoutMs(), so this does not need to know which
 *  of the two the USB mode selected. HardwareSerial does not, hence the guard. */
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
  #define LOG_SERIAL_IS_CDC   1
#else
  #define LOG_SERIAL_IS_CDC   0
#endif

/*  0 = a serial write never blocks; anything it cannot hand over is dropped. See
 *  the long note in LogRing::begin() for why that is the right default and what it
 *  costs. */
#define LOG_TX_TIMEOUT_MS   0

class LogRing : public Print
{
public:
  /*  Starts Serial at `baud` and allocates the ring. Call it first in setup(),
   *  before anything that might want to print. */
  void begin(unsigned long baud);

  size_t write(uint8_t c) override;
  size_t write(const uint8_t *buf, size_t n) override;

  /*  The ring as at most two contiguous spans, OLDEST FIRST: span 0 then span 1,
   *  either of which may be empty. Handing out pointers rather than copying lets
   *  the web handler stream straight out of PSRAM.
   *
   *  The spans are only coherent while no one is writing, which cannot be
   *  guaranteed — a line arriving mid-send appends to the ring and, once it has
   *  wrapped, overwrites the oldest bytes the handler may not have sent yet. The
   *  worst case is a garbled first line in the dump, which is an acceptable price
   *  for not blocking three tasks' logging for the length of an HTTP response. */
  void spans(const uint8_t **p0, size_t *n0,
             const uint8_t **p1, size_t *n1) const;

  size_t   size(void)    const { return _count; }
  uint32_t dropped(void) const { return _dropped; }   /* bytes overwritten */

private:
  /*  True when the next character begins a line and therefore needs a timestamp.
   *  Starts true so the very first line is stamped too. */
  bool _at_line_start = true;
  void stamp(void);

  void push(const uint8_t *p, size_t n);

  uint8_t          *_buf     = nullptr;
  size_t            _head    = 0;      /* next byte to write */
  size_t            _count   = 0;      /* bytes held, <= LOG_RING_BYTES */
  volatile uint32_t _dropped = 0;
  SemaphoreHandle_t _mux     = nullptr;
};

extern LogRing Log;

#endif /* LOGRING_H */

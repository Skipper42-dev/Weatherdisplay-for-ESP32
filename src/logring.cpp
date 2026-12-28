/*======================================================================================
 *  logring — see include/logring.h
 *====================================================================================*/
#include "logring.h"
#include <string.h>

LogRing Log;

void LogRing::begin(unsigned long baud)
{
  Serial.begin(baud);

#if LOG_SERIAL_IS_CDC
  /*  On the RGB builds Serial is USB CDC, not a UART, and a UART is the only one of
   *  the two that drains whether or not anybody is listening. A CDC endpoint is
   *  drained by the HOST: with no host, or with the port closed, the TX ring fills
   *  after a couple of hundred bytes and every write after that blocks for
   *  tx_timeout_ms, which defaults to 100 - long enough to hang the boot, or whichever
   *  task logs next.
   *
   *  Zero means a write that cannot be accepted is dropped instead of waited on, so
   *  nothing in this firmware can ever block on a serial port. The cost is that output
   *  written while no host is attached is lost rather than buffered - the right trade
   *  here, because the ring below keeps the last hours regardless and /api/log serves it
   *  over the network. The ring, not the cable, is the real log. */
  Serial.setTxTimeoutMs(LOG_TX_TIMEOUT_MS);
#endif

  _mux = xSemaphoreCreateMutex();
  _buf = (uint8_t *)ps_malloc(LOG_RING_BYTES);

  if (!_buf) {
    /*  Straight to Serial, not through write(): the ring does not exist yet and
     *  this is the one message that explains why it never will. */
    Serial.println("log: ring allocation failed, serial only");
  }
}

/*  Every line is stamped with seconds since boot, emitted lazily at the first
 *  character after a newline so a printf that spans several write() calls still
 *  gets exactly one stamp: the gap between two adjacent lines is what says which of
 *  them took the time. It costs ten to fourteen characters a line in the ring. */
void LogRing::stamp(void)
{
  char ts[20];                         /* "[4294967.295] " is the longest */
  uint32_t ms = millis();
  int len = snprintf(ts, sizeof(ts), "[%3lu.%03lu] ",
                     (unsigned long)(ms / 1000), (unsigned long)(ms % 1000));
  Serial.write((const uint8_t *)ts, len);
  if (_buf) push((const uint8_t *)ts, len);
}

size_t LogRing::write(const uint8_t *buf, size_t n)
{
  if (!n) return 0;

  /*  Taken once around the whole call, not once per push, so a stamp can never be
   *  separated from the line it belongs to by another task's output. On the board whose
   *  Serial is a UART a long line holds it for 20 ms and more. Whoever does not get it
   *  writes to Serial alone: without the lock the ring is not to be touched. */
  if (_mux && xSemaphoreTake(_mux, pdMS_TO_TICKS(100)) != pdTRUE) return Serial.write(buf, n);

  /*  ONE Serial call per line, not one per byte: cheaper on a UART, and on USB CDC each
   *  call can cost a timeout (see begin()). Lines rather than the whole buffer, because
   *  the stamp has to go in front of each one and a single printf can carry several. */
  size_t w = 0;
  size_t i = 0;

  while (i < n) {
    if (_at_line_start) {
      _at_line_start = false;
      stamp();
    }

    size_t j = i;
    while (j < n && buf[j] != '\n') j++;
    if (j < n) j++;                    /* take the newline with its own line */

    w += Serial.write(buf + i, j - i);
    if (_buf) push(buf + i, j - i);
    if (buf[j - 1] == '\n') _at_line_start = true;
    i = j;
  }

  if (_mux) xSemaphoreGive(_mux);
  return w;
}

size_t LogRing::write(uint8_t c)
{
  return write(&c, 1);
}

/*  Appends, overwriting the oldest bytes once full. A write longer than the whole
 *  ring keeps only its tail, which is the useful end of it. */
void LogRing::push(const uint8_t *p, size_t n)
{
  if (n >= LOG_RING_BYTES) {
    p += n - LOG_RING_BYTES;
    _dropped += n - LOG_RING_BYTES;
    n = LOG_RING_BYTES;
  }

  size_t first = LOG_RING_BYTES - _head;        /* room before the wrap */
  if (first > n) first = n;

  memcpy(_buf + _head, p, first);
  if (n > first) memcpy(_buf, p + first, n - first);

  _head = (_head + n) % LOG_RING_BYTES;

  if (_count + n > LOG_RING_BYTES) {
    _dropped += (uint32_t)(_count + n - LOG_RING_BYTES);
    _count = LOG_RING_BYTES;
  }
  else _count += n;
}

void LogRing::spans(const uint8_t **p0, size_t *n0,
                    const uint8_t **p1, size_t *n1) const
{
  *p0 = *p1 = nullptr;
  *n0 = *n1 = 0;
  if (!_buf || !_count) return;

  /*  tail is where the oldest retained byte sits. While the ring has not yet
   *  filled, head == count and tail is 0, so the second span stays empty. */
  size_t tail = (_head + LOG_RING_BYTES - _count) % LOG_RING_BYTES;

  if (tail + _count <= LOG_RING_BYTES) {
    *p0 = _buf + tail;
    *n0 = _count;
  }
  else {
    *p0 = _buf + tail;
    *n0 = LOG_RING_BYTES - tail;
    *p1 = _buf;
    *n1 = _count - *n0;
  }
}

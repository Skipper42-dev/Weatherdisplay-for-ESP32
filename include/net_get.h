/*======================================================================================
 *  net_get - one HTTP(S) request, mostly a GET, with the whole reply in PSRAM
 *
 *  What most of the data sources need: a connection of its own with the certificate
 *  checked (tls.h), a line in the log about what it cost, the body in a PSRAM buffer
 *  that goes away by itself. The radar and the official warnings keep one connection
 *  open over several requests and so have their own code.
 *
 *      NetReply r;
 *      if (!net_get({ "elbe", ELBE_BUF_MAX, 10000 }, url, r, msg, sizeof(msg))) return false;
 *      ... r.data, r.len ...
 *
 *  The URL is never logged: some of them carry a key. Neither is the extra header.
 *====================================================================================*/
#pragma once
#include <Arduino.h>

/*  Collects what is written to it in a buffer. HTTPClient::writeToStream() into one of
 *  these undoes the chunking of a chunked reply; reading the socket does not. */
class BufSink : public Stream {
public:
  BufSink(void *buf, size_t cap) : _buf((uint8_t *)buf), _cap(cap) {}
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *d, size_t n) override
  {
    if (_len + n > _cap) { n = _cap - _len; _over = true; }
    if (n) { memcpy(_buf + _len, d, n); _len += n; }
    return n;
  }
  int  available() override { return 0; }
  int  read() override      { return -1; }
  int  peek() override      { return -1; }
  void flush() override     { }

  size_t length() const     { return _len; }
  bool   overflowed() const { return _over; }
  bool   starved() const    { return _lack; }      /* no memory for all of it (GrowSink)  */

protected:
  uint8_t *_buf;
  size_t   _cap;
  size_t   _len  = 0;
  bool     _over = false, _lack = false;
};

/*  The same in a buffer of its own in PSRAM, which grows with the reply up to `max`. Most
 *  servers do not say how long theirs will be, and room for the longest one there may be is
 *  missing elsewhere for as long as the fetch takes. */
class GrowSink : public BufSink {
public:
  explicit GrowSink(size_t max, size_t first = 8 * 1024) : BufSink(nullptr, 0), _most(max), _first(first) {}
  ~GrowSink();
  GrowSink(const GrowSink &) = delete;
  GrowSink &operator=(const GrowSink &) = delete;
  using BufSink::write;
  size_t write(const uint8_t *d, size_t n) override;

  const char *text(void);             /* with a '\0' behind it                        */
  char       *take(void);             /* hands it to the caller, heap_caps_free() it;
                                         null: no memory                              */
private:
  size_t _most, _first;
};

struct NetGet {
  const char *name;                   /* in the log                                   */
  size_t      max;                    /* the largest reply worth having, in bytes     */
  uint32_t    timeout_ms;             /* for a gap in the reply, not for all of it    */
  const char *accept = nullptr;       /* an Accept header                             */
  const char *agent  = nullptr;       /* a User-Agent instead of HTTPClient's own     */
  const char *hname  = nullptr;       /* one more header, e.g. an API key that does   */
  const char *hvalue = nullptr;       /* not belong in the URL; never logged          */
  size_t      errmax = 0;             /* keep up to this much of what comes with an
                                         HTTP error, in `data`; 0 = nothing           */
  const char *post   = nullptr;       /* JSON to send: a POST instead of a GET        */
  size_t      likely = 0;             /* room to begin with if the server does not say how
                                         long the reply is. A buffer that has to grow takes
                                         up to three times as much for a moment       */
};

struct NetReply {
  char  *data = nullptr;              /* with a '\0' behind it                        */
  size_t len  = 0;
  int    code = 0;                    /* HTTP, or HTTPClient's negative error; 0 = the
                                         request was not made or the body not complete */
  NetReply() = default;
  NetReply(const NetReply &) = delete;
  NetReply &operator=(const NetReply &) = delete;
  ~NetReply() { drop(); }

  void  drop(void);                   /* gives the buffer back                        */
  char *take(void)                    /* hands it to the caller, heap_caps_free() it  */
  {
    char *p = data;
    data = nullptr;
    len  = 0;
    return p;
  }
};

/*  True with the whole body of a 200 in `r`. Otherwise `err` says why, in a few words, and
 *  `r.data` is null unless g.errmax asked for the server's own words and there were any. A
 *  connection that is refused within two seconds is tried once more. */
bool net_get(const NetGet &g, const char *url, NetReply &r, char *err, size_t errlen);

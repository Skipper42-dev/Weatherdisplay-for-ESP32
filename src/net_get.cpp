/*======================================================================================
 *  net_get - see include/net_get.h
 *====================================================================================*/
#include "net_get.h"
#include "settings.h"
#include "tls.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <esp_heap_caps.h>

void NetReply::drop(void)
{
  heap_caps_free(data);
  data = nullptr;
  len  = 0;
}

GrowSink::~GrowSink() { heap_caps_free(_buf); }

size_t GrowSink::write(const uint8_t *d, size_t n)
{
  if (_len + n > _cap && _cap < _most) {
    const size_t want = min(_most, max(_len + n, _cap ? 2 * _cap : _first));
    uint8_t     *b    = (uint8_t *)heap_caps_realloc(_buf, want + 1, MALLOC_CAP_SPIRAM);
    if (b) { _buf = b; _cap = want; }
    else _lack = true;
  }
  return BufSink::write(d, n);
}

const char *GrowSink::text(void)
{
  if (!_buf) return "";
  _buf[_len] = '\0';
  return (const char *)_buf;
}

char *GrowSink::take(void)
{
  char *p = (char *)heap_caps_realloc(_buf, _len + 1, MALLOC_CAP_SPIRAM);
  if (!p) p = (char *)_buf;            /* it could not be cut down                     */
  if (p) p[_len] = '\0';
  _buf = nullptr;
  _cap = _len = 0;
  return p;
}

static bool get_once(const NetGet &g, const char *url, NetReply &r, char *err, size_t errlen)
{
  r.drop();
  r.code = 0;
  err[0] = '\0';
  if (WiFi.status() != WL_CONNECTED) { strlcpy(err, L("kein WLAN", "no WiFi"), errlen); return false; }

  const bool       sec = tls_is_https(url);
  TlsProbe         probe(g.name, sec);               /* before the clients: see tls.h */
  WiFiClient       plain;
  TlsClient        tls;
  HTTPClient       h;
  if (sec) tls_trust(tls);
  h.setConnectTimeout(8000);
  h.setTimeout(g.timeout_ms);
  h.setReuse(false);
  /*  The BSH answers with a 301 to where the data really are; for a GET following is
   *  harmless whatever the code. */
  h.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  h.setRedirectLimit(4);
  if (!(sec ? h.begin(tls, url) : h.begin(plain, url))) {
    strlcpy(err, "begin() failed", errlen);
    return false;
  }
  if (g.accept) h.addHeader("Accept", g.accept);
  if (g.agent)  h.setUserAgent(g.agent);
  if (g.hname && g.hvalue) h.addHeader(g.hname, g.hvalue);

  if (g.post) h.addHeader("Content-Type", "application/json");
  r.code = g.post ? h.POST((uint8_t *)g.post, strlen(g.post)) : h.GET();
  probe.result(r.code, sec ? &tls : nullptr);
  if (r.code != HTTP_CODE_OK) {
    if (r.code > 0) snprintf(err, errlen, "HTTP %d", r.code);
    else snprintf(err, errlen, "%s (%d)", r.code == HTTPC_ERROR_READ_TIMEOUT
                  ? L("keine Antwort", "no answer") : L("keine Verbindung", "no connection"), r.code);
    /*  What the server says about it, if wanted. Cut off or incomplete is good enough
     *  here, and none at all is no further error. */
    if (r.code > 0 && g.errmax && h.getSize() != 0) {
      r.data = (char *)heap_caps_malloc(g.errmax + 1, MALLOC_CAP_SPIRAM);
      if (r.data) {
        BufSink sink(r.data, g.errmax);
        h.writeToStream(&sink);
        r.len = sink.length();
        r.data[r.len] = '\0';
        if (!r.len) r.drop();
      }
    }
    h.end();
    return false;
  }

  /*  As much as the server announces; if it does not (chunked), it grows with what comes. */
  const int  said = h.getSize();
  const bool big  = said > 0 && (size_t)said > g.max;
  GrowSink   sink(said > 0 ? (size_t)said : g.max, said > 0 ? (size_t)said : g.likely ? g.likely : 16 * 1024);
  const int  got  = big ? 0 : h.writeToStream(&sink);
  h.end();

  r.len = sink.length();
  if (big || (sink.overflowed() && !sink.starved()))
    snprintf(err, errlen, L("Antwort größer als %u kB", "reply larger than %u kB"), (unsigned)(g.max / 1024));
  else if (sink.starved())
    snprintf(err, errlen, "no PSRAM for the reply (after %u kB)", (unsigned)(r.len / 1024));
  else if (got < 0)
    snprintf(err, errlen, "read error %d after %u bytes", got, (unsigned)r.len);
  else if (!(r.data = sink.take()))
    strlcpy(err, "no PSRAM for the reply", errlen);
  if (!err[0]) return true;
  r.len  = 0;
  r.code = 0;
  return false;
}

/*  Some servers reset a connection now and then while it is being set up - the one with
 *  the aurora data about every fourth - and take the next one. So such a failure gets a
 *  second try at once instead of minutes later. Only a quick one: waiting twice for a
 *  server that does not answer would hold up net_task for nothing. */
bool net_get(const NetGet &g, const char *url, NetReply &r, char *err, size_t errlen)
{
  const uint32_t t0 = millis();

  if (get_once(g, url, r, err, errlen)) return true;
  if (r.code >= 0 || r.code == HTTPC_ERROR_READ_TIMEOUT || millis() - t0 > 2000) return false;
  delay(1000);
  return get_once(g, url, r, err, errlen);
}

/*======================================================================================
 *  web_queue — the library's web server with a queue that a browser cannot block
 *
 *  Used by the status page (webserver.cpp) and by the setup portal (wifi_portal.cpp).
 *====================================================================================*/
#ifndef WEB_QUEUE_H
#define WEB_QUEUE_H

#include <WebServer.h>

/*  The library's web server serves one connection after the other, in the order they come,
 *  and lets four wait. Both go wrong with a browser at the other end:
 *
 *    * What comes on top of the four the network stack drops without an answer. The browser
 *      asks again after 1, 3, 7 and 15 s and gives up after 21 s, an upload with it. The
 *      four are used up quickly: browsers give up connections while they are still being
 *      opened, several with every page they load, and the stack keeps each of those for
 *      20 s as one that waits (TCP_SYN_RCVD_TIMEOUT).
 *    * Browsers open connections in reserve and send nothing over them. Each one holds the
 *      server for 5 s when its turn comes. And of those fully open only six can wait
 *      (CONFIG_LWIP_TCP_ACCEPTMBOX_SIZE); the next one is turned down.
 *
 *  So the queue is longer here, and up to WEB_PLACES connections are taken in from it at a
 *  time: the first to have sent something is served, a silent one only keeps its place, and
 *  loses it when somebody else needs it.
 *
 *  The stack has 16 connections for everything (CONFIG_LWIP_MAX_ACTIVE_TCP): 9 that wait,
 *  3 taken in and 1 being served leave three for the downloads and MQTT. */
#define WEB_PORT       80
#define WEB_WAITING    9
#define WEB_PLACES     3
#define WEB_SILENT_MS  5000                     /* as in the library, HTTP_MAX_DATA_WAIT */
#define WEB_GRACE_MS   250                      /* for the first bytes, however many wait */

class QueueWebServer : public WebServer {
public:
  QueueWebServer() : WebServer(WEB_PORT) {}

  /*  Not in the constructor: that runs before the network stack is up. */
  void begin_queued(void)
  {
    _server = NetworkServer(WEB_PORT, WEB_WAITING);
    begin();
  }

protected:
  /*  handleClient() asks for the next connection whenever it has none. It gets one that has
   *  something to read, or an empty one: come back later. */
  NetworkClient &acceptClient() override
  {
    place_t *next = NULL, *silent = NULL;
    bool     room = false;

    for (place_t &p : places) {
      /* What has sent something is kept, however old: it may have come while the server was
       * busy with somebody else for longer than WEB_SILENT_MS. */
      if (p.c.fd() >= 0 && p.c.available() <= 0 &&
          (!p.c.connected() || millis() - p.since > WEB_SILENT_MS)) p.c = NetworkClient();
      if (p.c.fd() < 0) {
        p.c     = _server.accept();
        p.since = millis();
      }
      if (p.c.fd() < 0)            room = true;
      else if (p.c.available() > 0) { if (!next   || (int32_t)(p.since - next->since)   < 0) next   = &p; }
      else                          { if (!silent || (int32_t)(p.since - silent->since) < 0) silent = &p; }
    }

    _currentClient = NetworkClient();
    if (next) {
      _currentClient = next->c;
      next->c        = NetworkClient();
    }
    else if (!room && silent && millis() - silent->since > WEB_GRACE_MS && _server.hasClient())
      silent->c = NetworkClient();              /* the next call gives its place away */
    return _currentClient;
  }

private:
  struct place_t {
    NetworkClient c;
    uint32_t      since = 0;
  };
  place_t places[WEB_PLACES];
};

#endif

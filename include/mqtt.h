/*======================================================================================
 *  mqtt — the display as a device in Home Assistant
 *
 *  Publishes what the display knows to an MQTT broker and announces every value
 *  through Home Assistant's MQTT discovery, so the sensors appear there on their own,
 *  grouped under one device. Three commands come back the other way: restart, show a
 *  page, and switch the backlight.
 *
 *  THE TOPICS, all below one prefix (the default is PANEL_HOSTNAME):
 *
 *      <base>/status      "online" / "offline"; retained, and the broker publishes
 *                         "offline" by itself if the display vanishes (last will)
 *      <base>/indoor      one JSON object per group of values, each published every
 *      <base>/outdoor     interval_s seconds; a value that is not known is null
 *      <base>/air
 *      <base>/pollen
 *      <base>/rain        with the weather warnings and the official ones
 *      <base>/tide
 *      <base>/aurora
 *      <base>/device
 *      <base>/display     page and backlight; also published the moment either changes
 *      <base>/off         nothing, ever: what belongs to a page that is switched off has
 *                         this as its availability topic
 *      <base>/cmd/page        a page by its name in either language ("Wetter", "Rain
 *                             radar" ...) or its number, 0 = the weather page
 *      <base>/cmd/backlight   "ON" / "OFF"
 *      <base>/cmd/restart     any payload
 *
 *      homeassistant/<kind>/<device id>/<entity>/config    discovery, retained
 *
 *  WHERE IT RUNS. Everything that touches the network happens in net_task, through
 *  mqtt_loop() and mqtt_poll(), and nowhere else. That is deliberate: on the RGB
 *  panels the picture is only stable with our own network work on core 1 (see
 *  NET_CORE in main.cpp), and a client library with a task of its own would put a
 *  second source of network and memory traffic somewhere that has not been tested.
 *  The price is that a command waits for the fetch net_task is in: a second or two as a
 *  rule, up to a minute when a server is slow.
 *
 *  The broker is plain MQTT on the local network, user name and password, no TLS:
 *  the Mosquitto add-on's defaults. A new password is first tried with a test
 *  login (key_check.h) and then stored encrypted (secret_store.h); it reaches the
 *  display over the status page's plain HTTP.
 *====================================================================================*/
#ifndef MQTT_H
#define MQTT_H

#include <Arduino.h>

#define MQTT_HOST_LEN   64
#define MQTT_USER_LEN   33
#define MQTT_PASS_LEN   65
#define MQTT_BASE_LEN   49

#define MQTT_INTERVAL_MIN_S    10
#define MQTT_INTERVAL_MAX_S  3600

/*  The largest packet this module ever builds, topic and payload together. The
 *  client's buffer is this size; mqtt_discovery() and mqtt_state() return false for a
 *  message that would not fit. */
#define MQTT_PACKET_MAX     1024
#define MQTT_TOPIC_MAX       128
#define MQTT_PAYLOAD_MAX     800

typedef struct {
  bool     enabled;
  char     host[MQTT_HOST_LEN];     /* the broker: an IP address, or a name the
                                       router's DNS knows. A ".local" name will
                                       usually not resolve from the ESP32.        */
  uint16_t port;                    /* 1883                                       */
  char     user[MQTT_USER_LEN];     /* empty = connect without credentials        */
  char     pass[MQTT_PASS_LEN];
  char     base[MQTT_BASE_LEN];     /* the topic prefix                           */
  uint16_t interval_s;              /* seconds between two publications of a group */
} mqtt_cfg_t;

/*  The groups of values, one topic each. */
enum {
  MQTT_G_INDOOR = 0,
  MQTT_G_OUTDOOR,
  MQTT_G_AIR,
  MQTT_G_POLLEN,
  MQTT_G_RAIN,
  MQTT_G_TIDE,
  MQTT_G_AURORA,
  MQTT_G_DEVICE,
  MQTT_G_DISPLAY,
  MQTT_G_COUNT
};

/*  Reads the stored configuration. Call once, after WiFi is up and before the tasks
 *  start. Opens no connection; mqtt_loop() does that. */
void mqtt_begin(void);

/*  A copy of the configuration in force, password included. Safe from any task. */
void mqtt_cfg_get(mqtt_cfg_t *out);

/*  Validates, stores and puts into force a new configuration; net_task reconnects
 *  with it on its next pass. With keep_pass the stored password is kept and in->pass
 *  is ignored - which is how the status page saves a form whose password field was
 *  left empty. Anything that had to be corrected is described in err. Returns
 *  whether anything changed. Safe from any task. */
bool mqtt_cfg_set(const mqtt_cfg_t *in, bool keep_pass, char *err, size_t errlen);

/*  A test login with c's host, port, user and password, under a client id of its
 *  own so that the running session stays up. True if the broker accepts it;
 *  either way msg says what happened, in the page's language. net_task only. */
bool mqtt_test(const mqtt_cfg_t *c, char *msg, size_t msglen);

/*  net_task, once per pass: connects and reconnects, announces the entities,
 *  publishes what is due and carries out commands. Returns at once when MQTT is
 *  switched off. Blocks for a few seconds at most, and only while a connection
 *  attempt to an unreachable broker times out. */
void mqtt_loop(void);

/*  net_task, from inside a long fetch: keeps the session alive and takes commands,
 *  publishes nothing. */
void mqtt_poll(void);

/*  Announces every entity again on the next pass - for a change of the names it
 *  gives them, which is a change of language. Safe from any task. */
void mqtt_rediscover(void);

/*----- for the status page ----------------------------------------------------------*/
bool        mqtt_enabled(void);          /* switched on, and a broker is set       */
bool        mqtt_connected(void);
const char *mqtt_status_text(void);      /* "aus", "verbunden", or why not          */
uint32_t    mqtt_sent(void);             /* messages published since boot           */

/*----- the messages themselves ------------------------------------------------------
 *  Pure functions of the display's data: they build a message and send nothing.
 *  Each returns false if the message would not fit the buffers it was given, or -
 *  mqtt_state() only - if the data could not be read just now.
 *------------------------------------------------------------------------------------*/
int  mqtt_entity_count(void);
bool mqtt_discovery(int i, char *topic, size_t tlen, char *payload, size_t plen);
bool mqtt_state(int group, char *topic, size_t tlen, char *payload, size_t plen);

#endif /* MQTT_H */

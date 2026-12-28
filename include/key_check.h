/*======================================================================================
 *  key_check — testing new keys and passwords before they are stored
 *
 *  The status page hands new API keys, a new web password or a
 *  new MQTT login to keyjob_submit_*(), which only queues it and returns. net_task
 *  picks the job up between two fetches (keyjob_poll()), tries the key against the
 *  real service, and only if that works stores it, encrypted (secret_store.h), and
 *  puts it into force. The page asks keyjob_status() every second until the job is
 *  done and then shows the outcome - or the reason it was not stored.
 *
 *  Why in net_task: a test is one or two TLS connections, 10 to 20 kB of DRAM each
 *  while open. In net_task they run one after another with the regular fetches, as
 *  every other connection does, instead of on top of a radar download.
 *
 *  THE TESTS
 *    OpenWeather  One Call 3.0 for the display's own position, with everything but
 *                 "current" excluded: the call the display really makes, so a key
 *                 without the One Call subscription fails here and not later.
 *    Google       Geocoding (the caption) and Geolocation (the position) - the key
 *                 must have both APIs enabled.
 *    FlightAware  one AeroAPI flight-status query (/flights/DLH400 over two hours),
 *                 the kind the aircraft page makes; it is billed like any other.
 *    MQTT         a login at the broker under a client id of its own, so the
 *                 running session is not thrown out.
 *    web password not tested, only its length; the page has the user type it twice.
 *
 *  Nothing reaches the eFuse unless all tests of the job have passed and the page
 *  sent burn=1, which it does only after its confirmation dialog.
 *====================================================================================*/
#ifndef KEY_CHECK_H
#define KEY_CHECK_H

#include <Arduino.h>
#include "mqtt.h"

enum {
  KEYJOB_IDLE = 0,
  KEYJOB_QUEUED,
  KEYJOB_CHECKING,
  KEYJOB_OK,
  KEYJOB_ERROR
};

/*  Once, from setup(). */
void keyjob_begin(void);

/*  A new set from the "Zugangsdaten" card. NULL = leave as it is; for google, aero and
 *  webpw, "" removes it. burn: the user has agreed to the eFuse key being written.
 *  Returns false - with the reason in err - when a job is still running or a
 *  value is malformed; then nothing was queued. *id identifies the job. */
bool keyjob_submit_keys(const char *ow, const char *google, const char *aero, const char *webpw,
                        bool burn, char *err, size_t errlen, uint32_t *id);

/*  A new MQTT configuration with a new password. */
bool keyjob_submit_mqtt(const mqtt_cfg_t *c, bool burn, char *err, size_t errlen,
                        uint32_t *id);

/*  The current or last job: its id, KEYJOB_*, and what came of it. */
void keyjob_status(uint32_t *id, uint8_t *state, char *msg, size_t msglen);

/*  net_task, every pass and between two radar frames: runs a queued job. Returns at once
 *  when there is none. */
void keyjob_poll(void);
bool keyjob_due(void);                /* there is one: keyjob_poll() would run it */

#endif /* KEY_CHECK_H */

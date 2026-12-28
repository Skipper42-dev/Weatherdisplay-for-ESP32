/*======================================================================================
 *  secret_store — API keys and passwords, encrypted in NVS under a key in eFuse
 *
 *  WHAT IS KEPT HERE (NVS namespace "secrets", one entry each):
 *      "ow"        OpenWeather API key            set on the status page, tested first
 *      "google"    Google API key (optional)      set on the status page, tested first
 *      "aero"      FlightAware AeroAPI key (opt.) set on the status page, tested first;
 *                  the aircraft page's third source of routes (flights.h)
 *      "mqtt"      MQTT broker password           MQTT card, tested by a test login
 *      "wifi"      WiFi password                  setup portal or WLAN card
 *      "wifi_new"  WiFi password not yet tried    WLAN card; promoted after a join
 *      "webpw"     the status page's password     only as a keyed hash, see sec_crypto.h
 *
 *  THE KEY. The first time something is to be stored - and only after the page has
 *  asked and been told yes - sec_provision() writes 32 random bytes into a free
 *  eFuse key block of the chip with the purpose HMAC_UP. eFuse writes are
 *  permanent: the block stays used for good. The IDF read-protects such a block as
 *  it writes it, so from then on the key can only be USED, by the HMAC peripheral,
 *  never read - not by this firmware, not by any other, not over USB. The blobs in
 *  NVS are therefore useless anywhere but on this chip.
 *
 *  What this protects against: someone with the flash contents - a read-out over
 *  USB, a stolen board's flash chip, a backup of the NVS partition. What it does not:
 *  firmware running on this chip, which can ask the HMAC peripheral like we do, and
 *  the keys while in use, which are in RAM (the forecast URL holds the OpenWeather
 *  key). Flash encryption and secure boot would close that, at the price of a
 *  development board that cannot be reflashed freely.
 *
 *  A board that is replaced, or a flash erase, means entering the keys again; the
 *  eFuse key stays and is reused.
 *====================================================================================*/
#ifndef SECRET_STORE_H
#define SECRET_STORE_H

#include <Arduino.h>
#include "sec_crypto.h"

#define SEC_OW        "ow"
#define SEC_GOOGLE    "google"
#define SEC_AERO      "aero"
#define SEC_MQTT      "mqtt"
#define SEC_WIFI      "wifi"
#define SEC_WIFI_NEW  "wifi_new"
#define SEC_WEBPW     "webpw"

/*  Looks for the HMAC key in eFuse and logs what it found. Then moves any password
 *  still stored in plain text (WiFi, MQTT - from before the key existed) into the
 *  encrypted store. Before WiFi and before anything reads a secret. */
void sec_begin(void);

/*  True once the eFuse key exists; nothing can be stored before. */
bool sec_ready(void);

/*  The eFuse key block in use (0..5), or -1. */
int  sec_block(void);

/*  How many eFuse key blocks are still unused. */
int  sec_free_blocks(void);

/*  True when the eFuse is only emulated in RAM (CONFIG_EFUSE_VIRTUAL): a test
 *  build, whose key is gone at the next reset. */
bool sec_virtual(void);

/*  Burns the key, once. Returns true if the key exists afterwards (including when
 *  it already did); otherwise false with the reason, in the page's language. */
bool sec_provision(char *err, size_t errlen);

/*  Stores value under name, encrypted. "" erases the entry. False if the store is
 *  not ready, the value is longer than SEC_VALUE_MAX or the write failed. */
bool sec_put(const char *name, const char *value);

/*  Reads and decrypts name into out (NUL-terminated). False - with out = "" - if
 *  it is not set, or does not decrypt (another chip, damaged). */
bool sec_get(const char *name, char *out, size_t cap);

/*  Whether name holds an entry (without decrypting it). */
bool sec_has(const char *name);

/*  Erases name. */
void sec_erase(const char *name);

/*  The last four characters of a stored value, behind dots, for the page to show
 *  WHICH key is stored without showing the key: "••••a3f9". "" if not set. */
void sec_hint(const char *name, char *out, size_t cap);

/*  The status page's password. Set with "" removes it. Check is constant-time and
 *  false when no password is set. */
bool sec_webpw_set(const char *pw);
bool sec_webpw_isset(void);
bool sec_webpw_check(const char *pw);

#endif /* SECRET_STORE_H */

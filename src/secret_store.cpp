/*======================================================================================
 *  secret_store — see include/secret_store.h and include/sec_crypto.h
 *====================================================================================*/
#include "secret_store.h"
#include <Preferences.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_efuse.h"
#include "esp_hmac.h"
#include "esp_random.h"
#include "sdkconfig.h"
#include "logring.h"
#include "settings.h"            /* L() */

#define SEC_NS  "secrets"

static int               key_block = -1;      /* 0..5 = BLOCK_KEY0..5 */
static SemaphoreHandle_t prov_mux  = NULL;

/*----- the one primitive -----------------------------------------------------------*/
static bool hw_hmac(const uint8_t *msg, size_t len, uint8_t out[32])
{
  if (key_block < 0) return false;
  return esp_hmac_calculate((hmac_key_id_t)(HMAC_KEY0 + key_block), msg, len, out) == ESP_OK;
}

/*----- the eFuse key ---------------------------------------------------------------*/
static bool find_key(void)
{
  esp_efuse_block_t b;
  if (!esp_efuse_find_purpose(ESP_EFUSE_KEY_PURPOSE_HMAC_UP, &b)) return false;
  key_block = (int)b - (int)EFUSE_BLK_KEY0;
  return true;
}

int sec_free_blocks(void)
{
  int n = 0;
  for (int b = EFUSE_BLK_KEY0; b < EFUSE_BLK_KEY_MAX; b++)
    if (esp_efuse_key_block_unused((esp_efuse_block_t)b)) n++;
  return n;
}

bool sec_virtual(void)
{
#ifdef CONFIG_EFUSE_VIRTUAL
  return true;
#else
  return false;
#endif
}

bool sec_ready(void) { return key_block >= 0; }
int  sec_block(void) { return key_block; }

/*  A password that was stored in plain text - by the setup portal before the key
 *  existed, or by an older firmware - is sealed and the plain copy removed. */
static void adopt_plain(const char *ns, const char *key, const char *name)
{
  Preferences p;
  if (!p.begin(ns, false)) return;
  if (p.isKey(key)) {
    String v = p.getString(key, "");
    bool ok = v.length() ? sec_put(name, v.c_str()) : true;
    if (ok) {
      p.remove(key);
      Log.printf("secrets: %s password moved from plain text into the encrypted store\n", ns);
    }
    else {
      Log.printf("secrets: could not seal the %s password - left as it was\n", ns);
    }
    for (size_t i = 0; i < v.length(); i++) v[i] = 0;
  }
  p.end();
}

static void adopt_all(void)
{
  adopt_plain("wificfg", "pass", SEC_WIFI);
  adopt_plain("mqtt",    "pass", SEC_MQTT);
}

void sec_begin(void)
{
  if (!prov_mux) prov_mux = xSemaphoreCreateMutex();

  /*  Opening read-write creates the namespace, so the read-only opens that follow
   *  do not each log "nvs_open failed: NOT_FOUND" on a fresh device. */
  {
    Preferences p;
    p.begin(SEC_NS, false);
    p.end();
  }

  if (find_key()) {
    esp_efuse_block_t b = (esp_efuse_block_t)(EFUSE_BLK_KEY0 + key_block);
    Log.printf("secrets: HMAC key in eFuse BLOCK_KEY%d%s%s\n", key_block,
               esp_efuse_get_key_dis_read(b) ? ", read-protected" : " - NOT read-protected!",
               sec_virtual() ? " (virtual eFuse: lost at reset)" : "");
    adopt_all();
  }
  else {
    Log.printf("secrets: no HMAC key in eFuse yet (%d of 6 key blocks free) - "
               "nothing stored until the first save on the status page\n", sec_free_blocks());
  }

  const char *names[] = { SEC_OW, SEC_GOOGLE, SEC_AERO, SEC_MQTT, SEC_WIFI, SEC_WEBPW };
  String s;
  for (const char *n : names) if (sec_has(n)) { s += ' '; s += n; }
  Log.printf("secrets: stored:%s\n", s.length() ? s.c_str() : " none");
}

bool sec_provision(char *err, size_t errlen)
{
  if (err && errlen) err[0] = 0;
  if (sec_ready()) return true;
  if (prov_mux) xSemaphoreTake(prov_mux, portMAX_DELAY);

  bool ok = sec_ready() || find_key();       /* another task may have just done it */
  if (!ok) {
    esp_efuse_block_t b = esp_efuse_find_unused_key_block();
    if (b == EFUSE_BLK_KEY_MAX) {
      snprintf(err, errlen, "%s", L("kein freier eFuse-Schlüsselblock",
                                    "no free eFuse key block"));
    }
    else {
      /*  With WiFi running the RNG draws on RF noise: true random numbers. All
       *  zeros is the one value esp_efuse_write_key() would take for "unused". */
      uint8_t k[32];
      uint8_t any = 0;
      esp_fill_random(k, sizeof(k));
      for (size_t i = 0; i < sizeof(k); i++) any |= k[i];
      if (!any) esp_fill_random(k, sizeof(k));

      esp_err_t e = esp_efuse_write_key(b, ESP_EFUSE_KEY_PURPOSE_HMAC_UP, k, sizeof(k));
      sec_wipe(k, sizeof(k));

      if (e != ESP_OK) {
        snprintf(err, errlen, L("eFuse-Schreiben fehlgeschlagen (%s)",
                                "eFuse write failed (%s)"), esp_err_to_name(e));
        Log.printf("secrets: eFuse key write to BLOCK_KEY%d failed: %s\n",
                   (int)b - (int)EFUSE_BLK_KEY0, esp_err_to_name(e));
      }
      else if (!find_key()) {
        snprintf(err, errlen, "%s", L("eFuse-Schlüssel nach dem Schreiben nicht gefunden",
                                      "eFuse key not found after writing"));
      }
      else {
        uint8_t t[32];
        ok = hw_hmac((const uint8_t *)"S3T-selftest", 12, t);
        if (!ok) {
          snprintf(err, errlen, "%s", L("HMAC-Einheit verweigert den neuen Schlüssel",
                                        "the HMAC unit refuses the new key"));
          key_block = -1;
        }
        Log.printf("secrets: HMAC key burned into eFuse BLOCK_KEY%d%s, self-test %s\n",
                   (int)b - (int)EFUSE_BLK_KEY0,
                   esp_efuse_get_key_dis_read(b) ? " (read-protected)" : "",
                   ok ? "passed" : "FAILED");
      }
    }
  }
  if (prov_mux) xSemaphoreGive(prov_mux);

  if (ok) adopt_all();
  return ok;
}

/*----- values ----------------------------------------------------------------------*/
bool sec_put(const char *name, const char *value)
{
  if (!value || !*value) { sec_erase(name); return true; }
  if (!sec_ready()) return false;

  uint8_t nonce[SEC_NONCE], blob[SEC_BLOB_MAX];
  esp_fill_random(nonce, sizeof(nonce));
  size_t n = sec_seal(hw_hmac, name, nonce, (const uint8_t *)value, strlen(value),
                      blob, sizeof(blob));
  if (!n) return false;

  Preferences p;
  bool ok = p.begin(SEC_NS, false) && p.putBytes(name, blob, n) == n;
  p.end();
  sec_wipe(blob, sizeof(blob));
  if (!ok) Log.printf("secrets: writing \"%s\" failed\n", name);
  return ok;
}

bool sec_get(const char *name, char *out, size_t cap)
{
  if (cap) out[0] = 0;
  Preferences p;
  if (!p.begin(SEC_NS, true)) return false;
  uint8_t blob[SEC_BLOB_MAX];
  size_t  n = p.getBytesLength(name);
  if (n == 0 || n > sizeof(blob)) { p.end(); return false; }
  p.getBytes(name, blob, n);
  p.end();

  if (!sec_ready()) {
    Log.printf("secrets: \"%s\" is stored, but there is no eFuse key to open it\n", name);
    return false;
  }
  if (sec_open(hw_hmac, name, blob, n, out, cap) < 0) {
    Log.printf("secrets: \"%s\" does not decrypt - written on another chip, or damaged\n", name);
    return false;
  }
  return true;
}

bool sec_has(const char *name)
{
  Preferences p;
  if (!p.begin(SEC_NS, true)) return false;
  bool k = p.isKey(name);
  p.end();
  return k;
}

void sec_erase(const char *name)
{
  Preferences p;
  if (!p.begin(SEC_NS, false)) return;
  if (p.isKey(name)) p.remove(name);
  p.end();
}

void sec_hint(const char *name, char *out, size_t cap)
{
  char v[SEC_VALUE_MAX + 1];
  if (cap) out[0] = 0;
  if (!sec_get(name, v, sizeof(v))) return;
  size_t l = strlen(v);
  snprintf(out, cap, "••••%s", l > 8 ? v + l - 4 : "");
  sec_wipe(v, sizeof(v));
}

/*----- the web password --------------------------------------------------------------*/
bool sec_webpw_set(const char *pw)
{
  if (!pw || !*pw) { sec_erase(SEC_WEBPW); return true; }
  if (!sec_ready()) return false;

  uint8_t blob[SEC_PW_BLOB];
  blob[0] = SEC_VER;
  esp_fill_random(blob + 1, SEC_NONCE);
  if (!sec_pw_hash(hw_hmac, blob + 1, pw, blob + 1 + SEC_NONCE)) return false;

  Preferences p;
  bool ok = p.begin(SEC_NS, false) && p.putBytes(SEC_WEBPW, blob, sizeof(blob)) == sizeof(blob);
  p.end();
  return ok;
}

bool sec_webpw_isset(void)
{
  return sec_has(SEC_WEBPW);
}

bool sec_webpw_check(const char *pw)
{
  uint8_t blob[SEC_PW_BLOB], t[32];
  Preferences p;
  if (!p.begin(SEC_NS, true)) return false;
  size_t n = p.getBytesLength(SEC_WEBPW);
  if (n == sizeof(blob)) p.getBytes(SEC_WEBPW, blob, n);
  p.end();
  if (n != sizeof(blob) || blob[0] != SEC_VER || !sec_ready()) return false;
  if (!sec_pw_hash(hw_hmac, blob + 1, pw ? pw : "", t)) return false;
  return sec_equal(t, blob + 1 + SEC_NONCE, SEC_TAG);
}

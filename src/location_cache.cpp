/*======================================================================================
 *  location_cache — see include/location_cache.h
 *====================================================================================*/
#include "location_cache.h"
#include "logring.h"

#include <Preferences.h>
#include <math.h>
#include <string.h>

#define LOC_NVS_NS   "loccache"

/*  Its own namespace rather than a corner of "wificfg": clearing the stored WiFi
 *  credentials should not also throw the position away, and if the user does
 *  reprovision onto a different network the SSID check invalidates it anyway. */
static Preferences prefs;

bool loc_cache_load(loc_cache_t *out)
{
  if (!out) return false;
  memset(out, 0, sizeof(*out));

  if (!prefs.begin(LOC_NVS_NS, true)) return false;

  String ssid = prefs.getString("ssid", "");
  String addr = prefs.getString("addr", "");
  double lat  = prefs.getDouble("lat", 0.0);
  double lon  = prefs.getDouble("lon", 0.0);
  uint32_t when = (uint32_t)prefs.getULong("when", 0);
  prefs.end();

  /*  A (0, 0) fix is what the geolocation library returns when it fails, so it
   *  must never be mistaken for a position in the Gulf of Guinea. */
  if (!ssid.length() || (fabs(lat) < 0.001 && fabs(lon) < 0.001)) return false;

  out->lat  = lat;
  out->lon  = lon;
  out->when = when;
  strlcpy(out->ssid,    ssid.c_str(), sizeof(out->ssid));
  strlcpy(out->address, addr.c_str(), sizeof(out->address));
  out->valid = true;
  return true;
}

bool loc_cache_usable(const loc_cache_t *c, const char *ssid, uint32_t now,
                      uint32_t max_age_s, const char **reason)
{
  const char *why = "no stored position";
  bool        ok  = false;

  if (!c || !c->valid) {
    why = "no stored position";
  }
  else if (!c->ssid[0]) {
    why = "stored position has no network name";
  }
  else if (!ssid || !*ssid) {
    why = "current network name unknown";
  }
  else if (strcmp(c->ssid, ssid) != 0) {
    why = "WiFi network changed";
  }
  else if (now < 1000000000UL || c->when == 0 || now <= c->when) {
    /*  See the header: no usable clock means no usable internet either. */
    why = "same network, age unknown - keeping it";
    ok  = true;
  }
  else if ((now - c->when) >= max_age_s) {
    why = "stored position is past its refresh interval";
  }
  else {
    why = "same network and still fresh";
    ok  = true;
  }

  if (reason) *reason = why;
  return ok;
}

bool loc_cache_store(const char *ssid, double lat, double lon,
                     const char *address, uint32_t now)
{
  if (!ssid || !*ssid) return false;
  if (fabs(lat) < 0.001 && fabs(lon) < 0.001) return false;

  if (!prefs.begin(LOC_NVS_NS, false)) {
    Log.println("[loc] NVS open failed, the position will not be remembered");
    return false;
  }

  bool ok = true;
  ok &= (prefs.putString("ssid", ssid) > 0);
  ok &= (prefs.putDouble("lat", lat) > 0);
  ok &= (prefs.putDouble("lon", lon) > 0);
  ok &= (prefs.putString("addr", address ? address : "") > 0);
  /*  Written last and deliberately not checked the same way: a `when` of 0 is a
   *  legitimate value meaning "clock was not set", and putULong returns the byte
   *  count, which is non-zero either way. */
  prefs.putULong("when", now);
  prefs.end();

  return ok;
}

void loc_cache_forget(void)
{
  if (!prefs.begin(LOC_NVS_NS, false)) return;
  prefs.clear();
  prefs.end();
  Log.println("[loc] stored position erased");
}

/*======================================================================================
 *  wifi_portal — credentials in NVS, with a captive-portal setup AP as the fallback
 *
 *  Built on the core's own WiFi, DNSServer, WebServer and Preferences, so there is
 *  no third-party dependency to break on the next Arduino-ESP32 release.
 *====================================================================================*/
#ifndef WIFI_PORTAL_H
#define WIFI_PORTAL_H

#include <Arduino.h>

/*  Networks in a list to choose from, in the portal and on the status page: names, each
 *  counted once however many access points have it, the strongest first. */
#define WIFI_LIST_MAX  32

/*  Progress reporting, so the caller can put it on whatever display it has.
 *  `title` names the phase; the three lines are details and may be empty. */
typedef void (*wifi_ui_cb)(const char *title, const char *l1,
                           const char *l2, const char *l3);

/*  Optional: puts the setup instructions on the display itself - the access
 *  point's name and password and the address of the setup page - so that it can
 *  show them as QR codes. When given, it replaces the ui() call for that one
 *  screen; every other message still goes to ui(). `pass` is "" for an open AP. */
typedef void (*wifi_ap_ui_cb)(const char *ssid, const char *pass, const char *url);

/*  Connects with the credentials stored in NVS. If none are stored, or they no
 *  longer work, opens a setup access point with a captive portal and blocks until
 *  a network has actually been joined; the working credentials are then saved.
 *  While the portal is open and nobody is connected to it, the stored network is
 *  tried again every minute, so a router that starts later than the display is
 *  enough. After the portal the display restarts once, to have its memory back.
 *  Always returns true — it does not give up, because without WiFi there is
 *  nothing for the display to show.
 *
 *  ap_pass must be at least 8 characters for WPA2, or "" for an open AP. The
 *  password is shown on the display, so a protected AP costs the user nothing and
 *  keeps their home WiFi password off the air in the clear. */
bool wifi_connect_or_portal(const char *ap_ssid, const char *ap_pass,
                            uint32_t connect_timeout_ms, wifi_ui_cb ui,
                            wifi_ap_ui_cb ap_ui = nullptr);

/*  Erases the stored credentials so the next boot opens the portal. */
void wifi_forget_credentials(void);

/*  The SSID currently stored in NVS, or "" if none. */
String wifi_stored_ssid(void);

/*  Whether a password is stored with it - for a page that must not show it. */
bool wifi_stored_pass_set(void);

/*  Sets a network to switch to at the next start. It is tried first then and
 *  replaces the stored network only if it can be joined; if not, the display goes
 *  back to the stored one and wifi_last_note() says so. An empty `pass` keeps the
 *  stored password when `ssid` is the network already stored, and means an open
 *  network otherwise. The password is kept encrypted (secret_store.h), so a new
 *  one needs the secure storage set up. Returns false, with the reason in `err`,
 *  for an SSID of 0 or more than 32 bytes, a password that is neither empty nor
 *  8..63 characters - the lengths WPA2 allows - or no secure storage. */
bool wifi_store_credentials(const char *ssid, const char *pass, char *err, size_t errlen);

/*  What became of the last switch asked for on the status page, in the page's
 *  language; "" if none was asked for since this start. */
const char *wifi_last_note(void);

#endif /* WIFI_PORTAL_H */

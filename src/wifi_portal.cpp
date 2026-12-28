/*======================================================================================
 *  wifi_portal — see include/wifi_portal.h
 *
 *  Flow: read NVS -> try to connect -> on failure raise a WPA2 setup AP running a
 *  DNS wildcard and a small web form -> user picks an SSID and types the password
 *  -> we actually verify the credentials before storing them, so a typo cannot be
 *  saved and leave the display stuck in a boot loop. Meanwhile the stored network is
 *  tried again now and then; when it is back, the portal closes by itself.
 *====================================================================================*/
#include "wifi_portal.h"
#include "app.h"          /* restart_now() */
#include "logring.h"
#include "web_queue.h"

#include <DNSServer.h>
#include <Preferences.h>
#include "settings.h"     /* L(): the portal speaks the language of the settings */
#include <WiFi.h>
#include <esp_system.h>
#include "secret_store.h"

#define NVS_NAMESPACE  "wificfg"
#define DNS_PORT       53
#define MAX_SCAN       24
#define RETRY_MS       60000UL        /* the stored network, while the portal is open */

static Preferences  prefs;
static QueueWebServer *server = nullptr;
static DNSServer   *dns      = nullptr;
static wifi_ui_cb   ui_cb    = nullptr;
static wifi_ap_ui_cb ap_ui_cb = nullptr;

static String       scan_html;        /* <option> list, rebuilt on rescan   */
static String       last_error;       /* on the form until the next try     */
static String       want_ssid;        /* typed into the form, being tried;  */
static String       want_pass;        /* "" while there is none             */
static bool         want_new = false; /* just sent, not tried yet           */
static String       ap_ip_str;
static const char  *ap_ssid_s = "";
static const char  *ap_pass_s = "";
static uint32_t     connect_ms = 20000;
static String       note;             /* what became of a switch asked for on the
                                         status page; wifi_last_note()            */

/*--------------------------------------------------------------------------------*/

static void ui(const char *t, const char *a = "", const char *b = "",
               const char *c = "")
{
    Log.printf("[wifi] %s | %s | %s | %s\n", t, a, b, c);
    if (ui_cb) ui_cb(t, a, b, c);
}

static String esc(const String &s)
{
    String o;
    o.reserve(s.length() + 8);
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        switch (c) {
            case '&':  o += F("&amp;");  break;
            case '<':  o += F("&lt;");   break;
            case '>':  o += F("&gt;");   break;
            case '"':  o += F("&quot;"); break;
            case '\'': o += F("&#39;");  break;
            default:   o += c;
        }
    }
    return o;
}

/*  Scan and build the <option> list: strongest first, one entry per SSID. The
 *  same network usually appears several times (2.4 and 5 GHz, mesh nodes). */
static String scan_options(void)
{
    int n = WiFi.scanNetworks();           /* < 0 if it failed: no entry, like none found */

    int m = (n > MAX_SCAN) ? MAX_SCAN : n;
    int idx[MAX_SCAN];
    for (int i = 0; i < m; i++) idx[i] = i;
    for (int i = 0; i < m; i++)
        for (int j = i + 1; j < m; j++)
            if (WiFi.RSSI(idx[j]) > WiFi.RSSI(idx[i])) {
                int t = idx[i]; idx[i] = idx[j]; idx[j] = t;
            }

    String out, seen;
    for (int k = 0; k < m; k++) {
        String s = WiFi.SSID(idx[k]);
        if (!s.length()) continue;                 /* hidden */
        String tag = "\n" + s + "\n";
        if (seen.indexOf(tag) >= 0) continue;      /* already listed */
        seen += tag;

        bool open = (WiFi.encryptionType(idx[k]) == WIFI_AUTH_OPEN);
        out += "<option value=\"" + esc(s) + "\">" + esc(s) +
               "  (" + String(WiFi.RSSI(idx[k])) + " dBm" +
               (open ? L(", offen", ", open") : "") + ")</option>";
    }
    WiFi.scanDelete();
    return out.length() ? out
                        : String("<option value=\"\">") + L("-- keine Netzwerke gefunden --",
                                                              "-- no networks found --") + "</option>";
}

static String page(void)
{
    String h = F("<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
                 "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
                 "<title>WiFi setup</title><style>"
                 "body{font-family:system-ui,-apple-system,sans-serif;margin:0;"
                 "padding:24px;background:#13171c;color:#e8edf2}"
                 "h1{font-size:19px;margin:0 0 4px}"
                 "p.sub{margin:0 0 20px;color:#93a2b1;font-size:14px}"
                 "label{display:block;margin:16px 0 5px;font-size:13px;color:#93a2b1}"
                 "select,input{width:100%;box-sizing:border-box;padding:11px;"
                 "font-size:16px;border:1px solid #2c3945;border-radius:6px;"
                 "background:#1b212a;color:#e8edf2}"
                 "button{margin-top:22px;width:100%;padding:13px;font-size:16px;"
                 "font-weight:600;border:0;border-radius:6px;background:#0d6a7d;"
                 "color:#fff}"
                 ".err{margin:0 0 16px;padding:11px;border-radius:6px;"
                 "background:#33240f;color:#e9a765;font-size:14px}"
                 "a{color:#4fc3d7;font-size:14px}"
                 "</style></head><body>");
    h += String("<h1>") + L("Wetterdisplay", "Weather display") + "</h1>"
         "<p class=\"sub\">" + L("W&auml;hlen Sie das WLAN, mit dem es sich verbinden soll.",
                                  "Choose the network it should join.") + "</p>";

    if (last_error.length()) h += "<div class=\"err\">" + esc(last_error) + "</div>";

    h += String("<form method=\"POST\" action=\"/save\">"
                "<label for=\"s\">") + L("Netzwerk", "Network") + "</label>"
         "<select id=\"s\" name=\"s\">";
    h += scan_html;
    h += String("</select><label for=\"p\">") + L("Passwort", "Password") + "</label>"
         "<input id=\"p\" name=\"p\" type=\"password\" autocomplete=\"off\">"
         "<button type=\"submit\">" + L("Verbinden", "Connect") + "</button></form>"
         "<p><a href=\"/?rescan=1\">" + L("Erneut suchen", "Rescan networks") + "</a></p>"
         "</body></html>";
    return h;
}

static void show_instructions(void)
{
    String l1 = String(L("WLAN verbinden:  ", "Join WiFi:  ")) + ap_ssid_s;
    String l2 = (ap_pass_s && *ap_pass_s) ? (String(L("Passwort:  ", "Password:  ")) + ap_pass_s)
                                          : String(L("(offenes Netz)", "(open network)"));
    String l3 = String(L("Dann öffnen  http://", "Then open  http://")) + ap_ip_str;
    if (ap_ui_cb) {
        String url = String("http://") + ap_ip_str;
        Log.printf("[wifi] WiFi setup | %s | %s | %s\n", l1.c_str(), l2.c_str(), l3.c_str());
        ap_ui_cb(ap_ssid_s, ap_pass_s, url.c_str());
        return;
    }
    ui(L("WLAN einrichten", "WiFi setup"), l1.c_str(), l2.c_str(), l3.c_str());
}

/*  One turn for whoever is connected to the portal. */
static void portal_serve(void)
{
    dns->processNextRequest();
    server->handleClient();
}

/*  With the portal open it goes on serving meanwhile: phones ask again and again whether
 *  they are online, and after some seconds without a server the queue would be full and
 *  the page with the result turned down. Ends early when the form was sent once more. */
static bool try_connect(const String &ssid, const String &pass, uint32_t timeout_ms)
{
    WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : (const char *)nullptr);
    uint32_t t0 = millis();
    while (millis() - t0 < timeout_ms) {
        if (WiFi.status() == WL_CONNECTED) return true;
        if (server) {
            portal_serve();
            if (want_new) return false;
        }
        delay(server ? 2 : 100);
    }
    return false;
}

/*  The password goes into the encrypted store once its eFuse key exists. Before
 *  that - only ever on the very first start, from the setup portal - it is kept in
 *  plain text, and sec_provision() moves it over as soon as the key has been written. */
static void store(const String &ssid, const String &pass)
{
    prefs.begin(NVS_NAMESPACE, false);
    prefs.putString("ssid", ssid);
    if (sec_ready() && sec_put(SEC_WIFI, pass.c_str())) {
        if (prefs.isKey("pass")) prefs.remove("pass");
    }
    else {
        prefs.putString("pass", pass);
    }
    prefs.end();
}

static String stored_pass(void)
{
    char b[SEC_VALUE_MAX + 1];
    if (sec_get(SEC_WIFI, b, sizeof(b))) {
        String s(b);
        sec_wipe(b, sizeof(b));
        return s;
    }
    prefs.begin(NVS_NAMESPACE, true);
    String p = prefs.getString("pass", "");
    prefs.end();
    return p;
}

/*--------------------------------------------------------------------------------
 *  HTTP handlers
 *------------------------------------------------------------------------------*/

/*  While a network is being tried. It asks again by itself, and gets the form with the
 *  reason when it did not work. */
static String page_joining(void)
{
    return String(F("<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
                    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
                    "<meta http-equiv=\"refresh\" content=\"3;url=/\">"
                    "<title>Connecting</title></head><body style=\""
                    "font-family:system-ui,sans-serif;background:#13171c;"
                    "color:#e8edf2;padding:24px\"><h1>")) +
           L("Verbinde ...", "Connecting...") + "</h1><p>" +
           L("Verbinde mit <b>", "Joining <b>") + esc(want_ssid) + "</b>.</p><p>" +
           L("Klappt es, verschwindet dieses Einrichtungs-WLAN und das Display "
             "macht von selbst weiter. Wenn nicht, kehrt diese Seite mit dem "
             "Grund zur&uuml;ck.",
             "If it works, this setup network disappears and the display "
             "carries on by itself. If not, this page returns with the "
             "reason.") + "</p></body></html>";
}

static void handle_root(void)
{
    if (want_ssid.length()) {                /* no scan either: it fails meanwhile */
        server->send(200, "text/html", page_joining());
        return;
    }
    if (server->hasArg("rescan")) {
        ui(L("WLAN einrichten", "WiFi setup"), L("Suche ...", "Scanning..."), "", "");
        scan_html  = scan_options();
        last_error = "";
        show_instructions();
    }
    server->send(200, "text/html", page());
}

static void handle_save(void)
{
    last_error = "";
    if (!server->arg("s").length()) {
        last_error = L("Bitte zuerst ein Netzwerk wählen.", "Pick a network first.");
        server->sendHeader("Location", "/", true);
        server->send(302, "text/plain", "");
        return;
    }
    want_ssid = server->arg("s");            /* also in place of one being tried: */
    want_pass = server->arg("p");            /* a password typed anew             */
    want_new  = true;

    /*  Answer before touching the radio: joining a network as STA can move the
     *  AP to another channel and drop this client mid-response. */
    server->send(200, "text/html", page_joining());
    server->client().flush();
    delay(250);
    server->client().stop();
}

/*  Tries what was typed into the form. Called from run_portal() and not by handle_save(),
 *  because the server serves nobody else as long as it is inside a handler. */
static bool join_wanted(void)
{
    bool ok;
    do {
        want_new = false;
        ui(L("WLAN einrichten", "WiFi setup"), L("Verbinde mit:", "Trying to join:"), want_ssid.c_str(), "");
        ok = try_connect(want_ssid, want_pass, connect_ms);
        if (!ok) {
            WiFi.disconnect(false, false);
            delay(200);
        }
    } while (want_new);

    if (ok) {
        store(want_ssid, want_pass);
    }
    else {
        last_error = String(L("Keine Verbindung mit \"", "Could not join \"")) + want_ssid +
                     L("\" - falsches Passwort oder außer Reichweite.",
                       "\" - wrong password, or out of range.");
        show_instructions();
    }
    for (size_t i = 0; i < want_pass.length(); i++) want_pass[i] = 0;
    want_pass = "";
    want_ssid = "";
    return ok;
}

static void handle_not_found(void)
{
    /*  Anything else, including the OS connectivity probes (generate_204,
     *  hotspot-detect.html, connecttest.txt), is bounced to the form, which is
     *  what makes the phone pop the page up by itself. */
    server->sendHeader("Location", String("http://") + ap_ip_str + "/", true);
    server->send(302, "text/plain", "");
}

/*--------------------------------------------------------------------------------
 *  Portal
 *------------------------------------------------------------------------------*/

/*  After a power cut the router often takes longer to start than this display, and then
 *  the portal is open although the network is fine. So the stored one is tried again
 *  every minute - while nobody is connected to the portal, because the access point has
 *  to follow the radio to another channel. True once it is joined. */
static bool stored_is_back(const String &ssid, const String &pass)
{
    static uint32_t since = 0;             /* of the attempt, or of the last one's end */
    static bool     trying = false;
    const uint32_t  now = millis();

    if (!ssid.length()) return false;
    if (!since) since = now;
    if (!trying) {
        if (now - since < RETRY_MS || WiFi.softAPgetStationNum()) return false;
        Log.printf("[wifi] trying \"%s\" again\n", ssid.c_str());
        WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : (const char *)nullptr);
        trying = true;
        since  = now;
        return false;
    }
    if (WiFi.status() == WL_CONNECTED) return true;
    if (now - since > connect_ms || WiFi.softAPgetStationNum() ||
        (now - since > 5000 && WiFi.status() == WL_NO_SSID_AVAIL)) {
        WiFi.disconnect(false, false);     /* or it goes on by itself, and no scan works */
        trying = false;
        since  = now;
    }
    return false;
}

static void run_portal(const String &ssid, const String &pass)
{
    WiFi.disconnect(false, false);           /* a scan fails while it is still trying */

    WiFi.mode(WIFI_AP_STA);                  /* AP for the form, STA to scan/test */
    if (ap_pass_s && *ap_pass_s) WiFi.softAP(ap_ssid_s, ap_pass_s);
    else                         WiFi.softAP(ap_ssid_s);
    delay(300);
    ap_ip_str = WiFi.softAPIP().toString();

    ui(L("WLAN einrichten", "WiFi setup"), L("Suche Netzwerke ...", "Scanning for networks..."), "", "");
    scan_html  = scan_options();
    last_error = "";

    dns = new DNSServer();
    dns->setErrorReplyCode(DNSReplyCode::NoError);
    dns->start(DNS_PORT, "*", WiFi.softAPIP());   /* every name -> us */

    server = new QueueWebServer();
    server->on("/", handle_root);
    server->on("/save", HTTP_POST, handle_save);
    server->onNotFound(handle_not_found);
    server->begin_queued();

    show_instructions();

    while (!stored_is_back(ssid, pass)) {
        portal_serve();
        if (want_new && join_wanted()) break;
        delay(2);
    }

    server->stop();
    delete server;
    server = nullptr;
    dns->stop();
    delete dns;
    dns = nullptr;

    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    delay(100);
}

/*--------------------------------------------------------------------------------
 *  Public
 *------------------------------------------------------------------------------*/

String wifi_stored_ssid(void)
{
    prefs.begin(NVS_NAMESPACE, true);
    String s = prefs.getString("ssid", "");
    prefs.end();
    return s;
}

bool wifi_stored_pass_set(void)
{
    if (sec_has(SEC_WIFI)) return true;
    prefs.begin(NVS_NAMESPACE, true);
    String p = prefs.getString("pass", "");
    prefs.end();
    return p.length() > 0;
}

const char *wifi_last_note(void)
{
    return note.c_str();
}

bool wifi_store_credentials(const char *ssid, const char *pass, char *err, size_t errlen)
{
    size_t ls = ssid ? strlen(ssid) : 0;
    size_t lp = pass ? strlen(pass) : 0;

    if (ls == 0 || ls > 32) {
        snprintf(err, errlen, "%s", ls ? L("SSID länger als 32 Bytes", "SSID longer than 32 bytes") : L("SSID leer", "SSID empty"));
        return false;
    }
    if (lp != 0 && (lp < 8 || lp > 63)) {
        snprintf(err, errlen, "%s", L("Passwort: 8 bis 63 Zeichen", "Password: 8 to 63 characters"));
        return false;
    }

    /*  Not yet in place of the network in use: as "nssid" / "wifi_new", which the
     *  next start tries first and only then makes the stored network - see
     *  wifi_connect_or_portal(). */
    String keep;
    if (lp == 0) {
        prefs.begin(NVS_NAMESPACE, true);
        bool same = prefs.getString("ssid", "") == ssid;
        prefs.end();
        if (same) keep = stored_pass();
    }
    const char *np = lp ? pass : keep.c_str();
    if (*np && !sec_ready()) {
        snprintf(err, errlen, "%s", L("Sicherer Speicher noch nicht eingerichtet",
                                      "Secure storage not set up yet"));
        return false;
    }
    if (!sec_put(SEC_WIFI_NEW, np)) {
        snprintf(err, errlen, "%s", L("Speichern fehlgeschlagen", "Storing failed"));
        return false;
    }
    for (size_t i = 0; i < keep.length(); i++) keep[i] = 0;
    prefs.begin(NVS_NAMESPACE, false);
    prefs.putString("nssid", ssid);
    prefs.end();
    if (errlen) err[0] = 0;
    return true;
}

void wifi_forget_credentials(void)
{
    prefs.begin(NVS_NAMESPACE, false);
    prefs.clear();
    prefs.end();
    sec_erase(SEC_WIFI);
    sec_erase(SEC_WIFI_NEW);
    Log.println("[wifi] stored credentials erased");
}

bool wifi_connect_or_portal(const char *ap_ssid, const char *ap_pass,
                            uint32_t connect_timeout_ms, wifi_ui_cb cb,
                            wifi_ap_ui_cb ap_cb)
{
    ui_cb      = cb;
    ap_ui_cb   = ap_cb;
    ap_ssid_s  = ap_ssid;
    ap_pass_s  = ap_pass ? ap_pass : "";
    connect_ms = connect_timeout_ms;

    /*  Credentials live in our own NVS namespace, not in the WiFi driver's, so
     *  turn its shadow copy off: one owner avoids the two disagreeing. */
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);

    prefs.begin(NVS_NAMESPACE, true);
    String ssid  = prefs.getString("ssid", "");
    String nssid = prefs.getString("nssid", "");
    prefs.end();
    String pass  = stored_pass();

    /*  A network set on the status page: tried once, first. Only if it is joined
     *  does it replace the stored one; otherwise the display goes back to the
     *  network it came from, and the page says why. Either way it is tried only
     *  once, so a typo cannot leave the display looping through restarts. */
    if (nssid.length()) {
        char np[SEC_VALUE_MAX + 1] = "";
        sec_get(SEC_WIFI_NEW, np, sizeof(np));
        String npass(np);
        sec_wipe(np, sizeof(np));
        prefs.begin(NVS_NAMESPACE, false);
        prefs.remove("nssid");
        prefs.end();
        sec_erase(SEC_WIFI_NEW);

        ui(L("WLAN", "WiFi"), L("Verbinde mit dem neuen Netz:", "Joining the new network:"),
           nssid.c_str(), "");
        WiFi.mode(WIFI_STA);
        if (try_connect(nssid, npass, connect_timeout_ms)) {
            store(nssid, npass);
            note = String(L("Neues WLAN \"", "New network \"")) + nssid +
                   L("\" verbunden und gespeichert.", "\" joined and stored.");
            Log.printf("[wifi] new network \"%s\" joined, stored in place of \"%s\"\n",
                       nssid.c_str(), ssid.c_str());
            ui_cb = nullptr;
            return true;
        }
        note = String(L("Neues WLAN \"", "New network \"")) + nssid +
               L("\": keine Verbindung (falsches Passwort oder außer Reichweite) – "
                 "nicht übernommen, weiter mit \"",
                 "\": could not join (wrong password, or out of range) – not taken, "
                 "back on \"") + ssid + "\".";
        Log.printf("[wifi] new network \"%s\" could not be joined - back to \"%s\"\n",
                   nssid.c_str(), ssid.c_str());
        WiFi.disconnect(false, false);
        delay(200);
    }

    if (ssid.length()) {
        ui(L("WLAN", "WiFi"), L("Verbinde mit:", "Connecting to:"), ssid.c_str(), "");
        WiFi.mode(WIFI_STA);
        if (try_connect(ssid, pass, connect_timeout_ms)) {
            ui_cb = nullptr;
            return true;
        }
        ui(L("WLAN", "WiFi"), L("Nicht erreichbar:", "Cannot reach:"), ssid.c_str(),
           L("öffne Einrichtungs-WLAN", "opening setup portal"));
        delay(1500);
    }
    else {
        ui(L("WLAN", "WiFi"), L("Noch kein WLAN eingerichtet", "No network configured yet"), "",
           L("öffne Einrichtungs-WLAN", "opening setup portal"));
        delay(1000);
    }

    run_portal(ssid, pass);       /* blocks until a network is actually joined */

    /*  The portal leaves about 7 kB of internal RAM behind - its DNS server runs on a
     *  task of the core that never ends - and that is the scarce kind. So the display
     *  starts afresh now. Only once: when this start was already a restart, the network
     *  is a difficult one, and going on with less is better than starting for ever. The
     *  reset reason alone does not tell: the RTC watchdog finishes some restarts. */
    if (!restart_was_wanted()) {
        ui(L("WLAN", "WiFi"), L("Verbunden, Neustart ...", "Connected, restarting ..."), "", "");
        delay(1000);
        restart_now("end of the setup portal");
    }
    ui_cb = nullptr;
    return true;
}

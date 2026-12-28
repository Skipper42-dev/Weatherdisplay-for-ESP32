/*======================================================================================
 *  info_ui — the window with the display's own state
 *
 *  On the left the firmware, the network and the chip, on the right when each source last
 *  answered: green while that is recent, amber once it has failed for a while
 *  (data_late_min), grey for what belongs to a page that is switched off. The QR code
 *  opens the status page on a phone; it carries the address and not the mDNS name, which
 *  not every phone resolves. The place the forecast is for stands in the title line.
 *
 *  A tap on the clock opens the window; the next tap, a minute, leaving the page or an
 *  official warning closes it. The values follow once a second: ui.cpp then has only them
 *  drawn again, in the front buffer. ui_task only.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "mqtt.h"
#include "logring.h"
#ifndef INFO_HOST_TEST
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_timer.h>
#endif

#define INFO_POPUP_MS   (60UL * 1000UL)

/*  The window: nearly the whole page, or the longest mDNS name would not fit beside the
 *  second column on the small panel. One line pitch for both columns. */
#define INFO_X          SX(8)
#define INFO_Y          SF(12)
#define INFO_W          (SCREEN_W - 2 * INFO_X)
#define INFO_H          (SCREEN_H - 2 * INFO_Y)
#define INFO_PAD        SF(12)
#define INFO_HEAD_Y     (INFO_Y + SF(8))
#define INFO_ROW_Y      (INFO_HEAD_Y + ST(1, 6))
#define INFO_PITCH      ST(1, 2)
#define INFO_X1         (INFO_X + INFO_W - INFO_PAD)      /* right edge of the second column */
/*  The last row is the PSRAM check at 120 MHz, which only boards of this size have. */
#define INFO_LEFT_ROWS  15
#define INFO_ROWS       (SCREEN_W == 800 ? INFO_LEFT_ROWS : INFO_LEFT_ROWS - 1)
#define INFO_ROWS_H     (INFO_ROWS * INFO_PITCH)
#define INFO_FOOT_Y     (INFO_ROW_Y + INFO_ROWS_H - INFO_PITCH)      /* second column, beside the last row */

static_assert(INFO_ROW_Y + INFO_ROWS_H <= INFO_Y + INFO_H - SF(8), "the rows run into the border");

volatile bool   info_open = false;
static uint32_t info_open_ms = 0, info_drawn_ms = 0, info_fresh_n = 0, info_fresh_ms = 0;

typedef struct {
  char        ssid[33];                /* "" without a connection                      */
  int         rssi;
  uint8_t     ip[4];
  const char *mqtt;                    /* in words                                     */
  bool        mqtt_on, mqtt_up;
  uint32_t    up_s;
  const char *cpu;                     /* "ESP32-S3"                                   */
  clock_info_t mhz;
  uint32_t    heap, heap_low, psram, psram_total;
  chip_info_t chip;
  bool        on[DATA_COUNT];          /* fetched at all                               */
} info_t;

#ifndef INFO_HOST_TEST
static void info_read(info_t *o)
{
  wifi_ap_record_t ap;
  memset(o, 0, sizeof(*o));
  if (WiFi.status() == WL_CONNECTED && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
    strlcpy(o->ssid, (const char *)ap.ssid, sizeof(o->ssid));
    o->rssi = ap.rssi;
    const IPAddress ip = WiFi.localIP();
    for (int i = 0; i < 4; i++) o->ip[i] = ip[i];
  }
  o->mqtt        = mqtt_status_text();
  o->mqtt_on     = mqtt_enabled();
  o->mqtt_up     = mqtt_connected();
  o->up_s        = (uint32_t)(esp_timer_get_time() / 1000000);       /* millis() starts again after 49 days */
  o->cpu         = ESP.getChipModel();
  clock_info(&o->mhz);
  o->heap        = dram_free();
  o->heap_low    = dram_low();
  o->psram       = ESP.getFreePsram();
  o->psram_total = ESP.getPsramSize();
  chip_info(&o->chip);
  for (int i = 0; i < DATA_COUNT; i++) o->on[i] = true;
  o->on[DATA_RADAR] = page_on(PAGE_RADAR);
  o->on[DATA_WARN]  = cfg.nina_on;
  o->on[DATA_AIR]   = o->on[DATA_POLLEN] = page_on(PAGE_AIR);
  o->on[DATA_TIDE]  = page_on(PAGE_ELBE) && cfg.elbe_station[0];
}
#else
static void info_read(info_t *o);
#endif

/*  BUILD_TIME, "Dec  4 2026 10:25:10", in the order of the display's language. */
static void info_built(char *b, size_t n)
{
  static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char m[4];
  int  day = 0, year = 0, hh = 0, mm = 0;
  if (sscanf(BUILD_TIME, "%3s %d %d %d:%d", m, &day, &year, &hh, &mm) != 5) { strlcpy(b, BUILD_TIME, n); return; }
  const char *at = strstr(mon, m);
  if (cfg.lang == LANG_EN) snprintf(b, n, "%d %s %d %02d:%02d", day, m, year, hh, mm);
  else                     snprintf(b, n, "%d.%d.%d %02d:%02d", day, at ? (int)(at - mon) / 3 + 1 : 0, year, hh, mm);
}

/*----- the two columns --------------------------------------------------------------------*/

static const char *info_data_label(int k)
{
  switch (k) {
    case DATA_WEATHER: return L("Wetter", "Weather");
    case DATA_RADAR:   return L("Regenradar", "Rain radar");
    case DATA_WARN:    return L("Warnungen", "Warnings");
    case DATA_AIR:     return L("Luft", "Air");
    case DATA_POLLEN:  return L("Pollen", "Pollen");
    case DATA_TIDE:    return L("Pegel", "Water level");
    default:           return L("Polarlicht", "Aurora");
  }
}

/*  The left edge of the second column: its widest label and a time. */
static int info_split(LvPaint &s)
{
  int w = 0;
  for (int k = 0; k < DATA_COUNT; k++) w = max(w, (int)s.textWidth(info_data_label(k)));
  return INFO_X1 - s.textWidth("00:00") - SF(10) - w;
}

/*  Everything in the window that can change. Each column is wiped first: smooth text does
 *  not cover a longer one that stood there before. */
void info_lv_values(LvPaint &s)
{
  info_t o;
  char   b[64];
  info_read(&o);

  static const char *const label_de[INFO_LEFT_ROWS] = { "Firmware", "Gebaut", "Gerät", "CPU-Takt", "Flash-Takt", "PSRAM-Takt",
    "RAM frei", "PSRAM frei", "Chip-Temp.", "WLAN", "IP-Adresse", "mDNS-Name", "MQTT", "Laufzeit", "PSRAM-Test" };
  static const char *const label_en[INFO_LEFT_ROWS] = { "Firmware", "Built", "Device", "CPU clock", "Flash clock", "PSRAM clock",
    "RAM free", "PSRAM free", "Chip temp.", "WiFi", "IP address", "mDNS name", "MQTT", "Uptime", "PSRAM test" };
  const char *const *label = L(label_de, label_en);

  const int x0 = INFO_X + INFO_PAD, split = info_split(s);
  int lw = 0;
  for (int i = 0; i < INFO_LEFT_ROWS; i++) lw = max(lw, (int)s.textWidth(label[i]));
  const int vx = x0 + lw + SF(10), room = split - SF(8) - vx;

  s.fillRect(x0, INFO_ROW_Y, split - x0, INFO_ROWS_H, COL_BLACK);
  s.setTextDatum(DAT_TL);
  int  i   = 0;
  auto row = [&](const char *v, uint16_t col) {
    const int y = INFO_ROW_Y + i * INFO_PITCH;
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(label[i++], x0, y);
    s.setTextColor(col, COL_BLACK);
    s.drawString(fit_text(s, String(v), room), vx, y);
  };

  row(FW_TEXT, COL_WHITE);
  info_built(b, sizeof(b));
  row(b, COL_WHITE);
  snprintf(b, sizeof(b), "%s, " PANEL_SHORT, o.cpu);
  row(b, COL_WHITE);

  for (uint32_t mhz : { o.mhz.cpu, o.mhz.flash, o.mhz.psram }) {
    snprintf(b, sizeof(b), "%lu MHz", (unsigned long)mhz);
    row(b, COL_WHITE);
  }

  snprintf(b, sizeof(b), "%.1f kB, min. %.1f", o.heap / 1024.0f, o.heap_low / 1024.0f);
  row(b, COL_WHITE);
  snprintf(b, sizeof(b), L("%.2f von %.1f MB", "%.2f of %.1f MB"), o.psram / 1048576.0f, o.psram_total / 1048576.0f);
  row(b, COL_WHITE);
  if (isnan(o.chip.t)) strlcpy(b, "--", sizeof(b));
  else snprintf(b, sizeof(b), L("%.1f °C, Start %.1f", "%.1f °C, boot %.1f"), o.chip.t, o.chip.t_boot);
  row(b, COL_WHITE);

  /*  A long network name gives way, the signal strength stays. */
  if (o.ssid[0]) {
    snprintf(b, sizeof(b), ", %d dBm", o.rssi);
    const String name = fit_text(s, String(o.ssid), room - (int)s.textWidth(b));
    char v[sizeof(o.ssid) + sizeof(b) + 4];
    snprintf(v, sizeof(v), "%s%s", name.c_str(), b);
    row(v, o.rssi >= -70 ? COL_GREEN : o.rssi >= -80 ? COL_AMBER : COL_RED);
    snprintf(b, sizeof(b), "%u.%u.%u.%u", o.ip[0], o.ip[1], o.ip[2], o.ip[3]);
    row(b, COL_YELLOW);
  }
  else {
    row(L("nicht verbunden", "not connected"), COL_RED);
    row("--", COL_GREY);
  }
  row(PANEL_HOSTNAME ".local", COL_YELLOW);

  /*  Of "nicht verbunden: Broker nicht erreichbar" the reason. */
  const char *why = strstr(o.mqtt, ": ");
  row(why ? why + 2 : o.mqtt, !o.mqtt_on ? COL_GREY : o.mqtt_up ? COL_GREEN : COL_RED);

  const unsigned long days = o.up_s / 86400, rest = o.up_s % 86400;
  int n = 0;
  if (days) n = snprintf(b, sizeof(b), days == 1 ? L("%lu Tag ", "%lu day ") : L("%lu Tage ", "%lu days "), days);
  snprintf(b + n, sizeof(b) - n, "%lu:%02lu:%02lu", rest / 3600, rest / 60 % 60, rest % 60);
  row(b, COL_WHITE);

  if (o.chip.checks >= 0 && i < INFO_ROWS) {
    snprintf(b, sizeof(b), L("%ld mal, %lu Fehler", "%ld runs, %lu errors"), (long)o.chip.checks, (unsigned long)o.chip.errors);
    row(b, o.chip.errors ? COL_RED : o.chip.checks ? COL_GREEN : COL_GREY);
  }

  const uint32_t now = (uint32_t)time(nullptr);
  s.fillRect(split, INFO_ROW_Y, INFO_X1 - split + SF(3), DATA_COUNT * INFO_PITCH, COL_BLACK);   /* an "f" leans out */
  for (int k = 0; k < DATA_COUNT; k++) {
    const int      y  = INFO_ROW_Y + k * INFO_PITCH;
    const uint32_t at = data_at[k];
    const bool     ok = at > 1600000000UL;              /* none yet, or before the clock was set */
    s.setTextDatum(DAT_TL);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(info_data_label(k), split, y);
    s.setTextDatum(DAT_TR);
    s.setTextColor(!o.on[k] ? COL_GREY : ok && now < at + data_late_min[k] * 60UL ? COL_GREEN : COL_AMBER, COL_BLACK);
    if (!o.on[k]) s.drawString(L("aus", "off"), INFO_X1, y);
    else if (ok)  s.drawString(strTime(at), INFO_X1, y);
    else          s.drawString("--:--", INFO_X1, y);
  }
  s.setTextDatum(DAT_TL);
}

/*----- the window -------------------------------------------------------------------------*/

void draw_info_detail(LvPaint &s)
{
  const uint32_t t0 = millis();
  s.fillRect(INFO_X, INFO_Y, INFO_W, INFO_H, COL_BLACK);
  s.drawRoundRect(INFO_X, INFO_Y, INFO_W, INFO_H, SF(6), COL_SKYBLUE);
  s.drawRoundRect(INFO_X + 1, INFO_Y + 1, INFO_W - 2, INFO_H - 2, SF(6), COL_SKYBLUE);

  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.setTextDatum(DAT_TL);
  s.drawString(L("Systeminfo", "System information"), INFO_X + INFO_PAD, INFO_HEAD_Y);
  const int ax = INFO_X + INFO_PAD + s.textWidth(L("Systeminfo", "System information")) + SF(14);
  const int ar = INFO_X1 - s.textWidth(L("Datenstand", "Last update")) - SF(14);
  s.setTextColor(COL_WHITE, COL_BLACK);
  s.drawString(fit_text(s, String(address), ar - ax), ax, INFO_HEAD_Y);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.setTextDatum(DAT_TR);
  s.drawString(L("Datenstand", "Last update"), INFO_X1, INFO_HEAD_Y);
  s.drawString(L("tippen: schließen", "tap: close"), INFO_X1, INFO_FOOT_Y);
  s.setTextDatum(DAT_TL);

  /*  The code takes what is left below the second column, in whole pixels per module. */
  info_t o;
  info_read(&o);
  if (o.ssid[0]) {
    char url[32];
    snprintf(url, sizeof(url), "http://%u.%u.%u.%u/", o.ip[0], o.ip[1], o.ip[2], o.ip[3]);
    const int y  = INFO_ROW_Y + DATA_COUNT * INFO_PITCH + SF(4);
    const int m  = qr_modules(url) + 2 * QR_QUIET;
    const int px = min(INFO_FOOT_Y - SF(4) - y, INFO_X1 - info_split(s)) / m;
    if (px >= 2) qr_draw(s, url, INFO_X1 - m * px / 2, y, m * px, px);
  }
  info_lv_values(s);
  info_drawn_ms = millis() - t0;
}

#if !defined(INFO_HOST_TEST) || defined(LV_HOST)
/*  The 1 Hz update (ui.cpp): the two blocks info_lv_values() wipes and fills -
 *  both columns where the data times stand, the left one alone below them, beside the
 *  code. Two objects of the weather page lie over them (page_weather.cpp). */
int info_lv_areas(lv_area_t a[2])
{
  LvPaint   p((lv_layer_t *)NULL);             /* for its text widths only */
  const int x0 = INFO_X + INFO_PAD, split = info_split(p);
  const int y1 = INFO_ROW_Y + DATA_COUNT * INFO_PITCH;
  a[0] = { x0, INFO_ROW_Y, INFO_X1 + SF(3) - 1, y1 - 1 };
  a[1] = { x0, y1, split - 1, INFO_ROW_Y + INFO_ROWS_H - 1 };
  return 2;
}

/*  The values alone, for the two objects over those blocks (page_weather.cpp). */
#endif /* INFO_HOST_TEST */

void info_show(void)
{
  info_open     = true;
  info_open_ms  = millis();
  info_drawn_ms = info_fresh_n = info_fresh_ms = 0;
}

void info_refreshed(uint32_t ms)
{
  info_fresh_n++;
  if (ms > info_fresh_ms) info_fresh_ms = ms;
}

void info_close(void)
{
  if (!info_open) return;
  info_open = false;
  page_stale[PAGE_WEATHER] = true;
  Log.printf("info window: %lu s, drawn in %lu ms, values %lu times in at most %lu ms\n",
             (unsigned long)((millis() - info_open_ms) / 1000), (unsigned long)info_drawn_ms,
             (unsigned long)info_fresh_n, (unsigned long)info_fresh_ms);
}

void info_tick(void)
{
  if (info_open && (page_request != PAGE_WEATHER || (uint32_t)(millis() - info_open_ms) > INFO_POPUP_MS)) info_close();
}

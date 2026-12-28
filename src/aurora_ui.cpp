/*======================================================================================
 *  aurora_ui — the aurora symbol beside the moon's label and the aurora window
 *
 *  The outlook itself (Kp forecast, darkness, clouds) is in aurora.cpp. The symbol
 *  shows while the coming night brings Kp 5 or more; a tap on the right half of the
 *  moon's part then opens the window, and the next tap - or a minute, or leaving the
 *  page - closes it. ui_task only, except aurora_compute().
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "aurora.h"

/*  The window closes by itself after this: it hides the clock and the readings. */
#define AURORA_POPUP_MS     (60UL * 1000UL)

volatile bool   aurora_open    = false;
static uint32_t aurora_open_ms = 0;

/*  The view is cheap to read but not to make - finding tonight's dark window takes
 *  a few hundred sun positions in double precision, which this core does in
 *  software - so it is made at most once a minute, or when new Kp data arrive. */
static aurora_view_t aurora_view;
static uint32_t      aurora_view_at  = 0;
static uint32_t      aurora_view_for = 0;

/*  The outlook for this moment, from any task (MQTT calls it from net_task). Takes
 *  data_mux itself; false if it could not. */
bool aurora_compute(aurora_view_t *v)
{
  const uint32_t now = (uint32_t)time(nullptr);
  uint32_t ht[OW_HOURS];
  float    hc[OW_HOURS];
  aurora_night(now, latitude, longitude, v);
  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(500)) != pdTRUE) return false;
  int n = 0;
  if (ow_have) {
    for (int i = 0; i < ow_hour_n && i < OW_HOURS; i++) {
      ht[n] = ow_hour[i].dt; hc[n] = ow_hour[i].clouds; n++;
    }
  }
  aurora_eval(aurora_data, now, ow_have ? ow_var.clouds : NAN, ht, hc, n, v);
  xSemaphoreGive(data_mux);
  return true;
}

/*  The UI's cached copy. */
static const aurora_view_t &aurora_now(bool force = false)
{
  const uint32_t now = (uint32_t)time(nullptr);
  const uint32_t fetched = aurora_data ? aurora_data->fetched : 0;
  if (!force && aurora_view_at && now - aurora_view_at < 60 && fetched == aurora_view_for)
    return aurora_view;
  if (aurora_compute(&aurora_view)) {
    aurora_view_at  = now;
    aurora_view_for = fetched;
  }
  return aurora_view;
}

/*  The aurora symbol: curtains of light over a dark hill, a few stars above.
 *  Level 2 (Kp 6 and more) is drawn the way strong aurora looks - green at the
 *  foot, red and violet at the top; level 1 (Kp 5) in a paler blue-green that
 *  fades out sooner. A grey cloud goes in front when the sky is overcast. */
static void draw_aurora_icon(LvPaint &s, int x0, int y0, int sz, int8_t level, bool cloudy)
{
  const bool strong = level >= 2;
  /*  colours at the foot, the middle and the top of a curtain */
  const uint8_t foot[3] = { strong ? (uint8_t)40  : (uint8_t)30,  strong ? (uint8_t)255 : (uint8_t)200, strong ? (uint8_t)110 : (uint8_t)190 };
  const uint8_t top[3]  = { strong ? (uint8_t)230 : (uint8_t)20,  strong ? (uint8_t)40  : (uint8_t)70,  strong ? (uint8_t)170 : (uint8_t)120 };
  const float   reach   = strong ? 1.0f : 0.75f;      /* how high the light goes */

  /*  stars first, the curtains may cover them */
  s.drawPixel(x0 + sz * 1 / 8, y0 + sz / 10,     COL_WHITE);
  s.drawPixel(x0 + sz * 5 / 8, y0 + sz / 16,     COL_GREY);
  s.drawPixel(x0 + sz * 7 / 8, y0 + sz * 2 / 10, COL_WHITE);

  const float k = 6.2832f / (float)sz;
  for (int x = 0; x < sz; x++) {
    /*  a slow wave for the curtain's lower edge, a faster one for its rays */
    const float foot_y = sz * (0.70f + 0.07f * sinf(x * k * 1.3f + 2.0f));
    const float len    = sz * reach * (0.42f + 0.16f * (1.0f + sinf(x * k * 1.1f + 0.6f)) / 2.0f);
    const float ray    = 0.45f + 0.55f * fabsf(sinf(x * k * 2.6f + 0.3f));
    const int   yb = (int)foot_y, yt = (int)(foot_y - len);
    for (int y = yt; y <= yb; y++) {
      if (y < 0) continue;
      const float u = (float)(yb - y) / (float)(yb - yt + 1);   /* 0 at the foot, 1 at the top */
      float bright = ray * (u < 0.15f ? 0.6f + u * 2.6f : 1.0f - (u - 0.15f) * 0.9f);
      if (bright <= 0.05f) continue;
      uint16_t c = (u < 0.5f) ? mix565(foot[0], foot[1], foot[2], foot[0] / 2 + top[0] / 2,
                                       foot[1] / 2 + top[1] / 2, foot[2] / 2 + top[2] / 2, u * 2.0f)
                              : mix565(foot[0] / 2 + top[0] / 2, foot[1] / 2 + top[1] / 2,
                                       foot[2] / 2 + top[2] / 2, top[0], top[1], top[2], (u - 0.5f) * 2.0f);
      /*  darken towards black by the brightness */
      uint8_t r = ((c >> 11) & 31) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
      s.drawPixel(x0 + x, y0 + y, rgb565((uint8_t)(r * bright), (uint8_t)(g * bright),
                                                 (uint8_t)(b * bright)));
    }
  }

  /*  the hill: a dark silhouette along the bottom */
  for (int x = 0; x < sz; x++) {
    int hy = (int)(sz * (0.84f - 0.08f * sinf(x * k * 0.8f + 0.4f)));
    s.drawFastVLine(x0 + x, y0 + hy, sz - hy, rgb565(36, 44, 52));
  }

  if (cloudy) {
    const int cx = x0 + sz * 5 / 8, cy = y0 + sz * 5 / 8, r = sz / 6 + 1;
    const uint16_t cc = rgb565(150, 150, 150);
    s.fillCircle(cx - r, cy + r / 2, r, cc);
    s.fillCircle(cx + r / 2, cy, r + r / 3, cc);
    s.fillCircle(cx + r * 2, cy + r / 2, r, cc);
    s.fillRect(cx - r, cy + r / 2, r * 3, r + 1, cc);
  }
}

/*  The icon sits beside the moon's label, in the middle of the space between the label's end
 *  and the edge of the moon's box, on the label's middle line. (Hard against the edge it
 *  looked squeezed into the rounded corner.) */
#define AUR_ICON_SZ   SF(20)

bool aurora_icon_shown(void)
{
  const aurora_view_t &v = aurora_now();
  return v.valid && v.level >= 1;
}

bool aurora_to_see(void)
{
  const aurora_view_t &v = aurora_now();
  return v.valid && v.visible_now;
}

static bool aurora_cloudy(const aurora_view_t &v)
{
  const float c = v.dark_now ? v.clouds_now : v.clouds_night;
  return !isnan(c) && c >= AURORA_OVERCAST;
}

void aurora_draw_icon(LvPaint &s, int cx, int y)
{
  const aurora_view_t &v = aurora_now();
  if (!v.valid || v.level < 1) return;
  draw_aurora_icon(s, cx - AUR_ICON_SZ / 2, icon_on_text(y, AUR_ICON_SZ),
                   AUR_ICON_SZ, v.level, aurora_cloudy(v));
}

void aurora_show(void)
{
  aurora_now(true);
  aurora_open    = true;
  aurora_open_ms = millis();
}

/*  The window belongs to the weather page: it closes when the page is left, and
 *  after AURORA_POPUP_MS. */
void aurora_tick(void)
{
  if (aurora_open && (page_request != PAGE_WEATHER ||
                      (uint32_t)(millis() - aurora_open_ms) > AURORA_POPUP_MS)) {
    aurora_open = false;
    page_stale[PAGE_WEATHER] = true;
  }
}

void draw_aurora_detail(LvPaint &s)
{
  const aurora_view_t &v = aurora_now();
  const int x = SX(16), w = SCREEN_W - 2 * SX(16);
  const int y = SF(24), h = SCREEN_H - SF(24) - SF(12);
  const uint16_t lc = (v.level >= 2) ? COL_GREEN : (v.level == 1 ? COL_SKYBLUE : COL_GREY);
  char b[96];

  s.fillRect(x, y, w, h, COL_BLACK);
  s.drawRoundRect(x, y, w, h, SF(6), lc);
  s.drawRoundRect(x + 1, y + 1, w - 2, h - 2, SF(6), lc);

  const int isz = SF(30);
  draw_aurora_icon(s, x + SF(10), y + SF(8), isz, v.level < 1 ? 1 : v.level, aurora_cloudy(v));
  const int tx = x + SF(10) + isz + SF(10);
  s.setTextDatum(DAT_TL);
  s.setTextColor(COL_WHITE, COL_BLACK);
  s.drawString(L("Polarlicht", "Aurora"), tx, y + SF(8));
  snprintf(b, sizeof(b), "%s: %s", v.dark_now ? L("jetzt und heute Nacht", "now and tonight")
                                              : L("heute Nacht", "tonight"),
           v.valid ? aurora_level_name(v.level) : L("keine Daten", "no data"));
  s.setTextColor(lc, COL_BLACK);
  s.drawString(fit_text(s, String(b), x + w - SF(10) - tx), tx, y + SF(8) + ST(1, 2));

  int yy = y + SF(8) + isz + SF(12);
  const int vx = x + SF(12) + s.textWidth(L("Kp heute Nacht", "Kp tonight")) + SF(14);
  auto row = [&](const char *label, const char *val, uint16_t col) {
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(label, x + SF(12), yy);
    s.setTextColor(col, COL_BLACK);
    s.drawString(fit_text(s, String(val), x + w - SF(10) - vx), vx, yy);
    yy += ST(1, 6);
  };
  auto kpcol = [](float k) -> uint16_t {
    return isnan(k) ? COL_GREY : (k >= AURORA_KP_LIKELY ? COL_GREEN
                               : (k >= AURORA_KP_POSSIBLE ? COL_SKYBLUE : COL_WHITE));
  };
  auto hm = [](uint32_t t, char *o, size_t n) {
    struct tm lt; time_t tt = (time_t)t; localtime_r(&tt, &lt);
    snprintf(o, n, "%02d:%02d", lt.tm_hour, lt.tm_min);
  };

  if (v.valid) {
    const char *g = aurora_g_scale(v.kp_now);
    snprintf(b, sizeof(b), "%.2f%s%s (%s)", v.kp_now, *g ? " · " : "", g, aurora_kind_name(v.kp_now_kind));
    row(L("Kp jetzt", "Kp now"), isnan(v.kp_now) ? "--" : b, kpcol(v.kp_now));

    if (!isnan(v.kp_night)) {
      char t0[8], t1[8];
      hm(v.kp_night_t, t0, sizeof(t0));
      hm(v.kp_night_t + AURORA_SLOT_S, t1, sizeof(t1));
      g = aurora_g_scale(v.kp_night);
      snprintf(b, sizeof(b), "%.2f%s%s, %s-%s (%s)", v.kp_night, *g ? " · " : "", g, t0, t1,
               aurora_kind_name(v.kp_night_kind));
      row(L("Kp heute Nacht", "Kp tonight"), b, kpcol(v.kp_night));
    }
    else {
      row(L("Kp heute Nacht", "Kp tonight"), "--", COL_GREY);
    }

    if (v.dark_to > v.dark_from) {
      char t0[8], t1[8];
      hm(v.dark_from, t0, sizeof(t0));
      hm(v.dark_to, t1, sizeof(t1));
      if (v.dark_now) snprintf(b, sizeof(b), L("jetzt bis %s", "now until %s"), t1);
      else            snprintf(b, sizeof(b), "%s - %s", t0, t1);
      row(L("Dunkel", "Dark"), b, COL_WHITE);
    }
    else {
      row(L("Dunkel", "Dark"), L("nicht - die Nacht ist zu hell", "no - the night is too light"), COL_GREY);
    }

    char cn[16] = "--", cm[16] = "--";
    if (!isnan(v.clouds_now))   snprintf(cn, sizeof(cn), "%.0f %%", v.clouds_now);
    if (!isnan(v.clouds_night)) snprintf(cm, sizeof(cm), "%.0f %%", v.clouds_night);
    snprintf(b, sizeof(b), L("jetzt %s, nachts im Mittel %s", "now %s, tonight on average %s"), cn, cm);
    row(L("Wolken", "Clouds"), b, aurora_cloudy(v) ? COL_GREY : COL_WHITE);
  }
  else {
    row(L("Daten", "Data"), aurora_msg[0] ? aurora_msg : L("noch nicht geladen", "not loaded yet"), COL_GREY);
  }

  yy += SF(4);
  s.setTextColor(COL_GREY, COL_BLACK);
  const char *hint = aurora_cloudy(v)
      ? L("Die Wolken werden es wohl verdecken. Polarlicht zeigt sich tief am Nordhorizont.",
          "Clouds will probably hide it. Aurora shows low on the northern horizon.")
      : L("Polarlicht zeigt sich tief am Nordhorizont: dunkler Ort, freie Sicht nach Norden.",
          "Aurora shows low on the northern horizon: a dark spot with a clear view north.");
  yy = draw_wrapped(s, hint, x + SF(12), yy, w - SF(24), 2);

  const int fy = y + h - SF(8) - PANEL_FONT_SMALL_H;

  /*----- the Kp curve: 12 hours back, 48 ahead, one bar per 3-hour slot --------
   *  Bars in the colours of the two levels, the dark hours shaded, a dashed line
   *  at Kp 5 and Kp 6 and a white line for now. Forecast bars are drawn hollow
   *  above their first two pixels, so measured and predicted can be told apart. */
  static aurora_t *ac = nullptr;
  if (!ac) ac = (aurora_t *)heap_caps_malloc(sizeof(aurora_t), MALLOC_CAP_SPIRAM);
  bool have = false;
  if (ac && aurora_data && xSemaphoreTake(data_mux, pdMS_TO_TICKS(500)) == pdTRUE) {
    memcpy(ac, aurora_data, sizeof(aurora_t));
    xSemaphoreGive(data_mux);
    have = ac->valid;
  }
  const int cx0 = x + SF(30), cx1 = x + w - SF(14);
  const int cy0 = yy + SF(4), cy1 = fy - SF(6) - PANEL_FONT_SMALL_H - SF(2);
  if (have && cy1 - cy0 > SF(30)) {
    const uint32_t now = (uint32_t)time(nullptr);
    const uint32_t t0  = (now / AURORA_SLOT_S) * AURORA_SLOT_S - 4 * AURORA_SLOT_S;
    const int      ns  = 20;
    const float    bw  = (float)(cx1 - cx0) / ns;
    const float    kmax = 9.0f;
    auto ky = [&](float k) { return cy1 - (int)(k / kmax * (cy1 - cy0) + 0.5f); };

    for (int i = 0; i < ns; i++) {                       /* night shading */
      uint32_t tm_ = t0 + i * AURORA_SLOT_S + AURORA_SLOT_S / 2;
      if (sun_elevation_deg(tm_, latitude, longitude) < AURORA_TWILIGHT)
        s.fillRect(cx0 + (int)(i * bw), cy0, (int)bw + 1, cy1 - cy0, rgb565(10, 18, 40));
    }
    for (int i = 0; i < ns; i++) {
      uint32_t ts = t0 + i * AURORA_SLOT_S;
      for (int j = 0; j < ac->n; j++) {
        if (ac->s[j].t != ts) continue;
        const float k = ac->s[j].kp;
        const uint16_t c = k >= AURORA_KP_LIKELY ? COL_GREEN : (k >= AURORA_KP_POSSIBLE ? COL_SKYBLUE : COL_GREY);
        const int bx = cx0 + (int)(i * bw) + 1, bwi = (int)bw - 2 > 1 ? (int)bw - 2 : 1;
        const int by = ky(k), bh = cy1 - by;
        if (bh <= 0) break;
        if (ac->s[j].kind == AK_PREDICTED && bh > 3) {
          s.drawRect(bx, by, bwi, bh, c);
          s.fillRect(bx, cy1 - 2, bwi, 2, c);
        }
        else {
          s.fillRect(bx, by, bwi, bh, c);
        }
        break;
      }
    }
    /*  The two limits lie a few pixels apart on the small panel, so their
     *  numbers go on opposite sides: 6 on the left, 5 on the right. */
    for (float k : { AURORA_KP_POSSIBLE, AURORA_KP_LIKELY }) {
      const int ly = ky(k);
      const bool six = (k >= AURORA_KP_LIKELY);
      const uint16_t c = six ? COL_GREEN : COL_SKYBLUE;
      for (int xx = cx0; xx < cx1; xx += 6) s.drawFastHLine(xx, ly, 3, c);
      s.setTextColor(c, COL_BLACK);
      s.setTextDatum(six ? DAT_MR : DAT_ML);
      s.drawString(String((int)k), six ? cx0 - SF(4) : cx1 + SF(3), ly);
    }
    s.setTextDatum(DAT_MR);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString("Kp", cx0 - SF(4), cy0 + SF(6));
    s.drawFastHLine(cx0, cy1, cx1 - cx0, COL_GREY);

    /*  now, and the local hour under every other slot */
    const int nx = cx0 + (int)((float)(now - t0) / AURORA_SLOT_S * bw);
    s.drawFastVLine(nx, cy0, cy1 - cy0, COL_WHITE);
    s.setTextDatum(DAT_TC);
    s.setTextColor(COL_GREY, COL_BLACK);
    for (int i = 0; i <= ns; i += 2) {
      char hb[12];
      struct tm lt; time_t tt = (time_t)(t0 + i * AURORA_SLOT_S); localtime_r(&tt, &lt);
      if (lt.tm_hour < 3) strlcpy(hb, weekday_name((uint32_t)lt.tm_wday), 3);
      else                snprintf(hb, sizeof(hb), "%02d", lt.tm_hour);
      s.drawString(hb, cx0 + (int)(i * bw), cy1 + SF(2));
    }
    s.setTextDatum(DAT_TL);
  }

  /*  footer */
  s.setTextColor(COL_GREY, COL_BLACK);
  if (aurora_data && aurora_data->fetched) {
    char t0[8];
    hm(aurora_data->fetched, t0, sizeof(t0));
    snprintf(b, sizeof(b), L("NOAA SWPC, Stand %s", "NOAA SWPC, as of %s"), t0);
  }
  else {
    snprintf(b, sizeof(b), "NOAA SWPC");
  }
  s.drawString(b, x + SF(12), fy);
  s.setTextDatum(DAT_TR);
  s.setTextColor(COL_SKYBLUE, COL_BLACK);
  s.drawString(L("tippen: schließen", "tap: close"), x + w - SF(12), fy);
  s.setTextDatum(DAT_TL);
}

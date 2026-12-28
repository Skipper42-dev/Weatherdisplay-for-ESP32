/*======================================================================================
 *  page_radar — the radar page: a decoded frame with the overlays on top
 *
 *  Crosshair at the display's position, the footer, the 60-minute rain strip and
 *  the warning bars, all baked into the page buffer after the frame is blitted in.
 *  ui_task only.
 *====================================================================================*/
#include <Arduino.h>
#include "ui.h"
#include "radar.h"

/*  A tap above this line pauses the animation, one below it opens the warnings. */
volatile int16_t radar_alert_top = SCREEN_H;

/*  Where a moment `t` falls on the 60-minute strip whose first bar starts at
 *  `origin`. Returns 0 and the pixel offset from the strip's left edge in *dx when
 *  it is on the strip, -1 when it is before it and +1 when it is past the hour.
 *
 *  The offset is by the second, not by the bar: a radar frame for 14:50 sits where
 *  14:50:00 is, which is the left edge of that minute's bar. */
static int radar_marker_pos(uint32_t t, uint32_t origin, int pitch, int *dx)
{
  if (t < origin) return -1;
  uint32_t d = t - origin;
  if (d >= (uint32_t)RD_MIN_BARS * 60U) return 1;
  *dx = (int)(d * (uint32_t)pitch / 60U);
  return 0;
}

/*  Everything drawn on top of the map:
 *  crosshair, footer, the 60-minute precipitation strip and the warning bars.
 *
 *  The bars are opaque: a legible warning is worth more than the 60 px of map behind it.
 *  They are also drawn from the bottom upward and only when they have something to
 *  say, so a quiet day gives the map all but the footer.
 *
 *  The frame's own figures come in as arguments rather than being read back out of
 *  radar_frame[], so this needs no lock of its own: radar_compose() captured them
 *  under radar_mux and released it before calling. It does take data_mux for the
 *  minutely strip and the warnings, and since radar_mux is already released by
 *  then there is no nesting and no cycle to deadlock on.
 */
static void radar_overlay(LvPaint &s, uint32_t frame_t, uint32_t base_t,
                          int ord, int total)
{
  const int    cx = SCREEN_W / 2;
  const int    cy = SCREEN_H / 2;
  char         txt[180];
  int          y = SCREEN_H;

  s.setTextDatum(DAT_TL);

  /*----- our own position ------------------------------------------------------*/
  /*  One radius drives all three, so the arms cannot end up off-centre from the
   *  ring the way two independently scaled constants would. */
  const int xr = SY(9);
  s.drawFastHLine(cx - xr, cy, 2 * xr + 1, COL_WHITE);
  s.drawFastVLine(cx, cy - xr, 2 * xr + 1, COL_WHITE);
  s.drawCircle(cx, cy, SY(4), COL_WHITE);

  /*----- footer ----------------------------------------------------------------*/
  {
    char when[12]  = "--:--";
    char ahead[16];
    strlcpy(ahead, L("jetzt", "now"), sizeof(ahead));

    if (frame_t) {
      struct tm lt;
      time_t    tt = (time_t)frame_t;
      localtime_r(&tt, &lt);
      snprintf(when, sizeof(when), "%02d:%02d", lt.tm_hour, lt.tm_min);
    }
    if (base_t && frame_t > base_t) {
      snprintf(ahead, sizeof(ahead), "+%d min", (int)((frame_t - base_t) / 60U));
    }

    snprintf(txt, sizeof(txt), "DWD RV %s %s  %d/%d  %dx%d km  %lums%s",
             when, ahead, ord, total,
             (int)(SCREEN_W * cfg.radar_m_per_px / 1000.0),
             (int)(SCREEN_H * cfg.radar_m_per_px / 1000.0),
             (unsigned long)radar_decode_ms,
             radar_paused ? L("  Pause", "  paused") : "");

    y -= RD_FOOT_H;
    s.fillRect(0, y, SCREEN_W, RD_FOOT_H, COL_BLACK);
    s.setTextColor(COL_GREY, COL_BLACK);
    s.drawString(fit_text(s, txt, SCREEN_W - SF(8)), SF(4), y + 2);
  }

  if (xSemaphoreTake(data_mux, pdMS_TO_TICKS(300)) != pdTRUE) {
    radar_alert_top = SCREEN_H;        /* map and footer are enough for one frame */
    return;
  }

  /*----- 60-minute precipitation nowcast ---------------------------------------*/
  float mins[OW_MINUTES];
  int   mins_n = ow_minutes_now(mins);
  if (mins_n >= 10) {
    const int bw = RD_MIN_BAR_W, gap = RD_MIN_BAR_GAP, bx = RD_MIN_X;
    float     peak  = 0.0f;
    int       first = -1;

    for (int i = 0; i < mins_n; i++) {
      if (mins[i] > peak)                  peak  = mins[i];
      if (first < 0 && mins[i] >= 0.1f)    first = i;
    }
    float scale = (peak > 1.0f) ? peak : 1.0f;    /* drizzle must not fill the bar */

    y -= RD_MIN_H;
    s.fillRect(0, y, SCREEN_W, RD_MIN_H, COL_BLACK);

    if      (first <  0) strlcpy(txt, L("kein Regen", "no rain"), sizeof(txt));
    else if (first == 0) strlcpy(txt, L("Regen jetzt", "rain now"), sizeof(txt));
    else                 snprintf(txt, sizeof(txt), "in %d min", first);

    icon_rain(&s, SF(4), y + SF(4), SF(16), (first >= 0) ? COL_SKYBLUE : COL_GREY);
    s.setTextColor((first >= 0) ? COL_WHITE : COL_GREY, COL_BLACK);
    s.drawString(txt, SF(24), y + 3);

    int base = y + RD_MIN_H - 2;
    int maxh = RD_MIN_H - 5;
    /*  The minutes the forecast no longer reaches are left empty at the right
     *  end - not drawn as dry, which would be a claim. */
    for (int i = 0; i < mins_n; i++) {
      int bxi = bx + i * (bw + gap);
      int hh  = (int)(mins[i] / scale * (float)maxh + 0.5f);
      if (mins[i] > 0.0f && hh < 1) hh = 1;   /* a trace must still show */
      if (hh > 0) s.fillRect(bxi, base - hh, bw, hh, rain_colour(mins[i]));
      else        s.drawFastHLine(bxi, base, bw, COL_DKGREY);
    }
    /* quarter-hour ticks, so "in 23 min" can be read straight off the bars */
    for (int i = 15; i < mins_n; i += 15) {
      s.drawFastVLine(bx + i * (bw + gap) - 1, y + 2, RD_MIN_H - SY(4), COL_GREY);
    }

    /*  Where the radar picture above belongs on these bars: a white pointer at the
     *  frame's own time, so that the animation can be read against the rain
     *  forecast - "the band reaches us in this frame, and the bars start there".
     *
     *  Placed by the clock, on the same origin as the bars. The footer's "+20 min"
     *  counts from the measurement instead, which is a few minutes old, so the two
     *  numbers differ by that age; both are right for what they say.
     *
     *  The strip is the coming hour. The measurement itself lies before it and the
     *  far end of a long animation beyond it; for those a small arrow at the
     *  matching end of the bars says which way off the strip the picture is. */
    uint32_t origin = ow_minutes_origin();
    if (frame_t && origin) {
      const int top  = y + 1;
      const int bot  = y + RD_MIN_H - 1;
      const int a    = SF(5);
      const int xend = bx + RD_MIN_BARS * (bw + gap) - gap - 1;
      int       dx   = 0;

      switch (radar_marker_pos(frame_t, origin, bw + gap, &dx)) {
        case 0: {
          int x = bx + dx;
          s.drawFastVLine(x, top, bot - top, COL_WHITE);
          s.fillTriangle(x - a, top, x + a, top, x, top + a, COL_WHITE);
          break;
        }
        case -1:
          s.fillTriangle(bx, top + a, bx + a, top, bx + a, top + 2 * a, COL_WHITE);
          break;
        default:
          s.fillTriangle(xend, top + a, xend - a, top, xend - a, top + 2 * a, COL_WHITE);
          break;
      }
    }
  }

  /*----- warnings --------------------------------------------------------------*/
  int nshow = (ow_alert_n < RD_ALERT_MAX) ? ow_alert_n : RD_ALERT_MAX;

  for (int i = nshow - 1; i >= 0; i--) {    /* bottom up, so alert 0 ends on top */
    char until[24] = "";

    y -= RD_ALERT_H;
    s.fillRect(0, y, SCREEN_W, RD_ALERT_H, COL_DKRED);
    icon_warning(&s, 3, y + 3, RD_ALERT_H - SF(6), COL_YELLOW, COL_DKRED);

    if (ow_alert[i].end) {
      struct tm lt;
      time_t    tt = (time_t)ow_alert[i].end;
      localtime_r(&tt, &lt);
      snprintf(until, sizeof(until), L("  bis %02d:%02d", "  until %02d:%02d"),
               lt.tm_hour, lt.tm_min);
    }
    char ev[sizeof(ow_alert[i].event) + 32];
    snprintf(txt, sizeof(txt), "%s%s", alert_event_text(ow_alert[i].event, ev, sizeof(ev)), until);

    s.setTextColor(COL_WHITE, COL_DKRED);
    s.drawString(fit_text(s, txt, SCREEN_W - SF(70)), SF(24), y + 2);

    if (i == 0 && ow_alert_n > RD_ALERT_MAX) {
      snprintf(txt, sizeof(txt), "+%d", (int)ow_alert_n - RD_ALERT_MAX);
      s.setTextColor(COL_YELLOW, COL_DKRED);
      s.drawString(txt, SCREEN_W - SF(32), y + 2);
    }
  }

  radar_alert_top = nshow ? (int16_t)y : (int16_t)SCREEN_H;
  xSemaphoreGive(data_mux);
}

/*  Draws the radar page: the decoded frame, its palette indices through its palette, then
 *  the overlays on top of it. ui_task only.
 *
 *  Returns false when there is no published frame, which is the few seconds
 *  net_task spends fetching the observation at the head of a cycle. There is no
 *  stored composition to fall back on when the arrival is from another page, so
 *  show_page() puts the refresh message up instead and retries on the next pass.
 *  Staying on the page is unaffected: the front buffer still holds the last
 *  composition. */
bool radar_compose(LvPaint &s)
{
  uint32_t ft = 0, bt = 0;
  int      k = -1, tot = 0;

  if (xSemaphoreTake(radar_mux, pdMS_TO_TICKS(500)) != pdTRUE) return false;

  if (radar_valid > 0) {
    k = radar_shown;
    if (k < 0 || k >= radar_valid) { k = 0; radar_shown = 0; }
    /*  The slot being decoded into is not to be read: show its neighbour. */
    if (k == radar_busy) {
      k = (k > 0) ? k - 1 : ((radar_valid > 1) ? 1 : -1);
      if (k >= 0) radar_shown = (uint8_t)k;
    }
  }
  if (k >= 0) {
    ft  = radar_frame[k].t;
    bt  = radar_frame[0].t;
    tot = radar_valid;
    /*  Blitted inside the lock. It is only 15 ms, and net_task's own takes are
     *  single flag updates, so holding it here costs nothing and makes the copy
     *  tear-free against a cycle that starts mid-blit. */
    s.blit8(0, 0, SCREEN_W, SCREEN_H, radar_frame[k].img, radar_frame[k].pal);
  }
  xSemaphoreGive(radar_mux);

  if (k < 0) return false;

  radar_overlay(s, ft, bt, k + 1, tot);
  return true;
}

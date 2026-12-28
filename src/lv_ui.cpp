/*======================================================================================
 *  lv_ui - the toolkit of the LVGL screens; see include/lv_ui.h
 *====================================================================================*/
#include <Arduino.h>
#include "lv_ui.h"
#include "draw.h"                /* qr_draw() */
#include "accel.h"
#include "ui_style.h"
#include "settings.h"

/*----- screens and text -------------------------------------------------------------------*/

#if PANEL_ACCEL
/*  The ground by the painter, whose large fills the pixel engine does (accel.h): 3.5 ms for a
 *  screen, 17 with LVGL's own. */
static void ground_draw(lv_event_t *e)
{
  LvPaint p(e);
  p.fillScreen(COL_BLACK);
}
#endif

lv_obj_t *lvu_screen(bool ground)
{
  lv_obj_t *s = lv_obj_create(NULL);
  lv_obj_remove_style_all(s);
  lv_obj_set_size(s, SCREEN_W, SCREEN_H);
  if (ground) {
#if PANEL_ACCEL
    lv_obj_add_event_cb(s, ground_draw, LV_EVENT_DRAW_MAIN, NULL);
#else
    lv_obj_set_style_bg_color(s, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
#endif
  }
  lv_obj_set_scrollable(s, false);
  return s;
}

/*  The anchor of a label - datum, x, y - packed into its user data: 4 + 14 + 14 bits. */
static void *anchor_pack(uint8_t datum, int x, int y)
{
  return (void *)(uintptr_t)(((uint32_t)(datum & 0xF) << 28) |
                             (((uint32_t)(x + 8192) & 0x3FFF) << 14) |
                             ((uint32_t)(y + 8192) & 0x3FFF));
}

static void anchor_unpack(const lv_obj_t *l, uint8_t *datum, int *x, int *y)
{
  const uint32_t a = (uint32_t)(uintptr_t)lv_obj_get_user_data((lv_obj_t *)l);
  *datum = (uint8_t)(a >> 28);
  *x     = (int)((a >> 14) & 0x3FFF) - 8192;
  *y     = (int)(a & 0x3FFF) - 8192;
}

/*  Moves the label to where drawString() would start its text for this anchor. */
static void place(lv_obj_t *l)
{
  uint8_t datum;
  int     x, y;
  anchor_unpack(l, &datum, &x, &y);
  const lv_font_t *f    = lv_obj_get_style_text_font(l, LV_PART_MAIN);
  int32_t          lead = 0;
  const int        w    = lvp_text_width(f, lv_label_get_text(l), &lead);
  const int        h    = lv_font_get_line_height(f);
  if (datum & 4)      y -= h >> 1;
  else if (datum & 8) y -= h;
  if (datum & 1)      x -= w >> 1;
  else if (datum & 2) x -= w;
  lv_obj_set_pos(l, x + lead, y);
}

lv_obj_t *lvu_label(lv_obj_t *parent, const lv_font_t *f, uint16_t colour, uint8_t datum,
                    int x, int y, const char *text)
{
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_remove_style_all(l);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, lvp_col(colour), 0);
  lv_obj_set_size(l, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_user_data(l, anchor_pack(datum, x, y));
  lv_label_set_text(l, text ? text : "");
  place(l);
  return l;
}

void lvu_text(lv_obj_t *label, const char *text)
{
  if (!text) text = "";
  if (strcmp(lv_label_get_text(label), text) == 0) return;     /* nothing to redraw */
  lv_label_set_text(label, text);
  place(label);
}

void lvu_colour(lv_obj_t *label, uint16_t colour)
{
  lv_obj_set_style_text_color(label, lvp_col(colour), 0);
}

const char *lvu_fit(const lv_font_t *f, const char *in, int w, char *out, size_t n)
{
  if (!n) return out;
  strlcpy(out, in ? in : "", n);
  if (lvp_text_width(f, out) <= w) return out;

  /*  As fit_text(): one character (byte, like Arduino's String) off the end at a time
   *  until the rest and "..." fit. A cut inside a UTF-8 sequence is stepped over, so the
   *  result stays valid text. */
  char   tmp[256];
  size_t len = strlen(out);
  while (len > 1) {
    len--;
    while (len > 1 && ((uint8_t)out[len] & 0xC0) == 0x80) len--;
    snprintf(tmp, sizeof(tmp), "%.*s...", (int)len, out);
    if (lvp_text_width(f, tmp) <= w) break;
  }
  snprintf(tmp, sizeof(tmp), "%.*s...", (int)len, out);
  strlcpy(out, tmp, n);
  return out;
}

lv_obj_t *lvu_canvas(lv_obj_t *parent, int x, int y, int w, int h, lv_event_cb_t draw, void *user)
{
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_clickable(o, false);
  lv_obj_set_scrollable(o, false);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_user_data(o, user);
  if (draw) lv_obj_add_event_cb(o, draw, LV_EVENT_DRAW_MAIN, user);
  return o;
}

/*----- QR codes for the painter (draw.h) ---------------------------------------------------------*/
void qr_draw(LvPaint &s, const char *text, int cx, int y, int frame, int px)
{
  const int m = qr_modules(text);
  if (!m || !s.visible(cx - frame / 2, y, frame, frame)) return;   /* no encoding for nothing */
  const int code = m * px;
  s.fillRect(cx - frame / 2, y, frame, frame, COL_WHITE);
  s.qrcode(text, cx - code / 2, y + (frame - code) / 2, code, (uint8_t)((m - 17) / 4));
}

/*----- the boot screen --------------------------------------------------------------------------*/
static lv_obj_t *boot_scr = NULL;
static lv_obj_t *boot_txt[BOOT_ROWS], *boot_res[BOOT_ROWS];

lv_obj_t *lvu_boot(void)
{
  if (!boot_scr) {
    boot_scr = lvu_screen();
    for (int r = 0; r < BOOT_ROWS; r++) {
      boot_txt[r] = lvu_label(boot_scr, LVF_SMALL, COL_YELLOW, DAT_TL, BOOT_X, BOOT_ROW(r), "");
      boot_res[r] = lvu_label(boot_scr, LVF_SMALL, COL_YELLOW, DAT_TL, BOOT_STATUS_X, BOOT_ROW(r), "");
    }
  }
  return boot_scr;
}

void lvu_boot_line(int row, const char *text)
{
  lvu_boot();
  if (row >= 0 && row < BOOT_ROWS) lvu_text(boot_txt[row], text);
}

void lvu_boot_status(int row, const char *text)
{
  lvu_boot();
  if (row >= 0 && row < BOOT_ROWS) lvu_text(boot_res[row], text);
}

void lvu_boot_clear(void)
{
  lvu_boot();
  for (int r = 0; r < BOOT_ROWS; r++) {
    lvu_text(boot_txt[r], "");
    lvu_text(boot_res[r], "");
  }
}

/*----- the message screen ----------------------------------------------------------------------*/
static lv_obj_t *msg_scr = NULL;
static lv_obj_t *msg_lbl[LVU_MSG_LINES];

lv_obj_t *lvu_msg(void)
{
  if (!msg_scr) {
    msg_scr = lvu_screen();
    for (int i = 0; i < LVU_MSG_LINES; i++) {
      msg_lbl[i] = lvu_label(msg_scr, LVF_SMALL, COL_WHITE, DAT_TC, SCREEN_W / 2, 0, "");
      lv_obj_set_hidden(msg_lbl[i], true);
    }
  }
  return msg_scr;
}

void lvu_msg_clear(void)
{
  lvu_msg();
  for (int i = 0; i < LVU_MSG_LINES; i++) lv_obj_set_hidden(msg_lbl[i], true);
}

void lvu_msg_line(int i, uint16_t colour, int y, const char *text)
{
  lvu_msg();
  if (i < 0 || i >= LVU_MSG_LINES) return;
  lv_obj_t *l = msg_lbl[i];
  if (!text || !*text) {
    lv_obj_set_hidden(l, true);
    return;
  }
  lvu_colour(l, colour);
  lv_obj_set_user_data(l, anchor_pack(DAT_TC, SCREEN_W / 2, y));
  lv_label_set_text(l, text);
  place(l);
  lv_obj_set_hidden(l, false);
}

/*----- the WiFi setup screen --------------------------------------------------------------------*/
static lv_obj_t *portal_scr  = NULL;
static char     *portal_join = NULL, *portal_url = NULL;    /* on LVGL's heap (PSRAM) */
static int       portal_frame = 0, portal_px = 0;

static void portal_qr_draw(lv_event_t *e)
{
  const bool left = lv_event_get_user_data(e) != NULL;
  LvPaint    p(e);
  const char *t = left ? portal_join : portal_url;
  if (!t) return;
  qr_draw(p, t, left ? PQ_CX1 : PQ_CX2, PQ_TOP, portal_frame, portal_px);
}

lv_obj_t *lvu_portal(const char *join, const char *url, const char *ssid, const char *pass_line,
                     int frame, int px)
{
  lv_free(portal_join);
  lv_free(portal_url);
  portal_join = lv_strdup(join);
  portal_url  = lv_strdup(url);
  portal_frame = frame;
  portal_px    = px;

  if (portal_scr) lv_obj_clean(portal_scr);       /* it may be on the glass: kept, refilled */
  else            portal_scr = lvu_screen();

  const int cap_y = PQ_TOP + frame + PQ_CAP_GAP;
  lvu_label(portal_scr, LVF_SMALL, COL_YELLOW, DAT_TC, SCREEN_W / 2, PQ_TITLE_Y,
            L("WLAN einrichten", "WiFi setup"));
  lvu_canvas(portal_scr, PQ_CX1 - frame / 2, PQ_TOP, frame, frame, portal_qr_draw, (void *)1);
  lvu_canvas(portal_scr, PQ_CX2 - frame / 2, PQ_TOP, frame, frame, portal_qr_draw, NULL);
  lvu_label(portal_scr, LVF_SMALL, COL_YELLOW, DAT_TC, PQ_CX1, cap_y, L("1. WLAN verbinden", "1. Join WiFi"));
  lvu_label(portal_scr, LVF_SMALL, COL_YELLOW, DAT_TC, PQ_CX2, cap_y, L("2. Seite öffnen", "2. Open setup page"));
  lvu_label(portal_scr, LVF_SMALL, COL_WHITE, DAT_TC, PQ_CX1, cap_y + PQ_CAP_PITCH, ssid);
  lvu_label(portal_scr, LVF_SMALL, COL_WHITE, DAT_TC, PQ_CX1, cap_y + 2 * PQ_CAP_PITCH, pass_line);
  lvu_label(portal_scr, LVF_SMALL, COL_SKYBLUE, DAT_TC, PQ_CX2, cap_y + PQ_CAP_PITCH, url);
  return portal_scr;
}

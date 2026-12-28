/*======================================================================================
 *  radar — the DWD rain-radar animation: fetch, decode, frame store
 *
 *  net_task fetches a set of frames from the DWD GeoServer (WMS GetMap, png8) and
 *  decodes each into a full-screen 8-bit indexed frame in PSRAM; ui_task blits
 *  the frame to show into a page buffer and draws the overlays on top
 *  (page_radar.cpp). The handshake is two words under radar_mux: frames
 *  0..radar_valid-1 are published, and radar_busy is the one of them being
 *  decoded into right now, which nobody reads. A refresh replaces the set in place,
 *  slot by slot, so the loop stays complete while new frames arrive.
 *
 *  The decoded data are (c) Deutscher Wetterdienst, https://www.dwd.de/copyright.
 *====================================================================================*/
#ifndef RADAR_H
#define RADAR_H

#include "draw.h"
#include "settings.h"

/*  A round begins at a fixed place in the DWD's five-minute clock, not some time after the
 *  last one ended. For about two minutes after every full five minutes the server is
 *  overrun - 15 s a frame against 5.5 s late in the five minutes, some connections lost
 *  (measured 12 Dec 2026) - and the composite of a boundary is published 3 to 5 min after
 *  it. At +4:00 it is often there, and a minute is left for the round; what is missing then is
 *  asked for once more after +5:10 (radar_second_look()). */
#define RADAR_PERIOD_S      300UL
#define RADAR_START_S       240UL
#define RADAR_RETRY_MS      (60UL * 1000UL)

/*  Seconds from `now` (unix time) to the next start, 1 to RADAR_PERIOD_S. */
static inline uint32_t radar_wait_s(uint32_t now)
{
  return RADAR_PERIOD_S - (now + RADAR_PERIOD_S - RADAR_START_S) % RADAR_PERIOD_S;
}

/*  How many frames this panel can hold: a frame is SCREEN_W * SCREEN_H bytes, so
 *  25 fit at 480 x 320, 13 at 800 x 480 and 6 at 1024 x 600 - 7 and 2 when the code
 *  runs from PSRAM, as in the RGB builds (PANEL_RADAR_FRAMES).
 *  The settings are clamped to this; settings_frames() says how many the current
 *  step and span actually use. */
#define RADAR_FRAMES        ((SET_RADAR_FRAMES_MAX < PANEL_RADAR_FRAMES) \
                             ? SET_RADAR_FRAMES_MAX : PANEL_RADAR_FRAMES)

typedef struct {
  uint8_t     *img;                     /* SCREEN_W x SCREEN_H palette indices, PSRAM */
  uint32_t     t;                       /* unix time of the frame                */
  bool         future;                  /* a nowcast rather than an observation  */
  uint32_t     gen;                     /* +1 each time the slot is overwritten  */
  /*  The frame's palette in RGB565 (the CPU's word order). The painter's blit8() and
   *  /api/radar.bmp expand the indices through it. Per frame: GeoServer requantises
   *  every image. */
  uint16_t     pal[256];
} radar_frame_t;

extern radar_frame_t    *radar_frame;   /* RADAR_FRAMES entries, in PSRAM from radar_begin() */
extern volatile bool     radar_dirty;   /* the radar page needs recomposing         */
extern double            radar_lat, radar_lon;

/*  Allocates the frames and the download buffer; once, from setup(), after the page
 *  buffers. Fewer frames on a PSRAM shortage, never a failure. */
void radar_begin(void);
/*  One refresh of the whole set; true if any frame arrived. net_task only. */
bool net_radar_cycle(void);
/*  Asks once more for what the last round had to leave open, a minute or so after it; on
 *  every pass of net_task, and does nothing until that is due. */
void radar_second_look(void);
/*  Forgets the set, for when the page is switched off; net_task, between cycles. */
void radar_drop(void);
/*  The frame to show after `from`, -1 when there is none. Skips the busy slot and,
 *  while a refresh is half done, a frame no newer than the one before it. */
int  radar_next_frame(int from);

/*  The request for this page's map without the rain, and its drawing into a page buffer,
 *  `dim` / 256 as bright: for the flights page (flights.h). ui_task draws; false if it is
 *  not a PNG like the frames'. */
void radar_map_url(char *out, size_t len);
class LvPaint;
bool radar_draw_map(LvPaint &s, const uint8_t *png, size_t len, uint16_t dim);

/*  The radar page, composed through the painter: frame plus overlays. False while no
 *  frame is published, which is the few seconds at the head of a fetch cycle. ui_task. */
bool radar_compose(LvPaint &s);
/*  Top of the warning bars on the composed page, SCREEN_H when there are none. */
extern volatile int16_t radar_alert_top;

#endif /* RADAR_H */

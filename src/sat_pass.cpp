/*======================================================================================
 *  sat_pass — see include/sat_pass.h
 *====================================================================================*/
#include <Arduino.h>
#include <Sgp4.h>
#include <esp_heap_caps.h>
#include <new>
#include <string.h>
#include <time.h>
#include "sat_pass.h"
#include "satellites.h"
#include "logring.h"

#define PASS_REDO_S    (24UL * 3600UL)
#define PASS_BACK_S    (2UL * 3600UL)     /* start early: a pass under way counts too */
#define PASS_FAILS     3                  /* the library found none this often: done  */

/*  In PSRAM, allocated once. The search has its own copy of the elements, so ui_task
 *  can go on using the set in the meantime. `pub` is what sat_pass_list() hands out,
 *  guarded by sat_lock(). */
typedef struct {
  Sgp4       st;
  sat_pass_t work[SAT_PASS_MAX];
  sat_pass_t pub[SAT_PASS_MAX];
} pass_mem_t;

static pass_mem_t      *pm       = nullptr;
static volatile uint8_t pub_state = SAT_PASS_NONE;
static int              pub_n    = 0;

static bool     busy     = false;
static int      work_n   = 0;
static uint32_t s_gen    = 0;             /* the elements the list belongs to         */
static uint32_t s_from   = 0, s_until = 0;
static uint32_t s_done   = 0;             /* unix time of the last finished search    */
static int      s_all    = 0, s_fails = 0;
static uint32_t s_ms     = 0, s_ms_max = 0;      /* computing time, for the log       */

static uint32_t jd_unix(double jd) { return (uint32_t)((jd - 2440587.5) * 86400.0 + 0.5); }

/*  In sight at this moment? Leaves the position in st. */
static bool in_sight(Sgp4 &st, uint32_t t)
{
  st.findsat((unsigned long)t);
  return st.satVis >= 500 && st.satEl >= SAT_PASS_EL;
}

/*  The part of one pass that can be seen. False if there is none worth listing. */
static bool visible_part(Sgp4 &st, uint32_t top, sat_pass_t *q)
{
  /*  Three looks first, as most passes fall through here: by day or in shadow at the
   *  start, the top and the end means in between as well. */
  bool any = false;
  const uint32_t look[3] = { q->rise + 10, top, q->set - 10 };
  for (int i = 0; i < 3 && !any; i++) {
    st.findsat((unsigned long)look[i]);
    any = st.satVis >= 500;
  }
  if (!any) return false;

  q->from = q->to = q->best = 0;
  q->el_best = -1.0f;
  for (uint32_t t = q->rise; t <= q->set; t += SAT_PASS_STEP_S) {
    if (!in_sight(st, t)) continue;
    const float el = (float)st.satEl, az = (float)st.satAz;
    if (!q->from) { q->from = t; q->el_from = el; q->az_from = az; }
    q->to = t; q->el_to = el; q->az_to = az;
    if (el > q->el_best) { q->best = t; q->el_best = el; q->az_best = az; }
  }
  return q->from && q->to - q->from >= SAT_PASS_MIN_S;
}

static void publish(uint32_t now)
{
  sat_lock();
  memcpy(pm->pub, pm->work, sizeof(pm->pub));
  pub_n     = work_n;
  pub_state = SAT_PASS_READY;
  sat_unlock();
  busy   = false;
  s_done = now;

  char next[48] = "none";
  if (work_n) {
    struct tm lt; time_t t = (time_t)pm->work[0].from;
    localtime_r(&t, &lt);
    snprintf(next, sizeof(next), "%02d.%02d. %02d:%02d, %.0f deg", lt.tm_mday, lt.tm_mon + 1,
             lt.tm_hour, lt.tm_min, pm->work[0].el_best);
  }
  Log.printf("[iss] %d visible of %d passes, next %s; computed in %lu ms, longest step %lu ms\n",
             work_n, s_all, next, (unsigned long)s_ms, (unsigned long)s_ms_max);
}

/*  Takes a copy of the ISS's elements and sets the search up. */
static void start(uint32_t now)
{
  s_gen = sat_generation();
  busy  = false;

  if (!pm) {
    void *m = heap_caps_calloc(1, sizeof(pass_mem_t), MALLOC_CAP_SPIRAM);
    if (!m) { s_done = now; Log.printf("[iss] no PSRAM for the pass search\n"); return; }
    pm = new (m) pass_mem_t();
  }
  sat_lock();
  const Sgp4 *iss = sat_find(SAT_PASS_ID);
  if (iss) {
    pm->st = *iss;
    if (pub_state == SAT_PASS_NONE) pub_state = SAT_PASS_BUSY;
  }
  else {
    pub_state = SAT_PASS_NONE;
    pub_n     = 0;
  }
  sat_unlock();
  s_done = now;                           /* not again before something changes */
  if (!iss) return;

  s_from  = now;
  s_until = now + SAT_PASS_DAYS * 86400UL;
  s_all   = s_fails = work_n = 0;
  s_ms    = s_ms_max = 0;
  memset(pm->work, 0, sizeof(pm->work));
  busy = pm->st.initpredpoint((unsigned long)(now - PASS_BACK_S), 0.0);
  if (!busy) publish(now);
}

/*  One pass further. */
static void step(uint32_t now)
{
  const uint32_t t0 = millis();
  passinfo p;
  bool end = false;

  if (!pm->st.nextpass(&p, 20)) {
    end = ++s_fails >= PASS_FAILS;        /* never above this horizon, say */
  }
  else {
    s_fails = 0;
    sat_pass_t q;
    memset(&q, 0, sizeof(q));
    q.rise = jd_unix(p.jdstart);
    q.set  = jd_unix(p.jdstop);
    if (q.rise > s_until) end = true;
    else if (q.set > s_from) {
      s_all++;
      /*  findsat() does not touch the point nextpass() goes on from */
      if (p.maxelevation >= SAT_PASS_EL && visible_part(pm->st, jd_unix(p.jdmax), &q) &&
          q.to > s_from) {
        pm->work[work_n++] = q;
        end = work_n >= SAT_PASS_MAX;
      }
    }
  }

  const uint32_t ms = millis() - t0;
  s_ms += ms;
  if (ms > s_ms_max) s_ms_max = ms;
  if (end) publish(now);
}

void sat_pass_poll(uint32_t now)
{
  if (now < 1600000000UL) return;                         /* the clock is not set yet */
  if (sat_generation() == 0) return;                      /* nor are there elements   */
  if (sat_generation() != s_gen) { start(now); return; }
  if (busy) { step(now); return; }
  if (now - s_done > PASS_REDO_S ||
      (pub_n && pm->pub[0].to < now)) start(now);         /* only this task writes pub */
}

sat_pass_state_t sat_pass_list(sat_pass_t out[SAT_PASS_MAX], int *n, uint32_t now)
{
  *n = 0;
  sat_lock();
  const sat_pass_state_t st = (sat_pass_state_t)pub_state;
  if (st == SAT_PASS_READY)
    for (int i = 0; i < pub_n; i++)
      if (pm->pub[i].to >= now) out[(*n)++] = pm->pub[i];
  sat_unlock();
  return st;
}

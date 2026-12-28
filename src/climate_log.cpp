/*======================================================================================
 *  climate_log — see include/climate_log.h
 *====================================================================================*/
#include "climate_log.h"
#include "logring.h"

#include <LittleFS.h>
#include <string.h>

/*  The ring file. Its records use exactly the same indices as the RAM ring, so a
 *  commit writes the twelve bytes that changed at the slot they changed in, and a
 *  reload is a straight read into the ring's buffer with no translation.
 *
 *  CLIM_FILE itself lives in climate_log.h: the web server serves the file, so the
 *  path is part of this module's surface rather than private to it. */
#define CLIM_FILE_MAGIC  0x434C4733UL      /* 'C' 'L' 'G' '3' */
#define CLIM_FILE_VER    1
#define CLIM_FILE_DATA   32                /* header size, below */

/*  Every field is a uint32 so the on-disk size cannot depend on how the compiler
 *  chooses to pack it. */
typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t slots;
  uint32_t count;
  uint32_t head;
  uint32_t last;
  uint32_t dt;
  uint32_t reserved;
} clim_file_hdr_t;

/*  The CO2 file: a 16-byte header and one int16 per slot of the hourly ring, at the
 *  ring's own indices. It is created at its full size (17.5 kB), filled with "no
 *  data", so that every later write is two bytes in place.
 *
 *  It carries no count and no head of its own - those are the main file's. What it
 *  does carry is the time of the newest slot it was written for, and that is how a
 *  mismatch is noticed: if the main file is newer (a power cut between the two
 *  writes, or a firmware without CO2 ran for a while), the slots written in between
 *  hold year-old values and are blanked on load. */
#define CLIM_CO2_MAGIC   0x434C4331UL      /* 'C' 'L' 'C' '1' */
#define CLIM_CO2_DATA    16

typedef struct {
  uint32_t magic;
  uint32_t slots;
  uint32_t last;
  uint32_t reserved;
} clim_co2_hdr_t;

/*  The 5-minute ring's file: this header, the samples, the CO2 values, all of it at the
 *  ring's own indices. */
#define CLIM_FINE_MAGIC  0x434C4635UL      /* 'C' 'L' 'F' '5' */

typedef struct {
  uint32_t magic;
  uint32_t count;
  uint32_t head;
  uint32_t last;
} clim_fine_hdr_t;

/*  One accumulator per ring: seven running sums so the committed slot is the average
 *  over the interval rather than whatever happened to be read on the boundary. */
#define CLIM_ACC_N  7          /* the six of a sample, then CO2 */

typedef struct {
  double   sum[CLIM_ACC_N];
  uint32_t cnt[CLIM_ACC_N];
  uint32_t slot;
  bool     have;
} clim_acc_t;

static clim_ring_t fine = { NULL, CLIM_FINE_N, 0, 0, CLIM_FINE_DT, 0, NULL };
static clim_ring_t hour = { NULL, CLIM_HOUR_N, 0, 0, CLIM_HOUR_DT, 0, NULL };
static clim_acc_t  acc_fine;
static clim_acc_t  acc_hour;
static bool        ready        = false;
static bool        file_ok      = false;
static bool        co2_file_ok  = false;

/*--------------------------------------------------------------------------------------
 *  Ring mechanics
 *------------------------------------------------------------------------------------*/

static void sample_clear(clim_sample_t *s)
{
  s->t_in  = CLIM_NA; s->h_in  = CLIM_NA; s->p_in  = CLIM_NA;
  s->t_out = CLIM_NA; s->h_out = CLIM_NA; s->p_out = CLIM_NA;
}

static void ring_put(clim_ring_t *r, const clim_sample_t *s, int16_t co2)
{
  r->buf[r->head] = *s;
  r->co2[r->head] = co2;
  r->head = (uint16_t)((r->head + 1) % r->n);
  if (r->count < r->n) r->count++;
}

/*  Appends one slot at time `t`, first filling any slots skipped since the last
 *  one with explicit no-data. Without that a power cut would be drawn as a
 *  straight line from before it to after it.
 *
 *  Returns how many slots were written, which is what the file mirror needs to
 *  know: one in the normal case, more after an outage. */
static uint16_t ring_push(clim_ring_t *r, uint32_t t, const clim_sample_t *s,
                          int16_t co2)
{
  uint16_t written = 0;

  if (r->count && t > r->last) {
    uint32_t gap = (t - r->last) / r->dt;
    if (gap > r->n) gap = r->n;
    clim_sample_t na;
    sample_clear(&na);
    for (uint32_t k = 1; k < gap; k++) { ring_put(r, &na, CLIM_NA); written++; }
  }
  ring_put(r, s, co2);
  written++;
  r->last = t;
  return written;
}

const clim_sample_t *clim_get(const clim_ring_t *r, uint16_t i)
{
  if (!r || !r->buf || i >= r->count) return NULL;
  /* head points one past the newest, so the oldest retained slot is head - count. */
  uint16_t idx = (uint16_t)((r->head + r->n - r->count + i) % r->n);
  return &r->buf[idx];
}

float clim_co2(const clim_ring_t *r, uint16_t i)
{
  if (!r || !r->co2 || i >= r->count) return NAN;
  uint16_t idx = (uint16_t)((r->head + r->n - r->count + i) % r->n);
  return clim_dec_co2(r->co2[idx]);
}

uint32_t clim_time_of(const clim_ring_t *r, uint16_t i)
{
  if (!r || i >= r->count) return 0;
  return r->last - (uint32_t)(r->count - 1 - i) * r->dt;
}

uint16_t clim_span_samples(const clim_ring_t *r, uint32_t seconds)
{
  if (!r || !r->dt) return 0;
  uint32_t want = seconds / r->dt;
  if (want > r->count) want = r->count;
  return (uint16_t)want;
}

const clim_ring_t *clim_fine(void) { return &fine; }
const clim_ring_t *clim_hour(void) { return &hour; }

/*--------------------------------------------------------------------------------------
 *  Accumulation
 *------------------------------------------------------------------------------------*/

static void acc_reset(clim_acc_t *a)
{
  for (int i = 0; i < CLIM_ACC_N; i++) { a->sum[i] = 0.0; a->cnt[i] = 0; }
}

static void acc_add(clim_acc_t *a, int i, float v)
{
  if (isnan(v)) return;
  a->sum[i] += (double)v;
  a->cnt[i]++;
}

static float acc_mean(const clim_acc_t *a, int i)
{
  return a->cnt[i] ? (float)(a->sum[i] / (double)a->cnt[i]) : NAN;
}

static uint16_t acc_commit(clim_acc_t *a, clim_ring_t *r)
{
  clim_sample_t s;
  s.t_in  = clim_enc_t(acc_mean(a, 0));
  s.h_in  = clim_enc_t(acc_mean(a, 1));
  s.p_in  = clim_enc_p(acc_mean(a, 2));
  s.t_out = clim_enc_t(acc_mean(a, 3));
  s.h_out = clim_enc_t(acc_mean(a, 4));
  s.p_out = clim_enc_p(acc_mean(a, 5));
  return ring_push(r, a->slot * r->dt, &s, clim_enc_co2(acc_mean(a, 6)));
}

/*--------------------------------------------------------------------------------------
 *  The ring file
 *------------------------------------------------------------------------------------*/

/*  In pieces of 512 bytes: a flash write stops both cores, and one of this size is short. */
static bool write_pieces(File &f, const void *data, size_t left)
{
  const uint8_t *p = (const uint8_t *)data;
  while (left) {
    const size_t n = left > 512 ? 512 : left;
    if (f.write(p, n) != n) return false;
    p += n; left -= n;
  }
  return true;
}

static void hdr_fill(clim_file_hdr_t *h)
{
  h->magic    = CLIM_FILE_MAGIC;
  h->version  = CLIM_FILE_VER;
  h->slots    = CLIM_HOUR_N;
  h->count    = hour.count;
  h->head     = hour.head;
  h->last     = hour.last;
  h->dt       = CLIM_HOUR_DT;
  h->reserved = 0;
}

/*  Mirrors the `n` most recently written slots into the file, then the header.
 *
 *  The slots are head-n .. head-1 modulo the capacity, and because the file uses
 *  the ring's own indices this is a seek and a 12-byte write each. The normal case
 *  is n = 1: twelve bytes and a 32-byte header, 24 times a day. */
static void clim_file_write_tail(uint16_t n)
{
  if (!file_ok || n == 0) return;
  if (n > hour.n) n = hour.n;

  File f = LittleFS.open(CLIM_FILE, "r+");
  if (!f) {
    Log.println("[clim] cannot reopen the history file for update");
    file_ok = false;
    return;
  }

  bool ok = true;
  for (uint16_t k = 0; k < n && ok; k++) {
    uint16_t idx = (uint16_t)((hour.head + hour.n - n + k) % hour.n);
    uint32_t off = CLIM_FILE_DATA + (uint32_t)idx * sizeof(clim_sample_t);

    if (!f.seek(off)) ok = false;
    else if (f.write((const uint8_t *)&hour.buf[idx], sizeof(clim_sample_t))
             != sizeof(clim_sample_t)) ok = false;
  }

  clim_file_hdr_t h;
  hdr_fill(&h);
  if (ok) {
    if (!f.seek(0)) ok = false;
    else if (f.write((const uint8_t *)&h, sizeof(h)) != sizeof(h)) ok = false;
  }
  f.close();

  if (!ok) {
    Log.println("[clim] history file write failed, history is now RAM only");
    file_ok = false;
  }
}

/*  Creates the file with a header and no records. The ring fills slot 0, 1, 2 and
 *  so on, so the file grows a record at a time until it wraps, at which point every
 *  slot exists and later writes are all in place. */
static bool clim_file_create(void)
{
  File f = LittleFS.open(CLIM_FILE, "w");
  if (!f) return false;

  clim_file_hdr_t h;
  hour.count = 0;
  hour.head  = 0;
  hour.last  = 0;
  hdr_fill(&h);

  bool ok = (f.write((const uint8_t *)&h, sizeof(h)) == sizeof(h));
  f.close();
  return ok;
}

/*  Writes the whole file from RAM: the header, then every live slot. For putting
 *  the history back after a new filesystem image has replaced the old file (see
 *  clim_save_all()); 105 kB in 512-byte pieces. */
static bool clim_file_rewrite(void)
{
  File f = LittleFS.open(CLIM_FILE, "w");
  if (!f) return false;

  clim_file_hdr_t h;
  hdr_fill(&h);
  bool ok = (f.write((const uint8_t *)&h, sizeof(h)) == sizeof(h));

  /*  The same slots clim_file_load() reads back: 0 .. count-1 before the ring has
   *  wrapped, all of them after. */
  const uint16_t want = (hour.count >= hour.n) ? hour.n : hour.count;
  ok = ok && write_pieces(f, hour.buf, (size_t)want * sizeof(clim_sample_t));
  f.close();
  return ok;
}

static bool clim_file_load(void)
{
  File f = LittleFS.open(CLIM_FILE, "r");
  if (!f) return false;

  clim_file_hdr_t h;
  if (f.read((uint8_t *)&h, sizeof(h)) != (int)sizeof(h)) {
    f.close();
    return false;
  }

  if (h.magic != CLIM_FILE_MAGIC || h.version != CLIM_FILE_VER ||
      h.slots != (uint32_t)CLIM_HOUR_N || h.dt != (uint32_t)CLIM_HOUR_DT ||
      h.count > h.slots || h.head >= h.slots) {
    Log.printf("[clim] history file rejected (magic %08lx slots %lu dt %lu "
                  "count %lu head %lu) - starting fresh\n",
                  (unsigned long)h.magic, (unsigned long)h.slots,
                  (unsigned long)h.dt, (unsigned long)h.count,
                  (unsigned long)h.head);
    f.close();
    return false;
  }

  /*  Before the ring wraps, head == count and the live records are 0..count-1.
   *  Afterwards every slot holds something. Either way the file's indices are the
   *  ring's, so this is one read straight into the ring buffer. */
  uint16_t want = (h.count >= h.slots) ? (uint16_t)h.slots : (uint16_t)h.count;
  size_t   need = (size_t)want * sizeof(clim_sample_t);

  if (need && f.read((uint8_t *)hour.buf, need) != need) {
    Log.println("[clim] history file is shorter than its header claims");
    f.close();
    return false;
  }
  f.close();

  hour.count = (uint16_t)h.count;
  hour.head  = (uint16_t)h.head;
  hour.last  = h.last;
  return true;
}

/*--------------------------------------------------------------------------------------
 *  The CO2 file
 *------------------------------------------------------------------------------------*/

/*  Writes the whole file from the RAM array: header, then every slot. Used to
 *  create it and to put it right after a mismatch; 17.5 kB. */
static bool clim_co2_file_rewrite(void)
{
  File f = LittleFS.open(CLIM_CO2_FILE, "w");
  if (!f) return false;

  clim_co2_hdr_t h = { CLIM_CO2_MAGIC, CLIM_HOUR_N, hour.last, 0 };
  bool ok = (f.write((const uint8_t *)&h, sizeof(h)) == sizeof(h));

  ok = ok && write_pieces(f, hour.co2, sizeof(int16_t) * CLIM_HOUR_N);
  f.close();
  return ok;
}

/*  Reads the file into the ring's CO2 array and brings it into step with the main
 *  ring. Returns false when there was no usable file; the array is then all "no
 *  data" and the caller creates a fresh one. `*dirty` is set when the array had to
 *  be corrected and the file should be rewritten from it. */
static bool clim_co2_file_load(bool *dirty)
{
  *dirty = false;

  File f = LittleFS.open(CLIM_CO2_FILE, "r");
  if (!f) return false;

  clim_co2_hdr_t h;
  size_t         need = sizeof(int16_t) * CLIM_HOUR_N;
  bool ok = (f.read((uint8_t *)&h, sizeof(h)) == (int)sizeof(h)) &&
            h.magic == CLIM_CO2_MAGIC && h.slots == (uint32_t)CLIM_HOUR_N &&
            (f.read((uint8_t *)hour.co2, need) == need);
  f.close();

  /*  Newer than the ring it belongs to, or the ring is empty: nothing in it can be
   *  matched to a slot. */
  if (ok && (hour.count == 0 || h.last > hour.last)) ok = false;

  if (!ok) {
    for (uint16_t i = 0; i < CLIM_HOUR_N; i++) hour.co2[i] = CLIM_NA;
    return false;
  }

  if (h.last < hour.last) {
    /*  The main ring moved on without this file: blank the slots it wrote since. */
    uint32_t behind = (hour.last - h.last) / CLIM_HOUR_DT;
    if (behind > CLIM_HOUR_N) behind = CLIM_HOUR_N;
    for (uint32_t k = 1; k <= behind; k++) {
      uint16_t idx = (uint16_t)((hour.head + CLIM_HOUR_N - k) % CLIM_HOUR_N);
      hour.co2[idx] = CLIM_NA;
    }
    Log.printf("[clim] CO2 history was %lu h behind, those hours are blank\n",
               (unsigned long)behind);
    *dirty = true;
  }
  return true;
}

/*  The two-byte counterpart of clim_file_write_tail(). */
static void clim_co2_file_write_tail(uint16_t n)
{
  if (!co2_file_ok || n == 0) return;
  if (n > hour.n) n = hour.n;

  File f = LittleFS.open(CLIM_CO2_FILE, "r+");
  if (!f) { co2_file_ok = false; return; }

  bool ok = true;
  for (uint16_t k = 0; k < n && ok; k++) {
    uint16_t idx = (uint16_t)((hour.head + hour.n - n + k) % hour.n);
    uint32_t off = CLIM_CO2_DATA + (uint32_t)idx * sizeof(int16_t);

    if (!f.seek(off)) ok = false;
    else if (f.write((const uint8_t *)&hour.co2[idx], sizeof(int16_t))
             != sizeof(int16_t)) ok = false;
  }

  clim_co2_hdr_t h = { CLIM_CO2_MAGIC, CLIM_HOUR_N, hour.last, 0 };
  if (ok) {
    if (!f.seek(0)) ok = false;
    else if (f.write((const uint8_t *)&h, sizeof(h)) != sizeof(h)) ok = false;
  }
  f.close();

  if (!ok) {
    Log.println("[clim] CO2 history file write failed, CO2 history is now RAM only");
    co2_file_ok = false;
  }
}

/*--------------------------------------------------------------------------------------
 *  The 5-minute ring
 *------------------------------------------------------------------------------------*/

static void ring_clear(clim_ring_t *r)
{
  for (uint16_t i = 0; i < r->n; i++) { sample_clear(&r->buf[i]); r->co2[i] = CLIM_NA; }
  /*  count and head as well as the samples. Leaving count behind would leave the
   *  pages drawing a year of cleared slots, which plot as a flat line at the
   *  bottom rather than as absent data. */
  r->count = r->head = 0;
  r->last  = 0;
}

/*  LittleFS keeps the old file until the new one is closed, so a power cut in here costs
 *  an hour and not the file. */
bool clim_save_fine(void)
{
  if (!ready) return false;
  File f = LittleFS.open(CLIM_FINE_FILE, "w");
  if (!f) return false;

  const clim_fine_hdr_t h = { CLIM_FINE_MAGIC, fine.count, fine.head, fine.last };
  const size_t nb = sizeof(clim_sample_t) * fine.n, nc = sizeof(int16_t) * fine.n;
  const bool   ok = f.write((const uint8_t *)&h, sizeof(h)) == sizeof(h) &&
                    f.write((const uint8_t *)fine.buf, nb) == nb &&
                    f.write((const uint8_t *)fine.co2, nc) == nc;
  f.close();
  if (!ok) {
    Log.println("[clim] cannot write the 24 h file");
    LittleFS.remove(CLIM_FINE_FILE);
  }
  return ok;
}

static bool clim_fine_load(void)
{
  if (!LittleFS.exists(CLIM_FINE_FILE)) return false;
  File f = LittleFS.open(CLIM_FINE_FILE, "r");
  if (!f) return false;

  clim_fine_hdr_t h;
  const size_t nb = sizeof(clim_sample_t) * fine.n, nc = sizeof(int16_t) * fine.n;
  const bool   ok = f.size() == sizeof(h) + nb + nc &&
                    f.read((uint8_t *)&h, sizeof(h)) == sizeof(h) &&
                    h.magic == CLIM_FINE_MAGIC && h.count <= fine.n && h.head < fine.n &&
                    f.read((uint8_t *)fine.buf, nb) == nb &&
                    f.read((uint8_t *)fine.co2, nc) == nc;
  f.close();
  if (!ok) {
    Log.println("[clim] the 24 h file cannot be used");
    ring_clear(&fine);
    return false;
  }
  fine.count = (uint16_t)h.count;
  fine.head  = (uint16_t)h.head;
  fine.last  = h.last;
  return true;
}

/*  Once, when the time is known: what was loaded ends where the last run did. No-data
 *  slots up to now, or the trace would stand there as if it were current until the first
 *  new slot closes. A file from the future is the work of a wrong clock. */
static void fine_settle(uint32_t slot)
{
  if (!fine.count) return;
  const uint32_t before = (slot - 1) * fine.dt;          /* the last slot that is over */

  if (fine.last > before + 3600UL) ring_clear(&fine);
  else if (fine.last < before) {
    clim_sample_t na;
    sample_clear(&na);
    ring_push(&fine, before, &na, CLIM_NA);
  }
}

/*--------------------------------------------------------------------------------------
 *  Public
 *------------------------------------------------------------------------------------*/

bool clim_begin(void)
{
  size_t nf = sizeof(clim_sample_t) * CLIM_FINE_N;
  size_t nh = sizeof(clim_sample_t) * CLIM_HOUR_N;

  fine.buf = (clim_sample_t *)ps_malloc(nf);
  hour.buf = (clim_sample_t *)ps_malloc(nh);
  if (!fine.buf) fine.buf = (clim_sample_t *)malloc(nf);
  if (!hour.buf) hour.buf = (clim_sample_t *)malloc(nh);

  size_t cf = sizeof(int16_t) * CLIM_FINE_N;
  size_t ch = sizeof(int16_t) * CLIM_HOUR_N;
  fine.co2 = (int16_t *)ps_malloc(cf);
  hour.co2 = (int16_t *)ps_malloc(ch);
  if (!fine.co2) fine.co2 = (int16_t *)malloc(cf);
  if (!hour.co2) hour.co2 = (int16_t *)malloc(ch);

  if (!fine.buf || !hour.buf || !fine.co2 || !hour.co2) {
    Log.printf("[clim] could not allocate %u + %u bytes, history disabled\n",
                  (unsigned)(nf + cf), (unsigned)(nh + ch));
    return false;
  }

  ring_clear(&fine);
  ring_clear(&hour);

  acc_reset(&acc_fine); acc_fine.have = false;
  acc_reset(&acc_hour); acc_hour.have = false;

  ready = true;

  /*  LittleFS has to be mounted already — clim_begin() is called after it in
   *  setup() for exactly this reason. */
  if (clim_file_load()) {
    file_ok = true;
    Log.printf("[clim] reloaded %u hourly samples from %s, newest %lu\n",
                  (unsigned)hour.count, CLIM_FILE, (unsigned long)hour.last);
  }
  else {
    file_ok = clim_file_create();
    if (!file_ok) Log.println("[clim] cannot create the history file, history is RAM only");
  }

  /*  After the main ring, because the CO2 array is matched against it. */
  bool co2_dirty = false;
  if (clim_co2_file_load(&co2_dirty)) {
    co2_file_ok = co2_dirty ? clim_co2_file_rewrite() : true;
  }
  else {
    co2_file_ok = clim_co2_file_rewrite();
  }
  if (!co2_file_ok) {
    Log.println("[clim] cannot write the CO2 history file, CO2 history is RAM only");
  }

  if (clim_fine_load()) {
    Log.printf("[clim] reloaded %u five-minute samples from %s, newest %lu\n",
               (unsigned)fine.count, CLIM_FINE_FILE, (unsigned long)fine.last);
  }

  Log.printf("[clim] %u h fine + %u d coarse, %u + %u bytes of PSRAM, "
                "file %u bytes\n",
                (unsigned)(CLIM_FINE_N * CLIM_FINE_DT / 3600),
                (unsigned)(CLIM_HOUR_N * CLIM_HOUR_DT / 86400),
                (unsigned)(nf + cf), (unsigned)(nh + ch),
                (unsigned)(CLIM_FILE_DATA + nh));
  return true;
}

void clim_reset(void)
{
  if (!ready) {
    Log.println("[clim] reset ignored, history was never allocated");
    return;
  }

  ring_clear(&fine);
  ring_clear(&hour);

  acc_reset(&acc_fine); acc_fine.have = false;
  acc_reset(&acc_hour); acc_hour.have = false;

  /*  Recreated rather than deleted, so the next clim_tick() has somewhere to write
   *  and /climate.dat keeps answering instead of 404-ing. */
  file_ok     = clim_file_create();
  co2_file_ok = clim_co2_file_rewrite();
  clim_save_fine();
  Log.printf("[clim] history cleared%s\n",
             file_ok ? "" : " (file could not be recreated, RAM only)");
}

bool clim_save_all(void)
{
  if (!ready) return false;
  file_ok     = clim_file_rewrite();
  co2_file_ok = clim_co2_file_rewrite();
  clim_save_fine();
  Log.printf("[clim] history written back: %u hourly samples%s\n", (unsigned)hour.count,
             (file_ok && co2_file_ok) ? "" : " - FAILED, history is RAM only");
  return file_ok && co2_file_ok;
}

void clim_tick(uint32_t now_unix,
               float t_in,  float h_in,  float p_in,
               float t_out, float h_out, float p_out,
               float co2_in)
{
  if (!ready || now_unix < 1000000000UL) return;         /* clock not set yet */

  uint32_t sf = now_unix / CLIM_FINE_DT;
  uint32_t sh = now_unix / CLIM_HOUR_DT;

  if (!acc_fine.have) { fine_settle(sf); acc_fine.slot = sf; acc_fine.have = true; }
  if (!acc_hour.have) { acc_hour.slot = sh; acc_hour.have = true; }

  if (sf != acc_fine.slot) {
    acc_commit(&acc_fine, &fine);
    acc_reset(&acc_fine);
    acc_fine.slot = sf;
  }
  if (sh != acc_hour.slot) {
    uint16_t n = acc_commit(&acc_hour, &hour);
    acc_reset(&acc_hour);
    acc_hour.slot = sh;
    clim_file_write_tail(n);            /* 24 twelve-byte writes a day */
    clim_co2_file_write_tail(n);
    clim_save_fine();
  }

  const float v[CLIM_ACC_N] = { t_in, h_in, p_in, t_out, h_out, p_out, co2_in };
  for (int i = 0; i < CLIM_ACC_N; i++) {
    acc_add(&acc_fine, i, v[i]);
    acc_add(&acc_hour, i, v[i]);
  }
}

/*  Pressure now minus pressure `hours` ago. Prefers the indoor channel: a room is
 *  not airtight, so the BME280 reads station pressure, and it is sampled far more
 *  reliably than the forecast figure. Searches outward from the target slot, since
 *  the exact one may be a gap. */
float clim_pressure_delta(float hours)
{
  if (!ready || fine.count < 3) return NAN;

  uint16_t back = (uint16_t)lroundf(hours * 3600.0f / (float)fine.dt);
  if (back >= fine.count) back = (uint16_t)(fine.count - 1);

  int  newest = (int)fine.count - 1;
  int  target = newest - (int)back;
  if (target < 0) target = 0;

  float now_p = NAN, then_p = NAN;
  bool  use_in = true;

  /*  Both ends from the SAME channel. The indoor one is station pressure and the
   *  outdoor one is reduced to sea level, so a difference across the two would be
   *  the altitude of the house and not a trend - which is what the first three
   *  hours after swapping a BME280 for an SCD4x would otherwise show. */
  for (int i = newest; i >= 0 && isnan(now_p); i--) {
    const clim_sample_t *s = clim_get(&fine, (uint16_t)i);
    if (!s) continue;
    if (s->p_in  != CLIM_NA) { now_p = clim_dec_p(s->p_in); use_in = true; }
    else if (s->p_out != CLIM_NA) { now_p = clim_dec_p(s->p_out); use_in = false; }
  }

  /*  Walk away from the target in both directions, nearest first, so a short gap
   *  costs accuracy rather than the whole answer. */
  for (int d = 0; d < (int)fine.count && isnan(then_p); d++) {
    for (int sgn = -1; sgn <= 1 && isnan(then_p); sgn += 2) {
      int i = target + sgn * d;
      if (i < 0 || i > newest) continue;
      const clim_sample_t *s = clim_get(&fine, (uint16_t)i);
      if (!s) continue;
      int16_t raw = use_in ? s->p_in : s->p_out;
      if (raw != CLIM_NA) then_p = clim_dec_p(raw);
      if (d == 0) break;
    }
  }

  if (isnan(now_p) || isnan(then_p)) return NAN;
  return now_p - then_p;
}

/*--------------------------------------------------------------------------------------
 *  Psychrometrics
 *------------------------------------------------------------------------------------*/

#define MAGNUS_A  17.62f
#define MAGNUS_B  243.12f

float dew_point_c(float t_c, float rh_pct)
{
  if (isnan(t_c) || isnan(rh_pct) || rh_pct <= 0.0f) return NAN;
  if (rh_pct > 100.0f) rh_pct = 100.0f;

  float g = logf(rh_pct / 100.0f) + (MAGNUS_A * t_c) / (MAGNUS_B + t_c);
  return (MAGNUS_B * g) / (MAGNUS_A - g);
}

float abs_humidity_gm3(float t_c, float rh_pct)
{
  if (isnan(t_c) || isnan(rh_pct) || rh_pct < 0.0f) return NAN;
  if (rh_pct > 100.0f) rh_pct = 100.0f;

  /*  Saturation vapour pressure in hPa, then the ideal-gas form of the water
   *  content: 216.7 is M_w / R in g*K/(J) scaled for hPa and m3. */
  float es = 6.112f * expf((MAGNUS_A * t_c) / (MAGNUS_B + t_c));
  float e  = es * rh_pct / 100.0f;
  return 216.7f * e / (273.15f + t_c);
}

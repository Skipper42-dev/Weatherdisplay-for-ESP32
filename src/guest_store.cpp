/*======================================================================================
 *  guest_store - see include/guest_store.h
 *
 *  The list is changed in the web server's task only, which needs the lock just for that; ui_task
 *  takes it to read. Nobody holds it while a guest is read or written; only the names of the files are
 *  looked up with it.
 *====================================================================================*/
#include "guest_store.h"

#if PANEL_SKY
#include <Arduino.h>
#include <LittleFS.h>
#ifdef ESP_PLATFORM
#include <Preferences.h>
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#endif
#include "app.h"
#include "esp_heap_caps.h"
#include "logring.h"
#include "settings.h"
#include "tls.h"

#define SHIPPED "/guests"
#define OWN     "/plugins"
#define KEEP_MS 120000UL                   /* a guest nobody fetches is forgotten         */
#define READ_STACK 16384                   /* in PSRAM, see read_text()                   */

typedef struct {
  guest_head_t head;
  char        *error;                      /* NULL: it can be played                      */
  uint16_t     bytes;
  uint8_t      from;
  bool         off, unread, hidden;        /* hidden: behind an own one of the same id    */
} entry_t;

static SemaphoreHandle_t mux = NULL;
static entry_t          *list = NULL;
static int               count = 0;
static guest_now_t       now = {};
static bool              seen = false;     /* `now` has been set                          */

/*  Asked for and not read yet; read and not fetched yet. */
static struct { char id[GUEST_ID]; bool show; uint32_t ms; } want = {};
static struct { guest_t g; guest_file_t *f; bool show; uint32_t ms; } ready = {};

static void lock(void)   { if (mux) xSemaphoreTake(mux, portMAX_DELAY); }
static void unlock(void) { if (mux) xSemaphoreGive(mux); }
static void *psram(size_t n)
{
  void *p = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) guest_starved = true;
  return p;
}

/*----- those of the firmware ---------------------------------------------------------------*/

static const struct { const char *id, *de, *en, *when_de, *when_en; } FIRMWARE[] = {
  { "iss",       "Raumstation ISS", "Space station ISS", "bei jedem echten Überflug, der hier zu sehen ist", "with each real pass that can be seen here" },
  { "planets",   "Namen der Planeten", "Names of the planets", "klare Nacht, in der ein Planet zu sehen ist", "a clear night with a planet in the sky" },
  { "aurora",    "Polarlicht", "Northern lights", "klare Nacht, wenn die Vorhersage es für möglich hält", "a clear night when the forecast allows them" },
  { "fireworks", "Feuerwerk", "Fireworks", "Silvester ab 18 Uhr bis 2 Uhr", "New Year's Eve from 18 h to 2 h" } };
#define FIRMWARES ((int)(sizeof(FIRMWARE) / sizeof(FIRMWARE[0])))
static_assert(G_FILE == FIRMWARES + 1, "FIRMWARE[] has to follow guest_t");

const char *guest_id(guest_t g) { return g > G_NONE && g < G_FILE ? FIRMWARE[g - 1].id : ""; }
static guest_t of_firmware(const char *id)
{
  for (int i = 0; i < FIRMWARES; i++) if (!strcmp(FIRMWARE[i].id, id)) return (guest_t)(i + 1);
  return G_NONE;
}

/*----- the list ------------------------------------------------------------------------------*/

static entry_t *find(const char *id, int from = -1)
{
  for (int i = 0; i < count; i++) if (!strcmp(list[i].head.id, id) && (from < 0 ? !list[i].hidden : list[i].from == from)) return &list[i];
  return NULL;
}
static void set_hidden(void)
{
  for (int i = 0; i < count; i++) list[i].hidden = list[i].from == GS_SHIPPED && find(list[i].head.id, GS_OWN);
}
static void drop(entry_t *e)
{
  heap_caps_free(e->error);
  memmove(e, e + 1, (size_t)(list + --count - e) * sizeof(*e));
}

static void path_of(const char *id, int from, char *o, size_t cap) { snprintf(o, cap, "%s/%s.json", from == GS_OWN ? OWN : SHIPPED, id); }
bool guest_path(const char *id, char *path, size_t cap)
{
  const entry_t *e = list ? find(id) : NULL;
  if (!e || e->from == GS_FIRMWARE) return false;
  path_of(id, e->from, path, cap);
  return true;
}

/*  Reads a guest, and with `needs` tries it as well. Its functions call themselves for each group in a
 *  group and each bracket in a bracket: at the limits of the format that takes close to 10 kB of stack, and
 *  the task of the web server has 8. So it happens in a task of its own whose stack lies in PSRAM. That is
 *  allowed because nothing in there uses the flash. */
typedef struct { const char *text; size_t len; guest_needs_t *needs; char *why; size_t cap; guest_file_t *f; SemaphoreHandle_t done; } reading_t;
static void read_now(reading_t &r)
{
  r.f = guest_read(r.text, r.len, r.why, r.cap);
  if (!r.f || !r.needs || guest_trial(r.f, r.why, r.cap, r.needs)) return;
  guest_free(r.f);
  r.f = NULL;
}
static guest_file_t *read_text(const char *text, size_t len, guest_needs_t *needs, char *why, size_t cap)
{
  reading_t r = { text, len, needs, why, cap, NULL, NULL };
#ifdef ESP_PLATFORM
  TaskHandle_t h = NULL;
  r.done = xSemaphoreCreateBinary();
  if (!r.done || xTaskCreatePinnedToCoreWithCaps([](void *p) {
        reading_t *q = (reading_t *)p;
        read_now(*q);
        xSemaphoreGive(q->done);
        vTaskSuspend(NULL);
      }, "Guest", READ_STACK, &r, uxTaskPriorityGet(NULL), &h, xPortGetCoreID(), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
    if (r.done) vSemaphoreDelete(r.done);
    guest_starved = true;
    strlcpy(why, L("kein Speicher frei", "no memory left"), cap);
    return NULL;
  }
  xSemaphoreTake(r.done, portMAX_DELAY);
#ifdef LVGL_TEST
  Log.printf("sky: guest read, %u of %d B of stack left\n", (unsigned)uxTaskGetStackHighWaterMark(h), READ_STACK);
#endif
  vTaskDeleteWithCaps(h);
  vSemaphoreDelete(r.done);
#else
  read_now(r);
#endif
  return r.f;
}

/*  A whole file; the caller frees it. */
static char *read_file(const char *path, size_t *len)
{
  File        f = LittleFS.open(path, "r");
  const size_t n = f ? f.size() : 0;
  char        *b = n && n <= GUEST_BYTES ? (char *)psram(n + 1) : NULL;
  if (b && f.read((uint8_t *)b, n) != n) { heap_caps_free(b); b = NULL; }
  if (f) f.close();
  *len = n;
  return b;
}
static guest_file_t *load(const char *id, int from, size_t *len, char *why, size_t cap)
{
  char path[48];
  path_of(id, from, path, sizeof(path));
  guest_starved = false;
  char *b = read_file(path, len);
  if (!b) { strlcpy(why, *len > GUEST_BYTES ? L("die Datei ist zu groß", "the file is too large") : L("die Datei lässt sich nicht lesen", "the file cannot be read"), cap); return NULL; }
  guest_file_t *f = read_text(b, *len, NULL, why, cap);
  heap_caps_free(b);
  if (f && strcmp(guest_head(f).id, id)) {
    snprintf(why, cap, L("die Datei müsste %s.json heißen", "the file should be called %s.json"), guest_head(f).id);
    guest_free(f);
    f = NULL;
  }
  return f;
}
static void set_error(entry_t *e, const char *why)
{
  char *t = (char *)psram(strlen(why) + 1), *was = e->error;
  if (t) strcpy(t, why);
  lock();
  e->error = t;
  unlock();
  heap_caps_free(was);
  Log.printf("sky: guest %s cannot be played: %s\n", e->head.id, why);
}

/*  The names of the files in one folder; what is in them follows one by one. */
static void list_folder(const char *path, int from)
{
  File d = LittleFS.open(path, "r");
  if (!d || !d.isDirectory()) return;
  for (File f = d.openNextFile(); f && count < GUESTS_ALL; f = d.openNextFile()) {
    const char  *n = f.name(), *s = strrchr(n, '/'), *dot;
    if (s) n = s + 1;
    dot = strrchr(n, '.');
    if (f.isDirectory() || !dot || strcmp(dot, ".json") || dot == n || dot - n >= GUEST_ID) continue;
    entry_t &e = list[count];
    e = {};
    memcpy(e.head.id, n, (size_t)(dot - n));
    e.bytes  = (uint16_t)min<size_t>(f.size(), 65535);
    e.from   = (uint8_t)from;
    e.unread = true;
    count++;
  }
}

/*  "a,b,c": those that are switched off. */
static void read_off(char *o, size_t cap)
{
  *o = '\0';
#ifdef ESP_PLATFORM
  Preferences p;
  if (p.begin("guests", true)) { p.getString("off", o, cap); p.end(); }
#endif
}
static bool in_list(const char *all, const char *id)
{
  const size_t n = strlen(id);
  for (const char *p = all; (p = strstr(p, id)) != NULL; p += n) if ((p == all || p[-1] == ',') && (!p[n] || p[n] == ',')) return true;
  return false;
}
#define OFF_BYTES (GUESTS_ALL * GUEST_ID)
static void write_off(void)
{
#ifdef ESP_PLATFORM
  char *s = (char *)psram(OFF_BYTES);
  if (!s) return;
  for (int i = 0; i < count; i++) if (list[i].off && !in_list(s, list[i].head.id)) {
    if (*s) strlcat(s, ",", OFF_BYTES);
    strlcat(s, list[i].head.id, OFF_BYTES);
  }
  Preferences p;
  if (p.begin("guests", false)) { p.putString("off", s); p.end(); }
  heap_caps_free(s);
#endif
}

static void make_list(void)
{
  char *off = (char *)psram(OFF_BYTES);
  lock();
  while (count) drop(&list[count - 1]);
  for (int i = 0; i < FIRMWARES; i++) {
    entry_t &e = list[count++];
    e = {};
    strlcpy(e.head.id, FIRMWARE[i].id, sizeof(e.head.id));
  }
  list_folder(SHIPPED, GS_SHIPPED);
  if (count == FIRMWARES) Log.println("sky: the filesystem image has no guests (" SHIPPED ")");
  list_folder(OWN, GS_OWN);
  set_hidden();
  if (off) {
    read_off(off, OFF_BYTES);
    for (int i = 0; i < count; i++) list[i].off = in_list(off, list[i].head.id);
  }
  unlock();
  heap_caps_free(off);
}

void guest_store_begin(void)
{
  if (list) return;
  mux = xSemaphoreCreateMutex();
  list = (entry_t *)psram(GUESTS_ALL * sizeof(entry_t));
  if (!list) { Log.println("sky: no memory for the list of guests"); return; }
  make_list();
}

/*----- one pass of the web server's task ---------------------------------------------------------*/

static void read_wanted(void)
{
  char          id[GUEST_ID];
  lock();
  strcpy(id, want.id);
  const bool     show = want.show;
  const guest_t  g    = of_firmware(id);
  entry_t       *e    = g == G_NONE ? find(id) : NULL;
  *want.id = '\0';
  unlock();

  guest_file_t *f = NULL;
  if (g == G_NONE) {
    char   why[160] = "";
    size_t n;
    if (!e) return;
    f = load(id, e->from, &n, why, sizeof(why));
    if (!f && guest_starved) { Log.printf("sky: guest %s has to wait: no memory left\n", id); return; }
    if (!f) { set_error(e, why); return; }
  }
  lock();
  guest_file_t *was = ready.f;
  ready = { g == G_NONE ? G_FILE : g, f, show, millis() };
  unlock();
  guest_free(was);
}

/*  A file needs up to 150 kB while it is read. Together with a reply on its way or a sky in work
 *  that is more than the boards of 8 MB have left, and the guests are what can wait. */
static bool crowded(void)
{
#ifdef ESP_PLATFORM
  return tls_running > 0 || heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 176 * 1024;
#else
  return false;
#endif
}

void guest_store_poll(void)
{
  if (!list || ota_active) return;
  if (*want.id) {
    if (!crowded() || millis() - want.ms > 15000) read_wanted();
    return;
  }
  if (ready.g != G_NONE && millis() - ready.ms > KEEP_MS) {
    lock();
    guest_file_t *f = ready.f;
    ready = {};
    unlock();
    guest_free(f);
  }

  /*  At the start one file after the other, with room for the requests in between; what has not found
   *  a quiet moment after a minute comes all the same. */
  static uint32_t last = 0, wait = 30;
  if (millis() - last < wait) return;
  last = millis();
  wait = 30;
  if (last < 60000 && crowded()) return;
  for (int i = 0; i < count; i++) {
    entry_t &e = list[i];
    if (!e.unread) continue;
    char          why[160] = "";
    size_t        n;
    guest_file_t *f = load(e.head.id, e.from, &n, why, sizeof(why));
    static uint8_t tries = 0;
    if (!f && guest_starved && ++tries < 30) { wait = 1000; return; }
    tries = 0;
    lock();
    if (f) e.head = guest_head(f);
    e.unread = false;
    unlock();
    if (!f) set_error(&e, why);
    guest_free(f);
    int left = 0, shipped = 0, own = 0;
    for (int k = 0; k < count; k++) { left += list[k].unread; shipped += list[k].from == GS_SHIPPED && !list[k].error; own += list[k].from == GS_OWN && !list[k].error; }
    if (!left) Log.printf("sky: guests: %d of the firmware, %d files of the image, %d own\n", FIRMWARES, shipped, own);
    return;
  }
}

/*----- for the task that draws ----------------------------------------------------------------------*/

void guest_store_sky(const guest_now_t &n)
{
  lock();
  now  = n;
  seen = true;
  unlock();
}

bool guest_on(guest_t g) { return !list || g == G_NONE || g >= G_FILE || !list[g - 1].off; }

float guest_files(const char *but, float at, char *id)
{
  float sum = 0;
  if (!list) return 0;
  lock();
  for (int i = 0; i < count; i++) {
    const entry_t &e = list[i];
    if (e.from == GS_FIRMWARE || e.off || e.unread || e.hidden || e.error || !strcmp(e.head.id, but) || !guest_may(e.head.when, now)) continue;
    sum += guest_weight(e.head, now);
    if (id && sum > at) { strcpy(id, e.head.id); break; }
  }
  unlock();
  return sum;
}

void guest_ask(const char *id, bool show)
{
  lock();
  if (show || !*want.id) {
    strlcpy(want.id, id, sizeof(want.id));
    want.show = show;
    want.ms   = millis();
  }
  unlock();
}

bool guest_get(guest_t *g, guest_file_t **f, bool *show)
{
  if (ready.g == G_NONE) return false;
  lock();
  *g    = ready.g;
  *f    = ready.f;
  *show = ready.show;
  ready = {};
  unlock();
  return *g != G_NONE;
}

/*----- for the status page ------------------------------------------------------------------------------*/

bool guest_info(int i, guest_info_t *o)
{
  const bool en = cfg.lang == LANG_EN;
  if (!list) return false;
  for (int k = 0; k < count; k++) {
    const entry_t &e = list[k];
    if (e.hidden || i--) continue;
    *o = {};
    strcpy(o->id, e.head.id);
    o->from  = e.from;
    o->on    = !e.off;
    o->bytes = e.bytes;
    if (e.from == GS_FIRMWARE) {
      strlcpy(o->name, en ? FIRMWARE[k].en : FIRMWARE[k].de, sizeof(o->name));
      strlcpy(o->when, en ? FIRMWARE[k].when_en : FIRMWARE[k].when_de, sizeof(o->when));
      return true;
    }
    o->hides = e.from == GS_OWN && find(e.head.id, GS_SHIPPED);
    strlcpy(o->name, *e.head.name[en] ? e.head.name[en] : e.head.id, sizeof(o->name));
    if (e.error) strlcpy(o->error, e.error, sizeof(o->error));
    else if (seen && !e.unread) {
      /*  The weather is that of the last time the page was shown, the hour is now. */
      guest_now_t  n = now;
      const time_t t = time(NULL);
      struct tm    lt;
      localtime_r(&t, &lt);
      n.hour  = lt.tm_hour + lt.tm_min / 60.0f;
      n.month = (uint8_t)(lt.tm_mon + 1);
      n.day   = (uint8_t)lt.tm_mday;
      n.easter = (int16_t)easter_day(lt.tm_year + 1900, n.month, n.day);
      guest_may(e.head.when, n, o->when, sizeof(o->when));
    }
    return true;
  }
  return false;
}

void guest_store_sum(int *unread, int *own, uint32_t *bytes, bool *shipped)
{
  *unread = *own = 0;
  *bytes = 0;
  *shipped = false;
  for (int i = 0; i < count; i++) {
    *unread  += list[i].unread;
    *shipped |= list[i].from == GS_SHIPPED;
    if (list[i].from != GS_OWN) continue;
    ++*own;
    *bytes += list[i].bytes;
  }
}

/*  Written under another name first: whatever happens, there is a whole file. */
static bool write_file(const char *path, const char *text, size_t len)
{
  static const char TMP[] = OWN "/new.tmp";
  LittleFS.mkdir(OWN);
  File f  = LittleFS.open(TMP, "w");
  bool ok = false;
  if (f) { ok = f.write((const uint8_t *)text, len) == len; f.close(); }
  ok = ok && LittleFS.rename(TMP, path);
  if (!ok) LittleFS.remove(TMP);
  return ok;
}

bool guest_add(const char *text, size_t len, char *id, char *why, size_t cap)
{
  *id = '\0';
  *why = '\0';
  if (!list) { strlcpy(why, L("kein Speicher frei", "no memory left"), cap); return false; }
  guest_needs_t needs = {};
  guest_file_t *f = read_text(text, len, &needs, why, cap);
  if (!f) return false;
  const guest_head_t head = guest_head(f);
  strcpy(id, head.id);
  guest_free(f);
  if (of_firmware(id) != G_NONE) { strlcpy(why, L("id: diesen Gast gibt es schon in der Firmware", "id: the firmware has this guest already"), cap); return false; }

  /*  The very file that came with the image: nothing to keep. */
  entry_t *own = find(id, GS_OWN), *shipped = find(id, GS_SHIPPED);
  char     path[48];
  size_t   n = 0;
  if (shipped && !own) {
    path_of(id, GS_SHIPPED, path, sizeof(path));
    char *b = read_file(path, &n);
    const bool same = b && n == len && !memcmp(b, text, len);
    heap_caps_free(b);
    if (same) return true;
  }
  int      unread, files;
  uint32_t bytes;
  bool     any;
  guest_store_sum(&unread, &files, &bytes, &any);
  if (own) bytes -= own->bytes;
  if ((!own && files >= GUESTS_OWN) || bytes + len > GUESTS_OWN_KB * 1024UL || (!own && count >= GUESTS_ALL)) {
    snprintf(why, cap, L("kein Platz mehr: höchstens %d eigene Dateien, zusammen %d kB", "no room left: at most %d own files, %d kB together"), GUESTS_OWN, GUESTS_OWN_KB);
    return false;
  }
  path_of(id, GS_OWN, path, sizeof(path));
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < len + 16384 || !write_file(path, text, len)) {
    strlcpy(why, L("das Dateisystem ist voll oder lässt sich nicht beschreiben", "the filesystem is full or cannot be written"), cap);
    return false;
  }
  lock();
  if (!own) { own = &list[count++]; *own = {}; own->off = shipped && shipped->off; }
  char *was = own->error;
  own->head   = head;
  own->error  = NULL;
  own->bytes  = (uint16_t)len;
  own->from   = GS_OWN;
  own->unread = false;
  set_hidden();
  unlock();
  heap_caps_free(was);
  Log.printf("sky: guest %s kept, %u B; at most %d shapes, %d points, %d steps, %d s\n", id, (unsigned)len, needs.shapes, needs.points, needs.steps, needs.lasts);
  return true;
}

bool guest_do(const char *what, const char *id, char *why, size_t cap)
{
  entry_t *e = list ? find(id) : NULL;
  *why = '\0';
  if (!e) { strlcpy(why, L("diesen Gast gibt es nicht", "there is no such guest"), cap); return false; }
  const bool on = !strcmp(what, "on");
  if (on || !strcmp(what, "off")) {
    lock();
    for (int i = 0; i < count; i++) if (!strcmp(list[i].head.id, id)) list[i].off = !on;
    unlock();
    write_off();
    return true;
  }
  if (!strcmp(what, "show")) {
    if (e->error) { strlcpy(why, e->error, cap); return false; }
    guest_ask(id, true);
    return true;
  }
  if (!strcmp(what, "del")) {
    char path[48];
    if (e->from != GS_OWN) { strlcpy(why, L("nur eigene Dateien lassen sich löschen", "only own files can be deleted"), cap); return false; }
    path_of(id, GS_OWN, path, sizeof(path));
    if (!LittleFS.remove(path) && LittleFS.exists(path)) { strlcpy(why, L("die Datei lässt sich nicht löschen", "the file cannot be deleted"), cap); return false; }
    Log.printf("sky: guest %s deleted\n", id);
    lock();
    drop(e);
    set_hidden();
    unlock();
    write_off();
    return true;
  }
  strlcpy(why, "on, off, del or show", cap);
  return false;
}

/*----- around a new filesystem image ------------------------------------------------------------------------*/

static struct { char id[GUEST_ID]; char *text; size_t len; } *held = NULL;
static int holds = 0;

static void let_go(void)
{
  for (int i = 0; i < holds; i++) heap_caps_free(held[i].text);
  heap_caps_free(held);
  held  = NULL;
  holds = 0;
}

void guest_store_hold(void)
{
  int own = 0;
  let_go();
  for (int i = 0; list && i < count; i++) own += list[i].from == GS_OWN;
  if (!own || !(held = (decltype(held))psram(own * sizeof(*held)))) return;
  for (int i = 0; i < count; i++) if (list[i].from == GS_OWN) {
    char path[48];
    path_of(list[i].head.id, GS_OWN, path, sizeof(path));
    held[holds].text = read_file(path, &held[holds].len);
    if (held[holds].text) strcpy(held[holds++].id, list[i].head.id);
  }
  Log.printf("sky: %d of %d own guests held for the new filesystem\n", holds, own);
}

/*  One that the new image has as well, word for word, is not the user's own any more. */
void guest_store_put_back(void)
{
  int wrote = 0, same = 0;
  for (int i = 0; i < holds; i++) {
    char   path[48];
    size_t n = 0;
    path_of(held[i].id, GS_SHIPPED, path, sizeof(path));
    char      *b = LittleFS.exists(path) ? read_file(path, &n) : NULL;
    const bool there = b && n == held[i].len && !memcmp(b, held[i].text, n);
    heap_caps_free(b);
    path_of(held[i].id, GS_OWN, path, sizeof(path));
    if (there) same++;
    else wrote += write_file(path, held[i].text, held[i].len);
  }
  if (holds) Log.printf("sky: own guests written back: %d of %d, %d come with the image now\n", wrote, holds - same, same);
  let_go();
  if (list) make_list();
}
#endif /* PANEL_SKY */

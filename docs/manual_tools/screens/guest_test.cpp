/*  The guests of the sky that are files (guest_file.cpp) and where they are kept (guest_store.cpp),
 *  the firmware's own code on the PC. Built and run by tools/guest_sim/check.py:
 *
 *      guest_test size                        the sky in pixels of the page of 800 x 480
 *      guest_test read <file> ...             one line each: what it needs, or what is wrong with it
 *      guest_test shapes <file> <seed> <n>    n pictures of one visit, as JSON
 *      guest_test store                       one command a line on stdin, one line of JSON back;
 *                                             the folders are HOST_GUESTS and HOST_PLUGINS
 */
#define main wx_main
#include "wx_shot.cpp"
#undef main
#include "sky_shapes.h"

static uint32_t chance;
static float lcg(void) { chance = (uint32_t)((uint64_t)chance * 16807 % 2147483647); return chance / 2147483647.0f; }
static float test_open(float x, float y, bool far) { return (0.5f + 0.5f * sinf(x * 0.02f + y * 0.05f)) * (far ? 0.8f : 1); }
static float test_glare(float, float) { return 0.3f; }

static std::string slurp(const char *path)
{
  std::string s;
  char        b[4096];
  size_t      n;
  FILE       *f = fopen(path, "rb");
  while (f && (n = fread(b, 1, sizeof(b), f)) > 0) s.append(b, n);
  if (f) fclose(f);
  return s;
}
static std::string quoted(const char *s)
{
  std::string o = "\"";
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') o += '\\';
    o += (uint8_t)*s < 32 ? ' ' : *s;
  }
  return o + "\"";
}

static void read_files(int n, char **path)
{
  for (int i = 0; i < n; i++) {
    const std::string s = slurp(path[i]);
    char              why[200] = "";
    guest_needs_t     w = {};
    guest_file_t     *f = guest_read(s.data(), s.size(), why, sizeof(why));
    if (f && guest_trial(f, why, sizeof(why), &w)) printf("ok %d shapes, %d points, %d steps, %d s\n", w.shapes, w.points, w.steps, w.lasts);
    else printf("NO %s\n", why);
    guest_free(f);
  }
}

static void shapes(const char *path, int seed, int n)
{
  const std::string s = slurp(path);
  char              why[200] = "";
  guest_file_t     *f = guest_read(s.data(), s.size(), why, sizeof(why));
  if (!f) { printf("NO %s\n", why); return; }
  static shape_t shape[1300];
  static pt_t    point[3000];
  shapes_t       l = { shape, point, 1300, 3000, 0, 0, false };
  light = { { 0.70f, 0.75f, 0.84f }, { 0.42f, 0.40f, 0.35f }, unit({ 0.10f, 0.85f, 0.35f }) };
  chance = 1 + seed * 7919;
  for (int i = 0; i < 9; i++) lcg();
  guest_run_t *r = guest_start(f, { (float)(seed % 6), seed & 1 ? 0.9f : -0.9f, 33, (float)(seed >> 1 & 1), 7, (bool)(seed % 3), 300, 70, lcg, test_open, test_glare });
  int          T = 0;
  while (T < 300 && !guest_ends(r, T)) T++;
  printf("{\"T\":%d,\"P\":[", T);
  for (int i = 0; i < n; i++) {
    l.shapes = l.points = 0;
    guest_picture(r, T * (i + 0.5f) / n, &l);
    printf("%s[", i ? "," : "");
    for (int j = 0; j < l.shapes; j++) {
      const shape_t &o = l.shape[j];
      printf("%s[%d,%d,%d,[%d,%d,%d],[%d,%d,%d],[", j ? "," : "", o.kind, o.a, o.a2, o.c[0], o.c[1], o.c[2], o.c2[0], o.c2[1], o.c2[2]);
      for (int p = 0; p < o.n; p++) printf("%s%d,%d", p ? "," : "", l.point[o.at + p].x, l.point[o.at + p].y);
      printf("]]");
    }
    printf("]");
  }
  printf("]}\n");
}

static void answer(bool ok, const char *id, const char *why) { printf("{\"ok\":%s,\"id\":%s,\"error\":%s}\n", ok ? "true" : "false", quoted(id).c_str(), quoted(why).c_str()); }
static void list_all(void)
{
  static const char *const FROM[] = { "firmware", "image", "own" };
  int          unread, own;
  uint32_t     bytes;
  bool         shipped;
  guest_info_t g;
  guest_store_sum(&unread, &own, &bytes, &shipped);
  printf("{\"unread\":%d,\"own\":%d,\"own_max\":%d,\"kb\":%d,\"kb_max\":%d,\"shipped\":%s,\"bytes_max\":%d,\"list\":[", unread, own, GUESTS_OWN, (int)((bytes + 1023) / 1024),
         GUESTS_OWN_KB, shipped ? "true" : "false", GUEST_BYTES);
  for (int i = 0; guest_info(i, &g); i++)
    printf("%s{\"id\":%s,\"name\":%s,\"from\":\"%s\",\"on\":%s,\"hides\":%s,\"bytes\":%d,\"error\":%s,\"when\":%s}", i ? "," : "", quoted(g.id).c_str(), quoted(g.name).c_str(), FROM[g.from],
           g.on ? "true" : "false", g.hides ? "true" : "false", g.bytes, quoted(g.error).c_str(), quoted(g.when).c_str());
  printf("]}\n");
}
static void store(void)
{
  char l[600];
  mock_ms = 1000;
  guest_store_begin();
  while (fgets(l, sizeof(l), stdin)) {
    char why[200] = "", id[GUEST_ID] = "", *a;
    l[strcspn(l, "\r\n")] = '\0';
    a = strchr(l, ' ');
    if (a) *a++ = '\0';
    else a = l + strlen(l);
    const std::string cmd = l;
    if (cmd == "list") list_all();
    else if (cmd == "add")     { const std::string s = slurp(a); const bool ok = guest_add(s.c_str(), s.size(), id, why, sizeof(why)); answer(ok, id, why); }
    else if (cmd == "path")    { const bool ok = guest_path(a, why, sizeof(why)); answer(ok, why, ""); }
    else if (cmd == "hold")    { guest_store_hold(); answer(true, "", ""); }
    else if (cmd == "putback") { guest_store_put_back(); answer(true, "", ""); }
    else if (cmd == "poll")    { for (int i = atoi(a); i > 0; i--) { mock_ms += 33; guest_store_poll(); } answer(true, "", ""); }
    else if (cmd == "wait")    { mock_ms += atoi(a) * 1000; answer(true, "", ""); }
    else if (cmd == "lang")    { cfg.lang = *a == 'e' ? LANG_EN : LANG_DE; answer(true, "", ""); }
    else if (cmd == "easter")  { int y, m, d; sscanf(a, "%d %d %d", &y, &m, &d); snprintf(why, sizeof(why), "%d", easter_day(y, m, d)); answer(true, "", why); }
    else if (cmd == "sky") {   /* temperature, hour, wind, GW_*, light, year, month, day, mm/h; 5 if not said */
      guest_now_t n = {};
      int         wind, sky, lit, year, month, day;
      n.rain = 5;
      sscanf(a, "%f %f %d %d %d %d %d %d %f", &n.temp, &n.hour, &wind, &sky, &lit, &year, &month, &day, &n.rain);
      n.wind = (uint8_t)wind; n.sky = (uint8_t)sky; n.light = (int8_t)lit; n.month = (uint8_t)month; n.day = (uint8_t)day;
      n.easter = (int16_t)easter_day(year, month, day);
      guest_store_sky(n);
      answer(true, "", "");
    }
    else if (cmd == "clock")   { mock_now = (uint32_t)strtoul(a, &a, 10); mock_zone = atoi(a); answer(true, "", ""); }   /* unix time, zone in s */
    else if (cmd == "hours") {  /* from, to, light of the guest, the hour now              */
      guest_when_t w = { { -INFINITY, INFINITY }, { -INFINITY, INFINITY }, { -INFINITY, INFINITY }, GW_CLEAR, 0, { 0, 24 }, { 0, 0 }, { 1, 0 }, 0, {} };
      guest_now_t  n = {};
      int          lit;
      sscanf(a, "%f %f %d %f", &w.hours[0], &w.hours[1], &lit, &n.hour);
      w.light = n.light = (int8_t)lit;
      n.sky   = GW_CLEAR;
      const bool ok = guest_may(w, n, why, sizeof(why));
      answer(ok, "", why);
    }
    else if (cmd == "off_all")  { guest_info_t g; for (int i = 0; guest_info(i, &g); i++) if (strcmp(g.id, a)) guest_do("off", g.id, why, sizeof(why)); answer(true, "", ""); }
    else if (cmd == "draw")    { const float w = guest_files(a); if (w > 0) guest_files(a, w * 0.5f, id); answer(w > 0, id, ""); }
    else if (cmd == "ask")     { guest_ask(a); answer(true, "", ""); }
    else if (cmd == "get") {
      guest_t       g = G_NONE;
      guest_file_t *f = NULL;
      bool          show = false;
      const bool    ok = guest_get(&g, &f, &show);
      answer(ok, f ? guest_head(f).id : guest_id(g), show ? "show" : "");
      guest_free(f);
    }
    else { const bool ok = guest_do(l, a, why, sizeof(why)); answer(ok, a, why); }
    fflush(stdout);
  }
}

int main(int argc, char **argv)
{
  const std::string what = argc > 1 ? argv[1] : "";
  cfg.lang = LANG_DE;
  if (what == "size") printf("%.6f %.6f\n", PW, PH);
  else if (what == "read") read_files(argc - 2, argv + 2);
  else if (what == "shapes" && argc == 5) shapes(argv[2], atoi(argv[3]), atoi(argv[4]));
  else if (what == "store") store();
  else fprintf(stderr, "see the top of guest_test.cpp\n");
  fflush(stdout);
  _Exit(0);                                /* the objects of the page have no order to end in */
}

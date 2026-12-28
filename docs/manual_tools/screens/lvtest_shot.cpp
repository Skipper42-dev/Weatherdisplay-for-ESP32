/*  Renders a test sheet of src/lv_test.cpp on the PC, to hold against the
 *  device's GET /api/screen.bmp of the same sheet. Built by lv_host.py.
 *
 *      lvtest_shot sheet <1..6> <out.ppm>
 */
#include <Arduino.h>
#include <string.h>
#include "lv_port.h"
#include "test_build.h"
#include "settings.h"

uint32_t mock_now, mock_ms = 1;
settings_t cfg = {};

int       lvh_write_ppm(int b, const char *path);

/*  As in gfx.cpp, which needs the firmware's settings and LittleFS. */
int qr_modules(const char *text)
{
  static const uint16_t cap[10] = { 17, 32, 53, 78, 106, 134, 154, 192, 230, 271 };
  const size_t n = strlen(text);
  for (int v = 1; v <= 10; v++) {
    if (n <= cap[v - 1]) return 17 + 4 * v;
  }
  return 0;
}

int main(int argc, char **argv)
{
  if (argc != 4) {
    fprintf(stderr, "lvtest_shot sheet <n> <out.ppm>\n");
    return 2;
  }
  lvp_begin();
  const int n = atoi(argv[2]);
  if (strcmp(argv[1], "sheet") != 0 || !lvt_sheet(n, 0)) return 1;
  return lvh_write_ppm(0, argv[3]);
}

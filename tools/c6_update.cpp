/*======================================================================================
 *  c6_update — new firmware for the CrowPanel P4's radio, the ESP32-C6
 *
 *  A firmware of its own ([env:dsi1024p4_v1_c6]), not part of the display's: it starts the
 *  SDIO link to the C6 but never Wi-Fi, because the update of a busy C6 is what others saw
 *  fail. The image is the one that comes with the Arduino core, so that host and radio have
 *  the same version; it lies in the P4's second application slot, written there over USB.
 *
 *      esptool --chip esp32p4 write-flash 0xe000 boot_app0.bin
 *              0x10000 .pio/build/dsi1024p4_v1_c6/firmware.bin
 *              0x310000 <framework-arduinoespressif32-libs>/hosted/esp32c6-v<version>.bin
 *
 *  Then, on the serial port at 115200: it reports both versions and checks the image; 'u'
 *  starts the update. The C6 keeps its old image until the new one is complete and has been
 *  found valid (two slots). Afterwards flash the display's firmware again. NVS is not touched.
 *====================================================================================*/
#include <Arduino.h>
#include <SHA2Builder.h>
#include "esp32-hal-hosted.h"
#include "esp_partition.h"

static const int8_t CLK = 18, CMD = 19, D0 = 17, D1 = 16, D2 = 15, D3 = 14, RST = 32;   /* V1.1 - V2.0 */

#define CHIP_ID_C6   13
#define CHUNK        1400

static const esp_partition_t *slot = NULL;
static uint32_t image_len = 0;                 /* 0: nothing that may be written */
static uint8_t  buf[CHUNK];

static bool rd(uint32_t at, void *to, size_t n) { return esp_partition_read(slot, at, to, n) == ESP_OK; }

/*  The image's length from its own headers, and its checksum over all of that. */
static uint32_t check_image(void)
{
  uint8_t  h[24], want[32], got[32];
  char     version[32], project[32];
  uint32_t at = sizeof(h);

  if (!rd(0, h, sizeof(h)) || h[0] != 0xE9) { Serial.println("image: none in the slot"); return 0; }
  const uint16_t chip = h[12] | (h[13] << 8);
  if (chip != CHIP_ID_C6 || h[23] != 1) { Serial.printf("image: chip id %u, not an ESP32-C6's\n", chip); return 0; }
  for (int i = 0; i < h[1]; i++) {
    uint32_t seg[2];                           /* load address, length */
    if (!rd(at, seg, sizeof(seg)) || seg[1] > slot->size) { Serial.println("image: broken header"); return 0; }
    at += sizeof(seg) + seg[1];
  }
  at = (at + 16) & ~15UL;                      /* the checksum byte ends a block of 16 */
  if (at + 32 > slot->size) { Serial.println("image: too long"); return 0; }

  SHA256Builder sha;
  sha.begin();
  for (uint32_t p = 0; p < at; p += CHUNK) {
    const size_t n = min((uint32_t)CHUNK, at - p);
    if (!rd(p, buf, n)) { Serial.println("image: cannot be read"); return 0; }
    sha.add(buf, n);
  }
  sha.calculate();
  sha.getBytes(got);
  if (!rd(at, want, sizeof(want)) || memcmp(want, got, sizeof(got))) { Serial.println("image: CHECKSUM WRONG"); return 0; }

  rd(48, version, sizeof(version));  version[31] = 0;      /* esp_app_desc_t at 32 */
  rd(80, project, sizeof(project));  project[31] = 0;
  Serial.printf("image: %s %s for the ESP32-C6, %lu B, checksum right\n", project, version, (unsigned long)(at + 32));
  return strcmp(project, "network_adapter") ? 0 : at + 32;
}

static bool update(void)
{
  const uint32_t t0 = millis();
  int            shown = -1;

  if (!hostedBeginUpdate()) return false;
  Serial.printf("begun after %lu ms\n", (unsigned long)(millis() - t0));
  for (uint32_t p = 0; p < image_len; p += CHUNK) {
    const size_t n = min((uint32_t)CHUNK, image_len - p);
    if (!rd(p, buf, n) || !hostedWriteUpdate(buf, n)) {
      Serial.printf("FAILED at %lu of %lu B\n", (unsigned long)p, (unsigned long)image_len);
      return false;
    }
    const int tenth = (int)((uint64_t)(p + n) * 10 / image_len);
    if (tenth != shown) Serial.printf("%d %%, %lu ms\n", (shown = tenth) * 10, (unsigned long)(millis() - t0));
  }
  /*  The C6 checks the whole image here; only then may it start from it. */
  if (!hostedEndUpdate()) { Serial.println("FAILED: the C6 refuses the image, it keeps the old one"); return false; }
  Serial.println("complete and valid, switching over");
  return hostedActivateUpdate();
}

void setup()
{
  uint32_t h[3] = { 0, 0, 0 }, s[3] = { 0, 0, 0 };

  Serial.begin(115200);
  delay(300);
  Serial.println("\nC6 update: the radio's firmware, Wi-Fi stays off");
  if (!hostedSetPins(CLK, CMD, D0, D1, D2, D3, RST) || !hostedInitWiFi()) {
    Serial.println("the C6 DOES NOT ANSWER");
    return;
  }
  hostedGetHostVersion(&h[0], &h[1], &h[2]);
  hostedGetSlaveVersion(&s[0], &s[1], &s[2]);
  Serial.printf("the C6 has %lu.%lu.%lu, this side %lu.%lu.%lu\n", (unsigned long)s[0], (unsigned long)s[1],
                (unsigned long)s[2], (unsigned long)h[0], (unsigned long)h[1], (unsigned long)h[2]);

  slot = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, NULL);
  if (slot) image_len = check_image();
  Serial.println(image_len ? "ready: 'u' starts the update" : "nothing to do");
}

void loop()
{
  delay(20);
  if (!image_len || Serial.read() != 'u') return;
  const bool ok = update();
  image_len = 0;                               /* once per start */
  Serial.println(ok ? "done, restarting in 5 s" : "NOT updated");
  if (!ok) return;
  delay(5000);                                 /* the C6 starts its new image */
  ESP.restart();
}

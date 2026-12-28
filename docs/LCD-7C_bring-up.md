# Waveshare ESP32-S3-Touch-LCD-7C(-BOX): bring-up notes

What it took to get the weather display running on the 7C board (28–29 Nov 2026),
and the measurements the code relies on. Build environment: `rgb800c` (PSRAM and
flash at 120 MHz); `rgb800c_80` is the 80 MHz fallback. The code is the
`BOARD_LCD_7C` modifier of `PANEL_RGB800`.

## 1. The board

| | |
|---|---|
| Module | ESP32-S3-WROOM-2-N32R16V, chip rev. v0.2 |
| Flash | 32 MB octal, 1.8 V, Macronix (JEDEC c2 8039); only the lower 16 MB are used |
| PSRAM | 16 MB octal, 1.8 V (AP), in the chip |
| Console | native USB (USB Serial/JTAG) only |
| Panel | 7" IPS, 800 × 480, 16-bit RGB; MODE pin tied high on the board → DE mode |
| Touch | GT911 at 0x5D, INT on GPIO 4, reset via the expander |
| I2C | SDA GPIO 47, SCL GPIO 48, 400 kHz (on the 5" boards: 8/9) |
| RGB data | as on the 5" boards, except G5 = GPIO 9 and G6 = GPIO 8 |
| Expander | Waveshare "IO EXTENSION" MCU at 0x24 (not a CH422G) |
| Not used yet | ES8389 codec, ES7210 microphone ADC, speaker amplifier, PCF85063A RTC, BQ27220 battery gauge, microSD |

### IO EXTENSION expander (`include/io_ext.h`)

Registers: `0x02` pin mode (16 bit, 1 = output), `0x03` outputs (16 bit, low byte
first), `0x04` inputs, `0x05` PWM (8 bit), `0x06` ADC.

| Pin | Signal | What it does |
|---|---|---|
| EXIO0 | LCD_RST | panel reset (via 10 kΩ to the panel's RESET pin) |
| EXIO1 | CTP_RST | GT911 reset; INT is held low at the rising edge → address 0x5D |
| EXIO2 | DISP | enable of the backlight driver (10 kΩ pull-down) |
| EXIO3 | PA_CTRL | speaker amplifier enable; held off |
| EXIO4 | SD_CS | microSD chip select; held high |
| EXIO5 | LCD_VDD_EN | SHDN of the AP3012 boost converter that makes the panel's AVDD (9.85 V), VGH and VGL; 10 kΩ pull-down, so the panel is unpowered by default |
| PWM | EXIO_PWM | backlight dimming via Q8; 255 = full |

The expander keeps its outputs across an ESP32 reset; only a power cycle resets it.

## 2. Problems and causes

### 2.1 Silent hang before `setup()` (custom build)

pioarduino's `custom_sdkconfig` builds start from the chip-wide Arduino sdkconfig
template, where `CONFIG_SPIRAM_BOOT_HW_INIT` is off: PSRAM is then initialised
later by Arduino's `psramInit()`. With quad flash that is harmless. With octal
flash, flash and PSRAM share the MSPI core clock and its timing calibration, which
ESP-IDF does at start-up for both together – without PSRAM boot init the firmware
never reaches `setup()`. Fix: the four `CONFIG_SPIRAM_BOOT_*` / `SPIRAM_IGNORE_NOTFOUND`
/ `SPIRAM_PRE_CONFIGURE_MEMORY_PROTECTION` lines in `[env:rgb800c_80]`.

### 2.2 Panel shows its colour-cycling self test (or stays white)

The app ran, the pixel clock ran (VSYNC interrupts at the expected rate), the
expander pins were right – and the panel showed full-screen colours changing every
few seconds, its built-in self test (BIST). Waveshare's factory firmware worked.

The cause is the **line period** (line length in pixel clocks ÷ pixel clock). This
panel needs a new line at least every **~66 µs** (line rate above ~15.2 kHz);
longer, and it shows a picture for a moment, decides there is no valid signal and
falls back to the self test (or stays white if it was just reset). Measured at
power-on, after 2.6 s powered without clock as the app starts it, with a bare
esp_lcd test using the app's exact bus configuration:

| Pixel clock | Line (clocks) | Line period | Result |
|---|---|---|---|
| 16.0 MHz | 820 | 51.3 µs | ok |
| 16.0 MHz | 860 | 53.8 µs | ok |
| 14.5 MHz | 820 | 56.4 µs | ok |
| 16.0 MHz | 952 | 59.5 µs | ok |
| 13.3 MHz | 820 | 61.5 µs | ok |
| **16.0 MHz** | **1000** | **62.5 µs** | **used** |
| 13.3 MHz | 872 | 65.4 µs | ok |
| 14.5 MHz | 952 | 65.5 µs | ok |
| 13.3 MHz | 892 | 66.9 µs | self test |
| 16.0 MHz | 1070 | 66.9 µs | self test (the 5" boards' timing) |
| 12.0 MHz | 820 | 68.3 µs | self test (Waveshare's Arduino LVGL example) |

What made **no** difference (all tested): sync polarity (idle high or low), the
order of panel supply / reset / pixel clock, a reset pulse before the clock, gaps
of up to 300 ms between reset and clock, the speaker amplifier pin, one or two
framebuffers, the byte order of the data pins, WiFi, the SCD4x, touch polling and
PSRAM load. Several early fixes in that direction were therefore not the cause; the
power-up order the firmware uses now (panel supply and reset released after the
clock runs, `panel_power_on()`) is simply the conservative one.

### 2.3 The refill-rate conflict

The display refill copies 1600 bytes (800 px × 2 B) from PSRAM per line, whatever
the clock. So the panel's line-period limit sets a *minimum* refill rate:
1600 B / 65.5 µs = 24.4 MB/s – right at the 5" boards' proven limit of 24.5 MB/s.
The 7C runs at 62.5 µs, 5 % inside the panel's limit, and therefore needs
**25.6 MB/s** (`RGB_REFILL_MAX_KBPS` 26000 for this board). Vertical blanking does
not help: the bounce buffers (2 × 10 lines) only cover a few lines, so the rate
during a line is what counts.

Twenty bounce lines instead of ten were tried for more latency slack; the extra
32 kB of internal RAM made the first HTTPS fetch hang, so it is ten. What gives the
headroom instead is PSRAM at 120 MHz.

## 3. PSRAM and flash at 120 MHz

The module is "F8R8" (octal flash + octal PSRAM), for which ESP-IDF 6.1 allows
120 MHz DDR PSRAM together with 120 MHz flash (one shared MSPI clock). Set in
`[env:rgb800c]`: `CONFIG_SPIRAM_SPEED_120M`, flash 120 MHz **SDR**
(`ESPTOOLPY_FLASH_SAMPLE_MODE_STR`), `CONFIG_SPIRAM_MEMTEST`.

- **No `board_build.f_boot`**: pioarduino would look for a `bootloader_opi_120m`
  that does not exist. The prebuilt OPI 80 MHz bootloader is fine, because the
  application re-initialises the flash chip and the MSPI timing itself
  (`esp_opiflash_init()` in ESP-IDF's `cpu_start.c`).
- **No temperature re-tuning**: `CONFIG_SPIRAM_TIMING_TUNING_POINT_VIA_TEMPERATURE_SENSOR`
  only starts for GigaDevice (0xC8) or Micron (0x20) flash; with this Macronix
  flash the start-up aborts with "The flash model has not been verified support
  this feature". Instead `include/psram_watch.h` writes and verifies 256 kB of
  PSRAM every 30 s and logs errors with the chip temperature.
- **Restart works**: a software reset from the 120 MHz state boots cleanly (unlike
  the N16R8 boards, whose quad flash needs a dummy-cycle setting that survives a
  reset; see `platformio.ini`).

Measured against 80 MHz:

| | 80 MHz | 120 MHz |
|---|---|---|
| Full-screen push | 31 / 33 / 41 ms, 23 MB/s | 26 / 26 / 26 ms, 28 MB/s |
| Radar PNG decode | 66–67 ms | 50–52 ms |
| PSRAM check | – | 0 errors, chip 19.6 → 50.6 °C (+26 °C from a cold boot, and −4 °C from a warm one) |

## 4. Internal RAM

With the 7C's timing and WiFi, HTTPS and the status page all active, internal RAM
became the limit. A radar download whose TLS handshake overlapped a status-page
transfer failed with `tls -141` = `PSA_ERROR_INSUFFICIENT_MEMORY` (ESP-IDF 6 uses
TF-PSA-Crypto) at 9.7 kB free. Changes (all boards):

| Change | Saves |
|---|---|
| `/api/radar.bmp` row buffer (12 kB, held for the whole transfer) in PSRAM | 12 kB during web transfers |
| `radar_frame[]` metadata (palettes) in PSRAM | 13.2 kB on the 7C (25 frames), 4.2 kB with 8 |
| `NET_STACK` 16 → 12 kB (deepest use ~5 kB) | 4 kB |
| TLS allocations ≥ 1 kB (was 4 kB) to PSRAM | the crypto's 1–4 kB blocks |

Result on the 7C with the status page loading the radar image every 30 s:

| | before | after |
|---|---|---|
| Free internal RAM | 25–29 kB | 46 kB |
| Largest free block | 7.7–14.3 kB | 31.7 kB |
| Lowest point since boot (`low`) | 8.2 kB | 27.4 kB |

The low-water mark (`heap_caps_get_minimum_free_size`) is logged as `low` in the
forecast and radar lines, shown as "min" next to "Heap frei" on the status page,
and exported as `esp_heap_min_free_bytes` in `/metrics`.

## 5. Open points

- The upper 16 MB of the flash are unused (would need 32-bit flash addressing in
  the bootloader).
- Audio, RTC, battery gauge and microSD are not used by the firmware.
- `[E][ssl_client.cpp:…] … Certificate verification was skipped` in the serial
  output is log noise of the Arduino core with `setInsecure()`; the connection
  proceeds normally.
- 120 MHz PSRAM is still marked experimental by Espressif; keep an eye on the
  `psram120:` lines.

## 6. The test firmware

The measurements in 2.2 were made with a separate PlatformIO project,
`lcd7c_test` (not part of this project): Waveshare's bring-up sequence on bare
esp_lcd, with keys to replay the app's start-up sequences, switch timings, start
WiFi/SCD4x/touch/PSRAM load and store a timing for the next power-on.

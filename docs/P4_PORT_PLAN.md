# Port to the Elecrow CrowPanel Advanced 7" (ESP32-P4, 1024 x 600): plan

Written 21 Dec 2026, at the user's request; this is phase 7 of [LVGL_PORT_PLAN.md](LVGL_PORT_PLAN.md).
**Phases 0 to 4 are done (section 5): on a board V1.3 display, backlight, touch and Wi-Fi work,
every page has been gone through on the glass (without an indoor sensor), slides are free of tearing,
the radio chip has the firmware that belongs to our platform (23 Dec 2026).** **Known** below means: read in Elecrow's example
code or hardware guide, or in the sources of the installed platform. Everything else is marked as an
assumption or an estimate.

**In short:** the firmware moves to this board without a second code base. LVGL, the painter, all
pages, the data sources, the web server and the 1024 x 600 layout stay as they are. New are a panel
driver (MIPI DSI), the way to the radio (an ESP32-C6 beside the P4) and a build environment. The
largest risk is not the display but the radio chip's factory firmware.

## 1. The board

| | Value | From |
|---|---|---|
| Chip | ESP32-P4NRW32, two RISC-V cores, 32 MB PSRAM in the package (200 MHz, 16 lines) | hardware guide, example `sdkconfig` |
| Flash | W25Q128, **16 MB** quad | hardware guide |
| Panel | 7" IPS, 1024 x 600, **EK79007**, MIPI DSI, 2 lanes at 900 Mbit/s | example Lesson07, V1.2 and V2.0 alike |
| Timing | Elecrow's: 51 MHz; horizontal 160 / 70 / 160, vertical 23 / 10 / 12 (back porch, pulse, front porch): 55.9 Hz by the figures, 52.6 Hz in fact. **Since 25 Dec 2026** the datasheet's: 60 MHz, 90 / 70 / 160, 13 / 10 / 12: 70.2 Hz measured (CONTEXT.md, points 50 and 59) | the same; EK79007AD2 rev. 1.7, 10.5 |
| Supply of the DSI PHY | on-chip LDO 3 = 2.5 V, LDO 4 = 3.3 V, before the panel | the same |
| Backlight | IO31, **PWM** (30 kHz); IO29 exists in the schematic but its transistor is not fitted | hardware guide |
| Touch | GT911, SDA IO45, SCL IO46, RESET IO40, INT IO42 | hardware guide |
| Sensor connector | I2C_OUT: the same bus as the touch (IO45 / 46), 3.3 V | hardware guide |
| Radio | ESP32-C6-MINI-1 over SDIO (section 3) | example Lesson17 |
| Flashing | UART0 through a CH340K; the second USB port is needed for power (the screen draws 8-10 W by Elecrow's figures) | wiki |

Not used by this firmware: audio, camera connector, SD card, LoRa / nRF24 slot, battery gauge (an
STC8 whose firmware Elecrow does not publish).

**The board version matters, because the chip differs.** A firmware for one chip revision does not
start on the other:

| Board | P4 revision | CPU | Prebuilt libraries (`framework-arduinoespressif32-libs`) | PlatformIO board |
|---|---|---|---|---|
| V1.0 - V1.3 | 1.x | 360 MHz | `esp32p4_es` (revision 0.1 - 1.99) | `esp32-p4` |
| V2.0 | 3.2 | 400 MHz | `esp32p4` (revision 3.01 - 3.99) | `esp32-p4_r3` |

## 2. What stays, what changes

Counted in the source of `cf40bf3`:

| Part | On the P4 |
|---|---|
| Pages, popups, painter, toolkit, layout | unchanged. `PANEL_RGB1024` already has the geometry (fonts 26 / 44 px, `pix1024` images, layout). On the S3's `rgb1024` board since 23 Dec 2026 |
| Data sources, JSON, TLS, settings, MQTT, web server, climate log | unchanged; plain Arduino / ESP-IDF calls |
| `src/panel.cpp`, `include/panel.h` | one more driver beside `panel_rgb.h` and `panel_ili9488.h`; the interface stays |
| `include/gt911.h` | unchanged, other pins (it uses `Wire`) |
| Byte order | the page buffers would be RGB565 as the CPU has it, not swapped (section 4) |
| Wi-Fi | Arduino's `WiFi` works over the C6; one direct `esp_wifi_*` call in the firmware (`info_ui.cpp`) |
| Secret store | the P4 has the HMAC unit and the eFuse key purpose the store needs. A new board burns a new key: **irreversible, only on the user's word** |
| PSRAM at 120 MHz, code in PSRAM, bounce buffers, refill budget | gone. They answer the S3's problem that flash and PSRAM share one bus; the P4 has separate ones, and the DSI is fed by DMA |
| `include/dsps_fft2r_platform.h` (PNGdec's S3 assembler) | must say 0 on the P4 |
| Core assignment (`UI_CORE`, `NET_CORE`) | all on core 1 for the S3's refill interrupt; on the P4 UI and network can have a core each. Left on core 1 for now: the two tasks have never run at the same time, so that would be a step of its own with a measurement. Phase 4 reached its goals without it |

Memory is no constraint (estimate, from the sizes in the code):

| PSRAM | Size |
|---|---|
| Two page buffers, two DSI framebuffers, the unpacked aircraft map | 5 x 1.17 MB |
| 25 radar frames (the full two hours; 13 since phase 2: 7.6 MB) | 14.6 MB |
| Everything else (LVGL, log, fetches, maps) | about 2 MB |
| **Sum** | **about 22 of 32 MB** (measured with 13 frames: 14 used, 18 free) |

## 3. The radio: the part to settle first

The P4 has no Wi-Fi. An ESP32-C6 on the board does it, running Espressif's ESP-Hosted firmware; the
P4 talks to it over SDIO.

**The factory firmware is a known problem.** On V1.0 boards it is ESP-Hosted 2.3.0; owners report
that Wi-Fi drops after about four minutes and does not come back, and that the usual update over
SDIO fails with this version while Wi-Fi is running. Both are solved by others:

- Update over SDIO **without starting Wi-Fi** first: done on a V1.0 board in about 15 s, without
  soldering (community tool, Feb 2026).
- Elecrow itself has published C6 firmware 2.12.3 with a guide for the same way (Apr 2026).

This corrects the note in the LVGL plan that the C6 cannot be updated from the P4.

**What fits our platform:** the installed Arduino core 4.0.0 contains ESP-Hosted 2.13.1 for the P4,
the matching C6 image (`framework-arduinoespressif32-libs/hosted/esp32c6-v2.13.1.bin`, 1.3 MB) and
functions to read the C6's version and to update it (`hostedGetSlaveVersion()`,
`hostedBeginUpdate()` ...). So host and radio can have the same version, which is what Espressif
recommends. Done on the V1.3 board: `tools/c6_update.cpp`, see phase 2.

**The SDIO pins depend on the board version**, and none is the default of the Arduino core (D0 - D3
= 14, 15, 16, 17, reset 54). They have to be set with `WiFi.setPins()` before the first Wi-Fi call:

| Board | CLK / CMD | D0 / D1 / D2 / D3 | Bus | C6 reset |
|---|---|---|---|---|
| V1.0 | 18 / 19 | 14 / 15 / - / - | 1 bit | 32 |
| V1.1 - V1.3 | 18 / 19 | 17 / 16 / 15 / 14 | 4 bit | 32: the factory firmware of a V1.3 resets it there (the example's 54 is wrong) |
| V2.0 | 18 / 19 | 17 / 16 / 15 / 14 | 4 bit | 32 |

Setup portal (access point and scan at once, `wifi_portal.cpp`) and scan with a live connection work
over ESP-Hosted (phase 2).

## 4. Decisions, with a recommendation each

| | Question | Recommendation | Why |
|---|---|---|---|
| A | One source or a fork | **one source**, new environments `dsi1024p4` (V2.0) and `dsi1024p4_v1` (V1.x) with `-DPANEL_DSI1024` | six boards from one tree already; fixes reach all |
| B | Libraries | **the prebuilt ones**, no `custom_sdkconfig` | no ESP-IDF build of six minutes for this board. The folder is shared with the S3 boards all the same: the first P4 build after an S3 build unpacks the prebuilt libraries again, and the next S3 build compiles ESP-IDF again (2.5 - 7 min). Only if a setting is missing, our own build |
| C | Panel driver | our own `panel_dsi.h` on `esp_lcd` (DSI bus, DBI for the commands, DPI panel) with Espressif's EK79007 start sequence (Apache-2.0) | as for the ILI9488; Elecrow's repository has no licence, so nothing is copied from it but facts |
| D | Byte order | **plain RGB565** in the page buffers | the painter supports it already; the swapped order only served the S3's pin mapping and the i80 bus; LVGL's accelerator (PPA) takes no swapped colours |
| E | Way to the glass | first as today: page buffers, copy into one framebuffer. Then two framebuffers switched at the frame change | the first step shows that everything works; the second makes slides free of tearing. Both done |
| F | Accelerator (PPA) | **not at first**; measure later | experimental in LVGL; gains only for large fills; users report trouble with many small areas, which is what our pages draw. Measured in phase 4: not through LVGL, but called by the painter for large fills only |
| G | C6 firmware | update to 2.13.1 before the first long run | see section 3; replaces the radio's firmware, so only on the user's word |
| H | Backlight | brightness by PWM, 100 % at first | new possibility: night mode could dim instead of switching off. Own wish, own step |

## 5. Phases

Each ends with something that can be checked. Every phase also builds an S3 environment and compares
it with the state before: the S3 boards must not change.

**Phase 0 - without the board** (done 21 Dec 2026, results below)
- `[env:dsi1024p4]`, `PANEL_DSI1024` in `panel_geom.h` (shares the 1024 block), `outlook_icons.h` and
  its generator, the guard in `dsps_fft2r_platform.h`, core assignment, plain byte order as a
  switch in `lv_port.cpp`, `lv_test.cpp` and `GET /api/screen.bmp`.
- `panel_dsi.h`, `WiFi.setPins()`, versions of host and C6 in the boot log.
- The whole firmware compiles and links for the P4. PlatformIO fetches the RISC-V compiler 15.2 for
  it (14.2 is installed).
- All pages and popups drawn on the PC at 1024 x 600 in both languages, looked through by the user:
  this layout has never been on a glass.
- *Done when* it links, the image fits a 3 MB slot (now 2.18 MB on the S3; RISC-V code has another
  size), and the pictures are accepted.

Results of phase 0:

| | `dsi1024p4` (V2.0) | `dsi1024p4_v1` (V1.x) | for comparison `rgb800c` |
|---|---|---|---|
| `firmware.bin` | 2 346 192 B | 2 359 904 B | 2 184 192 B |
| Share of the 3 MB slot | 71.7 % | 72.1 % | 69 % |
| Time, all objects new | 43 s | 50 s | |

- Internal RAM taken at link time: 175 kB of 640 kB.
- The prebuilt libraries have what the plan asks for: PSRAM at 200 MHz, a cache-safe DSI interrupt,
  ESP-Hosted over SDIO with 4 data lines, 64-byte lines in a 128 kB L2 cache.
- `board_build.arduino.memory_type` has to be `qio_qspi`: the folder's name; the PSRAM is not in it.
- **The image does not say which chip revision it is for** (its header has 0.0 - 655.35, the
  libraries 3.01 - 3.99 or 0.1 - 1.99). So neither esptool nor the bootloader refuses the wrong one;
  only the update over the status page does (`PANEL_BOARD`). Read the revision before the first flash.
- Building from Git Bash fails until the RISC-V compiler is there: Espressif's `idf_tools.py` refuses
  to run where `MSYSTEM` is set, and Git Bash hands it on even after `unset`. The first P4 build has
  to come from PowerShell or VS Code; done on this PC.
- PC pictures at 1024 x 600: 13 views of the data pages with the firmware's own painter
  (`lv_host.py pages DIR --panel DSI1024`, new) and the weather, info, outlook, warning, aircraft and
  sky pages, German and English. Found and corrected: the device line of the info window was cut.
- S3 boards unchanged: in `rgb800` and `ili9488` 2 201 of 2 205 functions have the same machine code
  as `f9f24cf`; the others are `setup()` and `lvp_begin()`, whose log lines changed. 32 PC pictures
  at 800 x 480 are pixel-identical.
- Open from this phase: the user's look at the 1024 x 600 pictures.

**Phase 1 - bring-up** (done 23 Dec 2026, results below)
- Read chip revision, flash and PSRAM before writing anything; choose the environment by it.
- LVGL's test sheets need a build with `-DLVGL_TEST` (`PLATFORMIO_BUILD_FLAGS`); its sources compile
  for the P4 (checked with the compiler alone).
- Boot log, then in this order: LDOs, backlight, panel with test colours (byte order, edges, all
  1024 x 600 pixels), touch in all four corners, LVGL's test sheets.
- *Done when* colours, orientation and touch are right on the glass. One owner reports a V1.0 board
  whose touch gives wrong rows near the top edge, so look there.

Results of phase 1, board V1.3 (no sensor connected), `dsi1024p4_v1` with `-DLVGL_TEST -DPANEL_TEST`:

- Read before anything was written: chip revision **v1.3** (the same number as the board's by
  chance), 16 MB flash, 32 MB PSRAM (AP, X16, 200 MHz), all six eFuse key blocks free. The factory
  firmware (ESP-IDF 5.5, 360 MHz, "ESP32_P4_EV") resets the C6 with GPIO 32.
- The factory flash is saved, all 16 MB, verified against the chip, outside the repository
  (`D:/Projects/CrowPanel_P4_Werksfirmware`). The CH340K loses bytes when reading at 2 Mbaud;
  921 600 works, with a retry now and then.
- Flashing: bootloader at **0x2000** (S3: 0x0), the rest as on the S3 boards; 32 s at 921 600.
  Opening the serial port does not reset the board as long as DTR and RTS stay off.
- **One fault found:** the backlight stayed off. 30 kHz with 11 bits needs 61 MHz, and the Arduino
  core runs the PWM from the 40 MHz crystal. Ten bits now, the same share of on time (97.7 %).
- On the glass, seen by the user: colours right (so is the plain byte order), ramps even, the
  outermost pixel row and column lit on all four sides, 1-pixel lines even, no flicker.
- Touch: GT911 at 0x5D, configured for 1024 x 600, 5 points, a contact's position does not jitter.
  A line drawn along the edges reaches x 9 to 1017 and y 6 to 593. **The coordinates are stretched
  a little:** 22 taps with the finger on 11 crosses were off by these means, in pixels
  (0.15 mm each), at most 24:

  | | near edge | centre | far edge | stretch |
  |---|---|---|---|---|
  | y (crosses at 30 / 299 / 569) | -12 | +5 | +18 | 5.6 % |
  | x (crosses at 30 / 511 / 993) | -1 | +8 | +19 | 2.0 % |

  No jumps at the top edge. Big targets do not mind, but a row of the sky page's lists is only
  33 px high: 6 of the 22 taps were more than 16 px off in y and could take the row beside the one
  meant. (Corrected in phase 3.) A straight line fits it: reported y = 1.0567 y - 13, x = 1.0166 x;
  undone, the error falls from 14.3 to 7.0 px (rms) in y and from 12.1 to 7.9 in x, each cross
  judged by a line made without it. All from one person's finger, so try the sky page first
  (phase 3), then put it into `panel_touch()` of `panel_dsi.h`.
- Speed, before any tuning: full-screen copy 24 ms (S3 `rgb1024`: 61), sheet 4 redrawn and copied
  whole in 64 ms, a slide of 8 frames 210 ms, a clock's update 1.1 ms. 13.2 MB of PSRAM free with
  the 25 radar frames, 468 kB of internal RAM free (without Wi-Fi).
- Still open: test sheets 2 and 3 (weather symbols, moon, icons) need the filesystem image, which
  goes on over the status page in phase 3.
- New for this and for the next board: test sheets 5 (panel) and 6 (touch), and `-DPANEL_TEST`, which
  stops the start before the Wi-Fi and takes the sheet's number over the serial port (`lv_test.cpp`,
  `lvt_panel()` in `ui.cpp`).
- S3 boards: the changes of phase 1 outside `panel_dsi.h` are behind `LVGL_TEST` / `PANEL_TEST`; those
  sources were the same as in `c865c09` after the preprocessor for all five boards. None was built.

**Phase 2 - radio** (23 Dec 2026, results below)
- C6 version in the log; join a network; status page.
- With the user's word: C6 to 2.13.1, by a small firmware of its own that never starts Wi-Fi
  (`src_filter`, own environment), then the normal one again.
- Setup portal with its access point, scan for the position, mDNS, MQTT, update over the status page.
- *Done when* one hour of normal traffic passes without a lost connection.

Results of phase 2, same board:

- **The C6 came with ESP-Hosted 2.12.3**, not 2.3.0, and worked with it at once: pins as in section 3,
  4 bits at 40 MHz, an answer 2.0 s after the start of the link.
- **Now 2.13.1** (the user's word), by `tools/c6_update.cpp` in its own environment
  `dsi1024p4_v1_c6`: the image from the Arduino core goes over USB into the P4's second application
  slot, the updater checks its chip, name and checksum, and `u` on the serial port starts it. 1 300 432 B
  in 13.5 s, the C6 found it valid, both sides 2.13.1 after the restart. Wi-Fi was off all the time.
  A newer platform brings a newer host: the log line `radio:` says when the two differ.
- Setup portal, scan (3.5 s; 7 networks with a live connection), mDNS, time, every data source with TLS
  verification, status page: work. "ECDSA peripheral not supported on this chip revision" on the serial
  port is harmless: revisions below 3 lack that unit and the P4 calculates it in software.
- Over the status page: filesystem image 6 918 144 B in 49 s (`rgb1024`: 29 s), firmware 2.36 MB in
  16 - 19 s, with either C6 version.
- **Wi-Fi power saving is off** on this board (`WiFi.setSleep(false)` in `radio_begin()`):

  | | ping, median / mean / max | `screen.bmp`, 1.84 MB |
  |---|---|---|
  | 2.12.3, power saving on | - / 77 - 99 / 162 ms | 4.6 - 14.8 s |
  | 2.12.3, off | 19 / 21 / 57 ms | 1.1 - 6.7 s |
  | 2.13.1, off | 24 / 31 / 112 ms | 1.4 - 11.4 s |

  Samples of half a minute at -60 dBm with the radar loading beside them: the gain in the ping is
  clear, a difference between the two C6 versions cannot be read from them.
- The OpenWeather key was entered on the status page: key burned into eFuse BLOCK_KEY0
  (read-protected), self-test passed, so the HMAC unit works on revision 1.3.
- **Found with it:** the key test waited for the whole radar round, 311 s with 25 frames and a slow
  DWD server, while the page said "checking". It now has its turn between two frames (`give_way()`),
  and a new OpenWeather key ends the round so that the first forecast comes at once. For all boards;
  built for this one, not tried with a new key yet.
- 13 radar frames instead of 25 (the user's wish: one hour), 20.3 MB of PSRAM free.
- **One hour without a lost connection** (13:48 - 14:48, C6 2.13.1): 720 pings, none lost, median 20 ms,
  95 % within 80 ms, at most 208; 120 status requests, none failed; no restart, no reconnect, -57 to
  -62 dBm. DRAM free 302.7 -> 303.9 kB, lowest 236.1 kB; PSRAM 20.31 -> 20.26 MB; stack free ui 3 140 B,
  net 4 764 B. 11 radar rounds with 10 to 13 frames; the DWD left 7 requests unanswered for 30 s.
- **To watch:** 2 of 135 radar frames broke off with "Verification of the message MAC failed", once
  during a firmware upload and once in that hour; the second one came at the next try. TLS found
  damaged data that TCP's checksum had let through. The S3 boards lose frames about as often (4 of 411
  in one run), the reason unknown there, because these lines go to the serial port only. Open: the
  network, the SDIO link or the crypto unit. Count it in phase 5 with the serial port recorded.
- Not tried: MQTT, the position by Wi-Fi scan through Google.

**Phase 3 - the firmware**
- Filesystem image and secret store are done already (phase 2). All pages,
  popups, night mode, sensors on the I2C connector.
- *Done when* the user has been through every page and the log is free of errors.

Results of phase 3 (23 Dec 2026, same board, **no indoor sensor**, at the user's wish):

- **Touch corrected** in `panel_touch()` by the lines of phase 1. 22 new taps by the same finger on the
  same 11 crosses:

  | | rms x / y | largest x / y | more than 16 px off in y |
  |---|---|---|---|
  | before | 12.1 / 14.3 px | 24 / 24 px | 6 of 22 |
  | after | 5.6 / 5.6 px | 11 / 12 px | none |

  On the sky page every tap took the name that was meant (user). Positions from 0 to 1 006 and from 12
  to 579 can be reported now; nothing to tap lies outside.
- All seven pages, their second views, the sky page with a selection, the windows for outlook, aurora,
  ventilation, system info and official warning, and the test sheets 2 and 3 (symbols, moon, icons)
  photographed over `/api/screen.bmp` and looked through: nothing cut, nothing wrong. Then the user went
  through all pages with swipes and taps: all in order.
- Night mode: dark and lit again at the set minute, a tap lights the panel, one minute later it is
  dark again (log and user).
- Without a sensor: one line at the start ("No SCD4x and no BME280 found"), dashes in the IN box and on
  the climate page, nothing repeated in the log.
- Drawn into the buffer (test build, `-DLVGL_TEST`): weather 95 - 115 ms, radar 115, aircraft 90,
  hourly 69, water level 64, air 55, climate 52 ms; the 1 Hz update 2.6 - 3.6 ms. The first three miss
  the 70 ms of phase 4.
- Not tested then: a sensor on the I2C connector, MQTT. An SCD43 works there (log of 29 Dec 2026).

**Phase 4 - speed and tearing**
- Measure with the test build as on 21 Dec (`lvt_time()`): pages, 1 Hz update, radar frame, slide.
- Two framebuffers; then, if the numbers ask for it, the PPA for fills and the radar frame.
- *Criteria (proposal):* a page at most 70 ms (the 7C's weather page with 0.6 of the pixels takes
  69.8), a radar frame at most 75 ms, no visible tearing in slides.

Results of phase 4 (23 Dec 2026, same board). All criteria are met:

- **Pages**, drawn into the buffer, mean of 15 in a row ("before" has the radar's palette lookup, the last point below, already in):

  | | weather | radar | aircraft | hourly | water level | air | climate |
  |---|---|---|---|---|---|---|---|
  | before | 67.9 ms | 55.1 | 87.5 | 64.4 | 62.7 | 53.2 | 48.8 |
  | after | **37.9 ms** | **36.7** | **16.4** | **24.4** | **30.4** | **19.2** | **15.4** |

  A radar frame on the glass, drawn and copied: 45 ms, at most 47 (phase 3: 140). While data is being
  fetched a page takes longer, as before: the weather page 40 to 102 ms on arrival. The aircraft page's
  first drawing with a new map takes 97 ms.
- Where the time went, by a timer interrupt that noted the program counter every 100 us (not kept):
  two thirds and more of every page with a black ground was filling with one colour, at 72 MB/s, the speed of a CPU writing to
  this PSRAM.
  - The whole screen was filled twice. LVGL filled the ground, then the page did the same: 17 ms.
    Screens whose page paints every pixel have no ground now (`lvu_screen(false)`), and LVGL's bottom
    layer, which fills what a screen leaves open, is transparent. For all boards.
  - `include/accel.h`, `src/accel.cpp` (new): fills of 6 000 pixels and more by the PPA, copies by the
    2D-DMA. Not LVGL's PPA unit but two calls from the painter and `panel.cpp`. In us:

    | RGB565 in PSRAM | fill: PPA | CPU | copy: 2D-DMA | CPU | copy: PPA |
    |---|---|---|---|---|---|
    | 1024 x 600 | 3 514 | 17 500 | 8 025 | 25 000 | 24 661 |
    | 200 x 100 | 206 | 784 | 386 | | 1 150 |
    | 100 x 50 | 113 | 118 | 190 | | 450 |
    | 40 x 20 | 89 | 20 | 130 | | 203 |

    262 colours filled and read back, and every copy compared: all right. `esp_color_convert_blocking()`
    takes no timeout but -1.
  - The aircraft page unpacked its map's PNG at every drawing, 40 ms. Kept unpacked now (1.2 MB of
    PSRAM, this board only).
  - The radar frame went pixel by pixel through the general fill on this board's byte order; it has the
    S3's palette lookup now.
- **Two framebuffers** (`panel_flip()`): a page change, each frame of a slide and every change of half a
  screen or more is composed in the hidden one and shown at the next frame change. Smaller changes go
  straight to the glass. A slide shows 13 pictures, one per frame of the panel, in 226 ms (before:
  8 in 210 ms, with the edge of the copy running through them).
- On the glass, by the user: about 20 swipes in all directions clean, the speed to be left as it is, the
  radar animation and opening windows steady. No DSI underrun on the serial port, not under the DMA's
  load either.
- All pages, second views, windows and test sheets photographed again: nothing wrong. 52 PC pictures
  (13 views, two languages, 800 x 480 and 1024 x 600) are pixel-identical with those of `0aaac8b`.
- Memory: 17.8 MB of PSRAM free (before 20.3), DRAM 294 kB, lowest 242 kB, ui stack 3 168 B free.
- **S3 boards:** the change of the ground applies to them too. Checked on the 7C the same day: every page
  but the weather page is drawn 17 to 18 ms faster (CONTEXT.md, point 44). The others were not built.
- UI and network still share core 1.

**Phase 5 - long run and documents**
- 24 h with every source, log and memory at the end; README, CONTEXT, manual.

## 6. What it touches

Estimated lines, to judge the size, not to hold anyone to it:

| File | Lines |
|---|---|
| `include/panel_dsi.h` (new): LDOs, DSI, EK79007, framebuffer, backlight PWM, touch pins | 250 |
| `platformio.ini`: environment, with its reasons | 60 |
| `src/main.cpp`: radio pins and versions, cores | 40 |
| `include/panel_geom.h`, `src/panel.cpp`, `tasks.h`, `outlook_icons.h` and its generator | 50 |
| `src/lv_port.cpp`, `lv_test.cpp`, `webserver.cpp`: byte order | 20 |
| C6 updater (own small source and environment) | 150 |
| `tools/include_order.py`: works for the P4 as it is | 0 |

## 7. Risks

| Risk | How bad | What then |
|---|---|---|
| Wi-Fi unstable with the factory C6 firmware | reported by several owners of V1.0 (2.3.0), unknown on V2.0; the V1.3 had 2.12.3 | update as in section 3, before judging anything else |
| C6 update fails half-way | the radio stays on its old image (two slots); worst case it needs its UART, which is hard to reach | read the version first; use the bundled image; do it once, with a quiet bus |
| Prebuilt libraries lack a setting | medium | own `custom_sdkconfig`; costs the shared IDF slot |
| A library does not build for RISC-V | low: PNGdec has plain C beside its assembler, the others are plain C++ | guard or pin a version |
| Flash writes disturb the picture | low: DMA feeds the DSI from PSRAM on its own bus; the driver's interrupt can be made cache-safe (`CONFIG_LCD_DSI_ISR_CACHE_SAFE`) | that option, by B's own build |
| Copying 1.17 MB a frame is too slow | settled: 8 ms by the 2D-DMA (phase 4) | |
| Radio pins of V1.1 - V1.3 | settled for the reset: 32 (phase 1); the data lines work too (phase 2) | |

## 8. To find out before phase 1

1. **Board version** (printed on the board; V1.x or V2.0) - decides chip, libraries and radio pins.
   Answered: V1.3, chip revision 1.3.
2. C6 firmware version. Answered: 2.12.3 from the factory.
3. Which sensor, if any, goes on the I2C connector. None at the bring-up.

Phase 0 needs none of this and can start without the board.

## Sources

- Elecrow, examples, schematics and hardware guide:
  <https://github.com/Elecrow-RD/CrowPanel-Advanced-7inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen>
  (`example/V2.0`, `V1.2`, `V1.0`: Lesson07, Lesson17; `Eagle_SCH&PCB/1.2/readme.md`; C6 firmware
  2.12.3 under `example/CrowPanel_Advance_ESP32-P4 Display_Firmware_Upgrade_Guide`; issues 5 and 9)
- Elecrow wiki:
  <https://www.elecrow.com/wiki/CrowPanel_Advanced_7inch_ESP32-P4_HMI_AI_Display_1024x600_IPS_Touch_Screen_with_WiFi6_Compatible_with_ArduinoLVGL.html>
- C6 update over SDIO: <https://github.com/lboshuizen/crowpanel-p4-c6-sdio-ota>, and
  <https://community.home-assistant.io/t/esp32-c6-co-processor-firmware-on-the-crowpanel-7-esp32-p4/986735>
- LVGL's PPA unit: <https://lvgl.io/docs/open/9.5/integration/chip_vendors/espressif/hardware_accelerator_ppa>,
  experience with it: <https://forum.lvgl.io/t/esp-ppa-support-mixed-results/22744>
- Installed here: Arduino core 4.0.0, ESP-IDF 6.1.1 (`esp_lcd/dsi`, `esp_psram`), LVGL 9.6.1
  (`src/draw/espressif/ppa`), pioarduino's P4 board files

## The 9" of the same series (here since 30 Dec 2026, board V1.2)

Elecrow CrowPanel Advanced 9", ESP32-P4, 1024 x 600. Compared on 29 Dec 2026 with the 7", from Elecrow's two repositories
(`CrowPanel-Advanced-9inch-…`, `CrowPanel-Advanced-7inch-…`); before it was here.

- Examples for board V2.0: 35 991 files in both listings (GitHub cuts them off there), none differs; only the names in the
  ESPHome file are others. So the same panel driver (EK79007), timing, touch (GT911) and pins as on the 7".
- Schematics V2.0 against V2.0: the same pins for DSI, backlight (31), panel reset (41), touch (40, 42), I2C (45, 46), radio
  (14 - 19, 32). Different on the P4: 9 - 13, 39, 43, 44 (SD card, camera, audio), which we do not use. Those we use are also the ones of the 7" V1.3.
- Different around the glass: backlight sense resistor R159 1.4 instead of 1.1 ohm (21 % less LED current), other dividers for the
  panel's voltages (R166, R168, R172, R174). So it is another glass; whether it is calm at our 60 MHz (70.3 Hz) has to be seen, Elecrow drives it with 48 MHz.
- New on both V2.0 boards, on the sensor's bus: ES8311, ES7210, clock chip PCF8563. No clash with 0x5D, 0x62, 0x76/0x77.
- Versions of the 9": V1.0, V1.1, V1.2 (chip 1.x, `dsi1024p4_v1`; V1.0 has other radio pins) and V2.0 (chip 3.2, `dsi1024p4`).
- When it arrives: read the chip revision first, then the matching build. A V2.0 would be the first board `dsi1024p4` runs on: display, touch,
  radio (version of the C6 firmware in the log line `radio:`), secret store, sensor, update over the status page. The case in `3D/` is for the 7".

**Bring-up, 30 Dec 2026**, board V1.2, no sensor connected, with the images of the 7" V1.x (`dsi1024p4_v1`), nothing changed:

- Read before anything was written: chip revision **v1.3** as on the 7" V1.3, 16 MB flash of another maker (id `ba 4018`), 32 MB PSRAM, all six eFuse key blocks free. The factory program is Elecrow's `Demo_for_P4`
  (ESP-IDF 5.5.2, 4 Aug 2026), its NVS is empty.
- The factory flash is saved, all 16 MB, verified against the chip, beside that of the 7" (`crowpanel_p4_9inch_v1.2_factory_16MB.bin`, sha256 `2c824103…`). Read in pieces of 2 MB at 921 600, no retry.
- Radio: the C6 came with ESP-Hosted 2.12.3, **now 2.13.1** by `tools/c6_update.cpp`, 1 300 432 B in 13.4 s, both sides the same after the restart. Same pins, an answer 2.0 s after the start.
- Firmware 3.12 (2bea308) and the filesystem with 51 guests over USB. First start: EK79007 at 60 MHz, **70.3 Hz measured**, full-screen push 8 ms, GT911 at 0x5D, 13 of 13 radar frames, 472 kB of internal RAM free,
  no sensor found (right), the setup portal opens.
- **Seen by the user on the glass:** picture calm at 60 MHz, colours and touch in order. So the 9" needs no timing of its own.
- Set up by the user over the portal and the status page: Wi-Fi, keys stored, key burned into BLOCK_KEY0. After the next start every source comes, 12 radar frames, 51 guests without an error, 296 kB of internal RAM and
  14.2 MB of PSRAM free, sky 27.6 pictures/s.
- Open: a long run, a sensor on this board, an update over its status page, a case (the one in `3D/` is for the 7"). The 7" and the 9" have the same network name and MQTT prefix (`wetterdisplay-p4`): with both
  running, one of them needs another prefix, and the name leads to only one of them.

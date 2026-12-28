# Porting the firmware from LovyanGFX to LVGL: plan

Branch `LVGL`, created 19 Dec 2026 from `main` at `18cf35f`; phases 0-6 merged into `main` on
21 Dec 2026 (`126d9fd`), the branch deleted. Every number below that is not
marked as measured is an estimate that phase 0 has to confirm.

**Decided by the user, 19 Dec 2026:**

- The look stays as close to today's as possible.
- LovyanGFX goes completely: drawing, fonts, panel drivers and the FT6236 touch.
- Boards for hardware tests: `rgb800` (Waveshare 5"), `rgb800c` (Waveshare 7C), `rgb800e`
  (Elecrow CrowPanel 7"), `ili9488`. The 1024 x 600 board (`rgb1024`) was not available during the
  port: built only; on hardware since 23 Dec 2026 (CONTEXT.md, point 45).
- Images are converted into LVGL's own format.
- Order: page by page with both libraries during the port (the recommendation; not chosen
  otherwise).
- **Later, a sixth board**: Elecrow's CrowPanel Advanced 7" with an ESP32-P4 (user's request,
  19 Dec 2026). Not part of phases 0-6, but phases 1-5 are written so that it can follow as
  phase 7 without rework; see section 9.

## 1. What "port" means here

LVGL is a UI toolkit: it lays out and renders widgets into a buffer, and it needs three
things from the firmware - a flush callback that gets pixels to the glass, a touch read
callback, and a millisecond tick. It does not drive panels.

LovyanGFX does three jobs in this firmware today, and a complete port replaces all three:

| Job today | Where | After the port |
|---|---|---|
| Panel drivers | `lgfx_rgb.h` (Panel_RGB on our own `Bus_RGB_IDF`, which already wraps ESP-IDF's `esp_lcd` RGB driver), `lgfx_ili9488.h` (Panel_ILI9488 on Bus_Parallel8, i80 through LCD_CAM) | `esp_lcd` directly: the RGB panel as today minus the LGFX class around it; the ILI9488 through `esp_lcd` i80 plus its init sequence |
| Touch | GT911 (`gt911.h`, own driver), FT6236 through LGFX's `Touch_FT5x06` | GT911 unchanged; a small FT6236 driver of our own like `gt911.h` |
| Drawing | `LGFX_Sprite` page buffers, icons, wind arrow, radar frames; VLW fonts; about 860 drawing calls in 18 UI files | LVGL screens, widgets and custom draw events; LVGL fonts and images |

The drawing is the bulk of the work. The panel drivers can move last (phase 5), because
LVGL can flush through LovyanGFX in the meantime.

## 2. Inventory

UI code that draws (lines including comments; `vent.cpp` and `sky.cpp` also hold logic that
stays):

| File | Lines | Content |
|---|---|---|
| `ui.cpp` | 1147 | panel, two page buffers, navigation, slide, touch, ui_task |
| `gfx.cpp`, `draw.h`, `layout.h`, `icons.h` | 381 + ~200 + 379 + 289 | toolkit: BMP loader, text helpers, QR code, page header, smooth trace, line icons |
| `page_weather.cpp` | 453 | forecast panel, IN / OUT / MOON / TIME boxes, 1 Hz box refresh |
| `page_radar.cpp` + parts of `radar.cpp` | 249 + ~150 | overlays; frames as 8-bit palette sprites, indexed blit |
| `page_hourly.cpp`, `page_climate.cpp`, `page_air.cpp`, `page_elbe.cpp` | 208, 357, 185, 269 | charts and tables |
| `page_flights.cpp` | 472 | map, aircraft symbols, window |
| `vent.cpp`, `aurora_ui.cpp`, `outlook_ui.cpp`, `info_ui.cpp`, `nina_ui.cpp` | 595, 353, 422, 287, 282 | popups and the warning band |
| `sky.cpp` | 798 | star map |
| `main.cpp`, `wifi_portal.cpp` | parts | boot screen, portal screen |

About 7 100 lines in all. LovyanGFX features in use that need an LVGL counterpart:

- VLW smooth fonts, two per panel (15/15, 20/34, 26/44 px Noto Sans Bold, Latin-1 + euro),
  `textWidth()`, `fit_text()`, text datums, `draw_wrapped()`
- BMP files from LittleFS, one set per resolution (`data/`, `data/pix800/`, `data/pix1024/`),
  some cached in sprites (`cache_icon()`)
- the wind arrow rotated through two sprites
- radar frames as 8-bit indexed sprites (`setColorDepth(8)` + `createPalette()`), blitted into
  the page buffer; PNGdec decodes into them
- `qrcode()` in the info window, `fillArc()` for aircraft, `drawLine()` everywhere, the
  monotone cubic of `draw_smooth_trace()`
- page slides by clipped `pushSprite()` of both page buffers, 8 frames on the RGB panels
- popups drawn into the page buffer; the info window refreshes its values once a second
- the host renderer for the manuals (`docs/manual_tools/screens/`) compiles page modules
  against LovyanGFX on the PC

Unchanged by the port: network, fetches, MQTT, web server and status page, settings, secret
store, PNG decoding, radar logic (rounds, second look), climate log, sensors.

## 3. Constraints (measured, from `docs/CONTEXT.md`)

| | Value | Consequence |
|---|---|---|
| Internal DRAM, 7C | 42 788 B free at rest, 22 620 B lowest (18 Dec) | no LVGL heap, draw buffer or layer buffer in internal RAM |
| ui_task stack | 8 kB, 4 664 B free | LVGL rendering may need more; every kB is DRAM |
| PSRAM free, 7C | ~1.33 MB with 25 radar frames | room for experiments |
| PSRAM free, 5" and CrowPanel (code in PSRAM) | ~605 kB with 7 radar frames | every kB of code growth costs a kB here |
| PSRAM free, 1024 x 600 (code in PSRAM) | 3 radar frames | as above; measured 23 Dec 2026: only 2 fit (CONTEXT.md, point 45) |
| PSRAM bandwidth | scanout 24-33 MB/s of ~48 MB/s total; CrowPanel 32.6 of 37 MB/s allowed | extra full-screen copies can make the panel jump (seen on the CrowPanel at 13.3 MHz) |
| App slot | 3 MB, image 2.18 MB | LVGL fits |
| Today's library share (rgb800e_120M) | LovyanGFX symbols ~115 kB, VLW fonts 126 kB, PNGdec 52 kB | what the port gives back, roughly |
| Optimisation | pioarduino forces `-Os` on the main environments | LVGL's software renderer is slower at `-Os` |

## 4. Architecture decisions (recommendations)

**D1 Version: LVGL 9.6.1**, pinned exactly in `lib_deps` (since 19 Dec 2026; phase 0 began on
9.5.0, which an outdated search had taken for the newest). 9.6.0 came out on 16 Sep 2026 and is
the last release of v9, a "stability release"; 9.6.1 on 16 Dec 2026. Everything 9.6 marks
deprecated is removed in v10, so the port uses none of it (the compiler warns:
`-Wdeprecated-declarations`), and a later move to v10 stays small. What 9.6 brings that
matters here: the software renderer rewritten (word-wise blending), a fast path for I8
images, a fix for byte-swapped RGB565 in DIRECT mode, `lv_label_set_max_lines()` (D9),
`text_leading_trim`, a display sync callback and PPA fixes (both for the ESP32-P4, section
9). `LV_COLOR_DEPTH` is replaced by `LV_COLOR_FORMAT_DEFAULT`; the run-time argument checks
new in 9.6 (`LV_USE_CHECK_ARG`) are off, they cost 3.8 kB of code. `include/lv_conf.h` with
`LV_CONF_INCLUDE_SIMPLE`.

**D2 Memory.** `LV_USE_STDLIB_MALLOC = LV_STDLIB_CUSTOM`, backed by `heap_caps_malloc()` with
`MALLOC_CAP_SPIRAM`; layer buffers and the image cache in PSRAM with fixed caps. Nothing of
LVGL's heap in DRAM.

**D3 Rendering: the two page buffers become LVGL's buffer.** LVGL renders in DIRECT mode into
today's front page buffer (PSRAM, 750 kB at 800 x 480); the flush callback copies only the
invalidated areas to the panel (RGB: into the `esp_lcd` framebuffer; ILI9488: over the i80
bus). For a page change LVGL is pointed at the back buffer, renders the new screen there with
the flush held back, and today's slide loop moves it in; then the roles swap, as now.

- Costs no new memory, no DRAM, and no more PSRAM traffic than today; the 1 Hz updates get
  cheaper, because LVGL redraws only the labels that changed.
- Rejected: LVGL straight into the scanned-out framebuffer. Saves 750 kB of PSRAM, but shows
  half-drawn pages, and tear-free needs a second framebuffer (+750 kB). An option for the 7C
  later.
- Rejected: small partial buffers in internal SRAM (no DRAM to spare), and LVGL's own screen
  animations (they re-render both screens every frame; phase 0 measures how slow).

**D4 Panels (decided: LovyanGFX goes completely).** Phases 1-4 keep LovyanGFX as the panel
and FT6236 backend only. Phase 5 drops it:
RGB through `esp_lcd` (the setup of `Bus_RGB_IDF` moves out of the LGFX class), ILI9488 through
`esp_lcd` i80, FT6236 through a driver of our own. Done 20 Dec 2026: `include/panel.h`,
`src/panel.cpp`, `include/panel_rgb.h`, `include/panel_ili9488.h`.

**D5 Fonts.** The glyphs of today's VLW files are converted into LVGL's font format
(`lv_font_fmt_txt`) by a script of our own, `tools/vlw_to_lvgl.py`: the same rasterisation, the
same metrics, so the text looks as it does now (the look stays, see the decisions). 4 bpp
halves the size against the VLW's 8 bpp; if the edges look different, 8 bpp is the fallback.
`lv_font_conv` is not needed.

**D6 Images (decided: LVGL's format).** Convert the weather symbols, moon phases and icons at
build time into LVGL's binary format (RGB565, with an alpha channel where it helps), one set
per resolution as today (`tools/scale_assets.py` extended), read through LVGL's LittleFS driver
with an image cache in PSRAM. Compiled-in arrays are no way out: on the code-in-PSRAM boards
rodata costs PSRAM, and the 800 x 480 set alone is 1.3 MB. **One `uploadfs` per board is
needed, and it rewrites the whole LittleFS partition, `/climate.dat` (the climate history)
included.** Solved without new code (phase 1): the filesystem upload of the status page writes
the history back from RAM, so the images go by the web page, not by `uploadfs`.

**D7 Radar.** The frames stay 8-bit indexed PNG decodes in PSRAM, described as LVGL `I8` images
with their palette; overlays are widgets on top. If LVGL's palette lookup turns out slower than
today's blit (89 ms at `-O2`, 169 ms at `-Os`, measured), the blit stays, called from a custom
draw event.

**D8 Charts, star map, flight map, line icons.** Custom draw events (`LV_EVENT_DRAW_MAIN`) with
the painter of D16 (until phase 2: `lv_draw_line` / `lv_draw_arc` / `lv_draw_rect` /
`lv_draw_triangle`), so they need no canvas buffer of their own. The monotone cubic stays as maths. `lv_chart` only where it fits without
losing a feature.

**D9 Text.** Datums become alignment; `fit_text()` becomes `LV_LABEL_LONG_DOT`;
`draw_wrapped()` a wrapped label with a height limit.

**D10 Popups** are objects on the top layer; the warning band an object of the weather screen.

**D11 Gestures.** `poll_touch()` keeps its tuned tap and swipe rules and still decides page
changes; LVGL gets the touch as an input device for taps on widgets (popup buttons, the star
map's X).

**D12 Threads.** All LVGL calls on ui_task (`LV_OS_NONE`); net_task never touches LVGL and keeps
reporting through `page_stale[]`.

**D13 Speed.** Check Espressif's S3 SIMD blend routines for LVGL 9 (`LV_DRAW_SW_ASM_CUSTOM`,
from `esp_lvgl_port`) and whether `-O2` can be made to stick for LVGL's sources.

**D14 Host renderer.** LVGL builds on the PC with the MSYS2 g++; a headless display that flushes
into a PNG replaces LovyanGFX in `make_screens.py`. Golden images of today's pages, taken
before the port, let every ported page be compared with the old one.

**D15 Port page by page.** During phases 2-4 both libraries are in the image: pages not yet
ported still draw with LovyanGFX into the same page buffer, ported ones with LVGL. Every step
gives a firmware that works. The extra code costs PSRAM on the code-in-PSRAM boards, so the
port is tested on the 7C, and the other boards only once LovyanGFX's drawing is gone.

**D16 Shapes by a painter of our own** (phase 2, 20 Dec 2026). `LvPaint` (`include/lv_paint.h`)
has LovyanGFX's drawing calls - pixels, lines, rectangles, round rectangles, circles,
triangles, arcs, text by datum, QR codes - and in a draw event (`LV_EVENT_DRAW_MAIN`) sets the
pixels of the layer LVGL is drawing, with LovyanGFX's own rasterisation. So `icons.h`, the
chart traces, the star map and the flight map move over unchanged and pixel for pixel. The
alternative, `lv_draw_line()` and friends, draws anti-aliased by other rules and costs a draw
task on LVGL's heap per call - a trace is one segment per pixel column. The painter relies on
`LV_USE_OS == LV_OS_NONE`, under which LVGL carries out each draw task as it is created, so
what lies under the object is in the buffer when the event runs (`lv_paint.cpp` will not
compile otherwise), and on LVGL's public `lv_layer_t`. Text goes through `lv_draw_label()`.
Labels (`lvu_label()`, `include/lv_ui.h`) are for text that changes on its own; the painter's
`drawString()` for text that belongs to a drawing.

**D17 Pages as templates over the target** (phase 3, 20 Dec 2026). Each page's drawing
function and its helpers became a template over the target (`template <class G>`), with one
instantiation for LovyanGFX's sprite and one for the painter, so the page code stays as it
was. A page draws whole in a draw event of one full-screen object; the weather page has
five objects (forecast and the four boxes), so that the 1 Hz update invalidates and redraws
only IN and TIME. Labels (D9) are not needed for the pages: they redraw on new data anyway,
and the same code in both libraries lets each page be held against LovyanGFX's on the device
with live data (`GET /api/lvtest?cmp=13..19`). When LovyanGFX goes (phase 5) the sprite
instantiation goes with it.

## 5. Phases

Each phase ends with a firmware that runs. `main` gets nothing until phase 6. Test boards:
the 7C for the port itself (most PSRAM), the CrowPanel and the 5" for PSRAM and bandwidth,
the ILI9488 for the small panel and the i80 bus.

**Phase 0: spike and go/no-go** (on the CrowPanel, `rgb800e_120M`: the tightest PSRAM and the
tightest bandwidth of the boards at hand; the 7C build for the size comparison)
- LVGL behind a build flag `UI_LVGL`, one test screen: labels in the 20 and 34 px fonts, a
  weather symbol, a radar frame as `I8` image, a custom-drawn curve, the slide of D3.
- Measure: image size; PSRAM of the code copy on `rgb800e_120M`; DRAM at rest and lowest;
  ui_task stack; time for a full weather-like screen; time for a 1 Hz label update; `I8` against
  today's blit; slide by D3 against LVGL's screen animation; the CrowPanel's glass during
  renders under load.
- Go if, for example: 5" and CrowPanel keep at least 400 kB PSRAM free with 7 radar frames
  (without LovyanGFX's drawing), 7C DRAM at rest at least 35 kB, a full page in at most
  300 ms, no disturbance on any glass. Otherwise stop here, or decide what to give up.

**Phase 0 results, 19 Dec 2026** (7C, `rgb800c_lvgl`; LVGL 9.5.0 in build 14:00:04, LVGL 9.6.1
in build 14:50:32, both from the PlatformIO registry; `-Os`, as pioarduino forces it;
measured on the glass with net task, web server and MQTT running). Where the two versions
differ, both values are given as 9.5.0 / 9.6.1:

| | Measured | Today / criterion |
|---|---|---|
| Image (`firmware.bin`), both libraries + spike | 2 436 336 B / 2 440 816 B (with 9.6's argument checks: 2 444 576 B) | 2 160 768 B |
| PSRAM after the radar store at boot (code copy) | 1 469 592 B / 1 474 680 B, so -292 kB / -287 kB | 1 761 648 B |
| of it: LVGL itself | ~217 kB | |
| of it: the spike's fonts (20 + 34 px, 4 bpp) and symbol | ~75 kB | VLW 20 + 34 px today: 126 kB |
| Static DRAM | +624 B / +720 B (129 888 B / 129 984 B) | |
| CrowPanel build with 9.5.0 (`rgb800e_120M_lvgl`, built, not flashed) | `firmware.bin` 2 452 096 B (+275 680 B), static DRAM +624 B | 2 176 416 B |
| DRAM at rest while the spike runs | 41 888-42 760 B / 42 308 B | 42 788 B; criterion >= 35 kB |
| LVGL's heap (PSRAM): `lv_init()` / two weather-like screens | 2 kB / 12 kB | |
| ui_task stack free after rendering | 3 820 B / 3 816 B (6 220 B before LVGL rendered) | today's worst 4 664 B |
| Weather-like screen (9 labels in both fonts, symbol, 380-segment curve, QR code): render | 55 ms / **48 ms** | criterion <= 300 ms |
| ... render + flush of the full screen | 100 ms / 93 ms (flush 44 ms) | |
| Clock label, once a second: render + flush | 3 ms | |
| Full-screen 8-bit indexed image (radar-like): render | 158-159 ms / **104-105 ms**; 45 / 37 kB PSRAM while it draws, no full decode | today's blit at `-Os`: 169 ms |
| D3: next screen rendered off the glass | 55-63 ms / 48-54 ms | |
| D3: slide, 8 frames | 377-383 ms / 379-383 ms (47 ms a frame) | today: 26 ms a full-screen push |

What follows from it:

- **Go.** Every criterion is met on the 7C. The projected end state on the code-in-PSRAM
  boards: LVGL ~217 kB + LVGL fonts ~58 kB - LovyanGFX ~115 kB - VLW fonts 126 kB = about
  +35 kB of PSRAM against today, so the 5" and the CrowPanel keep roughly 570 kB free in
  operation (criterion 400 kB). **During the port** both libraries and both font sets are in
  the image: +292 kB, which would leave them only about 310 kB. So the port runs on the 7C
  (as D15 says), and the other boards get builds only once LovyanGFX's drawing is gone.
- **The flush through LovyanGFX is slow**: `pushImage()` of native RGB565 takes 44 ms a full
  screen where today's `pushSprite()` of its own byte-swapped sprite takes 26 ms, so a slide
  takes 380 ms instead of about 210 ms. Phase 1 writes the flush straight into the `esp_lcd`
  framebuffer (rows by `memcpy`, or LVGL rendering in the panel's byte order); target 26 ms or
  less a full screen.
- **D7 settled**: LVGL's own indexed path decodes in strips, not into a 1.5 MB ARGB8888 copy,
  and with 9.6.1 it is faster than today's blit at `-Os` (104 against 169 ms). The radar
  frames become `I8` images.
- **9.6.1 against 9.5.0**: the weather-like screen 13 % faster, the indexed image 34 %
  faster, the image 4.5 kB larger; the flush is the same, it is LovyanGFX's.
- **D5 confirmed**: the VLW glyphs convert one to one; 20 + 34 px at 4 bpp are 58 kB of
  bitmaps against 126 kB of VLW.
- ui_task's stack: LVGL's rendering goes 850 B deeper than today's worst case. 3.8 kB stay
  free; watch it in phases 3 and 4, and give the task 1-2 kB more if it shrinks below 2 kB.
- **Seen on the glass by the user**: the converted fonts look as they should, and the picture
  stays still while page B slides in (7C).
- Not measured yet: the CrowPanel's and the 5"'s glass under LVGL (the port reaches them
  only in phase 6), and how the real weather page renders (more elements than the test).

**Phase 1: infrastructure** - done 20 Dec 2026
- `lv_conf.h`, memory hooks, tick, LVGL log into the log ring.
- Display driver per board (D3), flush for RGB and ILI9488, touch input device.
- Fonts (D5), image pipeline (D6).
- Host build of LVGL for `make_screens.py` (D14); golden images of all pages first.

**Phase 1 results, 20 Dec 2026** (7C, `rgb800c_lvgl`, LVGL 9.6.1, `-Os`; on the glass with net
task, web server and MQTT running). What was built:

- `include/lv_port.h`, `src/lv_port.cpp`: LVGL's heap in PSRAM with a byte count
  (`lvp_heap_used()`), tick, LVGL's warnings into the log ring, the display in DIRECT mode on
  the two page buffers, the flush through `ui_lv_push()` (ui.cpp, a clipped `pushSprite()`),
  the touch as LVGL's pointer fed by `poll_touch()`, image paths in this panel's set.
  `lvp_render()` draws a screen whole into the spare buffer without touching the glass;
  `lvp_handler()` redraws what changed in the front buffer and flushes only that. LVGL's own
  refresh timer is paused: it draws only when ui_task asks, because a page of LovyanGFX's may
  hold the buffers.
- **Byte order: LVGL renders `LV_COLOR_FORMAT_RGB565_SWAPPED`**, the order LovyanGFX keeps in
  its sprites and the RGB panels scan out. So pages of both libraries share the two page
  buffers, and ui.cpp's slide and push code moves both unchanged; the flush is a copy.
- Fonts: all five VLW cuts converted into `src/lv_fonts/` (`tools/vlw_to_lvgl.py`, new
  `--include`); each board compiles its pair, `lv_conf.h` picks it from `panel_geom.h`.
- Images: `tools/bmp_to_lvgl.py` writes a `.bin` beside every BMP of `data/` (210 files,
  2.6 MB against 4.1 MB of BMP), RGB565_SWAPPED with `bmp_draw()`'s rounding, RGB565A8 with
  alpha where black is see-through (the wind arrows). LVGL reads them through its POSIX
  driver from `/littlefs` (not its Arduino LittleFS driver, which mounts the filesystem itself
  in `lv_init()`), row by row, no cache. `src/lv_assets.cpp`: `lvp_img_load()` loads one whole
  into LVGL's heap - needed for any image that is turned (below).
- Test build only (`LVGL_TEST`): `src/lv_test.cpp` with four test sheets, `GET /api/lvtest`
  (`sheet=N`, `page=N`, `tap=x,y`); with `UI_LVGL`: `GET /api/screen.bmp`, what the glass shows
  (the RGB framebuffer; the front buffer on the ILI9488).
- PC renderer (D14): `docs/manual_tools/screens/lv_host.py` builds LVGL with the MSYS2 gcc
  (488 sources, about 12 s, cached per panel in `.pio/host_lvgl/`) and renders through
  `mock/lv_port_host.cpp`; `lvtest_shot.cpp` draws the test sheets.
- Golden images: `docs/manual_tools/screens/device_shots.py` photographs every page, view and
  popup of a test build through `/api/lvtest` and `/api/screen.bmp`. Today's 15 (pages still
  drawn by LovyanGFX, real data) are in `.pio/golden/2026-12-20_wetterdisplay-800c/`, outside
  git because the info window shows the network. The deterministic references of the PC
  renderer are the manual's figures (`docs/manual_tools/v3.3`).
- `src/lvgl_spike.cpp` and `src/lvgl_spike/` removed.

| | Phase 1 | Phase 0 (9.6.1) | Today |
|---|---|---|---|
| Full-screen flush | **26 ms** | 44 ms | 26 ms a push |
| Page sliding in, 8 frames | **218-221 ms** | 379-383 ms | about 210 ms |
| Clock label once a second: redraw + flush | 1.4-2.7 ms (flush 0.14-0.38 ms, 2 880 px) | 3 ms | |
| Test sheet 4 (7 swatches, 380-segment curve, wrapped and cut text): render off the glass / redraw + flush | 56 ms / 73 ms | | |
| Font sheet: render off the glass | 36 ms | | |
| `firmware.bin` (phase 1 with test code) | 2 437 056 B | 2 440 816 B | 2 160 880 B |
| Static DRAM | 130 416 B (+1 152 B) | 129 984 B | 129 264 B |
| PSRAM free at the PNG decoder line of the boot | 1 484 928 B (-277 kB) | 1 474 680 B | 1 761 648 B |
| DRAM after each radar round, no test sheet shown | 41 268-41 500 B, largest block 31 732 B | | 42 852 B, largest 30 708 B |
| LVGL's heap: idle / with test sheet 4 | 2 308 B / 6 128 B | 2 kB / 12 kB | |
| ui_task stack free after the sheets | 4 064 B | 3 816 B | 4 664 B |

What follows from it:

- **Colours**: in the buffer, 7 of 7 swatches hold exactly the word LovyanGFX writes for the
  colour. On the glass the font sheet shows the right colours.
- **Fonts**: LVGL's widths equal LovyanGFX's in 10 of 12 strings. The other two end in "€",
  whose glyph reaches 1 px past its advance in both cuts: LovyanGFX's
  `textWidth()` counts the last glyph's box, LVGL the advance. The glyphs stand at the same
  places; a right-aligned text ending in the euro sign sits 1 px further right. Accepted.
- **Turned images need a copy in memory**: LVGL turns no image it reads row by row from a file
  ("Partially decoded images cannot be transformed"). The wind arrow is loaded with
  `lvp_img_load()` (2.7 kB), as `cache_icon()` does today; everything else draws from the file,
  `LV_CACHE_DEF_SIZE` stays 0 until phase 3 shows whether a cache pays.
- **D9**: `LV_LABEL_LONG_MODE_DOTS` cuts only with a fixed height (one line, as `fit_text()`);
  wrapped text with `lv_label_set_max_lines()` works.
- **D6's open point is solved by what exists**: the filesystem upload on the status page
  (`POST /update`, `littlefs.bin`) writes `/climate.dat`, the CO2 file and the flight map back
  after the image (`clim_save_all()`, `flights_map_put_back()`). The new images go to a display
  that way, never by `pio run -t uploadfs`, which loses the history. The image with both sets
  is 7.6 MB of the 10.1 MB partition (1 908 of 2 528 blocks); the BMPs leave in phase 5.
- **The PC renderer draws what the device draws**: test sheets 1 and 4 on the PC are pixel for
  pixel the device's `/api/screen.bmp` (0 pixels differ outside the clock; on sheet 1 only the
  line that compares with LovyanGFX, which the PC build has not). Sheets 2 and 3 render all
  34 symbols, 24 moon phases, the icons and the turned arrows from `data/` on the PC.
- **DRAM**: 1.4-1.6 kB less at rest than today, of it 1.15 kB static (LVGL's globals 548 B,
  the file driver, the port). While the test sheets ran the largest block fell to 26 612 B
  (LovyanGFX's font reloads for the width comparison, the screenshot handler); without them
  it stays at 31 732 B.
- **The new filesystem image on the 7C** (the user's go, 20 Dec), by the status page's upload
  (`POST /update`): 10 354 688 B in 66 s - the page's trimming of the empty tail saves nothing
  on this image, because mklittlefs spreads the used blocks up to the end of the partition.
  After the restart the 505 hourly climate samples were byte for byte the copy taken before,
  the 288 five-minute ones reloaded, the aircraft map was there, the satellite elements were
  fetched again.
- **Images on the device**: test sheets 2 and 3 are pixel for pixel the PC's (0 pixels
  differ), the turned arrows included. But from the file they are slow: the 34 symbols of
  sheet 2 take 415 ms to render, about 12 ms per 96 x 72 symbol, and building the sheet 108 ms
  (`lv_image_set_src()` opens each file for its header); sheet 3 (32 images from files, 6 from
  memory) 496 ms and 145 ms. LVGL reads row by row through LittleFS.
- **The clock's redraw grows with the images on the screen**: 1.4-2.7 ms on the sheets without
  images, 4.6-5.1 ms with 34 file images, 11.7-12.5 ms on sheet 3, for the same 2 880 px.
  Cause not found yet. Phase 3, on the weather page (about ten images and the 1 Hz boxes):
  measure, then decide between an image cache in PSRAM, `lvp_img_load()` for its images, and
  LVGL's file read cache (`LV_FS_POSIX_CACHE_SIZE`).
- **ui_task's stack**: reading images from files takes it down to 2 808 B free (4 064 B
  without). Phase 3 watches it on the real pages; 1-2 kB more for the task if it falls below
  2 kB.
- **Not done**: the CrowPanel build (`rgb800e_120M_lvgl`) was not built with phase 1 (D15: the
  other boards follow once LovyanGFX's drawing is gone). `make_screens.py` uses `lv_host.py`
  for the manual's figures from phase 6 on.

**Phase 2: toolkit and screens** - done 20 Dec 2026
- Colours and styles; text helpers; page header and "waiting"; icons.
- Screen manager with today's page row, wrap and slides; boot screen; portal screen.

**Phase 2 results, 20 Dec 2026** (7C, `rgb800c_lvgl`, LVGL 9.6.1). What was built:

- `include/lv_paint.h`, `src/lv_paint.cpp`: the painter of D16. The rasterisation is
  LovyanGFX's, step for step (its FreeBSD licence and Adafruit GFX's BSD licence are in the
  file); QR codes through LVGL's bundled qrcodegen, placed as LovyanGFX's `qrcode()` places
  them, its two 408-byte buffers on LVGL's heap.
- `include/lv_ui.h`, `src/lv_ui.cpp`: the toolkit. `lvu_screen()`; `lvu_label()` anchored by
  a datum and placed by LovyanGFX's rules (its width rule, the lead of a first glyph that
  hangs left), `lvu_text()` re-places it for new text and does nothing for the same;
  `lvu_fit()` and `lvu_wrap()` are `fit_text()` and `draw_wrapped()`; `lvu_canvas()` an object
  for a draw event; `lvu_header()` and `lvu_wait()` the page header (strip, position marker
  and line by the painter, two labels) and "waiting"; the boot screen, a screen of four
  centred lines for every message, and the WiFi setup screen with its two QR codes.
- `include/ui_style.h`: the colours (`COL_*`), datums (`DAT_*`) and `page_row()` moved out of
  `draw.h`, so that the LVGL files need no LovyanGFX.
- `src/ui.cpp`: with `UI_LVGL` the boot screen, "loading weather data", the WiFi and update
  messages, the radar message and the setup screen are LVGL screens. `glass_lv()` puts one on
  the glass - rendered into the spare buffer and cut in, or, while it is there already, only
  what changed redrawn and flushed. The pages: `ui_lv_page(page, fn)` hands a page to LVGL;
  `render_page()` then renders its screen into the spare buffer, today's slide moves it in,
  and staying on it a stale page updates its screen and lets `lvp_handler()` redraw only what
  changed. Phase 3 fills that table in. The LovyanGFX versions of the screens take their
  target as a parameter (`msg_lgfx()`, `portal_lgfx()`, `wait_lgfx()`, `radar_msg_lgfx()`,
  `boot_text_lgfx()`), unchanged in what they draw: `rgb800c` builds to 2 161 040 B (+160 B),
  static DRAM unchanged at 129 264 B.
- Test build only: `GET /api/lvtest?cmp=N` draws comparison item N (`include/lv_test_draw.h`,
  12 items) with LovyanGFX into page buffer 0 and with LVGL into page buffer 1;
  `/api/screen.bmp?buf=0|1` reads either; `docs/manual_tools/screens/lv_compare.py` fetches
  both and counts what differs. `?lvpage=N` hands page N to an LVGL test page, `?swipe=l|r|u|d`
  swipes. The PC renderer builds the new files (`lv_host.py cmp N`).

| Item | Pixels that differ | Of them by more than 2 steps | Largest step |
|---|---|---|---|
| 1, 2 page header and "waiting", short and cut reason | 2 279 / 4 356 | 69 / 69 | 3 |
| 3 update message, 6 "loading weather data", 7 radar message | 3 979 / 2 271 / 3 132 | 215 / 187 / 86 | 3 |
| 4 setup screen with two QR codes | 4 059 | 263 | 3 |
| 5 boot screen, six steps | 5 962 | 450 | 3 |
| 8 all 17 line icons at three sizes, the position marker in 7 places | **0** | 0 | 0 |
| 9 lines in all octants, circles and round rectangles r 0-11, triangles flat and degenerate, arcs across 0 degrees, shapes cut at every edge | **0** | 0 | 0 |
| 10 painter text at the nine datums, both fonts | 7 471 | 759 | 3 |
| 11, 12 labels at the nine datums, `draw_wrapped()`, `fit_text()` | 9 608 / 4 596 | 669 / 438 | 3 |

What follows from it:

- **The painter is exact**: icons and shapes come out pixel for pixel as LovyanGFX draws them,
  clipping included. The QR modules are the same too (qrcodegen picks the same mask).
- **Text stands where it stood**: every difference is a glyph's edge, at most 3 of 31 / 63
  steps, from LVGL's 4-bit coverage against the VLW's 8 bits; 360-450 faint edge pixels per
  screen are lit only in LovyanGFX's. Line breaks and cuts of `lvu_wrap()` and `lvu_fit()` are
  `draw_wrapped()`'s and `fit_text()`'s. 8 bpp fonts (D5's fallback) are not needed.
- **LVGL's labels clip in "clip" mode**: `LV_LABEL_LONG_MODE_CLIP` cuts glyphs at the label's
  box (the hook of a "J", the right edge of a "€"). The default mode gives every label an extra
  draw area and cuts only the bottom; the toolkit keeps it.
- **LovyanGFX blanks the box behind its text, LVGL does not**: with `setTextColor(fg, bg)`
  LovyanGFX fills each glyph's cell with `bg`, LVGL draws the glyphs alone. On black, alike;
  where a page writes text over a line, a map or other text, LovyanGFX's text erases what
  lies under its box. Phase 3 finds such places with the page comparison and, where the
  blanking is part of the look, puts a filled box behind the label.
- **The PC renderer draws what the device draws**: items 1, 2 and 8-12 rendered on the PC are
  pixel for pixel the device's buffer 1 (0 pixels differ).
- **A page drawn by LVGL** (the test page on the air page's place): slides in from below and
  out again like any page; a tap marks it stale and redraws the header strip and one label,
  25 600 px in 1.8-1.9 ms, where a LovyanGFX page is drawn whole and pushed (26 ms for the push
  alone).
- **Rendering a whole screen off the glass** (with its 750 kB black background, which the
  LovyanGFX times do not include): text screens 21-31 ms, the shapes 30 ms, the setup screen
  with its two QR codes 79 ms (LovyanGFX 76 ms).
- **Boot**: LVGL is up at 1.31 s; the boot steps, "loading weather data" and the end of the
  start-up as before (DRAM 44 744 B free, largest block 31 732 B at the end of start-up).
- **Memory**: `firmware.bin` 2 464 064 B (+27 kB against phase 1: painter, toolkit,
  qrcodegen, test code); static DRAM 130 768 B (+352 B, of it 224 B the test page's). The
  comparison runs reload LovyanGFX's large font into a page buffer and fetch many
  screenshots; afterwards the largest DRAM block was 20 468 B - test-build behaviour, as in
  phase 1, not of the LVGL screens.
- **LVGL 9.6 API**: `lv_area_intersect()` is not public; `lv_obj_add_flag()` /
  `lv_obj_remove_flag()` are deprecated for `lv_obj_set_hidden()`, `lv_obj_set_clickable()`,
  `lv_obj_set_scrollable()`; style getters want `LV_PART_MAIN`, not 0.
- **Not tested on the glass**: the update notice, the radar message and the setup portal in
  real use (an upload, a radar outage, a display without WiFi credentials). They are the
  message and setup screens of items 3, 4 and 7, shown by the same `glass_lv()` as the boot
  screen. Not built: `rgb800e_120M_lvgl` (D15). The five board variants without LVGL pass
  the syntax check (53 files each, no new warning).

How a page moves to LVGL in phase 3: see D17 - it came out simpler than planned here.

**Phase 3: pages, simplest first** - done 20 Dec 2026
- Air, water level, hourly, climate, radar, aircraft, weather page with its four boxes and the
  1 Hz refresh.
- For each: port, compare with the golden image on the PC, flash the 7C, check.

**Phase 3 results, 20 Dec 2026** (7C, `rgb800c_lvgl`). All seven pages are drawn by LVGL;
the popups and the overlays of the radar page still by LovyanGFX (phase 4). What was built:

- The pages as templates (D17): `page_air.cpp`, `page_elbe.cpp`, `page_hourly.cpp`,
  `page_climate.cpp`, `page_flights.cpp`, `page_radar.cpp`, `page_weather.cpp`, and the
  box symbols the weather page takes from popup modules (`nina_draw_band()`,
  `sky_draw_icon()`, `aurora_draw_icon()`, `outlook_draw_icons()` with their helpers).
  `draw.h`'s page furniture (`draw_page_header()`, `draw_page_waiting()`, `draw_big()`,
  `draw_wrapped()`, `drawWeather()`, `draw_smooth_trace()`) are templates too.
- The painter (D16) gained what the pages use: LovyanGFX's text background (a background
  colour that differs from the text's fills the text's box first - so the blanking of
  phase 2's finding is now the same), `loadFont()` for `FONT_SMALL`/`FONT_LARGE`,
  `pushImage()` for the PNG rows of the flight map (`radar_draw_map()` for either target),
  `blit8()` for the radar frames (8-bit indices through the frame's RGB565 palette, as
  LovyanGFX's palette push; D7's way), `drawImage()` and `drawImageRotated()` (the wind arrow,
  anti-aliased, about the same pivot).
- `lvp_img_cached()` (`lv_assets.cpp`): the pages' images, loaded whole once and kept in
  LVGL's heap - at most 160 kB, the least recently used go first; the slots on the heap too.
  This is phase 1's open decision: a cache, not row by row from the file.
- `ui.cpp`: the pages are handed to LVGL at start-up (`lv_ported[]`, `ui_lv_page()`). A page
  function can answer `LV_PAGE_LGFX`, "LovyanGFX this time": the weather page while one of
  its popups is open. The radar page answers NULL without a frame, and the radar message
  follows as before. The 1 Hz update of the weather page goes through LVGL while LVGL holds
  the glass. The stale banner and the warnings over the radar page are drawn onto the glass
  after LVGL's update, as before.
- Test build: `GET /api/lvtest?cmp=13..19` draws page 0..6 with its live data in both
  libraries; `?lvpage=N` hands page N back to LovyanGFX and again to LVGL; the log names every
  change of library on the glass and times the 1 Hz update both ways.

| Page (live data) | Pixels that differ | Largest step | Render off the glass, LovyanGFX / LVGL |
|---|---|---|---|
| Weather | 11 207 | 4 | 155 ms / **90 ms** (images from the cache, not from files) |
| Radar | 1 525 | 2 | 84 ms / **59 ms** (the frame is pixel for pixel; only the footer's text differs) |
| Hourly (24 h and 48 h) | 3 480 / 3 460 | 3 | 50 ms / 73 ms |
| Climate (all three views) | 7 805-7 887 | 3 | 50 ms / 65 ms |
| Air (today and tomorrow) | 8 302 | 3 | 49 ms / 62 ms |
| Water level (2 days and all) | 6 937 / 6 954 | 3 | 57 ms / 73 ms |
| Aircraft | 2 510 | 3 | 40 ms / 54 ms |

What follows from it:

- **Every page looks as it did**: what differs is the edge of a glyph, 4 bits of coverage
  against 8 - the charts, maps, symbols, the moon and the wind arrow are the same.
- **On the glass**: pages slide in and out between both libraries' pages; taps switch the
  views (pollen today/tomorrow, 48 h, climate views, water level wide, radar pause); the radar
  animates. Opening the info window or the star map hands the weather page to LovyanGFX and
  closing it back to LVGL (logged).
- **The 1 Hz update** of IN and TIME: 22.3-23.0 ms by LVGL (of it 5.9-7.0 ms for the flush of
  72 000 px) against 18.4-18.7 ms by LovyanGFX.
- **ui_task's stack**: 3 564 B free after the first weather page at boot (images loaded into
  the cache inside the draw event), **2 676 B** after drawing every page in both libraries
  (the flight map's PNG decode now runs inside LVGL's draw event). Above phase 1's limit of
  2 kB; phase 4 adds the star map's calculations to the draw event, so it is measured again
  there and the stack grows by 1-2 kB if it falls below.
- **Memory**: LVGL's heap 78.6 kB with all pages built and the images cached; DRAM at the end
  of start-up 44 424 B free, largest block 31 732 B. Static DRAM 130 912 B (+144 B against
  phase 2). `firmware.bin` 2 504 752 B (+41 kB: every page instantiated twice until phase 5).
  `rgb800c` without LVGL: 2 164 112 B (+3 kB), static DRAM unchanged at 129 264 B.
- **Checked besides**: the five board variants without LVGL pass the syntax check (53 files
  each, no new warning); the PC programs of the manual's figures (`make_screens.py`: sky,
  flights, symbols, warning, page) still build.
- **Not tested on the glass**: the warnings over the radar page and its stale banner (none
  came), the warning band of the weather page (no warning), the other boards (D15).

**Phase 4: popups** - done 20 Dec 2026
- Info window (QR code: `LV_USE_QRCODE`), ventilation, aurora, outlook, warning band and window,
  star map.

**Phase 4 results, 20 Dec 2026** (7C, `rgb800c_lvgl`). Everything on the glass is drawn by
LVGL now; LovyanGFX only still drives the panel and draws in the non-LVGL builds. What was
built:

- The popups as templates over the target (D17): `info_ui.cpp`, `vent.cpp`, `aurora_ui.cpp`,
  `outlook_ui.cpp`, `nina_ui.cpp`, `sky.cpp`; `qr_draw()` for the painter (qrcodegen, placed as
  LovyanGFX places it, and skipped when the code is outside the area being redrawn).
- The weather page's LVGL screen: over the five parts one object for the window of a box
  (aurora, ventilation, outlook, info - one at a time, in `draw_page_weather()`'s order) and
  one for the views that take the page's place (star map, warning window), shown as wanted;
  under the latter the five parts are hidden. `LV_PAGE_LGFX` is no longer used by any page.
- The info window's 1 Hz update: two opaque objects over the two blocks `info_values()`
  wipes and fills, drawing those values only. LVGL redraws from the topmost object that
  covers an area, so the update draws nothing of the window or the page beneath.
- The radar page's LVGL screen: frame, the "stale" band and the warnings in full, the latter
  two shown while wanted (for LovyanGFX still drawn onto the glass after the push).
- Test build: a made-up warning for band and window that only the drawing sees (nina.cpp's
  list, MQTT, night mode and the acknowledgements in NVS never do; closing it acknowledges
  nothing): `?nina=band|window|off`; `?radar=stale|alert` toggles the radar page's overlays;
  `?pop=aurora|vent` opens those windows whatever their symbols say. The page comparison
  draws the radar overlays into LovyanGFX's buffer too.
- `sky.cpp`: the list of satellites above the horizon (1.4 kB) moved from a static inside the
  drawing function - which the template would have doubled - to PSRAM, with the star map's
  other tables.

| Window (live data, weather page beneath) | Pixels that differ | Largest step | Page with window, LovyanGFX / LVGL |
|---|---|---|---|
| Info window, with its QR code | 18 257-18 442 | 3 | 206-267 ms / 130-179 ms |
| Aurora | 13 425 | 3 | 210 ms / 142 ms |
| Ventilation | 11 524 | 3 | 223 ms / 145 ms |
| Outlook, the next 24 hours | 8 861 | 3 | 162 ms / 95 ms |
| Star map | 6 410 | 3 | 114 ms / 128 ms |
| Warning band (made-up warning) | 12 273 | 4 | |
| Warning window (made-up warning) | 28 831 | 3 | |
| Radar with the "stale" band / with the warnings | 1 885 / 4 169 | 2 / 3 | 88 / 61 ms, 110 / 84 ms |

What follows from it:

- **Every window looks as it did**: glyph edges only. One comparison of the info window had
  63-step differences in one field - "RAM frei", which changed between the two drawings.
- **On the glass**: windows open and close by taps (the aurora window from its symbol, the
  info window, the star map and its close button, the outlook), the warning window turns
  pages by swipes, and the weather page stays LVGL's throughout (the log names any change).
- **The info window's 1 Hz update**: 78 ms (the two value blocks 30 + 18 ms, the flush of
  240 464 px 18 ms), LovyanGFX up to 61 ms for the values and the push of the strip on top.
  The first attempt took 150-200 ms: LVGL redrew the whole window and the page beneath for
  each block. `lv_event_set_cover_res()` can only weaken a cover answer, never claim cover
  over a transparent object; the blocks are opaque objects now, which LVGL's own cover check
  finds.
- **ui_task's stack**: 2 772 B free after the star map, the warning window with page turns,
  the ventilation window and a comparison, 2 484 B when LovyanGFX's star map was drawn too in
  the same run. Above 2 kB: the stack stays at 8 kB. To watch on the other boards.
- **Memory**: static DRAM 129 504 B (-1 408 B against phase 3: the star map's list), DRAM
  45 752 B free at the end of start-up, largest block 31 732 B. `firmware.bin` 2 538 288 B
  (+33.5 kB). `rgb800c` without LVGL: 2 164 352 B, static DRAM 127 840 B (-1 424 B, the same
  list).
- **Checked besides**: the five board variants pass the syntax check; the PC programs of the
  manual (`make_screens.py`) build; the PC renderer of the LVGL port draws items 1 and 8-11
  pixel for pixel as the device (it needed stand-ins for the VLW arrays, whose addresses
  `loadFont()` compares).
- **Not tested with real data**: an official warning (the made-up one only), a "stale" radar
  and real warnings over it (switched on by hand), the ventilation window opened by its
  symbol (by the test switch). The QR code of the info window is module for module the one
  LovyanGFX drew; not scanned with a phone in this phase.

**Phase 5: panels without LovyanGFX** - done 20 Dec 2026 (the ILI9488 not yet on its glass)
- `esp_lcd` RGB and ILI9488, FT6236 driver; LovyanGFX, VLW fonts and their tools out.

**Phase 5 results, 20 Dec 2026.** LovyanGFX is out of every environment; LVGL draws, ESP-IDF's
`esp_lcd` drives the panels. What was built:

- `include/panel.h` (the panel's interface: bring-up, `panel_push()` of an area of a page
  buffer, `panel_blit()` of a whole one at an offset for the slides, `panel_fill()`,
  `panel_framebuffer()`, backlight, touch) and `src/panel.cpp`, the only file that includes
  a board driver. `lgfx_config.h` is gone.
- `include/panel_rgb.h` (was `lgfx_rgb.h`): the same esp_lcd RGB panel with bounce buffers,
  timings and pin mapping - the rotation by eight stays, because the page buffers keep the
  high byte first - started by `rgb_panel_begin()` instead of LovyanGFX's bus and panel
  classes. The board hooks (expanders, CrowPanel STC, GT911) unchanged.
- `include/panel_ili9488.h` (was `lgfx_ili9488.h`): the ILI9488 on esp_lcd's i80 bus, with
  LovyanGFX's power-up list, inversion, 16-bit colour and the MADCTL of its rotation table
  (0x6C for rotation 1). Pixels go through two 7.5 kB halves of internal DMA RAM in turn, so
  the DMA never reads PSRAM. The FT6236 is a driver of its own on Wire1, with LovyanGFX's
  start-up check (vendor ID, polling mode) and its raw-to-screen mapping for the rotation
  (x = raw y, y = 319 - raw x).
- `ui.cpp`: two page buffers of its own in PSRAM instead of sprites; slides by
  `panel_blit()`; every page, popup and message through LVGL only (the LovyanGFX paths, the
  comparison of phases 2-4 and the page switch of the test build are gone);
  `ui_lv_push()` is `panel_push()`.
- The radar frames are plain PSRAM buffers of palette indices; the PNG decoder writes the
  palette into the frame's `pal[]` only. The pages' and popups' LovyanGFX entry points are
  gone; their drawing stays templates (the manual's PC stand-in instantiates them too).
  The weather page's icons and the wind arrow come from the image cache, their sizes from
  the image headers (no `bmpSize()`, no icon or wind sprites). `lgfx::color565()` became
  `rgb565()` (`ui_style.h`, the same truncation).
- Fonts: `fonts.h` names LVGL's fonts; `src/fonts.cpp` and the VLW arrays are out of the
  firmware. The five VLW headers moved to `tools/fonts/` as the source of
  `tools/vlw_to_lvgl.py`, with the font tools pointed there.
- `platformio.ini`: `lvgl/lvgl@9.6.1` and the LVGL flags (`-DUI_LVGL`, `-DLV_CONF_INCLUDE_SIMPLE`,
  `-DLV_KCONFIG_IGNORE`, `-Iinclude`) in `[common]`; `rgb800c_lvgl` is the 7C with the test
  sheets and switches only; `rgb800e_120M_lvgl` is gone.
- Removed besides: `include/lv_test_draw.h`, `docs/manual_tools/screens/lv_compare.py` (they
  compared with LovyanGFX).

| Environment | `firmware.bin` | Static DRAM | Before phase 5 (LovyanGFX) |
|---|---|---|---|
| `rgb800c_lvgl` (7C, test sheets) | 2 261 312 B | 123 968 B | 2 538 288 B, 129 504 B |
| `rgb800c` / `rgb800c_80` (7C) | 2 246 752 / 2 244 672 B | 123 856 / 123 732 B | 2 164 352 B, 127 840 B |
| `ili9488` | 2 195 568 B | 120 108 B | |
| `rgb800` (5") | 2 243 312 B | 123 668 B | |
| `rgb1024` | 2 283 760 B | 126 132 B | |
| `rgb800e` / `rgb800e_120M` (CrowPanel) | 2 258 144 / 2 262 512 B | 123 668 / 124 280 B | |
| `ili9488_stock` / `rgb800_stock` / `rgb1024_stock` | 2 132 272 / 2 180 160 / 2 220 624 B | 119 820 / 123 356 / 125 820 B | |

On the 7C (`rgb800c_lvgl`, flashed 20 Dec):

| | Phase 5 | Phase 4 |
|---|---|---|
| DRAM free at the end of start-up, largest block | **115 812 B, 73 716 B** | 45 752 B, 31 732 B |
| DRAM after a radar round: free, largest, low-water | **111 848 B, 65 524 B, 94 480 B** | 40 476 B, 26 612 B, 19 160 B |
| DRAM low during a TLS fetch | about 96 kB | about 26 kB |
| Full-screen copy to the glass | 26 ms (29 MB/s) | 26 ms |
| PSRAM free at the PNG decoder line of the boot | 1 681 752 B | 1 402 468 B |
| ui_task stack free after the first page | 3 568 B | 3 500 B |

What follows from it:

- **About 70 kB of internal RAM came back.** The difference arises between the display's
  bring-up and the radar's: there LovyanGFX made the wind arrow's two 90 x 90 sprites in
  internal RAM (32 kB together) and loaded the VLW font tables into three objects, and kept
  its own buffers. TLS handshakes, which need some 15 kB each and had left 19-26 kB at the
  worst, now leave over 90 kB.
- **The code is 277 kB smaller** than phase 4's test build, which carried LovyanGFX and LVGL
  side by side (LovyanGFX's code and the VLW arrays out): 279 kB more PSRAM free at boot on
  the 7C. Against the firmware with LovyanGFX alone the LVGL one is about 82 kB larger
  (`rgb800c` 2 164 352 -> 2 246 752 B).
- **On the glass** (7C): boot screen, all seven pages, slides between them, the info window,
  the star map - drawn as in phase 4; the copy to the glass as fast as LovyanGFX's.
- **Not on the glass yet**: the ILI9488 (its i80 driver, the FT6236 driver and their mapping
  are new code, built only), the 5", the CrowPanel and the 1024 (the same RGB driver as the
  7C, with their own board hooks, unchanged). Phase 6.
- **The manual's PC programs**: the star map, aircraft, symbols and warning programs of
  `make_screens.py` build again against the templates (the stand-in sprite is LvPaint
  there); `page_shot` (weather page, outlook, info window) does not - the weather page needs
  the image cache and LVGL's screen code. Phase 6 moves the figures to `lv_host.py`.
- **The BMPs are still in `data/`**: the firmware reads only the `.bin` now. Moving the BMPs
  out of the filesystem image (sources for `tools/bmp_to_lvgl.py` elsewhere) needs a new
  image on each board, so it goes with phase 6's filesystem uploads.
- All eleven environments build without a warning from the project's own files (the
  CrowPanel at 80 MHz keeps its deliberate `#warning`). `rgb800c_80` failed once on a file
  lock under `managed_components/` (another process held a `.git` file) and built on the
  second run; `ili9488` needed casts to `gpio_num_t` for ESP-IDF 6's i80 configuration.

**Phase 6: all boards, documentation, merge**
- All 8 environments built; hardware test on the 5", 7C, CrowPanel and ILI9488; PSRAM
  bandwidth load test on the CrowPanel and the 5". `rgb1024` only built.
- Radar frame counts measured again per board.
- Manual figures and README pictures made again, `CONTEXT.md`, README, `CLAUDE.md` updated;
  merge into `main`.

**Phase 6 so far, 20 Dec 2026.**

- **The BMPs left the filesystem image.** The 210 BMPs moved to `assets/` (same tree), the
  sources of `tools/bmp_to_lvgl.py assets data`, which writes the `.bin` files into `data/`;
  all 210 match their sources. The other asset tools (`center_icons.py`,
  `make_night_symbols.py`, `make_sun_icons.py`, `scale_assets.py`) point at `assets/`.
  `data/` holds 2.7 MB now (was 6.7 MB): the image uses 796 of its 2 528 blocks.
- **Upload check and old images.** The status page's filesystem upload checks for
  `/weather/symb01.bin` instead of the BMP. An old image (BMPs only) under the new firmware:
  `asset_resolve_dir()` logs it, and the start screen says "NO IMAGES" beside the file
  system. Hence the order of an update from 3.3: firmware first (the old one refuses an
  image without BMPs), then the filesystem image.
- **The manual's PC programs build again, without LovyanGFX.** The stand-in (`mock/ui.h`)
  reads LVGL's `.bin` images as the image cache does and has the painter's `drawImage()` and
  `drawImageRotated()`; `page_shot.cpp` draws the weather page part by part as its LVGL
  objects do (`WEATHER_HOST_TEST` keeps out the LVGL screen, `INFO_HOST_TEST` the info
  window's LVGL objects) and its QR code through LVGL's `qrcodegen`. All 28 figures of
  `make_screens.py` (star map, passes, aircraft, symbols, warning, weather page, outlook,
  info window, OUT boxes) are pixel-identical with those in the manual, except 20 pixels
  of the wind arrow's anti-aliased edge (40 in the OUT boxes figure). `weather_shot`
  (README pictures) builds; `lv_host.py` finds LVGL in any environment.
- **The 7C runs `rgb800c`** (no test sheets): DRAM 116 008 B free at the end of start-up,
  largest block 73 716 B; TLS handshakes leave 96-99 kB; first radar round 11 frames at
  55 ms each, DRAM 112 020 B / largest 61 428 B after it, PSRAM 1.18 MB free with 25 slots;
  ui stack 3 556 B free.
- README (LVGL, image sources, update order, layout) and `CLAUDE.md` updated.
- **The 7C took the new filesystem image** through the status page (6 918 144 B in 45 s):
  the new upload check passed, the climate history came back (516 hourly, 288 five-minute
  samples), the images load from `/pix800`.
- **The ILI9488 on its glass**, 20 Dec (it ran the firmware of 1 Dec until then). Flashed
  over USB, first with its old filesystem (BMPs only): the log names it and the start
  screen says "NO IMAGES". That showed a fault, fixed in `lv_assets.cpp`: the image cache
  looked for every missing image again at each redraw - two LVGL warnings an image a
  second, 616 in the first minute, the whole start-up pushed out of the log ring and the
  ui stack down to 2 488 B; now a missing image is looked for once (26 warnings in all).
  Then the new image through the status page (76 s; climate history kept). Colours,
  orientation, the border, the info window by touch and swiping checked on the glass by
  the user: all right - the i80 driver and the FT6236 driver work.

| ILI9488 | LovyanGFX (firmware of 1 Dec) | LVGL |
|---|---|---|
| Full-screen copy to the glass | 19-20 ms, 15 MB/s | 16 ms, 18 MB/s |
| DRAM free at the end of start-up, largest block | 105 852 B, 65 524 B | 139 660 B, 98 292 B |
| DRAM low in a TLS handshake | about 122 kB | 116-121 kB (with more fetches since 1 Dec) |
| PSRAM free at the PNG decoder line of the boot | 1 877 944 B | 1 010 608 B |
| PSRAM free in steady state | 1.61 MB (`panel_geom.h`) | 739-776 kB at 2-4 min |
| ui_task stack free | - | 3 564 B |

  The PSRAM figures cannot be laid at LVGL's door alone: the code in PSRAM grew by 262 kB
  ("Total PSRAM" 6 488 064 -> 6 225 920) and three weeks of features came between. With
  25 radar frames the largest borrowers (water level 238 kB, aircraft 233 kB) still found
  their PSRAM in the first rounds. First radar round: 18 frames, decode 23 ms a frame
  (the firmware of 1 Dec: 23-24 ms), DRAM 135 664 B / largest 86 004 B, PSRAM 769 536 B
  after it. The downloads waited 3.5-27 s each for the DWD's server - the 7C and the old
  firmware saw the same that day, so it is the server.
- **The 5" (`rgb800`) on its glass**, 20 Dec (it ran the LovyanGFX firmware of 13 Dec, with
  8 radar frames; this board has no indoor sensor). Flashed over USB, the new image through
  the status page (33 s, climate history kept). Colours, the border, the info window by
  touch (GT911) and swiping checked on the glass by the user: all right.

| 5" (8 MB PSRAM, code in PSRAM) | LovyanGFX (13 Dec, 8 frames) | LVGL (7 frames) |
|---|---|---|
| "Total PSRAM" (8 MB less the code's copy) | 6 291 456 B | 6 225 920 B (one 64 kB page less) |
| PSRAM free at the PNG decoder line | 648 416 B | 967 060 B |
| PSRAM free in steady state | 448 024 B at 98 s | 680-714 kB |
| Full-screen copy to the glass | 33 / 36 / 39 ms, 20 MB/s | 33 / 38 / 39 ms, 20 MB/s |
| DRAM free at the end of start-up, largest block | 71 684 B, 31 732 B | 120 812 B, 77 812 B |
| DRAM low in a TLS handshake | - | 99.6-105 kB |
| Radar decode a frame | 61 ms | 61 ms (92 once) |
| ui_task stack free | 5 152 B | 3 552 B |

  **The radar stays at 7 frames.** The LVGL firmware is not smaller than the LovyanGFX one
  but 82 kB larger, so its copy in PSRAM takes one 64 kB page more: 8 frames would leave
  65 kB less than in the firmware of 13 Dec, which was already too tight on 17 Dec. With 7
  the water level (244 kB) and the aircraft (236 kB) found their PSRAM.
- **The CrowPanel (`rgb800e_120M`) on its glass**, 20 Dec (it ran 3.3 with LovyanGFX of
  17 Dec, 7 frames). Flashed over USB, the new image through the status page (21 s). Pixel
  clock and refill unchanged: "pclk 17 MHz, total 872 x 500 -> ~40 Hz", "RGB refill: 32618
  kB/s of PSRAM reads needed, 37000 allowed".
  **Load test** as on 17 Dec: 5 min of two endless `/api/radar.bmp` downloads (126 x
  1.15 MB, 138 MB, 2.1-2.4 s each) and `/api/status` every 2 s (63), with a radar round,
  the radar animation, page changes and the info window by the user - the whole picture
  steady (user), no error of the PSRAM self-test (it logs a bad word at once; 14 checks).

| CrowPanel | LovyanGFX (3.3, 17 Dec) | LVGL |
|---|---|---|
| "Total PSRAM" | 6 304 232 B | 6 229 196 B |
| PSRAM free at the PNG decoder line | 1 044 444 B | 968 432 B |
| Full-screen copy to the glass | 25 / 27 / 27 ms | 24 / 26 / 27 ms |
| DRAM free at the end of start-up, largest block | 66 528 B, 31 732 B | 114 604 B, 73 716 B |
| DRAM low in a TLS handshake | - | 90.9-96 kB |
| Radar decode a frame | - | 54-55 ms |
| ui_task stack free | 5 184 B | 3 552-3 612 B |

  PSRAM in steady state on the aircraft page: 374-397 kB free (the 5" on the weather page:
  680-714 kB); the water level and the aircraft (234-244 kB each) found theirs. A new log
  line after the stack headroom shows the lowest PSRAM since boot and LVGL's share: at 7 s
  476 764 B free, lowest 426 580 B, LVGL 63 kB of which 53 kB images - LVGL is not the
  large user. **After 10 min: 387 708 B free, lowest 156 500 B, LVGL 93 kB of which 80 kB
  images** (ui stack 2 956 B, net 3 892 B free). Nothing failed, but that is the margin of
  17 Dec (147 kB lowest with 8 frames, when the water level and the aircraft found no
  PSRAM), and the image cache may grow to 160 kB. The CrowPanel had 250-300 kB less PSRAM
  than the 5" with LovyanGFX too: the 120 MHz PSRAM check (`psram_watch.h`) keeps a
  256 kB block in PSRAM for good - nothing on the 16 MB 7C, a lot on an 8 MB board.
- **The CrowPanel's PSRAM margin, decided by the user (A and C of three):** the running
  check's block on the CrowPanel 256 -> 128 kB (`psram_watch.h`; still twice the data
  cache) and 6 radar frames on the CrowPanel at 120 MHz (`panel_geom.h`; 25 min of nowcast;
  the 80 MHz fallback `rgb800e` has no check and keeps 7). Not chosen: capping the image
  cache at 96 kB on the 8 MB boards. Flashed 22:30: "radar store: 6 of 6 frames", "running
  check every 30 s on 128 kB", PSRAM 969 448 B free at 9.7 s (was 476 764 B). **After
  10 min: 966 672 B free, lowest 735 576 B** (was 156 500 B), LVGL 91 kB of which 80 kB
  images; 20 checks of the PSRAM, 0 errors; ui stack 3 252 B, net 5 356 B free.
- Merged into `main` on 21 Dec 2026 (`126d9fd`), branch `LVGL` deleted. Still open: the manuals
  (3.3) say 30 minutes of radar for the CrowPanel.

**Phase 7 (later): the CrowPanel Advanced 7" ESP32-P4** - see section 9.

## 6. Risks

| Risk | Why | What helps |
|---|---|---|
| PSRAM on the code-in-PSRAM boards | LVGL adds an estimated 200-350 kB of code and rodata; LovyanGFX's ~115 kB and the VLW fonts go | measured in phase 0; may cost one radar frame on the 5", CrowPanel and 1024 |
| Panel stability | LVGL's blending reads and writes PSRAM in other patterns; the CrowPanel already runs at 88 % of its allowance | D3 keeps the traffic of today; load test in phases 0 and 6 |
| Speed at `-Os` | the software renderer suffers like PNGdec did (3.1x) | D13; partial redraws instead of full pages |
| DRAM | LVGL's globals, a larger ui_task stack | D2; measured in phase 0 |
| Look | fonts rasterised by another tool, anti-aliased lines | golden-image compare; accept small differences |
| Manuals | 51 / 49 pages built from figure cuts of today's screens | phase 6 makes new figures with the LVGL host renderer |
| Size of the work | about 7 100 lines of UI code | page by page (D15), each step flashable |

## 7. Decisions

All taken on 19 Dec 2026, see the top: the look stays, LovyanGFX goes completely, test boards
5" / 7C / CrowPanel / ILI9488, images in LVGL's format, page by page.

The question D6 left open - how the climate history survives the new images - is answered
by the web upload that exists (phase 1 results).

## 8. Rough size of the work

| Phase | Size |
|---|---|
| 0 Spike | small: one test screen, measurements |
| 1 Infrastructure | medium |
| 2 Toolkit and screens | medium |
| 3 Pages | large: about 2 200 lines of page code |
| 4 Popups | large: about 2 700 lines, the star map alone 800 |
| 5 Panels | medium, mostly testing |
| 6 Boards and documentation | medium; the manual figures are the larger part |
| 7 ESP32-P4 board (later) | medium to large: new chip, new panel bus, Wi-Fi through a second chip |

## 9. Later: CrowPanel Advanced 7" with ESP32-P4

**Planned in detail on 21 Dec 2026: [P4_PORT_PLAN.md](P4_PORT_PLAN.md).** What follows is the state of
19 Dec; the new plan has the panel IC (EK79007), the flash size (16 MB), the pins, and corrects one
point below: the C6's firmware can be updated from the P4.

The user wants to use this board later (19 Dec 2026). Known so far, from Elecrow's wiki (read
through a summary, pins not checked against the schematic) and CNX Software:

| | Value |
|---|---|
| Chip | ESP32-P4NRW32: two RISC-V cores at up to 400 MHz, 32 MB PSRAM in the package; flash size not stated |
| Panel | 7" IPS, 1024 x 600, MIPI DSI; the panel's driver IC is not named |
| Touch | GT911 on I2C (SDA IO45, SCL IO46, INT IO42, RESET IO40 - the wiki lists IO40 for a DSI lane too, so check) |
| Backlight | IO29 (power) and IO31 (enable, PWM) |
| Wi-Fi / BLE | an ESP32-C6 beside the P4, over 4-bit SDIO from board V1.1; its firmware comes from the factory and cannot be reprogrammed from the P4 |
| Board versions | V1.1-V1.3; V2.0 has the P4 chip revision 3.2, other audio chips and an RTC |

What that means for the port, and what phases 1-5 therefore do:

- **Only possible without LovyanGFX.** The panel is MIPI DSI: it needs `esp_lcd`'s DPI panel
  (`esp_lcd_new_panel_dpi()`) and the init sequence of its driver IC. Phase 5's `esp_lcd`
  backends are the place for it: the display layer of phase 1 is written against "a
  framebuffer from `esp_lcd` plus a flush", not against the S3's RGB bus.
- **The 1024 x 600 layout exists already** (`PANEL_RGB1024`: fonts 26 / 44 px, `pix1024`
  artwork). The P4 board would be the first 1024 x 600 board on hardware, since the `rgb1024`
  board is not available. The geometry has to be selectable apart from the bus: 1024 x 600
  over RGB (S3) or over DSI (P4).
- **Memory is no constraint there**: 32 MB of PSRAM and much more internal SRAM than the S3.
  Two DPI framebuffers and LVGL rendering straight into them, synchronised to VSYNC, become
  possible (tear-free), and LVGL's draw unit for the P4's 2D accelerator (PPA) can take fills,
  blends and copies off the CPU. Measure, as in phase 0.
- **S3-only code stays behind target guards**: the RGB bus and its bounce buffers, the PSRAM
  bandwidth budget, code in PSRAM (`PANEL_CODE_IN_PSRAM`), PNGdec's S3 SIMD source and the
  `dsps_fft2r_platform.h` shim, anything that touches S3 registers. Phase 1-5 code goes
  through `CONFIG_IDF_TARGET_ESP32S3` / `CONFIG_IDF_TARGET_ESP32P4`, not through assumptions.
- **Wi-Fi goes through the C6** (ESP-Hosted / `esp_wifi_remote`): Arduino's `WiFi` works on
  top of it, but every direct `esp_wifi_*` call of this firmware (power save, scans for the
  position, MAC address, RSSI) has to be checked, and the host library has to match the
  C6 firmware Elecrow ships, which cannot be changed from the P4.
- **Build environment**: a new one, for example `dsi1024e` with `-DPANEL_DSI1024
  -DBOARD_CROWPANEL_P4_7`, on the same pioarduino platform (it supports the P4), its own
  `custom_sdkconfig` (P4 chip revision, PSRAM, flash) and partition table. It gets its own
  ESP-IDF build like every other `custom_sdkconfig`.
- **To find out when the board is there**: board version and chip revision (V2.0 has revision
  3.2, which needs the matching ESP-IDF setting), flash size, the panel's driver IC and its
  init sequence (Elecrow's examples), the C6 firmware version, the pins of the I2C sensors.

Sources: [Elecrow wiki](https://www.elecrow.com/wiki/CrowPanel_Advanced_7inch_ESP32-P4_HMI_AI_Display_1024x600_IPS_Touch_Screen_with_WiFi6_Compatible_with_ArduinoLVGL.html),
[CNX Software](https://www.cnx-software.com/2025/10/26/crowpanel-advance-7-inch-esp32-p4-hmi-display-supports-zigbee-lora-and-2-4ghz-radio-modules/).

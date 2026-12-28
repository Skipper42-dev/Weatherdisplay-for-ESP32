# Manual tools

The two user manuals in `docs/` – `Wetterdisplay_Bedienungsanleitung.pdf` (German) and
`WeatherDisplay_UserManual.pdf` (English) – are set from their texts again since version 3.4:

```
python make_manual.py de        writes docs/Wetterdisplay_Bedienungsanleitung.pdf
python make_manual.py en        writes docs/WeatherDisplay_UserManual.pdf
python make_manual.py de x.pdf  writes x.pdf instead, to look at it first
```

From 2.0 to 3.3 there was no generator: every version patched the PDF before it (the scripts
are kept, see the history below). For 3.4 both PDFs were taken apart into their texts and
figures and arranged anew, one place per page of the display.

## What is here

| File | Purpose |
|---|---|
| `texts_de.py`, `texts_en.py` | **the manual**: `META` (title, version, date, footer) and `DOC`, the list of its blocks in order. Both languages have the same blocks in the same order |
| `book.py` | the blocks (`H1`, `H2`, `H3`, `P`, `LINES`, `LEG`, `STEPS`, `TAB`, `IMG`, `FIG`, `FIGS`, `CODE`, `BOX`, `WARN`, `BREAK`; its docstring says what each one does), `example()` for the text of a guest file, numbering, references, contents with links and PDF bookmarks, pages and footer |
| `make_manual.py` | builds one language |
| `kit.py` | the manual's look in ReportLab: fonts, colours, body text, legends, tables, boxes, numbered markers (and the PyMuPDF helpers the patch scripts used) |
| `figs/de/`, `figs/en/` | the figures. `p<page>_<n>.pdf` are the figures of the 3.3 manual cut out with their orange numbers (a picture in a table cell is one too), named after the page they were on in 3.3; a new figure is a `name.png`, most of them made by `screens/make_screens.py` |
| `fonts.py` | finds the Carlito font on Linux and Windows, and for code Consolas or DejaVu Sans Mono |
| `sheets.py` | puts pages of a PDF side by side in one picture, to check the result |
| `screens/` | makes figures from the project's own code: `make_screens.py` compiles `src/sky.cpp`, `src/page_flights.cpp` and `src/nina_ui.cpp` with what they need for the PC (stand-ins for Arduino and LovyanGFX in `mock/`) and photographs cards of `web/index.html` in a headless browser, all with made-up data (the aircraft: `aircraft_example.json`, one of each of the four symbols among them; the map under them, `map_dwd_800x480.png`, is a real one, © Deutscher Wetterdienst; the official warning: `warning_example.json`). `wx_shot.cpp` with `lv_host.py` draws the weather page and all its windows with the firmware's page code and LVGL (`python lv_host.py weather DIR --panel RGB800`, 25 made-up kinds of weather; Kp values from `kp_example.json`); `make_screens.py` takes the manual's figures from it. `symbols_shot.cpp` draws the four aircraft symbols. `pages_shot.cpp` with `lv_host.py` draws the other pages with the firmware's LVGL. Names as arguments make only those figures; they go to `figs/<lang>/<name>.png`, without arguments all of them, also those no manual uses |
| `screens/guest_test.cpp`, `guest_sky.cpp`, `guest_layers.cpp` | the PC programs of `tools/guest_sim/`; the figures with guests come from them too |
| `../../guests/` | the collection of guests that do not come with the display; four of them are four of the six guests explained in appendix A; the other two, `ducks` and `stork`, come with the display (`data/guests/`). The manual prints these very files, so the printed code is the tested one |
| `readme_pics.py` | makes the pictures of the project's `README.en.md` (`docs/images/`) and `README.md` (German, `docs/images/de/`) from the pictures inside `figs/` and from `screens/`, without the orange numbers; run it again when a figure has changed |
| `patch.py`, `dumpmk.py`, `vlw.py`, `v2.6/` – `v3.3/` | the patch scripts of 2.6 to 3.3 and their helpers; history, not needed for the next version |

## Making the next version

1. Change `texts_de.py` and `texts_en.py`: the text, and in `META` the version and the date.
   Add a row to the revision history (the last table before the appendix) in both. A heading is referred to by its
   key in braces – `(Kapitel {radar})` – and the number is put in when the manual is built, so
   moving or adding a section needs no other change. An appendix is `H1(key, text, appendix=True)`
   after all chapters: A, B, … with sections A.1, …. Text between backquotes is set in the code
   font and taken as it is.
2. Where a page is described: the weather page and what opens from it in chapter 4, the other
   six pages in chapter 5, one section each, every one ending with its settings on the status
   page ("Einstellungen") and where its data come from ("Woher die Daten kommen"). Keep it that
   way: what belongs to a page goes into its section, not into chapter 6.
3. A new or changed figure: make it with `screens/make_screens.py` (or by hand) and put it into
   `figs/de/` and `figs/en/` as `name.png`, then `FIG("name", width=...)` in the texts. Width in
   points; the text column is 481.9 wide.
4. An example of the appendix was changed: `tools/guest_sim/check.py` plays it in the
   display's code and the browser's. Lines up to 104 characters fit. Then its figure (`ex_…`) anew.
5. Build both into a scratch file first (`python make_manual.py de x.pdf`), look at the pages
   with `sheets.py`, then build them into `docs/`. Run `readme_pics.py` when a figure the README
   uses has changed.

`FW_VERSION` in `include/app.h` carries the same version number as the manuals.

Needs Python 3 with ReportLab, PyMuPDF and Pillow, and the Carlito font (Linux:
`fonts-crosextra-carlito`, Windows: from Google Fonts). `screens/` also needs a C++ compiler
(`g++` in the PATH or MSYS2 in `C:\msys64`), Edge or Chrome, numpy and OpenCV.

## History

| Version | Made by |
|---|---|
| 2.0 | the original generator (lost) |
| 2.1 – 2.5 | one patch script per version (airing advice and water level, aurora and star map, sun and moon symbols, OTA of the symbols, the IN/OUT boxes); removed on 29 Nov 2026 – their results are in the PDFs, and the scripts are in the project archives up to 2026-11-29 |
| 2.6 | `v2.6/build26.py` |
| 2.7 | `v2.7/build27.py`: keys and passwords, visible ISS passes, changing the WiFi (3 Dec 2026) |
| 2.8 | `v2.8/build28.py`: the aircraft page (4 Dec 2026) |
| 2.9 | `v2.9/build29.py`: official warnings, choice of pages (4 Dec 2026) |
| 3.0 | `v3.0/build30.py`: getting the OpenWeather and Google keys with limits on the calls, the four aircraft symbols, routes from hexdb.io (8 Dec 2026) |
| 3.1 | `v3.1/build31.py`: getting the FlightAware key, airliners told by their type, the larger log (12 Dec 2026) |
| 3.2 | `v3.2/build32.py`: umbrella and frost in the OUT box, the window with the next 24 hours, new pictures of the weather page (12 Dec 2026) |
| 3.3 | `v3.3/build33.py`: the info window of the TIME box (14 Dec 2026) |
| 3.4 | `make_manual.py` from `texts_de.py` / `texts_en.py`: both manuals set anew, one place per page of the display with its settings and data sources (17 Dec 2026) |
| 3.5 | the same way: the CrowPanel with ESP32-P4, the info window as it is since 21 Dec, the radar film's length per board, the order of an update from before the LVGL port (23 Dec 2026). Nine figures drawn anew as PNG: `info`, `weather_co2`, `inbox`, `moonbox`, `air`, `air_tomorrow`, `set`, `warning` by `make_screens.py`; `overview` is the old picture with the new page Air & pollen set into it by hand |
| 3.6 | the same way: night mode without the tap that darkened the screen, WiFi drops in the help table (25 Dec 2026). Figure `night` drawn anew by `make_screens.py` |
| 3.7 | the same way: the new weather page and everything that opens from it, the address in the info window (25 Dec 2026). Figures by `make_screens.py`: new `weather`, `weather_plain`, `weather_night`, `weather_small`, `inside`, `outside`, `moon`, `vent`, `outlook`, `outlook_day`, `outlook_ice`, `aurora`; drawn anew `info`, `overview`, `warning`. They replace `p1_1`, `p10_1`, `p18_1`, `p20_2`, `p27_6`, `p29_1` to `p29_3`, `inbox`, `moonbox` and `weather_co2` |
| 3.8 | the same way: the weather painted behind the arc with its two settings, the outdoor humidity, 25 minutes of radar film on the Waveshare 5" and 7" (25 Dec 2026). Figures by `make_screens.py`: new `skies`; drawn anew `weather`, `weather_plain`, `weather_night`, `weather_small`, `inside`, `outside`, `overview`, `warning`, `set`. Pictures with a sky keep all their colours (`WITH_SKY`), so the PDFs are 7 MB instead of 5 |
| 3.9 | the same way: guests in the sky (section 4.8), appendix A on writing them, the 7C with the weather sky (27 Dec 2026). New blocks `CODE` and appendix. Figures by `make_screens.py`: new `guests`, `guest_card`, `guest_axes`, `guest_elements`, `guest_editor`, the six `ex_…` and `wifi`, which replaces `p35_1`; drawn anew `info` and `maint` |

# Weatherdisplay for ESP32

[Deutsch](README.md) · **English**

Oh great, what feels like the 543rd weather station on GitHub. But why? Well, two years ago I started experimenting with
an ESP32-S3 and a small 3.5" TFT display. A weather station with an internal sensor seemed quite a fitting thing to try
out, so I got to work. Every line of the source code was written by hand over many evenings, and after a while I was very
happy with it. The display ran for many months, until I had the idea of improving the basic framework with the help of
Claude Code. Well, those experiments got "slightly" out of hand... 😉

In my opinion the project has by now reached a state and a quality that could be interesting for other people. That is why
I have decided to make it public. I would be glad to hear your suggestions and criticism (and praise too, of
course... 😉).

The project is free for private use, but anyone who wants to use it commercially needs my permission. In any case, I wish
you a lot of fun with it and am curious to see what you make of it 🙂

If you like, you can [buy me a coffee](https://buymeacoffee.com/skipper42) ☕ It is entirely voluntary!

I would also be happy to hear about your projects or to add your new guests to the repository. I am looking forward to
it!

**A weather display for touch panels with ESP32-S3 and ESP32-P4**, one firmware for eight displays: six with an ESP32-S3,
two with an ESP32-P4.

| Displays | Resolution |
|---|---|
| Waveshare ESP32-S3-Touch-LCD-5, -7 and -7C | 800 × 480 |
| Elecrow CrowPanel Advance 7" with ESP32-S3 (`rgb800e`) | 800 × 480 |
| Elecrow CrowPanel Advanced 7" and 9" with ESP32-P4 | 1024 × 600 |
| Waveshare ESP32-S3-Touch-LCD-5B | 1024 × 600 |
| Own build: ESP32-S3 with an ILI9488 panel | 480 × 320 |

More about them under [Boards](#boards).

**The indoor climate needs a sensor:** connect a **BME280** or an **SCD4x** (SCD40, SCD41 or SCD43) over I2C. The display finds
it by itself at start-up.

| Sensor | Measures in the room |
|---|---|
| BME280 | temperature, humidity, air pressure |
| SCD4x | temperature, humidity, **CO2** |

Everything else works without a sensor too, only the indoor values then stay empty. Pins and addresses are under
[Connecting a sensor](#connecting-a-sensor).

- **Seven touch pages**: weather, rain radar with nowcast, hourly forecast, water level of the
  Elbe, aircraft in the area, indoor climate with CO2, air quality and pollen
- **More on the weather page**: umbrella and frost advice, airing advice, aurora outlook, a star map
  with the next visible ISS passes, official civil protection warnings (NINA) as a red band
- **A living sky** behind the clock on the Waveshare displays with 800 × 480 and on both CrowPanels: the weather of the
  moment, and now and then one of 51 guests, from gulls and a glider to a snowman after his hat
- **Status page in the browser**: live values, all settings, updates, log; German and English like
  the display
- **Interfaces**: MQTT with Home Assistant discovery, the display in the browser to look at and to operate, e.g. in a
  dashboard, JSON, Prometheus
- Night mode, keys stored encrypted, HTTPS with certificate check

User manuals (PDF): [English](docs/WeatherDisplay_UserManual.pdf),
[Deutsch](docs/Wetterdisplay_Bedienungsanleitung.pdf). They describe every page, every setting and how
to get the keys; this file is the overview and describes building and
installing.

**Install without compiling:** the [installation page](https://skipper42-dev.github.io/Weatherdisplay-for-ESP32/?lang=en) puts the finished firmware on a new board from the browser,
over USB.

**Contents**

- **What it does:** [Screenshots](#screenshots) · [Pages](#pages) · [Guests in the sky](#guests-in-the-sky)
- **Setting it up:** [Boards](#boards) · [First install](#first-install) · [Compile it yourself](#compile-it-yourself) · [Keys and passwords](#keys-and-passwords) · [Updates](#updates)
- **Looking things up:** [Status page and interfaces](#status-page-and-interfaces) · [Data sources](#data-sources) · [PSRAM at 80 or 120 MHz](#psram-at-80-or-120-mhz) · [Development](#development) · [Documentation](#documentation) · [Licence and origin](#licence-and-origin)

## Screenshots

<p align="center">
  <img src="docs/images/weather.png" width="620" alt="Weather page: the arc of the day with clock and date and the weather of the moment behind it, the values outside and inside, four days of forecast with wind and rain, and the moon with the symbols of star map and aurora"><br>
  <em>The weather page, where the display starts. Swipe for the others.</em>
</p>

<div align="center">
<table>
  <tr>
    <td width="50%" align="center"><img src="docs/images/radar.png" width="400" alt="Rain radar around Hamburg with a red weather warning"><br>
      <b>Rain radar</b> with nowcast, weather warnings and the rain of the next hour</td>
    <td width="50%" align="center"><img src="docs/images/hourly.png" width="400" alt="Temperature curve and rain bars over 48 hours"><br>
      <b>Hourly forecast</b> for 24 or 48 hours</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/elbe.png" width="400" alt="Tide curve of the Elbe with the storm surge levels"><br>
      <b>Water level</b> of the Elbe with tides and storm surge levels</td>
    <td width="50%" align="center"><img src="docs/images/aircraft.png" width="400" alt="Map with aircraft symbols and the details of one aircraft"><br>
      <b>Aircraft</b> in the area; a tap shows type, route and height</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/climate.png" width="400" alt="Curves of temperature, humidity, CO2 and pressure"><br>
      <b>Indoor climate</b> with CO2, over 24 hours, 7 days or a year</td>
    <td width="50%" align="center"><img src="docs/images/air.png" width="400" alt="Air quality index and pollen bars"><br>
      <b>Air quality and pollen</b>, today and tomorrow</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/umbrella.png" width="400" alt="Outside temperature and humidity with the wind rose beside them and, below, a yellow, closed umbrella with the words Rain from 17:00"><br>
      <b>Outside</b>: take an umbrella along, rain from 17:00</td>
    <td width="50%" align="center"><img src="docs/images/outlook.png" width="400" alt="Window with the next 24 hours: temperature curve, rain bars and a strip of dry and wet hours"><br>
      <b>The next 24 hours</b>, opened with a tap on Outside</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/symbols.png" width="400" alt="A day of the forecast and the moon with a star symbol on its left and an aurora symbol on its right"><br>
      <b>A day and the moon</b>, with the symbols for star map and aurora</td>
    <td width="50%" align="center"><img src="docs/images/aurora.png" width="400" alt="Aurora window with Kp values, dark hours, clouds and the Kp forecast as bars"><br>
      <b>Aurora outlook</b>: Kp index, dark hours and clouds</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/stars.png" width="400" alt="Star map with the path of an ISS pass"><br>
      <b>Star map</b> with planets, satellites and the next visible ISS passes</td>
    <td width="50%" align="center"><img src="docs/images/warning.png" width="400" alt="Text of an official warning with advice"><br>
      <b>Civil protection warning</b>, opened with a tap on the red band</td>
  </tr>
</table>
</div>

<p align="center">
  <img src="docs/images/guests.webp" width="820" alt="Nine pictures of the sky behind the clock, by day, by night, in rain, snow and fog, each with another guest"><br>
  <em>Nine of the 51 guests: hot-air balloon, Airbus Beluga, badger with a propeller hat · fire-breathing dragon, camel caravan,
  cat and mouse · child in a yellow raincoat, snowman after his hat, ghost ship</em>
</p>

All with example data, in the display's English. Maps and radar: © Deutscher Wetterdienst.

## Pages

Swiping left and right goes round weather, rain radar, hourly, water level and aircraft; from the
weather page, down leads to the indoor climate and up to air and pollen. Every page but the weather
page can be switched off on the status page: it is then skipped, and what only it needs is not
fetched.

| Page | Shows | A tap |
|---|---|---|
| Weather | the day's arc with clock and date, outside, inside, four days, sun and moon | opens a window, see below |
| Rain radar | measured rain and nowcast as a film in 5-minute steps, official weather warning, rain of the next hour | stops the film; on the warning: its text |
| Hourly | temperature, precipitation and its probability | 24 or 48 hours |
| Water level | Elbe at St. Pauli, measured and forecast, tides, storm surge class; any other BSH gauge by its id | two days or the whole forecast |
| Aircraft | the aircraft around the display, symbol by type, colour by altitude | details with airline and route |
| Indoor climate | temperature, humidity, pressure, dew point, CO2, airing advice | 24 hours, 7 days or a year |
| Air and pollen | air quality index, pollutants, pollen of eight species | today or tomorrow |

What a tap opens on the weather page:

| Tap on | Opens |
|---|---|
| the arc (small panel: the clock) | info window: versions, memory, network, age of the data, QR code to the status page |
| Outside | the next 24 hours: when it rains, how the night gets |
| Inside | the airing advice, while its window symbol shows |
| the last column, or the moon on the arc | star map |
| the right half of the last column, while the aurora symbol shows | aurora outlook; the symbol appears when Kp 5 or more is expected for the night |
| the red band | the text of the civil protection warning |

Umbrella, frost and slippery roads are worked out from the forecast. In a test over eleven years of
Hamburg weather the triangle found only 3 to 4 in 10 days with glaze, so **no triangle is no
all-clear**. The civil protection warnings are a convenience too, not a warning device: without
WiFi or power the display shows nothing.

The indoor values come from an SCD4x or BME280 on the board's I2C bus ([Connecting a sensor](#connecting-a-sensor)).
Without one they stay empty.

## Guests in the sky

Every few minutes something small passes the sky behind the clock. Which guest may come depends on the sky,
temperature, wind, hour and season, and some keep to their days:

| When | For example |
|---|---|
| by day | gulls (one steals a fish roll), buzzard, glider, Airbus Beluga, dog, squirrel, a stork from March to August |
| by night | owl, bats, meteor, planets with their names, fire-breathing dragon, a raccoon at the dustbin when it is overcast, sheep to count from 11 pm |
| in rain, snow and fog | child in a yellow raincoat, frog, hedgehog, a submarine and a dolphin with her calf when it pours, Noah's Ark in a downpour · snowman, snow plough · stag, ghost ship |
| in a gale, in frost, in the heat | flying umbrella, laundry, a cow from wind force 9 · ice skater, polar bear fishing · camel caravan, flamingo swim ring |
| on some days | Easter bunny, sheep in woolly jumpers in the cold spell of June, witch at Halloween, sleigh on Christmas Eve, fireworks at New Year |

The section "Guests in the sky" of the status page sets how often one comes (off, rarely, normal, often), lists all of them with
the reason why one does not come now, shows any of them at once and switches them off one by one.

Four guests are part of the firmware; the other 47 are small JSON files without program code. New ones can be
written and loaded without a new firmware and without a restart: [docs/GUEST_FILES.md](docs/GUEST_FILES.md), or appendix A of the
manuals with pictures and examples.

Seven guests were added on 30 December 2026: Noah's Ark, dolphin, polar bear, cow, fish roll, counting sheep and sheep in woolly
jumpers. The zip of version 3.12 does not have them yet. If your display runs 3.12, the new filesystem is enough:
[littlefs.bin](https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/download/v3.12/littlefs.bin),
installed as described under [Updates](#updates).

**More guests** to download are in [guests/](guests/README.en.md), with pictures, and a page to
[see guests on the PC](guests/README.en.md#seeing-one-on-the-pc) and write them. That is also the place for one you have written
yourself: the page says how to send it.

## Boards

| Environment | Board | Panel | Memory | Radar film |
|---|---|---|---|---|
| `ili9488` | own build, ILI9488 + FT6236 | 480 × 320, 8-bit i80 | N16R8 | 25 frames, 2 h |
| `rgb800` | Waveshare ESP32-S3-Touch-LCD-5 and -7 (not the -7C) | 800 × 480 RGB | N16R8 | 6 frames, 25 min |
| `rgb800c` (default) | Waveshare ESP32-S3-Touch-LCD-7C(-BOX) | 800 × 480 RGB | N32R16V, 120 MHz | 25 frames, 2 h |
| `rgb800e_120M` | Elecrow CrowPanel Advance 7.0" HMI, ESP32-S3, V1.3–V1.5 | 800 × 480 RGB | N16R8, 120 MHz | 5 frames, 20 min |
| `rgb1024` | Waveshare ESP32-S3-Touch-LCD-5B | 1024 × 600 RGB | N16R8 | 2 frames, 5 min |
| `dsi1024p4_v1` | Elecrow CrowPanel Advanced 7" and 9", ESP32-P4, V1.1–V1.3 | 1024 × 600 MIPI DSI | 16 MB flash, 32 MB PSRAM | 13 frames, 1 h |
| `dsi1024p4` | the same, V2.0 – not yet tried on a board | 1024 × 600 MIPI DSI | as above | 13 frames, 1 h |

The two ESP32-P4 builds are for different chip revisions; the firmware of one does not start on the
other ([docs/P4_PORT_PLAN.md](docs/P4_PORT_PLAN.md)). The 7" with board V1.3 and the 9" with board V1.2
have been tried. What the 120 MHz in the table mean is described under
[PSRAM at 80 or 120 MHz](#psram-at-80-or-120-mhz).

On the status page, in the log and in the zip of a release `rgb800e_120M` is called `rgb800e` for short.

The weather painted behind the arc of the sun is on `rgb800`, `rgb800c`, `rgb800e_120M` and the ESP32-P4 only, and with it the
[guests in the sky](#guests-in-the-sky). The CrowPanel with ESP32-S3 has both from version 3.12 on; up to 3.11 it had 6 radar
frames and no sky. The 480 × 320 panel has a layout of its own for the weather page, without the arc.

<details>
<summary>Other environments, from the same source</summary>

| Environment | What it is |
|---|---|
| `ili9488_stock`, `rgb800_stock`, `rgb1024_stock` | the stock `espressif32` platform with precompiled ESP-IDF, code in flash |
| `rgb800c_80` | the 7C with PSRAM and flash at 80 MHz, a fallback |
| `rgb800e` | the CrowPanel (ESP32-S3) at 80 MHz; builds with a warning, because its panel needs more PSRAM throughput than 80 MHz has been shown to carry. Without sky and guests, but with 7 radar frames |
| `rgb800c_lvgl` | the 7C with test sheets and remote control for development (`/api/lvtest`) |
| `dsi1024p4_v1_c6` | no display: updates the radio chip of the ESP32-P4 board (`tools/c6_update.cpp`) |

</details>

### Connecting a sensor

A BME280 or SCD4x goes on the board's I2C bus with 3.3 V, GND, SDA and SCL:

| Environment | SDA | SCL |
|---|---|---|
| `ili9488` | GPIO 41 | GPIO 42 |
| `rgb800`, `rgb1024` | GPIO 8 | GPIO 9 |
| `rgb800c` | GPIO 47 | GPIO 48 |
| `rgb800e_120M` (socket I2C-OUT) | GPIO 15 | GPIO 16 |
| `dsi1024p4_v1`, `dsi1024p4` (socket I2C-OUT) | GPIO 45 | GPIO 46 |

- **Address:** the BME280 has to be set to 0x76 (SDO to GND); at 0x77 the display does not find it. The SCD4x is always at 0x62.
- **Voltage:** on the Waveshare ESP32-S3-Touch-LCD-7 it can be switched between 3.3 and 5 V at the I2C connector; set it to 3.3 V.
- A BMP280 will not do, it has no humidity.
- The display looks for the sensor at start-up only. If you connected it while the display was running, restart the display.
- With both connected, the display uses the SCD4x.

### Cases

Cases for the 3D printer are in [3D/](3D):

- `Waveshare-7-zoll.3mf` for the ESP32-S3-Touch-LCD-7 (not the -7C, which comes in a case)
- `displaygehäuse-crowpanel-advance-7-0-s3-complete.3mf` for the CrowPanel Advance 7" with ESP32-S3, with a compartment for the sensor in the foot
- `crowpanel-7-zoll-komplett.3mf` for the CrowPanel Advanced 7" with ESP32-P4 (not for the 9")

## First install

1. Install the firmware, in one of two ways:

   **From the browser:** open the [installation page](https://skipper42-dev.github.io/Weatherdisplay-for-ESP32/?lang=en) on a PC, choose your board, connect it
   by USB and click "Install". This has been tried with Chrome and the CrowPanel Advance 7" with ESP32-S3; Edge and Firefox 151 or
   later can do it too. It erases all of the board's memory, so if the weather display is running already, go by
   [Updates](#updates) instead.

   **Built yourself:** connect the board by USB and install the firmware first and then the file system (images, airport cities, guests in the sky).
   In VS Code: ant's head → **Project Tasks** → your environment → **General → Upload** and then **Platform → Upload
   Filesystem Image**. Or in the terminal:

   ```
   pio run -e <environment> -t upload
   pio run -e <environment> -t uploadfs
   ```

   The CrowPanel with ESP32-P4 has two USB sockets: installing goes through the one with the CH340K, the other only supplies
   power. Connect both, because the screen needs a lot of it. How to get and build the source is described under
   [Compile it yourself](#compile-it-yourself).
2. The display opens the WiFi **Wetterdisplay-Setup** (password `wetter1234`). Connect to it and
   open http://192.168.4.1 to choose your WiFi. The display joins it again by itself after every
   loss.
3. Open the status page (address below, also shown at start-up) and enter the OpenWeather key in
   the section "Credentials". With a Google key the display finds its location by itself at the
   next start.
4. If the display is not in Central Europe, choose the time zone on the status page in the section
   "Settings".

The status page is at `http://<name>.local/`: `wetterdisplay-480`, `-800`, `-800c`, `-800e`,
`-1024` or `-p4`. The Waveshare 5" and 7" share `wetterdisplay-800`, the two
CrowPanels with ESP32-P4 `wetterdisplay-p4`. With two displays of the same name on one network use the IP address, and for
MQTT give one of them another "Topic" on the status page. The page starts in German; the names here are those of its
English version.

## Compile it yourself

Only needed if you want to change something. The finished firmware gets onto the board [from the browser](#first-install) without any of this.

You need not be able to program for this. You need a PC with internet access, about 15 GB of free space and a USB cable
that carries data, not only power. So far the project has only been built on Windows 11; nobody has tried Linux or macOS yet.

### 1. Install the programs

1. **Git** from [git-scm.com](https://git-scm.com/downloads); the installer's defaults are fine. It fetches the source, and
   PlatformIO needs it for the platform.
2. **Visual Studio Code** from [code.visualstudio.com](https://code.visualstudio.com/). If it was open while you installed Git,
   restart it.

### 2. Add PlatformIO

1. In VS Code, click the **Extensions** symbol on the left (`Ctrl`+`Shift`+`X`).
2. Search for **PlatformIO IDE** and install the extension by *PlatformIO*.
3. Wait until a message at the bottom right says that the installation is finished. That takes some minutes. Then restart VS
   Code. An ant's head appears on the left: PlatformIO's menu.

PlatformIO fetches the compiler, Python, ESP-IDF and all libraries by itself, you need not install any of them. It has to be
version 6.2.0 or later (`pio --version` in the terminal of step 5).

<details>
<summary>What about the extension "pioarduino IDE"?</summary>

It is a fork of PlatformIO IDE by the developers of the platform this project uses. It should work just as well, but has not
been tried here. Install only one of the two, they get in each other's way.

</details>

### 3. Get the source and open it

1. In VS Code press `Ctrl`+`Shift`+`P`, choose **Git: Clone** and paste the address of this repository:
   `https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32.git`
2. Choose a folder with a **short path without spaces or accented letters**, for example `C:\Projects`. Folders that OneDrive
   synchronises are not suitable.
3. Say yes when asked whether to open the folder, and trust the authors. It has to be the folder that `platformio.ini` is in.

If you prefer typing: `git clone` with the same address, then **File → Open Folder** in VS Code. A downloaded zip works too, only
the git commit is then missing from the version shown.

When it is opened for the first time, PlatformIO sets the project up and downloads several GB for it. Let it finish; the bar at
the very bottom shows the progress.

### 4. Choose the right board

Every board has its own **environment**, see the table under [Boards](#boards). The bar at the very bottom of VS Code first
says **Default**, which is the Waveshare 7C. Click it and choose yours, for example `env:rgb800` for the Waveshare 5".

- With the firmware for another board the screen usually stays dark. Install the right one then.
- For the CrowPanel with ESP32-P4 the print on the board decides: `dsi1024p4_v1` for V1.1 to V1.3, `dsi1024p4` for V2.0.

### 5. Build

Click the **tick** (Build) in the bar at the very bottom. Or type: ant's head → **Quick Access → Miscellaneous → New
Terminal**, and there

```
pio run -e rgb800
```

At the end it says `SUCCESS`, and the firmware is in `.pio/build/rgb800/firmware.bin`.

| | Time on a fast PC (Ryzen 9 9950X) |
|---|---|
| first build for a board with an ESP32-S3, compiles all of ESP-IDF too | 4 to 10 minutes |
| first build for the ESP32-P4, with ready-made ESP-IDF libraries | about 3 minutes |
| after a small change | less than 1 minute |

The very first time, the downloads come on top. On an older PC the first build takes considerably longer. After a change of the
environment ESP-IDF is often compiled again; that is normal.

### 6. Install

Go on with the [first install](#first-install). If the board already runs the weather display, you need no cable any more: see
[Updates](#updates).

### If something does not work

| Message or behaviour | Cause and remedy |
|---|---|
| `not compatible with PlatformIO Core … depends on PlatformIO Core >=6.2.0` | PlatformIO is too old: `pio upgrade` in PlatformIO's terminal, then restart VS Code |
| `pio` is not found | It has to be PlatformIO's own terminal (step 5). A second PlatformIO installed by yourself does not get along with the extension's |
| Files are missing that should be there, or paths are too long | move the project's folder closer to the root, for example `C:\Projects` |
| The first build for the ESP32-P4 stops in Git Bash | start it from VS Code or PowerShell |
| A download breaks off | build once more, it goes on where it stopped |
| No port is found when installing | try another USB cable; for the CrowPanels install the [driver for the CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html); otherwise hold the BOOT button while you plug in the cable |
| The screen stays dark after installing | compare environment and board; look at the log (plug symbol in the bar at the very bottom, 115200 baud) |

## Keys and passwords

Everything is entered on the status page, nothing is compiled in. A key is tried before it is
stored; if that fails, the page shows the service's reason.

| What | Needed for | Tried with |
|---|---|---|
| OpenWeather key (One Call 3.0) | weather and air quality; **required** | a request for the display's position; new keys need up to 2 hours |
| Google key | location and place name | a Geocoding and a Geolocation request |
| FlightAware AeroAPI key | flight routes the free sources do not know | one flight query, US$ 0.005 |
| MQTT password | Home Assistant | a login at the broker |
| WiFi password | everything | joining the network at the next start; if that fails, the old one is kept |
| Web password (user `admin`) | protects every change on the status page | typed twice, 8–64 characters |

They are stored encrypted in NVS. The key for that is a random 256-bit HMAC key, written **once and
for good** into a free eFuse block of the chip, after a confirmation dialog at the first save. It
cannot be read out, so a flash dump is useless without the chip. After a full flash erase the keys
have to be entered again; the eFuse block is reused. Of the web password only a keyed hash is
stored. If it is forgotten, only erasing the flash helps (`pio run -e <environment> -t erase`), which
also removes all settings.

Not covered: other firmware running on the same chip, and the way to the display – the status page
is plain HTTP, so a key crosses the LAN in clear text while it is entered. Changes that another web
page in the same browser tries to make are refused.

## Updates

On the status page, section "Maintenance", choose a file from `.pio/build/<environment>/` and press
"Install firmware / data":

| File | Built with | |
|---|---|---|
| `firmware.bin` | `pio run -e <environment>` | made for one board; another board's is installed only if you confirm it |
| `littlefs.bin` | `pio run -e <environment> -t buildfs` | images, cities and the guests of the sky, the same for all boards |

- If both are new, the firmware goes first. Both are needed when coming from a version before 3.10.
- Either may be in a zip, or both in one; the page then keeps the order by itself. Leave it open until
  it reloads, about two minutes. A display whose page does not mention zip files yet needs an
  unpacked `firmware.bin` once.
- **One zip for all boards:** it may hold the firmware of several boards, each in a folder of its own, and one
  `littlefs.bin`. The page takes the firmware made for its display.
- The other field for files, "Load guests" in the section "Guests in the sky", is for guests only. An update chosen there is
  refused, by an older firmware with the words "file too large".
- Settings, keys, the climate history and your own guests are kept. `uploadfs` over USB erases the history
  and those guests.
- From a script, unpacked files only: `curl -F firmware=@firmware.bin http://<display>/update`; with
  `?force=1` also the firmware of another board or one that names none.

The version is `FW_VERSION` in `include/app.h`; behind it stands the git commit of the build, with a
"+" if the source had been changed since.

## Status page and interfaces

<p align="center">
  <img src="docs/images/status.png" width="800" alt="Top of the status page: a weather warning and the cards for indoor, outdoor, pressure and rain radar">
</p>

| Path | |
|---|---|
| `/` | the status page |
| `/api/status` | all live values as JSON, with version and free memory |
| `/api/warnings` | the civil protection warnings in force, with their texts |
| `/api/history`, `/climate.dat` | climate history as JSON, and the raw file |
| `/api/settings`, `/api/mqtt`, `/api/wifi` | the settings; never a password |
| `/api/secrets` | which keys are stored, never the keys; the last key check |
| `/api/radar.bmp?scale=n` | the radar frame on show |
| `/api/screen.bmp` | what the display shows; place, WiFi name and IP address can be in it |
| `/mirror` | the display in the browser, to look at and to operate, once it is switched on ([below](#the-display-in-home-assistant)) |
| `/api/log?tail=n` | the log since the last start: 768 kB on the 7C and the ESP32-P4, 512 kB on the ILI9488, else 64 kB |
| `/api/guests` | the guests of the sky, and why each does or does not come now; loading one ([docs/GUEST_FILES.md](docs/GUEST_FILES.md)) |
| `/metrics` | Prometheus metrics |
| `/update` | upload of firmware or file system (POST) |

Reading needs no password, not even when one is set. MQTT (without TLS, with user and password) is
set up in the section "Home Assistant (MQTT)"; the display then appears there by itself, with all
values and with controls for page, backlight and restart.

### The display in Home Assistant

The display can show its picture in a browser and be operated there: taps and swipes work as on the glass. Switch it on on
the status page, section "Home Assistant (MQTT)", field "Display in the browser"; it does not need MQTT. For a dashboard add a
card "Webpage" (`iframe`), on a view with the layout "Panel (single card)" if it is to fill the window:

```yaml
type: iframe
url: http://wetterdisplay-800.local/mirror
aspect_ratio: "800:480"
```

The name of your display is on the status page, the ratio is the resolution of its panel. Only what has changed on the glass
is sent, so clock, rain and guests move well; the radar animation and the aircraft page change nearly everything and come at
less than one picture a second.

**A ready-made dashboard** is in [home-assistant/dashboard.en.yaml](home-assistant/dashboard.en.yaml): the display filling the window, and a view with the values it
reports over MQTT and its controls. For a display that is set to German take [dashboard.yaml](home-assistant/dashboard.yaml),
because its entities have other names.

1. In Home Assistant add a new, empty dashboard under **Settings → Dashboards** and open it.
2. Choose **Edit dashboard** and, in the menu with the three dots, the **Raw configuration editor**.
3. Replace what is there with the content of the file. With another display than the Waveshare 5" or 7" change the names first;
   which ones is at the top of the file.
4. Save, and delete the picture views that do not fit your display.

- **Who can do what:** without a web password everybody in your network can look and operate; with one, looking needs none and
  operating does. The browser then asks for it; it may not do so inside a dashboard.
- **https:** a dashboard that is opened by https cannot show the display, which only speaks http. Browsers forbid the mixture.
- **Night mode:** the picture is there even while the panel is dark, and operating it from the browser leaves it dark.
- Tried on the Waveshare 5" and the CrowPanel Advanced 7" with ESP32-P4.

<p align="center">
  <img src="docs/images/info.png" width="620" alt="Info window: firmware, network, memory and chip on the left, the time of the last update of each source on the right, with a QR code under it"><br>
  <em>The info window on the display</em>
</p>

## Data sources

| Data | Source | Fetched |
|---|---|---|
| weather, hourly forecast, weather warnings | [OpenWeather](https://openweathermap.org) One Call 3.0 | every 10 min |
| air quality | OpenWeather Air Pollution | every 30 min |
| rain radar, map, pollen | [Deutscher Wetterdienst](https://www.dwd.de) | radar every 5 min, pollen every 3 h, map once per place and scale |
| water level | [BSH](https://wasserstand.bsh.de), CC BY 4.0 | every 15 min |
| civil protection warnings | [warnung.bund.de](https://warnung.bund.de) (BBK); districts: BKG, dl-de/by-2-0 | every 3 min |
| Kp index | NOAA Space Weather Prediction Center | every 15 min |
| satellite orbits | [CelesTrak](https://celestrak.org) | once a day |
| aircraft | [adsb.fi](https://adsb.fi), personal, non-commercial use | every 10 s while the page is open |
| airline, route | [adsbdb.com](https://www.adsbdb.com), [hexdb.io](https://hexdb.io), FlightAware AeroAPI with a key | when an aircraft is tapped |
| cities of the airports | [OurAirports](https://ourairports.com), public domain | in the file system |

adsb.fi gets the display's position rounded to 0.1°, the BKG rounded to 0.01°.

**FlightAware's licence:** the Personal plan (July 2026) allows its data beside another provider's
real-time flight data only with FlightAware's written permission. The positions here come from
adsb.fi, so ask FlightAware before storing a key (manual, chapter 2.7). Queries are limited per day on
the status page (default 30, which stays inside the free US$ 5 a month).

## PSRAM at 80 or 120 MHz

The PSRAM is the large working memory beside the ESP32-S3. It holds the picture, and because an RGB panel has no memory of its
own, the chip has to supply it from there 30 to 40 times a second. The program runs from the PSRAM too, and so do the drawing
and the radar pictures. All of them share the same memory, and a higher clock gives more headroom.

### What it is good for

Measured on the Waveshare 7C:

| | 80 MHz | 120 MHz |
|---|---|---|
| peak, calculated | 160 MB/s | 240 MB/s |
| copying a whole picture into the frame buffer | 31 to 41 ms | 26 ms, every time |
| unpacking one radar picture | 66 to 67 ms | 50 to 52 ms |

Swiping runs more evenly for it. WiFi and downloads do not get faster. For the CrowPanel with ESP32-S3 the
high clock is more than a gain: its panel needs 32.6 MB/s all the time, and that 80 MHz is enough for it has not been shown.

### What speaks against it

Espressif calls 120 MHz for the PSRAM experimental. At the start the chip measures once at what moment it has to read. If its
temperature then changes by more than about 20 °C, that may not fit any more, and the picture can break up or the display crash.
The flash has to go to 120 MHz as well, because both hang on the same clock, and not every flash chip can do that.

| Board | 120 MHz | Environment | Fallback at 80 MHz |
|---|---|---|---|
| Waveshare 7C | yes, the default; no error between 20 and 51 °C | `rgb800c` | `rgb800c_80` |
| CrowPanel Advance 7" with ESP32-S3 | yes, the default; no error between 32 and 43 °C | `rgb800e_120M` | `rgb800e` |
| Waveshare 5" and 5B, own build with ILI9488 (module N16R8) | no, the 5" does not start with it | – | `rgb800`, `rgb1024`, `ili9488` |
| CrowPanel Advanced 7" and 9" with ESP32-P4 | does not concern them, their PSRAM runs at 200 MHz | `dsi1024p4_v1`, `dsi1024p4` | – |

### How to test your board

1. **Install:** build the environment with 120 MHz and install it over USB. Only do this if you can get at the BOOT button and
   the USB cable.
2. **Check the start:** the log (on the status page, or over USB at 115200 baud) has to contain these lines, and
   `SPI SRAM memory test fail` must not appear over USB (the CrowPanel checks 128 kB instead of 256):

   ```
   Framework  : PSRAM 120 MHz, code and constants run from PSRAM ...
   Flash      : 120 MHz, ...
   psram120: running check every 30 s on 256 kB, chip 31.0 degC at boot; ...
   ```

3. **Let the built-in check run:** at 120 MHz the firmware writes a random pattern into a block of the PSRAM every 30 seconds and
   reads it back. In the info window on the display, the line **PSRAM test** shows how often that has happened and with how many
   errors. The log has a summary with the chip's temperature every 10 minutes:

   ```
   psram120: 20 checks, 0 errors, chip 44.1 degC (boot 31.0, seen 30.6..44.9)
   ```

4. **Change the temperature:** this is what matters. Switch the display on cold, after some hours without power, and let it get
   warm. Then restart it warm from the status page and let it cool down, for example overnight. The values behind `seen` should
   be at least 20 °C away from `boot`, otherwise the test says little.
5. **Judge:** a day without an error, without a disturbed picture and without an unwanted restart suggests that your board can
   take the clock. It is no proof, because only a small part of the memory is checked. If `psram120: ERROR` appears in the log
   even once, use the environment with 80 MHz.

**If the board does not start** or restarts again and again: unplug the cable, hold BOOT, plug the cable in, release BOOT and
install the environment with 80 MHz. Nothing on the board is changed for good.

<details>
<summary>Trying a board that has no environment with 120 MHz</summary>

This is an experiment, and it can end with the board starting again only after the procedure with the BOOT button.

1. Identify the flash chip: `pio pkg exec -p tool-esptoolpy -- esptool flash-id`. If it reports **Manufacturer 46, Device 4018**
   (XMC), you can save yourself the experiment: with that one the Waveshare 5" got stuck calibrating the PSRAM.
2. For another chip, add these lines to the end of `platformio.ini`, here for the Waveshare 5". They have been compiled, but have
   not run on any board with another flash yet. The indentation is part of it:

   ```ini
   [env:rgb800_120M]
   extends = env:rgb800
   custom_sdkconfig =
       ${env:rgb800.custom_sdkconfig}
       CONFIG_SPIRAM_BOOT_HW_INIT=y
       CONFIG_SPIRAM_BOOT_INIT=y
       CONFIG_SPIRAM_IGNORE_NOTFOUND=y
       CONFIG_SPIRAM_PRE_CONFIGURE_MEMORY_PROTECTION=y
       CONFIG_IDF_EXPERIMENTAL_FEATURES=y
       CONFIG_SPIRAM_SPEED_120M=y
       '# CONFIG_SPIRAM_SPEED_80M is not set'
       CONFIG_ESPTOOLPY_FLASHFREQ_120M=y
       '# CONFIG_ESPTOOLPY_FLASHFREQ_80M is not set'
       CONFIG_SPI_FLASH_HPM_DC_DISABLE=y
       '# CONFIG_SPI_FLASH_HPM_DC_AUTO is not set'
       CONFIG_SPIRAM_MEMTEST=y
   ```

3. Build `rgb800_120M`, install and test it as above. If it runs, the project would be glad to hear from you, with the chip's
   identification.

</details>

## Development

- **Platform:** the main ESP32-S3 environments use pioarduino 61.04.00 (Arduino core 4.0.0 on
  ESP-IDF 6.1.1), which rebuilds the ESP-IDF libraries with this project's options, and run the
  code from PSRAM. `platformio.ini` gives the reason for every option. For the PSRAM's clock see
  [PSRAM at 80 or 120 MHz](#psram-at-80-or-120-mhz).
- **Display:** LVGL 9.6.1 over ESP-IDF's `esp_lcd`.
- **Images:** the BMPs in `assets/` are the sources; `python tools/bmp_to_lvgl.py assets data` converts
  them after a change.
- **Status page:** `web/index.html`; `tools/gzip_webui.py` packs it before every build. Its list of
  time zones is written by `tools/make_time_zones.py` from the database of the IANA (`pip install tzdata`).
- **Installation page:** `python tools/web_install/build.py <zip of the release>` puts it together from the zip and the builds in
  `.pio/build` and compares the two. [ESP Web Tools](https://github.com/esphome/esp-web-tools) does the installing.
- **Guests of the sky:** the files are in `data/guests/`. `python tools/guest_sim/build.py` makes a page to write
  and try them in a browser; `tools/guest_sim/check.py` tests them, the display's reader and player. Six examples
  are explained in appendix A of the manuals; two of them are shipped, four are in [guests/](guests/README.en.md), the
  collection of guests to choose from. `python tools/guest_sim/gallery.py` checks that folder and makes its pictures and lists.
- **This page:** `README.md` says the same in German, so change both. The pictures of both come from
  `docs/manual_tools/readme_pics.py`.
- **HTTPS:** every connection checks the server's certificate (`TLS_VERIFY=1`, `include/tls.h`).

```
platformio.ini         build environments, with the reasoning behind every option
partitions_custom.csv  16 MB: 2 x 3 MB app slots (OTA), ~9.9 MB LittleFS, core dump
src/                   main.cpp (setup), ui.cpp + page_*.cpp (pages), weather_*.cpp (weather page),
                       net_task.cpp + one file per source (data), webserver.cpp (status page),
                       panel.cpp + lv_*.cpp (panel, LVGL), secret_store.cpp (keys)
include/               headers; panel_geom.h has what differs between the boards
web/index.html         the status page
data/                  the file system: images per resolution, airport cities, guests of the sky
assets/                the images' sources
home-assistant/        template for a dashboard in Home Assistant
3D/                    cases for the 3D printer (3MF)
lib/Sgp4/              satellite orbits
tools/                 generators for images, fonts and data; build helpers
docs/                  manuals, notes, example guests, pictures of the two README files
```

## Documentation

| File | |
|---|---|
| [README.md](README.md) | this page in German |
| [CONTRIBUTING.en.md](CONTRIBUTING.en.md) | taking part: reporting faults, ideas, guests and code |
| [WeatherDisplay_UserManual.pdf](docs/WeatherDisplay_UserManual.pdf) | user manual, English |
| [Wetterdisplay_Bedienungsanleitung.pdf](docs/Wetterdisplay_Bedienungsanleitung.pdf) | user manual, German |
| [home-assistant/dashboard.en.yaml](home-assistant/dashboard.en.yaml) | template for a dashboard in Home Assistant, also [for a display in German](home-assistant/dashboard.yaml) |
| [GUEST_FILES.md](docs/GUEST_FILES.md) | how to write a guest for the sky of the weather page |
| [guests/README.en.md](guests/README.en.md) | more guests to download, and how to add one of your own |
| [LCD-7C_bring-up.md](docs/LCD-7C_bring-up.md) | what the 7C board needs and why |
| [P4_PORT_PLAN.md](docs/P4_PORT_PLAN.md) | the port to the ESP32-P4, plan and results |
| [LVGL_PORT_PLAN.md](docs/LVGL_PORT_PLAN.md) | the port from LovyanGFX to LVGL |
| [manual_tools/README.md](docs/manual_tools/README.md) | how the manuals and the pictures are made |

## Licence and origin

The author of this project wrote the basic program. Larger parts were added by [Claude](https://claude.com/claude-code),
the AI model from Anthropic.

You may use the project, change it and pass it on for anything that is not commercial. Commercial use needs the author's
permission. [LICENSE.md](LICENSE.md) has the terms (PolyForm Noncommercial 1.0.0; CC BY-NC-SA 4.0 for manuals, pictures and
cases), [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) the libraries, the font and the pictures by others.

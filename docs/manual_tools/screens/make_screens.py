"""Makes figures of the manual from the project's own code:

    python make_screens.py info set              only these two, German and English
    python make_screens.py                       all of them, also those no manual uses

  - the star map: src/sky.cpp, sat_pass.cpp, astro.cpp and lib/Sgp4, compiled for the PC
    against the stand-ins in mock/ (sky_shot.cpp), then framed and numbered
  - the flights page: src/page_flights.cpp and flights.cpp in the same way (flights_shot.cpp),
    on the map of the DWD (map_dwd_800x480.png, (c) Deutscher Wetterdienst) with made-up
    aircraft (aircraft_example.json); its four aircraft symbols side by side (symbols_shot.cpp)
  - the red band and the window of an official warning: src/nina_ui.cpp and nina.cpp
    (nina_shot.cpp), with a made-up warning (warning_example.json)
  - some symbols of the forecast at night ("night_symbols")
  - the weather page, by day and at night, on the large and the small panel, parts of it, the
    sky behind its arc in six kinds of weather ("skies"), and the windows it opens - airing,
    the next 24 hours, aurora, info: the firmware's own page in its own LVGL (wx_shot.cpp,
    built by lv_host.py)
  - guests in that sky ("guests", from data/guests), the examples of the appendix (EXAMPLES, from
    guests and data/guests), the sky with its coordinates ("guest_axes"), the elements of a guest file
    ("guest_elements"), the editor of tools/guest_sim ("guest_editor") and
    the card of the status page ("guest_card", its list from the firmware's store, guest_test.cpp)
  - the weather page with that band and an arrow to its window, one figure ("warning")
  - the page Air & pollen: src/page_air.cpp, drawn by the firmware's LVGL (lv_host.py)
  - the seven pages and the way from one to the other ("overview"): the weather page is set
    into the picture there is
  - cards of the status page: web/index.html in a headless Edge or Chrome, with made-up
    answers of the display (API below)
  - the page that installs from the browser, tools/web_install ("web_install")

Results go to ../figs/<lang>/<name>.png, where the manual takes them from. Needs Pillow, a C++ compiler (g++ in the PATH, or MSYS2
in C:/msys64) and Edge or Chrome. The satellite elements are a snapshot (elements_*.txt):
the same input gives the same picture.
"""
import calendar
import http.server
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(TOOLS))
OUT = os.path.join(TOOLS, "figs")              # a folder per language in it
sys.path.insert(0, TOOLS)
from fonts import CARLITO  # noqa: E402


# ---------------------------------------------------------------------------- star map
def unix_cet(y, mo, d, h, mi, s=0):
    return calendar.timegm((y, mo, d, h, mi, s)) - 3600


ALL = os.path.join(HERE, "elements_visual_2026-12-03.txt")
STATIONS = ("ISS (ZARYA)", "CSS (TIANHE)", "HST")

# picture: how to draw it, and where the numbers of the legend go (800 x 480 pixels)
SKY = {
    "sky": dict(all=True, when=unix_cet(2026, 12, 20, 6, 43, 20), mode=("now", "ISS (ZARYA)"),
                marks=[(112, 48), (146, 141), (215, 66), (268, 318), (602, 113), (776, 225), (154, 344), (672, 446), (734, 28)]),
    "pass": dict(all=False, when=unix_cet(2026, 12, 19, 22, 30), mode=("pass", "1"),
                 marks=[(124, 48), (330, 264), (776, 225), (140, 344)]),
}


FLIGHTS = {"flights": dict(sel="RYR", marks=[(372, 222), (512, 362), (440, 92), (284, 96), (442, 466)]), "flights_plain": dict(sel="-", marks=[])}
# the symbols: their names under them, in the order of fl_kind_t
SYMBOLS = {"symbols": dict(de=["Jet", "Langstrecke", "Kleinflugzeug", "Hubschrauber"],
                           en=["Jet", "Long-range jet", "Small aircraft", "Helicopter"])}
# the band alone (page 0), and the first page of the window with the numbers of the legend;
# its 1 is on the band, see build29.py
NINA = {"band": dict(page=0, marks=[]), "nina": dict(page=1, marks=[(424, 24), (492, 57), (412, 157), (572, 330), (322, 457)])}

# the weather page and its windows: the scene of wx_shot.cpp and where the numbers of the
# legend go; "small" is the 480 x 320 panel
WEATHER = {"weather": dict(scene="day", marks=[(58, 72), (265, 92), (530, 76), (703, 74), (770, 137), (730, 230), (27, 308),
                                               (326, 362), (484, 362), (468, 420), (290, 456), (772, 308)]),
           "weather_plain": dict(scene="day"),
           "weather_night": dict(scene="night"),
           "weather_small": dict(scene="day", small=True),
           "vent": dict(scene="vent", marks=[(316, 80), (160, 107), (672, 107), (746, 305), (358, 442)]),
           "outlook": dict(scene="outlook_scrape", marks=[(484, 62), (590, 107), (290, 174), (612, 278), (722, 338), (190, 383), (372, 442)]),
           "outlook_day": dict(scene="outlook"),
           "outlook_ice": dict(scene="outlook_ice"),
           "aurora": dict(scene="aurora", marks=[(392, 80), (398, 110), (594, 142), (358, 174), (565, 206), (470, 306), (313, 442)]),
           # the info window: firmware, clocks, memory and chip, network, uptime, the data, the code
           "info": dict(scene="info", marks=[(490, 88), (490, 166), (490, 244), (490, 335), (490, 413), (560, 140), (590, 336)])}
# parts of the page, in display pixels; one picture, or several with a text each, side by side or
# in rows of COLUMNS
INSIDE, OUTSIDE, MOON, ARC = (524, 168, 800, 252), (524, 10, 800, 162), (644, 290, 800, 480), (0, 0, 520, 236)
COLUMNS = {"skies": 3, "guests": 3}
PARTS = {"inside": (INSIDE, [("co2", "", "")]),
         "moon": (MOON, [("kp", "", "")]),
         "outside": (OUTSIDE, [("day", "Schirm mitnehmen,\nRegen ab 17 Uhr", "Take an umbrella,\nrain from 17:00"),
                               ("rain", "Es regnet\nbis 19 Uhr", "It is raining\nuntil 19:00"),
                               ("scrape", "Kein Schirm nötig,\nmorgens Scheiben kratzen", "No umbrella needed,\nscrape in the morning"),
                               ("ice", "Regen bis 4 Uhr,\nGlätte möglich", "Rain until 04:00,\nslippery roads possible")]),
         "skies": (ARC, [("now_clear", "Sonnig", "Sunny"), ("now_wind", "Stürmischer Wind", "Gale"),
                         ("now_fog2", "Nebel", "Fog"), ("now_rain1", "Leichter Regen", "Light rain"),
                         ("now_rain3", "Wolkenbruch", "Downpour"), ("now_snow3", "Starker Schneefall", "Heavy snow")]),
         "guests": (ARC, [("now_clear+balloon+8", "Heißluftballon", "Hot-air balloon"), ("now_clear+beluga+6", "Airbus Beluga", "Airbus Beluga"),
                          ("now_clear+badger+6", "Dachs mit Propellermütze", "Badger with a propeller hat"),
                          ("now_clearnight+dragon+12", "Feuerspeiender Drache", "Fire-breathing dragon"),
                          ("now_clear+camels+12", "Kamelkarawane", "Camel caravan"), ("now_clear+cat+12", "Katze und Maus", "Cat and mouse"),
                          ("now_rain2+raincoat+7", "Kind im Friesennerz", "Child in a yellow raincoat"),
                          ("now_nightsnow+snowman+16", "Schneemann mit Hut", "Snowman after his hat"), ("now_fog1+ghost-ship+15", "Geisterschiff", "Ghost ship")])}
# the guests explained in the appendix, from their files in guests and data/guests: what of the sky, which sky, the guest, seconds
GUEST_FILES = os.path.join(ROOT, "guests")
EXAMPLES = {"ex_balloon": ((94, 30, 354, 148), "now_clear+luftballon+10"), "ex_plane": ((75, 0, 335, 118), "now_clear+papierflieger+5.6"),
            "ex_lanterns": (ARC, "now_clearnight+himmelslaternen+26"), "ex_ducks": ((0, 118, 260, 236), "now_clear+ducks+8"),
            "ex_stork": ((0, 0, 260, 118), "now_clear+stork+5.5"), "ex_present": ((260, 0, 520, 118), "now_clear+geschenk+8.5")}
AXES = ("guest_axes",)
WITH_SKY = ("weather", "weather_plain", "weather_night", "night_symbols", "warning", "skies", "guests", "overview", *EXAMPLES, *AXES, "guest_elements")
# where the weather page stands in the picture of the seven pages
NIGHT_SYMBOLS = ("01n", "02n", "04n", "65n", "75n")
OVERVIEW = {"overview": (1351, 539, 1849, 845)}
# the page Air & pollen: its name in lv_host.py and the numbers of the legend
AIR = {"air": dict(page="air", marks=[(410, 50), (440, 160), (120, 290), (775, 290)]), "air_tomorrow": dict(page="air2", marks=[])}


def build(tmp, shot, src):
    gxx = shutil.which("g++") or "C:/msys64/mingw64/bin/g++.exe"
    if not os.path.exists(gxx):
        raise SystemExit("no g++ found (PATH or C:/msys64/mingw64/bin)")
    env = dict(os.environ, PATH=os.path.dirname(gxx) + os.pathsep + os.environ["PATH"])
    sgp = os.path.join(ROOT, "lib", "Sgp4", "src")
    src = [os.path.join(HERE, shot + ".cpp")] + [os.path.join(ROOT, "src", f) for f in src]
    if shot == "sky_shot":
        src += [os.path.join(sgp, f) for f in sorted(os.listdir(sgp)) if f.endswith(".cpp")]
    exe = os.path.join(tmp, shot + ".exe")
    subprocess.run([gxx, "-O1", "-w", "-DPANEL_RGB800", "-DFLIGHTS_HOST_TEST", "-DNINA_HOST_TEST", "-DAURORA_HOST_TEST",
                    "-D_USE_MATH_DEFINES",
                    "-I" + os.path.join(HERE, "mock"), "-I" + os.path.join(ROOT, "include"), "-I" + sgp,
                    "-I" + os.path.join(ROOT, "tools", "fonts"),   # the .vlw cuts the stand-in draws with
                    "-I" + library("ArduinoJson"), *src, "-o", exe], check=True, env=env)
    return exe, env


def library(name):
    """A library as PlatformIO has fetched it for any of the boards."""
    deps = os.path.join(ROOT, ".pio", "libdeps")
    for env in sorted(os.listdir(deps)) if os.path.isdir(deps) else []:
        p = os.path.join(deps, env, name, "src")
        if os.path.isdir(p):
            return p
    raise SystemExit(name + " not found - build the firmware once (pio run)")


def framed(im):
    """The display's 800 x 480 picture twice as large in the bezel of the manual's figures."""
    w, h, b, ss = im.width * 2, im.height * 2, 26, 4
    m = Image.new("L", ((w + 2 * b) * ss, (h + 2 * b) * ss), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, m.width - 1, m.height - 1), 52 * ss, fill=255)
    out = Image.new("RGB", (w + 2 * b, h + 2 * b), "white")
    out.paste((34, 40, 48), mask=m.resize(out.size, Image.LANCZOS))
    out.paste(im.resize((w, h), Image.NEAREST), (b, b))
    return out


def number(im, marks, first=1):
    """The orange numbers; places are given in display pixels."""
    ss, r = 4, 28
    for n, (x, y) in enumerate(marks, first):
        d = Image.new("RGBA", (64 * ss, 64 * ss))
        g = ImageDraw.Draw(d)
        g.ellipse([(32 - r - 2) * ss, (32 - r - 2) * ss, (32 + r + 2) * ss, (32 + r + 2) * ss], fill="white")
        g.ellipse([(32 - r) * ss, (32 - r) * ss, (32 + r) * ss, (32 + r) * ss], fill=(232, 106, 16))
        g.text((32 * ss, 33 * ss), str(n), font=ImageFont.truetype(CARLITO["Carlito-Bold"], 36 * ss), fill="white", anchor="mm")
        d = d.resize((64, 64), Image.LANCZOS)
        im.paste(d, (26 + 2 * x - 32, 26 + 2 * y - 32), d)
    return im


def sky_figures(tmp):
    exe, env = build(tmp, "sky_shot", ("sat_pass.cpp", "astro.cpp", "i18n.cpp"))
    three = os.path.join(tmp, "stations.txt")
    ln = open(ALL).read().splitlines()
    with open(three, "w") as f:
        for i in range(0, len(ln) - 2, 3):
            if ln[i].strip() in STATIONS:
                f.write("\n".join(ln[i:i + 3]) + "\n")
    for name, c in ((n, c) for n, c in SKY.items() if wanted(n)):
        for lang in ("de", "en"):
            ppm = os.path.join(tmp, name + ".ppm")
            subprocess.run([exe, ALL if c["all"] else three, str(c["when"]), lang, *c["mode"], ppm], check=True, env=env)
            save(number(framed(Image.open(ppm).convert("RGB")), c["marks"]), "fig_%s_%s.png" % (name, lang))


def flights_figures(tmp):
    exe, env = build(tmp, "flights_shot", ("flights.cpp", "i18n.cpp"))
    raw = os.path.join(tmp, "map.rgb")
    with open(raw, "wb") as f:
        f.write(Image.open(os.path.join(HERE, "map_dwd_800x480.png")).convert("RGB").tobytes())
    data = os.path.join(HERE, "aircraft_example.json")
    for name, c in ((n, c) for n, c in FLIGHTS.items() if wanted(n)):
        sel = next((a["flight"].strip() for a in json.load(open(data))["ac"] if a["flight"].startswith(c["sel"])), "-")
        for lang in ("de", "en"):
            ppm = os.path.join(tmp, name + ".ppm")
            subprocess.run([exe, data, raw, str(unix_cet(2026, 12, 18, 14, 37, 25)), lang, sel, ppm], check=True, env=env)
            im = Image.open(ppm).convert("RGB")
            save(number(framed(im), c["marks"]) if c["marks"] else im, "fig_%s_%s.png" % (name, lang))


def symbols_figures(tmp):
    """The four symbols at four times their size on the 800 x 480 display, each in a frame
    with its name below. symbols_shot.cpp draws them at x = 100, 300, 500, 700, y = 240."""
    exe, env = build(tmp, "symbols_shot", ("flights.cpp", "i18n.cpp"))
    raw = os.path.join(tmp, "land.rgb")                       # the map's land colour, without rivers and borders
    land = Image.open(os.path.join(HERE, "map_dwd_800x480.png")).convert("RGB").crop((300, 300, 340, 330)).resize((1, 1), Image.BOX)
    with open(raw, "wb") as f:
        f.write(land.resize((800, 480)).tobytes())
    ppm = os.path.join(tmp, "symbols.ppm")
    subprocess.run([exe, raw, ppm], check=True, env=env)
    shot = Image.open(ppm).convert("RGB")
    CELL, ZOOM, GAP, B, ss = 56, 4, 64, 8, 4
    side = CELL * ZOOM + 2 * B
    font = ImageFont.truetype(CARLITO["Carlito-Regular"], 34)
    for name, c in ((n, c) for n, c in SYMBOLS.items() if wanted(n)):
        for lang in ("de", "en"):
            im = Image.new("RGB", (4 * side + 3 * GAP, side + 56), "white")
            d = ImageDraw.Draw(im)
            for k, label in enumerate(c[lang]):
                x0, cx = k * (side + GAP), 100 + 200 * k
                m = Image.new("L", (side * ss, side * ss), 0)
                ImageDraw.Draw(m).rounded_rectangle((0, 0, side * ss - 1, side * ss - 1), 18 * ss, fill=255)
                im.paste((34, 40, 48), (x0, 0), m.resize((side, side), Image.LANCZOS))
                cut = shot.crop((cx - CELL // 2, 240 - CELL // 2, cx + CELL // 2, 240 + CELL // 2))
                im.paste(cut.resize((CELL * ZOOM, CELL * ZOOM), Image.NEAREST), (x0 + B, B))
                d.text((x0 + side // 2, side + 30), label, font=font, fill=(34, 40, 48), anchor="mm")
            save(im, "fig_%s_%s.png" % (name, lang))


def nina_figures(tmp):
    exe, env = build(tmp, "nina_shot", ("nina.cpp", "flights.cpp", "i18n.cpp"))
    for name, c in ((n, c) for n, c in NINA.items() if wanted(n)):
        for lang in ("de", "en"):
            ppm = os.path.join(tmp, name + ".ppm")
            subprocess.run([exe, os.path.join(HERE, "warning_example.json"), str(unix_cet(2027, 4, 14, 14, 22)), lang, "1.8", "0",
                            str(c["page"]), ppm], check=True, env=env)
            im = Image.open(ppm).convert("RGB")
            save(number(framed(im), c["marks"], 2) if c["marks"] else im, "fig_%s_%s.png" % (name, lang))


def warning_figures(tmp):
    """The weather page with the red band, an arrow and the window that a tap on it opens."""
    exe, env = build(tmp, "nina_shot", ("nina.cpp", "flights.cpp", "i18n.cpp"))
    page = weather_scenes(tmp, ["warned"])
    ppm = os.path.join(tmp, "warning.ppm")
    for lang, tap in (("de", "tippen"), ("en", "tap")):
        def nina(n):
            subprocess.run([exe, os.path.join(HERE, "warning_example.json"), str(unix_cet(2027, 4, 14, 14, 22)), lang, "1.8", "0", str(n), ppm],
                           check=True, env=env)
            return Image.open(ppm).convert("RGB")
        small = page("warned", lang)
        small.paste(nina(0).crop((0, 0, 800, 30)), (0, 0))        # the band of this warning
        big = number(framed(nina(1)), NINA["nina"]["marks"], 2).resize((1224, 750), Image.LANCZOS)
        im = Image.new("RGB", (2008, 752), "white")
        im.paste(framed(small).resize((612, 375), Image.LANCZOS), (0, 188))
        im.paste(big, (784, 0))
        d = ImageDraw.Draw(im)
        d.text((690, 334), tap, font=ImageFont.truetype(CARLITO["Carlito-Regular"], 40), fill=(34, 40, 48), anchor="mm")
        d.rectangle((636, 370, 724, 380), fill=(232, 106, 16))
        d.polygon([(720, 354), (762, 375), (720, 396)], fill=(232, 106, 16))
        dot = number(Image.new("RGB", (64, 64), "red"), [(3, 3)]).resize((46, 46), Image.LANCZOS)
        m = Image.new("L", (184, 184), 0)
        ImageDraw.Draw(m).ellipse((8, 8, 175, 175), fill=255)
        im.paste(dot, (371, 186), m.resize((46, 46), Image.LANCZOS))
        save(im, "fig_warning_%s.png" % lang)


def weather_scenes(tmp, names, panel="RGB800"):
    """The scenes of wx_shot.cpp; gives a function (scene, language) -> picture."""
    import lv_host
    # the 7C, whose info window has every row; else the board with the sky behind the arc
    info = {n for n in names if n.startswith("info")}
    for some, flags in ((info, ["-DBOARD_LCD_7C"] if panel == "RGB800" else []), (set(names) - info, [])):
        if some:
            lv_host.weather(tmp, panel, sorted(some), flags, quiet=True)
    return lambda name, lang: Image.open(os.path.join(tmp, "%s_weather_%s_%s.png" % (panel.lower(), name, lang))).convert("RGB")


def weather_figures(tmp):
    todo = {n: c for n, c in WEATHER.items() if wanted(n)}
    for small in (False, True):
        names = [c["scene"] for c in todo.values() if c.get("small", False) == small]
        if not names:
            continue
        shot = weather_scenes(tmp, names, "ILI9488" if small else "RGB800")
        for name, c in ((n, c) for n, c in todo.items() if c.get("small", False) == small):
            for lang in ("de", "en"):
                save(number(framed(shot(c["scene"], lang)), c.get("marks", [])), "fig_%s_%s.png" % (name, lang))


def night_symbols_figure(tmp):
    """Some symbols of the forecast with the moon, drawn by tools/make_weather_symbols.py."""
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    from make_weather_symbols import symbol
    b, w, h, ss = 26, 240, 180, 4
    im = Image.new("RGB", (len(NIGHT_SYMBOLS) * w, h))
    for i, name in enumerate(NIGHT_SYMBOLS):
        im.paste(symbol(name, w), (i * w, 0))
    m = Image.new("L", ((im.width + 2 * b) * ss, (h + 2 * b) * ss), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, m.width - 1, m.height - 1), 40 * ss, fill=255)
    out = Image.new("RGB", (im.width + 2 * b, h + 2 * b), "white")
    out.paste((34, 40, 48), mask=m.resize(out.size, Image.LANCZOS))
    out.paste(im, (b, b))
    for lang in ("de", "en"):
        save(out, "fig_night_symbols_%s.png" % lang)


def part_figures(tmp, figures=PARTS):
    """Parts of the weather page, twice as large in a frame of their own, with what they say."""
    todo = {n: c for n, c in figures.items() if wanted(n)}
    shot = weather_scenes(tmp, [p[0] for c in todo.values() for p in c[1]])
    font, B, GAP, ss = ImageFont.truetype(CARLITO["Carlito-Regular"], 44), 8, 40, 4
    for name, (box, parts) in todo.items():
        zoom, how = (2, Image.NEAREST) if box[3] - box[1] != 118 else (4, Image.LANCZOS)       # 118: a quarter of the sky
        w, h = zoom * (box[2] - box[0]) + 2 * B, zoom * (box[3] - box[1]) + 2 * B
        cols = COLUMNS.get(name, len(parts))
        for k, lang in enumerate(("de", "en"), 1):
            text = 0 if not parts[0][k] else 116 if "\n" in parts[0][k] else 72
            im = Image.new("RGB", (cols * (w + GAP) - GAP, -(-len(parts) // cols) * (h + text + GAP) - GAP), "white")
            d = ImageDraw.Draw(im)
            m = Image.new("L", (w * ss, h * ss), 0)
            ImageDraw.Draw(m).rounded_rectangle((0, 0, w * ss - 1, h * ss - 1), 18 * ss, fill=255)
            for i, p in enumerate(parts):
                x, y = i % cols * (w + GAP), i // cols * (h + text + GAP)
                im.paste((34, 40, 48), (x, y), m.resize((w, h), Image.LANCZOS))
                im.paste(shot(p[0], lang).crop(box).resize((w - 2 * B, h - 2 * B), how), (x + B, y + B))
                d.multiline_text((x + w // 2, y + h + 8), p[k], font=font, fill=(34, 40, 48), anchor="ma", align="center", spacing=4)
            if name in EXAMPLES:                                # small in the manual, and a sky takes much room
                im = im.resize((im.width // 2, im.height // 2), Image.LANCZOS)
            save(im, "fig_%s_%s.png" % (name, lang))


def example_figures(tmp):
    """The skies with the guests of the appendix in them; two of these come with the display."""
    both = os.path.join(tmp, "examples")
    for d in (os.path.join(ROOT, "data", "guests"), GUEST_FILES):
        shutil.copytree(d, both, dirs_exist_ok=True, ignore=shutil.ignore_patterns("*.md", "pictures"))
    os.environ["HOST_GUESTS"] = both
    try:
        part_figures(tmp, {n: (box, [(scene, "", "")]) for n, (box, scene) in EXAMPLES.items()})
    finally:
        del os.environ["HOST_GUESTS"]


def axes_figure(tmp):
    """The sky with the pixels a guest file counts in, and where the clock covers it."""
    shot = weather_scenes(tmp, ["now_clear+0+1"])
    say = {"de": ("x", "y", "Uhr und Datum\nverdecken den Gast", "Horizont: y = H = 236", "W = 520"),
           "en": ("x", "y", "clock and date\nhide the guest", "horizon: y = H = 236", "W = 520")}
    Z, L, T = 3, 110, 90                                        # a pixel, the room to the left and at the top
    w, h, ink = ARC[2], ARC[3], (34, 40, 48)
    font, bold = (ImageFont.truetype(CARLITO["Carlito-" + f], 40) for f in ("Regular", "Bold"))
    for lang, (x, y, clock, ground, wide) in say.items():
        im = Image.new("RGB", (L + w * Z + 60, T + h * Z + 70), "white")
        im.paste(shot("now_clear+0+1", lang).crop(ARC).resize((w * Z, h * Z), Image.NEAREST), (L, T))
        d = ImageDraw.Draw(im, "RGBA")
        for v in range(0, w + 1, 20):
            long = v % 100 == 0
            d.line((L + v * Z, T - (22 if long else 10), L + v * Z, T), fill=ink, width=3)
            if long:
                d.text((L + v * Z, T - 26), str(v), font=font, fill=ink, anchor="mb")
                d.line((L + v * Z, T, L + v * Z, T + h * Z), fill=(255, 255, 255, 70), width=2)
        for v in range(0, h + 1, 20):
            long = v % 100 == 0
            d.line((L - (22 if long else 10), T + v * Z, L, T + v * Z), fill=ink, width=3)
            if long:
                d.text((L - 28, T + v * Z), str(v), font=font, fill=ink, anchor="rm")
                d.line((L, T + v * Z, L + w * Z, T + v * Z), fill=(255, 255, 255, 70), width=2)
        d.text((L + 50 * Z, T - 26), x + " \u2192", font=bold, fill=(27, 94, 140), anchor="mb")
        d.text((L - 28, T + 50 * Z), y + " \u2193", font=bold, fill=(27, 94, 140), anchor="rm")
        d.text((L + w * Z, T + h * Z + 14), wide, font=bold, fill=(27, 94, 140), anchor="ra")
        d.text((L, T + h * Z + 14), ground, font=bold, fill=(27, 94, 140))
        box = [L + 145 * Z, T + 100 * Z, L + 385 * Z, T + 215 * Z]
        d.rectangle(box, fill=(232, 106, 16, 90), outline=(255, 170, 90), width=4)
        d.multiline_text((L + 392 * Z, T + 158 * Z), clock, font=bold, fill="white", anchor="lm", spacing=6)
        save(im, "fig_guest_axes_%s.png" % lang)


# What a guest can be drawn with, one small guest each: the text below it and its "draw", in a field of 130 x 84
ELEMENTS = {"guest_elements": [
    ("fill", False, [{"fill": [30, 66, 50, 16, 74, 48, 100, 22, 94, 68], "color": ["#ffd24a", "#d8641e"]}]),
    ("fill, round 3", False, [{"fill": [30, 66, 50, 16, 74, 48, 100, 22, 94, 68], "round": 3, "color": ["#ffd24a", "#d8641e"]}]),
    ("line, round 4", False, [{"line": [18, 62, 44, 18, 78, 66, 112, 22], "round": 4, "width": 3, "color": ["#ffffff", "#ffd24a"]}]),
    ("line, v x y", False, [{"line": [{"v": [0, 1, 40], "x": "15 + 100 * v", "y": "42 + 24 * v * sin(1080 * v)"}], "width": 2, "color": "#ffffff"}]),
    ("oval", False, [{"oval": [45, 42, 22, 28], "color": ["#ff4a52", "#a2232a"]}, {"oval": [92, 42, 26, 12, -30], "color": "#ffd24a", "alpha": 0.7}]),
    ("glow, wash", True, [{"wash": [40, 42, 40], "color": "#ff9a3c", "alpha": 0.7}, {"glow": [40, 42, 4], "color": "#ffe0a0"},
                          {"glow": [84, 30, 2.5], "color": "#ff3c32"}, {"glow": [106, 54, 2.5], "color": "#3cff82"}]),
    ("group: at, scale, turn", False, [{"times": 3, "as": "i", "repeat": [
        {"at": ["26 + 38 * i", 44], "scale": "0.6 + 0.3 * i", "turn": "-25 * i", "group": [
            {"fill": [-14, 12, 14, 12, 14, -4, 0, -18, -14, -4], "color": ["#f4f6fa", "#b8c4d6"]}, {"fill": [-4, 12, 4, 12, 4, 2, -4, 2], "color": "#8a4a2a"}]}]}]),
    ("repeat, hash", False, [{"times": 28, "as": "i", "repeat": [
        {"oval": ["12 + 106 * hash(i)", "10 + 64 * hash(i + 50)", "1.5 + 4 * hash(i + 90)", "1.5 + 4 * hash(i + 90)"],
         "color": "pick(i, #ffffff, #ffd24a, #ff7a5a, #8ae0c0)", "alpha": 0.9}]}]),
    ("warp", False, [{"line": [14, 10, 14, 80], "width": 2.4, "color": "#5a4632"}, {"warp": ["x", "y + 0.07 * (x - 14) * sin(5 * x + 120)"], "group": [{"times": 5, "as": "i", "repeat": [
        {"fill": [{"v": [0, 1, 12], "x": "15 + 100 * v", "y": "14 + 8 * i"}, {"v": [1, 0, 12], "x": "15 + 100 * v", "y": "22 + 8 * i"}],
         "color": "i % 2 ? #ffffff : #d8303a"}]}]}]),
    ("trail", False, [{"trail": [112, 30, -14], "length": 98, "color": "#ffffff"}, {"fill": [122, 27.5, 106, 29, 100, 24, 103, 31, 97, 33, 108, 33.4, 118, 31], "color": "#f4f6fa"}]),
    ("bird", False, [{"bird": "gull", "at": [66, 42], "span": 92, "heading": 24, "bank": -14, "view": 40, "beat": 60, "flap": 0.4}]),
    ("solid: face, rod, body", False, [
        {"at": [40, 44], "size": 17, "tumble": [8, 24, 28], "sort": True, "solid": [
            {"face": [[1, 1, 1], [-1, 1, 1], [-1, -1, 1], [1, -1, 1]], "color": "#d8303a"}, {"face": [[1, 1, -1], [-1, 1, -1], [-1, -1, -1], [1, -1, -1]], "color": "#d8303a"},
            {"times": 4, "as": "k", "set": {"c": "cos(90 * k)", "s": "sin(90 * k)"}, "repeat": [
                {"face": [["c - s", "s + c", -1], ["c + s", "s - c", -1], ["c + s", "s - c", 1], ["c - s", "s + c", 1]], "color": "#d8303a"},
                {"rod": [["1.03 * c", "1.03 * s", -1], ["1.03 * c", "1.03 * s", 1]], "width": 3, "color": "#ffd24a"}]}]},
        {"at": [96, 42], "size": 46, "heading": 30, "bank": 12, "view": 40, "solid": [
            {"face": [[0.12, 0.05, 0], [-0.04, 0.62, 0.04], [-0.14, 0.62, 0.04], [-0.12, 0.05, 0]], "color": "#dfe6ee"},
            {"face": [[0.12, -0.05, 0], [-0.04, -0.62, 0.04], [-0.14, -0.62, 0.04], [-0.12, -0.05, 0]], "color": "#dfe6ee"},
            {"body": [[-0.5, 0.012], [-0.2, 0.05], [0.2, 0.075], [0.42, 0.05], [0.5, 0.01]], "color": "#3a7ac0"}]}])]}


def elements_figure(tmp):
    """Every kind of shape, painted by the player of tools/guest_sim in the headless browser."""
    sim, (w, h), Z, cols = os.path.join(ROOT, "tools", "guest_sim"), (130, 84), 4, 4
    gull = json.load(open(os.path.join(ROOT, "data", "guests", "gulls.json"), encoding="utf-8"))["birds"]
    jobs = [dict(text=t, dark=dark, file=json.dumps(dict(format=1, id="element", name=dict(de=t, en=t), draw=draw, end="t > 9",
                                                         **(dict(birds=gull) if t == "bird" else {})))) for t, dark, draw in ELEMENTS["guest_elements"]]
    rows, label, gap = -(-len(jobs) // cols), 14, 6
    size = (cols * (w + gap) - gap) * Z, (rows * (h + label + gap) - gap) * Z
    page = os.path.join(tmp, "elements.html")
    with open(page, "w", encoding="utf-8") as f:
        f.write("<!DOCTYPE html><meta charset=utf-8><style>body{margin:0;background:#fff}</style><canvas id=c width=%d height=%d></canvas>"
                "<script>const PW=%d,PH=%d,Z=%d;</script><script>%s</script><script>" % (*size, w, h, Z, open(os.path.join(sim, "player.js"), encoding="utf-8").read())
                + "const G=document.getElementById('c').getContext('2d');%s.forEach((j,n)=>{const X=n%%%d*%d*Z,Y=(n/%d|0)*%d*Z,"
                  "g=new OffscreenCanvas(PW*Z,PH*Z).getContext('2d');"
                  "g.beginPath();g.roundRect(0,0,PW*Z,PH*Z,3*Z);g.clip();const k=g.createLinearGradient(0,0,0,PH*Z);k.addColorStop(0,j.dark?'#0c1230':'#1f5aa8');"
                  "k.addColorStop(1,j.dark?'#1c2448':'#6aa4dc');g.fillStyle=k;g.fillRect(0,0,PW*Z,PH*Z);"
                  "const r=new Guests.Run(new Guests.File(j.file),{W:PW,H:PH,wind:3,side:.9,temp:20,night:0,random:()=>.5,month:6,moon:null,lit:c=>c,dull:c=>c});"
                  "Guests.paint(g,r.picture(1,Z,{shapes:800,points:2000}));G.drawImage(g.canvas,X,Y);G.fillStyle='#222830';G.font=9*Z+'px Consolas,monospace';G.textAlign='center';"
                  "G.fillText(j.text,X+PW*Z/2,Y+(PH+10)*Z);});</script>" % (json.dumps(jobs).replace("</", "<\\/"), cols, w + gap, cols, h + label + gap))
    png = os.path.join(tmp, "elements.png")
    photograph("file:///" + page.replace("\\", "/"), png, size, 1, os.path.join(tmp, "profile_elements"))
    im = written(png)
    for lang in ("de", "en"):
        save(im, "fig_guest_elements_%s.png" % lang)


def editor_figure(tmp):
    """The page tools/guest_sim/build.py makes, with the template open and its balloon in the sky; the list of guests is left out."""
    page = os.path.join(tmp, "editor.html")
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "guest_sim", "build.py"), page], check=True, stdout=subprocess.DEVNULL)
    with open(page, encoding="utf-8") as f:
        text = f.read()
    for lang in ("de", "en"):
        page, png = (os.path.join(tmp, "editor_%s.%s" % (lang, e)) for e in ("html", "png"))
        with open(page, "w", encoding="utf-8") as f:
            f.write(text + "<style>#plugs{display:none}</style><script>setTimeout(()=>{speak('%s');document.querySelectorAll('#sky button')[1].click();"
                           "document.getElementById('new').click();},300);"
                           "setTimeout(()=>{rnd=()=>.2;show(kid(chosen));guest.step(8);render(0);ui();busy=true;},1500);</script>" % lang)  # the balloon beside the clock
        photograph("file:///" + page.replace("\\", "/"), png, (1100, 1500), 1.5, os.path.join(tmp, "profile_editor_" + lang))
        save(written(png), "fig_guest_editor_%s.png" % lang)


def install_figure(tmp):
    """The page that installs from the browser: its first step with a board chosen, without the tool it loads from the internet."""
    spec = importlib.util.spec_from_file_location("web_install", os.path.join(ROOT, "tools", "web_install", "build.py"))
    web = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(web)
    text = re.sub(r'<script type="(importmap|module)".*?</script>', "", web.make_page(""))
    text = text.replace("</body>", "<style>.top,.hero,.note,footer,section:nth-of-type(n+2){display:none!important}main{padding:10px}section:first-of-type{margin-top:0}"
                        "</style><script>document.querySelector('#boards input[value=rgb800e]').click();</script></body>")
    for lang in ("de", "en"):
        page, png = (os.path.join(tmp, "install_%s.%s" % (lang, e)) for e in ("html", "png"))
        with open(page, "w", encoding="utf-8") as f:
            f.write(text)
        photograph("file:///" + page.replace("\\", "/") + "?lang=" + lang, png, (960, 800), 2, os.path.join(tmp, "profile_install_" + lang))
        im = written(png)
        bg = im.getpixel((2, im.height - 3))
        row = next(y for y in range(im.height - 1, 0, -1) if im.getpixel((im.width // 2, y)) != bg)
        save(im.crop((0, 0, im.width, min(im.height, row + 21))), "fig_web_install_%s.png" % lang)


def overview_figure(tmp):
    x0, y0, x1, y1 = OVERVIEW["overview"]
    shot = weather_scenes(tmp, ["day"])
    for lang in ("de", "en"):
        im = Image.open(os.path.join(OUT, lang, "overview.png")).convert("RGB")
        im.paste(framed(shot("day", lang)).resize((x1 - x0, y1 - y0), Image.LANCZOS), (x0, y0))
        save(im, "fig_overview_%s.png" % lang)


def air_figures(tmp):
    import lv_host
    lv_host.pages(tmp, "RGB800", tuple(c["page"] for c in AIR.values()))
    for name, c in ((n, c) for n, c in AIR.items() if wanted(n)):
        for lang in ("de", "en"):
            im = framed(Image.open(os.path.join(tmp, "rgb800_%s_%s.png" % (c["page"], lang))).convert("RGB"))
            save(number(im, c["marks"]), "fig_%s_%s.png" % (name, lang))


# ------------------------------------------------------------------------- status page
WIFI = dict(ssid="MeinHeimnetz", pass_set=True, note="", current="MeinHeimnetz", rssi=-58, ip="192.168.178.57",
            host="wetterdisplay-800.local", scanning=False,
            networks=[dict(ssid="MeinHeimnetz", rssi=-58, open=False), dict(ssid="Gartenhaus", rssi=-69, open=False),
                      dict(ssid="Nachbarn", rssi=-80, open=False), dict(ssid="Gast", rssi=-81, open=True)])
KEYS = dict(ready=True, block=0, free=5, virtual=False, ow="••••a3f9", google="••••Q7xk", aero="••••m2Vd", webpw=True,
            ow_missing=False, job=dict(id=0, state="idle", msg=""))
SETTINGS = dict(tz="Europe/Berlin CET-1CEST,M3.5.0,M10.5.0/3", tz_clock="14:36", pollen_region=10, pollen_part=12, radar_m_per_px=300, radar_step_min=5, radar_span_min=25, radar_frame_ms=200,
                radar_hold_ms=1200, radar_frames=6, radar_frames_max=6, hourly_smooth=0, sky_anim=1, sky_speed=100, sky_guests=2, elbe_station="hamburg_st-pauli",
                star_mag=4, sat_set=2, sat_extra="", page_radar=1, page_hourly=1, page_elbe=0, page_flights=1, page_climate=1,
                page_air=1, nina_on=1, nina_night=1, fa_day=30, night_on=1, night_start="23:00", night_end="07:00", night_wake_min=2)
NINA_STATE = dict(de="keine für Musterstadt, geprüft 14:36", en="none for Musterstadt, checked 14:36")
FA_STATE = dict(de="heute 4 von 30 Abfragen, 3 Strecken gefunden", en="today 4 of 30 queries, 3 routes found")
MQTT = dict(enabled=1, host="192.168.178.20", port=1883, user="wetterdisplay", pass_set=True, base="wetterdisplay-800", interval_s=60,
            mirror=1, connected=True, status="", sent=412, entities=55)
MQTT_STATE = dict(de="verbunden", en="connected")
API = {"/api/secrets": KEYS, "/api/wifi": WIFI}
CARDS = {"keys": "keyform", "wifi": "wifiform", "set": "setform", "pages": "pageform", "night": "nightform",
         "maint": "fw_upload", "mqtt": "mqttform", "guest_card": "guestcard"}      # figure: id of something inside the card


def guest_list(tmp, lang):
    """What /api/guests answers on a mild day in May at half past two, with one guest of the user's own; some of
    them, for all are too many for a picture."""
    sys.path.insert(0, os.path.join(ROOT, "tools", "guest_sim"))
    import check
    own = os.path.join(tmp, "own_" + lang)
    os.makedirs(own, exist_ok=True)
    run = check.test_program("RGB800", os.path.join(tmp, "list_" + lang))
    may = calendar.timegm((2027, 5, 15, 12, 30, 0))
    say = ["lang " + lang, "clock %d 7200" % may, "sky 17 14.5 3 1 1 2027 5 15", "poll 99", "add " + os.path.join(GUEST_FILES, "luftballon.json"), "poll 9", "list"]
    out = subprocess.run([run.exe, "store"], env=dict(run.env, HOST_PLUGINS=own, HOST_GUESTS=os.path.join(ROOT, "data", "guests")), input="\n".join(say) + "\n",
                         capture_output=True, text=True, encoding="utf-8").stdout.splitlines()
    answer = json.loads(out[-1])
    some = ["iss", "aurora", "fireworks", "airliner", "balloon", "buzzard", "camels", "dog", "gulls", "owl", "umbrella", "luftballon"]
    answer["list"] = [g for g in answer["list"] if g["id"] in some]
    return answer


def serve(lang, more={}):
    page = open(os.path.join(ROOT, "web", "index.html"), encoding="utf-8").read()
    only = """<style>body{background:#0b0e12}main{display:block!important;padding:10px!important;max-width:none!important}</style>
<script>(function(){var k=location.hash.slice(1),c=document.getElementById(k).closest("section"),m=document.querySelector("main");
m.innerHTML="";m.appendChild(c);var ns=document.getElementById("nina_state");if(ns)ns.textContent="%s";var mu=document.getElementById("mq_mirror_url");if(mu)mu.textContent="wetterdisplay-800.local/mirror";var fa=document.getElementById("fa_state");if(fa)fa.textContent="%s";document.getElementById("fw_panel")&&(document.getElementById("fw_panel").textContent="ST7262 800×480 RGB");Array.prototype.forEach.call(document.body.children,function(e){
if(e!==m&&e.tagName!="SCRIPT"&&e.tagName!="STYLE")e.style.display="none";});})();</script></body>""" % (NINA_STATE[lang], FA_STATE[lang])
    # the language as the page remembers it, before its own script reads it; the card is
    # cut out after the answers are in
    page = page.replace("<script>", "<script>try{localStorage.setItem('wd_lang','%d')}catch(e){}</script><script>" % (lang == "en"), 1)
    page = page.replace("</body>", "<script>setTimeout(function(){document.write=null;var d=document.createElement('div');d.innerHTML=%s;"
                        "var s=d.querySelector('style');document.head.appendChild(s);(0,eval)(d.querySelector('script').textContent);},1500)</script></body>"
                        % json.dumps(only.replace("</body>", "")).replace("</", "<\\/"))

    class H(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            p = self.path.split("?")[0]
            answers = dict(API, **{"/api/mqtt": dict(MQTT, status=MQTT_STATE[lang])}, **more)
            body, kind = (page.encode(), "text/html; charset=utf-8") if p == "/" else \
                         (json.dumps(answers[p]).encode(), "application/json") if p in answers else \
                         (json.dumps(dict(SETTINGS, lang=int(lang == "en"))).encode(), "application/json") if p == "/api/settings" else (b"", "")
            self.send_response(200 if kind else 404)
            self.send_header("Content-Type", kind or "text/plain")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *a):
            pass

    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s


def photograph(url, png, size, scale, profile):
    """A page as the headless browser shows it after its scripts have run."""
    browser = next((b for b in ("C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
                                "C:/Program Files/Google/Chrome/Application/chrome.exe",
                                shutil.which("chromium") or "", shutil.which("google-chrome") or "") if b and os.path.exists(b)), None)
    if not browser:
        raise SystemExit("no Edge or Chrome found")
    subprocess.run([browser, "--headless=new", "--lang=" + profile[-2:], "--disable-gpu", "--no-first-run", "--hide-scrollbars",
                    "--user-data-dir=" + profile, "--window-size=%d,%d" % tuple(size), "--force-device-scale-factor=%g" % scale,
                    "--virtual-time-budget=6000", "--screenshot=" + png, url],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=90)


def web_figures(tmp):
    for lang in ("de", "en"):
        srv = serve(lang, {"/api/guests": guest_list(tmp, lang)} if wanted("guest_card") else {})
        for name, form in ((n, f) for n, f in CARDS.items() if wanted(n)):
            png = os.path.join(tmp, "%s_%s.png" % (name, lang))
            photograph("http://127.0.0.1:%d/#%s" % (srv.server_address[1], form), png, (1000 if name == "guest_card" else 1200, 900), 2, os.path.join(tmp, "profile_" + lang))
            im = written(png)
            bg = im.getpixel((2, im.height - 3))               # the card ends where the page is empty
            row = next(y for y in range(im.height - 1, 0, -1) if im.getpixel((im.width // 2, y)) != bg)
            save(im.crop((0, 0, im.width, min(im.height, row + 21))), "fig_%s_%s.png" % (name, lang))
        srv.shutdown()


def written(png):
    """Edge may return before it has written the picture."""
    for _ in range(240):
        try:
            return Image.open(png).convert("RGB")
        except OSError:                                        # not there, or only half of it
            time.sleep(0.25)
    raise SystemExit("the browser has written no " + png)


def wanted(name):
    return len(sys.argv) < 2 or name in sys.argv[1:]


def save(im, name):
    """fig_info_de.png is figs/de/info.png."""
    path = os.path.join(OUT, name[-6:-4], name[4:-7] + ".png")
    # a sky has too many colours for a palette, it would show steps
    (im if name[4:-7] in WITH_SKY else im.quantize(255, dither=Image.Dither.NONE)).save(path, optimize=True)
    print("%-18s %4d x %-4d %4d kB" % (name[4:-4], im.width, im.height, os.path.getsize(path) // 1024))


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as t:
        for make, names in ((sky_figures, SKY), (flights_figures, FLIGHTS), (symbols_figures, SYMBOLS), (nina_figures, NINA),
                            (warning_figures, ("warning",)),
                            (weather_figures, WEATHER), (night_symbols_figure, ("night_symbols",)), (part_figures, PARTS), (example_figures, EXAMPLES), (axes_figure, AXES),
                            (elements_figure, ELEMENTS), (editor_figure, ("guest_editor",)), (install_figure, ("web_install",)), (overview_figure, OVERVIEW), (air_figures, AIR), (web_figures, CARDS)):
            if any(wanted(n) for n in names):
                make(t)

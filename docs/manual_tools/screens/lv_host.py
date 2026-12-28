"""LVGL on the PC: renders test sheets and pages with the firmware's own LVGL code.

    python lv_host.py sheet 1 out.png [--panel RGB800]    a test sheet of src/lv_test.cpp
    python lv_host.py pages DIR [--panel DSI1024]         hourly, climate, air, water level, radar
                                                          and the ventilation window, all views,
                                                          both languages, made-up values
    python lv_host.py weather DIR [--panel RGB800]        the weather page, all scenes of
                                                          wx_shot.cpp, both languages

LVGL is the version PlatformIO fetched for the firmware, built with the firmware's
own include/lv_conf.h (LV_HOST: files through stdio from data/) and this panel's two fonts
(src/lv_fonts) into a static library, once per panel and configuration:
.pio/host_lvgl/<panel>-<hash>/liblvgl.a. The pages' LVGL code is then compiled against
mock/lv_port_host.cpp, which renders into page buffers of plain memory in the byte order of
the device, so a picture here has the pixels the device's GET /api/screen.bmp shows.

Needs the MSYS2 compilers (C:/msys64/mingw64/bin, or gcc and g++ in the PATH) and Pillow.
"""
import argparse
import concurrent.futures
import glob
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
MSYS = "C:/msys64/mingw64/bin"


def tool(name):
    t = shutil.which(name) or os.path.join(MSYS, name + ".exe")
    if not os.path.exists(t):
        raise SystemExit("no %s found (PATH or %s)" % (name, MSYS))
    return t


def lvgl_root():
    """LVGL as PlatformIO fetched it for one of the environments."""
    for p in sorted(glob.glob(os.path.join(ROOT, ".pio", "libdeps", "*", "lvgl"))):
        if os.path.exists(os.path.join(p, "lvgl.h")):
            return p
    raise SystemExit("LVGL not found - build the firmware once (pio run -e rgb800c)")


def defines(panel):
    data = os.path.join(ROOT, "data").replace("\\", "/")
    return ["-DPANEL_" + panel, "-DLVGL_TEST", "-DLV_HOST", "-DLV_CONF_INCLUDE_SIMPLE",
            "-DLV_KCONFIG_IGNORE", '-DLV_FS_STDIO_PATH="%s"' % data, "-D_USE_MATH_DEFINES"]


def includes(lv, stubs="mock"):
    return ["-I" + os.path.join(HERE, stubs), "-I" + os.path.join(ROOT, "include"), "-I" + lv]


def library(panel):
    """liblvgl.a for this panel: LVGL's sources and the panel's fonts, compiled once."""
    lv = lvgl_root()
    srcs = sorted(glob.glob(os.path.join(lv, "src", "**", "*.c"), recursive=True))
    fonts = sorted(glob.glob(os.path.join(ROOT, "src", "lv_fonts", "*.c")))
    srcs += fonts
    key = hashlib.sha1()
    for f in [os.path.join(ROOT, "include", "lv_conf.h"), os.path.join(ROOT, "include", "panel_geom.h"),
              os.path.join(lv, "library.json")] + fonts:
        key.update(open(f, "rb").read())
    key.update(" ".join(defines(panel)).encode())
    out = os.path.join(ROOT, ".pio", "host_lvgl", "%s-%s" % (panel, key.hexdigest()[:12]))
    lib = os.path.join(out, "liblvgl.a")
    if os.path.exists(lib):
        return lib
    os.makedirs(out, exist_ok=True)
    gcc = tool("gcc")
    env = dict(os.environ, PATH=os.path.dirname(gcc) + os.pathsep + os.environ["PATH"])

    def compile_one(i_src):
        i, src = i_src
        obj = os.path.join(out, "%04d_%s.o" % (i, os.path.splitext(os.path.basename(src))[0]))
        r = subprocess.run([gcc, "-O2", "-w", "-c", *defines(panel), *includes(lv), src, "-o", obj],
                           env=env, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit("%s:\n%s" % (src, r.stderr[-3000:]))
        return obj

    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as ex:
        objs = list(ex.map(compile_one, enumerate(srcs)))
    rsp = os.path.join(out, "objs.rsp")
    open(rsp, "w").write("\n".join(o.replace("\\", "/") for o in objs))
    subprocess.run([tool("ar"), "rcs", lib, "@" + rsp], check=True, env=env)
    print("built %s from %d sources" % (os.path.relpath(lib, ROOT), len(srcs)))
    return lib


def build(shot, sources, panel, tmp, stubs="mock", more=()):
    """A *_shot.cpp with the given firmware sources (src/...) against LVGL; the .exe."""
    lv = lvgl_root()
    gxx = tool("g++")
    env = dict(os.environ, PATH=os.path.dirname(gxx) + os.pathsep + os.environ["PATH"])
    exe = os.path.join(tmp, shot + ".exe")
    srcs = [os.path.join(HERE, shot + ".cpp"), os.path.join(HERE, "mock", "lv_port_host.cpp")]
    srcs += [os.path.join(ROOT, "src", s) for s in sources]
    srcs += [m for m in more if m.endswith(".cpp")]
    flags = ["-O1", "-w", *defines(panel), *(m for m in more if not m.endswith(".cpp")), *includes(lv, stubs)]
    lib = library(panel)

    def compile_one(i_src):
        obj = os.path.join(tmp, "%s_%d.o" % (shot, i_src[0]))
        r = subprocess.run([gxx, *flags, "-c", i_src[1], "-o", obj], env=env, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit("%s:\n%s" % (i_src[1], r.stderr[-3000:]))
        return obj

    with concurrent.futures.ThreadPoolExecutor(min(12, os.cpu_count() or 4)) as ex:
        objs = list(ex.map(compile_one, enumerate(srcs)))
    subprocess.run([gxx, *objs, lib, "-o", exe], check=True, env=env)
    return exe, env


SOURCES = ["lv_test.cpp", "lv_assets.cpp", "lv_ui.cpp", "lv_paint.cpp"]


def sheet(what, n, png, panel="RGB800"):
    with tempfile.TemporaryDirectory() as tmp:
        exe, env = build("lvtest_shot", SOURCES, panel, tmp, "host")
        ppm = os.path.join(tmp, "sheet.ppm")
        subprocess.run([exe, what, str(n), ppm], check=True, env=env, cwd=tmp)
        Image.open(ppm).save(png)
    print("%s %d -> %s" % (what, n, png))


PAGE_SOURCES = ["lv_assets.cpp", "lv_ui.cpp", "lv_paint.cpp", "gfx.cpp", "i18n.cpp", "climate_log.cpp",
                "airquality.cpp", "elbe.cpp", "vent.cpp", "page_hourly.cpp", "page_climate.cpp", "page_air.cpp",
                "page_elbe.cpp", "page_radar.cpp"]
PAGES = ["hourly", "hourly48", "climate", "climate7", "climate365", "air", "air2", "elbe", "elbewide",
         "radar", "radaralert", "vent", "wait"]
SIZE = {"ILI9488": (480, 320), "RGB800": (800, 480), "RGB1024": (1024, 600), "DSI1024": (1024, 600)}


def radar_frame(panel, path):
    """A radar frame as the firmware holds it: palette indices, then the palette as RGB565.
    The map of the other figures at this panel's size, with three showers on it."""
    im = Image.open(os.path.join(HERE, "map_dwd_800x480.png")).convert("RGB").resize(SIZE[panel], Image.LANCZOS)
    d, w, h = ImageDraw.Draw(im), *im.size
    for x, y, s, c in ((.30, .35, .12, (150, 190, 255)), (.32, .36, .07, (40, 90, 255)), (.33, .37, .03, (255, 230, 0)),
                       (.66, .60, .09, (150, 190, 255)), (.67, .61, .04, (40, 90, 255)), (.52, .22, .05, (150, 190, 255))):
        d.ellipse((w * (x - s), h * (y - s), w * (x + s), h * (y + s)), fill=c)
    im = im.quantize(256, dither=Image.Dither.NONE)
    pal = (im.getpalette() + [0] * 768)[:768]
    with open(path, "wb") as f:
        f.write(im.tobytes())
        for i in range(256):
            f.write(struct.pack("<H", (pal[3 * i] & 0xF8) << 8 | (pal[3 * i + 1] & 0xFC) << 3 | pal[3 * i + 2] >> 3))


def pages(out, panel, names=PAGES):
    os.makedirs(out, exist_ok=True)
    json = next(p for p in glob.glob(os.path.join(ROOT, ".pio", "libdeps", "*", "ArduinoJson", "src")))
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        exe, env = build("pages_shot", PAGE_SOURCES, panel, tmp, "host", ["-DELBE_HOST_TEST", "-I" + json])
        raw = os.path.join(tmp, "frame.raw")
        radar_frame(panel, raw)

        def one(job):
            name, lang = job
            ppm = os.path.join(tmp, "%s_%s.ppm" % job)
            subprocess.run([exe, name, lang, raw, ppm], check=True, env=env, cwd=tmp)
            Image.open(ppm).save(os.path.join(out, "%s_%s_%s.png" % (panel.lower(), name, lang)))
        with concurrent.futures.ThreadPoolExecutor(8) as ex:
            list(ex.map(one, [(n, l) for n in names for l in ("de", "en")]))
    print("%d pages -> %s" % (2 * len(names), out))


WX_SOURCES = ["lv_assets.cpp", "lv_ui.cpp", "lv_paint.cpp", "gfx.cpp", "i18n.cpp", "page_weather.cpp",
              "weather_arc.cpp", "weather_sky.cpp", "sky_guests.cpp", "guest_file.cpp", "guest_store.cpp", "weather_small.cpp", "weather_parts.cpp", "outlook_ui.cpp", "outlook.cpp", "aurora_ui.cpp", "aurora.cpp", "sky.cpp",
              "sat_pass.cpp", "astro.cpp", "vent.cpp", "climate_log.cpp", "nina_ui.cpp"]
WX_SCENES = ["day", "night", "dark", "moonrise", "dawn", "sleet", "co2", "storm", "warned", "warnednight", "info", "empty",
             "outlook", "vent", "sky", "aurora", "traces", "wetnight", "showernight", "drops", "drops_limits", "drops_kept", "drops_one", "drops_shower", "rain", "scrape", "ice", "kp", "info_max", "outlook_scrape", "outlook_ice"]


def weather(out, panel, names=WX_SCENES, flags=(), quiet=False):
    """The scenes of wx_shot.cpp as <panel>_weather_<scene>_<de|en>.png."""
    os.makedirs(out, exist_ok=True)
    json = next(p for p in glob.glob(os.path.join(ROOT, ".pio", "libdeps", "*", "ArduinoJson", "src")))
    sgp = os.path.join(ROOT, "lib", "Sgp4", "src")
    sgps = [os.path.join(sgp, f) for f in sorted(os.listdir(sgp)) if f.endswith(".cpp")]
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        exe, env = build("wx_shot", WX_SOURCES, panel, tmp, "host",
                         ["-DAURORA_HOST_TEST", "-DNINA_HOST_TEST", "-I" + json, "-I" + sgp, *sgps, *flags])

        def one(job):
            ppm = os.path.join(tmp, "%s_%s.ppm" % job)
            r = subprocess.run([exe, *job, ppm, os.path.join(HERE, "kp_example.json")], check=True, env=env, cwd=tmp,
                               capture_output=True, text=True)
            Image.open(ppm).save(os.path.join(out, "%s_weather_%s_%s.png" % ((panel.lower(),) + job)))
            return r.stdout + r.stderr
        with concurrent.futures.ThreadPoolExecutor(8) as ex:
            said = "".join(ex.map(one, [(n, l) for n in names for l in ("de", "en")]))
    if not quiet:
        print("%s%d pages -> %s" % (said, 2 * len(names), out))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("what", choices=["sheet", "pages", "weather"])
    ap.add_argument("args", nargs="+", help="sheet: number and file; pages, weather: directory")
    ap.add_argument("--panel", default="RGB800", choices=sorted(SIZE))
    a = ap.parse_args()
    if a.what == "pages":
        pages(a.args[0], a.panel)
    elif a.what == "weather":
        weather(a.args[0], a.panel)
    else:
        sheet("sheet", int(a.args[0]), a.args[1], a.panel)

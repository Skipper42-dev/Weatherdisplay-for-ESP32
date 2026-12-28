"""Compiles what draws with -O2, everything else stays at the platform's -Os.

    extra_scripts = pre:tools/hot_o2.py   in platformio.ini: before every build

pioarduino puts its own -Os behind the project's flags, so -O2 in build_flags does nothing on
the main environments. -O2 for all of the firmware makes it 208 kB larger, and the boards run
a copy of the code from PSRAM; almost half of that is parsers and the web server, which wait
for the network anyway. So only the files below: LVGL's renderer and fonts, the painter, and the
sky of the weather page, which is painted up to 30 times a second.
Measured on the 7C, 21 Dec 2026: a page is drawn 10-15 % faster (weather 79 -> 70 ms), a radar
frame on the glass takes 74 instead of 86 ms. The guests' shapes (sky_guests.cpp) on the 5" board,
27 Dec 2026: a picture with the cat 26.6 -> 23.8 ms, for 3.6 kB.
Tried, and not in the list: the PNG decoder with radar.cpp (52 -> 51 ms a frame) and the copy to
the panel (26 ms, panel.cpp) gain nothing; guest_file.cpp gains 1 ms a picture for 19 kB, most of
it the reader of the files.

S3_HOT_O2=off in the environment builds everything with -Os, to compare.
"""
import os

Import("env")  # noqa: F821 - from PlatformIO

HOT = ("*/lvgl/src/draw/*", "*/lvgl/src/font/*", "*/src/lv_paint.cpp", "*/src/weather_sky.cpp", "*/src/sky_guests.cpp")


def with_o2(env, node):
    flags = {k: [f for f in env.get(k, []) if str(f) not in ("-Os", "-O2")]
             for k in ("CCFLAGS", "CFLAGS", "CXXFLAGS")}
    flags["CCFLAGS"].append("-O2")
    return env.Object(node, **flags)


if os.environ.get("S3_HOT_O2", "") != "off":
    for pattern in HOT:
        env.AddBuildMiddleware(with_o2, pattern)  # noqa: F821

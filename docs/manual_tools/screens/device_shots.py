"""Photographs every page, view and popup of a display that runs a test build of the LVGL port
([env:rgb800c_lvgl]: GET /api/lvtest and /api/screen.bmp), to see each one as the glass
shows it (docs/LVGL_PORT_PLAN.md, D14).

    python device_shots.py [--host wetterdisplay-800c.local] [--out DIR] [--only name ...]

The pictures hold whatever the display shows - real weather, the network in the info
window - so they go to .pio/golden/<date>_<host>/ by default, which git does not see, and
are not for the repository. Taps go where the weather page of 800 x 480 has its parts; a view that
is switched off or not offered (the aurora symbol, the ventilation window) is skipped by
the display and the picture shows the page instead.
"""
import argparse
import datetime
import io
import os
import time
import urllib.request

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))

# name, the requests that lead there, then the requests that leave it again
W, H = 800, 480
OUTSIDE = (640, 90)                 # opens the next 24 hours
LAST_COLUMN = (680, 390)            # its left half: the star map, with or without the aurora symbol
ARC = (265, 190)                    # opens the info window
STEPS = [
    ("weather",       ["page=0"], []),
    ("weather_outlook", ["tap=%d,%d" % OUTSIDE], ["tap=%d,%d" % (W // 2, H // 4)]),
    ("weather_sky",   ["tap=%d,%d" % LAST_COLUMN], ["tap=%d,%d" % (W - 30, 30)]),
    ("weather_info",  ["tap=%d,%d" % ARC], ["tap=%d,%d" % (W // 2, H // 4)]),
    ("radar",         ["page=1"], []),
    ("hourly",        ["page=2"], []),
    ("hourly_48h",    ["tap=%d,%d" % (W // 2, H // 2)], ["tap=%d,%d" % (W // 2, H // 2)]),
    ("climate",       ["page=3"], []),
    ("climate_2",     ["tap=%d,%d" % (W // 2, H // 2)], []),
    ("climate_3",     ["tap=%d,%d" % (W // 2, H // 2)], ["tap=%d,%d" % (W // 2, H // 2)]),
    ("air",           ["page=4"], []),
    ("air_tomorrow",  ["tap=%d,%d" % (W // 2, H // 2)], ["tap=%d,%d" % (W // 2, H // 2)]),
    ("elbe",          ["page=5"], []),
    ("elbe_wide",     ["tap=%d,%d" % (W // 2, H // 2)], ["tap=%d,%d" % (W // 2, H // 2)]),
    ("flights",       ["page=6"], []),
    ("back",          ["page=0"], []),
]


def get(host, path, timeout=30):
    with urllib.request.urlopen("http://%s%s" % (host, path), timeout=timeout) as r:
        return r.read()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="wetterdisplay-800c.local")
    ap.add_argument("--out", default="")
    ap.add_argument("--wait", type=float, default=3.0, help="seconds between a request and the picture")
    ap.add_argument("--only", nargs="*", default=[])
    a = ap.parse_args()
    out = a.out or os.path.join(ROOT, ".pio", "golden", "%s_%s" % (datetime.date.today().isoformat(),
                                                                    a.host.split(".")[0]))
    os.makedirs(out, exist_ok=True)
    for i, (name, go, leave) in enumerate(STEPS):
        for q in go:
            get(a.host, "/api/lvtest?" + q)
            time.sleep(a.wait)
        if name != "back" and (not a.only or name in a.only):
            im = Image.open(io.BytesIO(get(a.host, "/api/screen.bmp"))).convert("RGB")
            path = os.path.join(out, "%02d_%s.png" % (i, name))
            im.save(path)
            print(os.path.relpath(path, ROOT))
        for q in leave:
            get(a.host, "/api/lvtest?" + q)
            time.sleep(a.wait / 2)


if __name__ == "__main__":
    main()

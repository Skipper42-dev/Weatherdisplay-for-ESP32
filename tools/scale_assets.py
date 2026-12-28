#!/usr/bin/env python3
"""Generates a LittleFS asset set for one panel from the 480x320 originals.

    scale_assets.py <src assets dir> <out dir> --panel 800x480 --font 20
    scale_assets.py <src assets dir> <out dir> --panel 1024x600 --font 26

The moon's pictures and the wind arrow. The weather symbols are not among them:
tools/make_weather_symbols.py draws them in every size, so weather/ is left alone. The
icons tools/make_sun_icons.py draws are to be made again after this one.

HOW THE SCALE FACTORS ARE CHOSEN

Not one factor for everything. Each asset is scaled by whichever of the layout's
own rules governs where it sits, so the artwork tracks the thing around it:

    moon/      SY = SCREEN_H / 320   the moon's height is an SY length
    red-arrow  SY                    the wind rose's ring radius is an SY length
    arrow_up   SF = font_px / 15     drawn inline with text, so it follows the font
    arrow_down SF

Sizes are rounded to even numbers. A BMP row is padded to a multiple of four
bytes, and at 24 bits an even width makes the padding predictable.
"""
import argparse
import os
import shutil
import sys

from PIL import Image

REF_W, REF_H, REF_FONT = 480, 320, 15

#  Which rule governs each path. Checked in order, first match wins.
RULES = [
    ("icons/arrow_up",   "SF"),
    ("icons/arrow_down", "SF"),
    ("icons/",           "SY"),
    ("moon/",            "SY"),
]


def rule_for(rel):
    rel = rel.replace(os.sep, "/")
    for prefix, rule in RULES:
        if rel.startswith(prefix):
            return rule
    return "SY"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--panel", required=True, help="WIDTHxHEIGHT, e.g. 1024x600")
    ap.add_argument("--dir", default=None,
                    help="subdirectory to write under, e.g. pix1024. Defaults to "
                         "pix<WIDTH>, which is what PIX_DIR in panel.h "
                         "expects. Pass an empty string to write at the root.")
    ap.add_argument("--font", required=True, type=int, help="small font px")
    ap.add_argument("--dry-run", action="store_true")
    a = ap.parse_args()

    pw, ph = (int(v) for v in a.panel.lower().split("x"))
    sy = ph / REF_H
    sf = a.font / REF_FONT

    subdir = ("pix%d" % pw) if a.dir is None else a.dir
    print("panel %dx%d, small font %d px, writing under %s"
          % (pw, ph, a.font, subdir + "/" if subdir else "the root"))
    print("  SY = %d/%d = %.3f    SF = %d/%d = %.3f\n"
          % (ph, REF_H, sy, a.font, REF_FONT, sf))

    n, unchanged = 0, 0
    widths = {}
    for dirpath, _, files in os.walk(a.src):
        for f in sorted(files):
            if not f.lower().endswith(".bmp"):
                continue
            src = os.path.join(dirpath, f)
            rel = os.path.relpath(src, a.src)
            if rel.replace(os.sep, "/").startswith(("weather/", "pix")):
                continue                  # drawn for each size; the sets this tool writes
            rule = rule_for(rel)
            k = sy if rule == "SY" else sf

            im = Image.open(src).convert("RGB")
            w = max(2, int(round(im.width * k / 2)) * 2)
            h = max(2, int(round(im.height * k / 2)) * 2)

            same_size = (w, h) == im.size
            if same_size:
                unchanged += 1
            out = os.path.join(a.out, subdir, rel) if subdir \
                else os.path.join(a.out, rel)
            if not a.dry_run:
                os.makedirs(os.path.dirname(out), exist_ok=True)
                if same_size:
                    #  Copied byte for byte, not resampled at 1.0. Pillow would
                    #  re-encode the file and the result is NOT identical - all 54
                    #  differed when this was a resize. For the panel that already
                    #  works, "no change" has to mean no change.
                    shutil.copyfile(src, out)
                else:
                    #  LANCZOS, and nothing after it: sharpening rings around fine detail.
                    im.resize((w, h), Image.LANCZOS).save(out, "BMP")
            widths.setdefault((rel.split("/")[0], im.size, (w, h), rule), 0)
            widths[(rel.split("/")[0], im.size, (w, h), rule)] += 1
            n += 1

    print("%-10s %-10s %-10s %-5s %s" % ("dir", "from", "to", "rule", "files"))
    for (d, s, t, rule), cnt in sorted(widths.items()):
        print("%-10s %-10s %-10s %-5s %d"
              % (d, "%dx%d" % s, "%dx%d" % t, rule, cnt))
    print("\n%d files%s%s" % (n, ", %d unchanged" % unchanged if unchanged else "",
                              " (dry run, nothing written)" if a.dry_run else
                              " -> " + a.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())

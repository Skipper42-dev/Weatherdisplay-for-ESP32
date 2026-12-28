#!/usr/bin/env python3
"""Makes the skies of the weather page: data/pix1024/sky/*.jpg and data/pix800/sky/*.jpg.

    python tools/sky/make_skies.py [sheet.png]      all of them; the sheet shows them together

Each is a picture of the clouds from sky.cpp, which this script compiles, wider than the part of
the page it fills: the firmware lets the clouds drift inside that margin (src/weather_sky.cpp). Where they
stand still (SKY_LEAN) the margin is cut off. The sun itself is not in it, only its light on the
clouds: the firmware sets it where the day has got to. The sizes here have to agree with SKY_IMG_W,
SKY_IMG_H and SKY_TREE_H in include/panel_geom.h.

trees.jpg is no picture: three rows of trees for the fog, near to far, as red, green and blue. Each
says how much of the light a row takes away, 0 to 255.

Needs g++ (in the PATH, or C:/msys64/mingw64/bin), numpy and Pillow.
"""
import os
import shutil
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

#  panel: its folder, picture width and height, margin on each side, pixels per pixel of 800 x 480,
#  and the width that is kept, from the margin on (0: all of it)
PANELS = {"pix1024": (755, 295, 40, 1.25, 0), "pix800": (590, 236, 32, 1.0, 520)}
TREE_ROWS = 76                                 # of 236, up from the horizon

CLOSED = dict(disc=0, glow=.12)
#  sky: the keys of sky.cpp, and the exposure
SKIES = {
    "clear": (dict(cov=.17, th=.8, sc=.26, ero=.55, dens=14, oz=2.2, ox=1.0, si=15, vary=.8, disc=0, glow=.12, zr=.03, zg=.13, zb=.46,
                   hr=.30, hg=.50, hb=.82), .60),
    "clouds": (dict(cov=.40, th=1.2, sc=.21, ero=.5, dens=14, oz=6, ox=4, si=11, vary=.8, disc=0, glow=.12, ao=.15), .70),
    "wind": (dict(cov=.46, th=1.0, sc=.17, ero=.85, dens=12, oz=11, ox=7, si=11, vary=.9, disc=0, glow=.12, ao=.2, stretch=2.6,
                  shear=2.2, zr=.05, zg=.14, zb=.38), .62),
    "rain": (dict(cov=.72, th=1.3, sc=.24, strat=.35, dens=12, ero=.6, si=1.5, ai=2.6, ao=.30, ar=.5, ag=.57, ab=.66, zr=.32,
                  zg=.38, zb=.45, hr=.42, hg=.47, hb=.52, vary=.9, h0=1.0, haze=.035, **CLOSED), .95),
    "downpour": (dict(cov=.74, th=1.9, sc=.19, strat=.25, dens=16, ero=.75, si=1, ai=3.0, ao=.22, ar=.42, ag=.5, ab=.58,
                      zr=.28, zg=.33, zb=.38, hr=.36, hg=.41, hb=.44, vary=1.0, h0=.8, stretch=2.4, shear=1.6, haze=.04, oz=5,
                      **CLOSED), .85),
    "storm": (dict(cov=.74, th=2.6, sc=.16, strat=.15, dens=18, ero=.6, si=.8, ai=2.4, ao=.16, ar=.32, ag=.38, ab=.58, zr=.14,
                   zg=.16, zb=.25, hr=.50, hg=.42, hb=.34, vary=.9, h0=.9, haze=.03, oz=9, **CLOSED), .75),
    "snow": (dict(cov=.85, th=1.1, sc=.22, strat=.6, dens=9, ero=.5, si=.4, ai=1.4, ao=.35, ar=.36, ag=.44, ab=.68, zr=.14,
                  zg=.18, zb=.30, hr=.24, hg=.29, hb=.42, vary=.8, h0=.8, haze=.06, **CLOSED), .9),
    "night": (dict(cov=.22, th=.7, sc=.25, ero=.55, dens=9, sx=370, sy=68, si=.35, ai=.04, ar=.3, ag=.4, ab=.8, sr=.75, sg=.85,
                   sb=1, zr=.003, zg=.006, zb=.020, hr=.012, hg=.020, hb=.045, glow=.02, disc=0, oz=3, ox=2), 1.4),
}


def tone(a):                                   # the filmic curve of Narkowicz (ACES), then gamma
    a = a * (2.51 * a + .03) / (a * (2.43 * a + .59) + .14)
    return np.clip(a, 0, 1) ** (1 / 2.2)


def sky(exe, env, tmp, name, w, h, pad, k):
    keys, exposure = SKIES[name]
    raw = os.path.join(tmp, name + ".f32")
    subprocess.run([exe, raw, str(2 * w), str(2 * h), "pad=%g" % (pad / k)] + ["%s=%g" % i for i in keys.items()],
                   check=True, env=env)
    a = tone(np.fromfile(raw, np.float32).reshape(2 * h, 2 * w, 3) * exposure)
    a = a.reshape(h, 2, w, 2, 3).mean((1, 3))
    return Image.fromarray((a * 255 + .5).astype(np.uint8))


def trees(w, h, k):
    r, n = np.random.default_rng(31), 4        # drawn n times as large, then averaged down
    rows = []
    for lo, hi, gap, base in ((40, 60, 58, 0), (24, 37, 27, 7), (12, 20, 14, 13)):
        im = Image.new("L", (w * n, h * n))
        d = ImageDraw.Draw(im)
        x = -30.
        while x < w / k + 30:
            t, cx, y0 = (lo + (hi - lo) * r.random()) * k * n, x * k * n, (h - base * k) * n
            if r.random() < .45:               # a fir
                m = int(13 + 4 * r.random())
                for i in range(m):
                    u = i / m
                    y, hw, s = y0 - t * (.06 + .94 * u), t * .23 * (1 - u) ** .85 * (.8 + .35 * r.random()), t * .085
                    d.polygon([(cx - hw, y + s * .55 * r.random()), (cx - hw * .35, y - s * .4), (cx, y - s * 1.5),
                               (cx + hw * .35, y - s * .4), (cx + hw, y + s * .55 * r.random())], fill=255)
                d.line((cx, y0, cx, y0 - t), fill=255, width=max(1, int(t * .018)))
            else:                              # a broad-leaved one: a trunk, and tufts in an oval
                cw, ch, cy = t * (.25 + .12 * r.random()), t * .40, y0 - t * .60
                d.line((cx, y0, cx, cy), fill=255, width=max(2, int(t * .05)))
                for side in (-1, 1):
                    d.line((cx, y0 - t * .24, cx + side * cw * .55, cy), fill=255, width=max(1, int(t * .025)))
                for _ in range(150):
                    a, q, s = r.random() * 6.283, np.sqrt(r.random()), t * (.030 + .035 * r.random())
                    px, py = cx + np.cos(a) * q * cw * (1 + .22 * np.sin(a) * q), cy + np.sin(a) * q * ch
                    d.ellipse((px - s, py - s, px + s, py + s), fill=255)
            x += gap * (.45 + 1.1 * r.random())
        if base:
            d.rectangle((0, (h - (base + 1) * k) * n, w * n, h * n), fill=255)
        rows.append(im.resize((w, h), Image.BOX))
    return Image.merge("RGB", rows)


def main():
    gxx = shutil.which("g++") or "C:/msys64/mingw64/bin/g++.exe"
    env = dict(os.environ, PATH=os.path.dirname(gxx) + os.pathsep + os.environ["PATH"])
    sheet = []
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "sky.exe")
        subprocess.run([gxx, "-O3", "-ffast-math", "-std=c++20", "-o", exe, os.path.join(HERE, "sky.cpp"), "-static"],
                       check=True, env=env)
        for folder, (w, h, pad, k, keep) in PANELS.items():
            out = os.path.join(ROOT, "data", folder, "sky")
            os.makedirs(out, exist_ok=True)
            pics = {n: (sky(exe, env, tmp, n, w, h, pad, k), dict(quality=90)) for n in SKIES}
            #  the rows keep their own resolution: they are three pictures, not one in colour
            pics["trees"] = trees(w, int(TREE_ROWS * k), k), dict(quality=85, subsampling=0)
            for n, (im, how) in pics.items():
                if keep:
                    im = im.crop((pad, 0, pad + keep, im.height))
                f = os.path.join(out, n + ".jpg")
                im.save(f, "JPEG", optimize=True, **how)      # baseline: the decoder knows no other
                print("%-28s %4d x %3d  %6d B" % (os.path.relpath(f, ROOT), *im.size, os.path.getsize(f)))
                sheet.append(Image.open(f).convert("RGB"))
    if len(sys.argv) > 1:
        s = Image.new("RGB", (2 * 760, 300 * ((len(sheet) + 1) // 2)))
        for i, im in enumerate(sheet):
            s.paste(im, (i % 2 * 760, i // 2 * 300))
        s.save(sys.argv[1])


if __name__ == "__main__":
    main()

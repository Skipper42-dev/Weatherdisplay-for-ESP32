#!/usr/bin/env python3
"""Draws the weather symbols of the forecast: clouds with light and shadow, sun and moon.

    python tools/make_weather_symbols.py              all symbols, for all panels
    python tools/make_weather_symbols.py sheet.png    ... and a sheet with all of them
    python tools/bmp_to_lvgl.py assets data           afterwards: the files the firmware reads

Writes symbXX.bmp into assets/weather (64 x 48), assets/pix800/weather (96 x 72) and
assets/pix1024/weather (120 x 90), each size drawn for itself, not scaled. drawWeather()
(src/gfx.cpp) says which weather gets which number; "n" is the night version with the moon.

All shapes are described here, in a picture of 128 x 96 units, on the page's black. The
light comes from the upper left: a cloud is a heap of spheres, the sun a ball with eight
rounded rays. Rays that a cloud or the fog would cut are left out. How much falls: 1, 2, 3 or
5 drops, 1, 2 or 3 flakes. Drawn 6 times oversized, reduced with an area filter.

Needs Pillow, NumPy and SciPy.
"""
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SETS = (("assets/weather", 64), ("assets/pix800/weather", 96), ("assets/pix1024/weather", 120))
UW, UH, OVER = 128, 96, 6              # the picture in units, the oversampling

SYMBOLS = ("01 01n 02 02n 03 03n 04 04n 05 42 42n 61 62 62n 63 64 64n 65 65n 66 68 68n 69 73 75 75n 76 78 78n "
           "79 85 86 92 92n 93").split()


def spec(name):
    """What a symbol is made of: sun (x, y, radius), clouds from back to front (x, y, scale,
    tone), and what falls: rain or snow (how many), mix (both), bolt, fog."""
    alone = lambda tone: [(19, 5, .90, tone)]                  # a cloud with something falling
    before = lambda tone: [(27, 14, .79, tone)]                # ... and the sun behind it
    low = (44, 28.5, 13.6)
    s = {
        "01": dict(sun=(64, 48, 23)),
        "02": dict(sun=(54, 43, 21), clouds=[(58, 47, .60, "white")]),
        "03": dict(sun=(46, 36, 18), clouds=[(29, 31, .86, "white")]),
        "04": dict(sun=(41, 32, 15.5), clouds=[(51, 14, .62, "grey"), (21, 32, .86, "pale")]),
        "05": dict(clouds=[(48, 12, .70, "dark"), (14, 25, .92, "grey")]),
        "42": dict(sun=(64, 38, 19), fog=True),
        "61": dict(clouds=alone("grey"), rain=1),
        "63": dict(clouds=alone("grey"), rain=2),
        "66": dict(clouds=alone("grey"), rain=3),
        "69": dict(clouds=alone("dark"), rain=5),
        "62": dict(sun=low, clouds=before("pale"), rain=1),
        "64": dict(sun=low, clouds=before("pale"), rain=2),
        "65": dict(sun=low, clouds=before("pale"), rain=3),
        "68": dict(sun=low, clouds=before("grey"), rain=5),
        "73": dict(clouds=alone("pale"), snow=1),
        "76": dict(clouds=alone("pale"), snow=2),
        "79": dict(clouds=alone("grey"), snow=3),
        "75": dict(sun=low, clouds=before("pale"), snow=2),
        "78": dict(sun=low, clouds=before("grey"), snow=3),
        "85": dict(sun=low, clouds=before("pale"), mix=True),
        "86": dict(clouds=alone("grey"), mix=True),
        "92": dict(sun=low, clouds=before("grey"), bolt=True),
        "93": dict(clouds=alone("dark"), bolt=True),
    }[name.rstrip("n")]
    return dict(s, night=name.endswith("n"), clouds=s.get("clouds", []))


def rgb(h):
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float) / 255


def smooth(a, b, t):
    q = np.clip((t - a) / (b - a), 0, 1)
    return q * q * (3 - 2 * q)


class Canvas:
    """The oversized picture, black. x and y are each pixel's place in units."""

    def __init__(self, width):
        self.size = (width, width * 3 // 4)
        self.k = width * OVER / UW
        self.w, self.h = self.size[0] * OVER, self.size[1] * OVER
        self.c = np.zeros((self.h, self.w, 3))
        y, x = np.mgrid[0:self.h, 0:self.w]
        self.x, self.y = (x + .5) / self.k, (y + .5) / self.k

    def mask(self, *shapes):
        """Coverage of shapes, each a function of (draw, k)."""
        im = Image.new("L", (self.w, self.h))
        d = ImageDraw.Draw(im)
        for s in shapes:
            s(d, self.k)
        return np.asarray(im, float) / 255

    def put(self, m, col, a=1.0):
        m = (m * a)[..., None]
        self.c = self.c * (1 - m) + col * m

    def light(self, m, col, a=1.0):
        self.c = 1 - (1 - self.c) * (1 - np.clip(m * a, 0, 1)[..., None] * col)

    def blur(self, m, units):
        return gaussian_filter(m, units * self.k)

    def down(self, y0, y1, a, b):
        """Colour a at y0 running into b at y1."""
        t = np.clip((self.y - y0) / (y1 - y0), 0, 1)[..., None]
        return rgb(a) * (1 - t) + rgb(b) * t

    def image(self):
        px = (np.clip(self.c, 0, 1) * 255 + .5).astype("uint8")
        return Image.fromarray(px).resize(self.size, Image.BOX)


# ----- shapes ----------------------------------------------------------------------------------
def disc(x, y, r):
    return lambda d, k: d.ellipse(((x - r) * k, (y - r) * k, (x + r) * k, (y + r) * k), fill=255)


def poly(pts):
    return lambda d, k: d.polygon([(x * k, y * k) for x, y in pts], fill=255)


def stroke(p, q, w):
    def f(d, k):
        d.line([(x * k, y * k) for x, y in (p, q)], fill=255, width=max(1, round(w * k)), joint="curve")
        for x, y in (p, q):
            disc(x, y, w / 2)(d, k)
    return f


def box(x0, y0, x1, y1, r):
    return lambda d, k: d.rounded_rectangle((x0 * k, y0 * k, x1 * k, y1 * k), r * k, fill=255)


def star(x, y, r):
    a = [i * math.pi / 4 - math.pi / 2 for i in range(8)]
    return poly([(x + (r, r * .30)[i % 2] * math.cos(v), y + (r, r * .30)[i % 2] * math.sin(v))
                 for i, v in enumerate(a)])


def drop(x, y, length, w):
    """Falling to the lower left: the tip above, round below."""
    a = [math.pi * i / 24 for i in range(25)]
    pts = [(w / 2 * math.cos(v), length - w / 2 + w / 2 * math.sin(v)) for v in a] + [(0, 0)]
    return poly([(x + q - .42 * r, y + r) for q, r in pts])


def flake(x, y, r):
    lines = []
    for i in range(6):
        a = math.pi / 6 + i * math.pi / 3
        cx, cy = math.cos(a), math.sin(a)
        lines.append(stroke((x, y), (x + r * cx, y + r * cy), 2.5))
        for side in (-1, 1):
            b = a + side * math.pi / 3.2
            p = (x + .52 * r * cx, y + .52 * r * cy)
            lines.append(stroke(p, (p[0] + .36 * r * math.cos(b), p[1] + .36 * r * math.sin(b)), 2.5 * .85))
    return lines


# ----- the clouds --------------------------------------------------------------------------------
#  Spheres (x, y, radius) of a cloud 100 wide whose base is at 62; the last six stand in front.
PUFFS = [(15, 49, 13), (24, 38, 14), (36, 28, 16), (52, 22, 21), (68, 30, 16), (79, 38, 14), (87, 49, 13),
         (33, 47, 16), (50, 42, 20), (68, 48, 16), (58, 33, 14), (42, 37, 13)]
FRONT = 7
TONES = {"white": ("8FA3BF", "FFFFFF"), "pale": ("71859F", "F1F5FA"),
         "grey": ("4A5A70", "C5D0DD"), "dark": ("303C4E", "95A4B8")}          # in the shade, in the light
#  A cloud's outline in short, for the rays it would cut.
OUTLINE = [(19, 45, 17), (33, 31, 17), (52, 25, 24), (72, 34, 18), (83, 45, 17), (45, 44, 18), (64, 46, 16)]


def cloud_shadow(c, x, y, s, grow):
    m = c.mask(*[disc(x + px * s, y + py * s, r * s + grow) for px, py, r in OUTLINE],
               box(x + 2 * s - grow, y + 34 * s - grow, x + 100 * s + grow, y + 62 * s + grow, 14 * s + grow))
    return m * (c.y < y + 62 * s + grow)


def cloud(c, x, y, s, tone, sun):
    """Coverage and colour of a cloud; sun: (x, y, radius) of a sun that shines on it, or None."""
    nx, ny, m = np.zeros_like(c.x), np.zeros_like(c.x), np.zeros_like(c.x)
    top = nx - 1e9                                            # the nearest sphere's height
    for i, (px, py, r) in enumerate(PUFFS):
        r *= s
        dx, dy = (c.x - (x + px * s)) / r, (c.y - (y + py * s)) / r
        q = 1 - dx * dx - dy * dy
        z = np.where(q > 0, np.sqrt(np.maximum(q, 0)) * r + (6 * s if i >= FRONT else 0), -1e9)
        nx, ny = np.where(z > top, dx, nx), np.where(z > top, dy, ny)
        top = np.maximum(z, top)
        m = np.maximum(m, np.clip(q * r * c.k / 2 + .5, 0, 1))
    base = y + 62 * s
    m = np.maximum(m * c.mask(box(x + s, y - 20 * s, x + 101 * s, base, 13 * s)),
                   c.mask(box(x + 3 * s, y + 44 * s, x + 99 * s, base, 11 * s)))

    #  Soft folds between the spheres, then the light.
    nx, ny = np.where(top < -1e8, 0, nx), np.where(top < -1e8, .8, ny)
    soft = 2.1 * max(s, .7)
    w = np.maximum(c.blur(m, soft), 1e-3)
    nx, ny = c.blur(nx * m, soft) / w, c.blur(ny * m, soft) / w
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, .02, 1))
    li = .10 + .90 * smooth(.05, .95, np.clip(-.42 * nx - .72 * ny + .55 * nz, 0, 1))
    li = (li * (1 - .42 * smooth(y + 34 * s, base, c.y)))[..., None]
    lo, hi = (rgb(t) for t in TONES[tone])
    col = lo * (1 - li) + hi * li
    if sun:
        d = np.hypot(c.x - sun[0], c.y - sun[1])
        g = (1 - smooth(sun[2] * .7, sun[2] * 2.7, d)) * np.clip(1 - nz * .75, 0, 1)
        col = 1 - (1 - col) * (1 - g[..., None] * rgb("FFB13B") * .95)
    return m, col


# ----- sun and moon --------------------------------------------------------------------------------
def draw_sun(c, x, y, r, s, fade):
    r *= .98
    c.light(np.exp(-np.maximum(np.hypot(c.x - x, c.y - y) - r, 0) / (r * .45)) * fade, rgb("FF9A1F"), .42)

    hidden = (c.y > y + 10) * 1.0 if s.get("fog") else np.zeros_like(c.x)
    for cx, cy, scale, _ in s["clouds"]:
        hidden = np.maximum(hidden, cloud_shadow(c, cx, cy, scale, 1.5))
    for i in range(8):
        a = i * math.pi / 4
        w = .30 * r
        m = c.mask(stroke(*[(x + v * r * math.cos(a), y + v * r * math.sin(a)) for v in (1.38, 1.68)], w))
        if (m * hidden).sum() >= .15 * m.sum():
            continue
        across = ((c.x - x) * -math.sin(a) + (c.y - y) * math.cos(a)) / (w / 2)
        lit = 1 if -math.sin(a) * .42 + math.cos(a) * .72 < 0 else -1
        li = np.clip(.62 + .42 * across * lit, 0, 1)[..., None]
        c.put(m, rgb("F79A18") * (1 - li) + rgb("FFE88C") * li)

    nx, ny = (c.x - x) / r, (c.y - y) / r
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0, 1))
    li = np.clip(-.42 * nx - .60 * ny + .68 * nz, 0, 1)[..., None]
    q = smooth(-.10, .56, li)
    col = rgb("F99A17") * (1 - q) + rgb("FFD046") * q
    q = smooth(.50, 1.0, li)
    col = col * (1 - q) + rgb("FFFAD8") * q
    rim = (1 - smooth(0, .20, nz))[..., None] * np.clip(-.6 * nx - .8 * ny, 0, 1)[..., None] * .55
    c.put(c.mask(disc(x, y, r)), col * (1 - rim) + rgb("FFF0B4") * rim)


def draw_moon(c, x, y, r, s, fade):
    r *= 1.10
    m = c.mask(disc(x, y, r)) * (1 - c.mask(disc(x + .46 * r, y - .30 * r, r * .86)))
    c.light(np.exp(-np.maximum(np.hypot(c.x - x, c.y - y) - r * .55, 0) / (r * .50)) * fade, rgb("8FA6D8"), .20)
    shade = 1 - .18 * np.clip((c.x - (x - r)) / (r * 1.2), 0, 1)[..., None]
    c.put(m, c.down(y - r, y + r, "FFFBE6", "D9C083") * shade)
    if not s["clouds"] and not s.get("fog"):
        c.light(c.mask(star(94, 26, 7.5), star(104, 49, 4.8), star(82, 13, 3.8)), rgb("FFFFFF"))


# ----- what falls -----------------------------------------------------------------------------------
def falling(s):
    """Drops (x, y, length, width), flakes (x, y, radius) and the bolt's place under the front cloud."""
    x, y, scale, _ = s["clouds"][-1]
    b = y + 62 * scale
    at = lambda f: x + f * 100 * scale
    drops = {1: [(at(.56), b + 4, 21, 7.8)],
             2: [(at(.42), b + 5, 19, 7), (at(.70), b + 5, 19, 7)],
             3: [(at(.29), b + 4, 21, 7.6), (at(.56), b + 7, 21, 7.6), (at(.83), b + 4, 21, 7.6)],
             5: [(at(f), b + (3, 7)[i % 2], 23.5, 7.4) for i, f in enumerate((.20, .40, .60, .80, .99))]
             }.get(s.get("rain"), [])
    flakes = {1: [(at(.5), b + 15, 11)],
              2: [(at(.30), b + 14, 10.5), (at(.68), b + 17, 10.5)],
              3: [(at(.17), b + 13, 10), (at(.50), b + 17.5, 10), (at(.83), b + 13, 10)]
              }.get(s.get("snow"), [])
    if s.get("mix"):
        drops, flakes = [(at(.27), b + 4, 20, 7.4), (at(.93), b + 4, 20, 7.4)], [(at(.54), b + 16, 11)]
    if s.get("bolt"):
        drops = [(at(.24), b + 4, 19, 7), (at(.92), b + 4, 19, 7)]
    return drops, flakes, (at(.50) - 8, b - 4) if s.get("bolt") else None


def draw_falling(c, s):
    drops, flakes, bolt = falling(s)
    for x, y, length, w in drops:
        c.put(c.mask(drop(x, y, length, w)), c.down(y + 2, y + length, "BFE6FF", "1F7DF2"))
        spot = disc(x - .42 * (length - w * .75) - w * .16, y + length - w * .72, w * .17)
        c.light(c.blur(c.mask(spot), .25), rgb("FFFFFF"), .9)
    for x, y, r in flakes:
        m = c.mask(*flake(x, y, r))
        c.light(c.blur(m, 1.8), rgb("5FB4FF"), .55)
        c.put(m, c.down(y - r, y + r, "FFFFFF", "BFE4FF"))
    if bolt:
        shape = [(9, 0), (0, 17), (7, 17), (2, 33), (18, 12), (10.5, 12), (16, 0)]
        m = c.mask(poly([(bolt[0] + 1.03 * x, bolt[1] + 1.03 * y) for x, y in shape]))
        c.put(np.clip(c.blur(m, 1.2) * 2.2, 0, 1), rgb("000000"), .55)
        c.light(c.blur(m, 3.2), rgb("FFB52E"), .85)
        c.put(m, c.down(bolt[1] + 1, bolt[1] + 37, "FFF7B0", "FFA915"))


def draw_fog(c, y):
    for i, (x0, x1, a) in enumerate(((20, 100, .95), (30, 114, .85), (14, 92, .75))):
        yy = y + 12 + i * 12.5
        m = c.mask(stroke((x0, yy), (x1, yy), 7.6))
        c.put(np.clip(c.blur(m, 2.0) * 1.3, 0, 1), rgb("000000"), .8)
        c.put(m, c.down(yy - 4, yy + 4, "F4F7FB", "8295AE"), a)


def symbol(name, width):
    c, s = Canvas(width), spec(name)
    if "sun" in s:
        x, y, r = s["sun"]
        #  The glow ends before the edge of the picture.
        fade = 1 - smooth(r * .9, min(x, y, UW - x, UH - y), np.hypot(c.x - x, c.y - y))
        (draw_moon if s["night"] else draw_sun)(c, x, y, r, s, fade)
    for x, y, scale, tone in s["clouds"]:
        m, col = cloud(c, x, y, scale, tone, None if s["night"] else s.get("sun"))
        c.put(np.clip(c.blur(m, 1.6) * 1.25, 0, 1), rgb("000000"), .55)
        c.put(m, col)
    if s.get("fog"):
        draw_fog(c, s["sun"][1])
    if s["clouds"]:
        draw_falling(c, s)
    return c.image()


def main():
    names = SYMBOLS * len(SETS)
    widths = [w for _, w in SETS for _ in SYMBOLS]
    with ProcessPoolExecutor(min(10, os.cpu_count() or 4)) as ex:
        done = list(ex.map(symbol, names, widths))
    for i, (folder, _) in enumerate(SETS):
        for name, im in zip(SYMBOLS, done[i * len(SYMBOLS):]):
            im.save(os.path.join(ROOT, folder, "symb%s.bmp" % name), "BMP")
    print("%d symbols in %d sizes" % (len(SYMBOLS), len(SETS)))
    if len(sys.argv) > 1:
        w, h = done[-1].size
        sheet = Image.new("RGB", (8 * (w + 6) + 6, -(-len(SYMBOLS) // 8) * (h + 18) + 6), (58, 62, 70))
        d = ImageDraw.Draw(sheet)
        for i, name in enumerate(SYMBOLS):
            x, y = 6 + i % 8 * (w + 6), 6 + i // 8 * (h + 18)
            sheet.paste(done[-len(SYMBOLS):][i], (x, y))
            d.text((x + 2, y + h + 2), name, fill=(255, 255, 255))
        sheet.save(sys.argv[1])


if __name__ == "__main__":
    main()

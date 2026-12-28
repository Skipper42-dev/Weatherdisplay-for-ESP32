#!/usr/bin/env python3
"""Draws the weather page's icons for sunrise and sunset, moonrise and moonset, and for
the readings.

    python tools/make_sun_icons.py          from the project folder

Writes, for each panel size, the two files the firmware loads at boot:

    assets/icons/arrow_up.bmp,  assets/icons/arrow_down.bmp      480 x 320
    assets/pix800/icons/...                                         800 x 480
    assets/pix1024/icons/...                                       1024 x 600

and beside them moonrise.bmp, moonset.bmp and the box_*.bmp symbols of the readings
(thermometer and barometer are not shown any more). The sun files keep the arrows' names, so
neither the firmware nor the asset lookup has to change. Then make the .bin files
(tools/bmp_to_lvgl.py) and upload them with "pio run -t uploadfs".

The design is a half sun on the horizon, with rays and a chevron: pointing up
and yellow for sunrise, pointing down and orange for sunset. It is drawn on a
26 x 22 grid, scaled with the panel's small font (15, 20 or 26 px, so the
800 x 480 size is the grid itself), rendered 16 times oversized and reduced
with an area filter onto black. That gives clean anti-aliased edges against the
page's black background, the same way the other artwork was prepared.

Needs Pillow (pip install pillow).
"""
import os

from PIL import Image, ImageDraw

GRID_W, GRID_H = 26, 22          # design units; 1 unit = 1 px at font 20
OVERSAMPLE = 16

RISE = (0xFF, 0xD2, 0x00)        # warm yellow
SET = (0xFF, 0x8C, 0x1A)         # orange
HORIZON = (0x8A, 0x8A, 0x8A)     # the box's grey, a little lighter

# (folder, small-font px) per panel
PANELS = [("assets/icons", 15), ("assets/pix800/icons", 20), ("assets/pix1024/icons", 26)]


def render(rising, font_px):
    scale = font_px / 20.0
    w = max(1, round(GRID_W * scale))
    h = max(1, round(GRID_H * scale))
    k = OVERSAMPLE
    big = Image.new("RGB", (w * k, h * k), (0, 0, 0))
    d = ImageDraw.Draw(big)
    # design units -> oversampled pixels; the grid is fitted to the rounded size
    sx, sy = w * k / GRID_W, h * k / GRID_H

    def P(x, y):
        return (x * sx, y * sy)

    def dot(x, y, width, col):
        r = width * sx / 2
        cx, cy = P(x, y)
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col)

    def line(pts, width, col):
        """A polyline with round caps and joins."""
        px = [P(x, y) for x, y in pts]
        d.line(px, fill=col, width=max(1, round(width * sx)))
        for x, y in pts:
            dot(x, y, width, col)

    col = RISE if rising else SET

    # chevron: up for sunrise, down for sunset
    if rising:
        line([(10, 4), (13, 1.2), (16, 4)], 1.6, col)
    else:
        line([(10, 1.2), (13, 4), (16, 1.2)], 1.6, col)

    # half disc, centre on the horizon
    cx, cy, r = 13, 18, 6
    x0, y0 = P(cx - r, cy - r)
    x1, y1 = P(cx + r, cy + r)
    d.pieslice([x0, y0, x1, y1], 180, 360, fill=col)

    # rays
    for (a, b) in [((13, 8.5), (13, 10.5)),
                   ((5.5, 11), (7, 12.4)), ((20.5, 11), (19, 12.4)),
                   ((2.5, 16), (4.5, 16)), ((21.5, 16), (23.5, 16))]:
        line([a, b], 1.5, col)

    # horizon
    line([(1, 19.6), (25, 19.6)], 1.4, HORIZON)

    return big.resize((w, h), Image.BOX)


MOON_RISE = (0xD8, 0xE6, 0xFF)  # moonlight
MOON_SET = (0x8E, 0xA6, 0xC9)   # the same, dimmed


def render_moon(rising, font_px):
    """Moonrise / moonset: a crescent just above the horizon with the same chevron
    and horizon as the suns, in moonlight blue. The 480 x 320 panel has the narrow
    form: chevron, small crescent and horizon in an 8 x 16 cell."""
    narrow = font_px <= 15
    gw = 8 if narrow else GRID_W
    scale = font_px / 20.0
    w = 8 if narrow else max(1, round(GRID_W * scale))
    h = 16 if narrow else max(1, round(GRID_H * scale))
    k = OVERSAMPLE
    big = Image.new("RGB", (w * k, h * k), (0, 0, 0))
    d = ImageDraw.Draw(big)
    sx, sy = w * k / gw, h * k / GRID_H

    def P(x, y):
        return (x * sx, y * sy)

    def dot(x, y, width, col):
        r = width * sx / 2
        cx, cy = P(x, y)
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col)

    def line(pts, width, col):
        d.line([P(x, y) for x, y in pts], fill=col, width=max(1, round(width * sx)))
        for x, y in pts:
            dot(x, y, width, col)

    col = MOON_RISE if rising else MOON_SET
    cx = gw / 2
    a = 2.6 if narrow else 3
    if rising:
        line([(cx - a, 4), (cx, 1.2), (cx + a, 4)], 1.6, col)
    else:
        line([(cx - a, 1.2), (cx, 4), (cx + a, 1.2)], 1.6, col)

    # crescent: a disc with an offset disc cut out of it, opening to the upper right
    r = 3.4 if narrow else 5.6
    my = 17.6 - r
    x0, y0 = P(cx - r, my - r)
    x1, y1 = P(cx + r, my + r)
    d.ellipse([x0, y0, x1, y1], fill=col)
    ox, oy, rr = cx + r * 0.55, my - r * 0.35, r * 0.88
    x0, y0 = P(ox - rr, oy - rr)
    x1, y1 = P(ox + rr, oy + rr)
    d.ellipse([x0, y0, x1, y1], fill=(0, 0, 0))

    if not narrow:                       # two small stars where the sun has rays
        for x, y in ((4.0, 10.0), (21.5, 13.5)):
            dot(x, y, 1.6, col)

    line([(0.6 if narrow else 1, 19.6), (gw - (0.6 if narrow else 1), 19.6)], 1.4, HORIZON)
    return big.resize((w, h), Image.BOX)


# ----- the symbols of the readings, in the same style ---------------------
# Drawn on a 14 x 14 grid (the 480 x 320 size) and scaled with the small font, so
# 14, 18 and 24 px. Line work in the horizon's grey, one accent colour each, like
# the sun icons: the colour carries the meaning, the grey the shape.
BOX_GRID = 14
LINE = (0x9A, 0x9A, 0x9A)
RED = (0xFF, 0x5A, 0x3C)
SUNY = (0xFF, 0xD2, 0x00)
OXY = (0xE8, 0x50, 0x3A)
CARBON = (0xC8, 0xC8, 0xC8)
WATER = (0x5F, 0xB6, 0xFF)


def render_box(name, font_px):
    n = max(1, round(BOX_GRID * font_px / 15))
    k = OVERSAMPLE
    big = Image.new("RGB", (n * k, n * k), (0, 0, 0))
    d = ImageDraw.Draw(big)
    u = n * k / BOX_GRID                 # one grid unit in oversampled pixels

    def P(x, y):
        return (x * u, y * u)

    def disc(x, y, r, col):
        d.ellipse([(x - r) * u, (y - r) * u, (x + r) * u, (y + r) * u], fill=col)

    def ring(x, y, r, w, col):
        d.ellipse([(x - r) * u, (y - r) * u, (x + r) * u, (y + r) * u], outline=col,
                  width=max(1, round(w * u)))

    def line(pts, w, col):
        d.line([P(x, y) for x, y in pts], fill=col, width=max(1, round(w * u)))
        for x, y in pts:
            disc(x, y, w / 2, col)

    def drop(cx, cy, r, col):
        """A teardrop: a disc with a point on top, the sides tangent to the disc."""
        disc(cx, cy, r, col)
        tip = cy - 2.1 * r
        import math
        a = math.asin(r / (cy - tip))
        tx = r * math.cos(a)
        ty = cy - r * math.sin(a)
        d.polygon([P(cx, tip), P(cx - tx, ty), P(cx + tx, ty)], fill=col)

    if name == "thermo":
        d.rounded_rectangle([5.1 * u, 0.9 * u, 8.9 * u, 9.6 * u], radius=1.9 * u,
                            outline=LINE, width=max(1, round(1.1 * u)))
        disc(7, 10.6, 2.7, RED)
        line([(7, 4.2), (7, 10)], 1.4, RED)
    elif name == "baro":
        ring(7, 7, 5.9, 1.1, LINE)
        for ang in (-135, -90, -45, 0, 45, 135):          # a few scale ticks
            import math
            a = math.radians(ang)
            line([(7 + 4.1 * math.cos(a), 7 + 4.1 * math.sin(a)),
                  (7 + 4.8 * math.cos(a), 7 + 4.8 * math.sin(a))], 0.7, LINE)
        line([(7, 7), (10.2, 3.8)], 1.3, SUNY)
        disc(7, 7, 1.2, SUNY)
    elif name == "co2":
        line([(2.3, 7), (11.7, 7)], 1.0, LINE)            # the two double bonds, as one
        disc(7, 7, 2.9, CARBON)
        disc(2.2, 7, 2.0, OXY)
        disc(11.8, 7, 2.0, OXY)
    elif name == "humid":
        drop(5.2, 8.6, 3.1, WATER)
        drop(10.6, 10.4, 2.1, WATER)
    return big.resize((n, n), Image.BOX)


BOX_ICONS = ("thermo", "baro", "co2", "humid")


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for folder, px in PANELS:
        out = os.path.join(root, folder)
        os.makedirs(out, exist_ok=True)
        for fn, rising, name in ((render, True, "arrow_up.bmp"), (render, False, "arrow_down.bmp"),
                                 (render_moon, True, "moonrise.bmp"), (render_moon, False, "moonset.bmp")):
            im = fn(rising, px)
            im.save(os.path.join(out, name), format="BMP")
            print("%s/%s  %d x %d" % (folder, name, im.width, im.height))
        for b in BOX_ICONS:
            im = render_box(b, px)
            im.save(os.path.join(out, "box_%s.bmp" % b), format="BMP")
            print("%s/box_%s.bmp  %d x %d" % (folder, b, im.width, im.height))


if __name__ == "__main__":
    main()

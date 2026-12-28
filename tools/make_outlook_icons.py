"""Makes include/outlook_icons.h: umbrella and frost (src/outlook_ui.cpp).

    python tools/make_outlook_icons.py              the header
    python tools/make_outlook_icons.py sheet.png    ... and all of them in a picture

The shapes are drawn here in a unit square, 8 x oversampled, and stored as coverage masks,
4 bits a pixel, the colour being the firmware's business. One set per panel, SY(26) pixels.
The snow crystal in the car's windscreen and in the triangle is a mask of its own, because
it has its own colour. Needs Pillow.
"""
import math
import os
import sys

from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "include", "outlook_icons.h")
SIZES = ((26, "defined(PANEL_ILI9488)"), (39, "defined(PANEL_RGB800)"), (48, "defined(PANEL_RGB1024) || defined(PANEL_DSI1024)"))
K = 8


class Pen:
    def __init__(self, size):
        self.size, self.n = size, size * K
        self.im = Image.new("L", (self.n, self.n))
        self.d = ImageDraw.Draw(self.im)

    def poly(self, pts, on=255):
        self.d.polygon([(x * self.n, y * self.n) for x, y in pts], fill=on)

    def line(self, pts, w, on=255):
        q, w = [(x * self.n, y * self.n) for x, y in pts], w * self.n
        self.d.line(q, fill=on, width=int(w), joint="curve")
        for x, y in (q[0], q[-1]):
            self.d.ellipse((x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill=on)

    def disc(self, x, y, r, on=255):
        self.d.ellipse(((x - r) * self.n, (y - r) * self.n, (x + r) * self.n, (y + r) * self.n), fill=on)

    def box(self, x0, y0, x1, y1, r):
        self.d.rounded_rectangle([v * self.n for v in (x0, y0, x1, y1)], r * self.n, fill=255)

    def mask(self):
        return self.im.resize((self.size, self.size), Image.LANCZOS)


def arc(cx, cy, rx, ry, a, b, n=40):
    t = [math.radians(a + (b - a) * i / n) for i in range(n + 1)]
    return [(cx + rx * math.cos(v), cy + ry * math.sin(v)) for v in t]


def canopy(p, top, h, stem, hook, v):
    """An open umbrella: the dome with three scallops, its tip and the handle."""
    base, w, cx = top + h, .48, .5
    p.poly(arc(cx, base, w, h, 180, 360))
    for i in range(3):
        p.poly(arc(cx - w + w / 3 + i * 2 * w / 3, base + .005, w / 3, v, 180, 360), 0)
    p.line([(cx, top - .05), (cx, top + .05)], .06)
    p.line([(cx, base - .10), (cx, base + stem)] + arc(cx + hook, base + stem, hook, hook * .9, 180, 20, 12), .07)


def crystal(p, cx, cy, r, w):
    for k in range(6):
        a = math.radians(60 * k + 30)
        u = (math.cos(a), math.sin(a))
        p.line([(cx, cy), (cx + r * u[0], cy + r * u[1])], w)
        for e in (-1, 1):
            b, q = a + e * math.radians(52), (cx + r * .55 * u[0], cy + r * .55 * u[1])
            p.line([q, (q[0] + r * .36 * math.cos(b), q[1] + r * .36 * math.sin(b))], w * .9)


def no_umbrella(p):
    canopy(p, .10, .40, .36, .09, .085)
    p.line([(.08, .94), (.94, .08)], .23, 0)
    p.line([(.08, .94), (.94, .08)], .085)


def closed(p):
    """Rolled up and slanting, as large as the others."""
    p.poly([(.5, 1.0), (.37, .66), (.30, .36), (.365, .405), (.43, .35), (.5, .405), (.57, .35), (.635, .405), (.70, .36), (.63, .66)])
    p.line([(.5, .40), (.5, .15)] + arc(.59, .15, .09, .11, 180, 350, 14), .075)
    p.line([(.5, .50), (.5, .80)], .03, 0)
    im = p.im.rotate(-30, Image.BICUBIC)
    im = im.crop(im.getbbox())
    k = p.n / max(im.size) * .98
    im = im.resize((int(im.width * k), int(im.height * k)), Image.LANCZOS)
    p.im = Image.new("L", (p.n, p.n))
    p.im.paste(im, ((p.n - im.width) // 2, (p.n - im.height) // 2))


def open_(p):
    canopy(p, .10, .40, .36, .09, .085)


def rain(p):
    canopy(p, .33, .31, .23, .08, .07)
    for x, y in ((.12, .14), (.35, .03), (.63, .03), (.88, .14)):
        p.line([(x + .06, y), (x - .025, y + .17)], .065)


def storm(p):
    canopy(p, .36, .29, .22, .08, .06)
    p.poly([(.50, -.02), (.24, .27), (.42, .30), (.31, .56), (.76, .17), (.58, .17), (.74, -.02)], 0)
    p.poly([(.53, 0), (.31, .25), (.475, .25), (.385, .47), (.70, .19), (.53, .19), (.68, 0)])


def frost(p):
    crystal(p, .5, .5, .46, .075)


def car(p):
    p.poly([(.20, .60), (.27, .17)] + arc(.5, .21, .235, .10, 200, 340, 16) + [(.73, .17), (.80, .60)])
    p.poly([(.265, .56), (.325, .235)] + arc(.5, .255, .18, .06, 200, 340, 16) + [(.675, .235), (.735, .56)], 0)
    p.box(.06, .56, .94, .86, .09)
    for x in (.20, .80):
        p.disc(x, .70, .065, 0)
    p.line([(.38, .74), (.62, .74)], .05, 0)
    for x in (.13, .71):
        p.box(x, .84, x + .16, .97, .04)
    for x, e in ((.10, .06), (.90, -.06)):
        p.line([(x, .50), (x + e, .50)], .07)


def car_ice(p):
    crystal(p, .5, .40, .15, .05)


def sign(p):
    p.line([(.5, .07), (.95, .88), (.05, .88), (.5, .07), (.95, .88)], .095)


def sign_ice(p):
    crystal(p, .5, .615, .215, .06)


ICONS = (no_umbrella, closed, open_, rain, storm, frost, car, car_ice, sign, sign_ice)


def main():
    out = ["/* Made by tools/make_outlook_icons.py - do not edit.",
           " * The symbols of src/outlook_ui.cpp as coverage masks: OL_ICON_PX x OL_ICON_PX, 4 bits a",
           " * pixel, the left one in the high bits, rows padded to a byte. */", "#ifndef OUTLOOK_ICONS_H", "#define OUTLOOK_ICONS_H",
           "#include <stdint.h>", "",
           "enum { %s };" % ", ".join("OLI_" + f.__name__.strip("_").upper() for f in ICONS), ""]
    sheet = Image.new("L", (54 * len(ICONS), 130))
    for k, (size, when) in enumerate(SIZES):
        out += ["#%s %s" % ("elif" if k else "if", when), "#define OL_ICON_PX %d" % size,
                "static const uint8_t ol_icons[%d][OL_ICON_PX * ((OL_ICON_PX + 1) / 2)] = {" % len(ICONS)]
        for i, f in enumerate(ICONS):
            p = Pen(size)
            f(p)
            m = p.mask()
            sheet.paste(m, (54 * i + 3, (3, 33, 77)[k]))
            v = []
            for y in range(size):
                row = [(m.getpixel((x, y)) + 8) // 17 for x in range(size)] + [0] * (size % 2)
                v += [row[x] << 4 | row[x + 1] for x in range(0, len(row), 2)]
            out.append("  { /* %s */" % f.__name__.strip("_"))
            out += ["    " + "".join("0x%02X," % b for b in v[j:j + 24]) for j in range(0, len(v), 24)]
            out.append("  },")
        out.append("};")
    out += ["#else", '  #error "no symbols for this panel: add its size to tools/make_outlook_icons.py"', "#endif", "",
            "#endif /* OUTLOOK_ICONS_H */", ""]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print(OUT, os.path.getsize(OUT) // 1024, "kB")
    if len(sys.argv) > 1:
        sheet.save(sys.argv[1])


if __name__ == "__main__":
    main()

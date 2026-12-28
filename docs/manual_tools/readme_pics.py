"""Makes the pictures of the project's README.en.md and README.md (German):

    python readme_pics.py                        all of them, into ../images/ and ../images/de/

They are the figures of the English and the German manual without the orange numbers of their legends:

  - those that never had any, and the top of the status page, are the pictures inside the
    manual's figures (figs/, what make_manual.py sets)
  - the star map, the aircraft page and an official warning are drawn again by the
    project's own code (screens/make_screens.py)
  - the weather page with an aurora ahead, the windows of outlook and aurora and the info
    window are drawn again by the firmware's page code and LVGL (screens/wx_shot.cpp), and so
    are the skies with guests, the same nine as in the manual
  - on the water level page the numbers are replaced by what is around them

All of them show example data only. Each is brought to the display's own 800 x 480 pixels
plus the bezel, with transparent corners, so that it also suits a dark page. Needs what
screens/ needs, and PyMuPDF.
"""
import io
import os
import sys
import tempfile

import pymupdf
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
FIGS = os.path.join(HERE, "figs")
OUT = {"en": os.path.join(HERE, "..", "images"), "de": os.path.join(HERE, "..", "images", "de")}
sys.path.insert(0, os.path.join(HERE, "screens"))
import make_screens as ms  # noqa: E402

FRAMED = (1652, 1012)                            # a framed page in the manual
# picture: the figure of the manual it comes from
PAGES = {"radar": "p11_2", "hourly": "p13_2", "climate": "p16_2", "air": "air_tomorrow", "elbe": "p19_1"}
# picture: the scene of screens/wx_shot.cpp and, for a part of the page, where it is in the frame
SCENES = {"weather": ("kp", None), "aurora": ("aurora", None), "outlook": ("outlook", None), "info": ("info", None),
          "umbrella": ("kp", (1066, 0, 1652, 362)), "symbols": ("kp", (986, 598, 1652, 1012))}
STATUS = "p31_1"                                 # the top of the status page
ELBE_NUMBERS = [(686, 117), (1496, 181), (626, 327), (456, 957)]
ELBE_TITLE = {"en": (686, 53), "de": (626, 53)}            # the one behind the title, which is as long as the language makes it
RADIUS = 34                                      # of such a number, with its white rim
# picture of screens/: its name there
SCREENS = {"pass": "stars", "flights": "aircraft", "nina": "warning"}


def figure(name, lang):
    """The picture inside a figure of the manual, without the numbers drawn over it; one that
    make_screens.py made is a picture already (its numbers are part of it, if it has any)."""
    png = os.path.join(FIGS, lang, name + ".png")
    if os.path.exists(png):
        return Image.open(png).convert("RGB")
    doc = pymupdf.open(os.path.join(FIGS, lang, name + ".pdf"))
    x = doc[0].get_images(full=True)[0][0]
    return Image.open(io.BytesIO(doc.extract_image(x)["image"])).convert("RGB")


def without_numbers(im, lang):
    """The water level page: rows go on as beside the number. The one in the diagram lies on
    grid lines, which repeat every 148 pixels, and on a dashed line with its own period."""
    out = im.copy()
    for cx, cy in [ELBE_TITLE[lang]] + ELBE_NUMBERS:
        disc = Image.new("L", im.size, 0)
        ImageDraw.Draw(disc).ellipse((cx - RADIUS, cy - RADIUS, cx + RADIUS, cy + RADIUS), fill=255)
        in_diagram = 230 < cy < 860
        for y in range(cy - RADIUS, cy + RADIUS + 1):
            x0 = cx - RADIUS - 3
            row = [im.getpixel((x, y)) for x in range(130, 420)]           # left of the line "now"
            dashed = in_diagram and len({p for p in row[90:200]}) > 1
            period = next((p for p in range(4, 60) if all(row[i] == row[i + p] for i in range(90, 160))), 0) if dashed else 0
            for x in range(cx - RADIUS, cx + RADIUS + 1):
                if not disc.getpixel((x, y)):
                    continue
                if period:
                    out.putpixel((x, y), row[90 + (x - 220) % period])
                elif in_diagram:
                    out.putpixel((x, y), im.getpixel((x - 148, y)))
                else:
                    out.putpixel((x, y), im.getpixel((x0, y)))
    return out


def weather_pictures(tmp):
    """The weather page and its windows, and two parts of the page as large as in the manual."""
    box, guests = ms.PARTS["guests"]
    shot = ms.weather_scenes(tmp, [scene for scene, _ in SCENES.values()] + [g[0] for g in guests])
    for lang in OUT:
        for name, (scene, part) in SCENES.items():
            # all colours: a palette goes by area and turns the small orange sun yellow
            save(ms.framed(shot(scene, lang)), name, lang, part=part, colours=255 if name == "info" else 0)
        guests_picture([shot(g[0], lang).crop(box) for g in guests], lang)


def guests_picture(skies, lang, cols=3, bezel=4, gap=18, width=1000):
    """The skies in rows of `cols`, each in a bezel, with nothing between them. The README names the guests."""
    w, h = skies[0].width + 2 * bezel, skies[0].height + 2 * bezel
    im = Image.new("RGBA", (cols * (w + gap) - gap, -(-len(skies) // cols) * (h + gap) - gap))
    m = Image.new("L", (w * 4, h * 4), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, w * 4 - 1, h * 4 - 1), 36, fill=255)
    for i, sky in enumerate(skies):
        x, y = i % cols * (w + gap), i // cols * (h + gap)
        im.paste((34, 40, 48), (x, y), m.resize((w, h), Image.LANCZOS))
        im.paste(sky, (x + bezel, y + bezel))
    im = im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)
    path = os.path.join(OUT[lang], "guests.webp")           # as PNG 700 kB, and a palette loses the guests' colours
    im.save(path, quality=88, method=6)
    print("%s %-10s %4d x %-4d %4d kB" % (lang, "guests", im.width, im.height, os.path.getsize(path) // 1024))


def save(im, name, lang, part=None, colours=255):
    path = os.path.join(OUT[lang], name + ".png")
    if im.size == FRAMED:
        m = Image.new("L", (FRAMED[0] * 4, FRAMED[1] * 4), 0)
        ImageDraw.Draw(m).rounded_rectangle((0, 0, m.width - 1, m.height - 1), 26 * 8, fill=255)
        if part:                                 # as large as in the manual
            im, m = im.crop(part), m.crop([4 * v for v in part])
        else:
            im = im.resize((FRAMED[0] // 2, FRAMED[1] // 2), Image.BOX)
        corner = m.resize(im.size, Image.BOX).point(lambda v: 255 * (v < 250))
        if colours:
            p = im.quantize(colours, dither=Image.Dither.NONE)
            p.putpalette((p.getpalette() + [0] * 768)[:768])       # with entry 255, the transparent one
            p.paste(255, mask=corner)
            p.save(path, optimize=True, transparency=255)
        else:
            im.putalpha(corner.point(lambda v: 255 - v))
            im.save(path, optimize=True)
    else:                                        # few, small spots of colour: no palette
        im = im.resize((1000, round(im.height * 1000 / im.width)), Image.LANCZOS)
        im.save(path, optimize=True)
    print("%s %-10s %4d x %-4d %4d kB" % (lang, name, im.width, im.height, os.path.getsize(path) // 1024))


def main():
    for lang, folder in OUT.items():
        os.makedirs(folder, exist_ok=True)
        for name, fig in PAGES.items():
            im = figure(fig, lang)
            save(without_numbers(im, lang) if name == "elbe" else im, name, lang)
        save(figure(STATUS, lang), "status", lang)

    # make_screens.py as it is, but without numbers and into these folders; its names end in _de.png or _en.png
    ms.number = lambda im, marks, first=1: im
    ms.wanted = lambda name: name in SCREENS
    ms.save = lambda im, name: save(im, SCREENS[name[4:-7]], name[-6:-4])
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as t:
        weather_pictures(t)
        for make in (ms.sky_figures, ms.flights_figures, ms.nina_figures):
            make(t)


if __name__ == "__main__":
    main()

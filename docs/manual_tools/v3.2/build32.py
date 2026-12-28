"""Builds manual 3.2 from the 3.1 PDF:  python build32.py de|en [pdf]

3.2 of 12 December 2026 explains the symbols for umbrella and frost in the OUT box:

  - cover, 1 and 4.1: new pictures of the weather page, drawn by the project's own code
  - 3.2: the row of the weather page; 4.1: the legend and the paragraph below it
  - new chapter 4.13 on three pages: the umbrella, the night, the window with the next 24 hours
  - 9: one more row

Texts are in texts.py; the figures (fig_*.png) come from ../screens/make_screens.py, the symbols
in the tables from tools/make_outlook_icons.py, the handling of the PDF from ../patch.py. Patches
the PDF in docs/ in place (or the one given as second argument); run each language once, on the
3.1 version.
"""
import importlib.util
import io
import os
import sys
import tempfile

from PIL import Image, ImageDraw
from reportlab.platypus import Table, TableStyle

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
DOCS = os.path.dirname(TOOLS)
sys.path[:0] = [TOOLS, HERE, os.path.join(os.path.dirname(DOCS), "tools")]

import make_outlook_icons as icons                                                                 # noqa: E402
from kit import X0, WIDTH, WARNBG, ORANGE, P, H2, H3, CAP, box, image, legend, table, wipe, place       # noqa: E402
from patch import Manual, place_top                                                                # noqa: E402

LANG = sys.argv[1] if len(sys.argv) > 1 else "de"
spec = importlib.util.spec_from_file_location("texts_32", os.path.join(HERE, "texts.py"))
texts = importlib.util.module_from_spec(spec)
spec.loader.exec_module(texts)
C = texts.DE if LANG == "de" else texts.EN
m = Manual(sys.argv[2] if len(sys.argv) > 2 else
           os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if LANG == "de" else "WeatherDisplay_UserManual.pdf"),
           C, "carl32r")
doc = m.doc
PAGE_TOP = 53.4                                            # the first line of a new page, as 2.7 to 3.1 set it
tmp = tempfile.TemporaryDirectory()


def path(name):
    return os.path.join(HERE, "fig_%s_%s.png" % (name, LANG))


def fig(name, width):
    with Image.open(path(name)) as im:
        return image(path(name), width, *im.size)


def swap(page, xref, im, what):
    """Puts another picture of the same size in the place of one of `page`."""
    old = Image.open(io.BytesIO(doc.extract_image(xref)["image"]))
    if old.size != im.size:
        raise SystemExit("%s: the old picture is %d x %d" % ((what,) + old.size))
    f = os.path.join(tmp.name, "swap.png")
    im.save(f, optimize=True)
    page.replace_image(xref, filename=f)
    if Image.open(io.BytesIO(doc.extract_image(xref)["image"])).convert("RGB").tobytes() != im.tobytes():
        raise SystemExit(what + ": the picture was not replaced")
    print(what + ": new picture of the weather page")


def symbol(shape, colour, ice=None):
    """A symbol of the display on its black ground, as a picture for a table cell."""
    size, ss = 160, 4
    im = Image.new("RGB", (size, size), "white")
    r = Image.new("L", (size * ss, size * ss))
    ImageDraw.Draw(r).rounded_rectangle((0, 0, size * ss - 1, size * ss - 1), 22 * ss, fill=255)
    im.paste((0, 0, 0), mask=r.resize((size, size), Image.LANCZOS))
    for f, c in ((shape, colour), (ice, (255, 255, 255))):
        if f:
            p = icons.Pen(128)
            f(p)
            im.paste(c, (16, 16), p.mask())
    f = os.path.join(tmp.name, "%s%d.png" % (shape.__name__, sum(colour)))
    im.save(f, optimize=True)
    return image(f, 30, size, size)


def pair(left, right):
    """Two pictures side by side, each with its caption."""
    w = (WIDTH - 20) / 2
    t = Table([[fig(left[0], w - 18), fig(right[0], w - 18)], [P(left[1], CAP), P(right[1], CAP)]], colWidths=[w + 10] * 2)
    t.setStyle(TableStyle([("LEFTPADDING", (0, 0), (-1, -1), 8), ("RIGHTPADDING", (0, 0), (-1, -1), 8), ("TOPPADDING", (0, 0), (-1, -1), 2),
                           ("BOTTOMPADDING", (0, 0), (-1, -1), 0), ("VALIGN", (0, 0), (-1, -1), "TOP")]))
    return t


# ----------------------------------------------------------------- cover, 1: pictures
m.cover_version()
plain = Image.open(path("weather_plain")).convert("RGB")
swap(doc[0], next(i[0] for i in doc[0].get_images(full=True) if i[2:4] == (1652, 1012)), plain, "cover")
# By the image's size: in the English PDF it sits inside a form XObject since 2.9 moved page 2.
found = [x for x in range(1, doc.xref_length()) if doc.xref_get_key(x, "Subtype")[1] == "/Image"
         and doc.xref_get_key(x, "Width")[1] == "3200" and doc.xref_get_key(x, "Height")[1] == "1580"]
if len(found) != 1:
    raise SystemExit("the overview figure is not there once, but %d times" % len(found))
over = Image.open(io.BytesIO(doc.extract_image(found[0])["image"])).convert("RGB")
# the weather page is the third picture of the middle row, 498 x 306 with a 9 px frame (build28.py)
over.paste(plain.crop((26, 26, 1626, 986)).resize((480, 288), Image.LANCZOS), (71 + 2 * 640 + 9, 539 + 9))
swap(doc[1], found[0], over, "1")

# ----------------------------------------------------------------- 3.2, 4.1
print("3.2: row set, %+.1f pt" % m.set_row(m.page_with("3.1 "), C["tap_row"]))

p = m.page_with("4.1 ")
pic = max((r for im in p.get_images(full=True) for r in p.get_image_rects(im[0])), key=lambda r: r.width)
BOTTOM, GAP = 737, 20                                      # below it the night symbols stay where they are
wipe(p, (50, pic.y0 - 1, 546, BOTTOM), images=True)
col = (WIDTH - GAP) / 2


def weather_page(page, width):
    """Figure, legend in two columns, paragraph; returns where it ends."""
    y = place(page, X0, pic.y0, [fig("weather", width)], max_y=BOTTOM) + 9
    k = len(C["w_left"])
    y = max(place(page, X0, y, [legend(C["w_left"], width=col, gap=5.6)], width=col, max_y=BOTTOM),
            place(page, X0 + col + GAP, y, [legend(C["w_right"], width=col, start=k + 1, gap=5.6)], width=col, max_y=BOTTOM))
    return place(page, X0, y, [P(C["w_p"])], max_y=BOTTOM)


for width in range(448, 320, -4):                          # as large as it fits, tried on a page of its own
    try:
        trial = type(doc)()
        weather_page(trial.new_page(width=595, height=842), width)
        break
    except RuntimeError:
        continue
else:
    raise SystemExit("4.1 does not fit")
print("4.1: figure %d pt wide, down to %.0f" % (width, weather_page(p, width)))

# ----------------------------------------------------------------- 9
m.history(C["hist_head"], C["hist"])
print("9: one more row")

# ----------------------------------------------------------------- 4.13, three new pages after 4.12
GREEN, YELLOW, AMBER, RED = (0, 255, 0), (255, 255, 0), (255, 170, 0), (255, 0, 0)      # src/outlook_ui.cpp
RAIN, ICE = (70, 160, 255), (150, 215, 255)
left = [symbol(*a) for a in ((icons.no_umbrella, GREEN), (icons.closed, YELLOW), (icons.open_, AMBER), (icons.rain, RAIN), (icons.storm, RED))]
right = [symbol(*a) for a in ((icons.frost, ICE), (icons.car, YELLOW, icons.car_ice), (icons.sign, AMBER, icons.sign_ice),
                              (icons.sign, RED, icons.sign_ice))]
n = m.page_with("4.12 ").number + 1
for what, flow in (                                        # the last page first: each goes in at the same place
        ("the window", [P(C["win_h"], H3), P(C["win_p"]), fig("outlook", 448), P(C["win_cap"], CAP), legend(C["win_items"]), pair(*C["win_two"])]),
        ("the night", [P(C["cold_h"], H3), P(C["cold_p"]),
                       table(C["cold_head"], [[i] + r for i, r in zip(right, C["cold_rows"])], widths=[42, 118, WIDTH - 160], valign="MIDDLE"),
                       P(C["cold_p2"]), P(C["pane_p"]), box(*C["sk_warn"], bg=WARNBG, bar=ORANGE)]),
        ("the umbrella", [P(C["sk_h"], H2), P(C["sk_p"]), fig("outbox", WIDTH), P(C["sk_cap"], CAP), P(C["sk_col"]), P(C["rain_h"], H3),
                          table(C["rain_head"], [[i] + r for i, r in zip(left, C["rain_rows"])], widths=[42, 118, 182, WIDTH - 342], valign="MIDDLE"),
                          P(C["wet_p"]), box(*C["sk_box"])])):
    print("4.13, %s: down to %.0f" % (what, place_top(m.new_page(n), PAGE_TOP, flow)))

m.footers()
m.contents()
m.save()
tmp.cleanup()

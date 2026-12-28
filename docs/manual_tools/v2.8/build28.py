"""Builds manual 2.8 from the 2.7 PDF:  python build28.py de|en

2.8 adds the flights page of 4 December 2026:

  - cover, chapter 1 with a new overview figure (put together from the old one's pictures),
    "seven pages" in chapters 1, 3 and 4 and in the contents
  - 3.1 and 3.2: the swipe row and one more row for the tap; 4.8: two swipes now
  - new page 4.11 on the aircraft
  - 5.2: new figure, one more row; 7: two more sources; 9: one more row

Texts are in texts.py, the figures (fig_*.png) come from ../screens/make_screens.py, the
handling of the PDF from ../patch.py. Patches the PDF in docs/ in place; run each language
once, on the 2.7 version.
"""
import io
import os
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
DOCS = os.path.dirname(TOOLS)
sys.path[:0] = [TOOLS, HERE]

import texts                                                                            # noqa: E402
from fonts import CARLITO                                                               # noqa: E402
from kit import X0, WIDTH, P, H1, H2, CAP, COVER, box, legend, image, wipe, place       # noqa: E402
from patch import Manual, FOOT_Y, line, place_top                                       # noqa: E402

LANG = sys.argv[1] if len(sys.argv) > 1 else "de"
C = texts.DE if LANG == "de" else texts.EN
m = Manual(os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if LANG == "de" else "WeatherDisplay_UserManual.pdf"),
           C, "carl28r")
doc = m.doc


def fig(name, width):
    path = os.path.join(HERE, "fig_%s_%s.png" % (name, LANG))
    with Image.open(path) as im:
        return image(path, width, *im.size)


# ----------------------------------------------------------------- the overview figure
def overview(old):
    """The page flow with seven pages. `old` is the figure of 2.7: its six pictures, 498 x 306
    each, are cut out of it."""
    W, H, TW, TH, PITCH = 3200, 1580, 498, 306, 640
    ORANGE, INK = (232, 106, 16), (34, 40, 48)
    big = ImageFont.truetype(CARLITO["Carlito-Bold"], 44)
    small = ImageFont.truetype(CARLITO["Carlito-Regular"], 34)

    def cut(x, y):
        return old.crop((x, y, x + TW, y + TH))

    pics = [cut(111, 539), None, cut(751, 539), cut(1391, 539), cut(2031, 539), cut(751, 64), cut(751, 1014)]
    fl = Image.open(os.path.join(HERE, "fig_flights_plain_%s.png" % LANG)).convert("RGB")
    mask = Image.new("L", (TW * 4, TH * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, TW * 4 - 1, TH * 4 - 1), 64, fill=255)
    pics[1] = Image.new("RGB", (TW, TH), "white")
    pics[1].paste(INK, mask=mask.resize((TW, TH), Image.LANCZOS))
    pics[1].paste(fl.resize((TW - 18, TH - 18), Image.LANCZOS), (9, 9))

    im = Image.new("RGB", (W, H), "white")
    d = ImageDraw.Draw(im)
    x0 = (W - 4 * PITCH - TW) // 2
    at = [(x0 + i * PITCH, 539) for i in range(5)] + [(x0 + 2 * PITCH, 64), (x0 + 2 * PITCH, 1014)]
    for p, (x, y), name in zip(pics, at, C["names"]):
        im.paste(p, (x, y))
        d.text((x + TW // 2, y + TH + 36), name, font=big, fill=INK, anchor="mm")

    def arrow(x, y, dx, dy, length):                       # a double arrow with its middle at x, y
        a, w, t = length // 2, 15, 5
        d.rectangle((x - dx * (a - 30) - dy * t, y - dy * (a - 30) - dx * t,
                     x + dx * (a - 30) + dy * t, y + dy * (a - 30) + dx * t), fill=ORANGE)
        for s in (-1, 1):
            tx, ty = x + s * dx * a, y + s * dy * a
            bx, by = tx - s * dx * 38, ty - s * dy * 38
            d.polygon([(tx, ty), (bx + dy * w, by + dx * w), (bx - dy * w, by - dx * w)], fill=ORANGE)

    for i in range(4):
        x = x0 + i * PITCH + TW + (PITCH - TW) // 2
        arrow(x, 692, 1, 0, 120)
        d.text((x, 658), C["side"][0], font=small, fill=INK, anchor="mm")
        d.text((x, 727), C["side"][1], font=small, fill=INK, anchor="mm")
    mid = x0 + 2 * PITCH + TW // 2
    for y, t in ((479, C["down"]), (954, C["up"])):
        arrow(mid, y, 0, 1, 96)
        d.text((mid + 34, y), t, font=small, fill=INK, anchor="lm")

    left, right, y = x0 + TW // 2, x0 + 4 * PITCH + TW // 2, 1500
    tw, tx = d.textlength(C["ring"], font=small), (left + right) / 2
    for x in (left, right):
        d.rectangle((x - 5, 950, x + 5, y + 5), fill=ORANGE)
        d.polygon([(x, 932), (x - 22, 966), (x + 22, 966)], fill=ORANGE)
    d.rectangle((left - 5, y - 5, tx - tw / 2 - 16, y + 5), fill=ORANGE)
    d.rectangle((tx + tw / 2 + 16, y - 5, right + 5, y + 5), fill=ORANGE)
    d.text((tx, y), C["ring"], font=small, fill=INK, anchor="mm")
    return im


p = doc[1]
xref = max(p.get_images(full=True), key=lambda i: i[2])[0]
old_fig = Image.open(io.BytesIO(doc.extract_image(xref)["image"])).convert("RGB")
if old_fig.size != (2640, 1580):
    raise SystemExit("the overview figure is not the one of 2.7")
tmp = tempfile.NamedTemporaryFile(suffix=".png", delete=False)
tmp.close()
new_fig = overview(old_fig)
new_fig.save(tmp.name, optimize=True)

# ----------------------------------------------------------------- cover
p = doc[0]
top = line(p, C["cover_first"])["bbox"][1]
wipe(p, (50, top - 2, 546, FOOT_Y))
place_top(p, top, [P(C["cover"], COVER)], max_y=800)
m.cover_version()

# ----------------------------------------------------------------- 1
p = doc[1]
top = line(p, C["one_first"])["bbox"][1]
wipe(p, (50, top - 2, 546, FOOT_Y), images=True)
end = place_top(p, top, [P(t) for t in C["one_p"]] +
                [image(tmp.name, WIDTH, *new_fig.size), P(C["one_cap"], CAP), box(*C["one_box"])])
print("1: set again with the new overview, down to %.0f" % end)

# ----------------------------------------------------------------- 3: swipe and tap
p = m.page_with("3.1 ")
dy = m.set_row(p, C["swipe_row"])
if abs(dy) > 0.5:
    raise SystemExit("3.1: the swipe row changed its height by %.1f pt, and 3.2 needs the shift" % dy)
m.append_rows(p, C["tap_after"], [C["tap_row"]])
print("3.1 and 3.2: rows set")

# ----------------------------------------------------------------- 4: title; 4.8: the way there
p = m.page_with(C["four_old"])
ln = line(p, C["four_old"])
wipe(p, (50, ln["bbox"][1] - 1, 546, ln["bbox"][3] + 1))
place_top(p, ln["bbox"][1], [P(C["four"], H1)])
print("4: title; 4.8: paragraph, %+d lines" % m.set_para(m.page_with("4.8 "), *C["elbe"]))

# ----------------------------------------------------------------- 5.2: figure and row
p = m.page_with("5.2 ")
old = max((r for im in p.get_images(full=True) for r in p.get_image_rects(im[0])), key=lambda r: r.width)
f = fig("set", 400)
gain = old.height - f.drawHeight
m.shift(p, old.y1 + 0.5, -gain)                            # the table moves up by what the figure gets lower
wipe(p, (50, old.y0 - 1, 546, old.y1 - gain), images=True)
place(p, X0, old.y0, [f])
end = m.append_rows(p, C["set_after"], [C["set_row"]], shift=False)
print("5.2: new figure, one more row, down to %.0f" % end)

# ----------------------------------------------------------------- 7, 9
m.append_rows(m.page_with("7 "), C["src_after"], C["src_rows"])
m.history(C["hist_head"], C["hist"])
print("7 and 9: rows added")

# ----------------------------------------------------------------- the new page, after the one on the ISS
n = m.page_with("4.10 ").number + 1
q = m.new_page(n + 1)
end = place_top(q, 53.4, [P(C["fl_h"], H2), P(C["fl_p"]), fig("flights", 330), P(C["fl_cap"], CAP), legend(C["fl_items"]),
                          P(C["fl_p2"]), box(*C["fl_box"]), box(*C["fl_priv"])])
print("4.11: new on page %d, down to %.0f" % (n + 2, end))

m.footers()
m.contents({4: C["four"]})
m.save()
os.unlink(tmp.name)

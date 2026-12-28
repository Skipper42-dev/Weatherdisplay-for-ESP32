"""Builds manual 2.9 from the 2.8 PDF:  python build29.py de|en

2.9 adds the official warnings and the choice of pages of 4 December 2026:

  - cover, chapter 1; 3.1 and 3.2: one row each; 3.3: one more row; 4.1: one more sentence
  - new page 4.12 on the warnings, with a figure put together from the weather page of the
    overview figure (chapter 1), the red band and the window
  - 5.2: new figure, one row less; 5.3: one sentence; new page 5.6 "pages and warnings"
  - 7: two more sources; 9: one more row

Texts are in texts.py, the figures (fig_*.png) come from ../screens/make_screens.py, the
handling of the PDF from ../patch.py. Patches the PDF in docs/ in place (or the one given
as second argument); run each language once, on the 2.8 version.
"""
import io
import os
import sys
import tempfile

import pymupdf as fitz
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
DOCS = os.path.dirname(TOOLS)
sys.path[:0] = [TOOLS, HERE]

import texts                                                                            # noqa: E402
from fonts import CARLITO                                                               # noqa: E402
from kit import X0, WIDTH, WARNBG, ORANGE, P, H2, CAP, COVER, box, legend, image, table, wipe, place   # noqa: E402
from patch import Manual, FOOT_Y, line, lines, text_of, place_top, row                  # noqa: E402

LANG = sys.argv[1] if len(sys.argv) > 1 else "de"
C = texts.DE if LANG == "de" else texts.EN
m = Manual(sys.argv[2] if len(sys.argv) > 2 else
           os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if LANG == "de" else "WeatherDisplay_UserManual.pdf"),
           C, "carl29r")
doc = m.doc


def fig(name, width):
    path = os.path.join(HERE, "fig_%s_%s.png" % (name, LANG))
    with Image.open(path) as im:
        return image(path, width, *im.size)


# ------------------------------------------------- the figure of 4.12: band, arrow, window
def band_and_window():
    """The weather page is cut out of the overview figure of 2.8 and gets the band on its top."""
    xref = max(doc[1].get_images(full=True), key=lambda i: i[2])[0]
    over = Image.open(io.BytesIO(doc.extract_image(xref)["image"])).convert("RGB")
    if over.size != (3200, 1580):
        raise SystemExit("the overview figure is not the one of 2.8")
    win = Image.open(os.path.join(HERE, "fig_nina_%s.png" % LANG)).convert("RGB")
    band = Image.open(os.path.join(HERE, "fig_band_%s.png" % LANG)).convert("RGB")
    f = 1.66
    w = over.crop((1351, 539, 1351 + 498, 539 + 306)).resize((round(498 * f), round(306 * f)), Image.LANCZOS)
    b = round(9 * f)                                        # its frame
    inner = w.width - 2 * b
    w.paste(band.resize((inner, round(band.height * inner / band.width)), Image.LANCZOS), (b, b))

    gap = 230
    im = Image.new("RGB", (w.width + gap + win.width, win.height), "white")
    y = (win.height - w.height) // 2
    im.paste(w, (0, y))
    im.paste(win, (w.width + gap, 0))
    d = ImageDraw.Draw(im)
    col, x0, x1, ym = (232, 106, 16), w.width + 30, w.width + gap - 30, win.height // 2
    d.rectangle((x0, ym - 8, x1 - 50, ym + 8), fill=col)
    d.polygon([(x1, ym), (x1 - 60, ym - 28), (x1 - 60, ym + 28)], fill=col)
    d.text(((x0 + x1) // 2, ym - 46), C["tap"], font=ImageFont.truetype(CARLITO["Carlito-Regular"], 60), fill=(34, 40, 48), anchor="mm")
    n = Image.new("RGBA", (256, 256))                       # the 1, as number() in make_screens.py draws them
    g = ImageDraw.Draw(n)
    g.ellipse((8, 8, 248, 248), fill="white")
    g.ellipse((16, 16, 240, 240), fill=col)
    g.text((128, 132), "1", font=ImageFont.truetype(CARLITO["Carlito-Bold"], 144), fill="white", anchor="mm")
    n = n.resize((64, 64), Image.LANCZOS)
    im.paste(n, (w.width - 150, y + b - 14), n)
    return im


tmp = tempfile.NamedTemporaryFile(suffix=".png", delete=False)
tmp.close()
pic = band_and_window()
pic.quantize(255, dither=Image.Dither.NONE).save(tmp.name, optimize=True)

# ----------------------------------------------------------------- cover, 1
p = doc[0]
top = line(p, C["cover_first"])["bbox"][1]
wipe(p, (50, top - 2, 546, FOOT_Y))
place_top(p, top, [P(C["cover"], COVER)], max_y=800)
m.cover_version()
print("1: paragraph, %+d lines" % m.set_para(doc[1], *C["one"]))

# ----------------------------------------------------------------- 3
p = m.page_with("3.1 ")
dy = m.set_row(p, C["swipe_row"])
if abs(dy) > 0.5:
    raise SystemExit("3.1: the swipe row changed its height by %.1f pt, and 3.2 needs the shift" % dy)
print("3.1: row set; 3.2: row set, %+.1f pt" % m.set_row(p, C["tap_row"]))
m.append_rows(m.page_with("3.3 "), C["night_after"], [C["night_row"]])
print("3.3: one more row")

# ----------------------------------------------------------------- 4.1, 4.11
print("4.1: paragraph, %+d lines" % m.set_para(m.page_with("4.1 "), *C["weather"]))
p = m.page_with("4.11 ")
ln = next(l for l in lines(p) if C["fl_ref"] in text_of(l))
r = p.search_for("5.2", clip=fitz.Rect(ln["bbox"]))[-1]
s = ln["spans"][0]
p.add_redact_annot(fitz.Rect(r.x0 + 0.6, r.y0 + 2, r.x1 - 0.6, r.y1 - 2), fill=False)
p.apply_redactions(images=fitz.PDF_REDACT_IMAGE_NONE, graphics=fitz.PDF_REDACT_LINE_ART_NONE)
m.insert(p, r.x0, s["origin"][1], "5.6", s["size"])
print("4.11: refers to 5.6")

# ----------------------------------------------------------------- 5.2: figure, a row less; 5.3
p = m.page_with("5.2 ")
old = max((r for im in p.get_images(full=True) for r in p.get_image_rects(im[0])), key=lambda r: r.width)
f = fig("set", 400)
gain = old.height - f.drawHeight
_, gone, _ = row(p, C["set_gone"])
wipe(p, (50, gone.y0 + 0.4, 546, gone.y1 + 1))
# shift() takes everything from the untouched copy, so the row has to go there as well
wipe(m.orig[p.number], (50, gone.y0 + 0.4, 546, gone.y1 + 1))
if abs(gain) > 0.5:
    m.shift(p, old.y1 + 0.5, -gain)
wipe(p, (50, old.y0 - 1, 546, old.y1 - max(gain, 0)), images=True)
place(p, X0, old.y0, [f])
print("5.2: new figure (%+.1f pt), one row less" % -gain)
print("5.3: paragraph, %+d lines" % m.set_para(m.page_with("5.3 "), *C["ha"]))

# ----------------------------------------------------------------- 7, 9
m.append_rows(m.page_with("7 "), C["src_after"], C["src_rows"])
m.history(C["hist_head"], C["hist"])
print("7 and 9: rows added")

# ----------------------------------------------------------------- the new pages: the last one first
n = m.page_with("5.5 ").number + 1
q = m.new_page(n)
end = place_top(q, 53.4, [P(C["pg_h"], H2), P(C["pg_p"]), fig("pages", WIDTH), P(C["pg_cap"], CAP),
                          table(C["pg_head"], C["pg_rows"], widths=[142, WIDTH - 142]), P(C["pg_p2"]), box(*C["pg_box"])])
print("5.6: down to %.0f" % end)
n = m.page_with("4.11 ").number + 1
q = m.new_page(n)
end = place_top(q, 53.4, [P(C["nina_h"], H2), P(C["nina_p"]), image(tmp.name, WIDTH, *pic.size), P(C["nina_cap"], CAP),
                          legend(C["nina_items"]), P(C["nina_p2"]), box(*C["nina_warn"], bg=WARNBG, bar=ORANGE),
                          box(*C["nina_priv"])])
print("4.12: on page %d, down to %.0f" % (n + 1, end))

m.footers()
m.contents()
m.save()
os.unlink(tmp.name)

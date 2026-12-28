"""Builds manual 3.3 from the 3.2 PDF:  python build33.py de|en [pdf]

3.3 of 14 December 2026 explains the window with the display's own state:

  - 3.2: the row of the weather page; 4.1: the legend of the TIME/SUN box
  - new chapter 4.14 on a page of its own
  - 5.1, 6.1 and 8: where the address and the version can be read now
  - 9: one more row

Texts are in texts.py; the figure (fig_info_*.png) comes from ../screens/make_screens.py, the
handling of the PDF from ../patch.py. Patches the PDF in docs/ in place (or the one given as
second argument); run each language once, on the 3.2 version.
"""
import importlib.util
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
DOCS = os.path.dirname(TOOLS)
sys.path[:0] = [TOOLS, HERE]

from kit import X0, WIDTH, WARNBG, ORANGE, P, H2, CAP, LEG, box, image, legend, wipe, place        # noqa: E402
from patch import Manual, fitz, lines, text_of, place_top                                          # noqa: E402

LANG = sys.argv[1] if len(sys.argv) > 1 else "de"
spec = importlib.util.spec_from_file_location("texts_33", os.path.join(HERE, "texts.py"))
texts = importlib.util.module_from_spec(spec)
spec.loader.exec_module(texts)
C = texts.DE if LANG == "de" else texts.EN
m = Manual(sys.argv[2] if len(sys.argv) > 2 else
           os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if LANG == "de" else "WeatherDisplay_UserManual.pdf"),
           C, "carl33r")
doc = m.doc
PAGE_TOP = 53.4                                            # the first line of a new page, as 2.7 to 3.2 set it


def top_of(flow, width):
    """How far below its upper edge a flowable has its first line of text."""
    pg = fitz.open().new_page(width=595, height=842)
    place(pg, X0, 100, [flow], width=width)
    return min(l["bbox"][1] for l in lines(pg)) - 100


def set_step(page, first, text):
    """Sets the text of a numbered step of one line again, which has to stay one line."""
    ln = next(l for l in lines(page) if text_of(l).startswith(first))
    para = P(text, LEG)
    if para.wrap(WIDTH - 24.1, 2000)[1] > LEG.leading + 1:
        raise SystemExit("page %d: the step takes more than one line" % (page.number + 1))
    wipe(page, (X0 + 20, ln["bbox"][1] - 0.5, 546, ln["bbox"][3] + 0.5))
    place(page, X0 + 24.1, ln["bbox"][1] - top_of(P("X", LEG), 100), [para], width=WIDTH - 24.1)


m.cover_version()

# ----------------------------------------------------------------- 3.2
print("3.2: row set, %+.1f pt" % m.set_row(m.page_with("3.1 "), C["tap_row"]))

# ----------------------------------------------------------------- 4.1: items 11 and 12, in the right column
p = m.page_with("4.1 ")
GAP = 20                                                   # as build32.py set the legend
col = (WIDTH - GAP) / 2
x = X0 + col + GAP
was = next(l for l in lines(p) if text_of(l).startswith(C["w_first"]) and l["bbox"][0] > x)
body = min(l["bbox"][1] for l in lines(p) if l["bbox"][0] < X0 + 5 and l["bbox"][1] > was["bbox"][1] and l["bbox"][2] > x + 50)
top = min(l["bbox"][1] for l in lines(p) if l["bbox"][0] >= x - 1 and was["bbox"][1] - 5 < l["bbox"][1] < body)      # the number's
items = legend(C["w_items"], width=col, start=11, gap=5.6)
wipe(p, (x - 2, top - 2.5, 546, body - 3), images=True)
print("4.1: items 11 and 12, down to %.0f of %.0f" % (place(p, x, top - top_of(items, col), [items], width=col, max_y=body - 5), body))

# ----------------------------------------------------------------- 5.1, 6.1, 8
if m.set_para(m.page_with("5.1 "), C["addr_first"], C["addr_old"], C["addr_new"]):
    raise SystemExit("5.1: the paragraph has another number of lines now, and the page is full")
set_step(m.page_with("6.1 "), C["step_first"], C["step"])
page8 = next(pg for pg in doc if pg.number > 2 and any(text_of(l).startswith("8 ") and l["spans"][0]["size"] > 15 for l in lines(pg)))
print("5.1 and 6.1: set; 8: row set, %+.1f pt" % m.set_row(page8, C["help_row"], key=C["help_row"][0][:20]))

# ----------------------------------------------------------------- 9
m.history(C["hist_head"], C["hist"])
print("9: one more row")

# ----------------------------------------------------------------- 4.14, a new page after the last one of 4.13
n = next(pg.number for pg in doc if pg.number > 2 and any(text_of(l).startswith("5 ") and l["spans"][0]["size"] > 15 for l in lines(pg)))
name = os.path.join(HERE, "fig_info_%s.png" % LANG)
with Image.open(name) as im:
    size = im.size
for width in range(448, 320, -4):                          # as large as it fits, tried on a page of its own
    flow = [P(C["sys_h"], H2), P(C["sys_p"]), image(name, width, *size), P(C["sys_cap"], CAP), legend(C["sys_items"]),
            box(*C["sys_warn"], bg=WARNBG, bar=ORANGE)]
    try:
        place_top(type(doc)().new_page(width=595, height=842), PAGE_TOP, flow)
        break
    except RuntimeError:
        continue
else:
    raise SystemExit("4.14 does not fit on one page")
print("4.14: figure %d pt wide, down to %.0f" % (width, place_top(m.new_page(n), PAGE_TOP, flow)))

m.footers()
m.contents()
m.save()

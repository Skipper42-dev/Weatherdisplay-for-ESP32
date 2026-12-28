"""Builds manual 3.0 from the 2.9 PDF:  python build30.py de|en [pdf]

3.0 of 8 December 2026 explains how to get the two keys without paying, and has the four
aircraft symbols:

  - cover; chapter 1: the aircraft in the overview figure with the new symbols
  - 2.3 and 2.4 set again (references to the new pages); new pages 2.5 (OpenWeather) and
    2.6 (Google): the steps, what the display calls and how often, the limits
  - 4.11 set again with a new figure and the new sources of the routes; a new page after it
    on the symbols (figure, how they are told apart, limits)
  - 5.5: two rows; 7: the row on the routes, the tail of the table set again with one more
    row (Google); 8: one row; 9: one more row

Texts are in texts.py, the figures (fig_*.png) come from ../screens/make_screens.py, the
handling of the PDF from ../patch.py. Patches the PDF in docs/ in place (or the one given
as second argument); run each language once, on the 2.9 version.
"""
import io
import os
import sys
import tempfile

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
DOCS = os.path.dirname(TOOLS)
sys.path[:0] = [TOOLS, HERE]

import texts                                                                            # noqa: E402
from kit import X0, X1, WIDTH, WARNBG, ORANGE, P, H2, H3, CAP, box, legend, steps, image, table, wipe, place   # noqa: E402
from patch import Manual, FOOT_Y, TOP, line, lines, place_top, row, rows_of             # noqa: E402

LANG = sys.argv[1] if len(sys.argv) > 1 else "de"
C = texts.DE if LANG == "de" else texts.EN
m = Manual(sys.argv[2] if len(sys.argv) > 2 else
           os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if LANG == "de" else "WeatherDisplay_UserManual.pdf"),
           C, "carl30r")
doc = m.doc
PAGE_TOP = 53.4                                            # the first line of a new page, as 2.7 to 2.9 set it


def fig(name, width):
    path = os.path.join(HERE, "fig_%s_%s.png" % (name, LANG))
    with Image.open(path) as im:
        return image(path, width, *im.size)


def caution(t):
    return box(*t, bg=WARNBG, bar=ORANGE)


# ----------------------------------------------------------------- cover; 1: the overview
m.cover_version()

# By the image's size: in the English PDF it sits inside a form XObject since 2.9 moved page 2.
found = [x for x in range(1, doc.xref_length()) if doc.xref_get_key(x, "Subtype")[1] == "/Image"
         and doc.xref_get_key(x, "Width")[1] == "3200" and doc.xref_get_key(x, "Height")[1] == "1580"]
if len(found) != 1:
    raise SystemExit("the overview figure of 2.8 and 2.9 is not there once, but %d times" % len(found))
xref = found[0]
over = Image.open(io.BytesIO(doc.extract_image(xref)["image"])).convert("RGB")
# the aircraft page is the second picture of the middle row, 498 x 306 with a 9 px frame (build28.py)
fl = Image.open(os.path.join(HERE, "fig_flights_plain_%s.png" % LANG)).convert("RGB")
over.paste(fl.resize((480, 288), Image.LANCZOS), (71 + 640 + 9, 539 + 9))
tmp = tempfile.NamedTemporaryFile(suffix=".png", delete=False)
tmp.close()
over.save(tmp.name, optimize=True)
doc[1].replace_image(xref, filename=tmp.name)
os.unlink(tmp.name)
if Image.open(io.BytesIO(doc.extract_image(xref)["image"])).convert("RGB").tobytes() != over.tobytes():
    raise SystemExit("1: the overview figure was not replaced")
print("1: the aircraft in the overview")

# ----------------------------------------------------------------- 2.3 and 2.4
p = m.page_with("2.3 ")
top = line(p, C["loc_first"])["bbox"][1]
wipe(p, (50, top - 1, 546, FOOT_Y))
end = place_top(p, top, [P(C["loc"]), P(C["key_h"], H2), P(C["key_p"]), steps(C["key_steps"])])
print("2.3 and 2.4 set again, down to %.0f" % end)

# ----------------------------------------------------------------- 4.11, page one
p_fl = m.page_with("4.11 ")
wipe(p_fl, (50, TOP, 546, FOOT_Y), images=True)
first = [P(C["fl_h"], H2), P(C["fl_p"]), fig("flights", 330), P(C["fl_cap"], CAP), legend(C["fl_items"]), P(C["fl_p2"])]
boxes = [box(*C["fl_box"]), box(*C["fl_priv"])]
for k in range(len(boxes), -1, -1):                        # as many of the boxes as fit; the rest go to page two
    try:
        end = place_top(p_fl, PAGE_TOP, first + boxes[:k])
        break
    except RuntimeError:
        continue
else:
    raise SystemExit("4.11: the first page does not fit")
later = boxes[k:]
print("4.11 set again with %d of the boxes, down to %.0f" % (k, end))

# ----------------------------------------------------------------- 5.5
p = m.page_with("5.5 ")
print("5.5: OpenWeather row %+.1f pt, Google row %+.1f pt" % (m.set_row(p, C["cred_ow"]), m.set_row(p, C["cred_google"])))

# ----------------------------------------------------------------- 7: the tail of the table
p = m.page_with(C["src_route"][0])
_, r0, fill0 = row(p, C["src_route"][0])
_, r1, _ = row(p, C["src_after"])
cols = []
for x in sorted(l["bbox"][0] for l in lines(p) if r0.y0 < l["bbox"][1] < r0.y1):
    if not cols or x > cols[-1] + 40:
        cols.append(x)
edges = [X0] + [x - 6 for x in cols[1:]] + [X1]
tail = [C["src_route"]]
between = {round(q.y0): q for q, _ in rows_of(p) if r0.y1 - 1 < q.y0 and q.y1 < r1.y1 + 1}
for _, r in sorted(between.items()):
    # the rows between, as they are: their lines by column
    cells = ["", "", ""]
    for l in sorted(lines(p), key=lambda l: (l["bbox"][1], l["bbox"][0])):
        if r.y0 < (l["bbox"][1] + l["bbox"][3]) / 2 < r.y1:
            k = max(i for i, e in enumerate(edges[:-1]) if l["bbox"][0] > e)
            t = "".join(s["text"] for s in l["spans"]).replace("&", "&amp;").replace("<", "&lt;")
            cells[k] += ("" if not cells[k] or cells[k].endswith("-") else " ") + t
    tail.append(cells)
tail += C["src_rows"]
t = table(None, tail, widths=[b - a for a, b in zip(edges, edges[1:])], zebra_start=2 if min(fill0) < 0.99 else 1)
dy = t.wrap(WIDTH, 2000)[1] - (r1.y1 - r0.y0)
wipe(p, (50, r0.y0 + 0.4, 546, r1.y1 + 0.2))
if abs(dy) > 0.5:
    m.shift(p, r1.y1 + 0.3, dy)
end = place(p, X0, r0.y0, [t], max_y=793)
print("7: %d rows set again, one of them new (%s), %+.1f pt, down to %.0f" % (len(tail), " / ".join(c[0] for c in tail), dy, end))

# ----------------------------------------------------------------- 8, 9
print("8: row %+.1f pt" % m.set_row(m.page_with(C["help_key"]), C["help_ow"], C["help_key"]))
m.history(C["hist_head"], C["hist"])
print("9: one more row")

# ----------------------------------------------------------------- the new pages, the last one first
q = m.new_page(m.page_with("4.11 ").number + 1)          # looked up again: a new page in 9 orphans the old object
end = place_top(q, 52.9, [P(C["sym_h"], H3), fig("symbols", 380), P(C["sym_cap"], CAP), P(C["sym_p"]),
                          table(C["sym_head"], C["sym_rows"], widths=[92, 200, WIDTH - 292]), P(C["sym_p2"]),
                          box(*C["sym_box"])] + later)
print("4.11, the symbols: on the page after it, down to %.0f" % end)

n = m.page_with("3.1 ").number                             # chapter 3 starts on this page
q = m.new_page(n)
end = place_top(q, PAGE_TOP, [P(C["gg_h"], H2), P(C["gg_p"]), steps(C["gg_steps"]),
                              table(C["gg_tab_head"], C["gg_tab_rows"], widths=[118, WIDTH - 118 - 78, 78]), P(C["gg_p2"]),
                              caution(C["gg_warn"]), box(*C["gg_priv"])])
print("2.6: on page %d once 2.5 is in, down to %.0f" % (n + 2, end))
q = m.new_page(n)
end = place_top(q, PAGE_TOP, [P(C["ow_h"], H2), P(C["ow_p"]), steps(C["ow_steps"]),
                              table(C["ow_tab_head"], C["ow_tab_rows"], widths=[150, WIDTH - 150 - 92, 92]),
                              caution(C["ow_warn"]), box(*C["ow_box"])])
print("2.5: on page %d, down to %.0f" % (n + 1, end))

m.footers()
m.contents()
m.save()

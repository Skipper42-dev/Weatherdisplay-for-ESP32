"""Builds manual 3.1 from the 3.0 PDF:  python build31.py de|en [pdf]

3.1 of 12 December 2026 explains the FlightAware key and catches up with the firmware:

  - cover; 2.2: the last step; new page 2.7: the FlightAware key, its cost, its licence
  - 4.11: the two boxes and the page on the symbols (airliners told by their type)
  - 5.1: the CrowPanel's address; 5.2 and 5.5: new figures and one more row each; 5.2: how far
    back the log goes; 6.1: the third step
  - 7 and 8: one row each; 9: one more row

Texts are in texts.py, what stays of 5.5 comes from the texts of 2.7 and 3.0; the
figures (fig_*.png) come from ../screens/make_screens.py, the handling of the PDF from
../patch.py. Patches the PDF in docs/ in place (or the one given as second argument); run each
language once, on the 3.0 version.
"""
import importlib.util
import os
import sys

import pymupdf
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
DOCS = os.path.dirname(TOOLS)
sys.path[:0] = [TOOLS, HERE]

from kit import (X0, WIDTH, WARNBG, ORANGE, P, H2, H3, CAP, LEG, box, steps, image, table, wipe,   # noqa: E402
                 place)
from patch import Manual, FOOT_Y, TOP, line, lines, text_of, place_top                             # noqa: E402

LANG = sys.argv[1] if len(sys.argv) > 1 else "de"


def texts_of(version):
    spec = importlib.util.spec_from_file_location("texts_" + version.replace(".", ""), os.path.join(TOOLS, version, "texts.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod.DE if LANG == "de" else mod.EN


C, T27, T30 = (texts_of(v) for v in ("v3.1", "v2.7", "v3.0"))
m = Manual(sys.argv[2] if len(sys.argv) > 2 else
           os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if LANG == "de" else "WeatherDisplay_UserManual.pdf"),
           C, "carl31r")
PAGE_TOP = 53.4                                            # the first line of a new page, as 2.7 to 3.0 set it


def fig(name, width, version="v3.1"):
    path = os.path.join(TOOLS, version, "fig_%s_%s.png" % (name, LANG))
    with Image.open(path) as im:
        return image(path, width, *im.size)


def caution(t):
    return box(*t, bg=WARNBG, bar=ORANGE)


def page_again(page, top, flowables):
    """Sets a whole page again, from `top`."""
    wipe(page, (50, TOP, 546, FOOT_Y), images=True)
    return place_top(page, top, flowables)


def set_step(page, first, text):
    """Sets the text of one numbered step again; what is below moves if it gets longer."""
    lns = sorted((l for l in lines(page) if l["bbox"][0] > X0 + 20), key=lambda l: l["bbox"][1])
    i = next(k for k, l in enumerate(lns) if text_of(l).startswith(first))
    item = [lns[i]]
    for l in lns[i + 1:]:
        if l["bbox"][1] - item[-1]["bbox"][1] > LEG.leading + 1:
            break
        item.append(l)
    top, bottom = item[0]["bbox"][1], item[-1]["bbox"][3]
    para = P(text, LEG)
    grow = round(para.wrap(WIDTH - 24.1, 2000)[1] / LEG.leading) - len(item)
    if grow:
        m.shift(page, bottom + 1.5, grow * LEG.leading)
    wipe(page, (X0 + 20, top - 0.5, 546, bottom + 0.5))
    place(page, X0 + 24.1, top + STEP_TOP, [para], width=WIDTH - 24.1)
    return grow


def step_top():
    """How much higher than its first line of text a LEG paragraph has to be placed."""
    doc = pymupdf.open()
    pg = doc.new_page(width=595, height=842)
    place(pg, X0, 100, [P("X", LEG)])
    return 100 - min(l["bbox"][1] for l in lines(pg))


STEP_TOP = step_top()

# ----------------------------------------------------------------- cover; 2.2
m.cover_version()
print("2.2: last step, %+d lines" % set_step(m.page_with(C["setup_first"]), C["setup_first"], C["setup"]))

# ----------------------------------------------------------------- 4.11
p = m.page_with("4.11 ")
top = line(p, C["fl_box"][0])["bbox"][1]
wipe(p, (50, top - 9, 546, FOOT_Y))
boxes = [box(*C["fl_box"]), box(*C["fl_priv"])]
for k in (2, 1):                                           # both, or the second one on the next page
    try:
        end = place_top(p, top, boxes[:k])
        break
    except RuntimeError:
        continue
else:
    raise SystemExit("4.11: the first box does not fit")
print("4.11: %d of the boxes on the first page, down to %.0f" % (k, end))
q = m.page_with(T30["sym_h"], p.number + 1)
end = page_again(q, 52.9, [P(T30["sym_h"], H3), fig("symbols", 380, "v3.0"), P(T30["sym_cap"], CAP), P(C["sym_p"]),
                           table(T30["sym_head"], C["sym_rows"], widths=[92, 200, WIDTH - 292]), P(C["sym_p2"]),
                           box(*C["sym_box"])] + boxes[k:])
print("4.11, the symbols: down to %.0f" % end)

# ----------------------------------------------------------------- 5.1, 5.2
p = m.page_with("5.1 ")
if abs(m.set_row(p, C["addr_7"][1:], C["addr_7"][0])) > 0.5:
    raise SystemExit("5.1: the row of the 7 inch display changed its height")
print("5.1: two addresses, down to %.0f" % m.append_rows(p, C["addr_after"], C["addr_rows"]))
p = m.page_with("5.2 ")
old = max((r for im in p.get_images(full=True) for r in p.get_image_rects(im[0])), key=lambda r: r.width)
f = fig("set", 370)                                        # as high as the old one, so nothing moves
if abs(f.drawHeight - old.height) > 0.5:
    raise SystemExit("5.2: the figure is %.1f pt high, the old one %.1f" % (f.drawHeight, old.height))
wipe(p, (50, old.y0 - 1, 546, old.y1), images=True)
place(p, X0, old.y0, [f])
print("5.2: new figure, one more row, down to %.0f" % m.append_rows(p, C["set_after"], [C["set_fa"]]))
print("5.2: paragraph on the log, %+d lines" % m.set_para(m.page_with(C["log"][0]), *C["log"]))

# ----------------------------------------------------------------- 5.5
web = T27["cred_rows"][2]
end = page_again(m.page_with("5.5 "), 54.4, [
    P(T27["cred_h"], H2), P(T27["cred_p"]), fig("keys", WIDTH), P("", CAP),
    table(T27["cred_head"], [T30["cred_ow"], T30["cred_google"], C["cred_fa"], web], widths=[145, WIDTH - 145]),
    P(T27["cred_safe_h"], H3), P(T27["cred_safe"]), caution(T27["cred_warn"]), box(*T27["cred_box"])])
print("5.5: down to %.0f" % end)

# ----------------------------------------------------------------- 6.1, 7, 8, 9
print("6.1: third step, %+d lines" % set_step(m.page_with("6.1 "), C["fw_first"], C["fw"]))
print("7: row %+.1f pt" % m.set_row(m.page_with(C["src_route"][0]), C["src_route"]))
print("8: row %+.1f pt" % m.set_row(m.page_with("8 "), C["help_wifi"]))
m.history(C["hist_head"], C["hist"])
print("9: one more row")

# ----------------------------------------------------------------- 2.7, the new page before chapter 3
n = m.page_with("3.1 ").number
end = place_top(m.new_page(n), PAGE_TOP, [
    P(C["fa_h"], H2), P(C["fa_p"]), caution(C["fa_lic"]), steps(C["fa_steps"]),
    table(C["fa_tab_head"], C["fa_tab_rows"], widths=[118, WIDTH - 118 - 92, 92]), caution(C["fa_warn"]), box(*C["fa_priv"])])
print("2.7: on page %d, down to %.0f" % (n + 1, end))

m.footers()
m.contents()
m.save()

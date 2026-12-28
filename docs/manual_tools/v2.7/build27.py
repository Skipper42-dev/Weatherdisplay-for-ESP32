"""Builds manual 2.7 from the 2.6 PDF:  python build27.py de|en

2.7 brings the manual up to the firmware of 3 December 2026:

  - 2.3 location needs a Google key; new 2.4: how to get and enter the OpenWeather key
  - 4.10 star map: new figure and legend; a new page on the visible ISS passes
  - 5.2 satellites and password prompt, 5.3 MQTT password
  - 5.4 changing the WiFi: new figure, falls back to the previous WiFi
  - new page 5.5 credentials
  - 8 troubleshooting: four more rows; 9: one more row
  - version and date on the cover, footers, page numbers, contents (now with links)

Texts are in texts.py, the figures (fig_*.png) come from ../screens/make_screens.py. Patches
the PDF in docs/ in place; run each language once, on the 2.6 version. Needs PyMuPDF,
ReportLab and the Carlito font (../fonts.py finds it).
"""
import os
import re
import sys

import pymupdf as fitz

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)                       # docs/manual_tools
DOCS = os.path.dirname(TOOLS)                       # docs
sys.path[:0] = [TOOLS, HERE]

import texts                                                                            # noqa: E402
from fonts import CARLITO                                                               # noqa: E402
from kit import (X0, X1, WIDTH, GREY, INK, ORANGE, WARNBG, RULE, P, BODY, H2, H3, CAP, table,  # noqa: E402
                 box, legend, steps, image, wipe, place, move)

LANG = sys.argv[1] if len(sys.argv) > 1 else "de"
C = texts.DE if LANG == "de" else texts.EN
PDF = os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if LANG == "de" else "WeatherDisplay_UserManual.pdf")
REG = CARLITO["Carlito-Regular"]
RN = "carl27r"                        # a new name: never reuse a subset already in the file
FOOT_Y = 795                          # everything below is footer
FOOT_BASE = 815.0
TOP = 45                              # nothing on a page is higher than this


def rgb(col):
    return (col.red, col.green, col.blue)


def lines(page):
    for b in page.get_text("dict")["blocks"]:
        yield from b.get("lines", [])


def text_of(ln):
    return "".join(s["text"] for s in ln["spans"])


def line(page, prefix):
    """The one line that starts with `prefix`."""
    hit = [ln for ln in lines(page) if text_of(ln).startswith(prefix)]
    if not hit:
        raise SystemExit("page %d: no line starts with %r" % (page.number + 1, prefix))
    return hit[0]


def page_with(prefix):
    return next(pg for pg in doc if pg.number > 1 and any(text_of(ln).startswith(prefix) for ln in lines(pg)))


def fig(name, width):
    path = os.path.join(HERE, "fig_%s_%s.png" % (name, LANG))
    pm = fitz.Pixmap(path)
    return image(path, width, pm.width, pm.height)


def place_top(page, top, flowables):
    """place(), but `top` is where the first line of text is to start, as get_text() reports it."""
    t = fitz.open()
    pg = t.new_page(width=595, height=842)
    place(pg, X0, 100, flowables[:1])
    off = min(ln["bbox"][1] for ln in lines(pg)) - 100
    return place(page, X0, top - off, flowables)


def content_bottom(page, below):
    ys = [ln["bbox"][3] for ln in lines(page) if below < ln["bbox"][1] < FOOT_Y]
    ys += [r.y1 for im in page.get_images(full=True) for r in page.get_image_rects(im[0]) if below < r.y0 < FOOT_Y]
    ys += [d["rect"].y1 for d in page.get_drawings() if below < d["rect"].y0 < FOOT_Y]
    return max(ys) if ys else below


def shift_down(page, below, dy):
    """Moves everything between `below` and the footer by dy, from the untouched copy."""
    bottom = content_bottom(orig[page.number], below)
    if bottom + dy > 791:
        raise SystemExit("page %d: %.1f pt more do not fit (content ends at %.1f)" % (page.number + 1, dy, bottom))
    wipe(page, (50, below, 546, bottom + 1), images=True)
    move(page, orig, page.number, (0, below, page.rect.width, bottom + 1), dy)


def body_rows(page):
    return [d["rect"] for d in page.get_drawings() if d.get("fill") and d["rect"].width > 400
            and 12 < d["rect"].height < 150 and d["rect"].y1 < FOOT_Y and d["rect"].y0 > TOP]


def set_row(page, row):
    """Sets a table row again; what is below moves if its height changes."""
    ln = line(page, row[0])
    mid = (ln["bbox"][1] + ln["bbox"][3]) / 2
    d = next(d for d in page.get_drawings() if d.get("fill") and d["rect"].width > 400 and d["rect"].height > 12
             and d["rect"].y0 < mid < d["rect"].y1)
    r, zebra = d["rect"], 2 if min(d["fill"]) < 0.99 else 1
    x2 = min(l["bbox"][0] for l in lines(page) if l["bbox"][0] > ln["bbox"][0] + 40 and r.y0 < l["bbox"][1] < r.y1)
    w1 = x2 - 6 - X0
    t = table(None, [row], widths=[w1, WIDTH - w1], zebra_start=zebra)
    _, h = t.wrap(WIDTH, 2000)
    dy = h - r.height
    if abs(dy) > 0.5:
        shift_down(page, r.y1 + 0.3, dy)
    wipe(page, (50, r.y0 + 0.4, 546, r.y1 + 0.2))
    place(page, X0, r.y0, [t], max_y=792)
    print("page %d: row %r set again, %+.1f pt" % (page.number + 1, row[0], dy))


def new_page(before):
    q = doc.new_page(pno=before, width=595.2756, height=841.8898)
    q.draw_line(fitz.Point(X0, 802.2), fitz.Point(X1, 802.2), color=rgb(RULE), width=0.5)
    return q


def footer(page, number):
    t = C["page"] % number
    page.insert_text((X0, FOOT_BASE), C["footer_new"], fontname=RN, fontfile=REG, fontsize=9, color=rgb(GREY))
    page.insert_text((X1 - FONT.text_length(t, 9), FOOT_BASE), t, fontname=RN, fontfile=REG, fontsize=9, color=rgb(GREY))


doc = fitz.open(PDF)
orig = fitz.open(PDF)                 # untouched, for moving page parts
FONT = fitz.Font(fontfile=REG)
if not any(text_of(ln).startswith(C["version_old"]) for ln in lines(doc[0])):
    raise SystemExit("%s is not version 2.6" % os.path.basename(PDF))

# ----------------------------------------------------------------- 2.3 location, 2.4 key
p = page_with("2.3 ")
top = line(p, C["loc_first"])["bbox"][1]
wipe(p, (50, top - 1, 546, FOOT_Y))
end = place_top(p, top, [P(C["loc"]), P(C["key_h"], H2), P(C["key_p"]), steps(C["key_steps"])])
print("2.3 set again, 2.4 new, down to %.0f" % end)

# ----------------------------------------------------------------- 4.10 star map
p_sky = page_with("4.10 ")
top = line(p_sky, "4.10 ")["bbox"][1]
wipe(p_sky, (50, TOP, 546, FOOT_Y), images=True)
end = place_top(p_sky, top, [P(C["sky_h"], H2), P(C["sky_p"]), fig("sky", 272), P(C["sky_cap"], CAP),
                             legend(C["sky_items"]), P(C["sky_tap"]), P(C["sky_sats"])])
print("4.10 set again, down to %.0f" % end)

# ----------------------------------------------------------------- 5.2 and 5.3: single parts
set_row(page_with("5.2 "), C["row_sat"])
p = next(pg for pg in doc if any(text_of(ln).startswith(C["pw_box"][0]) for ln in lines(pg)))
t = line(p, C["pw_box"][0])["bbox"][1]
r = next(d["rect"] for d in p.get_drawings() if d.get("fill") and d["rect"].width > 400 and d["rect"].y0 < t < d["rect"].y1)
wipe(p, (50, r.y0 - 1, 546, r.y1 + 1))
place(p, X0, r.y0, [box(*C["pw_box"])])
print("5.2: password box set again")
set_row(page_with("5.3 "), C["row_mqtt"])

# ----------------------------------------------------------------- 5.4 changing the WiFi
p_wifi = page_with("5.4 ")
top = line(p_wifi, "5.4 ")["bbox"][1]
wipe(p_wifi, (50, TOP, 546, FOOT_Y), images=True)
end = place_top(p_wifi, top, [P(C["wifi_h"], H2), P(C["wifi_p"]), fig("wifi", WIDTH), P("", CAP), steps(C["wifi_steps"]),
                              box(*C["wifi_box"])])
print("5.4 set again, down to %.0f" % end)

# ----------------------------------------------------------------- 8 troubleshooting
p = page_with("8 ")
rows = body_rows(p)
last = max(rows, key=lambda r: r.y1)
x2 = min(ln["bbox"][0] for ln in lines(p) if ln["bbox"][0] > 120 and last.y0 < ln["bbox"][1] < last.y1)
w1 = x2 - 6 - X0
n = len(rows) - 1                                                  # without the head
end = place(p, X0, last.y1, [table(None, C["help_rows"], widths=[w1, WIDTH - w1], zebra_start=n + 1)], max_y=797)
print("8: %d rows added to %d, down to %.0f" % (len(C["help_rows"]), n, end))

# ----------------------------------------------------------------- 9 history
p = doc[len(doc) - 1]
rows = body_rows(p)
head, last = min(rows, key=lambda r: r.y0), max(rows, key=lambda r: r.y1)
widths = [62.6, 120.5, WIDTH - 183.1]
row = table(None, [C["hist"]], widths=widths, zebra_start=len(rows))
try:
    place(p, X0, last.y1, [row])
    print("9: row added on the last page")
except RuntimeError:
    place(new_page(-1), X0, head.y0, [table(C["hist_head"], [C["hist"]], widths=widths, zebra_start=len(rows))])
    print("9: continued on a new page")

# ----------------------------------------------------------------- the two new pages, the later one first
n_wifi, n_sky = p_wifi.number, p_sky.number
q = new_page(n_wifi + 1)
end = place_top(q, 54.4, [P(C["cred_h"], H2), P(C["cred_p"]), fig("keys", WIDTH), P("", CAP),
                          table(C["cred_head"], C["cred_rows"], widths=[145, WIDTH - 145]), P(C["cred_safe_h"], H3),
                          P(C["cred_safe"]), box(*C["cred_warn"], bg=WARNBG, bar=ORANGE), box(*C["cred_box"])])
print("5.5 new, down to %.0f" % end)
q = new_page(n_sky + 1)
end = place_top(q, 52.9, [P(C["iss_h"], H3)] + [P(t) for t in C["iss_p"]] +
                [fig("pass", 272), P(C["iss_cap"], CAP), legend(C["iss_items"]), P(C["iss_back"]),
                 box(*C["iss_box"]), box(*C["sat_box"])])
print("4.10: page on the ISS passes new, down to %.0f" % end)

# ----------------------------------------------------------------- cover
p = doc[0]
s = next(s for ln in lines(p) for s in ln["spans"] if s["text"].startswith(C["version_old"]))
wipe(p, (56, s["bbox"][1] - 1, 540, s["bbox"][3] + 1))
p.insert_text((X0, s["origin"][1]), C["version_new"], fontname=RN, fontfile=REG, fontsize=12.5, color=rgb(GREY))

# ----------------------------------------------------------------- footers: version and page number
for p in doc:
    if p.number == 0:
        continue
    if any(ln["bbox"][1] > FOOT_Y for ln in lines(p)):
        wipe(p, (50, 804, 546, 819))
    footer(p, p.number + 1)
left = [p.number + 1 for p in doc if "2.6" in "".join(text_of(ln) for ln in lines(p) if ln["bbox"][1] > FOOT_Y)]
if left:
    raise SystemExit("old footers on pages %s" % left)
print("footers: %d" % (len(doc) - 1))

# ----------------------------------------------------------------- contents: page numbers and links
p = doc[1]
for lk in p.get_links():
    p.delete_link(lk)
done = 0
for k in range(1, 10):
    ln = next(l for l in lines(p) if re.match(r"%d \S" % k, text_of(l)) and l["spans"][0]["size"] < 11)
    y0, y1, base = ln["bbox"][1], ln["bbox"][3], ln["spans"][0]["origin"][1]
    title = text_of(ln).strip()
    target = next(pg.number for pg in doc if any(text_of(l).strip() == title and l["spans"][0]["size"] > 15 for l in lines(pg)))
    old = next((s for l in lines(p) for s in l["spans"] if abs(s["origin"][1] - base) < 1
                and re.search(r"\d+\s*$", s["text"]) and s["bbox"][2] > X1 - 3), None)
    num = str(target + 1)
    if old is None:
        raise SystemExit("contents: no page number for %r" % title)
    if re.search(r"(\d+)\s*$", old["text"]).group(1) != num:
        x = X1 - FONT.text_length(num, 10.5)
        wipe_r = fitz.Rect(x - 0.6, y0 + 0.5, X1 + 1, y1 - 0.5)
        p.add_redact_annot(wipe_r, fill=(1, 1, 1))
        p.apply_redactions(images=fitz.PDF_REDACT_IMAGE_NONE, graphics=fitz.PDF_REDACT_LINE_ART_NONE)
        p.insert_text((x, base), num, fontname=RN, fontfile=REG, fontsize=10.5, color=rgb(INK))
        done += 1
    p.insert_link(dict(kind=fitz.LINK_GOTO, **{"from": fitz.Rect(X0, y0, X1, y1)}, page=target, to=fitz.Point(0, 0)))
print("contents: %d page numbers changed, 9 links" % done)

md = doc.metadata
md["subject"] = C["subject"]
md["modDate"] = fitz.get_pdf_now()
doc.set_metadata(md)
doc.subset_fonts()
orig.close()
tmp = PDF + ".tmp"
doc.save(tmp, garbage=4, deflate=True)
doc.close()
os.replace(tmp, PDF)
print(PDF, "written")

"""Builds manual 2.6 from the 2.5 PDF:  python3 build26.py de|en

2.6 adds the 7-inch display (Waveshare ESP32-S3-Touch-LCD-7C, 800 x 480) and the
moon-event order of 29 November 2026:

  - cover: the models line names the two 800 x 480 sizes
  - 4.1: legend item 10 (MOON) - the earlier of moonrise and moonset is on the left
  - 4.2: how far the radar film reaches, now per model; in German the paragraph
    gets one line longer and the rest of the page moves down by that line
  - 5.1: the address table gets a row for wetterdisplay-800c.local; the rest of
    the page moves down by one row
  - version and date on the cover, the footers, one row in chapter 9 (on a new
    page if chapter 9 is full)

Run from anywhere; paths are relative to this file. Needs PyMuPDF, ReportLab and
the Carlito font. Patches the PDF in docs/ in place; run each language once.
"""
import os
import sys

import fitz

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)                       # docs/manual_tools
DOCS = os.path.dirname(TOOLS)                       # docs
sys.path.insert(0, TOOLS)

from kit import FD, X0, X1, WIDTH, GREY, INK, P, BODY, LEG, table, wipe, place, move  # noqa: E402
from reportlab.platypus import Paragraph                                                # noqa: E402

L = sys.argv[1] if len(sys.argv) > 1 else "de"
DE = L == "de"
PDF = os.path.join(DOCS, "Wetterdisplay_Bedienungsanleitung.pdf" if DE else "WeatherDisplay_UserManual.pdf")

REG = FD + "Carlito-Regular.ttf"
RN = "carl26r"                       # a new name: never reuse a subset already in the file

C = dict(
    de=dict(
        version_old="Version 2.5", version_new="Version 2.6  ·  Ausgabe vom 29. November 2026",
        footer_old="Wetterdisplay · Bedienungsanleitung · Version 2.5",
        footer_new="Wetterdisplay · Bedienungsanleitung · Version 2.6",
        page="Seite %d",
        # cover: {old line: new line}
        cover={"480 × 320, 800 × 480 und 1024 × 600 Bildpunkten.":
               "480 × 320, 800 × 480 (5 und 7 Zoll) und 1024 × 600 Bildpunkten."},
        moon_old="MOON – die aktuelle Mondphase",
        moon_new="<b>MOON</b> – die Mondphase, darunter der nächste Mondauf- und -untergang, der frühere links",
        radar_first="Die Karte zeigt den Niederschlag",
        radar_old="Das kleine zeigt bis zu zwei Stunden, das mit 800 × 480 Bildpunkten 35 Minuten und das "
                  "größte 10 Minuten.",
        radar_new="Das kleine und das 7-Zoll-Display zeigen bis zu zwei Stunden, das 5-Zoll-Display mit "
                  "800 × 480 Bildpunkten 35 Minuten, das mit 1024 × 600 Bildpunkten 10 Minuten.",
        addr_head=["Display", "Adresse"],
        addr_rows=[["480 × 320 Bildpunkte", "http://wetterdisplay-480.local/"],
                   ["800 × 480 Bildpunkte, 5 Zoll", "http://wetterdisplay-800.local/"],
                   ["800 × 480 Bildpunkte, 7 Zoll", "http://wetterdisplay-800c.local/"],
                   ["1024 × 600 Bildpunkte", "http://wetterdisplay-1024.local/"]],
        hist_head=["Version", "Datum", "Änderung"],
        hist=["2.6", "29. November 2026",
              "Neu: das 7-Zoll-Display (Waveshare ESP32-S3-Touch-LCD-7C) mit 800 × 480 Bildpunkten "
              "(Titelseite, Kapitel 4.2 und 5.1). Von Mondaufgang und Monduntergang steht der frühere links "
              "(4.1). Die Statusseite zeigt bei „Heap frei“ auch den niedrigsten Stand seit dem Start."],
        subject="Bedienungsanleitung Wetterdisplay, Version 2.6",
    ),
    en=dict(
        version_old="Version 2.5", version_new="Version 2.6  ·  issued 29 November 2026",
        footer_old="Weather display · User manual · Version 2.5",
        footer_new="Weather display · User manual · Version 2.6",
        page="Page %d",
        cover={"star map – for the models with 480 × 320, 800 × 480 and":
               "star map – for the models with 480 × 320, 800 × 480 (5″ and 7″)",
               "1024 × 600 pixels.": "and 1024 × 600 pixels."},
        moon_old="MOON – the current phase of the moon",
        moon_new="<b>MOON</b> – the moon phase, below it the next moonrise and moonset – the earlier on the left",
        radar_first="The map shows precipitation",
        radar_old="the small one shows up to two hours, the one with 800 × 480 pixels 35 minutes and the "
                  "largest 10 minutes.",
        radar_new="the small one and the 7-inch one show up to two hours, the 5-inch one with 800 × 480 "
                  "pixels 35 minutes and the one with 1024 × 600 pixels 10 minutes.",
        addr_head=["Display", "Address"],
        addr_rows=[["480 × 320 pixels", "http://wetterdisplay-480.local/"],
                   ["800 × 480 pixels, 5 inch", "http://wetterdisplay-800.local/"],
                   ["800 × 480 pixels, 7 inch", "http://wetterdisplay-800c.local/"],
                   ["1024 × 600 pixels", "http://wetterdisplay-1024.local/"]],
        hist_head=["Version", "Date", "Change"],
        hist=["2.6", "29 November 2026",
              "New: the 7-inch display (Waveshare ESP32-S3-Touch-LCD-7C) with 800 × 480 pixels (cover, "
              "chapters 4.2 and 5.1). Of moonrise and moonset, the earlier is now on the left (4.1). The status "
              "page also shows the lowest level since the start at “Heap free”."],
        subject="Weather display user manual, version 2.6",
    ),
)[L]

FOOT_Y = 795                          # everything below is footer


def rgb(col):
    return (col.red, col.green, col.blue)


def lines(page):
    for b in page.get_text("dict")["blocks"]:
        for ln in b.get("lines", []):
            yield ln


def text_of(ln):
    return "".join(s["text"] for s in ln["spans"])


def para_markup(lns):
    out = ""
    for ln in lns:
        for s in ln["spans"]:
            t = s["text"].replace("&", "&amp;").replace("<", "&lt;")
            out += ("<b>%s</b>" % t) if "Bold" in s["font"] else t
        if not out.endswith(" ") and not out.endswith("-"):
            out += " "
    return out.strip().replace("</b><b>", "")


def top_offset(style, width):
    """How far below the y handed to place() the first line's bbox starts."""
    d = fitz.open()
    pg = d.new_page(width=595, height=842)
    place(pg, X0, 100, [P("Xg Test", style)], width=width)
    return min(ln["bbox"][1] for ln in lines(pg)) - 100


def content_bottom(page, below):
    """The lowest thing on the page between `below` and the footer."""
    ys = [ln["bbox"][3] for ln in lines(page) if below < ln["bbox"][1] < FOOT_Y]
    ys += [r.y1 for im in page.get_images(full=True) for r in page.get_image_rects(im[0])
           if below < r.y0 < FOOT_Y]
    ys += [d["rect"].y1 for d in page.get_drawings() if below < d["rect"].y0 < FOOT_Y]
    return max(ys) if ys else below


def shift_down(page, orig, below, dy):
    """Moves everything between `below` and the footer down by dy, from the untouched
    copy of the page in `orig`. The caller has already wiped the region."""
    bottom = content_bottom(orig[page.number], below)
    if bottom + dy > 790.5:
        raise SystemExit("page %d: %.1f pt more do not fit (content ends at %.1f)"
                         % (page.number + 1, dy, bottom))
    clip = (0, below, page.rect.width, bottom + 1)
    wipe(page, (50, below, 546, bottom + 1), images=True)
    move(page, orig, page.number, clip, dy)
    return bottom


doc = fitz.open(PDF)
orig = fitz.open(PDF)                 # untouched, for moving page parts


def page_with(prefix):
    return next(pg for pg in doc if any(text_of(ln).startswith(prefix) for ln in lines(pg)))


# ----------------------------------------------------------------- cover: the models
p = doc[0]
done = 0
for ln in list(lines(p)):
    t = text_of(ln).strip()
    if t in C["cover"]:
        s = ln["spans"][0]
        wipe(p, (56, ln["bbox"][1] - 0.5, 546, ln["bbox"][3] + 0.5))
        p.insert_text(s["origin"], C["cover"][t], fontname=RN, fontfile=REG, fontsize=s["size"],
                      color=rgb(INK))
        done += 1
if done != len(C["cover"]):
    raise SystemExit("cover: %d of %d model lines found" % (done, len(C["cover"])))
print("cover: models line(s) set again")

# ----------------------------------------------------------------- 4.1: MOON
p = page_with("4.1 ")
lns = list(lines(p))
first = next(ln for ln in lns if text_of(ln).startswith(C["moon_old"]))
x, y0 = first["bbox"][0], first["bbox"][1]
item = [ln for ln in lns if abs(ln["bbox"][0] - x) < 1 and y0 - 1 < ln["bbox"][1] < y0 + 20]
if len(item) != 2:
    raise SystemExit("4.1: expected the MOON item on two lines, found %d" % len(item))
w = X1 - x
wipe(p, (x - 1, y0 - 1, 546, item[-1]["bbox"][3] + 1))
end = place(p, x, y0 - top_offset(LEG, w), [P(C["moon_new"], LEG)], width=w)
new_item = [ln for ln in lines(p) if abs(ln["bbox"][0] - x) < 1 and y0 - 2 < ln["bbox"][1] < y0 + 30]
if len(new_item) != 2:
    raise SystemExit("4.1: the new MOON text takes %d lines, not 2" % len(new_item))
print("4.1: MOON item set again")

# ----------------------------------------------------------------- 4.2: radar reach
p = page_with("4.2 ")
lns = list(lines(p))
i0 = next(i for i, ln in enumerate(lns) if text_of(ln).startswith(C["radar_first"]))
para = [lns[i0]]
for ln in lns[i0 + 1:]:
    if abs(ln["bbox"][1] - para[-1]["bbox"][1] - 14.8) < 1 and ln["bbox"][0] < 60:
        para.append(ln)
    else:
        break
text = para_markup(para)
if C["radar_old"] not in text:
    raise SystemExit("4.2: the sentence to replace is not in the paragraph:\n" + text)
text = text.replace(C["radar_old"], C["radar_new"])
old_top, old_bottom = para[0]["bbox"][1], para[-1]["bbox"][3]
_, h = Paragraph(text, BODY).wrap(WIDTH, 2000)
grow = round(h / BODY.leading) - len(para)
if grow:
    # the paragraph gets longer: first the figure and everything after it move down
    shift_down(p, orig, old_bottom + 1.5, grow * BODY.leading)
wipe(p, (50, old_top - 1, 546, old_bottom + 1))
place(p, X0, old_top - top_offset(BODY, WIDTH), [P(text)])
print("4.2: radar paragraph set again, %d line(s) longer" % grow)

# ----------------------------------------------------------------- 5.1: address table
p = page_with("5.1 ")
lns = list(lines(p))
u480 = next(ln for ln in lns if text_of(ln).strip() == "http://wetterdisplay-480.local/")
u1024 = next(ln for ln in lns if text_of(ln).strip() == "http://wetterdisplay-1024.local/")
cells = [d["rect"] for d in p.get_drawings() if d.get("fill") and d["rect"].width > 400
         and u480["bbox"][1] - 40 < d["rect"].y0 < u1024["bbox"][3]]
t_head = min(cells, key=lambda r: r.y0)
t_top, t_bottom = t_head.y0, max(r.y1 for r in cells)
body_rows = [r for r in cells if r != t_head]
if len(body_rows) != 3:
    raise SystemExit("5.1: expected 3 rows in the address table, found %d" % len(body_rows))
row_h = sum(r.height for r in body_rows) / 3
col1 = u480["bbox"][0] - 6 - X0                  # the cell padding is 6 pt
# everything under the table moves down by one row; then the table is set again
shift_down(p, orig, t_bottom + 0.3, row_h)
wipe(p, (50, t_top - 0.3, 546, t_bottom + 0.3))
place(p, X0, t_top, [table(C["addr_head"], C["addr_rows"], widths=[col1, WIDTH - col1])])
print("5.1: address table with 4 rows (row %.1f pt), page below moved" % row_h)

# ----------------------------------------------------------------- cover: version
p = doc[0]
s = next(s for ln in lines(p) for s in ln["spans"] if s["text"].startswith(C["version_old"]))
wipe(p, (56, s["bbox"][1] - 1, 540, s["bbox"][3] + 1))
p.insert_text((X0, s["origin"][1]), C["version_new"], fontname=RN, fontfile=REG, fontsize=12.5,
              color=rgb(GREY))

# ----------------------------------------------------------------- footers
nf = 0
foot = None
for p in doc:
    for ln in list(lines(p)):
        s = ln["spans"][0]
        if text_of(ln).strip() == C["footer_old"]:
            foot = s
            wipe(p, (50, s["bbox"][1] - 0.5, s["bbox"][2] + 1, s["bbox"][3] + 0.5))
            p.insert_text(s["origin"], C["footer_new"], fontname=RN, fontfile=REG, fontsize=9, color=rgb(GREY))
            nf += 1
            break
if nf != len(doc) - 1:
    raise SystemExit("footers: %d replaced, expected %d" % (nf, len(doc) - 1))
print("footers: %d" % nf)

# ----------------------------------------------------------------- 9 history: one more row
p = doc[len(doc) - 1]
rows = [d["rect"] for d in p.get_drawings()
        if d.get("fill") and d["rect"].width > 400 and 10 < d["rect"].height < 150 and d["rect"].y1 < 790]
head = min(rows, key=lambda r: r.y0)
body = [r for r in rows if r != head]
last = max(r.y1 for r in body)
n_rows = len(body)
widths = [62.6, 120.5, WIDTH - 183.1]
try:
    place(p, X0, last, [table(None, [C["hist"]], widths=widths, zebra_start=n_rows + 1)])
    print("history: row added on page %d" % len(doc))
except RuntimeError:
    W, H = p.rect.width, p.rect.height
    rule = next(d for d in p.get_drawings() if d["rect"].y0 > FOOT_Y and d.get("color") and not d.get("fill"))
    head_y = head.y0
    q = doc.new_page(width=W, height=H)
    q.draw_line(fitz.Point(rule["rect"].x0, rule["rect"].y0), fitz.Point(rule["rect"].x1, rule["rect"].y0),
                color=rule["color"], width=rule.get("width") or 0.5)
    q.insert_text((foot["origin"][0], foot["origin"][1]), C["footer_new"], fontname=RN, fontfile=REG,
                  fontsize=9, color=rgb(GREY))
    num = C["page"] % len(doc)
    fnt = fitz.Font(fontfile=REG)
    q.insert_text((X1 - fnt.text_length(num, 9), foot["origin"][1]), num, fontname=RN, fontfile=REG,
                  fontsize=9, color=rgb(GREY))
    place(q, X0, head_y, [table(C["hist_head"], [C["hist"]], widths=widths, zebra_start=n_rows + 1)])
    print("history: continued on a new page %d" % len(doc))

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

"""Style kit reproducing the manual's look in ReportLab, plus PyMuPDF helpers to wipe,
move and place blocks on existing pages."""
import io
import os
import re
from xml.sax.saxutils import escape

import pymupdf as fitz
from reportlab.pdfgen import canvas
from reportlab.platypus import (Paragraph, Table, TableStyle, Spacer, Image, Frame, KeepTogether,
                                Flowable)
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib import colors
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfbase.pdfmetrics import registerFontFamily

from fonts import CARLITO, DIR, MONO

FD = DIR + os.sep                     # the scripts up to 2.6 add a file name to this
for n, f in (("Carlito", "Carlito-Regular"), ("Carlito-Bold", "Carlito-Bold"),
             ("Carlito-Italic", "Carlito-Italic"), ("Carlito-BoldItalic", "Carlito-BoldItalic")):
    pdfmetrics.registerFont(TTFont(n, CARLITO[f]))
pdfmetrics.registerFont(TTFont("Mono", MONO))
registerFontFamily("Carlito", normal="Carlito", bold="Carlito-Bold", italic="Carlito-Italic",
                   boldItalic="Carlito-BoldItalic")

BLUE = colors.HexColor("#1b5e8c")
INK = colors.HexColor("#222830")
GREY = colors.HexColor("#5d6770")
ORANGE = colors.HexColor("#e86a10")
ZEBRA = colors.HexColor("#f7fafc")
RULE = colors.HexColor("#c9d3dc")
BOXBG = colors.HexColor("#eef4f9")
CODEBG = colors.HexColor("#f3f5f7")
WARNBG = colors.HexColor("#fff3e3")     # with bar=ORANGE: the "caution" boxes

X0, X1 = 56.6929, 538.5827
WIDTH = X1 - X0

BODY = ParagraphStyle("body", fontName="Carlito", fontSize=10.5, leading=14.8, textColor=INK, spaceAfter=6)
H1 = ParagraphStyle("h1", fontName="Carlito-Bold", fontSize=20, leading=24, textColor=BLUE, spaceAfter=8)
H2 = ParagraphStyle("h2", fontName="Carlito-Bold", fontSize=13.5, leading=16.5, textColor=BLUE,
                    spaceBefore=15, spaceAfter=6)
H3 = ParagraphStyle("h3", fontName="Carlito-Bold", fontSize=11.5, leading=14.2, textColor=BLUE,
                    spaceBefore=10, spaceAfter=3.6)
CELL = ParagraphStyle("cell", fontName="Carlito", fontSize=10, leading=13.4, textColor=INK)
CELLB = ParagraphStyle("cellb", parent=CELL, fontName="Carlito-Bold")
HEAD = ParagraphStyle("head", parent=CELL, fontName="Carlito-Bold", textColor=colors.white)
BOXT = ParagraphStyle("boxt", fontName="Carlito", fontSize=10, leading=13.8, textColor=INK)
CAP = ParagraphStyle("cap", fontName="Carlito-Italic", fontSize=9, leading=11.5, textColor=GREY,
                     alignment=1, spaceBefore=3, spaceAfter=8)
CODE = ParagraphStyle("code", fontName="Mono", fontSize=8, leading=10.6, textColor=INK)
LEG = ParagraphStyle("leg", fontName="Carlito", fontSize=10, leading=13.4, textColor=INK)
COVER = ParagraphStyle("cover", fontName="Carlito", fontSize=18, leading=23, textColor=INK)


def P(t, st=BODY):
    return Paragraph(t, st)


def table(head, rows, widths, bold_first=True, zebra_start=1, valign="TOP"):
    """head=None draws body rows only (to extend an existing table); zebra_start is the
    row number the first body row would have in the full table. A cell is text or a flowable,
    a picture for instance; the first text of a row is bold."""
    data = [[Paragraph(h, HEAD) for h in head]] if head else []
    for r in rows:
        first = next((i for i, c in enumerate(r) if isinstance(c, str)), 0)
        data.append([Paragraph(c, CELLB if (i == first and bold_first) else CELL) if isinstance(c, str) else c
                     for i, c in enumerate(r)])
    t = Table(data, colWidths=widths)
    st = [("VALIGN", (0, 0), (-1, -1), valign),
          ("LEFTPADDING", (0, 0), (-1, -1), 6), ("RIGHTPADDING", (0, 0), (-1, -1), 6),
          ("TOPPADDING", (0, 0), (-1, -1), 4.5), ("BOTTOMPADDING", (0, 0), (-1, -1), 5.5),
          ]
    off = 1 if head else 0
    if head:
        st += [("BACKGROUND", (0, 0), (-1, 0), BLUE), ("BOTTOMPADDING", (0, 0), (-1, 0), 5.1)]
    for i in range(off, len(data)):
        n = i - off + zebra_start
        st.append(("BACKGROUND", (0, i), (-1, i), colors.white if n % 2 else ZEBRA))
        st.append(("LINEBELOW", (0, i), (-1, i), 0.5, RULE))
    if off and len(data) > 3:
        st.append(("NOSPLIT", (0, 0), (0, 2)))                 # no heading with one row alone at the bottom of a page
    t.setStyle(TableStyle(st))
    t.spaceBefore = 0
    t.spaceAfter = 10
    return t


def box(title, text, bg=BOXBG, bar=BLUE):
    t = Table([[Paragraph("<b>%s</b><br/>%s" % (title, text), BOXT)]], colWidths=[WIDTH])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), bg),
                           ("LINEBEFORE", (0, 0), (0, -1), 3, bar),
                           ("LEFTPADDING", (0, 0), (-1, -1), 10), ("RIGHTPADDING", (0, 0), (-1, -1), 10),
                           ("TOPPADDING", (0, 0), (-1, -1), 7), ("BOTTOMPADDING", (0, 0), (-1, -1), 8)]))
    t.spaceBefore = 8
    t.spaceAfter = 8
    return t


def code(text):
    """Lines of a file as they are, with their indents; may go on on the next page."""
    rows = [[Paragraph(re.sub(r"^ +", lambda m: "&nbsp;" * len(m.group()), escape(l)) or "&nbsp;", CODE)] for l in text.strip("\n").split("\n")]
    t = Table(rows, colWidths=[WIDTH])
    n = len(rows) - 1
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), CODEBG), ("LINEBEFORE", (0, 0), (0, -1), 3, RULE),
                           ("LEFTPADDING", (0, 0), (-1, -1), 10), ("RIGHTPADDING", (0, 0), (-1, -1), 4),
                           ("TOPPADDING", (0, 0), (-1, -1), 0), ("BOTTOMPADDING", (0, 0), (-1, -1), 0),
                           ("TOPPADDING", (0, 0), (0, 0), 6), ("BOTTOMPADDING", (0, n), (0, n), 7),
                           # no line of it alone at the top or the bottom of a page
                           ("NOSPLIT", (0, 0), (0, min(2, n))), ("NOSPLIT", (0, max(n - 2, 0)), (0, n))]))
    t.spaceBefore, t.spaceAfter = 4, 10
    return t


class Num(Flowable):
    """The numbered circle: orange in the legends of figures, blue in lists of steps."""
    def __init__(self, n, col=ORANGE):
        super().__init__(); self.n = n; self.col = col; self.width = 15.3; self.height = 15.3

    def draw(self):
        c = self.canv
        c.setFillColor(self.col); c.circle(7.65, 7.65, 7.65, stroke=0, fill=1)
        c.setFillColor(colors.white)
        s = 9.5 if self.n < 10 else 8.5
        c.setFont("Carlito-Bold", s); c.drawCentredString(7.65, 4.6, str(self.n))


def legend(items, width=WIDTH, start=1, col=ORANGE, gap=7.3):
    rows = [[Num(k, col), Paragraph(t, LEG)] for k, t in enumerate(items, start)]
    t = Table(rows, colWidths=[24.1, width - 24.1])
    t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"),
                           ("LEFTPADDING", (0, 0), (-1, -1), 0), ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                           ("TOPPADDING", (0, 0), (0, -1), 2.5), ("TOPPADDING", (1, 0), (1, -1), 0),
                           ("BOTTOMPADDING", (0, 0), (-1, -1), gap)]))
    t.spaceAfter = 4
    return t


def steps(items, width=WIDTH):
    return legend(items, width, col=BLUE, gap=5.4)


def image(path, width_pt, px_w, px_h):
    im = Image(path, width=width_pt, height=width_pt * px_h / px_w)
    im.hAlign = "CENTER"
    return im


def render(flowables, width=WIDTH):
    """Lay the flowables out in a column `width` wide; return (pdf bytes, used height)."""
    H = 2000
    buf = io.BytesIO()
    c = canvas.Canvas(buf, pagesize=(width, H))
    f = Frame(0, 0, width, H, leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0,
              showBoundary=0)
    fl = list(flowables)
    last = fl[-1] if fl else None
    f.addFromList(fl, c)
    if fl:
        raise RuntimeError("block does not fit")
    used = H - f._y
    c.showPage(); c.save()
    render.trailing = last.getSpaceAfter() if last is not None else 0
    return buf.getvalue(), used


def lines_of(text, style, width):
    p = Paragraph(text, style)
    p.wrap(width, 5000)
    return len(p.blFrag.lines) if hasattr(p, "blFrag") else len(p.getActualLineWidths0())


# ----------------------------------------------------------------- PyMuPDF helpers
def wipe(page, rect, images=False):
    r = fitz.Rect(rect)
    # the left bar of the info boxes is a 3 pt stroke centred on the margin: reach past it
    if r.x0 <= 57: r.x0 = 50
    if r.x1 >= 538: r.x1 = 546
    page.add_redact_annot(r, fill=(1, 1, 1))
    page.apply_redactions(images=fitz.PDF_REDACT_IMAGE_REMOVE if images else fitz.PDF_REDACT_IMAGE_NONE,
                          graphics=fitz.PDF_REDACT_LINE_ART_REMOVE_IF_COVERED,
                          text=fitz.PDF_REDACT_TEXT_REMOVE)


def place(page, x, y, flowables, width=WIDTH, max_y=790):
    pdf, h = render(flowables, width)
    if y + h - render.trailing > max_y + 0.5:
        raise RuntimeError("block overruns the page: %.1f > %.1f" % (y + h, max_y))
    src = fitz.open("pdf", pdf)
    clip = fitz.Rect(0, 0, width, h)
    page.show_pdf_page(fitz.Rect(x, y, x + width, y + h), src, 0, clip=clip)
    return y + h


def move(page, orig_doc, orig_pno, clip, dy, dst_y=None):
    """Draw `clip` of the untouched original page at its place shifted by dy (or at dst_y).
    The caller wipes the old place first."""
    r = fitz.Rect(clip)
    y = (r.y0 + dy) if dst_y is None else dst_y
    # A clipped page is still the whole page underneath - its text would come along, invisibly,
    # into copy and search. Hand over a copy with everything outside the clip removed.
    tmp = fitz.open()
    tmp.insert_pdf(orig_doc, from_page=orig_pno, to_page=orig_pno)
    pg = tmp[0]
    W, H = pg.rect.width, pg.rect.height
    for cut in ((0, 0, W, r.y0), (0, r.y1, W, H), (0, r.y0, r.x0, r.y1), (r.x1, r.y0, W, r.y1)):
        if fitz.Rect(cut).is_empty:
            continue
        pg.add_redact_annot(fitz.Rect(cut))
    pg.apply_redactions(images=fitz.PDF_REDACT_IMAGE_REMOVE,
                        graphics=fitz.PDF_REDACT_LINE_ART_REMOVE_IF_COVERED,
                        text=fitz.PDF_REDACT_TEXT_REMOVE)
    page.show_pdf_page(fitz.Rect(r.x0, y, r.x1, y + r.height), tmp, 0, clip=r)
    return y + r.height


def find(page, text):
    hits = page.search_for(text)
    if not hits:
        raise KeyError("not found on page %d: %r" % (page.number + 1, text))
    return hits[0]


def find_page(doc, text, start=0):
    for i in range(start, len(doc)):
        if doc[i].search_for(text):
            return i
    raise KeyError(text)

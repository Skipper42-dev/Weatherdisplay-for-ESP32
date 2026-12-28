"""The user manual, set from its texts. texts_de.py and texts_en.py describe it with the blocks
below; make_manual.py turns one of them into the PDF. The look comes from kit.py.

Blocks (in the order they appear in DOC):
  H1(key, text, appendix=False) chapter, numbered 1, 2, ..., on a new page; the appendices, after the
                                chapters, are A, B, ...
  H2(key, text, page=False)     section, numbered 4.2; page=True starts it on a new page
  H3(text)                      heading inside a section, not numbered
  P(text)                       paragraph; ReportLab markup (<b>, <i>, &amp;)
  LINES(text)                   indented lines, as the display shows them; <br/> between them
  LEG(items, split=None)        legend of a figure, orange numbers; split=n: two columns, n left
  STEPS(items, start=1)         numbered steps, blue numbers
  TAB(head, rows, widths=None, valign="TOP")   table; a cell is text or IMG(...)
  IMG(name, w, h)               a picture in a table cell, w x h points
  FIG(name, width=None, cap=None, side=False)  a figure; side=True: caption to its right
  FIGS((name, width, cap), ...) figures side by side, each with its caption
  BOX(title, text)              blue info box;  WARN(title, text): orange caution box
  CODE(text)                    lines of a file, in letters of the same width
  BREAK()                       new page
What stands between backquotes in a text is set like that too: `"fill": [0, 0, 9, 0, 9, 9]`. It is taken
as it is, so <, > and & need nothing. Text may refer to a heading by its key in braces, "(Kapitel {radar})", which becomes its number.
A figure name is a file in figs/<lang>/: name.pdf (a page cut from an earlier manual, with its
numbers) or name.png."""
import datetime
import os
import re
from xml.sax.saxutils import escape

import pymupdf as fitz
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, PageBreak,
                                Table, TableStyle, KeepTogether, Flowable, Image, NextPageTemplate)
from reportlab.platypus.flowables import PageBreakIfNotEmpty
from reportlab.platypus.tableofcontents import TableOfContents

import kit
from kit import BLUE, INK, GREY, RULE, ORANGE, WARNBG, X0, X1, WIDTH

HERE = os.path.dirname(os.path.abspath(__file__))
PAGE_W, PAGE_H = A4
TOP, BOTTOM = 45.0, 790.0             # text area, from the top of the page
RULE_Y, FOOT_BASE = 802.2, 814.6
MONO_SIZE = 9                         # code in a text, next to Carlito of 10 or 10.5


# ------------------------------------------------------------------ the blocks
def H1(key, text, appendix=False):
    return ("h1", key, text, appendix)


def H2(key, text, page=False):
    return ("h2", key, text, page)


def H3(text):
    return ("h3", text)


def P(text):
    return ("p", text)


def LINES(text):
    return ("lines", text)


def LEG(items, split=None, start=1):
    return ("legend", list(items), split, start)


def STEPS(items, start=1):
    return ("steps", list(items), start)


def TAB(head, rows, widths=None, valign="TOP"):
    return ("table", head, [list(r) for r in rows], widths, valign)


def IMG(name, w, h):
    return ("img", name, w, h)


def FIG(name, width=None, cap=None, side=False):
    return ("fig", name, width, cap, side)


def FIGS(*items):
    return ("figs", [tuple(i) for i in items])


def BOX(title, text):
    return ("box", "info", title, text)


def WARN(title, text):
    return ("box", "warn", title, text)


def CODE(text):
    return ("code", text)


def example(name):
    """The text of a guest file, for CODE()."""
    root = os.path.dirname(os.path.dirname(HERE))
    path = os.path.join(root, "guests", name + ".json")
    if not os.path.exists(path):                                # an example that comes with the display
        path = os.path.join(root, "data", "guests", name + ".json")
    with open(path, encoding="utf-8") as f:
        return f.read()


def BREAK():
    return ("break",)


# ------------------------------------------------------------------ figures
FIGLOG = []                           # (page, rect from the top, path) of the last pass


class FigPH(Flowable):
    """Room for a figure cut from an earlier manual; the cut is drawn in after the build, so its
    vector numbers and pictures come over unchanged."""

    def __init__(self, path, width, height):
        super().__init__()
        self.path, self.width, self.height = path, width, height
        self.hAlign = "CENTER"

    def wrap(self, aw, ah):
        return self.width, self.height

    def draw(self):
        x, y = self.canv.absolutePosition(0, 0)
        FIGLOG.append((self.canv.getPageNumber(),
                       fitz.Rect(x, PAGE_H - y - self.height, x + self.width, PAGE_H - y), self.path))


class Book:
    def __init__(self, lang, meta, doc):
        self.lang, self.meta, self.doc = lang, meta, doc
        self.figdir = os.path.join(HERE, "figs", lang)
        self.numbers = {}
        self._number()

    # -------------------------------------------------------------- numbers and references
    def _number(self):
        ch = app = sec = 0
        for b in self.doc:
            if b[0] == "h1":
                app, ch, sec = app + b[3], ch + (not b[3]), 0
                self._key(b[1], chr(64 + app) if app else str(ch))
            elif b[0] == "h2":
                sec += 1
                self._key(b[1], "%s.%d" % (chr(64 + app) if app else ch, sec))

    def _key(self, key, num):
        if key in self.numbers:
            raise SystemExit("heading key used twice: " + key)
        self.numbers[key] = num

    def ref(self, text):
        def sub(m):
            k = m.group(1)
            if k not in self.numbers:
                raise SystemExit("unknown reference {%s} in: %s" % (k, text[:80]))
            return self.numbers[k]
        part = text.split("`")                                 # code and text take turns
        if len(part) % 2 == 0:
            raise SystemExit("a backquote without another: " + text[:80])
        return "".join('<font name="Mono" size="%s">%s</font>' % (MONO_SIZE, escape(p).replace("  ", "&nbsp; ")) if i % 2
                       else re.sub(r"\{([a-z][a-z0-9_]*)\}", sub, p) for i, p in enumerate(part))

    # -------------------------------------------------------------- pieces
    def figure(self, name, width=None, height=None):
        pdf = os.path.join(self.figdir, name + ".pdf")
        png = os.path.join(self.figdir, name + ".png")
        if os.path.exists(pdf):
            r = fitz.open(pdf)[0].rect
            w = width or r.width
            return FigPH(pdf, w, height or w * r.height / r.width)
        if os.path.exists(png):
            pm = fitz.Pixmap(png)
            w = width or pm.width * 72 / 300
            im = Image(png, width=w, height=height or w * pm.height / pm.width)
            im.hAlign = "CENTER"
            return im
        raise SystemExit("no figure %s in %s" % (name, self.figdir))

    def cell(self, c):
        if isinstance(c, tuple) and c[0] == "img":
            return self.figure(c[1], c[2], c[3])
        return self.ref(c)

    def flowables(self):
        out = []
        prev = None
        h1 = ParagraphStyle("h1k", parent=kit.H1, keepWithNext=1)
        h2 = ParagraphStyle("h2k", parent=kit.H2, keepWithNext=1)
        h3 = ParagraphStyle("h3k", parent=kit.H3, keepWithNext=1)
        capl = ParagraphStyle("capl", parent=kit.CAP, alignment=0)
        keep = ParagraphStyle("bodyk", parent=kit.BODY, keepWithNext=1)
        for b in self.doc:
            kind = b[0]
            if kind == "h1":
                out.append(PageBreakIfNotEmpty())
                title = (self.meta["appendix"] + " " if b[3] else "") + "%s %s" % (self.numbers[b[1]], self.ref(b[2]))
                p = Paragraph(title, h1)
                p._toc = (0, title, b[1])
                out.append(p)
            elif kind == "h2":
                if b[3] and prev not in ("h1", "h2"):
                    out.append(PageBreakIfNotEmpty())
                p = Paragraph("%s %s" % (self.numbers[b[1]], self.ref(b[2])), h2)
                p._toc = (1, "%s %s" % (self.numbers[b[1]], self.ref(b[2])), b[1])
                out.append(p)
            elif kind == "h3":
                out.append(Paragraph(self.ref(b[1]), h3))
            elif kind == "p":
                # a paragraph that leads into a table or a list stays with it
                st = keep if b[1].rstrip().endswith(":") else kit.BODY
                out.append(Paragraph(self.ref(b[1]), st))
            elif kind == "lines":
                out.append(Paragraph(self.ref(b[1]), ParagraphStyle("lines", parent=kit.BODY, leftIndent=14,
                                                                     leading=15.8)))
            elif kind == "legend":
                items = [self.ref(t) for t in b[1]]
                if b[2]:
                    lw, rw = 250.9, WIDTH - 250.9
                    t = Table([[kit.legend(items[:b[2]], lw - 10, start=b[3]),
                                kit.legend(items[b[2]:], rw, start=b[3] + b[2])]], colWidths=[lw, rw])
                    t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"),
                                           ("LEFTPADDING", (0, 0), (-1, -1), 0),
                                           ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                                           ("TOPPADDING", (0, 0), (-1, -1), 0),
                                           ("BOTTOMPADDING", (0, 0), (-1, -1), 0)]))
                    t.spaceAfter = 6
                    out.append(t)
                else:
                    out.append(kit.legend(items, start=b[3]))
            elif kind == "steps":
                out.append(kit.legend([self.ref(t) for t in b[1]], start=b[2], col=BLUE, gap=5.4))
            elif kind == "table":
                head = [self.ref(h) for h in b[1]] if b[1] else None
                rows = [[self.cell(c) for c in r] for r in b[2]]
                widths = b[3] or [WIDTH / len(rows[0])] * len(rows[0])
                t = kit.table(head, rows, widths, valign=b[4])
                if head:
                    t.repeatRows = 1
                out.append(t)
            elif kind == "fig":
                f = self.figure(b[1], b[2])
                cap = self.ref(b[3]) if b[3] else None
                if cap and b[4]:
                    w = getattr(f, "drawWidth", None) or f.width        # a picture, or a page of a PDF
                    t = Table([[f, Paragraph(cap, capl)]], colWidths=[w + 14, WIDTH - w - 14])
                    t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
                                           ("LEFTPADDING", (0, 0), (-1, -1), 0),
                                           ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                                           ("ALIGN", (0, 0), (0, 0), "LEFT")]))
                    t.spaceBefore, t.spaceAfter = 4, 8
                    out.append(t)
                elif cap:
                    # one cell, not KeepTogether: a heading before it can only keep with a plain flowable
                    t = Table([[[f, Paragraph(cap, kit.CAP)]]], colWidths=[WIDTH])
                    t.setStyle(TableStyle([("ALIGN", (0, 0), (-1, -1), "CENTER"),
                                           ("LEFTPADDING", (0, 0), (-1, -1), 0),
                                           ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                                           ("TOPPADDING", (0, 0), (-1, -1), 0),
                                           ("BOTTOMPADDING", (0, 0), (-1, -1), 0)]))
                    t.spaceBefore = 4
                    out.append(t)
                else:
                    f.spaceBefore, f.spaceAfter = 4, 10
                    out.append(f)
            elif kind == "figs":
                n = len(b[1])
                cw = WIDTH / n
                cells = []
                for name, width, cap in b[1]:
                    f = self.figure(name, width)
                    cells.append([f, Paragraph(self.ref(cap), kit.CAP)] if cap else [f])
                t = Table([cells], colWidths=[cw] * n)
                t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"),
                                       ("ALIGN", (0, 0), (-1, -1), "CENTER"),
                                       ("LEFTPADDING", (0, 0), (-1, -1), 3),
                                       ("RIGHTPADDING", (0, 0), (-1, -1), 3),
                                       ("TOPPADDING", (0, 0), (-1, -1), 0),
                                       ("BOTTOMPADDING", (0, 0), (-1, -1), 0)]))
                t.spaceBefore, t.spaceAfter = 4, 6
                out.append(t)
            elif kind == "box":
                if b[1] == "warn":
                    out.append(kit.box(self.ref(b[2]), self.ref(b[3]), bg=WARNBG, bar=ORANGE))
                else:
                    out.append(kit.box(self.ref(b[2]), self.ref(b[3])))
            elif kind == "code":
                out.append(kit.code(b[1]))
            elif kind == "break":
                out.append(PageBreak())
            else:
                raise SystemExit("unknown block " + kind)
            prev = kind
        return out

    # -------------------------------------------------------------- pages
    def cover(self):
        m = self.meta
        title = ParagraphStyle("ct", fontName="Carlito-Bold", fontSize=40, leading=44, textColor=BLUE)
        sub = ParagraphStyle("cs", fontName="Carlito", fontSize=18, leading=22, textColor=INK, spaceBefore=6)
        ver = ParagraphStyle("cv", fontName="Carlito", fontSize=12.5, leading=16, textColor=GREY, spaceBefore=6)
        f = self.figure(m["cover_fig"])
        return [Spacer(1, 104), Paragraph(m["title"], title), Paragraph(m["subtitle"], sub),
                Paragraph("Version %s &nbsp;·&nbsp; %s" % (m["version"], m["issued"]), ver), Spacer(1, 30), f,
                Spacer(1, 30), Paragraph(self.ref(m["cover_text"]), kit.COVER)]

    def toc(self):
        t = TableOfContents(dotsMinLevel=0)
        t.tableStyle = TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"),
                                   ("LEFTPADDING", (0, 0), (-1, -1), 0), ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                                   ("TOPPADDING", (0, 0), (-1, -1), 0), ("BOTTOMPADDING", (0, 0), (-1, -1), 1)])
        t.levelStyles = [
            ParagraphStyle("toc0", fontName="Carlito-Bold", fontSize=10.5, leading=14, textColor=INK,
                           spaceBefore=6, leftIndent=0, firstLineIndent=0),
            ParagraphStyle("toc1", fontName="Carlito", fontSize=10.5, leading=13.2, textColor=INK,
                           leftIndent=20, firstLineIndent=0),
        ]
        return [Paragraph(self.meta["toc"], kit.H2), t]

    def build(self, out):
        meta = self.meta
        book = self

        def footer(c, doc):
            c.saveState()
            c.setStrokeColor(RULE); c.setLineWidth(0.5)
            c.line(X0, PAGE_H - RULE_Y, X1, PAGE_H - RULE_Y)
            c.setFont("Carlito", 9); c.setFillColor(GREY)
            c.drawString(X0, PAGE_H - FOOT_BASE, meta["footer"] % meta["version"])
            c.drawRightString(X1, PAGE_H - FOOT_BASE, meta["page"] % doc.page)
            c.restoreState()

        def band(c, doc):
            c.saveState()
            c.setFillColor(BLUE); c.rect(0, PAGE_H - 39.7, PAGE_W, 39.7, stroke=0, fill=1)
            c.setFillColor(ORANGE); c.rect(0, PAGE_H - 43.1, PAGE_W, 3.4, stroke=0, fill=1)
            c.restoreState()

        class Doc(BaseDocTemplate):
            def beforeDocument(self):
                FIGLOG.clear()

            def afterFlowable(self, fl):
                if hasattr(fl, "_toc"):
                    level, text, key = fl._toc
                    self.canv.bookmarkPage(key)
                    self.canv.addOutlineEntry(re.sub("<[^>]+>", "", text).replace("&amp;", "&"), key, level)
                    self.notify("TOCEntry", (level, text, self.page, key))

        frame = Frame(X0, PAGE_H - BOTTOM, WIDTH, BOTTOM - TOP, leftPadding=0, rightPadding=0,
                      topPadding=0, bottomPadding=0, id="body")
        d = Doc(out, pagesize=A4, title=meta["pdf_title"], author=meta["author"], subject=meta["subject"] % meta["version"],
                creator="make_manual.py")
        d.addPageTemplates([PageTemplate("cover", [frame], onPage=band),
                            PageTemplate("body", [frame], onPage=footer)])
        story = self.cover() + [NextPageTemplate("body"), PageBreak()] + self.toc() + self.flowables()
        d.multiBuild(story)
        # draw the figures in
        pdf = fitz.open(out)
        cache = {}
        for pno, rect, path in FIGLOG:
            src = cache.setdefault(path, fitz.open(path))
            pdf[pno - 1].show_pdf_page(rect, src, 0)
        pdf.set_metadata({"title": meta["pdf_title"], "author": meta["author"], "subject": meta["subject"] % meta["version"],
                          "creator": "make_manual.py", "producer": "ReportLab, PyMuPDF",
                          "creationDate": fitz.get_pdf_now(), "modDate": fitz.get_pdf_now()})
        tmp = out + ".tmp"
        pdf.save(tmp, garbage=4, deflate=True)
        pdf.close()
        os.replace(tmp, out)
        return len(fitz.open(out))

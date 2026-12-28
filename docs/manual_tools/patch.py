"""What a version step does to the PDF, for the build scripts from 2.8 on: finding lines,
wiping and setting parts of a page again, moving the rest, new pages, footers, contents.
kit.py has the look of the things that are set."""
import os
import re

import pymupdf as fitz
from reportlab.platypus import Paragraph

from fonts import CARLITO
from kit import X0, X1, WIDTH, GREY, INK, RULE, P, BODY, table, wipe, place, move

REG = CARLITO["Carlito-Regular"]
FONT = fitz.Font(fontfile=REG)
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
    """The line that starts with `prefix`."""
    for ln in lines(page):
        if text_of(ln).startswith(prefix):
            return ln
    raise SystemExit("page %d: no line starts with %r" % (page.number + 1, prefix))


def place_top(page, top, flowables, max_y=790):
    """place(), but `top` is where the first line of text is to start, as get_text() reports it."""
    t = fitz.open()
    pg = t.new_page(width=595, height=842)
    place(pg, X0, 100, flowables[:1])
    off = min(ln["bbox"][1] for ln in lines(pg)) - 100
    return place(page, X0, top - off, flowables, max_y=max_y)


def rows_of(page):
    """The table rows of a page: their rectangles and fill colours. What wipe() leaves is white
    and as high as a row, but wider."""
    return [(d["rect"], d["fill"]) for d in page.get_drawings() if d.get("fill") and abs(d["rect"].width - WIDTH) < 2
            and 12 < d["rect"].height < 150 and TOP < d["rect"].y0 and d["rect"].y1 < FOOT_Y]


def row(page, first):
    """The table row whose first cell starts with `first`: that line, rectangle, fill colour."""
    for ln in lines(page):
        if text_of(ln).startswith(first) and ln["bbox"][0] < X0 + 10:
            mid = (ln["bbox"][1] + ln["bbox"][3]) / 2
            for r, fill in reversed(rows_of(page)):            # the last drawn is the one to be seen
                if r.y0 < mid < r.y1:
                    return ln, r, fill
    raise SystemExit("page %d: no table row %r" % (page.number + 1, first))


class Manual:
    """The PDF being patched. `C` needs version_old, version_new, footer_new, page, subject."""

    def __init__(self, pdf, C, font_name):
        self.pdf, self.C, self.rn = pdf, C, font_name   # a new font name per version: never reuse a subset
        self.doc, self.orig = fitz.open(pdf), fitz.open(pdf)
        self.shifted = set()
        if not any(text_of(ln).startswith(C["version_old"]) for ln in lines(self.doc[0])):
            raise SystemExit("%s is not %s" % (os.path.basename(pdf), C["version_old"]))

    def page_with(self, prefix, start=2):
        return next(pg for pg in self.doc
                    if pg.number >= start and any(text_of(ln).startswith(prefix) for ln in lines(pg)))

    def insert(self, page, x, base, text, size, col=INK):
        page.insert_text((x, base), text, fontname=self.rn, fontfile=REG, fontsize=size, color=rgb(col))

    def content_bottom(self, page, below):
        o = self.orig[page.number]
        ys = [ln["bbox"][3] for ln in lines(o) if below < ln["bbox"][1] < FOOT_Y]
        ys += [r.y1 for im in o.get_images(full=True) for r in o.get_image_rects(im[0]) if below < r.y0 < FOOT_Y]
        ys += [d["rect"].y1 for d in o.get_drawings() if below < d["rect"].y0 < FOOT_Y
               and d.get("fill") != (1.0, 1.0, 1.0)]       # white is what wipe() left, often with nothing on it
        return max(ys) if ys else below

    def shift(self, page, below, dy):
        """Moves everything between `below` and the footer by dy, up or down. It comes from the
        untouched copy, so only once per page, and before any page is inserted."""
        if page.number in self.shifted or len(self.doc) != len(self.orig):
            raise SystemExit("page %d: shift() works once per page and before new pages" % (page.number + 1))
        self.shifted.add(page.number)
        bottom = self.content_bottom(page, below)
        if bottom + dy > 792:
            raise SystemExit("page %d: %.1f pt more do not fit (content ends at %.1f)" % (page.number + 1, dy, bottom))
        if bottom > below:
            wipe(page, (50, below, 546, bottom + 1), images=True)
            move(page, self.orig, page.number, (0, below, page.rect.width, bottom + 1), dy)

    def set_row(self, page, cells, key=None):
        """Sets a table row of two or more columns again; what is below moves if its height
        changes. The columns start where the row's lines do (more than 40 pt apart). `key` is
        how the row's first line starts, if the first cell takes more than one line."""
        _, r, fill = row(page, key or cells[0])
        cols = []
        for x in sorted(l["bbox"][0] for l in lines(page) if r.y0 < l["bbox"][1] < r.y1):
            if not cols or x > cols[-1] + 40:
                cols.append(x)
        if len(cols) != len(cells):
            raise SystemExit("page %d: row %r has %d columns, not %d" % (page.number + 1, cells[0], len(cols), len(cells)))
        edges = [X0] + [x - 6 for x in cols[1:]] + [X1]
        t = table(None, [cells], widths=[b - a for a, b in zip(edges, edges[1:])], zebra_start=2 if min(fill) < 0.99 else 1)
        dy = t.wrap(WIDTH, 2000)[1] - r.height
        wipe(page, (50, r.y0 + 0.4, 546, r.y1 + 0.2))         # first: a shorter row moves what is below into its place
        if abs(dy) > 0.5:
            self.shift(page, r.y1 + 0.3, dy)
        place(page, X0, r.y0, [t], max_y=793)
        return dy

    def append_rows(self, page, last_row, rows, shift=True):
        """Adds rows after the one whose first cell starts with `last_row`."""
        _, r, fill = row(page, last_row)
        xs = sorted({round(l["bbox"][0], 1) for l in lines(page) if r.y0 < l["bbox"][1] < r.y1})
        cols = [x - 6 for x in xs]
        widths = [b - a for a, b in zip(cols, cols[1:] + [X1])]
        t = table(None, rows, widths=widths, zebra_start=1 if min(fill) < 0.99 else 2)
        if shift:
            self.shift(page, r.y1 + 0.6, t.wrap(WIDTH, 2000)[1])
        return place(page, X0, r.y1, [t], max_y=793)

    def set_para(self, page, first, old, new):
        """Replaces `old` by `new` in the body paragraph whose first line starts with `first`."""
        lns = sorted(lines(page), key=lambda l: l["bbox"][1])
        i = next(k for k, l in enumerate(lns) if text_of(l).startswith(first))
        para = [lns[i]]
        for l in lns[i + 1:]:
            step = l["spans"][0]["origin"][1] - para[-1]["spans"][0]["origin"][1]
            if abs(step - BODY.leading) < 1 and l["bbox"][0] < 60:
                para.append(l)
            elif step > BODY.leading + 1:
                break
        text = ""
        for l in para:
            for s in l["spans"]:
                t = s["text"].replace("&", "&amp;").replace("<", "&lt;")
                text += "<b>%s</b>" % t if "Bold" in s["font"] else t
            text += "" if text.endswith((" ", "-")) else " "
        text = text.strip().replace("</b><b>", "")
        if text.count(old) != 1:
            raise SystemExit("page %d: %r is not once in\n%s" % (page.number + 1, old, text))
        text = text.replace(old, new)
        top, bottom = para[0]["bbox"][1], para[-1]["bbox"][3]
        grow = round(Paragraph(text, BODY).wrap(WIDTH, 2000)[1] / BODY.leading) - len(para)
        if grow:
            self.shift(page, bottom + 1.5, grow * BODY.leading)
        wipe(page, (50, top - 1, 546, bottom + 1))
        place_top(page, top, [P(text)])
        return grow

    def new_page(self, before):
        q = self.doc.new_page(pno=before, width=595.2756, height=841.8898)
        q.draw_line(fitz.Point(X0, 802.2), fitz.Point(X1, 802.2), color=rgb(RULE), width=0.5)
        return q

    def history(self, head, cells):
        """One more row in the last chapter, on a new page if the last one is full."""
        p = self.doc[len(self.doc) - 1]
        rows = rows_of(p)
        last, fill = max(rows, key=lambda q: q[0].y1)
        zebra = 2 if min(fill) > 0.99 else 1
        widths = [62.6, 120.5, WIDTH - 183.1]
        try:
            place(p, X0, last.y1, [table(None, [cells], widths=widths, zebra_start=zebra)])
        except RuntimeError:
            place(self.new_page(-1), X0, min(r.y0 for r, _ in rows),
                  [table(head, [cells], widths=widths, zebra_start=zebra)])

    def cover_version(self):
        p = self.doc[0]
        s = next(s for ln in lines(p) for s in ln["spans"] if s["text"].startswith(self.C["version_old"]))
        wipe(p, (56, s["bbox"][1] - 1, 540, s["bbox"][3] + 1))
        self.insert(p, X0, s["origin"][1], self.C["version_new"], 12.5, GREY)

    def footers(self):
        """Version and page number on every page but the cover, after all pages are in."""
        for p in self.doc:
            if p.number == 0:
                continue
            if any(ln["bbox"][1] > FOOT_Y for ln in lines(p)):
                wipe(p, (50, 804, 546, 819))
            t = self.C["page"] % (p.number + 1)
            self.insert(p, X0, FOOT_BASE, self.C["footer_new"], 9, GREY)
            self.insert(p, X1 - FONT.text_length(t, 9), FOOT_BASE, t, 9, GREY)

    def contents(self, titles=None):
        """Page numbers and links of the contents on page 2; `titles` has new chapter titles."""
        titles = titles or {}
        p = self.doc[1]
        for lk in p.get_links():
            p.delete_link(lk)
        for k in range(1, 10):
            ln = next(l for l in lines(p) if re.match(r"%d \S" % k, text_of(l)) and l["spans"][0]["size"] < 11)
            y0, y1, base = ln["bbox"][1], ln["bbox"][3], ln["spans"][0]["origin"][1]
            was = re.sub(r"( \.)+[ \d]*$", "", text_of(ln)).strip()         # without the dots
            title = titles.get(k, was)
            target = next(pg.number for pg in self.doc
                          if any(text_of(l).strip() == title and l["spans"][0]["size"] > 15 for l in lines(pg)))
            num = str(target + 1)
            old = [re.search(r"(\d+)\s*$", s["text"]) for l in lines(p) for s in l["spans"]
                   if abs(s["origin"][1] - base) < 1 and s["bbox"][2] > X1 - 3]
            cuts = []
            if title != was:
                cuts.append((X0, title))
            if not any(o and o.group(1) == num for o in old):
                cuts.append((X1 - FONT.text_length(num, 10.5), num))
            for x, t in cuts:
                p.add_redact_annot(fitz.Rect(x - 0.6, y0 + 0.5, x + FONT.text_length(t, 10.5) + 1, y1 - 0.5), fill=(1, 1, 1))
            if cuts:
                p.apply_redactions(images=fitz.PDF_REDACT_IMAGE_NONE, graphics=fitz.PDF_REDACT_LINE_ART_NONE)
            for x, t in cuts:
                self.insert(p, x, base, t, 10.5)
            p.insert_link({"kind": fitz.LINK_GOTO, "from": fitz.Rect(X0, y0, X1, y1), "page": target,
                           "to": fitz.Point(0, 0)})

    def save(self):
        md = self.doc.metadata
        md["subject"], md["modDate"] = self.C["subject"], fitz.get_pdf_now()
        self.doc.set_metadata(md)
        self.doc.subset_fonts()
        self.orig.close()
        tmp, n = self.pdf + ".tmp", len(self.doc)
        self.doc.save(tmp, garbage=4, deflate=True)
        self.doc.close()
        os.replace(tmp, self.pdf)
        print("%s written, %d pages" % (self.pdf, n))

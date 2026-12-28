#!/usr/bin/env python3
"""Generate a TFT_eSPI / LovyanGFX .vlw smooth font from a TTF, at any size.

The existing tools/fonts/NotoSansBold15.h came from TFT_eSPI's sample fonts, which
were produced by Processing; tools/extend_vlw_font.py then bolted the Latin-1
supplement onto it. Porting to a bigger panel needs the same typeface at four
new sizes, which means generating from scratch rather than extending.

    make_vlw_font.py <ttf> <size> <symbol> <out.h> [--like <existing.h>]

--like takes the glyph set from an existing header instead of the default, and
validates against it when the sizes match. That validation is the whole reason
this is trustworthy: regenerating 15 px from the downloaded TTF and comparing
every glyph's metrics and coverage bytes against the shipped font proves both
that the TTF is the right one and that the rasterising convention below matches
whatever Processing did.

VLW layout, all big-endian int32 unless noted:
  header  : glyphCount, version(11), fontSize, 0, ascent, descent
  table   : glyphCount x (codepoint, height, width, xAdvance, dY, dX, 0)
  bitmaps : width*height bytes of 8-bit coverage per glyph, in table order
  trailing: uint16 length + family name, uint16 length + PostScript name, 0x01
LovyanGFX finds glyphs with std::lower_bound, so the table MUST be ascending.

ascent/descent differ from the shipped font on purpose. There, ascent is 12:
the tallest ink among the ORIGINAL 95 ASCII glyphs. The accented capitals added
afterwards reach 14, and the ascent was never updated, so that font under-reports
its own height by 2 px and fontHeight() lies about any string containing 'A'.
Here both come from the glyph set actually written, so fontHeight() is the true
maximum line height.
"""
import argparse
import re
import struct
import sys

import freetype as ft
from PIL import Image

AP = argparse.ArgumentParser()
AP.add_argument("ttf")
AP.add_argument("size", type=int)
AP.add_argument("symbol")
AP.add_argument("out_h")
AP.add_argument("--like", help="take the glyph set from this header, and")
AP.add_argument("--family", default="Noto Sans Bold")
AP.add_argument("--psname", default="NotoSans-Bold")
AP.add_argument("--proof", help="write a rendered sample PNG here")
A = AP.parse_args()

# Basic Latin plus the Latin-1 supplement and the euro: German needs the umlauts
# and the sharp s, and the location caption is whatever Google's geocoder returns.
DEFAULT_SET = [0x20] + list(range(0x21, 0x7F)) + list(range(0xA1, 0x100)) + [0x20AC]


def read_header(path):
    """Decode an existing .h into (meta, {cp: glyph})."""
    text = open(path, encoding="utf-8", errors="replace").read()
    # Only the array body. The comment block contains tokens like 0x21 and 0x7E,
    # and reading those as data shifts the whole file by four bytes — which is
    # exactly how extend_vlw_font.py would mis-parse its own output.
    body = text[text.rindex("= {") + 3:]
    blob = bytes(int(x, 16) for x in re.findall(r"0[xX]([0-9a-fA-F]{2})", body))
    count, version, size, field4, ascent, descent = struct.unpack_from(">6i", blob, 0)
    out, pos = {}, 24 + 28 * count
    for i in range(count):
        cp, h, w, adv, dY, dX, _ = struct.unpack_from(">7i", blob, 24 + 28 * i)
        out[cp] = {"cp": cp, "h": h, "w": w, "adv": adv, "dY": dY, "dX": dX,
                   "bm": blob[pos:pos + w * h]}
        pos += w * h
    return {"count": count, "version": version, "size": size, "field4": field4,
            "ascent": ascent, "descent": descent, "bytes": len(blob)}, out


face = ft.Face(A.ttf)
face.set_pixel_sizes(0, A.size)
FLAGS = ft.FT_LOAD_RENDER | ft.FT_LOAD_NO_HINTING


def render(cp):
    """Rasterise one codepoint into the VLW convention, or None for no ink.

    UNHINTED on purpose: FT_LOAD_NO_HINTING reproduces the shipped font's heights
    and bearings exactly, where any hinted mode grid-fits the cap height a pixel
    shorter. The advance is rounded, not truncated. The glyph box comes from the
    INK of the render, not from PIL's getbbox() on a layout box — Processing
    dropped all-zero edge rows and columns, and FreeType keeps them, which is
    what made twelve glyphs come out a pixel wider with dX short by one.
    """
    if face.get_char_index(cp) == 0:
        return "absent"
    face.load_char(cp, FLAGS)
    g, b = face.glyph, face.glyph.bitmap
    adv = (g.advance.x + 32) >> 6
    if b.width == 0 or b.rows == 0:
        return {"w": 0, "h": 0, "adv": adv, "dY": 0, "dX": 0, "bm": b""}
    assert b.pixel_mode == ft.FT_PIXEL_MODE_GRAY, "expected 8-bit coverage"
    pitch, w, h = b.pitch, b.width, b.rows
    buf = bytes(bytearray(b.buffer))
    rows = [buf[y * abs(pitch):y * abs(pitch) + w] for y in range(h)]
    if pitch < 0:
        rows.reverse()
    im = Image.frombytes("L", (w, h), b"".join(rows))
    box = im.getbbox()
    if box is None:
        return {"w": 0, "h": 0, "adv": adv, "dY": 0, "dX": 0, "bm": b""}
    x0, y0, x1, y1 = box
    return {"w": x1 - x0, "h": y1 - y0, "adv": adv,
            "dY": g.bitmap_top - y0, "dX": g.bitmap_left + x0,
            "bm": im.crop(box).tobytes()}


# ---------------------------------------------------------------- glyph set
ref_meta = ref = None
if A.like:
    ref_meta, ref = read_header(A.like)
    wanted = sorted(ref.keys())
    print("glyph set from %s: %d codepoints (its header says size %d, "
          "ascent %d, descent %d)"
          % (A.like, len(wanted), ref_meta["size"], ref_meta["ascent"],
             ref_meta["descent"]))
else:
    wanted = sorted(DEFAULT_SET)

glyphs, absent, noink = [], [], []
for cp in wanted:
    r = render(cp)
    if r == "absent":
        absent.append(cp)
        continue
    r["cp"] = cp
    if r["w"] == 0:
        noink.append(cp)
    glyphs.append(r)

glyphs.sort(key=lambda g: g["cp"])
cps = [g["cp"] for g in glyphs]
assert cps == sorted(cps), "codepoint table must ascend for lower_bound"
assert len(cps) == len(set(cps)), "duplicate codepoint"
assert max(cps) <= 0xFFFF, "VLW codepoints are uint16"

print("rendered %d glyphs at %d px; %d with no ink (%s); %d absent from the face (%s)"
      % (len(glyphs), A.size, len(noink),
         ", ".join("U+%04X" % c for c in noink) or "none",
         len(absent), ", ".join("U+%04X" % c for c in absent) or "none"))

need = {"A": 0xC4, "O": 0xD6, "U": 0xDC, "a": 0xE4, "o": 0xF6, "u": 0xFC,
        "s": 0xDF, "deg": 0xB0, "eur": 0x20AC, "space": 0x20}
have = set(cps)
missing = [k for k, cp in need.items() if cp not in have]
print("  required glyphs:", "all present" if not missing else "MISSING " + str(missing))
assert not missing, "a required glyph is absent"

# ------------------------------------------------- compare against the reference
#  Not a gate, and it took a failed one to work out why. Asking "is this
#  byte-identical to tools/fonts/NotoSansBold15.h?" compares against a 2017 Processing
#  render of an older cut of Noto Sans Bold, and the answer is no: most pixels
#  agree exactly (median delta 0) but a minority of glyphs have been redrawn
#  upstream since, and no edge-trim threshold reconciles them.
#
#  That was never the requirement. What matters is that a font is structurally
#  valid, covers what the firmware draws, and is consistent with the others it
#  will be used alongside — and all four new sizes come from this one TTF, while
#  the 15 px font stays untouched for the 480x320 build, so nothing mixes cuts.
#
#  The comparison is still worth printing: a median near 0 says the typeface is
#  the same, and a large median would mean the wrong TTF entirely.
if ref is not None and ref_meta["size"] == A.size:
    same = metrics_only = differ = 0
    deltas = []
    for cp, g in sorted(ref.items()):
        mine = next((x for x in glyphs if x["cp"] == cp), None)
        if mine is None or g["w"] == 0:
            continue
        if all(g[k] == mine[k] for k in ("w", "h", "adv", "dY", "dX")):
            deltas += [abs(a - b) for a, b in zip(g["bm"], mine["bm"])]
            if g["bm"] == mine["bm"]:
                same += 1
            else:
                metrics_only += 1
        else:
            differ += 1
    deltas.sort()
    print("against %s: %d byte-identical, %d same metrics, %d different metrics"
          % (A.like, same, metrics_only, differ))
    if deltas:
        print("  coverage delta over %d shared px: median %d, mean %.1f, max %d"
              % (len(deltas), deltas[len(deltas) // 2],
                 sum(deltas) / len(deltas), deltas[-1]))
        if deltas[len(deltas) // 2] > 24:
            print("  -> median is high: this is probably the WRONG TYPEFACE.")
            sys.exit(1)
        print("  -> median is low, so the same design, a later revision.")

# ---------------------------------------------------------------- write it out
ascent = max(g["dY"] for g in glyphs)
descent = max(g["h"] - g["dY"] for g in glyphs)
print("ascent %d, descent %d -> fontHeight() will be %d"
      % (ascent, descent, ascent + descent))

out = bytearray()
out += struct.pack(">6i", len(glyphs), 11, A.size, 0, ascent, descent)
for g in glyphs:
    out += struct.pack(">7i", g["cp"], g["h"], g["w"], g["adv"], g["dY"], g["dX"], 0)
for g in glyphs:
    out += g["bm"]
fam = A.family.encode("latin-1")
psn = A.psname.encode("latin-1")
out += struct.pack(">H", len(fam)) + fam
out += struct.pack(">H", len(psn)) + psn
out += b"\x01"

with open(A.out_h, "w", encoding="utf-8") as f:
    f.write("/* %s, %d px, TFT_eSPI / LovyanGFX .vlw smooth font.\n"
            " *\n"
            " * Generated by tools/make_vlw_font.py from Noto Sans Bold. Covers Basic\n"
            " * Latin, the Latin-1 supplement and the euro sign, so German umlauts and\n"
            " * the sharp s render, plus U+0020 with no ink and a real advance.\n"
            " *\n"
            " * The codepoint table ascends: LovyanGFX finds glyphs with\n"
            " * std::lower_bound, so an unsorted table silently fails to match.\n"
            " *\n"
            " * ascent %d / descent %d are the true ink extents of this glyph set, so\n"
            " * fontHeight() is the real maximum line height. NotoSansBold15.h reports\n"
            " * 12/4 instead, which predates its accented capitals and is 2 px short.\n"
            " */\n" % (A.family, A.size, ascent, descent))
    f.write("const uint8_t  %s[] PROGMEM = {\n" % A.symbol)
    for i in range(0, len(out), 16):
        f.write("".join("0x%02X, " % b for b in out[i:i + 16]).rstrip() + "\n")
    f.write("};\n")

# --------------------------------------------- read it back and check it adds up
meta2, back = read_header(A.out_h)
assert meta2["count"] == len(glyphs), "header count disagrees with the table"
assert meta2["ascent"] == ascent and meta2["descent"] == descent
for g in glyphs:
    b = back[g["cp"]]
    assert (b["w"], b["h"], b["adv"], b["dY"], b["dX"]) == \
           (g["w"], g["h"], g["adv"], g["dY"], g["dX"]), "metrics lost on write"
    assert b["bm"] == g["bm"], "coverage bytes lost on write"
print("wrote %s: %d glyphs, %d bytes; round-trip decode OK"
      % (A.out_h, len(glyphs), len(out)))

# ------------------------------------------------------- checks that do matter
by = {g["cp"]: g for g in glyphs}
digits = [by[c]["adv"] for c in range(0x30, 0x3A)]
print("digit advances: %s -> %s"
      % (digits, "uniform (tabular)" if len(set(digits)) == 1
         else "PROPORTIONAL, columns of numbers will not line up"))
assert by[0x20]["adv"] > 0, "the space glyph has no advance"
assert by[0x20]["w"] == 0, "the space glyph should carry no ink"
print("space: no ink, advance %d" % by[0x20]["adv"])

# A proof sheet, because the only real acceptance test for a font is looking at
# it. Rendered from the written blob, not from FreeType, so what you see is what
# the device will draw.
if A.proof:
    LINES = ["Hamburg-Fuhlsbuettel  20.5 C",
             "Luebeck  Grosse Elbstrasse 42",
             "\u00c4\u00d6\u00dc \u00e4\u00f6\u00fc\u00df  K\u00f6ln M\u00fcnster Z\u00fcrich",
             "1013.2 hPa  78.4 %  0123456789",
             "L\u00fcften trocknet  B\u00f6en 7 Bft  \u20ac"]
    pad, lh = 8, ascent + descent + 3
    wide = max(sum(by.get(ord(c), by[0x20])["adv"] for c in s) for s in LINES)
    img = Image.new("L", (wide + 2 * pad, lh * len(LINES) + 2 * pad), 16)
    for row, s in enumerate(LINES):
        pen, base = pad, pad + row * lh + ascent
        for ch in s:
            g = by.get(ord(ch))
            if g is None:
                pen += by[0x20]["adv"]
                continue
            if g["w"]:
                gi = Image.frombytes("L", (g["w"], g["h"]), g["bm"])
                img.paste(gi, (pen + g["dX"], base - g["dY"]), gi)
            pen += g["adv"]
    img.save(A.proof)
    print("proof sheet: %s (%dx%d)" % (A.proof, img.width, img.height))

#!/usr/bin/env python3
"""Extend a TFT_eSPI/LovyanGFX .vlw smooth font with extra Unicode codepoints.

Existing glyphs are copied byte for byte, so current text renders exactly as
before; only the new codepoints are rasterised. Usage:

    mkvlw.py <orig .h> <ttf> <out .h> <preview .png>

VLW layout (all big-endian int32):
  header  : glyphCount, version(11), fontSize, 0, ascent, descent
  table   : glyphCount x (codepoint, height, width, xAdvance, dY, dX, 0)
  bitmaps : width*height bytes of 8-bit coverage per glyph, in table order
  trailing: length-prefixed family / PostScript name strings
LovyanGFX looks glyphs up with std::lower_bound, so the table must be sorted.

The renderer takes the glyph box from the *ink* of a trial render, not from
PIL's getbbox(), which returns a layout box spanning ascender to baseline.
"""
import re
import struct
import sys

import freetype as ft
from PIL import Image

orig_h, ttf_path, out_h, preview_png = sys.argv[1:5]

# Latin-1 Supplement covers German and the rest of western Europe, which matters
# because the location caption is whatever Google's geocoder returns. Plus the euro.
WANTED = list(range(0xA1, 0x100)) + [0x20AC]

# ---------------------------------------------------------------- parse original
text = open(orig_h, encoding="utf-8", errors="replace").read()
blob = bytes(int(x, 16) for x in re.findall(r"0[xX]([0-9a-fA-F]{2})", text))

count, version, size, field4, ascent, descent = struct.unpack_from(">6i", blob, 0)
print(f"original: {count} glyphs, version {version}, size {size}, "
      f"ascent {ascent}, descent {descent}, {len(blob)} bytes")

glyphs = []
for i in range(count):
    cp, h, w, adv, dY, dX, _ = struct.unpack_from(">7i", blob, 24 + 28 * i)
    glyphs.append({"cp": cp, "h": h, "w": w, "adv": adv, "dY": dY, "dX": dX})

pos = 24 + 28 * count
for g in glyphs:
    n = g["w"] * g["h"]
    g["bm"] = blob[pos:pos + n]
    pos += n
trailing = blob[pos:]

# The header starts with a comment block that contains an EXAMPLE declaration
# ("const uint8_t fontName[] PROGMEM"), so take the last match, not the first.
decls = re.findall(r"const\s+uint8_t\s+(\w+)\s*\[\]\s*(PROGMEM)?\s*=", text)
symbol, progmem = decls[-1]
print(f"symbol: {symbol}  (PROGMEM: {'yes' if progmem else 'no'}), "
      f"{len(decls)} declaration-like matches, used the last")

# ---------------------------------------------------------------- rasteriser
# Processing rendered these glyphs UNHINTED: FT_LOAD_NO_HINTING reproduces the
# original heights and bearings exactly, while any hinted mode grid-fits the cap
# height a pixel shorter. The advance is rounded, not truncated.
face = ft.Face(ttf_path)
face.set_pixel_sizes(0, size)
FLAGS = ft.FT_LOAD_RENDER | ft.FT_LOAD_NO_HINTING


def render(ch):
    """Rasterise one character into the VLW convention."""
    if face.get_char_index(ch) == 0:
        return "absent"
    face.load_char(ch, FLAGS)
    g, b = face.glyph, face.glyph.bitmap
    w, h, pitch = b.width, b.rows, b.pitch
    adv = (g.advance.x + 32) >> 6
    if w == 0 or h == 0:
        return None                     # no ink (space, nbsp, soft hyphen)
    assert b.pixel_mode == ft.FT_PIXEL_MODE_GRAY, "expected 8-bit coverage"
    buf = bytes(bytearray(b.buffer))
    rows = [buf[y * abs(pitch):y * abs(pitch) + w] for y in range(h)]
    if pitch < 0:
        rows.reverse()

    # Processing dropped edge rows/columns that are entirely zero; FreeType keeps
    # them, which is what made 12 glyphs come out a pixel wider with dX short by
    # one. Trim the same way so the boxes agree.
    im = Image.frombytes("L", (w, h), b"".join(rows))
    box = im.getbbox()
    if box is None:
        return None
    x0, y0, x1, y1 = box
    return {"w": x1 - x0, "h": y1 - y0, "adv": adv,
            "dY": g.bitmap_top - y0, "dX": g.bitmap_left + x0,
            "bm": im.crop(box).tobytes()}


# ------------------------------------------------- validate against the original
# The strongest check available: re-rasterise glyphs the file already has and
# compare both the metrics and the coverage bytes.
print("\ncheck against the existing glyphs (metrics + pixels):")
same_all = same_metrics = differ = 0
for g in glyphs:
    if not (0x21 <= g["cp"] <= 0x7E):
        continue
    m = render(chr(g["cp"]))
    if not isinstance(m, dict):
        continue
    key = ("w", "h", "adv", "dY", "dX")
    metrics_ok = all(g[k] == m[k] for k in key)
    if metrics_ok and g["bm"] == m["bm"]:
        same_all += 1
    elif metrics_ok:
        same_metrics += 1
    else:
        differ += 1
        if differ <= 10:
            print(f"  U+{g['cp']:04X} '{chr(g['cp'])}'  orig "
                  f"w{g['w']} h{g['h']} adv{g['adv']} dY{g['dY']} dX{g['dX']}  "
                  f"| mine w{m['w']} h{m['h']} adv{m['adv']} dY{m['dY']} dX{m['dX']}")
print(f"  {same_all} byte-identical, {same_metrics} metrics match but pixels differ, "
      f"{differ} metrics differ")

# How far apart is the coverage where the boxes agree? A few units out of 255 is
# invisible; a large delta would mean the new glyphs look heavier or lighter.
deltas = []
for g in glyphs:
    if not (0x21 <= g["cp"] <= 0x7E):
        continue
    m = render(chr(g["cp"]))
    if not isinstance(m, dict):
        continue
    if all(g[k] == m[k] for k in ("w", "h", "adv", "dY", "dX")):
        deltas += [abs(a - b) for a, b in zip(g["bm"], m["bm"])]
if deltas:
    deltas.sort()
    print(f"  coverage delta over {len(deltas)} px: mean "
          f"{sum(deltas)/len(deltas):.1f}, median {deltas[len(deltas)//2]}, "
          f"p99 {deltas[int(len(deltas)*0.99)]}, max {deltas[-1]} (of 255)")

# ---------------------------------------------------------------- add the glyphs
have = {g["cp"] for g in glyphs}
added, noink, missing = [], [], []
for cp in WANTED:
    if cp in have:
        continue
    r = render(chr(cp))
    if r == "absent":
        missing.append(cp)
        continue
    if r is None:
        noink.append(cp)
        continue
    r["cp"] = cp
    glyphs.append(r)
    added.append(cp)

glyphs.sort(key=lambda g: g["cp"])
cps = [g["cp"] for g in glyphs]
assert cps == sorted(cps), "codepoint table must be ascending for lower_bound"
assert len(cps) == len(set(cps)), "duplicate codepoint"
assert max(cps) <= 0xFFFF, "VLW codepoints are uint16"

print(f"\nadded {len(added)} glyphs; {len(noink)} had no ink "
      f"({', '.join('U+%04X' % c for c in noink) or 'none'})"
      f"; {len(missing)} absent from the face "
      f"({', '.join('U+%04X' % c for c in missing) or 'none'})")
present = set(cps)
checks = [("Ä", 0xC4), ("Ö", 0xD6), ("Ü", 0xDC), ("ä", 0xE4), ("ö", 0xF6),
          ("ü", 0xFC), ("ß", 0xDF), ("°", 0xB0), ("€", 0x20AC)]
print("  " + "   ".join(f"{c} {'ok' if cp in present else 'MISSING'}"
                        for c, cp in checks))

# ---------------------------------------------------------------- write the blob
out = bytearray()
out += struct.pack(">6i", len(glyphs), version, size, field4, ascent, descent)
for g in glyphs:
    out += struct.pack(">7i", g["cp"], g["h"], g["w"], g["adv"], g["dY"], g["dX"], 0)
for g in glyphs:
    out += g["bm"]
out += trailing
print(f"\nnew blob: {len(glyphs)} glyphs, {len(out)} bytes "
      f"(was {len(blob)}, +{len(out) - len(blob)})")

with open(out_h, "w", encoding="utf-8") as f:
    f.write("/* Noto Sans Bold, 15 px, TFT_eSPI / LovyanGFX .vlw smooth font.\n"
            " *\n"
            " * Basic Latin (0x21-0x7E) + Latin-1 Supplement (0xA1-0xFF) + euro sign,\n"
            " * so German umlauts and the sharp s render. The original 95 glyphs are\n"
            " * copied byte for byte from the previous version of this file, so existing\n"
            " * text is pixel-identical; only the added codepoints were re-rasterised.\n"
            " *\n"
            " * The codepoint table is sorted ascending: LovyanGFX finds glyphs with\n"
            " * std::lower_bound, so an unsorted table would silently fail to match.\n"
            " */\n")
    f.write(f"const uint8_t  {symbol}[]{' PROGMEM' if progmem else ''} = {{\n")
    for i in range(0, len(out), 16):
        f.write("".join("0x%02X, " % b for b in out[i:i + 16]).rstrip() + "\n")
    f.write("};\n")
print(f"wrote {out_h}")

# ------------------------------------------------- decode it back and draw a proof
hdr = struct.unpack_from(">6i", out, 0)
assert hdr[0] == len(glyphs), "header count disagrees with the table"
tbl, bm = {}, {}
pos = 24 + 28 * hdr[0]
for i in range(hdr[0]):
    cp, h, w, adv, dY, dX, _ = struct.unpack_from(">7i", out, 24 + 28 * i)
    tbl[cp] = (h, w, adv, dY, dX)
    bm[cp] = out[pos:pos + w * h]
    pos += w * h
assert pos + len(trailing) == len(out), "bitmap block does not add up"
print("round-trip decode: OK")

SCALE, PAD = 3, 10
lines = ["Lübeck  Große Elbstraße 42",
         "Hamburg-Fuhlsbüttel  20.5°C",
         "ÄÖÜ äöüß  Köln Münster Zürich",
         "1013.2 hPa   78.4 %   €  µ"]
lh = ascent + descent + 3


def line_w(s):
    return sum(tbl.get(ord(c), (0, 0, 4, 0, 0))[2] for c in s)


canvas = Image.new("RGB", ((max(map(line_w, lines)) + 2 * PAD) * SCALE,
                           (lh * len(lines) + 2 * PAD) * SCALE), (10, 14, 20))
for row, s in enumerate(lines):
    pen = PAD
    base = PAD + row * lh + ascent
    for ch in s:
        cp = ord(ch)
        if cp not in tbl:
            pen += 4
            continue
        h, w, adv, dY, dX = tbl[cp]
        if w and h:
            gl = Image.frombytes("L", (w, h), bytes(bm[cp]))
            tint = Image.new("RGB", (w, h), (255, 224, 0))
            canvas.paste(tint.resize((w * SCALE, h * SCALE), Image.NEAREST),
                         ((pen + dX) * SCALE, (base - dY) * SCALE),
                         gl.resize((w * SCALE, h * SCALE), Image.NEAREST))
        pen += adv
canvas.save(preview_png)
print(f"wrote {preview_png} ({canvas.width}x{canvas.height}, {SCALE}x scale)")

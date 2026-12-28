#!/usr/bin/env python3
"""Converts one of the firmware's .vlw fonts (tools/fonts/NotoSansBold*.h) into an LVGL font.

    python tools/vlw_to_lvgl.py tools/fonts/NotoSansBold20.h lv_font_noto_20 out.c [--bpp 4]

The firmware's set, src/lv_fonts/ (each board compiles only its own pair, lv_port.h):

    for n in 15 20 26 34 44; do python tools/vlw_to_lvgl.py tools/fonts/NotoSansBold$n.h \
        lv_font_noto_$n src/lv_fonts/lv_font_noto_$n.c --include panel_geom.h \
        --guard "PANEL_FONT_SMALL_PX == $n || PANEL_FONT_LARGE_PX == $n"; done

Why not lv_font_conv. Rasterising the TTF again with another tool gives other pixels, and the
look of the display is to stay as it is. This takes the glyphs of the .vlw cut - bitmaps and
metrics - as they are and writes them in LVGL's lv_font_fmt_txt layout.

VLW, all big-endian int32 (tools/make_vlw_font.py):
  header  : glyphCount, version, fontSize, 0, ascent, descent
  table   : glyphCount x (codepoint, height, width, xAdvance, dY, dX, 0)
  bitmaps : width*height bytes of 8-bit coverage per glyph, in table order

How the two place a glyph, with the top of the line at 0:
  VLW      : glyph top at ascent - dY, left at dX; the line is ascent + descent high
  LVGL     : glyph bottom ofs_y above the baseline, which is base_line above the line's
             bottom; so line_height = ascent + descent, base_line = descent and
             ofs_y = dY - height give the same top, ascent - dY
adv_w is in 1/16 px. Coverage is cut from 8 to --bpp bits by rounding; 8 keeps it exact.
Bitmaps are packed without row padding, most significant bits first, as lv_font_conv does.

Only the Python standard library is used.
"""
import argparse
import re
import struct
import sys

AP = argparse.ArgumentParser()
AP.add_argument("vlw_h")
AP.add_argument("name")
AP.add_argument("out_c")
AP.add_argument("--bpp", type=int, default=4, choices=(1, 2, 4, 8))
AP.add_argument("--guard", default="", help="wrap the file in #if <guard> ... #endif")
AP.add_argument("--include", action="append", default=[],
                help="a header to include ahead of the guard (repeatable), e.g. panel_geom.h")
A = AP.parse_args()


def read_vlw(path):
    text = open(path, encoding="utf-8", errors="replace").read()
    # Only the array body: the comment block above it has tokens like 0x21 too.
    body = text[text.index("{", text.index("[]")) + 1: text.rindex("}")]
    data = bytes(int(t, 16) for t in re.findall(r"0x([0-9A-Fa-f]{1,2})\b", body))
    n, version, size, _, ascent, descent = struct.unpack_from(">6i", data, 0)
    glyphs, off = [], 24 + 28 * n
    for i in range(n):
        cp, h, w, adv, dy, dx, _ = struct.unpack_from(">7i", data, 24 + 28 * i)
        glyphs.append(dict(cp=cp, h=h, w=w, adv=adv, dy=dy, dx=dx, bmp=data[off: off + w * h]))
        off += w * h
    return dict(size=size, ascent=ascent, descent=descent), glyphs


def pack(cov, bpp):
    if bpp == 8:
        return bytes(cov)
    top = (1 << bpp) - 1
    out, acc, nbits = bytearray(), 0, 0
    for c in cov:
        acc = (acc << bpp) | ((c * top + 127) // 255)
        nbits += bpp
        if nbits == 8:
            out.append(acc)
            acc, nbits = 0, 0
    if nbits:
        out.append(acc << (8 - nbits))
    return bytes(out)


meta, glyphs = read_vlw(A.vlw_h)
glyphs.sort(key=lambda g: g["cp"])

# Runs of consecutive codepoints become one format-0 range each.
ranges = []
for i, g in enumerate(glyphs):
    if ranges and g["cp"] == ranges[-1][0] + ranges[-1][1]:
        ranges[-1][1] += 1
    else:
        ranges.append([g["cp"], 1, i + 1])         # start, length, first glyph id

bitmap, dsc = bytearray(), []
for g in glyphs:
    dsc.append((len(bitmap), g["adv"] * 16, g["w"], g["h"], g["dx"], g["dy"] - g["h"]))
    bitmap += pack(g["bmp"], A.bpp)

L = []
w = L.append
w("/* %s: %s converted by tools/vlw_to_lvgl.py, %d bpp, %d glyphs.\n"
  " * Generated - do not edit; run the tool again instead. */" % (A.name, A.vlw_h.replace("\\", "/"), A.bpp, len(glyphs)))
for h in A.include:
    w('#include "%s"' % h)
if A.guard:
    w("#if %s" % A.guard)
w('#include "lvgl.h"\n')
w("static const uint8_t glyph_bitmap[] = {")
for i in range(0, len(bitmap), 24):
    w("    " + ", ".join("0x%02x" % b for b in bitmap[i: i + 24]) + ",")
w("};\n")
w("static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {")
w("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},  /* id 0: none */")
for g, d in zip(glyphs, dsc):
    w("    {.bitmap_index = %d, .adv_w = %d, .box_w = %d, .box_h = %d, .ofs_x = %d, .ofs_y = %d},  /* U+%04X */"
      % (d + (g["cp"],)))
w("};\n")
w("static const lv_font_fmt_txt_cmap_t cmaps[] = {")
for start, length, gid in ranges:
    w("    {.range_start = 0x%04X, .range_length = %d, .glyph_id_start = %d, .unicode_list = NULL,"
      " .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY}," % (start, length, gid))
w("};\n")
w("static const lv_font_fmt_txt_dsc_t font_dsc = {")
w("    .glyph_bitmap = glyph_bitmap,")
w("    .glyph_dsc = glyph_dsc,")
w("    .cmaps = cmaps,")
w("    .kern_dsc = NULL,")
w("    .kern_scale = 0,")
w("    .cmap_num = %d," % len(ranges))
w("    .bpp = %d," % A.bpp)
w("    .kern_classes = 0,")
w("    .bitmap_format = LV_FONT_FMT_TXT_PLAIN,")
w("};\n")
w("const lv_font_t %s = {" % A.name)
w("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,")
w("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,")
w("    .line_height = %d," % (meta["ascent"] + meta["descent"]))
w("    .base_line = %d," % meta["descent"])
w("    .subpx = LV_FONT_SUBPX_NONE,")
w("    .underline_position = -2,")
w("    .underline_thickness = 1,")
w("    .dsc = &font_dsc,")
w("    .fallback = NULL,")
w("    .user_data = NULL,")
w("};")
if A.guard:
    w("#endif")
open(A.out_c, "w", encoding="utf-8", newline="\n").write("\n".join(L) + "\n")
print("%s: %d glyphs, %d ranges, ascent %d descent %d, bitmap %d B at %d bpp"
      % (A.name, len(glyphs), len(ranges), meta["ascent"], meta["descent"], len(bitmap), A.bpp))

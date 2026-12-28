#!/usr/bin/env python3
"""Converts the firmware's 24-bit BMPs (assets/...) into LVGL 9 binary images (.bin) in data/.

    python tools/bmp_to_lvgl.py assets data           every .bmp under assets/, written to the
                                                      same place under data/ as .bin
    python tools/bmp_to_lvgl.py assets data --check   only says which .bin is missing or stale

The BMPs are the sources and stay out of the filesystem image: the firmware reads only the
.bin files. They are stored the way LVGL reads them and the way the panel wants them, so that
drawing one is a copy:

    header   12 bytes, lv_image_header_t: magic 0x19, colour format, flags 0, width,
             height, stride, 0 - all little-endian
    pixels   RGB565_SWAPPED (0x1B): each pixel high byte first, rows top-down, no padding.
             The page buffers and the RGB panels' framebuffer hold that byte order
             (include/panel_rgb.h, "ROTATED BY EIGHT"), and LVGL renders in it (lv_port.cpp)

Images with a transparent colour (TRANSPARENT below) become RGB565A8 (0x14) instead: the
RGB565 plane in the CPU's order, then one alpha byte per pixel - 0 where the BMP has the key
colour, 255 elsewhere. LVGL needs real alpha for them because it rotates them (the wind
arrow).

Only the Python standard library is used.
"""
import argparse
import os
import struct
import sys

CF_RGB565_SWAPPED = 0x1B
CF_RGB565A8 = 0x14
MAGIC = 0x19

#  Paths (relative to the data directory, '/' separated) whose key colour is see-through.
TRANSPARENT = {
    "icons/red-arrow16px.bmp": (0, 0, 0),
    "icons/red-arrow20px.bmp": (0, 0, 0),
}


def read_bmp(path):
    """Width, height and the rows top-down as lists of (r, g, b)."""
    b = open(path, "rb").read()
    if b[:2] != b"BM":
        raise ValueError("not a BMP")
    off, = struct.unpack_from("<I", b, 10)
    w, h = struct.unpack_from("<ii", b, 18)
    planes, bpp = struct.unpack_from("<HH", b, 26)
    comp, = struct.unpack_from("<I", b, 30)
    if planes != 1 or bpp != 24 or comp != 0:
        raise ValueError("only uncompressed 24-bit BMPs (%d bpp, compression %d)" % (bpp, comp))
    top_down = h < 0
    h = abs(h)
    stride = (w * 3 + 3) & ~3
    rows = []
    for y in range(h):
        o = off + y * stride
        row = b[o: o + w * 3]
        rows.append([(row[i + 2], row[i + 1], row[i]) for i in range(0, w * 3, 3)])
    if not top_down:
        rows.reverse()
    return w, h, rows


def to565(r, g, bl):
    """bmp_draw()'s rounding: a channel whose first dropped bit is set rounds up."""
    if (r & 0x04) and r < 0xF8:
        r = ((r >> 3) + 1) << 3
    if (g & 0x02) and g < 0xFC:
        g = ((g >> 2) + 1) << 2
    if (bl & 0x04) and bl < 0xF8:
        bl = ((bl >> 3) + 1) << 3
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (bl >> 3)


def convert(path, rel):
    w, h, rows = read_bmp(path)
    key = TRANSPARENT.get(rel)
    if key is None:
        px = bytearray()
        for row in rows:
            for p in row:
                px += struct.pack(">H", to565(*p))
        return struct.pack("<BBHHHHH", MAGIC, CF_RGB565_SWAPPED, 0, w, h, w * 2, 0) + bytes(px)
    rgb, alpha = bytearray(), bytearray()
    for row in rows:
        for p in row:
            rgb += struct.pack("<H", to565(*p))
            alpha.append(0 if p == key else 255)
    return struct.pack("<BBHHHHH", MAGIC, CF_RGB565A8, 0, w, h, w * 2, 0) + bytes(rgb) + bytes(alpha)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src_dir", help="the BMPs (assets)")
    ap.add_argument("data_dir", help="where the .bin files go (data)")
    ap.add_argument("--check", action="store_true", help="write nothing, list missing or stale files")
    a = ap.parse_args()

    done = stale = 0
    total = 0
    for dirpath, _, files in os.walk(a.src_dir):
        for f in sorted(files):
            if not f.lower().endswith(".bmp"):
                continue
            src = os.path.join(dirpath, f)
            rel = os.path.relpath(src, a.src_dir).replace("\\", "/")
            # the per-resolution sets share the rules of the 480 x 320 one
            rule = rel.split("/", 1)[1] if rel.startswith("pix") else rel
            out = os.path.join(a.data_dir, rel[:-4] + ".bin")
            data = convert(src, rule)
            total += len(data)
            old = open(out, "rb").read() if os.path.exists(out) else None
            if old == data:
                continue
            stale += 1
            if a.check:
                print("%s: %s" % ("stale" if old else "missing", out))
                continue
            os.makedirs(os.path.dirname(out), exist_ok=True)
            open(out, "wb").write(data)
            done += 1
    if a.check:
        print("%d of the .bin files are missing or stale" % stale)
        sys.exit(1 if stale else 0)
    print("%d .bin files written, all of them together %d kB" % (done, total // 1024))


if __name__ == "__main__":
    main()

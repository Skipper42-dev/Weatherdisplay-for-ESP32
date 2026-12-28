#!/usr/bin/env python3
"""Insert a space glyph (U+0020) into a TFT_eSPI / LovyanGFX .vlw byte array.

Why this exists
---------------
extend_vlw_font.py rebuilt NotoSansBold15 to cover the Latin-1 Supplement so that
German umlauts would render, and in doing so it started the Basic Latin range at
0x21 ('!') rather than 0x20. The original 95 glyphs had been 0x20-0x7E, so the
space was silently dropped.

LovyanGFX looks a glyph up with std::lower_bound and, on a miss, draws nothing and
advances the cursor by nothing. A missing space is therefore not a visible box or a
fallback width -- it is zero pixels, so every multi-word string renders with its
words run together. On the original weather page that reads as "1013.2hPa" and is
easy to miss; on a page of German prose it is obvious.

Rather than re-rasterise the whole font from a TTF, this inserts the one glyph that
is missing. A space has no bitmap at all: width and height are zero, so it
contributes no bytes to the bitmap section, and the only field that matters is the
advance. LovyanGFX accumulates bitmap offsets as it walks the glyph table, so a
zero-sized entry simply repeats the previous offset and draws nothing.

The advance is 4 px: Noto Sans puts the space at 260/1000 em, and 0.26 * 15 = 3.9.
For reference the font's own '.' and ':' both advance 4 and the digits advance 9.

Usage:  python3 tools/add_vlw_space.py tools/fonts/NotoSansBold15.h
"""
import re
import struct
import sys

SPACE_CP = 0x20
SPACE_ADVANCE = 4          # px at 15 ppem; see above
HEADER_WORDS = 6           # glyphCount, version, size, 0, ascent, descent
GLYPH_WORDS = 7            # unicode, height, width, xAdvance, dY, dX, reserved
GLYPH_BYTES = GLYPH_WORDS * 4


def parse(data):
    n, ver, size, zero, asc, desc = struct.unpack(">6I", data[:24])
    glyphs = []
    off = 24
    for _ in range(n):
        glyphs.append(struct.unpack(">7I", data[off:off + GLYPH_BYTES]))
        off += GLYPH_BYTES
    return dict(n=n, ver=ver, size=size, zero=zero, asc=asc, desc=desc,
                glyphs=glyphs, tail=data[off:])


def build(f):
    out = struct.pack(">6I", len(f["glyphs"]), f["ver"], f["size"], f["zero"],
                      f["asc"], f["desc"])
    for g in f["glyphs"]:
        out += struct.pack(">7I", *g)
    return out + f["tail"]


def emit_header(path, data, old_text):
    """Rewrites the C header in place, keeping its comment block and symbol name."""
    sym = re.search(r"const\s+uint8_t\s+(\w+)\s*\[\s*\]", old_text)
    if not sym:
        sys.exit(f"{path}: cannot find the array declaration")
    name = sym.group(1)
    comment_end = old_text.index("const")

    rows = []
    for i in range(0, len(data), 16):
        rows.append(", ".join(f"0x{b:02X}" for b in data[i:i + 16]))
    body = ",\n".join(rows)

    comment = old_text[:comment_end]
    comment = comment.replace("Basic Latin (0x21-0x7E)", "Basic Latin (0x20-0x7E)")
    if "space glyph" not in comment:
        comment = comment.rstrip()
        assert comment.endswith("*/")
        comment = comment[:-2].rstrip() + (
            "\n *\n"
            " * U+0020 is present with a zero-size bitmap and a 4 px advance. It has to\n"
            " * be: LovyanGFX draws nothing and advances nothing for a glyph it cannot\n"
            " * find, so a missing space runs every multi-word string together.\n"
            " */\n")
    else:
        comment = comment.rstrip() + "\n"

    with open(path, "w", encoding="utf-8") as fh:
        fh.write(comment)
        fh.write(f"const uint8_t  {name}[] = {{\n{body}\n}};\n")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    path = sys.argv[1]

    text = open(path, encoding="utf-8").read()
    body = text[text.index("{") + 1: text.rindex("}")]
    data = bytes(int(h, 16) for h in re.findall(r"0x([0-9A-Fa-f]{2})", body))

    f = parse(data)
    print(f"read {path}: {f['n']} glyphs, {f['size']} px, "
          f"ascent {f['asc']}, descent {f['desc']}, {len(data)} bytes")

    cps = [g[0] for g in f["glyphs"]]
    if SPACE_CP in cps:
        print("U+0020 is already present, nothing to do")
        return

    # The table must stay sorted ascending: LovyanGFX binary-searches it.
    entry = (SPACE_CP, 0, 0, SPACE_ADVANCE, 0, 0, 0)
    f["glyphs"].insert(0, entry)
    f["glyphs"].sort(key=lambda g: g[0])
    f["n"] += 1

    cps = [g[0] for g in f["glyphs"]]
    assert cps == sorted(cps), "glyph table is not sorted"
    assert len(cps) == len(set(cps)), "duplicate codepoint"
    assert sum(g[1] * g[2] for g in f["glyphs"]) <= len(f["tail"]), \
        "bitmap section is shorter than the glyph table claims"

    out = build(f)
    print(f"wrote {f['n']} glyphs, {len(out)} bytes "
          f"(+{len(out) - len(data)} for the one table entry)")
    emit_header(path, out, text)


if __name__ == "__main__":
    main()

"""Pages of a PDF side by side in one picture, to check a manual:

    python sheets.py manual.pdf out.png 1 4 19        pages 1, 4 and 19
    python sheets.py manual.pdf out.png 1 4 19 110    ... a number above the page count: dpi
"""
import sys

import pymupdf
from PIL import Image

pdf, out, *nums = sys.argv[1:]
d = pymupdf.open(pdf)
nums = [int(n) for n in nums]
dpi = next((n for n in nums if n > len(d)), 80)
ims = []
for n in (n for n in nums if n <= len(d)):
    pm = d[n - 1].get_pixmap(dpi=dpi)
    ims.append(Image.frombytes("RGB", (pm.width, pm.height), pm.samples))
gap = 10
sheet = Image.new("RGB", (sum(i.width for i in ims) + gap * (len(ims) - 1), max(i.height for i in ims)), (120, 120, 120))
x = 0
for i in ims:
    sheet.paste(i, (x, 0))
    x += i.width + gap
sheet.save(out)
print(out, sheet.size, "of %d pages" % len(d))

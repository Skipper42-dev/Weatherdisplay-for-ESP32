"""Builds the simulation of the guests of the sky into one HTML file that runs in any browser:

    python build.py [out.html]      (.pio/release/Himmel_Gaeste_Editor.html if not said)

It holds the weather pages of both sizes in nineteen weathers, drawn by the firmware's own code on this
PC (docs/manual_tools/screens/guest_sky.cpp), in German and English, the files of data/guests, and the
player (player.js). It starts in the language of the browser: German, or English for all others.
In it a guest can be written, tried out and saved as a file for the display; what is in such a file
is described in docs/GUEST_FILES.md. All values on the pages are made up.

Needs what docs/manual_tools/screens/lv_host.py needs: g++, and one build of the firmware."""
import base64
import concurrent.futures
import glob
import html
import io
import json
import os
import re
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SCREENS = os.path.join(ROOT, "docs", "manual_tools", "screens")
sys.path.insert(0, SCREENS)
import lv_host  # noqa: E402

SKIES = ["hot", "clear", "clouds", "overcast", "dusk", "clearnight", "cloudynight", "overcastnight", "gale", "newyear", "xmas", "halloween",
         "rain", "rainnight", "wind", "frost", "snow", "snownight", "fog", "fognight"]
PANELS = {"P": "DSI1024", "W": "RGB800"}
WIDE, KEPT, PAD = 590, 520, 32                 # the 800 x 480: tools/sky/make_skies.py cuts the margins off


def read(name, folder=HERE):
    with open(os.path.join(folder, name), encoding="utf-8") as f:
        return f.read()


def margins():
    """The pictures of data/pix800/sky with margins again. The firmware makes a loop of W + 2 columns of
    them, so they go on as that loop does: what is seen stays as it is."""
    out = os.path.join(ROOT, ".pio", "host_sky", "sky")
    os.makedirs(out, exist_ok=True)
    for f in glob.glob(os.path.join(ROOT, "data", "pix800", "sky", "*.jpg")):
        im = Image.open(f).convert("RGB")
        wide = Image.new("RGB", (WIDE, im.height))
        for x in range(WIDE):
            q = min((x - PAD) % (KEPT + 2), KEPT - 1)
            wide.paste(im.crop((q, 0, q + 1, im.height)), (x, 0))
        wide.save(os.path.join(out, os.path.basename(f)), "JPEG", quality=100, subsampling=0)


def uri(im, how, **k):
    b = io.BytesIO()
    im.save(b, how, **(k or dict(lossless=True, quality=100)))
    return "data:image/%s;base64,%s" % (how.lower(), base64.b64encode(b.getvalue()).decode())


def layers(tmp, key):
    """{key + sky: the page and the three layers of its sky}, for one panel; "en" holds the English page
    and what of the layers is not as in German: the date below the clock."""
    js = glob.glob(os.path.join(ROOT, ".pio", "libdeps", "*", "ArduinoJson", "src"))[0]
    sgp = os.path.join(ROOT, "lib", "Sgp4", "src")
    sgps = [os.path.join(sgp, f) for f in sorted(os.listdir(sgp)) if f.endswith(".cpp")]
    d = os.path.join(tmp, key)
    os.makedirs(d)
    exe, env = lv_host.build("guest_sky", [s for s in lv_host.WX_SOURCES if s != "weather_sky.cpp"], PANELS[key], d, "host",
                             ["-DAURORA_HOST_TEST", "-DNINA_HOST_TEST", "-I" + js, "-I" + sgp, *sgps, os.path.join(SCREENS, "guest_layers.cpp")])

    def one(name):
        def drawn(lang):
            pre = os.path.join(d, name + "_" + lang)
            subprocess.run([exe, name, lang, pre], check=True, env=env, cwd=d, capture_output=True)
            sky, mul, top, page = (Image.open("%s_%s.ppm" % (pre, w)).convert("RGB") for w in ("sky", "mul", "top", "page"))
            page.paste((0, 0, 0), (0, 0, *mul.size))
            return sky, mul, top, page
        (sky, *de), (same, *en) = drawn("de"), drawn("en")
        if sky.tobytes() != same.tobytes():
            raise SystemExit(name + ": the sky depends on the language")
        boxes = [ImageChops.difference(a, b).getbbox() or (0, 0, 1, 1) for a, b in zip(de[:2], en[:2])]
        box = tuple(f(q) for f, q in zip((min, min, max, max), zip(*boxes)))
        mul, top, page = (uri(im, "WEBP") for im in de)
        return key + name, dict(sky=uri(sky, "JPEG", quality=94, subsampling=0), mul=mul, top=top, page=page,
                                en=dict(at=box[:2], mul=uri(en[0].crop(box), "WEBP"), top=uri(en[1].crop(box), "WEBP"), page=uri(en[2], "WEBP")))
    with concurrent.futures.ThreadPoolExecutor(6) as ex:
        return dict(ex.map(one, SKIES))


def moon():
    """The licence of the moon's pictures; whoever passes the page on must pass it on as well."""
    text = read("THIRD_PARTY_LICENSES.md", ROOT)
    text = text[text.index("### LovyanGFX, Adafruit GFX and the pictures of the moon"):].split("```")[1]
    return html.escape("".join(x for x in text[len("text"):].strip().splitlines(True) if "lovyan03" not in x and "Adafruit" not in x))


def make(files, panels=tuple(PANELS)):
    """The page as a text, with these guest files in it and the skies of these panels."""
    margins()
    for p in panels:
        lv_host.library(PANELS[p])
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp, concurrent.futures.ThreadPoolExecutor(2) as ex:
        pics = {k: v for part in ex.map(lambda key: layers(tmp, key), panels) for k, v in part.items()}

    def script(o):                             # inside <script>: no "</" and no "<!--"
        return json.dumps(o, ensure_ascii=False).replace("<", "\\u003c")
    page = read("page.html")
    version = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', read(os.path.join("include", "app.h"), ROOT)).group(1)
    for mark, text in (("LAYERS", "const PICS=" + script(pics) + ";"), ("SKY", read("sky.js")), ("PLAYER", read("player.js")),
                       ("FILES", "const FILES=" + script(files) + ",TEMPLATE=" + script(read("template.json")) + ";"), ("PLUGINS", read("plugins.js")),
                       ("VERSION", version), ("MOON", moon())):
        if page.count("/*%s*/" % mark) != 1:
            raise SystemExit("page.html: one /*%s*/ expected" % mark)
        page = page.replace("/*%s*/" % mark, text)
    return page


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, ".pio", "release", "Himmel_Gaeste_Editor.html")
    folder = os.path.join(ROOT, "data", "guests")
    files = [read(f, folder) for f in sorted(os.listdir(folder)) if f.endswith(".json")]
    page = make(files)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write(page)
    print("%s: %d guests, %d kB" % (out, len(files), os.path.getsize(out) // 1024))


if __name__ == "__main__":
    main()

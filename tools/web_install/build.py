"""Makes the page that installs the display from a browser, over USB (ESP Web Tools).

    python tools/web_install/build.py <release zip> [folder]      default folder: .pio/web_install

It takes the zip of a release and the builds in .pio/build it was packed from. The zip has the firmware of every
board and the filesystem, but a new board also needs the bootloader and the partition table: PlatformIO puts them
together with the firmware into firmware.factory.bin. So nothing is built here, and nothing goes on the page
that is not in the release: every image is taken apart and compared before it is copied.

The folder can be put on any web server with HTTPS as it is; the browser wants HTTPS or localhost. The images have to
be on the same server as the page, for GitHub does not let a page read the files of a release.

To look at it on this PC:  python -m http.server 8137 --bind 127.0.0.1 --directory .pio/web_install
"""
import html
import json
import os
import re
import shutil
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = "https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32"

# name in the release, environment, chip, how it is connected, name of the board, what tells it apart (de, en)
BOARDS = [
    ("Waveshare", "Waveshare", [
        ("rgb800", "rgb800", "ESP32-S3", "native", "ESP32-S3-Touch-LCD-5 / -7",
         "5″ oder 7″, 800 × 480. Nicht für die 5B und die 7C", "5″ or 7″, 800 × 480. Not for the 5B and the 7C"),
        ("rgb800c", "rgb800c", "ESP32-S3", "native", "ESP32-S3-Touch-LCD-7C",
         "7″, 800 × 480, auch als 7C-BOX", "7″, 800 × 480, also as 7C-BOX"),
        ("rgb1024", "rgb1024", "ESP32-S3", "native", "ESP32-S3-Touch-LCD-5B", "5″, 1024 × 600", "5″, 1024 × 600"),
    ]),
    ("Elecrow", "Elecrow", [
        ("rgb800e", "rgb800e_120M", "ESP32-S3", "ch340", "CrowPanel Advance 7″ (ESP32-S3)",
         "800 × 480, Platine V1.3 bis V1.5", "800 × 480, board V1.3 to V1.5"),
        ("dsi1024p4_v1", "dsi1024p4_v1", "ESP32-P4", "p4", "CrowPanel Advanced 7″ / 9″ (ESP32-P4), V1.x",
         "1024 × 600, Aufschrift V1.x auf der Platine", "1024 × 600, V1.x printed on the board"),
        ("dsi1024p4", "dsi1024p4", "ESP32-P4", "p4", "CrowPanel Advanced 7″ / 9″ (ESP32-P4), V2.0",
         "1024 × 600, Aufschrift V2.0. Noch auf keinem Board erprobt",
         "1024 × 600, V2.0 printed on the board. Not tried on a board yet"),
    ]),
    ("Eigenbau", "Self-made", [
        ("ili9488", "ili9488", "ESP32-S3", "native", "ESP32-S3 + ILI9488",
         "480 × 320, 8 Bit parallel, Touch FT6236, Modul N16R8", "480 × 320, 8 bit parallel, touch FT6236, module N16R8"),
    ]),
]
CHIP_ID = {"ESP32-S3": 9, "ESP32-P4": 18}
BOOTLOADER_AT = {"ESP32-S3": 0x0, "ESP32-P4": 0x2000}
PARTITIONS_AT, NVS_AT, OTADATA_AT, APP_AT = 0x8000, 0x9000, 0xE000, 0x10000
BOARD_MARK_AT = 288                                     # src/webserver.cpp

# ESP Web Tools, from jsDelivr: a fixed version, and the browser refuses a file that is not the one of 29 Dec 2026.
# For a new version take the names and hashes from
# https://data.jsdelivr.com/v1/packages/npm/esp-web-tools@<version>?structure=flat (dist/web/).
TOOL_VERSION = "10.5.2"
TOOL = "https://cdn.jsdelivr.net/npm/esp-web-tools@%s/dist/web/" % TOOL_VERSION
TOOL_FILES = {
    "cdc-acm-CgpHa-zp.js": "rQ8geARWexn/oLxn/o6zLYxa2zGfmM6q8vLDKsHzeTY=",
    "ch34x-O7hnS6Rn.js": "W8CikgeIMFEUHWR8Dp0xpyD/HRQPpKMFsM4Q2ckURZk=",
    "cp210x-CD3hAcBr.js": "ISZHcS+y+/m18rIN12wZmvGed/eaAPHIf2MDEQjRpr8=",
    "esp32-BlyKoTgy.js": "s5gsiWMJLumiTwfU5l62C02/x5kT8mAd7PQ9PXRmy+o=",
    "esp32c2-Bmu-jpVE.js": "ofJPws51fPgXFd61fZ7s5HQJNIFvclPt2BLjfPlU23U=",
    "esp32c3-81Rr-aQE.js": "b6uBmXeZcrL1u8IspvH+u5LxZRP9lv6hRntJqQ8rIrM=",
    "esp32c5-Bq6mXcb5.js": "qYgep403QrcDrt/c5i9cY/OR+3LD6MSS86DvkyU7OOs=",
    "esp32c6-yQoBKrxY.js": "mkfpjcPg4emiEZDWp/+8Mgsc6G0qqnEu1qotaMVWGpQ=",
    "esp32c61-DmDn041x.js": "7+PNsbGBSvdArwbJgJy1P9SMoZ/JGvBNdUaV/Jfv4Iw=",
    "esp32h2-B8bZhHv5.js": "MJmsx7oDJBnYmwDAbBg1W1BD3WztW8ZquyE1aY0B5r0=",
    "esp32h4-KyNsS-mo.js": "mzr/bEGSvHpDVpnfFAIh62M27IimR+Y6Cp8vy2aFwEk=",
    "esp32p4-o74i42i3.js": "GcBdiKRGZsnCbfrNEhH/QCpQ5KA6GMTPy5NU+O4jzvA=",
    "esp32p4-rev1-DEdUM_9Q.js": "BWATqzS4nkuKovp/dMDv955oU2CJfoAnhM0PIqR/2XU=",
    "esp32s2-O1Tyu6IT.js": "l2cHYpcHRh0LojpiN7JBMZSikMx+tszMkenNzsqrBsE=",
    "esp32s3-WXxMoV8x.js": "KY8xtad6m99C/AnOlam2eoRkeaYSkBWtWy45qSvN0bg=",
    "esp32s31-Ef8NLP2_.js": "YrD8gcfU+qhsey2og9sLas33BiOYRBss4H2c0qmw+PQ=",
    "esp8266-DsDItw_h.js": "NBVN8pTut3AZWKckQpiBO8GcuXlxPjGivQBKQ7ACzOc=",
    "ftdi-E6n0R6W9.js": "7pw+oEmdtg5Mzid66PB/2e3WlfSCfsvlRGIehKC76YE=",
    "index-rScOpSrP.js": "tgOpIRqOd7/EPJMHgdnTL1xReKbBkIEFfDMVlMpOZ6Y=",
    "install-button.js": "aDiHXPCNowImNQ5KCcR2E/CNw1FztTRyMauSsLQG8OM=",
    "install-dialog-ChRWE6GU.js": "6vpjI08Jd5OAyiQhwckeLNTb8+w3WgfRRUH3XzF6wlo=",
    "no-port-picked-DPUnbpty.js": "p/bcymxYd6EIntzcYpXkeQBmFEpYbi1VoWMtDEXeOs0=",
    "port-3AmrEwYL.js": "ok+81EVc3fiBPbVJgwfibwIS4EyhPazvevwdsdFCuSE=",
    "styles-BiOOVrm2.js": "B3JsevUupkrhpYRy9lAFCdK2ushFbaoE5OyO3Wx+2BQ=",
}


def read(path):
    with open(path, "rb") as f:
        return f.read()


def partitions(table):
    """The partition table's entries: label -> (offset, size)."""
    found = {}
    for at in range(0, len(table), 32):
        e = table[at:at + 32]
        if e[:2] != b"\xaa\x50":
            break
        found[e[12:28].split(b"\0")[0].decode()] = (int.from_bytes(e[4:8], "little"), int.from_bytes(e[8:12], "little"))
    return found


def check(name, chip, image, release, filesystem):
    """Everything that would make a new board not start. Returns the faults and where the filesystem goes."""
    bad, app, boot, parts = [], image[APP_AT:], image[BOOTLOADER_AT[chip]:PARTITIONS_AT], partitions(image[PARTITIONS_AT:NVS_AT])
    if app != release:
        bad.append("the firmware in it is not the release's: build %s from the release's commit" % name)
    for what, b in (("bootloader", boot), ("firmware", app)):
        if b[0] != 0xE9 or int.from_bytes(b[12:14], "little") != CHIP_ID[chip]:
            bad.append("no %s for %s at its place" % (what, chip))
    if app[BOARD_MARK_AT:BOARD_MARK_AT + 32].split(b"\0")[:2] != [b"S3T-BRD", name.encode()]:
        bad.append("the firmware is another board's")
    if parts.get("app0", (0, 0))[0] != APP_AT or len(app) > parts.get("app0", (0, 0))[1]:
        bad.append("the firmware does not fit its partition: %s" % parts)
    if set(image[NVS_AT:OTADATA_AT]) != {0xFF}:
        bad.append("the settings' area is not empty")
    at, size = parts.get("spiffs", (0, 0))
    if size != len(filesystem) or at < APP_AT + len(app):
        bad.append("the filesystem has %d bytes, its partition %d" % (len(filesystem), size))
    if re.search(rb"[A-Za-z]:[/\\]+Users[/\\]", image):
        bad.append("a path of this PC is in it")
    return bad, at


def make_page(version):
    """The page itself. The manuals take their picture of it from here too (make_screens.py)."""
    cards = ""
    for de, en, group in BOARDS:
        cards += "<h3>%s</h3><div class=\"boards\">" % (
            de if de == en else '<span class="de">%s</span><span class="en">%s</span>' % (de, en))
        for name, env, chip, usb, title, note_de, note_en in group:
            cards += ('<label class="b"><input type="radio" name="board" value="%s" data-usb="%s"><b>%s</b>'
                      '<span class="de">%s</span><span class="en">%s</span></label>'
                      % (name, usb, html.escape(title), html.escape(note_de), html.escape(note_en)))
        cards += "</div>"
    page = read(os.path.join(HERE, "page.html")).decode("utf-8")
    sri = {TOOL + f: "sha256-" + h for f, h in TOOL_FILES.items()}
    for key, value in {"IMPORTMAP": json.dumps({"integrity": sri}), "TOOL_SRI": sri[TOOL + "install-button.js"], "TOOL": TOOL,
                       "TOOL_VERSION": TOOL_VERSION, "VERSION": version, "BOARDS": cards, "REPO": REPO,
                       "README_DE": REPO + "/blob/main/README.md", "README_EN": REPO + "/blob/main/README.en.md"}.items():
        page = page.replace("@@%s@@" % key, value)
    if "@@" in page:
        sys.exit("a placeholder is left: " + page[page.index("@@"):][:30])
    return page


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    out = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, ".pio", "web_install"))
    if os.path.isdir(out) and os.listdir(out) and not os.path.isfile(os.path.join(out, "manifest_rgb800.json")):
        sys.exit("%s holds something else; nothing written" % out)
    z = zipfile.ZipFile(sys.argv[1])
    filesystem = z.read("littlefs.bin")
    versions, images, faults = set(), {}, 0
    for _, _, group in BOARDS:
        for name, env, chip, *_ in group:
            release = z.read(name + "/firmware.bin")
            image = read(os.path.join(ROOT, ".pio", "build", env, "firmware.factory.bin"))
            found = {v.decode() for v in re.findall(rb"\d+\.\d+(?:\.\d+)? \([0-9a-f]{7}\+?\)", release)}
            versions |= found
            bad, at = check(name, chip, image, release, filesystem)
            faults += len(bad)
            print("%-13s %s  %8d B at 0x0, filesystem at 0x%x  %s" % (name, chip, len(image), at, "; ".join(bad) or "ok"))
            images[name] = (image, chip, at)
    if len(versions) != 1 or "+" in "".join(versions):
        faults += 1
        print("not one released version:", sorted(versions))
    if faults:
        sys.exit("%d faults, nothing written" % faults)

    version = versions.pop()
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(os.path.join(out, "img"))
    os.makedirs(os.path.join(out, "fw"))
    tag = re.sub(r"[^0-9a-z.]+", "_", version).strip("_")       # in the names, so that no cache mixes two versions
    with open(os.path.join(out, "fw", "littlefs_%s.bin" % tag), "wb") as f:
        f.write(filesystem)
    for name, (image, chip, at) in images.items():
        with open(os.path.join(out, "fw", "%s_%s.bin" % (name, tag)), "wb") as f:
            f.write(image)
        manifest = {"name": "Weatherdisplay for ESP32", "version": version,
                    "new_install_improv_wait_time": 0,          # the firmware has its own WiFi set-up, no Improv
                    "builds": [{"chipFamily": chip, "parts": [{"path": "fw/%s_%s.bin" % (name, tag), "offset": 0},
                                                              {"path": "fw/littlefs_%s.bin" % tag, "offset": at}]}]}
        with open(os.path.join(out, "manifest_%s.json" % name), "w", encoding="utf-8", newline="\n") as f:
            json.dump(manifest, f, indent=1)
    shutil.copy(os.path.join(ROOT, "docs", "images", "de", "weather.png"), os.path.join(out, "img", "weather_de.png"))
    shutil.copy(os.path.join(ROOT, "docs", "images", "weather.png"), os.path.join(out, "img", "weather_en.png"))
    for name in z.namelist():                                   # the page hands out the same programs as the zip
        if "LICENSE" in name:
            os.makedirs(os.path.dirname(os.path.join(out, name)), exist_ok=True)
            with open(os.path.join(out, name), "wb") as f:
                f.write(z.read(name))
    with open(os.path.join(out, ".gitattributes"), "w", newline="\n") as f:
        f.write("* -text\n")                                    # git takes the P4's images for text and would change line ends
    open(os.path.join(out, ".nojekyll"), "w").close()           # GitHub Pages: files as they are

    with open(os.path.join(out, "index.html"), "w", encoding="utf-8", newline="\n") as f:
        f.write(make_page(version))
    files = [os.path.join(d, f) for d, _, names in os.walk(out) for f in names]
    print("version %s: %d files, %.1f MB in %s" % (version, len(files), sum(map(os.path.getsize, files)) / 1e6, out))


if __name__ == "__main__":
    main()

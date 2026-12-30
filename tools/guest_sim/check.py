"""Checks the guests of the sky that are files, on the PC:

    python check.py                 everything, about a minute
    python check.py gulls owl       only that these two look the same in both players

1. Two players read these files: src/guest_file.cpp in the display and player.js in the browser. Each
   file of data/guests and guests is played by both with the same random numbers, in the size of the 800 x 480
   and of the CrowPanel P4, and every shape is compared.
2. Files that are wrong, odd or damaged by chance (check.js) go through both. They must say the same,
   yes or no, and nothing may crash.
3. The guest store (src/guest_store.cpp): load, replace, switch off, delete, and keep the own files
   while the filesystem is replaced.
4. The collection (guests/): its files keep the rules of guests/README.md, and the display takes each.
   The rules alone, without a compiler: python gallery.py --check

Needs what docs/manual_tools/screens/lv_host.py needs - g++ and one build of the firmware for its
libraries - and Edge or Chrome."""
import base64
import concurrent.futures
import datetime
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
FILES = os.path.join(ROOT, "data", "guests")
COLLECTION = os.path.join(ROOT, "guests")  # not shipped; four of them are printed in the appendix of the manuals
sys.path.insert(0, os.path.join(ROOT, "docs", "manual_tools", "screens"))
import lv_host  # noqa: E402

K = {"DSI1024": 1.25, "RGB800": 1}         # pixels for one of the page of 800 x 480
SEEDS, PICTURES = 6, 24
wrong = []


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def test_program(panel, tmp):
    """docs/manual_tools/screens/guest_test.cpp with the firmware's code, for one panel."""
    js = glob.glob(os.path.join(ROOT, ".pio", "libdeps", "*", "ArduinoJson", "src"))[0]
    sgp = os.path.join(ROOT, "lib", "Sgp4", "src")
    sgps = [os.path.join(sgp, f) for f in sorted(os.listdir(sgp)) if f.endswith(".cpp")]
    d = os.path.join(tmp, panel)
    os.makedirs(d)
    exe, env = lv_host.build("guest_test", lv_host.WX_SOURCES, panel, d, "host",
                             ["-DAURORA_HOST_TEST", "-DNINA_HOST_TEST", "-D_GLIBCXX_ASSERTIONS", "-I" + js, "-I" + sgp, *sgps])

    def run(*a, **k):
        r = subprocess.run([exe, *map(str, a)], env=env, capture_output=True, text=True, encoding="utf-8", errors="replace", **k)
        return r.stdout, r.returncode
    run.exe, run.env = exe, env
    return run


def browser():
    for p in (r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe", r"C:\Program Files\Google\Chrome\Application\chrome.exe",
              shutil.which("msedge"), shutil.which("google-chrome"), shutil.which("chromium")):
        if p and os.path.exists(p):
            return p
    raise SystemExit("neither Edge nor Chrome found")


def ask_browser(tmp, name, job, size=("520", "236")):
    """The answer of check.js. The page's text goes through a file: the browser's children would hold
    a pipe open. One that hangs is stopped and started again."""
    page = os.path.join(tmp, name + ".html")
    with open(page, "w", encoding="utf-8") as f:
        f.write("<!DOCTYPE html><meta charset=utf-8><body></body><script>const PW=%s,PH=%s,JOB=%s;</script><script>%s</script><script>%s</script>"
                % (*size, json.dumps(job, ensure_ascii=False).replace("</", "<\\/"), read(os.path.join(HERE, "player.js")), read(os.path.join(HERE, "check.js"))))
    for n in range(3):
        out = os.path.join(tmp, "%s_%d.txt" % (name, n))
        with open(out, "wb") as o:
            p = subprocess.Popen([browser(), "--headless=new", "--disable-gpu", "--no-first-run", "--user-data-dir=" + os.path.join(tmp, "%s_%d" % (name, n)),
                                  "--dump-dom", "file:///" + page.replace("\\", "/")], stdout=o, stderr=subprocess.DEVNULL)
            try:
                p.wait(40)
            except subprocess.TimeoutExpired:
                if os.name == "nt":
                    subprocess.run(["taskkill", "/PID", str(p.pid), "/T", "/F"], capture_output=True)
                else:
                    p.kill()
                continue
        body = read(out).partition("<body>")[2].partition("</body>")[0]
        if body:
            return json.loads(base64.b64decode(body))
    return "ERROR the browser does not answer"


# ------------------------------------------------------------------ 1. the two players
def well_inside(shapes, w, h):
    """Without those that end a tenth of a pixel from the edge: one of the players may leave them out."""
    o = []
    for s in shapes:
        q, r = s[5], 0
        if s[0] == 1:
            q, r = q[:4], q[4] + 16
        elif s[0] > 1:
            q, r = q[:2], q[2]
        x, y = q[::2], q[1::2]
        if max(x) + r > 1.7 and max(y) + r > 1.7 and min(x) - r < w - 1.7 and min(y) - r < h - 1.7:
            o.append(s)
    return o


def apart(p, q):
    """How far two shapes are apart, in pixels. An area is the same one with its corners the other way round: a
    body that flies at exactly 180 degrees has a side by the last bit of sin(), which float and double round apart."""
    q = [min(max(v, -30400), 30400) for v in q]
    back = [v for i in range(len(q) - 2, -1, -2) for v in q[i:i + 2]]
    return min(max(abs(a - b) for a, b in zip(p, o)) for o in (q, back)) / 16


def compare(tmp, run, panel, name):
    size = run("size")[0].split()
    w, h = (float(v) * K[panel] * 16 for v in size)
    path = os.path.join(FILES, name + ".json")
    if not os.path.exists(path):
        path = os.path.join(COLLECTION, name + ".json")
    there = ask_browser(tmp, "%s_%s" % (panel, name), dict(what="shapes", text=read(path), seeds=SEEDS, pictures=PICTURES, K=K[panel]), size)
    if isinstance(there, str):
        return name, there, True
    shapes, most, bad = 0, [0, 0, 0], []
    for k in range(SEEDS):
        text, code = run("shapes", path, k, PICTURES)
        if code or not text.startswith("{"):
            return name, "%s (code %d)" % (text.strip(), code), True
        here = json.loads(text)
        if here["T"] != there[k]["T"]:
            bad.append("visit %d lasts %d s, in the browser %d" % (k, here["T"], there[k]["T"]))
            continue
        for n, (a, b) in enumerate(zip(here["P"], there[k]["P"])):
            shapes += len(a)
            if len(a) != len(b):
                a, b = well_inside(a, w, h), well_inside(b, w, h)
            if len(a) != len(b):
                bad.append("visit %d picture %d: %d shapes, in the browser %d" % (k, n, len(a), len(b)))
                continue
            for s, (u, v) in enumerate(zip(a, b)):
                if u[0] != v[0] or len(u[5]) != len(v[5]):
                    bad.append("visit %d picture %d shape %d: another kind or number of points" % (k, n, s))
                    break
                d = [apart(u[5], v[5]),
                     max(abs(p - min(max(q, 0), 255)) for x, y in ((u[3], v[3]), (u[4], v[4])) for p, q in zip(x, y)),
                     max(abs(u[1] - v[1]), abs(u[2] - v[2]))]
                if d[0] > .15 or d[1] > 1.2 or d[2] > 1.2:
                    bad.append("visit %d picture %d shape %d: %.2f px, colour %.1f, alpha %.1f of 255" % (k, n, s, *d))
                most = [max(p, q) for p, q in zip(most, d)]
    # a shape seen exactly from its edge may show either side: allowed in one picture of a hundred
    few = len({b.split(" shape")[0] for b in bad}) <= SEEDS * PICTURES // 100
    text = "%6d shapes, at most %.3f px, colour %.1f, alpha %.1f of 255 apart" % (shapes, *most)
    return name, text + "".join("\n      " + b for b in bad[:6]), bool(bad) and not few


# ------------------------------------------------------------------ 2. bad files
def bad_files(tmp, run, part):
    texts = [read(f) for f in sorted(glob.glob(os.path.join(FILES, "*.json")))]
    tried = ask_browser(tmp, "bad%d" % part, dict(what="damaged" if part else "bad", part=part, texts=texts))
    if isinstance(tried, str):
        return [tried], True
    d = os.path.join(tmp, "files%d" % part)
    os.makedirs(d)
    for i, t in enumerate(tried):
        with open(os.path.join(d, "%04d" % i), "wb") as f:
            f.write(t[1].encode("utf-8", "replace"))
    out = []
    for a in range(0, len(tried), 250):
        text, code = run("read", *("%04d" % i for i in range(a, min(a + 250, len(tried)))), cwd=d)
        out += text.splitlines()
        if code or len(out) != min(a + 250, len(tried)):
            return ["CRASH (code %d) at: %s" % (code, tried[len(out)][0])], True
    lines, bad = [], False
    for l, (name, _, ok, message) in zip(out, tried):
        same = l.startswith("ok") == ok and not message.startswith("NOT A")
        bad |= not same or (not part and ok != name.startswith("odd"))
        if same and not part and ok != name.startswith("odd"):
            lines.append("%s: %s" % (name, l))
        if not same:
            lines.append("DIFFERENT %s: display \"%s\", browser \"%s\"" % (name, l, message or "ok"))
    return ["%d files, %d taken, %d refused by both" % (len(tried), sum(t[2] for t in tried), sum(not t[2] for t in tried))] + lines[:20], bad


# ------------------------------------------------------------------ 3. the store
# Easter Sundays, the earliest and the latest there can be among them
EASTER = {2008: (3, 23), 2024: (3, 31), 2025: (4, 20), 2026: (4, 5), 2027: (3, 28), 2028: (4, 16), 2030: (4, 21), 2038: (4, 25), 2049: (4, 18), 2076: (4, 19), 2285: (3, 22)}


class Store:
    def __init__(self, run, own, image=FILES):
        self.p = subprocess.Popen([run.exe, "store"], env=dict(run.env, HOST_PLUGINS=own, HOST_GUESTS=image), stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, encoding="utf-8")

    def __call__(self, cmd):
        self.p.stdin.write(cmd + "\n")
        self.p.stdin.flush()
        while True:
            l = self.p.stdout.readline()
            if not l:
                raise SystemExit("the guest store crashed at: " + cmd)
            if l[0] == "{":                # the rest is the log
                return json.loads(l)

    def list(self):
        return {g["id"]: g for g in self("list")["list"]}

    def end(self):
        self.p.stdin.close()
        return self.p.wait() == 0


def store_tests(tmp, run):
    said = []

    def ok(name, cond, got=""):
        said.append((name, bool(cond), got))

    def write(path, o):
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(o if isinstance(o, str) else json.dumps(o))
        return path

    def empty(path):
        shutil.rmtree(path, ignore_errors=True)
        os.makedirs(path)
    own, image, t = (os.path.join(tmp, n) for n in ("own", "image", "t"))
    for d in (own, image, t):
        empty(d)
    names = sorted(f[:-5] for f in os.listdir(FILES))
    all_ = len(names) + 4
    gull = json.loads(read(os.path.join(FILES, "gulls.json")))
    x = os.path.join(t, "x.json")

    s = Store(run, own)
    l = s("list")
    ok("all in the list at once, the files unread", len(l["list"]) == all_ and l["unread"] == len(names) and l["shipped"], l["unread"])
    s("poll 90")
    l = s("list")
    ok("all read, none with an error", not l["unread"] and not any(g["error"] for g in l["list"]), l)
    a = s.list()["gulls"]["name"]
    s("lang en")
    ok("names in both languages", (a, s.list()["gulls"]["name"]) == (gull["name"]["de"], gull["name"]["en"]))
    s("lang de")
    s("sky 33 13.5 2 1 1 2026 7 21")
    g = s.list()
    ok("a hot day: camels may come, the owl not", not g["camels"]["when"] and g["owl"]["when"], g["camels"])
    may = {}                               # drawn alone: the list's words go by today's date
    for n in names:
        s("on " + n)
        s("off_all " + n)
        for sky, light in ((2, -1), (4, -1), (8, 1), (8, -1), (16, 1), (16, -1), (32, 1), (32, -1), (0, 1)):                 # GW_*
            s("sky 12 13.5 3 %d %d 2026 5 21" % (sky, light))
            may.setdefault((sky, light), []).extend([n] if s("draw nobody")["ok"] else [])
    for n in names:
        s("on " + n)
    want = {(8, 1): "dolphin ducks frog gulls helicopter raincoat ship submarine", (8, -1): "dolphin hedgehog helicopter ship submarine", (16, 1): "snowman snowplough",
            (16, -1): "snowman snowplough", (32, 1): "deer ghost-ship", (32, -1): "ghost-ship", (0, 1): ""}
    ok("the raccoon: below a grey night sky, not below a cloudy one", "raccoon" in may[4, -1] and "raccoon" not in may[2, -1], may)
    ok("rain, snow, fog, thunderstorm: only those that belong there", all(may[k] == v.split() for k, v in want.items()), may)
    s("add " + write(x, dict(gull, id="wet", when={"sky": ["rain", "overcast"], "rain": [2, 10]})))
    rain = [(s("sky 12 13.5 3 %d 1 2026 5 21 %s" % (sky, mm)), s.list()["wet"]["when"])[1] for sky, mm in ((8, 0.4), (8, 2), (8, 10), (8, 14.5), (4, 0), (2, 0))]
    ok("only in rain of some strength, and that counts only while it rains",
       rain[:4] == ["Regen 0,4 mm/h, nötig ab 2 mm/h", "", "", "Regen 14,5 mm/h, erlaubt bis 10 mm/h"] and not rain[4] and rain[5], rain)
    s("del wet")
    ark = [(s("sky 12 13.5 3 8 1 2026 5 21 %s" % mm), s.list()["ark"]["when"])[1] for mm in (7.5, 8, 20)]
    ok("the ark: only in a downpour", ark[0] and ark[1:] == ["", ""], ark)
    s("sky 33 13.5 2 1 1 2026 7 21")
    days = [(int(s("easter %d %d %d" % (d.year, d.month, d.day))["error"]), n) for y, e in EASTER.items() for n in (-60, -48, -2, 0, 1, 50)
            for d in [datetime.date(y, *e) + datetime.timedelta(n)]]
    ok("Easter Sunday and the days around it", all(a == b for a, b in days), days)
    s("off_all easter-bunny")
    rabbit = [bool(s("sky 14 11 2 1 1 2027 %s" % d) and s("draw nobody")["ok"]) for d in ("3 26", "3 27", "3 28", "3 29", "3 30")]
    for n in names:
        s("on " + n)
    ok("the Easter bunny: Saturday to Monday", rabbit == [False, True, True, True, False], rabbit)
    hours = []
    for lang in ("de", "en"):
        s("lang " + lang)
        hours += [s("hours " + h)["error"] for h in ("17.5 10 1 12", "22 4.25 -1 12", "10 17 1 9", "17.5 10 1 9.9")]
    s("lang de")
    ok("the hours in words", hours == ["nur bis 10 und ab 17:30 Uhr", "nur von 22 bis 4:15 Uhr", "nur von 10 bis 17 Uhr", "",
                                       "only until 10 and from 17:30 on", "only from 22 to 4:15 h", "only from 10 to 17 h", ""], hours)
    s("sky 33 13.5 2 1 1 2026 7 21")
    r = s("draw camels")
    ok("one is drawn, not the last one", r["ok"] and r["id"] not in ("", "camels"), r)
    r = s("add " + os.path.join(FILES, "gulls.json"))
    ok("a shipped file again: nothing is kept", r["ok"] and not os.listdir(own), r)
    write(os.path.join(t, "mine.json"), dict(gull, name={"de": "Meine \"x\"", "en": "Mine"}))
    r = s("add " + os.path.join(t, "mine.json"))
    g = s.list()
    ok("an own one takes the place of the shipped", r["ok"] and g["gulls"]["from"] == "own" and g["gulls"]["hides"] and len(g) == all_, r)
    ok("... byte for byte", read(os.path.join(own, "gulls.json")) == read(os.path.join(t, "mine.json")))
    r = s("add " + write(x, dict(gull, id="new-one")))
    ok("a new one", r["ok"] and "new-one" in s.list(), r)
    for name, o in (("an id of the firmware", dict(gull, id="iss")), ("an id with a path", dict(gull, id="../x")), ("broken JSON", '{"format":1,'), ("an empty file", "")):
        r = s("add " + write(x, o))
        ok(name + " is refused", not r["ok"] and r["error"] and len(os.listdir(own)) == 2, r)
    ok("off", s("off new-one")["ok"] and not s.list()["new-one"]["on"])
    r = s("add " + write(x, dict(gull, id="new-one", note="2")))
    ok("... also after it is loaded again", r["ok"] and not s.list()["new-one"]["on"], r)
    s("on new-one")
    ok("a shipped one and an unknown one cannot be deleted", not s("del camels")["ok"] and not s("del nobody")["ok"])
    s("show new-one")
    s("poll 1")
    r = s("get")
    ok("shown on request", r["ok"] and (r["id"], r["error"]) == ("new-one", "show"), r)
    s("ask owl")
    s("poll 1")
    s("wait 130")
    s("poll 1")
    ok("forgotten if nobody fetches it", not s("get")["ok"])
    s("hold")                              # a new filesystem: /plugins is gone
    empty(own)
    s("putback")
    s("poll 90")
    ok("the own ones are back after a new filesystem", sorted(os.listdir(own)) == ["gulls.json", "new-one.json"] and s.list()["gulls"]["from"] == "own", os.listdir(own))
    r = s("del gulls")
    g = s.list()["gulls"]
    ok("deleted: the shipped one is back", r["ok"] and g["from"] == "image" and not g["hides"], g)
    r = [s("add " + write(x, dict(gull, id="g%d" % i))) for i in range(33)]
    l = s("list")
    ok("no more than there is room for", not r[-1]["ok"] and l["own"] <= l["own_max"] and l["kb"] <= l["kb_max"], r[-1])
    ok("ends well", s.end())

    empty(own)                             # files that got there some other way
    for n, o in (("broken", '{"format":1}'), ("wrong", dict(gull, id="other")), ("large", " " * 17000), ("empty", ""), ("n" * 30, gull)):
        write(os.path.join(own, n + ".json"), o)
    s = Store(run, own)
    s("poll 90")
    g = s.list()
    ok("damaged files are listed with their error", all(g[n]["error"] for n in ("broken", "wrong", "large", "empty")) and len(g) == all_ + 4, len(g))
    ok("... cannot be shown but deleted", not s("show broken")["ok"] and s("del broken")["ok"])
    s.end()

    empty(own)
    s = Store(run, own, image)             # an image from before there were such files
    s("poll 5")
    l = s("list")
    ok("an image without guests", len(l["list"]) == 4 and not l["shipped"], len(l["list"]))
    some, room = [], 160 * 1024            # GUESTS_OWN_KB; fewer than GUESTS_OWN
    for n in names:
        room -= os.path.getsize(os.path.join(FILES, n + ".json"))
        if room < 0:
            break
        some.append(n)
    ok("... as many as there is room for, loaded one by one", all(s("add " + os.path.join(FILES, n + ".json"))["ok"] for n in some), len(some))
    ok("... and not one more", not s("add " + os.path.join(FILES, names[len(some)] + ".json"))["ok"])
    s("hold")
    empty(own)
    for n in names:
        shutil.copy(os.path.join(FILES, n + ".json"), image)
    s("putback")
    s("poll 90")
    l = s("list")
    ok("... and not kept twice once the image has them", l["own"] == 0 and len(l["list"]) == all_ and not os.listdir(own), l["own"])
    ok("ends well", s.end())
    return said


# ------------------------------------------------------------------ 4. the collection
def built_in():
    """The ids of the guests that are part of the firmware."""
    return set(re.findall(r'^  \{ "([a-z0-9-]+)", ', read(os.path.join(ROOT, "src", "guest_store.cpp")), re.M))


def collection(tmp):
    """What the rules of guests/README.md ask of a file, as far as a program can tell: [(file, what is wrong)]."""
    files = sorted(f for f in os.listdir(COLLECTION) if f != "pictures" and not f.endswith(".md"))
    taken = {f[:-5] for f in os.listdir(FILES)} | built_in()
    said, texts = [], []
    for f in files:
        with open(os.path.join(COLLECTION, f), "rb") as b:
            raw = b.read()
        text = raw.decode("utf-8", "replace")
        if not f.endswith(".json"):
            said.append((f, "is not a guest file (.json)"))
            continue
        if "\ufffd" in text:
            said.append((f, "is not UTF-8"))
        try:
            o = json.loads(text)
        except ValueError as e:
            said.append((f, "is not JSON: %s" % e))
            continue
        texts.append((f, text))
        ident, name = (o.get("id"), o.get("name")) if isinstance(o, dict) else (None, None)
        if ident != f[:-5]:
            said.append((f, "its name has to be its id: %s.json" % ident))
        if ident in taken:
            said.append((f, "the display brings a guest %s with it; choose another id" % ident))
        if not isinstance(name, dict) or not all(isinstance(name.get(l), str) and name[l].strip() for l in ("de", "en")):
            said.append((f, "needs a name in German and in English"))
    tried = ask_browser(tmp, "collection", dict(what="take", texts=[t for _, t in texts])) if texts else []
    if isinstance(tried, str):
        return files, said + [("the browser", tried)]
    return files, said + [(f, t[3]) for (f, _), t in zip(texts, tried) if not t[2]]


def collection_tests(tmp, run):
    files, said = collection(tmp)
    own = os.path.join(tmp, "own_collection")
    os.makedirs(own)
    s = Store(run, own)
    for f in files:                        # one after the other: there may be more than there is room for
        r = s("add " + os.path.join(COLLECTION, f))
        if not r["ok"]:
            said.append((f, "the display does not take it: %s" % r["error"]))
        elif not s("del " + f[:-5])["ok"]:
            said.append((f, "cannot be deleted from the display"))
    if not s.end():
        said.append(("the store", "does not end well"))
    return files, said


def main():
    names = sys.argv[1:] or [f[:-5] for d in (FILES, COLLECTION) for f in sorted(os.listdir(d)) if f.endswith(".json")]
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp, concurrent.futures.ThreadPoolExecutor(12) as ex:
        for p in K:
            lv_host.library(p)
        run = dict(zip(K, ex.map(lambda p: test_program(p, tmp), K)))
        everything = not sys.argv[1:]          # all of it at the same time, said one after the other
        store = ex.submit(store_tests, tmp, run["DSI1024"]) if everything else None
        coll = ex.submit(collection_tests, tmp, run["DSI1024"]) if everything else None
        files = ex.map(lambda n: bad_files(tmp, run["RGB800"], n), range(5)) if everything else ()
        players = {p: ex.map(lambda n, p=p: compare(tmp, run[p], p, n), names) for p in K}
        for panel in K:
            print("the two players, %s:" % panel)
            for name, text, bad in players[panel]:
                print("  %s %-10s %s" % ("WRONG" if bad else "ok   ", name, text), flush=True)
                if bad:
                    wrong.append(name)
        if everything:
            print("wrong, odd and damaged files:")
            for lines, bad in files:
                print("  %s %s" % ("WRONG" if bad else "ok   ", "\n        ".join(lines)), flush=True)
                if bad:
                    wrong.append("bad files")
            print("the store:")
            for name, good, got in store.result():
                print("  %s %s%s" % ("ok   " if good else "WRONG", name, "" if good else ": %s" % (got,)))
                if not good:
                    wrong.append(name)
            print("the collection:")
            files, said = coll.result()
            print("  %s %d files" % ("WRONG" if said else "ok   ", len(files)) + "".join("\n        %s: %s" % s for s in said))
            wrong.extend(f for f, _ in said)
    print("%d wrong" % len(wrong))
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main())

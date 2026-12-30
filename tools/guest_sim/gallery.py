"""The collection of guests in guests/: checks its files, takes a picture of each and writes the lists into
guests/README.md (German) and guests/README.en.md, between the two gallery marks.

    python gallery.py                 everything
    python gallery.py luftballon      the picture of this one anew, all others stay; the lists too
    python gallery.py --check         only whether the files keep the rules; changes nothing

The picture shows the guest in the simulation (build.py) as on the CrowPanel P4: the first sky that suits it, and of
three visits the moment when most of it is to be seen. A small guest is shown twice as large. Where another
moment is nicer, or a guest brings water or a meadow as wide as the sky, MOMENT says what to show. A picture
that would look the same is left as it is.

--check needs Pillow and Edge or Chrome, the pictures also what build.py needs: g++, and one build of the firmware."""
import base64
import html
import http.server
import io
import json
import os
import subprocess
import sys
import tempfile
import threading

from PIL import Image, ImageChops, ImageStat

import build
import check

FOLDER = check.COLLECTION
PICTURES = os.path.join(FOLDER, "pictures")
# id: (visit 1 to 3, seconds after it came[, the middle of the picture in the sky of 520 x 236])
MOMENT = {
    "ark": (3, 9, (108, 176)),
    "counting-sheep": (2, 9.9, (60, 176)),
    "cow": (2, 12.3, (72, 62)),
    "dolphin": (1, 14.8),
    "fish-roll": (3, 17.4, (96, 176)),
    "ice-fishing": (1, 12.7, (92, 176)),
    "woolly-jumpers": (2, 10.8, (100, 176)),
}
MARKS = "<!-- gallery: made by tools/guest_sim/gallery.py -->", "<!-- end of the gallery -->"

# In the page of the simulation: for every file the sky, the moment, the picture and where the guest is in it.
SCRIPT = r"""
(async()=>{const out=[],K=DEV.P.K,W=DEV.P.W,H=DEV.P.H;S.dev="P";
const seeded=q=>()=>(q=q*16807%2147483647)/2147483647;
const near=(v,q)=>q?Math.min(Math.max(v,q[0]??-99),q[1]??99):v;
function place(w){const e=w.easter,days=[null];
  if(w.dates)days.push(w.dates[0].slice(0,5));if(w.months)days.push(String(w.months[0]).padStart(2,"0")+"-15");
  if(e){const[m,d]=Guests.easter(YEAR);days.push(new Date(Date.UTC(YEAR,m-1,d+Math.min(Math.max(0,e[0]),e[1]))).toISOString().slice(5,10));}
  const skies=["clear","clearnight","clouds","cloudynight"];for(const k in SKY)if(!skies.includes(k))skies.push(k);
  for(const change of[false,true])for(const k of skies)for(const day of days){const c=cond(k,false,day??undefined);
    if(change){c.temp=near(c.temp,w.temp);c.wind=near(c.wind,w.wind);if(w.hours)c.hour=w.hours[0];}
    if(!Guests.why(w,c).length)return{k,c,day:day??WX[k][4]};}
  return null;}
for(const{text,moment}of COLLECTION){const r={};out.push(r);try{
  const p=addFile(text),k=kid(p),at=place(p.file.when);if(!at)throw new Error("no sky of the simulation suits it");
  rnd=seeded(5);Math.random=seeded(9);setSky(at.k);S.temp=at.c.temp;S.wind=at.c.wind;S.hour=at.c.hour;S.date=at.day;await apply();busy=true;
  const start=n=>{rnd=seeded(n);for(let i=0;i<9;i++)rnd();show(k);},V=[1,7920,15839];
  const look=()=>{lg.setTransform(1,0,0,1,0,0);lg.clearRect(0,0,W,H);guest.draw(lg,1,K);const g=lg.getImageData(0,0,W,H).data;
    let ink=0,b=[W,H,0,0];for(let i=3,j=0;i<g.length;i+=4,j++){const v=g[i]*L.m[j*4+1];if(!v)continue;ink+=v;if(v>6000){const x=j%W,y=(j-x)/W;b=[Math.min(b[0],x),Math.min(b[1],y),Math.max(b[2],x),Math.max(b[3],y)];}}
    return{ink,b};};
  let best=null;const visits=moment?[moment[0]]:[1,2,3];
  for(const v of visits){start(V[v-1]);let T=0;while(T<300&&!guest.run.ends(T))T++;
    for(let i=0;i<(moment?1:90);i++){guest.t=moment?moment[1]:T*(i+.5)/90;const l=look(),score=l.ink*(1-.15*Math.abs(guest.t/T-.5));if(l.ink&&(!best||score>best.score))best={score,b:l.b,t:guest.t,v};}}
  if(!best)throw new Error("nothing of it is to be seen");
  start(V[best.v-1]);guest.t=best.t;render(0);Object.assign(r,{sky:at.k,t:best.t,v:best.v,b:best.b,url:$("cv").toDataURL()});
}catch(e){r.error=e.message;}}
await fetch("/done",{method:"POST",body:JSON.stringify(out)});})();
"""


def ask(files):
    """What SCRIPT finds out about these files; the page goes to a headless browser and its answer comes back by HTTP."""
    page = build.make([], ("P",))
    end = "</script></body></html>"
    if page.count(end) != 1:
        raise SystemExit("page.html: its end is not as expected")
    job = json.dumps([dict(text=t, moment=MOMENT.get(i)) for i, t in files], ensure_ascii=False).replace("<", "\\u003c")
    start = 'edit(PLUG.find(p=>p.file.id==="camels")||PLUG[0]);'
    if page.count(start) != 1:
        raise SystemExit("page.html: its start is not as expected")
    page = page.replace(start, "").replace(end, "const COLLECTION=%s;%s%s" % (job, SCRIPT, end)).encode("utf-8")
    done, answer = threading.Event(), []

    class H(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            self.send_response(200 if self.path == "/" else 404)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write(page if self.path == "/" else b"")

        def do_POST(self):
            answer.append(json.loads(self.rfile.read(int(self.headers["Content-Length"]))))
            self.send_response(204)
            self.end_headers()
            done.set()

        def log_message(self, *a):
            pass

    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        p = subprocess.Popen([check.browser(), "--headless=new", "--disable-gpu", "--no-first-run", "--user-data-dir=" + tmp,
                              "http://127.0.0.1:%d/#test" % srv.server_address[1]], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            if not done.wait(60 + 3 * len(files)):
                raise SystemExit("the browser does not answer")
        finally:
            p.kill()
            p.wait()
            srv.shutdown()
    return answer[0]


def cut(im, box, middle=None):
    """The quarter of the sky around the guest if it fits in there, twice as large; otherwise the whole sky."""
    w, h = im.width // 2, im.height // 2
    if middle:
        box = [round(v * im.height / 236) for v in middle] * 2
    if box[2] - box[0] > w - 24 or box[3] - box[1] > h - 16:
        return im
    x = min(max((box[0] + box[2] - w) // 2, 0), im.width - w)
    y = min(max((box[1] + box[3] - h) // 2, 0), im.height - h)
    return im.crop((x, y, x + w, y + h)).resize((2 * w, 2 * h), Image.LANCZOS)


def keep(path, im):
    """Writes the picture if there is none yet or it has changed."""
    new = io.BytesIO()
    im.save(new, "WEBP", quality=86, method=6)
    if os.path.exists(path):
        old, im = Image.open(path).convert("RGB"), Image.open(new).convert("RGB")
        if old.size == im.size and max(ImageStat.Stat(ImageChops.difference(old, im)).mean) < 1:
            return False
    with open(path, "wb") as f:
        f.write(new.getvalue())
    return True


# ------------------------------------------------------------------ the lists
WORDS = {
    "de": dict(sky=dict(clear="klar", clouds="wolkig", overcast="bedeckt", rain="Regen", snow="Schnee", fog="Nebel"), dry="trocken", any=" oder ",
               day="am Tag", night="in der Nacht", least="ab %s", most="bis %s", to="%s bis %s", temp=" °C", wind="Wind %s Bft", rain="Regen %s", hours="%s Uhr",
               easter="Ostern (Tag %s, 0 = Ostersonntag)", on="%s", comma=",",
               months="Januar Februar März April Mai Juni Juli August September Oktober November Dezember".split(), date=lambda d, m: "%d. %s" % (d, m)),
    "en": dict(sky=dict(clear="clear", clouds="cloudy", overcast="overcast", rain="rain", snow="snow", fog="fog"), dry="dry", any=" or ",
               day="by day", night="by night", least="from %s", most="up to %s", to="%s to %s", temp=" °C", wind="wind force %s", rain="rain %s", hours="%s h",
               easter="Easter (day %s, 0 = Easter Sunday)", on="%s", comma=".",
               months="January February March April May June July August September October November December".split(), date=lambda d, m: "%d %s" % (d, m)),
}


def conditions(when, lang):
    """When it comes, in words."""
    w = WORDS[lang]

    def num(v):
        return ("%g" % v).replace(".", w["comma"])

    def span(q, unit="", low=None):
        a, b = q
        if b is None:
            return w["least"] % (num(a) + unit)
        if a is None or a == low:
            return w["most"] % (num(b) + unit)
        return num(a) + unit if a == b else w["to"] % (num(a), num(b) + unit)

    def clock(v):
        m = round(v * 60)
        return "%d:%02d" % divmod(m, 60) if m % 60 else "%d" % (m // 60)

    def day(d):
        return w["date"](int(d[3:5]), w["months"][int(d[:2]) - 1])
    say = [w["any"].join(w["sky"][s] for s in when["sky"]) if "sky" in when else w["dry"]]
    if "light" in when:
        say.append(w[when["light"]])
    if "temp" in when:
        say.append(span(when["temp"], w["temp"]))
    if "wind" in when:
        say.append(w["wind"] % span(when["wind"], low=0))
    if "rain" in when:
        say.append(w["rain"] % span(when["rain"], " mm/h", low=0))
    if "hours" in when:
        say.append(w["hours"] % (w["to"] % tuple(clock(v) for v in when["hours"])))
    if "months" in when:
        say.append(w["to"] % tuple(w["months"][m - 1] for m in when["months"]))
    if "easter" in when:
        say.append(w["easter"] % (w["to"] % tuple(when["easter"])))
    if "dates" in when:
        say.append(", ".join(w["to"] % tuple(day(x) for x in d.split("..")) if ".." in d else day(d) for d in when["dates"]))
    return " · ".join(say)


def words(text):
    """A text out of a file, for a page: nothing in it is a tag or a link."""
    return "".join("&#%d;" % ord(c) if c in "|[]()*_`\\~:@#" else c for c in html.escape(" ".join(str(text).split())))


def gallery(guests, lang):
    rows = ["| | |", "|---|---|"]
    for o in sorted(guests, key=lambda o: o["name"][lang].lower()):
        i = o["id"]
        size = ("%.1f" % (os.path.getsize(os.path.join(FOLDER, i + ".json")) / 1000)).replace(".", WORDS[lang]["comma"])
        note = o.get("note", "")
        if isinstance(note, dict):              # in both languages, like the name
            note = note.get(lang) or note.get("en") or note.get("de") or ""
        note = "<br>*%s*" % words(note) if str(note).strip() else ""
        rows.append('| <img src="pictures/%s.webp" width="332" alt="%s"> | **%s**<br>%s%s<br>[%s.json](%s.json), %s kB |'
                    % (i, words(o["name"][lang]), words(o["name"][lang]), conditions(o.get("when", {}), lang), note, i, i, size))
    return "\n".join(rows)


def lists(guests):
    for name, lang in (("README.en.md", "en"), ("README.md", "de")):
        path = os.path.join(FOLDER, name)
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read()
        nl = "\r\n" if "\r\n" in text else "\n"
        text = text.replace("\r\n", "\n")
        if text.count(MARKS[0]) != 1 or text.count(MARKS[1]) != 1:
            raise SystemExit("%s: the marks of the gallery are missing" % name)
        a, b = text.index(MARKS[0]) + len(MARKS[0]), text.index(MARKS[1])
        new = "%s\n\n%s\n\n%s" % (text[:a], gallery(guests, lang), text[b:])
        if new != text:
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write(new.replace("\n", nl))
        print("  %s  %s" % ("written" if new != text else "as it is", name))


def main():
    only = [a for a in sys.argv[1:] if a != "--check"]
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        files, said = check.collection(tmp)
    print("%d files in guests/, %d faults" % (len(files), len(said)) + "".join("\n  %s: %s" % s for s in said))
    if said or "--check" in sys.argv:
        return bool(said)
    texts = {f[:-5]: check.read(os.path.join(FOLDER, f)) for f in files}
    if set(only) - set(texts):
        raise SystemExit("not in guests/: " + " ".join(sorted(set(only) - set(texts))))
    os.makedirs(PICTURES, exist_ok=True)
    todo = [(i, t) for i, t in texts.items() if not only or i in only]
    bad = 0
    for (i, _), r in zip(todo, ask(todo)):
        if "error" in r:
            print("  WRONG    %s: %s" % (i, r["error"]))
            bad += 1
            continue
        im = Image.open(io.BytesIO(base64.b64decode(r["url"].partition(",")[2]))).convert("RGB")
        path = os.path.join(PICTURES, i + ".webp")
        print("  %s  %s: sky %s, visit %d after %.1f s, %d kB" % ("written" if keep(path, cut(im, r["b"], *MOMENT.get(i, ())[2:])) else "as it is", i, r["sky"], r["v"], r["t"],
                                                                   os.path.getsize(path) // 1000))
    for f in sorted(os.listdir(PICTURES)):
        if os.path.splitext(f)[0] not in texts:
            print("  note: pictures/%s belongs to no guest" % f)
    lists([json.loads(t) for t in texts.values()])
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())

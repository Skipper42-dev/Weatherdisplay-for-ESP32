"""Generates data/flcity.bin: the city of each airport with scheduled service, for the route
line of the aircraft page. hexdb.io names an airport ("Heathrow Airport"), and the page
wants its city ("London"), as adsbdb.com gives it.

The table is a file in the filesystem image rather than a constant in the firmware: the
builds copy the firmware's code and constants into PSRAM at start (CONFIG_SPIRAM_RODATA),
so as a constant it took its 50 kB of PSRAM as well (49 140 B measured on the 7C).
src/flights.cpp (fl_airport_city()) searches the file where it lies.

Source: OurAirports, airports.csv (public domain),
        https://davidmegginson.github.io/ourairports-data/airports.csv
Kept:   large and medium airports with scheduled service and a four-letter ICAO code.
        "Helsinki (Vantaa)" becomes "Helsinki", and a name too long for the page loses what
        follows its comma.
Changed: OurAirports names the municipality an airport lies in, not the city it is known
        for: Athens was "Spata-Artemida", Milan Malpensa "Ferno". KNOWN_AS gives the
        well-known ones their usual name, in the table's own language ("Munich",
        "Copenhagen"); city() drops counties, suburbs and "Island" where a country's
        entries have them throughout. Everything else stays as OurAirports has it.

The file, all numbers little-endian:
    0       "FLC1"          what it is, and the version of the layout
    4       uint16 n        airports
    6       uint16 size     bytes of the names at the end
    8       uint32 code[n]  the ICAO codes, four characters read as a big-endian number,
                            in ascending order ("EDDH" = 0x45444448)
    8 + 4n  uint16 at[n]    where each airport's city starts in the names
    8 + 6n  the cities, UTF-8, each ended by a NUL; airports of one city share it
Its length is exactly 8 + 6n + size; anything else counts as damaged.

usage: python -I make_airport_cities.py airports.csv ../data/flcity.bin
"""
import csv, re, struct, sys, unicodedata

KINDS = ("large_airport", "medium_airport")
CITY_MAX = 25                                   # what fl_latin1() puts into fl_route_t's 28
NAME_MAX = 47                                   # what fl_airport_city() reads (FL_CITY_READ - 1)

#  "Luton, Luton", "Nice, Alpes-Maritimes", "Toulouse/Blagnac", "Oulu / Oulunsalo"
FIRST_ONLY = ("GB", "FR", "FI")
#  "Gran Canaria Island", "Samos Island"; elsewhere it belongs to the name ("Grand Island")
NO_ISLAND = ("ES", "GR", "PT")

#  ICAO code = the name people know the airport by. Every code has to be in the table.
KNOWN_AS = """
EDAH=Heringsdorf  EDDG=Münster/Osnabrück  EDDP=Leipzig/Halle  EDFH=Frankfurt-Hahn
EDLP=Paderborn  EDSB=Karlsruhe/Baden-Baden  EDVK=Kassel  ETMN=Nordholz  ETNL=Rostock
LOWG=Graz  LSZA=Lugano  EBBR=Brussels  EBLG=Liège  LKMT=Ostrava
EGPH=Edinburgh  EGGW=London  EGMC=London  EGJA=Alderney  EGJB=Guernsey  EGJJ=Jersey
EGNS=Isle of Man  EIKN=Knock  EIKY=Kerry
LFJL=Metz/Nancy  LFLL=Lyon  LFML=Marseille  LFQQ=Lille  LFRN=Rennes  LFSB=Basel/Mulhouse
LFTH=Toulon
GCFV=Fuerteventura  GCLA=La Palma  GCRR=Lanzarote  LEAS=Asturias  LECO=A Coruña
LELN=León  LEMH=Menorca  LEMI=Murcia  LESO=San Sebastián  LESU=La Seu d'Urgell
LEVT=Vitoria
LPAZ=Santa Maria  LPFL=Flores  LPGR=Graciosa  LPLA=Terceira  LPPS=Porto Santo
LPSJ=São Jorge  GVAC=Sal  GVBA=Boa Vista  GVMA=Maio  GVSV=São Vicente
LIBC=Crotone  LIMC=Milan  LIME=Bergamo  LIMF=Turin  LIML=Milan  LIMZ=Cuneo  LIPO=Brescia
LIPQ=Trieste  LIPX=Verona  LIPY=Ancona  LIRJ=Elba  LMML=Malta
LGAV=Athens  LGBL=Volos  LGKF=Kefalonia  LGKR=Corfu  LGSA=Chania  LGST=Sitia
LATI=Tirana  LDSB=Brač  LDZA=Zagreb  LHSM=Hévíz-Balaton  LJLJ=Ljubljana  LQBK=Banja Luka
LQTZ=Tuzla  LRBM=Baia Mare  LROP=Bucharest  LRTM=Târgu Mureş  LWSK=Skopje
EPKK=Kraków  EPMO=Warsaw  EPSY=Olsztyn  EPZG=Zielona Góra
EFJY=Jyväskylä  ENDU=Bardufoss  ENEV=Harstad/Narvik  ENSK=Stokmarknes  ENSO=Stord
ENST=Sandnessjøen  ESKS=Sälen  ESNK=Kramfors  ESNN=Sundsvall  ESOW=Västerås
LTBJ=Izmir  LTDB=Adana  LTFJ=Istanbul  UGKO=Kutaisi
DAAV=Jijel  DTTJ=Djerba  GMFO=Oujda  GMMD=Beni Mellal  HESX=Giza
OEDF=Dammam  OOMS=Muscat  ORER=Erbil
FIMP=Mauritius  FMEE=Réunion  FSIA=Mahé
OPIS=Islamabad  RCTP=Taipei  RJAA=Tokyo  RJGG=Nagoya  RPVM=Cebu  VOGA=Goa  VOGO=Goa
VTSM=Ko Samui  VVCR=Nha Trang  WADD=Bali  WMKK=Kuala Lumpur  WMSA=Kuala Lumpur
KIAD=Washington  MPTO=Panama City  MUVR=Varadero  SVMI=Caracas
"""
KNOWN_AS = dict(e.split("=") for e in re.split(r"\s{2,}|\n", KNOWN_AS.strip()))


def icao(r):
    for k in ("icao_code", "gps_code", "ident"):
        c = (r.get(k) or "").strip().upper()
        if re.fullmatch(r"[A-Z0-9]{4}", c):
            return c
    return ""


def drawable(c):
    """Letters fl_latin1() would turn into "?" without their accents: "Constanța", "Huế"."""
    return "".join(x if ord(x) < 0x180 or x in "‘’–—" else
                   unicodedata.normalize("NFD", x)[0] for x in c)


def city(r):
    if icao(r) in KNOWN_AS:
        return KNOWN_AS[icao(r)]
    c = re.sub(r"\s*\(.*$", "", (r["municipality"] or "").strip())
    c = drawable(re.sub(r"\s+", " ", c).strip())
    if r["iso_country"] in FIRST_ONLY:
        c = re.split(r"\s*[,/]", c)[0]
    if r["iso_country"] in NO_ISLAND:
        c = re.sub(r" Island$", "", c)
    #  What does not fit the page's 25 bytes loses what follows its comma.
    if len(c.encode()) > CITY_MAX and ", " in c:
        c = c[:c.index(", ")]
    return c


rows = list(csv.DictReader(open(sys.argv[1], encoding="utf-8", newline="")))
best = {}
for r in rows:
    if r["type"] not in KINDS or r["scheduled_service"] != "yes":
        continue
    code, name = icao(r), city(r)
    if not code or not name:
        continue
    if code not in best or (r["type"] == "large_airport" and best[code][0] != "large_airport"):
        best[code] = (r["type"], name)

assert not set(KNOWN_AS) - set(best), "not in the table: %s" % (set(KNOWN_AS) - set(best))
assert all(len(n.encode()) <= CITY_MAX for n in KNOWN_AS.values()), "too long for the page"

codes = sorted(best, key=lambda c: int.from_bytes(c.encode(), "big"))
blob, at = bytearray(), {}
for c in codes:
    n = best[c][1]
    if n not in at:
        b = n.encode()
        assert len(b) <= NAME_MAX and b"\0" not in b, n
        at[n] = len(blob)
        blob += b + b"\0"
assert len(codes) < 65536 and len(blob) < 65536, "counts and offsets are 16 bit"

out = bytearray(b"FLC1") + struct.pack("<HH", len(codes), len(blob))
out += b"".join(struct.pack("<I", int.from_bytes(c.encode(), "big")) for c in codes)
out += b"".join(struct.pack("<H", at[best[c][1]]) for c in codes)
out += blob
open(sys.argv[2], "wb").write(out)
print("%d airports, %d cities, %d bytes (%d + %d + %d + 8)" %
      (len(codes), len(at), len(out), 4 * len(codes), 2 * len(codes), len(blob)))

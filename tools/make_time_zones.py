#!/usr/bin/env python3
"""Writes the list of time zones into the status page, between /*<TZ>*/ and /*</TZ>*/ in
web/index.html.

    pip install tzdata            the time zone database of the IANA (public domain)
    python tools/make_time_zones.py            from the project folder
    python tools/make_time_zones.py --check    changes nothing; fails if the page is not up to date

Every place in the database's zone.tab, 418 of them, with the rule that holds there from now
on as POSIX writes it for the variable TZ ("CET-1CEST,M3.5.0,M10.5.0/3"). The database keeps
that rule in the last line of each of its files. The page sends name and rule to the display
(include/time_zone.h), which has no list of its own: when a country changes its clocks, run
this with a newer tzdata, build, and save the settings once on the status page.

To be small, the list is by rule and by area: {rule: "Europe/Berlin,Vienna America/..."}.

The rule is the one for good. An exception the database lists for a single year is not in it:
Cuba keeps its summer time through the winter of 2026/27 (tzdata 2026f), so Havana is one hour
behind until 14 March 2027.

What the display's C library cannot do is written differently (RULES): a change before
midnight has an hour with a minus sign, which it reads as 65535.
"""
import collections
import json
import os
import sys

import tzdata

PAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "web", "index.html")
BASE = os.path.join(os.path.dirname(tzdata.__file__), "zoneinfo")
START, END = "/*<TZ>*/", "/*</TZ>*/"

# as the database has it -> as the display gets it
RULES = {
    # Greenland changes together with the EU, at 23:00 of the Saturday. One hour late, twice a year.
    "<-02>2<-01>,M3.5.0/-1,M10.5.0/0": "<-02>2<-01>,M3.5.0/0,M10.5.0/0",
    # Ireland calls its winter time the exception; the same clock as in London
    "IST-1GMT0,M10.5.0,M3.5.0/1": "GMT0IST,M3.5.0/1,M10.5.0",
}


def rule(name):
    with open(os.path.join(BASE, *name.split("/")), "rb") as f:
        r = f.read().rstrip(b"\n").rsplit(b"\n", 1)[1].decode("ascii")
    r = RULES.get(r, r)
    if "/-" in r:
        sys.exit("%s: %s has a change before midnight, add it to RULES" % (name, r))
    return r


def zones():
    """[(name, rule)], in the order of the names"""
    with open(os.path.join(BASE, "zone.tab"), encoding="utf-8") as f:
        names = [x.split("\t")[2].strip() for x in f if not x.startswith("#")]
    return [(n, rule(n)) for n in sorted(names)]


def table():
    by = collections.OrderedDict()
    for name, r in zones():
        area, place = name.split("/", 1)
        by.setdefault(r, collections.OrderedDict()).setdefault(area, []).append(place)
    rows = ["%s:%s" % (json.dumps(r), json.dumps(" ".join(a + "/" + ",".join(p) for a, p in areas.items())))
            for r, areas in by.items()]
    return "{\n" + ",\n".join(rows) + "\n}"


def main():
    with open(PAGE, encoding="utf-8", newline="") as f:
        page = f.read()
    nl = "\r\n" if "\r\n" in page else "\n"
    a, b = page.index(START) + len(START), page.index(END)
    new = page[:a] + table().replace("\n", nl) + page[b:]
    if "--check" in sys.argv[1:]:
        if new != page:
            sys.exit("the page's list is not that of tzdata %s" % tzdata.IANA_VERSION)
        print("up to date with tzdata %s" % tzdata.IANA_VERSION)
        return
    if new != page:
        with open(PAGE, "w", encoding="utf-8", newline="") as f:
            f.write(new)
    print("%d zones, tzdata %s, %d bytes" % (len(zones()), tzdata.IANA_VERSION, len(table())))


if __name__ == "__main__":
    main()

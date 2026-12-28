"""The texts of manual 2.8 that differ from 2.7, German and English. Used by build28.py."""

DE = dict(
    version_old="Version 2.7", version_new="Version 2.8  ·  Ausgabe vom 4. Dezember 2026",
    footer_new="Wetterdisplay · Bedienungsanleitung · Version 2.8",
    page="Seite %d",
    subject="Bedienungsanleitung Wetterdisplay, Version 2.8",

    cover_first="Wetter, Regenradar,",
    cover="Wetter, Regenradar, Stundenvorhersage, Wasserstand, Raumklima sowie Luftqualität und Pollenflug auf einen "
          "Blick, dazu Flugzeuge, Polarlicht-Hinweis und Sternkarte – für die Ausführungen mit 480 × 320, 800 × 480 "
          "(5 und 7 Zoll) und 1024 × 600 Bildpunkten.",

    # ---- 1
    one_first="Das Wetterdisplay zeigt",
    one_p=["Das Wetterdisplay zeigt auf sieben Seiten das aktuelle Wetter mit Vorhersage, das Regenradar, den Verlauf der "
           "nächsten Stunden, den Wasserstand der Elbe, die Flugzeuge in der Umgebung, das Raumklima sowie Luftqualität "
           "und Pollenflug – jeweils für den Ort, an dem es steht. Die Daten holt es sich selbstständig über Ihr WLAN. Im "
           "Alltag müssen Sie nichts einstellen.",
           "Bedient wird es mit dem Finger: <b>Wischen</b> wechselt die Seite, <b>Tippen</b> zeigt eine zweite Ansicht der "
           "Seite. Zusätzlich lässt sich das Display von jedem Gerät im selben WLAN im Browser ansehen (Kapitel 5)."],
    one_cap="Die sieben Seiten und der Weg von einer zur anderen. Nach dem Einschalten erscheint die Wetterseite in der Mitte.",
    one_box=("Zu den Abbildungen",
             "Die Bildschirmfotos zeigen erfundene Beispieldaten auf dem Display mit 800 × 480 Bildpunkten, auch die "
             "Flugzeuge sind erfunden. Auf den beiden anderen Größen ist die Aufteilung dieselbe. Das Radarbild selbst ist "
             "echt – eine Aufnahme des Displays über Hamburg –, die Angaben darüber und darunter (Regen-Ansage, Warnung) "
             "sind wie die übrigen Werte Beispiele. Die Meldungen beim Start sind englisch; Kapitel 2.1 übersetzt sie. Das "
             "Display lässt sich auch ganz auf Englisch umstellen (Kapitel 5.2)."),
    names=["Wasserstand", "Flugzeuge", "Wetter", "Regenradar", "Stunden", "Raumklima", "Luft & Pollen"],
    side=["seitlich", "wischen"], down="nach unten wischen", up="nach oben wischen",
    ring="seitlich wischen: die fünf Seiten bilden einen Kreis",

    # ---- 3, 4
    swipe_row=["Nach links oder rechts wischen", "Wechselt zwischen Wetter, Regenradar, Stunden, Wasserstand und Flugzeugen. "
               "Die fünf Seiten bilden einen Kreis: Wer weiterwischt, kommt wieder bei der ersten an."],
    tap_after="Luft & Pollen",
    tap_row=["Flugzeuge", "Ein Tipp auf ein Flugzeug öffnet ein Fenster mit seinen Daten; der nächste Tipp schließt es "
             "(Kapitel 4.11)."],
    four_old="4 Die sechs Seiten", four="4 Die sieben Seiten",
    elbe=("Die Seite zeigt den Wasserstand", "auch mit einmal nach rechts wischen", "auch mit zweimal nach rechts wischen"),

    # ---- 4.11
    fl_h="4.11 Flugzeuge",
    fl_p="Diese Seite zeigt, was gerade über Ihnen und in der Umgebung fliegt – auf derselben Karte und im selben Maßstab "
         "wie das Regenradar, nur dunkler und ohne Regen. Sie liegt zwischen Wasserstand und Wetter: Von der Wetterseite "
         "aus wischen Sie einmal nach rechts.",
    fl_cap="Flugzeuge in der Umgebung, eines ist angetippt",
    fl_items=[
        "Das Fadenkreuz: Ihr Standort, immer in der Kartenmitte. Die gepunkteten Kreise geben die Entfernung an.",
        "Ein Flugzeug mit seiner Flugnummer. Das Symbol zeigt in Flugrichtung; der Strich davor ist umso länger, je "
        "schneller es fliegt. Die Farbe steht für die Höhe: orange unter 3 km, gelb bis 9 km, weiß darüber, grau "
        "unbekannt. Rot ist ein Flugzeug, das einen Notfallcode sendet.",
        "Das angetippte Flugzeug: ein gelber Kreis.",
        "Das Fenster dazu: Flugnummer, Fluggesellschaft, Typ und Kennzeichen, Start und Ziel, die Höhe mit Steigen oder "
        "Sinken, Tempo, Kurs und Entfernung. „Am Himmel“ sagt, wohin Sie schauen müssen: wie hoch über dem Horizont und in "
        "welcher Richtung.",
        "Fußzeile: Uhrzeit der Daten, Zahl der Flugzeuge auf der Karte, die Farben der Höhen und die Datenquellen. Steht "
        "dort in Orange „veraltet“, kamen zuletzt keine neuen Daten an."],
    fl_p2="Ein <b>Tipp</b> auf ein Flugzeug öffnet das Fenster, der nächste Tipp – egal wohin – schließt es. Solange die Seite "
          "offen ist, holt das Display etwa alle zehn Sekunden neue Positionen und rechnet sie dazwischen weiter. Wird es auf "
          "der Karte eng, bleiben einige Flugnummern weg; antippen lassen sich die Flugzeuge trotzdem. Der „Radar-Maßstab“ "
          "(Kapitel 5.2) gilt auch für diese Karte.",
    fl_box=("Was die Seite nicht zeigt",
            "Zu sehen sind Flugzeuge, die ihre Position per Funk (ADS-B) aussenden und die ein Empfänger des Netzwerks "
            "adsb.fi hört. Sehr tief fliegende, kleine und militärische können fehlen. Start und Ziel stammen aus einer "
            "Datenbank nach Flugnummern, die oft veraltet ist. Passt die Strecke nicht zur Position, schreibt das Display "
            "„Strecke unbekannt“."),
    fl_priv=("Was dabei übertragen wird",
             "Solange die Seite offen ist, erfährt adsb.fi Ihren Standort, auf etwa zehn Kilometer gerundet, und beim "
             "Antippen adsbdb.com die Flugnummer. Ist die Seite geschlossen, fragt das Display nichts ab. Auf der "
             "Statusseite lässt sie sich ganz abschalten (Kapitel 5.2)."),

    # ---- 5.2, 7, 9
    set_after="Weitere Satelliten",
    set_row=["Flugzeug-Seite", "Schaltet die Seite Flugzeuge (Kapitel 4.11) ein oder aus. Ist sie aus, entfällt sie beim "
             "Wischen, und das Display fragt nie Flugdaten ab."],
    src_after="Uhrzeit",
    src_rows=[["Flugzeuge", "adsb.fi (https://adsb.fi), für private Nutzung", "etwa alle 10 Sekunden, solange die Seite "
               "offen ist"],
              ["Fluggesellschaft, Start und Ziel", "adsbdb.com", "beim Antippen eines Flugzeugs"]],
    hist_head=["Version", "Datum", "Änderung"],
    hist=["2.8", "4. Dezember 2026",
          "Neue Seite Flugzeuge zwischen Wasserstand und Wetter (Kapitel 4.11). Dafür angepasst: Übersicht und Bedienung "
          "(1 und 3), Weg zum Wasserstand (4.8), Einstellungen (5.2) und Datenquellen (7)."],
)

EN = dict(
    version_old="Version 2.7", version_new="Version 2.8  ·  issued 4 December 2026",
    footer_new="Weather display · User manual · Version 2.8",
    page="Page %d",
    subject="Weather display user manual, version 2.8",

    cover_first="Weather, rain radar,",
    cover="Weather, rain radar, hourly forecast, water level, indoor climate, air quality and pollen at a glance, plus "
          "aircraft, an aurora outlook and a star map – for the models with 480 × 320, 800 × 480 (5″ and 7″) and "
          "1024 × 600 pixels.",

    one_first="On six pages",
    one_p=["On seven pages the weather display shows the current weather with a forecast, the rain radar, the next hours, the "
           "water level of the Elbe, the aircraft in the area, the indoor climate, and air quality and pollen – always for "
           "the place where it stands. It fetches the data by itself over your WiFi. In everyday use there is nothing to set.",
           "You operate it with your finger: <b>swiping</b> changes the page, <b>tapping</b> shows a second view of the page. "
           "In addition, any device on the same WiFi can look at the display in a web browser (chapter 5)."],
    one_cap="The seven pages and how to get from one to another. After switching on, the weather page in the middle appears.",
    one_box=("About the figures",
             "The screenshots show made-up example data on the display with 800 × 480 pixels; the aircraft are made up, too. "
             "The layout is the same on the other two sizes. The radar picture itself is real – a recording of the display "
             "over Hamburg –; the information above and below it (rain announcement, warning) are examples like the other "
             "values. The display can be switched between English and German (chapter 5.2); this manual describes it set to "
             "English."),
    names=["Water level", "Aircraft", "Weather", "Rain radar", "Hourly", "Indoor climate", "Air & pollen"],
    side=["swipe", "sideways"], down="swipe down", up="swipe up",
    ring="swipe sideways: the five pages form a ring",

    swipe_row=["Swipe left or right", "Changes between Weather, Rain radar, Hourly, Water level and Aircraft, a ring of "
               "five: swiping on leads back to the first."],
    tap_after="Air & pollen",
    tap_row=["Aircraft", "A tap on an aircraft opens a window with its details; the next tap closes it (chapter 4.11)."],
    four_old="4 The six pages", four="4 The seven pages",
    elbe=("The page shows the water level", "it is also one swipe to the right from the weather page",
          "it is also two swipes to the right from the weather page"),

    fl_h="4.11 Aircraft",
    fl_p="This page shows what is flying above you and in the area at the moment – on the same map and at the same scale as "
         "the rain radar, only darker and without the rain. It sits between Water level and Weather: from the weather page, "
         "swipe right once.",
    fl_cap="Aircraft in the area, with one of them tapped",
    fl_items=[
        "The cross-hairs: your location, always in the middle of the map. The dotted circles give the distance.",
        "An aircraft with its call sign. The symbol points the way it flies; the line in front of it is the longer, the "
        "faster it goes. The colour stands for the altitude: orange below 3 km, yellow up to 9 km, white above, grey "
        "unknown. An aircraft that sends an emergency code is red.",
        "The aircraft you tapped: a yellow circle.",
        "Its window: call sign, airline, type and registration, origin and destination, the altitude with climbing or "
        "sinking, speed, course and distance. “In the sky” tells you where to look: how high above the horizon and in which "
        "direction.",
        "Footer: time of the data, number of aircraft on the map, the colours of the altitudes and the data sources. If it "
        "says “stale” in orange, no new data have arrived lately."],
    fl_p2="A <b>tap</b> on an aircraft opens the window, the next tap – wherever it lands – closes it. While the page is open, "
          "the display fetches new positions about every ten seconds and carries them on in between. Where the map gets "
          "crowded some call signs are left out; the aircraft can be tapped all the same. The “Radar scale” (chapter 5.2) "
          "applies to this map as well.",
    fl_box=("What the page does not show",
            "It shows aircraft that send out their position by radio (ADS-B) and that a receiver of the adsb.fi network hears. "
            "Very low, small and military ones may be missing. Origin and destination come from a database by call sign that "
            "is often out of date. If the route does not match the position, the display says “route unknown”."),
    fl_priv=("What is sent",
             "While the page is open, adsb.fi learns your location, rounded to about ten kilometres, and when you tap an "
             "aircraft, adsbdb.com learns its call sign. While the page is closed the display asks for nothing. It can be "
             "switched off altogether on the status page (chapter 5.2)."),

    set_after="More satellites",
    set_row=["Aircraft page", "Switches the Aircraft page (chapter 4.11) on or off. When it is off, swiping skips it and the "
             "display never asks for flight data."],
    src_after="Time",
    src_rows=[["Aircraft", "adsb.fi (https://adsb.fi), for personal use", "about every 10 seconds while the page is open"],
              ["Airline, origin and destination", "adsbdb.com", "when an aircraft is tapped"]],
    hist_head=["Version", "Date", "Change"],
    hist=["2.8", "4 December 2026",
          "New Aircraft page between Water level and Weather (chapter 4.11). Adapted for it: overview and operation (1 and 3), "
          "the way to the water level (4.8), settings (5.2) and data sources (7)."],
)

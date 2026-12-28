"""The texts of manual 3.1 that differ from 3.0, German and English. Used by build31.py.

FlightAware (2.7), as of 12 December 2026: prices, the free US$ 5 and the limit of 10 result sets a
minute from flightaware.com/commercial/aeroapi; no maximum spend and billing at the start of the
next month from its FAQ; "My AeroAPI" > "API Keys" > "Add API Key" from the portal's help; what the
licence allows from AeroAPI_Personal_License_Jul2026_v2.pdf ("Licensee shall not" 12: not together
with, or filling gaps of, another real-time provider's data without written permission). The pages
behind the login were not seen. The display's queries are those of src/flights.cpp and
src/key_check.cpp, the limits those of include/settings.h."""

DE = dict(
    version_old="Version 3.0", version_new="Version 3.1  ·  Ausgabe vom 12. Dezember 2026",
    footer_new="Wetterdisplay · Bedienungsanleitung · Version 3.1",
    page="Seite %d",
    subject="Bedienungsanleitung Wetterdisplay, Version 3.1",

    # ---- 2.2, the last step
    setup_first="Klappt die Verbindung, verschwindet",
    setup="Klappt die Verbindung, verschwindet das Einrichtungs-WLAN, und das Display startet in der Regel einmal neu. "
          "Klappt sie nicht, erscheint die Einrichtungsseite erneut und nennt den Grund – meist ein Tippfehler im Passwort.",

    # ---- 2.7, new page
    fa_h="2.7 FlightAware-Key beantragen",
    fa_p="Dieser Key ist freiwillig. Er hilft nur auf der Seite Flugzeuge (Kapitel 4.11): Kennen die freien Quellen "
         "hexdb.io und adsbdb.com Start und Ziel eines Flugzeugs nicht, fragt das Display damit FlightAware nach dem "
         "Flugplan. Der Tarif „Personal“ der Schnittstelle <b>AeroAPI</b> hat keine Grundgebühr; Abfragen für "
         "5&nbsp;US-Dollar im Monat sind frei, danach kostet jede 0,005&nbsp;US-Dollar. Die Seiten von FlightAware sind englisch; "
         "die Schaltflächen stehen hier so, wie sie dort heißen (Stand Dezember 2026).",
    fa_lic=("Zuerst die Erlaubnis einholen",
            "Der Tarif „Personal“ ist nur für private Zwecke da. Seine Lizenz (Stand Juli 2026) verlangt außerdem eine "
            "schriftliche Erlaubnis von FlightAware, wenn man die Daten zusammen mit Echtzeit-Flugdaten eines anderen Anbieters "
            "nutzt oder dessen Lücken damit füllt. Genau das tut das Display: Die Positionen kommen von adsb.fi. Fragen Sie "
            "deshalb beim Support von FlightAware nach, bevor Sie den Key eintragen."),
    fa_steps=[
        "Legen Sie unter <b>flightaware.com/account/join</b> ein kostenloses Konto an und bestätigen Sie den Link in der "
        "E-Mail, die FlightAware danach schickt.",
        "Öffnen Sie <b>flightaware.com/commercial/aeroapi</b>, gehen Sie zum Vergleich der Tarife und klicken Sie in der "
        "Spalte „Personal“ auf „Get started“. Folgen Sie den Schritten: Lizenz annehmen und eine Karte angeben. Sie wird "
        "nur belastet, wenn ein Monat mehr als die freien 5&nbsp;US-Dollar kostet.",
        "Melden Sie sich an und wählen Sie oben <b>My AeroAPI</b> › <b>API Keys</b>. Steht dort noch kein Key, legen Sie mit "
        "„Add API Key“ einen an, etwa mit dem Namen „Wetterdisplay“, und kopieren Sie ihn. Fehlt die Seite bei einem neuen "
        "Abo, hilft der Support von FlightAware.",
        "Fügen Sie den Key auf der Statusseite unter „Zugangsdaten“ bei „FlightAware-Key (AeroAPI)“ ein und klicken Sie auf "
        "„Prüfen und speichern“ (Kapitel 5.5). Die Prüfung ist eine echte Abfrage.",
        "Unter „Einstellungen“ steht, wie oft das Display am Tag höchstens fragt: ab Werk 30-mal (Kapitel 5.2). "
        "Darunter sehen Sie, wie viele Abfragen es heute waren und wie viele Strecken sie gebracht haben."],
    fa_tab_head=["Abfrage", "Wann", "Kosten"],
    fa_tab_rows=[
        ["Strecke suchen", "beim Antippen eines Flugzeugs, wenn die freien Quellen keine passende Strecke kennen",
         "0,005 US-Dollar"],
        ["Prüfung des Keys", "beim Speichern auf der Statusseite; zählt nicht zur Tagesgrenze", "0,005 US-Dollar"],
        ["Im Monat höchstens", "bei 30 Abfragen an jedem von 31 Tagen", "4,65 US-Dollar"]],
    fa_warn=("Die Grenze setzt das Display, nicht FlightAware",
             "Bei FlightAware lässt sich kein Höchstbetrag einstellen. Bleiben Sie deshalb bei höchstens 30 Abfragen am Tag; "
             "mit 100, dem größten Wert, wären es bis zu 15,50&nbsp;US-Dollar im Monat, davon 5 frei. Benutzen Sie den Key nicht zugleich für "
             "andere Programme: Deren Abfragen kennt das Display nicht. Mit 0 fragt es gar nicht."),
    fa_priv=("Was dabei übertragen wird",
             "FlightAware erfährt das Kennzeichen des angetippten Flugzeugs, sonst seine Flugnummer, und die Internetadresse "
             "Ihres Anschlusses, nicht aber Ihren Standort. Ohne FlightAware-Key fragt das Display dort nichts an."),

    # ---- 4.11, the two boxes, and the page on the symbols
    fl_box=("Was die Seite nicht zeigt",
            "Zu sehen sind Flugzeuge, die ihre Position per Funk (ADS-B) aussenden und die ein Empfänger des Netzwerks "
            "adsb.fi hört. Sehr tief fliegende, kleine und militärische können fehlen. Start und Ziel suchen hexdb.io und "
            "adsbdb.com nach der Flugnummer heraus; Fracht-, Charter- und Überführungsflüge kennen sie meist nicht, und "
            "manche Einträge sind veraltet. Mit einem FlightAware-Key (Kapitel 2.7) fragt das Display dann dort nach. "
            "Findet sich keine passende Strecke, steht dort „Strecke unbekannt“ – bei Hubschraubern und Sportflugzeugen "
            "oft, denn viele fliegen ohne Flugplan."),
    fl_priv=("Was dabei übertragen wird",
             "Solange die Seite offen ist, erfährt adsb.fi Ihren Standort, auf etwa zehn Kilometer gerundet, und beim "
             "Antippen erfahren hexdb.io und adsbdb.com die Flugnummer; mit FlightAware-Key erfährt FlightAware das "
             "Kennzeichen, wenn beide nichts wissen. Die Städte zu den Flughäfen kennt das Display selbst. Ist die Seite "
             "geschlossen, fragt es nichts ab. Auf der Statusseite lässt sie sich ganz abschalten (Kapitel 5.6)."),
    sym_p="Welches Symbol ein Flugzeug bekommt, leitet das Display aus zwei Angaben ab: seinem Typ, etwa A20N für einen "
          "Airbus A320neo, und der Gewichtsklasse (Kategorie), die es selbst aussendet. Hubschrauber, Großraumflugzeuge und "
          "die gängigen Verkehrsjets erkennt das Display an 168 bekannten Typen, alle übrigen an der Gewichtsklasse. Das "
          "Symbol für die Langstrecke ist größer als die anderen.",
    sym_rows=[
        ["Jet", "Verkehrs-, Regional- und Geschäftsreisejets mit einem Gang, etwa Airbus A320, Boeing 737 oder Embraer "
         "190", "einer von 56 Typen, Gewichtsklasse 7 bis 136 Tonnen (Kategorie A2 bis A4) oder sehr schnell (A6)"],
        ["Langstrecke", "Großraumflugzeuge mit zwei Gängen und große Frachter, etwa Airbus A330, A350, A380, Boeing 747, "
         "777 oder 787", "einer von 47 Typen oder Gewichtsklasse über 136 Tonnen (A5)"],
        ["Kleinflugzeug", "Sport- und Reiseflugzeuge wie Cessna 172 oder Piper PA-28, kleine Turboprops und leichte "
         "Geschäftsreisejets; auch Segelflugzeuge, Ballone und Ultraleichte", "Gewichtsklasse unter 7 Tonnen (A1), "
         "Kategorie B1 bis B7 – oder keine Angabe und kein bekannter Typ (siehe unten)"],
        ["Hubschrauber", "Hubschrauber, etwa von Polizei und Rettungsdienst", "einer von 65 Typen oder Kategorie A7 "
         "(Drehflügler)"]],
    sym_p2="Manche Flugzeuge senden als Kategorie nur „keine Angabe“ (A0), auch einzelne Verkehrsjets; die erkennt das "
           "Display am Typ. Andere senden gar keine: Dann hört das Netzwerk sie nicht per ADS-B, sondern ortet sie nur über die "
           "Laufzeit ihrer Signale zu mehreren Empfängern (MLAT). In Europa muss jedes Flugzeug über 5,7 Tonnen ADS-B senden; "
           "ist auch der Typ nicht bekannt, ist es deshalb meist ein kleines. Fehlt der Kurs, zeigt das Display statt des "
           "Symbols eine Raute, beim Hubschrauber nur den Ring mit einem Punkt.",
    sym_box=("Grenzen",
             "Die Gewichtsklasse sagt nichts über den Antrieb: Propellermaschinen wie ATR 72 oder Dash 8 erscheinen "
             "deshalb als Jet. Ein Militärjet, den das Netzwerk nur per MLAT ortet, erscheint als Kleinflugzeug, und ein "
             "Flugzeug mit falsch eingestellter Kategorie mit dem falschen Symbol, wenn sein Typ nicht zu den bekannten "
             "gehört."),

    # ---- 5.1, 5.2
    addr_7=["800 × 480 Bildpunkte, 7 Zoll", "800 × 480 Bildpunkte, 7 Zoll (Waveshare)", "http://wetterdisplay-800c.local/"],
    addr_after="1024 × 600 Bildpunkte",
    addr_rows=[["800 × 480 Bildpunkte, 7 Zoll (Elecrow CrowPanel)", "http://wetterdisplay-800e.local/"]],
    log=("Die Bereiche „Sensorkorrektur", "dem Abgleich des Sensors und der Fehlersuche.",
         "dem Abgleich des Sensors und der Fehlersuche. Das Protokoll reicht je nach Ausführung etwa 45 Minuten bis zehn "
         "Stunden zurück und beginnt nach einem Neustart neu; „Ganzes Protokoll“ öffnet alles, was noch da ist."),

    set_after="Weitere Satelliten",
    set_fa=["FlightAware-Abfragen pro Tag", "So oft fragt das Display FlightAware am Tag höchstens (Kapitel 2.7), 0 (nie) "
            "bis 100. Voreinstellung: 30. Unter „Speichern“ stehen die heutigen Abfragen."],

    # ---- 5.5: one more row; the rest of the page is that of 2.7 and 3.0
    cred_fa=["FlightAware-Key", "Freiwillig. Damit findet das Display Start und Ziel von Flugzeugen, die die freien Quellen nicht "
             "kennen (Kapitel 4.11). Wie Sie ihn bekommen und was Sie vorher klären sollten, steht in Kapitel 2.7. "
             "„FlightAware-Key löschen“ entfernt ihn wieder."],

    # ---- 6.1, the third step
    fw_first="Klicken Sie auf „Firmware / Daten",
    fw="Klicken Sie auf „Firmware / Daten aufspielen“ und bestätigen Sie die Rückfrage; sie nennt, was die Datei enthält. Warnt "
       "die Seite, die Firmware sei für ein anderes Board oder nenne keins, brechen Sie ab: Mit der falschen bleibt der "
       "Bildschirm dunkel. Den Fortschritt zeigt die Seite in Prozent.",

    # ---- 7, 8, 9
    src_route=["Fluggesellschaft, Start und Ziel", "hexdb.io, adsbdb.com; mit eigenem Key auch FlightAware (Kapitel 2.7). "
               "Städte der Flughäfen: OurAirports", "beim Antippen eines Flugzeugs"],
    help_wifi=["„WLAN einrichten“ mit zwei QR-Codes", "Das Display kennt kein WLAN oder erreicht das gespeicherte nicht. "
               "Richten Sie das WLAN ein (Kapitel 2.2). War es nur vorübergehend aus, brauchen Sie nichts zu tun: Das "
               "Display versucht es jede Minute erneut, solange kein Gerät mit dem Einrichtungs-WLAN verbunden ist."],
    hist_head=["Version", "Datum", "Änderung"],
    hist=["3.1", "12. Dezember 2026",
          "Start und Ziel der Flugzeuge auf Wunsch auch von FlightAware: der Weg zum Key, die Kosten und was die Lizenz verlangt "
          "(neues Kapitel 2.7; angepasst: 4.11, 5.2, 5.5 und 7). Verkehrsjets ohne Angabe der Gewichtsklasse erscheinen jetzt "
          "als Jet (4.11). Das Protokoll reicht Stunden statt Minuten zurück (5.2). Adresse für das Elecrow CrowPanel mit "
          "7 Zoll, auf dem die Firmware noch nicht erprobt ist (5.1). Nachgetragen: Das Display findet ein WLAN, das nur "
          "vorübergehend aus war, von selbst wieder (2.2 und 8), und die Statusseite warnt vor der Firmware für ein anderes "
          "Board (6.1)."],
)

EN = dict(
    version_old="Version 3.0", version_new="Version 3.1  ·  issued 12 December 2026",
    footer_new="Weather display · User manual · Version 3.1",
    page="Page %d",
    subject="Weather display user manual, version 3.1",

    setup_first="If the connection works, the setup",
    setup="If the connection works, the setup WiFi disappears and the display usually restarts once. If not, the setup page "
          "comes back and gives the reason – usually a typo in the password.",

    fa_h="2.7 Getting a FlightAware key",
    fa_p="This key is optional. It only helps on the Aircraft page (chapter 4.11): if the free sources hexdb.io and adsbdb.com "
         "do not know an aircraft's origin and destination, the display uses it to ask FlightAware for the flight plan. The "
         "“Personal” tier of the <b>AeroAPI</b> interface has no monthly fee; queries worth US$&nbsp;5 a month are free, after "
         "that each costs US$&nbsp;0.005. The buttons are named here as they are on FlightAware's pages (as of December 2026).",
    fa_lic=("Get permission first",
            "The “Personal” tier is for private use only. Its licence (as of July 2026) also asks for FlightAware's written "
            "permission if the data are used together with real-time flight data of another provider or to fill the gaps in "
            "them. That is just what the display does: the positions come from adsb.fi. So ask FlightAware's support before you "
            "enter the key."),
    fa_steps=[
        "Create a free account at <b>flightaware.com/account/join</b> and confirm the link in the e-mail FlightAware sends you "
        "afterwards.",
        "Open <b>flightaware.com/commercial/aeroapi</b>, go to the comparison of the tiers and click “Get started” in the "
        "“Personal” column. Follow the steps: accept the licence and give a card. It is only charged if a month costs more "
        "than the free US$&nbsp;5.",
        "Sign in and choose <b>My AeroAPI</b> › <b>API Keys</b> at the top. If there is no key yet, create one with “Add API "
        "Key”, named “Weather display”, say, and copy it. If the page is missing after you have just subscribed, "
        "FlightAware's support can help.",
        "Paste the key into “FlightAware key (AeroAPI)” in the “Credentials” section of the status page and click “Check and "
        "save” (chapter 5.5). The check is a real query.",
        "The “Settings” section says how often the display asks at most in a day: 30 times by default (chapter "
        "5.2). Below that you see how many queries there were today and how many routes they found."],
    fa_tab_head=["Query", "When", "Cost"],
    fa_tab_rows=[
        ["Looking up a route", "when an aircraft is tapped and the free sources know no route that fits", "US$ 0.005"],
        ["Check of the key", "when it is saved on the status page; does not count towards the daily limit", "US$ 0.005"],
        ["At most in a month", "with 30 queries on each of 31 days", "US$ 4.65"]],
    fa_warn=("The display sets the limit, not FlightAware",
             "FlightAware has no setting for a maximum amount. So keep to 30 queries a day at most; with 100, the highest value, "
             "it would be up to US$&nbsp;15.50 a month, 5 of them free. Do not use the key for other programs at the same time: the display does "
             "not know about their queries. With 0 it never asks."),
    fa_priv=("What is sent",
             "FlightAware learns the registration of the aircraft you tapped, or else its call sign, and the internet address of "
             "your connection, but not your location. Without a FlightAware key the display asks nothing there."),

    fl_box=("What the page does not show",
            "It shows aircraft that send out their position by radio (ADS-B) and that a receiver of the adsb.fi network hears. "
            "Very low, small and military ones may be missing. Origin and destination are looked up by call sign at hexdb.io "
            "and adsbdb.com; they mostly do not know cargo, charter and ferry flights, and some entries are out of date. With a "
            "FlightAware key (chapter 2.7) the display then asks there. If no route fits, it says “route unknown” – often so "
            "for helicopters and light aircraft, as many of them fly without a flight plan."),
    fl_priv=("What is sent",
             "While the page is open, adsb.fi learns your location, rounded to about ten kilometres, and when you tap an "
             "aircraft, hexdb.io and adsbdb.com learn its call sign; with a FlightAware key, FlightAware learns its registration "
             "if neither of them knows the route. The display knows the cities of the airports itself. While the page is closed "
             "it asks for nothing. The page can be switched off altogether on the status page (chapter 5.6)."),
    sym_p="Which symbol an aircraft gets, the display takes from two things: its type, such as A20N for an Airbus A320neo, and "
          "the weight class (category) it sends out itself. The display tells helicopters, wide-body aircraft and the common "
          "airliners by 168 known types, all others by the weight class. The long-range symbol is larger than the others.",
    sym_rows=[
        ["Jet", "Single-aisle airliners, regional and business jets, such as Airbus A320, Boeing 737 or Embraer 190",
         "one of 56 types, weight class 7 to 136 tonnes (category A2 to A4) or very fast (A6)"],
        ["Long-range jet", "Wide-body aircraft with two aisles and large freighters, such as Airbus A330, A350, A380, "
         "Boeing 747, 777 or 787", "one of 47 types, or weight class above 136 tonnes (A5)"],
        ["Small aircraft", "Light aircraft such as Cessna 172 or Piper PA-28, small turboprops and light business jets; "
         "also gliders, balloons and ultralights", "weight class below 7 tonnes (A1), category B1 to B7 – or no "
         "category and no known type (see below)"],
        ["Helicopter", "Helicopters, of the police and rescue services for example", "one of 65 types, or category A7 "
         "(rotorcraft)"]],
    sym_p2="Some aircraft only send “no information” as their category (A0), a few airliners among them; the display tells those "
           "by the type. Others send none at all: then the network does not hear them by ADS-B but locates them only by the "
           "time their signals take to several receivers (MLAT). In Europe every aircraft above 5.7 tonnes must send ADS-B, so "
           "if the type is not a known one either, it is mostly a small aircraft. Without a course the display shows a diamond "
           "instead of the symbol, and for a helicopter only the ring with a dot.",
    sym_box=("Limits",
             "The weight class says nothing about the engines: propeller aircraft such as the ATR 72 or Dash 8 therefore "
             "appear as jets. A military jet that the network locates by MLAT only appears as a small aircraft, and an "
             "aircraft with a wrongly set category with the wrong symbol if its type is not one of the known ones."),

    addr_7=["800 × 480 pixels, 7 inch", "800 × 480 pixels, 7 inch (Waveshare)", "http://wetterdisplay-800c.local/"],
    addr_after="1024 × 600 pixels",
    addr_rows=[["800 × 480 pixels, 7 inch (Elecrow CrowPanel)", "http://wetterdisplay-800e.local/"]],
    log=("The sections “BME280", "adjust the sensor and to find faults.",
         "adjust the sensor and to find faults. Depending on the model the log goes back about 45 minutes to ten hours, and it "
         "starts anew after a restart; “Full log” opens all that is still there."),

    set_after="More satellites",
    set_fa=["FlightAware queries per day", "How often the display asks FlightAware for a route in a day at most, 0 (never) "
            "to 100 (chapter 2.7). Default: 30. Today's queries are given below “Save”."],

    cred_fa=["FlightAware key", "Optional. With it the display finds the origin and destination of aircraft that the free sources "
             "do not know (chapter 4.11). Chapter 2.7 explains how to get one and what to settle first. “Remove FlightAware "
             "key” deletes it again."],

    fw_first="Click “Install firmware / data”",
    fw="Click “Install firmware / data” and confirm the question, which names what the file contains. If the page warns that the "
       "firmware is for another board or names none, cancel: with the wrong one the screen stays dark. The page shows the "
       "progress in percent.",

    src_route=["Airline, origin and destination", "hexdb.io, adsbdb.com; with a key of your own also FlightAware (chapter 2.7). "
               "Cities of the airports: OurAirports", "when an aircraft is tapped"],
    help_wifi=["“WiFi setup” with two QR codes", "The display knows no WiFi or cannot reach the stored one. Set up the WiFi "
               "(chapter 2.2). If it was only off for a while, there is nothing to do: the display tries again every minute as "
               "long as no device is connected to the setup WiFi."],
    hist_head=["Version", "Date", "Change"],
    hist=["3.1", "12 December 2026",
          "Origin and destination of aircraft from FlightAware as well, if wanted: how to get the key, the cost and what the "
          "licence asks for (new chapter 2.7; adapted: 4.11, 5.2, 5.5 and 7). Airliners that send no weight class now appear "
          "as jets (4.11). The log goes back hours instead of minutes (5.2). Address of the Elecrow CrowPanel with 7 inches, on "
          "which the firmware has not been tried yet (5.1). Added later: the display finds a WiFi that was only off for a while "
          "by itself (2.2 and 8), and the status page warns of firmware for another board (6.1)."],
)

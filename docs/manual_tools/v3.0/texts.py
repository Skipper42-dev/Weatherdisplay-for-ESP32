"""The texts of manual 3.0 that differ from 2.9, German and English. Used by build30.py.

The steps at OpenWeather and Google follow their own pages as of 8 December 2026:
openweathermap.org/price, /faq and /appid; developers.google.com/maps: billing-and-pricing/pricing,
billing-and-pricing/manage-costs, documentation/geolocation/get-api-key, api-security-best-practices.
The calls of the display are those of src/net_task.cpp (FORECAST_PERIOD_MS, AIR_PERIOD_MS and the
retries), src/main.cpp (position_begin, LOC_REFRESH_DAYS) and src/key_check.cpp."""

DE = dict(
    version_old="Version 2.9", version_new="Version 3.0  ·  Ausgabe vom 8. Dezember 2026",
    footer_new="Wetterdisplay · Bedienungsanleitung · Version 3.0",
    page="Seite %d",
    subject="Bedienungsanleitung Wetterdisplay, Version 3.0",

    # ---- 2.3 and 2.4, set again from the paragraph on the location down
    loc_first="Seinen Standort bestimmt",
    loc="Seinen Standort bestimmt das Display selbst anhand der WLAN-Netze in seiner Umgebung. Dafür braucht es "
        "einen Google-Key (Kapitel 2.6); ohne ihn gilt der zuletzt gespeicherte Standort, sonst Hamburg. Der "
        "Standort erscheint als Adresse oben auf der Wetterseite und entscheidet, für welchen Ort Wetter, Radar "
        "und Luftwerte gelten. Er wird gespeichert und etwa einmal im Monat aufgefrischt. Stimmt er nicht, lässt "
        "er sich über die Statusseite neu bestimmen (Kapitel 6).",
    key_h="2.4 Key für die Wetterdaten",
    key_p="Wetter, Vorhersage, Warnungen und Luftqualität liefert OpenWeather. Dafür braucht das Display einen "
          "eigenen Key – eine Zeichenfolge, die Sie dort einmalig anlegen. Solange er fehlt, meldet der Bildschirm "
          "beim Start „OpenWeather-Key fehlt“ und nennt die Adresse, unter der Sie ihn eintragen. Regenradar, "
          "Pollenflug, Wasserstand, Polarlicht und Sternkarte arbeiten auch ohne ihn.",
    key_steps=[
        "Besorgen Sie sich bei <b>OpenWeather</b> einen Key; wie das geht, steht Schritt für Schritt in Kapitel 2.5. "
        "Mit der dort beschriebenen Obergrenze bleibt er kostenlos.",
        "Rufen Sie die Statusseite des Displays im Browser auf (Kapitel 5.1) und gehen Sie zum Bereich "
        "„Zugangsdaten“.",
        "Fügen Sie den Key bei „OpenWeather-Key“ ein und klicken Sie auf „Prüfen und speichern“. Beim allerersten "
        "Mal fragt die Seite, ob sie den sicheren Speicher einrichten darf – was das bedeutet, steht in Kapitel 5.5.",
        "Besteht der Key die Prüfung, holt das Display sofort die Wetterdaten. Lehnt OpenWeather ihn ab, warten Sie "
        "etwas: Ein neuer Key gilt erst nach bis zu zwei Stunden."],

    # ---- 2.5, new page
    ow_h="2.5 OpenWeather-Key beantragen",
    ow_p="Für die Wetterdaten brauchen Sie bei OpenWeather ein Konto und das Abo „One Call API“. Darin sind 1000 "
         "Abrufe am Tag kostenlos, jeder weitere kostet 0,0015&nbsp;US-Dollar; eine Grundgebühr gibt es nicht. Das Display "
         "braucht rund 150 Abrufe am Tag. Weil das Abo auch mehr erlaubt, verlangt OpenWeather ein Zahlungsmittel – "
         "mit der Obergrenze aus Schritt 4 wird trotzdem nie etwas berechnet. Die Seiten von OpenWeather sind englisch; "
         "die Schaltflächen stehen hier so, wie sie dort heißen (Stand Dezember 2026).",
    ow_steps=[
        "Legen Sie unter <b>home.openweathermap.org/users/sign_up</b> ein Konto an und bestätigen Sie den Link in der "
        "E-Mail, die OpenWeather danach schickt.",
        "Öffnen Sie <b>openweathermap.org/price</b>, wählen Sie „One Call API“ und schließen Sie das Abo ab "
        "(„Subscribe“); dabei geben Sie eine Karte oder ein anderes Zahlungsmittel an. Das Abo gilt für alle Versionen "
        "der One Call API, auch für die Version 3.0, die das Display benutzt. Früher hieß es „One Call by Call“.",
        "Unter <b>API keys</b> in Ihrem Konto (home.openweathermap.org/api_keys) steht bereits ein Key mit dem Namen "
        "„Default“. Nehmen Sie ihn, oder legen Sie dort einen eigenen an, etwa „Wetterdisplay“. Ein neuer Key gilt erst "
        "nach bis zu zwei Stunden.",
        "Gehen Sie in Ihrem Konto zu <b>Billing plans</b>. Dort steht die Tagesgrenze für die One Call API, ab Werk "
        "2000 Abrufe. Setzen Sie sie auf <b>1000</b> und speichern Sie.",
        "Tragen Sie den Key auf der Statusseite ein (Kapitel 2.4). Nach einem Tag zeigt „Billing plans“ unter „View "
        "usage statistics“, wie viele Abrufe es waren: rund 150."],
    ow_tab_head=["Abruf", "Wann", "Am Tag"],
    ow_tab_rows=[
        ["Wetter, Vorhersage, Warnungen (One Call API)", "alle 10 Minuten, dazu einmal bei jedem Start und bei jeder "
         "Prüfung eines Keys", "rund 150"],
        ["Luftqualität (Air Pollution API)", "alle 30 Minuten, solange die Seite Luft &amp; Pollen eingeschaltet ist; im "
         "kostenlosen Grundtarif enthalten", "48"],
        ["Nach einem Fehler", "Wetter nach einer Minute erneut, Luftqualität nach fünf Minuten", "Wetter: bis zu 1440"]],
    ow_warn=("Ohne Obergrenze kann es Geld kosten",
             "Ab Werk lässt OpenWeather 2000 Abrufe am Tag zu. Bei einer Störung – etwa wenn OpenWeather Antworten "
             "schickt, die das Display nicht lesen kann – fragt das Display jede Minute neu, bis zu 1440-mal am Tag. Über "
             "1000 kostet jeder Abruf 0,0015&nbsp;US-Dollar; so kämen bis zu 0,66&nbsp;Dollar am Tag oder 20&nbsp;Dollar im Monat "
             "zusammen. Mit der Grenze 1000 lehnt OpenWeather jeden weiteren Abruf ab und berechnet nichts. Das Display "
             "zeigt dann die letzten Werte, bis die Zählung um Mitternacht Weltzeit (UTC) neu beginnt – in Deutschland "
             "um 1 Uhr, im Sommer um 2 Uhr."),
    ow_box=("Gut zu wissen",
            "OpenWeather rechnet am Ende jedes Abo-Monats ab, was über die freien Abrufe hinausging; mit der Grenze 1000 "
            "ist das nichts. Die Statistik unter „Billing plans“ zeigt, ob das Display ungewöhnlich oft fragt. Geben Sie "
            "den Key nicht weiter: Wer ihn kennt, kann damit Ihre freien Abrufe aufbrauchen."),

    # ---- 2.6, new page
    gg_h="2.6 Google-Key beantragen",
    gg_p="Der Google-Key ist freiwillig (Kapitel 2.3). Mit ihm nutzt das Display zwei Dienste von Google: die "
         "<b>Geolocation API</b>, die aus den WLAN-Netzen in der Umgebung den Standort bestimmt, und die <b>Geocoding "
         "API</b>, die die Adresse dazu nennt. Jeder der beiden ist bis 10&nbsp;000 Abrufe im Monat kostenlos, darüber kosten "
         "1000 Abrufe 5&nbsp;US-Dollar. Das Display braucht von jedem nur wenige im Monat; Google verlangt trotzdem ein "
         "Rechnungskonto mit Zahlungsmittel. Die Menüpunkte stehen hier so, wie die englische Google Cloud Console sie "
         "nennt; die Adressen führen in jeder Sprache an die richtige Stelle (Stand Dezember 2026).",
    gg_steps=[
        "Melden Sie sich mit einem Google-Konto unter <b>console.cloud.google.com</b> an und stimmen Sie beim ersten Mal "
        "den Nutzungsbedingungen zu. Legen Sie über die Projektauswahl oben links ein neues Projekt an („New project“), "
        "etwa mit dem Namen „Wetterdisplay“.",
        "Verknüpfen Sie das Projekt mit einem Rechnungskonto (<b>Billing</b>). Haben Sie noch keins, legen Sie es dabei "
        "an und geben eine Karte an. Neue Kunden bekommen ein Testguthaben; für das Display spielt es keine Rolle, denn "
        "es bleibt auch danach unter den freien Abrufen.",
        "Schalten Sie in der <b>API Library</b> (console.cloud.google.com/apis/library) die „Geolocation API“ und die "
        "„Geocoding API“ ein: suchen, anklicken, „Enable“.",
        "Legen Sie unter <b>Keys &amp; Credentials</b> (console.cloud.google.com/google/maps-apis/credentials) mit "
        "„Create credentials“ › „API key“ einen Key an und beschränken Sie ihn gleich: bei „API restrictions“ „Restrict "
        "key“ wählen, nur „Geolocation API“ und „Geocoding API“ ankreuzen, speichern. Eine Beschränkung auf Ihre "
        "Internetadresse („Application restrictions“) lassen Sie weg: Die meisten Anschlüsse bekommen immer wieder eine "
        "neue, und dann lehnt Google den Key ab.",
        "Begrenzen Sie die Abrufe unter <b>Quotas</b> (console.cloud.google.com/google/maps-apis/quotas): „Geolocation "
        "API“ wählen, bei den Abrufen am Tag („Requests per day“) auf „Edit“ klicken, <b>20</b> eintragen und mit "
        "„Submit request“ bestätigen. Dasselbe für die „Geocoding API“.",
        "Tragen Sie den Key auf der Statusseite bei „Google-Key“ ein (Kapitel 5.5). Das Display prüft ihn mit je einem "
        "Abruf beider Dienste und benutzt ihn, wenn es den Standort das nächste Mal bestimmt. Soll das sofort geschehen, "
        "klicken Sie unter „Wartung“ auf „Standort neu bestimmen“ (Kapitel 6)."],
    gg_tab_head=["Abruf", "Wann", "Je Dienst"],
    gg_tab_rows=[
        ["Standort und Adresse", "beim Start, wenn der gespeicherte Standort älter als 30 Tage ist oder das Display in "
         "einem anderen WLAN steht, und nach „Standort neu bestimmen“", "ein Abruf"],
        ["Prüfung des Keys", "beim Speichern auf der Statusseite", "ein Abruf"],
        ["Nach einem Fehler", "Findet das Display keine Adresse, fragt es beim nächsten Start erneut", "einer je Start"]],
    gg_p2="Im Alltag kommen so ein bis drei Abrufe im Monat zusammen.",
    gg_warn=("Warum die Grenze von 20 am Tag",
             "Findet das Display keine Adresse, versucht es das bei jedem Start erneut. Startete es wegen einer Störung "
             "alle paar Minuten neu, wären das Hunderte Abrufe am Tag und bald mehr als die 10&nbsp;000 freien im Monat. Mit "
             "20 am Tag sind es höchstens 620 im Monat. Zusätzlich können Sie unter „Billing“ › „Budgets &amp; alerts“ "
             "ein Budget mit E-Mail-Warnung anlegen, etwa über 1 Euro. Es warnt aber nur und hält keine Abrufe an."),
    gg_priv=("Was dabei übertragen wird",
             "Zum Bestimmen des Standorts erfährt Google die Kennungen (MAC-Adressen), Kanäle und Signalstärken der "
             "WLAN-Netze, die das Display empfängt, und die Internetadresse Ihres Anschlusses; für die Adresse den "
             "gefundenen Standort. Ohne Google-Key fragt das Display bei Google nichts an."),

    # ---- 4.11, set again, and a new page on the symbols
    fl_h="4.11 Flugzeuge",
    fl_p="Diese Seite zeigt, was gerade über Ihnen und in der Umgebung fliegt – auf derselben Karte und im selben Maßstab "
         "wie das Regenradar, nur dunkler und ohne Regen. Sie liegt zwischen Wasserstand und Wetter: Von der Wetterseite "
         "aus wischen Sie einmal nach rechts.",
    fl_cap="Flugzeuge in der Umgebung, eines ist angetippt",
    fl_items=[
        "Das Fadenkreuz: Ihr Standort, immer in der Kartenmitte. Die gepunkteten Kreise geben die Entfernung an.",
        "Ein Flugzeug mit seiner Flugnummer. Das Symbol steht für die Art des Flugzeugs (nächste Seite) und zeigt in "
        "Flugrichtung; der Strich davor ist umso länger, je schneller es fliegt. Die Farbe steht für die Höhe: orange "
        "unter 3 km, gelb bis 9 km, weiß darüber, grau unbekannt. Rot ist ein Flugzeug, das einen Notfallcode sendet.",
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
            "adsb.fi hört. Sehr tief fliegende, kleine und militärische können fehlen. Start und Ziel suchen hexdb.io und "
            "adsbdb.com nach der Flugnummer heraus; Fracht-, Charter- und Überführungsflüge kennen sie meist nicht, und "
            "manche Einträge sind veraltet. Passt die Strecke nicht zur Position, schreibt das Display „Strecke unbekannt“."),
    fl_priv=("Was dabei übertragen wird",
             "Solange die Seite offen ist, erfährt adsb.fi Ihren Standort, auf etwa zehn Kilometer gerundet, und beim "
             "Antippen erfahren hexdb.io und adsbdb.com die Flugnummer. Die Städte zu den Flughäfen kennt das Display "
             "selbst. Ist die Seite geschlossen, fragt es nichts ab. Auf der Statusseite lässt sie sich ganz abschalten "
             "(Kapitel 5.6)."),
    sym_h="Die Symbole",
    sym_cap="Die vier Symbole, viermal so groß wie auf dem Display mit 800 × 480 Bildpunkten",
    sym_p="Welches Symbol ein Flugzeug bekommt, leitet das Display aus zwei Angaben ab, die das Flugzeug selbst "
          "aussendet: seinem Typ, etwa A20N für einen Airbus A320neo, und seiner Gewichtsklasse (Kategorie). Hubschrauber "
          "und Großraumflugzeuge erkennt es an 112 bekannten Typen, alle übrigen an der Gewichtsklasse. Das Symbol für "
          "die Langstrecke ist größer als die anderen.",
    sym_head=["Symbol", "Steht für", "Erkannt an"],
    sym_rows=[
        ["Jet", "Verkehrs-, Regional- und Geschäftsreisejets mit einem Gang, etwa Airbus A320, Boeing 737 oder Embraer "
         "190", "Gewichtsklasse 7 bis 136 Tonnen (Kategorie A2 bis A4) oder sehr schnell (A6)"],
        ["Langstrecke", "Großraumflugzeuge mit zwei Gängen und große Frachter, etwa Airbus A330, A350, A380, Boeing 747, "
         "777 oder 787", "einer von 47 Typen oder Gewichtsklasse über 136 Tonnen (A5)"],
        ["Kleinflugzeug", "Sport- und Reiseflugzeuge wie Cessna 172 oder Piper PA-28, kleine Turboprops und leichte "
         "Geschäftsreisejets; auch Segelflugzeuge, Ballone und Ultraleichte", "Gewichtsklasse unter 7 Tonnen (A1), "
         "Kategorie B1 bis B7 – oder gar keine Angabe (siehe unten)"],
        ["Hubschrauber", "Hubschrauber, etwa von Polizei und Rettungsdienst", "einer von 65 Typen oder Kategorie A7 "
         "(Drehflügler)"]],
    sym_p2="Sendet ein Flugzeug gar keine Kategorie, hört das Netzwerk es nicht per ADS-B, sondern ortet es nur über die "
           "Laufzeit seiner Signale zu mehreren Empfängern (MLAT). In Europa muss jedes Flugzeug über 5,7 Tonnen ADS-B "
           "senden; ohne Angabe ist es deshalb meist ein kleines. Fehlt der Kurs, zeigt das Display statt des Symbols "
           "eine Raute, beim Hubschrauber nur den Ring mit einem Punkt.",
    sym_box=("Grenzen",
             "Die Gewichtsklasse sagt nichts über den Antrieb: Propellermaschinen wie ATR 72 oder Dash 8 erscheinen "
             "deshalb als Jet. Ein Militärjet, den das Netzwerk nur per MLAT ortet, erscheint als Kleinflugzeug, und ein "
             "Flugzeug mit falsch eingestellter Kategorie mit dem falschen Symbol."),

    # ---- 5.5, 7, 8, 9
    cred_ow=["OpenWeather-Key", "Für Wetter, Vorhersage, Warnungen und Luftqualität; ohne ihn bleiben diese Werte leer. Wie "
             "Sie ihn bekommen, steht in Kapitel 2.5."],
    cred_google=["Google-Key", "Freiwillig. Damit bestimmt das Display seinen Standort und die Adresse dazu (Kapitel 2.3). "
                 "Wie Sie ihn bekommen, steht in Kapitel 2.6. „Google-Key löschen“ entfernt ihn wieder; der gespeicherte "
                 "Standort bleibt."],
    src_route=["Fluggesellschaft, Start und Ziel", "hexdb.io, adsbdb.com; Städte der Flughäfen: OurAirports",
               "beim Antippen eines Flugzeugs"],
    src_after="Landkreise für die Warnungen",
    src_rows=[["Standort und Adresse", "Google (Geolocation API, Geocoding API), nur mit Google-Key",
               "beim Start, höchstens alle 30 Tage (Kapitel 2.6)"]],
    help_key="„OpenWeather lehnt den Key ab“",
    help_ow=["„OpenWeather lehnt den Key ab“ auf der Statusseite", "Ein neuer Key gilt erst nach bis zu zwei Stunden. "
             "Außerdem muss das Abo „One Call API“ gebucht sein (Kapitel 2.5)."],
    hist_head=["Version", "Datum", "Änderung"],
    hist=["3.0", "8. Dezember 2026",
          "Schritt für Schritt zum OpenWeather- und zum Google-Key, mit Obergrenzen, damit keine Kosten entstehen "
          "(Kapitel 2.5 und 2.6; angepasst: 2.3, 2.4, 5.5, 7 und 8). Flugzeuge: vier Symbole für Jet, Langstrecke, "
          "Kleinflugzeug und Hubschrauber; Start und Ziel auch von hexdb.io (Kapitel 1, 4.11 und 7)."],
)

EN = dict(
    version_old="Version 2.9", version_new="Version 3.0  ·  issued 8 December 2026",
    footer_new="Weather display · User manual · Version 3.0",
    page="Page %d",
    subject="Weather display user manual, version 3.0",

    loc_first="The display determines its location",
    loc="The display determines its location itself from the WiFi networks around it. For this it needs a Google key "
        "(chapter 2.6); without one it uses the location stored last, or else Hamburg. The location appears as an "
        "address at the top of the weather page and decides for which place weather, radar and air values apply. It is "
        "stored and refreshed about once a month. If it is wrong, it can be determined again from the status page "
        "(chapter 6).",
    key_h="2.4 Key for the weather data",
    key_p="Weather, forecast, warnings and air quality come from OpenWeather. For these the display needs a key of its "
          "own – a string of characters that you create there once. As long as it is missing, the screen says "
          "“OpenWeather key missing” while starting and gives the address at which to enter it. Rain radar, pollen, "
          "water level, aurora and star map work without it.",
    key_steps=[
        "Get a key from <b>OpenWeather</b>; chapter 2.5 explains how, step by step. With the limit described there it "
        "stays free of charge.",
        "Open the display's status page in the browser (chapter 5.1) and go to the “Credentials” section.",
        "Paste the key into “OpenWeather key” and click “Check and save”. The very first time, the page asks whether it "
        "may set up the secure storage – chapter 5.5 explains what that means.",
        "If the key passes the check, the display fetches the weather data at once. If OpenWeather refuses it, wait a "
        "while: a new key takes up to two hours to become active."],

    ow_h="2.5 Getting an OpenWeather key",
    ow_p="For the weather data you need an account at OpenWeather and the “One Call API” subscription. It includes 1000 "
         "free calls a day; each further call costs US$&nbsp;0.0015, and there is no monthly fee. The display needs about 150 "
         "calls a day. As the subscription allows more, OpenWeather asks for a means of payment – with the limit of step 4 "
         "nothing is ever charged all the same. The buttons are named here as they are on OpenWeather's pages (as of "
         "December 2026).",
    ow_steps=[
        "Create an account at <b>home.openweathermap.org/users/sign_up</b> and confirm the link in the e-mail OpenWeather "
        "sends you afterwards.",
        "Open <b>openweathermap.org/price</b>, choose “One Call API” and take out the subscription (“Subscribe”), giving a "
        "card or another means of payment. The subscription covers all versions of the One Call API, including version "
        "3.0, which the display uses. It used to be called “One Call by Call”.",
        "Under <b>API keys</b> in your account (home.openweathermap.org/api_keys) there is already a key named “Default”. "
        "Use it, or create one of your own there, named “Weather display”, say. A new key takes up to two hours to become "
        "active.",
        "Go to <b>Billing plans</b> in your account. It shows the daily limit for the One Call API, 2000 calls by "
        "default. Set it to <b>1000</b> and save.",
        "Enter the key on the status page (chapter 2.4). After a day, “View usage statistics” under “Billing plans” shows "
        "how many calls there were: about 150."],
    ow_tab_head=["Call", "When", "A day"],
    ow_tab_rows=[
        ["Weather, forecast, warnings (One Call API)", "every 10 minutes, and once at every start and every check of a "
         "key", "about 150"],
        ["Air quality (Air Pollution API)", "every 30 minutes while the Air &amp; pollen page is switched on; part of the "
         "free basic plan", "48"],
        ["After a failure", "weather again after one minute, air quality after five minutes", "weather: up to 1440"]],
    ow_warn=("Without a limit it can cost money",
             "By default OpenWeather allows 2000 calls a day. If something goes wrong – say OpenWeather sends answers the "
             "display cannot read – the display asks again every minute, up to 1440 times a day. Above 1000 each call "
             "costs US$&nbsp;0.0015, which would add up to as much as $0.66 a day or $20 a month. With the limit at 1000, "
             "OpenWeather refuses every further call and charges nothing. The display then shows the last values until "
             "the count starts again at midnight UTC – 1 a.m. in Germany, 2 a.m. in summer."),
    ow_box=("Good to know",
            "OpenWeather bills at the end of each subscription month what went beyond the free calls; with the limit at "
            "1000 that is nothing. The statistics under “Billing plans” show whether the display asks unusually often. "
            "Keep the key to yourself: anyone who knows it can use up your free calls with it."),

    gg_h="2.6 Getting a Google key",
    gg_p="The Google key is optional (chapter 2.3). With it the display uses two services of Google: the <b>Geolocation "
         "API</b>, which determines the location from the WiFi networks around, and the <b>Geocoding API</b>, which gives "
         "the address. Each of them is free up to 10,000 calls a month; above that, 1000 calls cost US$&nbsp;5. The display "
         "needs only a few of each a month, but Google asks for a billing account with a means of payment all the same. "
         "The menu items are named here as the Google Cloud Console calls them in English; the addresses lead to the right "
         "place in any language (as of December 2026).",
    gg_steps=[
        "Sign in with a Google account at <b>console.cloud.google.com</b> and accept the terms of service the first time. "
        "Create a new project with the project picker at the top left (“New project”), named “Weather display”, say.",
        "Link the project to a billing account (<b>Billing</b>). If you have none yet, create it on the way and give a "
        "card. New customers get a trial credit; it does not matter for the display, which stays within the free calls "
        "afterwards as well.",
        "In the <b>API Library</b> (console.cloud.google.com/apis/library) switch on the “Geolocation API” and the "
        "“Geocoding API”: search, click, “Enable”.",
        "Under <b>Keys &amp; Credentials</b> (console.cloud.google.com/google/maps-apis/credentials) create a key with "
        "“Create credentials” › “API key” and restrict it right away: under “API restrictions” choose “Restrict key”, "
        "tick only “Geolocation API” and “Geocoding API”, save. Leave out a restriction to your internet address "
        "(“Application restrictions”): most connections get a new one now and then, and Google would refuse the key.",
        "Limit the calls under <b>Quotas</b> (console.cloud.google.com/google/maps-apis/quotas): choose “Geolocation API”, "
        "click “Edit” at the calls per day (“Requests per day”), enter <b>20</b> and confirm with “Submit request”. Do the "
        "same for the “Geocoding API”.",
        "Enter the key at “Google key” on the status page (chapter 5.5). The display checks it with one call to each "
        "service and uses it the next time it determines its location. To have that happen at once, click “Determine "
        "location again” under “Maintenance” (chapter 6)."],
    gg_tab_head=["Call", "When", "Per service"],
    gg_tab_rows=[
        ["Location and address", "at start, if the stored location is older than 30 days or the display is on another "
         "WiFi, and after “Determine location again”", "one call"],
        ["Check of the key", "when it is saved on the status page", "one call"],
        ["After a failure", "if the display finds no address, it asks again at the next start", "one per start"]],
    gg_p2="In everyday use this comes to one to three calls a month.",
    gg_warn=("Why the limit of 20 a day",
             "If the display finds no address, it tries again at every start. Were it to restart every few minutes "
             "because of a fault, that would be hundreds of calls a day and soon more than the 10,000 free ones a month. "
             "With 20 a day it is 620 a month at most. In addition you can set up a budget with an e-mail alert under "
             "“Billing” › “Budgets &amp; alerts”, of 1 euro, say. It only warns, though, and stops no calls."),
    gg_priv=("What is sent",
             "To determine the location, Google learns the identifiers (MAC addresses), channels and signal strengths of "
             "the WiFi networks the display receives, and the internet address of your connection; for the address, the "
             "location found. Without a Google key the display asks Google nothing."),

    fl_h="4.11 Aircraft",
    fl_p="This page shows what is flying above you and in the area at the moment – on the same map and at the same scale as "
         "the rain radar, only darker and without the rain. It sits between Water level and Weather: from the weather page, "
         "swipe right once.",
    fl_cap="Aircraft in the area, with one of them tapped",
    fl_items=[
        "The cross-hairs: your location, always in the middle of the map. The dotted circles give the distance.",
        "An aircraft with its call sign. The symbol stands for the kind of aircraft (next page) and points the way it "
        "flies; the line in front of it is the longer, the faster it goes. The colour stands for the altitude: orange below "
        "3 km, yellow up to 9 km, white above, grey unknown. An aircraft that sends an emergency code is red.",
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
            "Very low, small and military ones may be missing. Origin and destination are looked up by call sign at hexdb.io "
            "and adsbdb.com; they mostly do not know cargo, charter and ferry flights, and some entries are out of date. If "
            "the route does not match the position, the display says “route unknown”."),
    fl_priv=("What is sent",
             "While the page is open, adsb.fi learns your location, rounded to about ten kilometres, and when you tap an "
             "aircraft, hexdb.io and adsbdb.com learn its call sign. The display knows the cities of the airports itself. "
             "While the page is closed it asks for nothing. The page can be switched off altogether on the status page "
             "(chapter 5.6)."),
    sym_h="The symbols",
    sym_cap="The four symbols, four times as large as on the display with 800 × 480 pixels",
    sym_p="Which symbol an aircraft gets, the display takes from two things the aircraft sends out itself: its type, such "
          "as A20N for an Airbus A320neo, and its weight class (category). It tells helicopters and wide-body aircraft by "
          "112 known types, all others by the weight class. The long-range symbol is larger than the others.",
    sym_head=["Symbol", "Stands for", "Told by"],
    sym_rows=[
        ["Jet", "Single-aisle airliners, regional and business jets, such as Airbus A320, Boeing 737 or Embraer 190",
         "weight class 7 to 136 tonnes (category A2 to A4) or very fast (A6)"],
        ["Long-range jet", "Wide-body aircraft with two aisles and large freighters, such as Airbus A330, A350, A380, "
         "Boeing 747, 777 or 787", "one of 47 types, or weight class above 136 tonnes (A5)"],
        ["Small aircraft", "Light aircraft such as Cessna 172 or Piper PA-28, small turboprops and light business jets; "
         "also gliders, balloons and ultralights", "weight class below 7 tonnes (A1), category B1 to B7 – or no "
         "category at all (see below)"],
        ["Helicopter", "Helicopters, of the police and rescue services for example", "one of 65 types, or category A7 "
         "(rotorcraft)"]],
    sym_p2="If an aircraft sends no category at all, the network does not hear it by ADS-B but locates it only by the "
           "time its signals take to several receivers (MLAT). In Europe every aircraft above 5.7 tonnes must send ADS-B, "
           "so one without a category is mostly a small one. Without a course the display shows a diamond instead of the "
           "symbol, and for a helicopter only the ring with a dot.",
    sym_box=("Limits",
             "The weight class says nothing about the engines: propeller aircraft such as the ATR 72 or Dash 8 therefore "
             "appear as jets. A military jet that the network locates by MLAT only appears as a small aircraft, and an "
             "aircraft with a wrongly set category with the wrong symbol."),

    cred_ow=["OpenWeather key", "For weather, forecast, warnings and air quality; without it these values stay empty. "
             "Chapter 2.5 explains how to get one."],
    cred_google=["Google key", "Optional. With it the display determines its location and the address that goes with it "
                 "(chapter 2.3). Chapter 2.6 explains how to get one. “Remove Google key” deletes it again; the stored "
                 "location is kept."],
    src_route=["Airline, origin and destination", "hexdb.io, adsbdb.com; cities of the airports: OurAirports",
               "when an aircraft is tapped"],
    src_after="Counties for the warnings",
    src_rows=[["Location and address", "Google (Geolocation API, Geocoding API), only with a Google key",
               "at start, at most every 30 days (chapter 2.6)"]],
    help_key="“OpenWeather refuses the key”",
    help_ow=["“OpenWeather refuses the key” on the status page", "A new key takes up to two hours to become active. The "
             "“One Call API” subscription is needed as well (chapter 2.5)."],
    hist_head=["Version", "Date", "Change"],
    hist=["3.0", "8 December 2026",
          "Step by step to the OpenWeather and the Google key, with limits so that nothing is charged (chapters 2.5 and "
          "2.6; adapted: 2.3, 2.4, 5.5, 7 and 8). Aircraft: four symbols for jet, long-range jet, small aircraft and "
          "helicopter; origin and destination from hexdb.io as well (chapters 1, 4.11 and 7)."],
)

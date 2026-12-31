"""The German user manual. make_manual.py de builds it; book.py says what the blocks are."""
from book import *

META = {
    "title": "Wetterdisplay",
    "subtitle": "Bedienungsanleitung",
    "version": "3.13.1",
    "issued": "Ausgabe vom 31. Dezember 2026",
    "author": "Wetterdisplay",
    "footer": "Wetterdisplay · Bedienungsanleitung · Version %s",
    "page": "Seite %d",
    "toc": "Inhalt",
    "appendix": "Anhang",
    "pdf_title": "Wetterdisplay – Bedienungsanleitung",
    "subject": "Bedienungsanleitung Wetterdisplay, Version %s",
    "cover_fig": "weather_plain",
    "cover_text": "Wetter, Regenradar, Stundenvorhersage, Wasserstand, Raumklima sowie Luftqualität "
                  "und Pollenflug auf einen Blick, dazu Flugzeuge, amtliche Warnungen, "
                  "Polarlicht-Hinweis und Sternkarte – für die Ausführungen mit 480 × 320, 800 × 480 "
                  "und 1024 × 600 Bildpunkten.",
}

DOC = [

    # ============================================================================================
    H1("intro", "Das Wichtigste in Kürze"),
    P("Das Wetterdisplay zeigt auf sieben Seiten das aktuelle Wetter mit Vorhersage, das Regenradar, "
      "den Verlauf der nächsten Stunden, den Wasserstand der Elbe, die Flugzeuge in der Umgebung, das"
      " Raumklima sowie Luftqualität und Pollenflug – jeweils für den Ort, an dem es steht. Die Daten"
      " holt es sich selbstständig über Ihr WLAN. Im Alltag müssen Sie nichts einstellen. Seiten, die"
      " Sie nicht brauchen, lassen sich abschalten (Kapitel {pagesel})."),
    P("Bedient wird es mit dem Finger: <b>Wischen</b> wechselt die Seite, <b>Tippen</b> zeigt eine "
      "zweite Ansicht der Seite. Zusätzlich lässt sich das Display von jedem Gerät im selben WLAN im "
      "Browser ansehen (Kapitel {browser})."),
    P("Kapitel {weather} beschreibt die Wetterseite mit allem, was sich von ihr aus öffnen lässt, "
      "Kapitel {pages} die übrigen sechs Seiten. Jede Seite steht dort an einer Stelle: was sie "
      "zeigt, was ein Tipp bewirkt, was sich auf der Statusseite dafür einstellen lässt und woher "
      "ihre Daten kommen. Anhang {guestdev} richtet sich an alle, die für den Himmel der Wetterseite "
      "eigene Figuren schreiben möchten."),
    FIG("overview", width=481.9, cap="Die sieben Seiten und der Weg von einer zur anderen. Nach dem Einschalten erscheint die "
        "Wetterseite in der Mitte."),
    BOX("Zu den Abbildungen",
        "Die Bildschirmfotos zeigen erfundene Beispieldaten auf dem Display mit 800 × 480 "
        "Bildpunkten, auch die Flugzeuge sind erfunden. Auf den beiden anderen Größen ist die "
        "Aufteilung dieselbe. Das Radarbild selbst ist echt – eine Aufnahme des Displays über Hamburg"
        " –, die Angaben darüber und darunter (Regen-Ansage, Warnung) sind wie die übrigen Werte "
        "Beispiele. Die Meldungen beim Start sind englisch; Kapitel {power} übersetzt sie. Das "
        "Display lässt sich auch ganz auf Englisch umstellen (Kapitel {settings})."),

    # ============================================================================================
    H1("setup", "Inbetriebnahme"),
    P("Ist das Board noch leer, spielen Sie zuerst die Firmware auf (Kapitel {install}). Danach geht es hier weiter. "
      "Einen Sensor für das Raumklima schließen Sie am besten vor dem Einschalten an (Kapitel {sensor})."),

    # --------------------------------------------------------------------------------------------
    H2("power", "Einschalten"),
    P("Versorgen Sie das Display über das USB-Kabel mit Strom. Es startet sofort und zeigt der Reihe "
      "nach, was es gerade einrichtet. Hinter jedem erledigten Schritt steht „OK“ oder das Ergebnis."),
    FIGS(("p3_1", None, "Start, erster Teil: Bildschirm, Speicher, Berührungssensor, WLAN"),
         ("p3_2", None, "Start, zweiter Teil: Uhrzeit, Standort und Adresse der Statusseite")),
    TAB(["Meldung", "Bedeutung"], [
         ["Setting up TFT / file system / touch",
          "Bildschirm, Speicher und Berührungssensor werden vorbereitet. „NO IMAGES“ hinter dem "
          "Speicher heißt: Die Symbole und Bilder fehlen oder sind veraltet (Kapitel {update})."],
         ["Setting up Wifi",
          "Das Display verbindet sich mit dem WLAN (beim ersten Mal siehe {wifi})."],
         ["Get current time",
          "Die Uhrzeit wird aus dem Internet geholt."],
         ["Get position / Get location",
          "Der Standort und die zugehörige Adresse werden bestimmt (siehe {location})."],
         ["Start webserver",
          "Adresse der Statusseite im Browser (Kapitel {browser}). Notieren Sie sie, wenn Sie die "
          "Statusseite nutzen möchten."],
         ["Lade Wetterdaten",
          "Die ersten Wetterdaten werden geladen. Danach erscheint die Wetterseite."]],
        [173.3, 308.6]),

    # --------------------------------------------------------------------------------------------
    H2("wifi", "WLAN einrichten"),
    P("Beim ersten Start kennt das Display noch kein WLAN. Es öffnet dann ein eigenes "
      "Einrichtungs-WLAN und zeigt dessen Zugangsdaten als QR-Code und als Text an. Dasselbe "
      "geschieht, wenn es das gespeicherte WLAN beim Start etwa 20 Sekunden lang nicht erreicht."),
    FIGS(("p3_3", None, "Links der QR-Code zum Verbinden, rechts der zur Einrichtungsseite"),
         ("p3_4", None, "Die Einrichtungsseite auf dem Smartphone")),
    STEPS([
        "Richten Sie die Kamera Ihres Smartphones auf den linken QR-Code („1. WLAN verbinden“) und "
        "tippen Sie auf die Meldung, die dann erscheint. Das Telefon verbindet sich mit dem "
        "Einrichtungs-WLAN, ohne dass Sie etwas eintippen müssen. Von Hand geht es ebenso: in den "
        "WLAN-Einstellungen das Netzwerk <b>Wetterdisplay-Setup</b> wählen, Passwort "
        "<b>wetter1234</b>.",
        "Die Einrichtungsseite öffnet sich meist von selbst. Falls nicht, scannen Sie den rechten "
        "QR-Code („2. Seite öffnen“) oder rufen im Browser die Adresse <b>http://192.168.4.1</b> auf.",
        "Wählen Sie unter „Netzwerk“ Ihr WLAN aus und geben Sie bei „Passwort“ das zugehörige "
        "WLAN-Passwort ein. Fehlt Ihr WLAN in der Liste, tippen Sie auf „Erneut suchen“.",
        "Tippen Sie auf „Verbinden“. Das Display zeigt „Verbinde mit:“ und den Namen Ihres WLANs.",
        "Klappt die Verbindung, verschwindet das Einrichtungs-WLAN, und das Display startet in der "
        "Regel einmal neu. Klappt sie nicht, erscheint die Einrichtungsseite erneut und nennt den "
        "Grund – meist ein Tippfehler im Passwort."]),
    BOX("Zum QR-Code",
        "Den QR-Code zum Verbinden verstehen die Kameras von Android ab Version 10 und iPhones ab iOS"
        " 11. Ältere Telefone verbinden Sie wie unter Schritt 1 beschrieben von Hand. Halten Sie das "
        "Telefon so, dass der Code etwa die halbe Bildbreite füllt."),
    BOX("Gut zu wissen",
        "Das Display funkt nur im 2,4-GHz-Band; ein reines 5-GHz-WLAN findet es nicht. Die "
        "Zugangsdaten bleiben gespeichert, auch wenn das Display ohne Strom ist. Wie Sie später in "
        "ein anderes WLAN wechseln, steht in Kapitel {wifichange}."),

    # --------------------------------------------------------------------------------------------
    H2("location", "Standort"),
    P("Seinen Standort bestimmt das Display selbst anhand der WLAN-Netze in seiner Umgebung. Dafür "
      "braucht es einen Google-Key (Kapitel {gkey}); ohne ihn gilt der zuletzt gespeicherte Standort,"
      " sonst Hamburg. Der Standort entscheidet, für welchen Ort Wetter, Radar und Luftwerte gelten; "
      "seine Adresse steht oben in der Systeminfo (Kapitel {info}). Er wird gespeichert und etwa "
      "einmal im Monat aufgefrischt. Stimmt er nicht, lässt er sich über die Statusseite neu "
      "bestimmen (Kapitel {maint})."),

    # --------------------------------------------------------------------------------------------
    H2("owkey", "Key für die Wetterdaten"),
    P("Wetter, Vorhersage, Warnungen und Luftqualität liefert OpenWeather. Dafür braucht das Display "
      "einen eigenen Key – eine Zeichenfolge, die Sie dort einmalig anlegen. Solange er fehlt, meldet"
      " der Bildschirm beim Start „OpenWeather-Key fehlt“ und nennt die Adresse, unter der Sie ihn "
      "eintragen. Regenradar, Pollenflug, Wasserstand, Polarlicht und Sternkarte arbeiten auch ohne "
      "ihn."),
    STEPS([
        "Besorgen Sie sich bei <b>OpenWeather</b> einen Key; wie das geht, steht Schritt für Schritt "
        "in Kapitel {owapply}. Mit der dort beschriebenen Obergrenze bleibt er kostenlos.",
        "Rufen Sie die Statusseite des Displays im Browser auf (Kapitel {status}) und gehen Sie zum "
        "Bereich „Zugangsdaten“.",
        "Fügen Sie den Key bei „OpenWeather-Key“ ein und klicken Sie auf „Prüfen und speichern“. Beim"
        " allerersten Mal fragt die Seite, ob sie den sicheren Speicher einrichten darf – was das "
        "bedeutet, steht in Kapitel {creds}.",
        "Besteht der Key die Prüfung, holt das Display sofort die Wetterdaten. Lehnt OpenWeather ihn "
        "ab, warten Sie etwas: Ein neuer Key gilt erst nach bis zu zwei Stunden."]),

    # --------------------------------------------------------------------------------------------
    H2("owapply", "OpenWeather-Key beantragen"),
    P("Für die Wetterdaten brauchen Sie bei OpenWeather ein Konto und das Abo „One Call API“. Darin "
      "sind 1000 Abrufe am Tag kostenlos, jeder weitere kostet 0,0015 US-Dollar; eine Grundgebühr "
      "gibt es nicht. Das Display braucht rund 150 Abrufe am Tag. Weil das Abo auch mehr erlaubt, "
      "verlangt OpenWeather ein Zahlungsmittel – mit der Obergrenze aus Schritt 4 wird trotzdem nie "
      "etwas berechnet. Die Seiten von OpenWeather sind englisch; die Schaltflächen stehen hier so, "
      "wie sie dort heißen (Stand Dezember 2026)."),
    STEPS([
        "Legen Sie unter <b>home.openweathermap.org/users/sign_up</b> ein Konto an und bestätigen Sie"
        " den Link in der E-Mail, die OpenWeather danach schickt.",
        "Öffnen Sie <b>openweathermap.org/price</b>, wählen Sie „One Call API“ und schließen Sie das "
        "Abo ab („Subscribe“); dabei geben Sie eine Karte oder ein anderes Zahlungsmittel an. Das Abo"
        " gilt für alle Versionen der One Call API, auch für die Version 3.0, die das Display "
        "benutzt. Früher hieß es „One Call by Call“.",
        "Unter <b>API keys</b> in Ihrem Konto (home.openweathermap.org/api_keys) steht bereits ein "
        "Key mit dem Namen „Default“. Nehmen Sie ihn, oder legen Sie dort einen eigenen an, etwa "
        "„Wetterdisplay“. Ein neuer Key gilt erst nach bis zu zwei Stunden.",
        "Gehen Sie in Ihrem Konto zu <b>Billing plans</b>. Dort steht die Tagesgrenze für die One "
        "Call API, ab Werk 2000 Abrufe. Setzen Sie sie auf <b>1000</b> und speichern Sie.",
        "Tragen Sie den Key auf der Statusseite ein (Kapitel {owkey}). Nach einem Tag zeigt „Billing "
        "plans“ unter „View usage statistics“, wie viele Abrufe es waren: rund 150."]),
    TAB(["Abruf", "Wann", "Am Tag"], [
         ["Wetter, Vorhersage, Warnungen (One Call API)",
          "alle 10 Minuten, dazu einmal bei jedem Start und bei jeder Prüfung eines Keys",
          "rund 150"],
         ["Luftqualität (Air Pollution API)",
          "alle 30 Minuten, solange die Seite Luft &amp; Pollen eingeschaltet ist; im kostenlosen "
          "Grundtarif enthalten",
          "48"],
         ["Nach einem Fehler",
          "Wetter nach einer Minute erneut, Luftqualität nach fünf Minuten",
          "Wetter: bis zu 1440"]],
        [150.3, 240, 91.6]),
    WARN("Ohne Obergrenze kann es Geld kosten",
        "Ab Werk lässt OpenWeather 2000 Abrufe am Tag zu. Bei einer Störung – etwa wenn OpenWeather "
        "Antworten schickt, die das Display nicht lesen kann – fragt das Display jede Minute neu, bis"
        " zu 1440-mal am Tag. Über 1000 kostet jeder Abruf 0,0015 US-Dollar; so kämen bis zu 0,66 "
        "Dollar am Tag oder 20 Dollar im Monat zusammen. Mit der Grenze 1000 lehnt OpenWeather jeden "
        "weiteren Abruf ab und berechnet nichts. Das Display zeigt dann die letzten Werte, bis die "
        "Zählung um Mitternacht Weltzeit (UTC) neu beginnt – in Deutschland um 1 Uhr, im Sommer um 2 "
        "Uhr."),
    BOX("Gut zu wissen",
        "OpenWeather rechnet am Ende jedes Abo-Monats ab, was über die freien Abrufe hinausging; mit "
        "der Grenze 1000 ist das nichts. Die Statistik unter „Billing plans“ zeigt, ob das Display "
        "ungewöhnlich oft fragt. Geben Sie den Key nicht weiter: Wer ihn kennt, kann damit Ihre "
        "freien Abrufe aufbrauchen."),

    # --------------------------------------------------------------------------------------------
    H2("gkey", "Google-Key beantragen"),
    P("Der Google-Key ist freiwillig (Kapitel {location}). Mit ihm nutzt das Display zwei Dienste von"
      " Google: die <b>Geolocation API</b>, die aus den WLAN-Netzen in der Umgebung den Standort "
      "bestimmt, und die <b>Geocoding API</b>, die die Adresse dazu nennt. Jeder der beiden ist bis "
      "10 000 Abrufe im Monat kostenlos, darüber kosten 1000 Abrufe 5 US-Dollar. Das Display braucht "
      "von jedem nur wenige im Monat; Google verlangt trotzdem ein Rechnungskonto mit Zahlungsmittel."
      " Die Menüpunkte stehen hier so, wie die englische Google Cloud Console sie nennt; die Adressen"
      " führen in jeder Sprache an die richtige Stelle (Stand Dezember 2026)."),
    STEPS([
        "Melden Sie sich mit einem Google-Konto unter <b>console.cloud.google.com</b> an und stimmen "
        "Sie beim ersten Mal den Nutzungsbedingungen zu. Legen Sie über die Projektauswahl oben links"
        " ein neues Projekt an („New project“), etwa mit dem Namen „Wetterdisplay“.",
        "Verknüpfen Sie das Projekt mit einem Rechnungskonto (<b>Billing</b>). Haben Sie noch keins, "
        "legen Sie es dabei an und geben eine Karte an. Neue Kunden bekommen ein Testguthaben; für "
        "das Display spielt es keine Rolle, denn es bleibt auch danach unter den freien Abrufen.",
        "Schalten Sie in der <b>API Library</b> (console.cloud.google.com/apis/library) die "
        "„Geolocation API“ und die „Geocoding API“ ein: suchen, anklicken, „Enable“.",
        "Legen Sie unter <b>Keys &amp; Credentials</b> "
        "(console.cloud.google.com/google/maps-apis/credentials) mit „Create credentials“ › „API key“"
        " einen Key an und beschränken Sie ihn gleich: bei „API restrictions“ „Restrict key“ wählen, "
        "nur „Geolocation API“ und „Geocoding API“ ankreuzen, speichern. Eine Beschränkung auf Ihre "
        "Internetadresse („Application restrictions“) lassen Sie weg: Die meisten Anschlüsse bekommen"
        " immer wieder eine neue, und dann lehnt Google den Key ab.",
        "Begrenzen Sie die Abrufe unter <b>Quotas</b> "
        "(console.cloud.google.com/google/maps-apis/quotas): „Geolocation API“ wählen, bei den "
        "Abrufen am Tag („Requests per day“) auf „Edit“ klicken, <b>20</b> eintragen und mit „Submit "
        "request“ bestätigen. Dasselbe für die „Geocoding API“.",
        "Tragen Sie den Key auf der Statusseite bei „Google-Key“ ein (Kapitel {creds}). Das Display "
        "prüft ihn mit je einem Abruf beider Dienste und benutzt ihn, wenn es den Standort das "
        "nächste Mal bestimmt. Soll das sofort geschehen, klicken Sie unter „Wartung“ auf „Standort "
        "neu bestimmen“ (Kapitel {maint})."]),
    TAB(["Abruf", "Wann", "Je Dienst"], [
         ["Standort und Adresse",
          "beim Start, wenn der gespeicherte Standort älter als 30 Tage ist oder das Display in einem"
          " anderen WLAN steht, und nach „Standort neu bestimmen“",
          "ein Abruf"],
         ["Prüfung des Keys",
          "beim Speichern auf der Statusseite",
          "ein Abruf"],
         ["Nach einem Fehler",
          "Findet das Display keine Adresse, fragt es beim nächsten Start erneut",
          "einer je Start"]],
        [118.3, 286, 77.6]),
    P("Im Alltag kommen so ein bis drei Abrufe im Monat zusammen."),
    WARN("Warum die Grenze von 20 am Tag",
        "Findet das Display keine Adresse, versucht es das bei jedem Start erneut. Startete es wegen "
        "einer Störung alle paar Minuten neu, wären das Hunderte Abrufe am Tag und bald mehr als die "
        "10 000 freien im Monat. Mit 20 am Tag sind es höchstens 620 im Monat. Zusätzlich können Sie "
        "unter „Billing“ › „Budgets &amp; alerts“ ein Budget mit E-Mail-Warnung anlegen, etwa über 1 "
        "Euro. Es warnt aber nur und hält keine Abrufe an."),
    BOX("Was dabei übertragen wird",
        "Zum Bestimmen des Standorts erfährt Google die Kennungen (MAC-Adressen), Kanäle und "
        "Signalstärken der WLAN-Netze, die das Display empfängt, und die Internetadresse Ihres "
        "Anschlusses; für die Adresse den gefundenen Standort. Ohne Google-Key fragt das Display bei "
        "Google nichts an."),

    # --------------------------------------------------------------------------------------------
    H2("fakey", "FlightAware-Key beantragen"),
    P("Dieser Key ist freiwillig. Er hilft nur auf der Seite Flugzeuge (Kapitel {flights}): Kennen "
      "die freien Quellen hexdb.io und adsbdb.com Start und Ziel eines Flugzeugs nicht, fragt das "
      "Display damit FlightAware nach dem Flugplan. Der Tarif „Personal“ der Schnittstelle "
      "<b>AeroAPI</b> hat keine Grundgebühr; Abfragen für 5 US-Dollar im Monat sind frei, danach "
      "kostet jede 0,005 US-Dollar. Die Seiten von FlightAware sind englisch; die Schaltflächen "
      "stehen hier so, wie sie dort heißen (Stand Dezember 2026)."),
    WARN("Zuerst die Erlaubnis einholen",
        "Der Tarif „Personal“ ist nur für private Zwecke da. Seine Lizenz (Stand Juli 2026) verlangt "
        "außerdem eine schriftliche Erlaubnis von FlightAware, wenn man die Daten zusammen mit "
        "Echtzeit-Flugdaten eines anderen Anbieters nutzt oder dessen Lücken damit füllt. Genau das "
        "tut das Display: Die Positionen kommen von adsb.fi. Fragen Sie deshalb beim Support von "
        "FlightAware nach, bevor Sie den Key eintragen."),
    STEPS([
        "Legen Sie unter <b>flightaware.com/account/join</b> ein kostenloses Konto an und bestätigen "
        "Sie den Link in der E-Mail, die FlightAware danach schickt.",
        "Öffnen Sie <b>flightaware.com/commercial/aeroapi</b>, gehen Sie zum Vergleich der Tarife und"
        " klicken Sie in der Spalte „Personal“ auf „Get started“. Folgen Sie den Schritten: Lizenz "
        "annehmen und eine Karte angeben. Sie wird nur belastet, wenn ein Monat mehr als die freien 5"
        " US-Dollar kostet.",
        "Melden Sie sich an und wählen Sie oben <b>My AeroAPI</b> › <b>API Keys</b>. Steht dort noch "
        "kein Key, legen Sie mit „Add API Key“ einen an, etwa mit dem Namen „Wetterdisplay“, und "
        "kopieren Sie ihn. Fehlt die Seite bei einem neuen Abo, hilft der Support von FlightAware.",
        "Fügen Sie den Key auf der Statusseite unter „Zugangsdaten“ bei „FlightAware-Key (AeroAPI)“ "
        "ein und klicken Sie auf „Prüfen und speichern“ (Kapitel {creds}). Die Prüfung ist eine echte"
        " Abfrage.",
        "Unter „Einstellungen“ steht, wie oft das Display am Tag höchstens fragt: ab Werk 30-mal "
        "(Kapitel {flights}). Darunter sehen Sie, wie viele Abfragen es heute waren und wie viele "
        "Strecken sie gebracht haben."]),
    TAB(["Abfrage", "Wann", "Kosten"], [
         ["Strecke suchen",
          "beim Antippen eines Flugzeugs, wenn die freien Quellen keine passende Strecke kennen",
          "0,005 US-Dollar"],
         ["Prüfung des Keys",
          "beim Speichern auf der Statusseite; zählt nicht zur Tagesgrenze",
          "0,005 US-Dollar"],
         ["Im Monat höchstens",
          "bei 30 Abfragen an jedem von 31 Tagen",
          "4,65 US-Dollar"]],
        [118.3, 272, 91.6]),
    WARN("Die Grenze setzt das Display, nicht FlightAware",
        "Bei FlightAware lässt sich kein Höchstbetrag einstellen. Bleiben Sie deshalb bei höchstens "
        "30 Abfragen am Tag; mit 100, dem größten Wert, wären es bis zu 15,50 US-Dollar im Monat, "
        "davon 5 frei. Benutzen Sie den Key nicht zugleich für andere Programme: Deren Abfragen kennt"
        " das Display nicht. Mit 0 fragt es gar nicht."),
    BOX("Was dabei übertragen wird",
        "FlightAware erfährt das Kennzeichen des angetippten Flugzeugs, sonst seine Flugnummer, und "
        "die Internetadresse Ihres Anschlusses, nicht aber Ihren Standort. Ohne FlightAware-Key fragt"
        " das Display dort nichts an."),

    # --------------------------------------------------------------------------------------------
    H2("sensor", "Sensor für das Raumklima anschließen", page=True),
    P("Temperatur und Luftfeuchte im Raum misst ein kleiner Sensor, den Sie mit vier Leitungen an den I2C-Anschluss des "
      "Boards anschließen. Das Display kennt zwei Arten und erkennt beim Start von selbst, welche da ist. Ohne Sensor "
      "läuft alles andere genauso, nur die Innenwerte und der Lüftungshinweis fehlen."),
    TAB(["Sensor", "Misst im Raum"], [
         ["BME280",
          "Temperatur, Luftfeuchte und Luftdruck"],
         ["SCD4x (SCD40, SCD41 oder SCD43)",
          "Temperatur, Luftfeuchte und CO2. Damit rät das Display auch dann zum Lüften, wenn die Luft verbraucht ist "
          "(Kapitel {inbox})."]],
        [173.3, 308.6]),
    STEPS([
        "Trennen Sie das Display vom Strom.",
        "Verbinden Sie am Sensor und am Board jeweils 3,3 V, GND, SDA und SCL miteinander. Richten Sie sich nach der "
        "Beschriftung, nicht nach den Farben der Kabel; die Tabelle nennt den Anschluss Ihres Boards.",
        "Schalten Sie das Display wieder ein. Nach einigen Sekunden stehen auf der Wetterseite unter <b>Innen</b> die Werte."]),
    TAB(["Board", "Anschluss", "SDA", "SCL"], [
         ["Waveshare ESP32-S3-Touch-LCD-5, -5B und -7", "I2C", "GPIO 8", "GPIO 9"],
         ["Waveshare ESP32-S3-Touch-LCD-7C", "I2C", "GPIO 47", "GPIO 48"],
         ["Elecrow CrowPanel Advance 7\" mit ESP32-S3", "I2C-OUT", "GPIO 15", "GPIO 16"],
         ["Elecrow CrowPanel Advanced 7\", 9\" mit ESP32-P4", "I2C-OUT", "GPIO 45", "GPIO 46"],
         ["Eigenbau mit ILI9488 (480 × 320)", "frei verdrahtet", "GPIO 41", "GPIO 42"]],
        [232, 89.9, 80, 80]),
    WARN("3,3 Volt, nicht 5 Volt",
        "Nicht jede Sensorplatine verträgt 5 Volt. Beim Waveshare ESP32-S3-Touch-LCD-7 lässt sich die Spannung am "
        "I2C-Anschluss umschalten: Stellen Sie sie auf 3,3 Volt. Bei den Waveshare-Displays mit 5 Zoll sind 3,3 Volt ab Werk "
        "eingestellt."),
    BOX("Wenn unter Innen Striche bleiben",
        "Das Display sucht den Sensor nur beim Start; starten Sie es also neu, wenn Sie ihn erst danach angeschlossen haben. "
        "Ein BME280 muss auf die Adresse 0x76 eingestellt sein (SDO an GND), unter 0x77 findet ihn das Display nicht. Ein "
        "BMP280 sieht fast genauso aus, misst aber keine Luftfeuchte und geht nicht. Sind beide Arten angeschlossen, gilt der SCD4x."),
    P("Setzen Sie den Sensor nicht direkt an die warme Rückseite des Displays, sonst zeigt er zu viel Temperatur und zu wenig "
      "Feuchte an. Ein Stück Kabel dazwischen hilft."),

    # ============================================================================================
    H1("use", "Bedienung"),
    P("Das Display hat keine Tasten. Alles geschieht mit zwei Gesten auf dem Bildschirm."),

    # --------------------------------------------------------------------------------------------
    H2("swipe", "Wischen: die Seite wechseln"),
    TAB(["Geste", "Wirkung"], [
         ["Nach links oder rechts wischen",
          "Wechselt zwischen Wetter, Regenradar, Stunden, Wasserstand und Flugzeugen, die einen Kreis"
          " bilden. Abgeschaltete Seiten (Kapitel {pagesel}) werden übersprungen."],
         ["Auf der Wetterseite nach unten wischen",
          "Raumklima – die Seite schiebt sich von oben herein."],
         ["Auf der Wetterseite nach oben wischen",
          "Luft &amp; Pollen – die Seite schiebt sich von unten herein."],
         ["Zurück zur Wetterseite",
          "Auf Raumklima nach oben wischen, auf Luft &amp; Pollen nach unten. Seitliches Wischen "
          "führt von beiden Seiten ebenfalls zur Wetterseite."]],
        [183.3, 298.6]),

    # --------------------------------------------------------------------------------------------
    H2("tap", "Tippen: die zweite Ansicht"),
    TAB(["Seite", "Kurzes Antippen bewirkt"], [
         ["Wetter",
          "Ein Tipp auf den <b>Tagesbogen</b> mit der Uhr zeigt Angaben zum Display selbst (Kapitel "
          "{info}), ein Tipp auf <b>Außen</b> Regen und Frost der nächsten 24 Stunden (Kapitel "
          "{outbox}). Ein Tipp auf <b>Innen</b> zeigt die Einzelheiten zum Lüften, solange dort das "
          "Fenster steht (Kapitel {inbox}). Ein Tipp auf die <b>letzte Spalte</b> mit dem Stern "
          "öffnet die Sternkarte (Kapitel {stars}); ist dort das Polarlicht-Symbol zu sehen, öffnet "
          "die rechte Hälfte der Spalte stattdessen die Einzelheiten zum Polarlicht (Kapitel "
          "{aurora}). Ein weiterer Tipp schließt die Fenster, die Sternkarte schließt das X oben "
          "rechts. Steht ganz oben ein rotes Band, öffnet ein Tipp darauf die amtliche Warnung; der "
          "nächste Tipp erledigt sie (Kapitel {nina})."],
         ["Regenradar",
          "Hält den Radarfilm an oder lässt ihn weiterlaufen. Ein Tipp auf den roten Warnbalken zeigt"
          " die Einzelheiten der Wetterwarnung; ein weiterer Tipp schließt sie."],
         ["Stunden",
          "Wechselt zwischen 24 und 48 Stunden."],
         ["Wasserstand",
          "Wechselt zwischen den nächsten zwei Tagen und der ganzen Vorhersage."],
         ["Raumklima",
          "Wechselt den Zeitraum: 24 Stunden, 7 Tage, 1 Jahr."],
         ["Luft &amp; Pollen",
          "Wechselt die Pollenvorhersage zwischen heute und morgen."],
         ["Flugzeuge",
          "Ein Tipp auf ein Flugzeug öffnet ein Fenster mit seinen Daten; der nächste Tipp schließt "
          "es (Kapitel {flights})."]],
        [115.3, 366.6]),
    P("Zwei Hilfen auf dem Bildschirm erleichtern die Orientierung: Unten rechts steht, was der "
      "nächste Tipp bewirkt, zum Beispiel „tippen: 48 h“. Oben rechts zeigt auf den Seiten Stunden, "
      "Wasserstand, Raumklima und Luft &amp; Pollen ein kleines Punktmuster, wo Sie sich gerade "
      "befinden."),
    BOX("Wenn eine Geste nicht ankommt",
        "Wischen Sie zügig und einigermaßen gerade – eine Fingerbreite Weg genügt. Sehr langsames "
        "Ziehen (länger als etwa eine Sekunde) und schräges Wischen wertet das Display nicht als "
        "Geste. Tippen heißt: kurz antippen, nicht gedrückt halten."),

    # --------------------------------------------------------------------------------------------
    H2("night", "Nachtmodus"),
    P("Auf Wunsch schaltet das Display jede Nacht seine Hintergrundbeleuchtung aus, zum Beispiel von "
      "23:00 bis 7:00 Uhr. Eingeschaltet und eingestellt wird der Nachtmodus auf der Statusseite "
      "(siehe unten). Das Display arbeitet im Dunkeln weiter und holt seine Daten wie gewohnt."),
    TAB(["Während der Nacht", "Wirkung"], [
         ["Tippen auf den dunklen Bildschirm",
          "Die Beleuchtung geht an. Dieser Tipp löst sonst nichts aus."],
         ["Weiter tippen oder wischen",
          "Solange die Beleuchtung an ist, lässt sich das Display bedienen wie am Tag: Wischen "
          "wechselt die Seite, Tippen öffnet deren zweite Ansicht (Kapitel {tap})."],
         ["Nichts tun",
          "Nach der eingestellten Zeit ohne Berührung (voreingestellt 2 Minuten) wird es von selbst "
          "wieder dunkel. Jede Berührung beginnt diese Zeit von vorn."],
         ["Amtliche Warnung",
          "Eine schwere Warnung (Kapitel {nina}) schaltet die Beleuchtung ein. Sie bleibt an, bis die"
          " Warnung erledigt oder aufgehoben ist. "
          "Welche Warnungen das Licht einschalten dürfen, stellen Sie auf der Statusseite ein "
          "(Kapitel {nina})."]],
        [173.3, 308.6]),
    P("Am Ende der Nacht geht die Beleuchtung von selbst wieder an. Startet das Display mitten in der"
      " Nacht neu, etwa nach einem Stromausfall, wird es dunkel, sobald es die Uhrzeit aus dem "
      "Internet hat."),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) steht dafür der Bereich „Nachtmodus“:"),
    FIG("night", width=443),
    TAB(["Feld", "Bedeutung"], [
         ["Nachtmodus",
          "Schaltet den Nachtmodus ein oder aus. Ab Werk ist er aus."],
         ["Beginn, Ende",
          "Ab wann die Beleuchtung aus- und ab wann sie wieder angeht. Die Zeit darf über Mitternacht"
          " reichen, etwa 23:00 bis 07:00. Gleiche Zeiten bedeuten: keine Nacht."],
         ["Wieder dunkel nach",
          "Wie viele Minuten (1 bis 60) die Beleuchtung in der Nacht nach der letzten Berührung an "
          "bleibt."]],
        [144.3, 337.6]),

    # ============================================================================================
    H1("weather", "Die Wetterseite"),

    # --------------------------------------------------------------------------------------------
    H2("wx", "Überblick"),
    P("Die Startseite: links oben der Tagesbogen mit Uhr und Datum, rechts daneben die Werte draußen "
      "und drinnen, darunter die Vorhersage für heute und die drei folgenden Tage."),
    FIG("weather", width=384),
    LEG([
        "Der <b>Tagesbogen</b>: Die Sonne steht dort, wo der Tag gerade ist. Links unten steht der "
        "Sonnenaufgang, rechts der Sonnenuntergang.",
        "Uhrzeit und Datum. Ein Tipp auf den Bogen zeigt Angaben zum Display selbst (Kapitel {info}).",
        "<b>Außen</b>: die Temperatur draußen, neben dem Wort die Luftfeuchte. Ein Tipp zeigt die "
        "nächsten 24 Stunden (Kapitel {outbox}).",
        "<b>Wind</b>: Der rote Pfeil steht dort, woher der Wind weht (oben = Norden); die Zahl ist die "
        "Windstärke in Beaufort.",
        "Ab wann oder bis wann es <b>regnet</b>; daneben erscheint bei Bedarf ein Symbol für <b>Frost</b> "
        "oder <b>Glätte</b> (Kapitel {outbox}).",
        "<b>Innen</b>: Temperatur und Luftfeuchte vom angeschlossenen Sensor, mit CO2-Sensor auch der "
        "CO2-Wert (Kapitel {inbox}).",
        "Heute und die drei folgenden Tage",
        "Das Wetter des Tages",
        "Der Wind des Tages: die Stärke in Beaufort; das rote Dreieck steht dort, woher er weht.",
        "Höchste und tiefste Temperatur",
        "Erwarteter Niederschlag in Millimetern. Bleibt es trocken, steht dort nichts.",
        "Der <b>Mond</b> mit seiner Phase, darunter der nächste Auf- und Untergang, der frühere oben. "
        "Ein Tipp öffnet die Sternkarte (Kapitel {stars})."], split=6),
    P("Steht neben <b>Innen</b> ein kleines <b>Fenster</b>, ist Lüften empfohlen (Kapitel {inbox}). "
      "Links neben dem Wort <b>Mond</b> steht immer ein kleiner <b>Stern</b> für die Sternkarte; ist in "
      "der Nacht Polarlicht möglich, erscheint rechts davon ein <b>Polarlicht-Symbol</b> (Kapitel "
      "{aurora}). Ein <b>rotes Band</b> ganz oben ist eine amtliche Warnung (Kapitel {nina})."),
    P("Symbol und Menge gehören zusammen: Zeigt das Symbol eines Tages Regen oder Schnee, steht auch "
      "eine Menge darunter, unter 1 mm mit einer Nachkommastelle. Nur ein Gewitter kann ohne Menge "
      "angekündigt sein. Bei Regen und Schauern sagt auch die Zahl der <b>Tropfen</b>, wie viel an dem Tag fällt: einer unter "
      "2 mm, zwei unter 5 mm, drei unter 20 mm, fünf ab 20 mm. <b>Luftdruck</b> und <b>Taupunkt</b> – die Temperatur, unter der Flächen "
      "beschlagen – zeigt die Seite Raumklima (Kapitel {climate})."),
    H3("Das Wetter hinter dem Bogen"),
    P("Hinter dem Tagesbogen ist das Wetter gemalt, das gerade herrscht: Sonne, Wolken, Nachthimmel, "
      "Nebel, Schnee und Gewitter, ab Windstärke 5 mit treibenden Blättern. Regen sehen Sie als Tropfen "
      "an einer Fensterscheibe: Je stärker es regnet, desto mehr und größere Tropfen laufen herunter, "
      "und desto dunkler wird der Himmel."),
    FIG("skies", width=481.9, cap="Der Himmel hinter dem Bogen bei sechs Wetterlagen (erfundene Werte)"),
    P("Diesen Wetterhimmel haben beide CrowPanel und alle Displays von Waveshare mit 800 × 480 "
      "Bildpunkten, also 5 Zoll, 7 Zoll und 7C. Auf dem CrowPanel mit ESP32-P4 ziehen auch Wolken und Nebel; auf den "
      "anderen stehen sie still, und nur was fällt, weht oder blitzt, bewegt sich. Auf den "
      "übrigen Displays ist der Bogen einfarbig blau, der Himmel dahinter schwarz."),
    P("Ab und zu zieht ein Gast durch diesen Himmel, etwa ein Heißluftballon oder nachts eine Eule "
      "(Kapitel {guests})."),
    H3("Am Abend und in der Nacht"),
    P("Nach Sonnenuntergang steht der <b>Mond</b> am Bogen, solange er über dem Horizont ist: links "
      "unten sein Aufgang, rechts sein Untergang. Die letzte Spalte heißt dann <b>Sonne</b> und nennt "
      "den nächsten Sonnenauf- und -untergang. Steht kein Mond am Himmel, wandert ein heller Punkt vom "
      "Sonnenuntergang zum Sonnenaufgang, und der Mond behält seine Spalte."),
    FIG("weather_night", width=233.9, side=True, cap="Nachts steht der Mond am Bogen. Ein Tipp auf ihn öffnet ebenfalls die "
        "Sternkarte."),
    P("Die Spalte „Heute“ zeigt nach Sonnenuntergang nur noch, was bis Mitternacht kommt: Das Symbol "
      "steht für die nasseste Stunde oder, wenn es trocken bleibt, für die laufende; die Menge ist der "
      "Niederschlag bis Mitternacht. Bei klarem oder aufgelockertem Himmel, Nebel und Schauern steht "
      "der <b>Mond</b> statt der Sonne im Symbol."),
    FIG("night_symbols", width=240, cap="Einige der Nachtsymbole", side=True),
    H3("Auf dem kleinsten Display"),
    P("Mit 480 × 320 Bildpunkten ist für den Bogen kein Platz. Oben stehen das Datum und die vier Tage, "
      "darunter Innen, Außen mit dem Wind, der Mond und die Uhr mit Sonnenauf- und -untergang. Die "
      "Luftfeuchte steht hier unter der Temperatur. Ein Tipp auf die Uhr zeigt die Angaben zum Display; "
      "sonst wirkt ein Tipp wie auf den größeren."),
    FIG("weather_small", width=190, side=True, cap="Die Wetterseite auf dem Display mit 480 × 320 Bildpunkten"),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Einstellungen“, nur bei Displays mit "
      "Wetterhimmel:"),
    TAB(["Feld", "Bedeutung"], [
         ["Wetterhimmel animieren",
          "Ab Werk „ein“. Bei „aus“ zeigt der Himmel weiter das Wetter von jetzt, steht aber still."],
         ["Geschwindigkeit der Animation",
          "Wie schnell sich alles bewegt: 25 bis 200 Prozent, 100 ist normal."]],
        [144.3, 337.6]),
    P("Wer durch den Himmel zieht und wie oft, stellt der Bereich „Gäste am Himmel“ ein (Kapitel {guests})."),
    H3("Woher die Daten kommen"),
    P("Wetter, Vorhersage, Wind sowie Auf- und Untergang von Sonne und Mond kommen von OpenWeather, alle "
      "zehn Minuten – häufiger erneuert OpenWeather sie ohnehin nicht. Dafür braucht das Display einen "
      "Key (Kapitel {owkey}). Die Werte unter <b>Innen</b> misst der angeschlossene Sensor. Abschalten lässt "
      "sich die Wetterseite nicht."),

    # --------------------------------------------------------------------------------------------
    H2("inbox", "Innen: Raumklima und Lüften", page=True),
    P("Unter <b>Innen</b> steht, was der angeschlossene Sensor im Raum misst: neben dem Wort die Luftfeuchte "
      "mit zwei blauen Tropfen davor, darunter die Temperatur. Rechts neben der Luftfeuchte erscheint ein "
      "kleines <b>Fenster</b>, wenn Lüften empfohlen ist; ein Tipp auf diesen Bereich zeigt dann die "
      "Einzelheiten. Wie sich die Werte über Stunden, Tage und ein Jahr "
      "entwickelt haben, zeigt die Seite Raumklima (Kapitel {climate}). Ohne Sensor stehen dort und "
      "hier Striche; wie Sie einen anschließen, steht in Kapitel {sensor}."),
    H3("Geräte mit CO2-Sensor"),
    P("Ist statt eines BME280 ein SCD4x angeschlossen (Kapitel {sensor}), misst das Display auch CO2. "
      "Es zeigt dann zusätzlich, wie verbraucht die Luft"
      " im Raum ist: Menschen atmen CO2 aus, und je höher der Wert steigt, desto eher lassen "
      "Konzentration und Wohlbefinden nach. Gemessen wird in ppm (Teilchen je Million); frische "
      "Außenluft hat gut 400 ppm."),
    FIG("inside", width=190, side=True, cap="Innen mit CO2-Sensor: oben die Luftfeuchte, unten rechts der CO2-Wert. Das Fenster rät "
        "zum Lüften, hier in Orange, weil der CO2-Wert erhöht ist."),
    TAB(["Farbe", "CO2-Wert", "Bedeutung"], [
         ["Grün",
          "unter 1000 ppm",
          "Gute Luft."],
         ["Gelb",
          "1000 bis 2000 ppm",
          "Erhöht – bei Gelegenheit lüften. Die Empfehlung lautet „Lüften, CO2“ mit der Dauer, das "
          "Fenster auf der Wetterseite ist orange."],
         ["Rot",
          "ab 2000 ppm",
          "Hoch – jetzt lüften. Die Empfehlung lautet „Lüften! CO2 hoch“ mit der Dauer, das Fenster "
          "ist rot."]],
        [67.3, 125, 289.6]),
    H3("Lüftungshinweis"),
    P("Das Display rät zum Lüften, wenn die Luft im Raum verbraucht ist (bei Geräten mit CO2-Sensor, "
      "siehe oben) oder wenn der Raum zu feucht ist und die Luft draußen trockener. Auf der "
      "Wetterseite erscheint dann neben <b>Innen</b> ein kleines <b>Fenster</b>; seine Farbe nennt den "
      "Grund. Ist nichts zu tun, bleibt die Stelle leer."),
    P("Den vollständigen Hinweis mit der empfohlenen Dauer zeigen die Seite Raumklima (Kapitel "
      "{climate}), die Statusseite und Home Assistant – und die Einzelheiten, die ein Tipp auf Innen "
      "öffnet (unten):"),
    TAB(["Hinweis", "Bedeutung", "Fenster"], [
         ["Lüften! CO2 hoch · 5 min",
          "CO2 über der Grenze „hoch“ (siehe oben)",
          "rot"],
         ["Lüften, CO2 · 10 min",
          "CO2 über der Grenze „erhöht“",
          "orange"],
         ["Lüften trocknet · 15 min",
          "Raumluft über 60 % relativer Feuchte, und draußen ist die Luft deutlich trockener",
          "grün"],
         ["Lüften befeuchtet",
          "Raumluft über 60 %, draußen aber noch feuchter – besser später lüften",
          "–"],
         ["Kurz lüften: trocken",
          "Raumluft unter 35 %; Lüften würde sie weiter austrocknen",
          "–"],
         ["Kein Lüftbedarf",
          "nichts davon trifft zu",
          "–"]],
        [150.3, 272, 59.6]),
    P("Die <b>Dauer</b> richtet sich nach der Außentemperatur, wie bei der üblichen Empfehlung zum "
      "Stoßlüften: unter 0 °C 5 Minuten, bis 10 °C 10 Minuten, bis 15 °C 15, bis 20 °C 20 und darüber"
      " 25 Minuten. Je kälter es draußen ist, desto schneller ist die Luft im Raum ausgetauscht."),
    P("Für die <b>Feuchte</b> vergleicht das Display, wie viel Wasser die Luft drinnen und draußen "
      "tatsächlich enthält (absolute Feuchte in g/m³). Unterschiede unter 0,5 g/m³ zählen nicht. "
      "Zwischen 35 und 60 % relativer Feuchte gilt der Raum als in Ordnung: Dann meldet das Display "
      "keinen Bedarf, auch wenn die Luft draußen trockener ist – im Winter ist sie das fast immer. "
      "CO2 hat Vorrang: Ist der Wert erhöht, rät das Display unabhängig von der Feuchte zum Lüften."),
    BOX("Gut zu wissen",
        "Der Hinweis gilt für den Raum, in dem das Display steht. Nach dem Duschen oder Kochen lohnt "
        "kurzes Lüften in Bad und Küche auch dann, wenn das Display keinen Bedarf meldet."),
    H3("Die Einzelheiten"),
    P("Solange das Fenster neben <b>Innen</b> zu sehen ist, öffnet ein Tipp auf diesen Bereich die "
      "Einzelheiten. Sie bleiben offen, bis Sie erneut tippen – auch wenn Sie zwischendurch auf eine "
      "andere Seite wischen –, und frischen sich alle zehn Sekunden auf."),
    FIG("vent", width=300, cap="Die Einzelheiten zum Lüften bei erhöhtem CO2-Wert"),
    LEG([
        "Die Empfehlung mit Dauer in der Farbe des Fensters. Während gelüftet wird, steht hier "
        "„Fenster offen“.",
        "Drinnen und draußen nebeneinander: Temperatur, relative und absolute Feuchte, Taupunkt und –"
        " bei Geräten mit CO2-Sensor – der CO2-Wert in der Farbe seines Bereichs. Für draußen steht "
        "dort der übliche Wert der Außenluft, etwa 420 ppm. Eine relative Feuchte über 60 % oder "
        "unter 35 % ist orange.",
        "Die letzten drei Stunden: der CO2-Wert mit den beiden Grenzen, wenn er den Ausschlag gibt, "
        "sonst die absolute Feuchte drinnen (gelb) und draußen (blau). Eine blaue gepunktete Linie "
        "markiert, wann das Lüften begonnen hat.",
        "Warum gelüftet werden sollte und wie – oder, solange gelüftet wird, der Lüftungsverlauf "
        "(siehe unten).",
        "Wann zuletzt gelüftet wurde und wie lange, sonst die beiden CO2-Grenzen. Rechts, was der "
        "nächste Tipp bewirkt: Er schließt die Einzelheiten."]),
    H3("Der Lüftungsverlauf"),
    P("Das Display merkt selbst, wenn ein Fenster geöffnet wird: Fällt der CO2-Wert deutlich – um "
      "mindestens 100 ppm unter den höchsten Wert der letzten zehn Minuten – und sinkt er weiter, "
      "beginnt der Lüftungsverlauf. Geräte ohne CO2-Sensor erkennen das Lüften daran, dass die "
      "Temperatur um 0,7 °C fällt. Steigt der CO2-Wert wieder um 40 ppm über den tiefsten Punkt oder "
      "erholt sich die Temperatur, gilt das Fenster als geschlossen. Solange gelüftet wird, stehen "
      "unter der Tabelle zum Beispiel diese drei Zeilen:"),
    LINES("<b>Gelüftet wird seit 6 min, empfohlen sind 10 min</b><br/><b>CO2 1340 auf 760 ppm · 21.8 "
          "auf 20.1 °C</b><br/><b>Noch etwa 3 min, bis CO2 unter 600 ppm liegt</b>"),
    P("Die Restzeit schätzt das Display aus dem bisherigen Abfall des CO2-Werts, sobald etwa zwei "
      "Minuten gelüftet wurde. Grün folgt dann „Die Luft ist wieder gut – Fenster schließen“, wenn "
      "der Wert 400 ppm unter der Grenze „erhöht“ liegt (bei der Voreinstellung also unter 600 ppm, "
      "mindestens aber bei 550 ppm), oder „Empfohlene Dauer erreicht – Fenster schließen“, wenn die "
      "Dauer um ist und der CO2-Wert unter der Grenze „erhöht“ liegt. Ist der Raum um 3 °C "
      "kälter geworden, steht dort in Orange „Der Raum kühlt aus – Fenster schließen“."),
    BOX("Zur Erkennung",
        "Ob gelüftet wird, schließt das Display aus den Messwerten – einen Fensterkontakt hat es "
        "nicht. Ein weit geöffnetes Fenster erkennt es zuverlässig, ein gekipptes oft nicht. Verlässt"
        " jemand den Raum, sinkt der CO2-Wert nur langsam; das zählt nicht als Lüften."),
    H3("Einstellungen"),
    P("Geräte mit CO2-Sensor haben auf der Statusseite (Kapitel {status}) den Bereich „CO2-Sensor“:"),
    FIG("p33_2", width=390),
    TAB(["Feld", "Bedeutung"], [
         ["Grenze „erhöht“, Grenze „hoch“",
          "Ab welchem CO2-Wert die Anzeige gelb und ab welchem sie rot wird. Voreinstellung: 1000 und"
          " 2000 ppm."],
         ["Höhe über dem Meer",
          "Die Höhe Ihres Wohnorts in Metern. Der Sensor braucht sie, um richtig zu messen; in "
          "höheren Lagen zeigt er sonst zu wenig an."],
         ["Temperatur-Offset",
          "Gleicht die Eigenerwärmung des Sensors aus. Zeigt das Display mehr an als ein Thermometer "
          "daneben, erhöhen Sie den Wert um den Unterschied."]],
        [144.3, 337.6]),
    H3("Woher die Daten kommen"),
    P("Alle Werte unter Innen misst der angeschlossene Sensor. Aus dem Internet kommen nur die Werte für "
      "draußen, mit denen der Lüftungshinweis vergleicht: von OpenWeather, alle zehn Minuten."),

    # --------------------------------------------------------------------------------------------
    H2("outbox", "Außen: Regen und Frost", page=True),
    P("Unter der Außentemperatur steht auf der Wetterseite, was kommt: mit einem <b>Schirm</b>, ob und "
      "wann es in den nächsten zwölf Stunden regnet oder schneit, daneben, was die <b>Nacht</b> bringt: "
      "Frost, bereifte Scheiben oder Glätte. Bleibt es trocken und frostfrei, ist die Zeile leer. Beides "
      "rechnet das Display aus der Wettervorhersage aus, die es ohnehin alle zehn Minuten holt."),
    FIG("outside", width=481.9, cap="Außen bei vier Wetterlagen (erfundene Werte)"),
    P("Die <b>Form</b> sagt, worum es geht, die <b>Farbe</b>, was zu tun ist: <b>Grün</b> heißt "
      "nichts, <b>Gelb</b> einplanen, <b>Orange</b> aufpassen, <b>Rot</b> Gefahr. <b>Blau</b> ist nur"
      " eine Auskunft."),
    H3("Brauche ich einen Schirm?"),
    TAB(["", "Bedeutung", "Erscheint, wenn …", "Text daneben"], [
         [IMG("p27_2", 30.0, 30.0),
          "Schirm mitnehmen",
          "es jetzt trocken ist und der Regen in einer bis zwölf Stunden beginnt",
          "„Regen ab“ mit dem Beginn"],
         [IMG("p27_3", 30.0, 30.0),
          "Gleich regnet es",
          "der Regen in der nächsten Stunde beginnt",
          "„Regen ab“ mit dem Beginn auf die Minute"],
         [IMG("p27_4", 30.0, 30.0),
          "Es regnet",
          "es jetzt regnet oder schneit",
          "„Regen bis“ mit dem Ende; ohne Uhrzeit dauert es länger als zwölf Stunden"],
         [IMG("p27_5", 30.0, 30.0),
          "Gewitter",
          "in den nächsten sechs Stunden ein Gewitter vorhergesagt ist – auch wenn es schon regnet",
          "„Gewitter ab“ mit dem Beginn; ist es da, „Gewitter bis“"],
         [IMG("p27_1", 30.0, 30.0),
          "Kein Schirm nötig",
          "es mindestens zwölf Stunden trocken bleibt",
          "nur im Fenster der nächsten 24 Stunden; auf der Wetterseite bleibt die Stelle leer"]],
        [42.3, 108, 172, 159.6], valign="MIDDLE"),
    P("Statt „Regen“ steht dort „Schnee“ oder „Schneeregen“, wenn es damit beginnt. Reicht der Platz "
      "neben einem Frostsymbol nicht, entfällt das Wort, zum Beispiel „bis 04:00“."),
    P("Eine Stunde zählt als <b>nass</b>, wenn mindestens 0,2 mm Niederschlag mit mindestens 30 % "
      "Wahrscheinlichkeit vorhergesagt sind. Für die nächste Stunde gilt die Vorhersage Minute für "
      "Minute, wie auf der Seite Regenradar (Kapitel {radar}); eine Pause unter zehn Minuten beendet "
      "einen Schauer nicht."),
    BOX("Gut zu wissen",
        "Kein Schirm auf der Wetterseite heißt: Es bleibt mindestens zwölf Stunden trocken. Nur kurz "
        "nach dem Einschalten kann er fehlen, weil noch keine Vorhersage geladen ist."),
    H3("Was bringt die Nacht?"),
    P("Dieses Symbol steht rechts vom Schirm oder, wenn es trocken bleibt, an seiner Stelle. Es "
      "erscheint nur bei Bedarf und nur von 15 Uhr bis 10 Uhr am nächsten Morgen. Die Zahl daneben ist "
      "die tiefste Temperatur bis 10 Uhr."),
    TAB(["", "Bedeutung", "Erscheint, wenn …"], [
         [IMG("p28_1", 30.0, 30.0),
          "Frost",
          "es auf 0 °C oder darunter abkühlt, die Scheiben aber wohl frei bleiben. Schützen Sie "
          "empfindliche Pflanzen und den Wasserhahn draußen."],
         [IMG("p28_2", 30.0, 30.0),
          "Scheiben kratzen",
          "Autoscheiben in einer klaren, windarmen Nacht bereifen. Das geschieht schon, wenn die Luft"
          " noch ein paar Grad über null hat."],
         [IMG("p28_3", 30.0, 30.0),
          "Glätte möglich",
          "bei höchstens 1 °C Regen oder Schnee fällt, oder wenn es innerhalb von sechs Stunden nach "
          "Regen oder Schnee friert."],
         [IMG("p28_4", 30.0, 30.0),
          "Gefrierender Regen",
          "gefrierender Regen vorhergesagt ist. Wege und Straßen werden dann schlagartig "
          "spiegelglatt."]],
        [42.3, 118, 321.6], valign="MIDDLE"),
    P("Trifft mehreres zu, erscheint das Wichtigere: zuerst das rote Dreieck, dann das orange, das "
      "Auto und zuletzt der Schneekristall. Zwischen 10 und 15 Uhr erscheinen nur die beiden "
      "Dreiecke, und zwar für die Stunden bis 20 Uhr."),
    P("<b>Scheiben</b> strahlen unter klarem Himmel Wärme ab und werden kälter als die Luft, um bis "
      "zu 5 °C. Wolken und Wind verringern den Unterschied; ab Windstärke 5 oder bei Sonne ist er "
      "null. Reif erwartet das Display, wenn die Scheibe auf 0 °C oder darunter abkühlt und dabei den"
      " Taupunkt unterschreitet."),
    WARN("Kein Dreieck ist keine Entwarnung",
        "Nachgerechnet am Hamburger Wetter von 2011 bis 2022, gab es in knapp drei von vier Nächten "
        "mit dem Auto-Symbol wirklich Reif. Glatteis ist schwerer vorherzusehen: Nur etwa jeden "
        "dritten Glatteistag hätte das Dreieck angekündigt. Achten Sie deshalb auch auf die "
        "Wetterwarnungen (Kapitel {radar}) und auf die Straße selbst."),
    H3("Die nächsten 24 Stunden"),
    P("Ein Tipp auf <b>Außen</b> öffnet ein Fenster, das die beiden Symbole in Worte fasst und die "
      "nächsten 24 Stunden als Diagramm zeigt. Ein weiterer Tipp schließt es; nach einer Minute oder "
      "beim Wechsel der Seite schließt es sich von selbst. Sein Rahmen hat die Farbe des wichtigeren "
      "der beiden Symbole."),
    FIG("outlook", width=448, cap="Das Fenster an einem Winterabend: Es bleibt trocken, aber am Morgen sind die Scheiben "
        "bereift (erfundene Werte)"),
    LEG([
        "Der <b>Schirm</b> in Worten, zum Beispiel „ab 17:00“, „jetzt, bis 19:00“ oder „trocken bis "
        "morgen 16:00“. Statt „Regen“ steht davor „Schneeregen“, „Schnee“ oder „Gewitter“, je "
        "nachdem, womit es beginnt.",
        "Die <b>Nacht</b> in Worten: die tiefste Temperatur mit Uhrzeit oder ab wann es glatt werden "
        "kann. Vor 15 Uhr steht hier „Vorschau ab 15:00“; droht schon am Tag Glätte, heißt die Zeile "
        "„Straße“.",
        "Ein Hinweis: was dahintersteckt oder was zu tun ist.",
        "Die <b>Temperatur</b> als Linie, über 0 °C gelb, darunter hellblau, mit dem höchsten und dem"
        " tiefsten Wert. Die gestrichelte Linie liegt bei 0 °C; sie fehlt, wenn es weit davon "
        "entfernt bleibt. Dunkelblau hinterlegt ist die Nacht.",
        "Blaue Balken: der <b>Niederschlag</b> je Stunde.",
        "Der Streifen: grün für trockene, blau für nasse Stunden. Darunter stehen die Uhrzeiten.",
        "Die Niederschlagsmenge der ganzen 24 Stunden; rechts, was der nächste Tipp bewirkt."]),
    FIGS(("outlook_day", 234, "Am frühen Nachmittag: Regen von 17 bis 20 Uhr, die Vorschau auf die Nacht folgt ab 15 "
            "Uhr"),
         ("outlook_ice", 234, "An einem Winterabend mit Regen: Glätte ist ab 19 Uhr möglich")),

    # --------------------------------------------------------------------------------------------
    H2("aurora", "Polarlicht", page=True),
    P("Bei starkem Weltraumwetter ist auch in Norddeutschland Polarlicht zu sehen – tief am "
      "Nordhorizont, oft nur als grünlicher oder rötlicher Schimmer. Das Display verfolgt dafür die "
      "Vorhersage des Kp-Index, die das Space Weather Prediction Center der US-Wetterbehörde NOAA "
      "herausgibt. Ist in der kommenden Nacht ein Kp-Wert von 5 oder mehr zu erwarten, erscheint auf "
      "der Wetterseite in der letzten Spalte rechts neben dem Wort <b>Mond</b> – oder <b>Sonne</b> – ein "
      "Polarlicht-Symbol. Sonst bleibt die Stelle leer."),
    FIG("moon", width=100, side=True, cap="Die letzte Spalte der Wetterseite mit dem Stern für die Sternkarte (links, Kapitel "
        "{stars}) und dem Polarlicht-Symbol (rechts)"),
    TAB(["Symbol", "Bedeutung"], [
         ["grün bis violett, hohe Vorhänge",
          "Kp 6 oder mehr in der Nacht: gute Chancen"],
         ["türkis, niedrigere Vorhänge",
          "Kp 5: Polarlicht möglich"],
         ["mit grauer Wolke davor",
          "Der Himmel ist zu 75 % oder mehr bedeckt – das Polarlicht wird wohl verdeckt."],
         ["kein Symbol",
          "Kp unter 5: in Norddeutschland nicht zu erwarten"]],
        [170.3, 311.6]),
    P("Als <b>Nacht</b> zählen die Stunden, in denen die Sonne mehr als 12° unter dem Horizont steht."
      " Maßgeblich ist der höchste Kp-Wert, der für diese Zeit vorhergesagt ist; für die Wolken das "
      "Mittel der Wettervorhersage über die Nacht. Ist es schon dunkel, zählt die Bewölkung von "
      "jetzt."),
    H3("Die Einzelheiten"),
    P("Solange das Symbol zu sehen ist, öffnet ein Tipp auf die rechte Hälfte der Spalte die "
      "Einzelheiten; ein weiterer Tipp schließt sie. Nach einer Minute oder beim Wechsel der Seite "
      "schließen sie sich von selbst."),
    FIG("aurora", width=360, cap="Die Einzelheiten zum Polarlicht bei guten Chancen in der Nacht"),
    LEG([
        "Die Aussicht für die Nacht – oder, wenn es schon dunkel ist, für jetzt und die Nacht: gute "
        "Chancen, möglich oder nicht zu erwarten.",
        "Kp jetzt: der aktuelle Wert, ab Kp 5 mit der Stufe der NOAA-Skala für geomagnetische Stürme "
        "(G1 bis G5), und in Klammern, ob er gemessen, geschätzt oder vorhergesagt ist.",
        "Kp heute Nacht: der höchste vorhergesagte Wert in der Dunkelheit mit seinem Zeitfenster von "
        "drei Stunden.",
        "Dunkel: von wann bis wann es dunkel genug ist; ist es schon dunkel, „jetzt bis …“.",
        "Wolken: jetzt und im Mittel der Nacht, nach der Wettervorhersage.",
        "Der Kp-Verlauf von 12 Stunden zurück bis 48 Stunden voraus in Drei-Stunden-Schritten. "
        "Gefüllte Balken sind gemessen oder geschätzt, hohle vorhergesagt; grün ab Kp 6, türkis ab Kp"
        " 5. Die dunkelblauen Flächen sind die Nächte, die weiße Linie ist jetzt, die gestrichelten "
        "Linien liegen bei Kp 5 und 6.",
        "Fußzeile: wann die Vorhersage geladen wurde. Rechts, was der nächste Tipp bewirkt."]),
    P("Das Display holt die Vorhersage alle 15 Minuten. In Home Assistant (Kapitel {mqtt}) erscheinen"
      " der Kp-Index jetzt und heute Nacht, die Aussicht als Text und der Schalter „Polarlicht "
      "möglich“. Er ist an, wenn es dunkel ist, der Kp-Wert jetzt 5 oder mehr beträgt und der Himmel "
      "zu weniger als 75 % bedeckt ist – ein guter Anlass für eine Benachrichtigung aufs Telefon."),
    BOX("Wo und wann schauen",
        "Am besten an einem dunklen Ort mit freier Sicht nach Norden, fern von Straßenlaternen. "
        "Polarlicht kommt oft in Schüben von einigen Minuten; Smartphone-Kameras zeigen es meist "
        "deutlicher als das Auge. Der Kp-Index ist eine Vorhersage: Auch bei hohen Werten bleibt der "
        "Himmel manchmal leer."),

    # --------------------------------------------------------------------------------------------
    H2("stars", "Sternkarte", page=True),
    P("In der letzten Spalte der Wetterseite steht neben dem Wort <b>Mond</b> – oder <b>Sonne</b> – immer "
      "ein kleiner Stern (Abbildung in Kapitel {aurora}). Ein Tipp auf die Spalte öffnet die Sternkarte: "
      "den ganzen Himmel über Ihrem Standort, wie er gerade aussieht – mit Sternen, Sternbildern, "
      "Planeten, Mond, Sonne und Satelliten. Steht nachts der Mond am Tagesbogen, geht es auch mit einem "
      "Tipp auf ihn. Ist das Polarlicht-Symbol zu sehen, öffnet die rechte Hälfte der Spalte dessen "
      "Einzelheiten; dann tippen Sie auf die linke Hälfte."),
    FIG("p22_1", cap="Die Sternkarte am frühen Morgen, die ISS ist ausgewählt"),
    LEG([
        "Titel, die Uhrzeit der Karte und bis zu welcher Helligkeit Sterne gezeigt werden (siehe "
        "unten). Auf dem kleinsten Display heißt der Titel kurz „Himmel“.",
        "Planeten: der Mond und die Planeten über dem Horizont, jeder in seiner Farbe auf der Karte.",
        "Die Karte: Der Rand ist der Horizont, die Mitte der Punkt senkrecht über Ihnen; die "
        "gepunkteten Kreise liegen 30° und 60° hoch. Norden ist oben und – weil man nach oben schaut "
        "– Osten links. Sterne sind in ihrer Farbe gezeichnet, Sternbilder als Linien, Planeten mit "
        "einem Ring, der Mond mit seiner Phase, die Sonne mit Strahlen. Die Farbe des Himmels folgt "
        "der Dämmerung.",
        "Die Auswahl: ein gelber Kreis um das angetippte Objekt. Satelliten sind Rauten; die "
        "gepunktete Linie zeigt ihre Bahn in den nächsten zehn Minuten.",
        "Satelliten über dem Horizont, die von der Sonne beschienenen zuerst, dann nach Höhe; die "
        "Zahl in Klammern zählt alle. Passen nicht alle hin, steht unten zum Beispiel „+3 weitere“.",
        "ISS sichtbar: die nächsten Überflüge, bei denen die Raumstation zu sehen ist, mit Uhrzeit "
        "und größter Höhe. Mehr dazu auf der nächsten Seite.",
        "Das ausgewählte Objekt: Name, Höhe über dem Horizont und Himmelsrichtung, dazu bei Planeten "
        "die Helligkeit, beim Mond der beleuchtete Teil, bei Satelliten die Entfernung und ob sie zu "
        "sehen sind.",
        "Die Rauten: Weiße Satelliten werden von der Sonne beschienen und sind am dunklen Himmel zu "
        "sehen, graue stehen im Erdschatten. Am Tag sind alle hellblau.",
        "Das X schließt die Sternkarte und führt zurück zur Wetterseite."]),
    P("Ein <b>Tipp</b> auf ein Symbol in der Karte oder auf einen Namen in einer der beiden Listen "
      "wählt das Objekt aus; ein Tipp daneben hebt die Auswahl auf. Die Karte zeichnet sich alle zehn"
      " Sekunden neu, damit die Satelliten weiterziehen. Nach zehn Minuten oder beim Wechsel der "
      "Seite schließt sie sich von selbst."),
    P("Welche Satelliten gezeigt werden – ab Werk die ISS, die chinesische Raumstation Tiangong und "
      "das Hubble-Teleskop –, stellen Sie auf der Statusseite ein (siehe unten). Die Bahndaten kommen"
      " einmal am Tag von CelesTrak; die Positionen rechnet das Display selbst aus."),
    H3("Wann die ISS zu sehen ist"),
    P("Gehört die ISS zu den gewählten Satelliten, stehen rechts unter „ISS sichtbar“ ihre nächsten "
      "Überflüge: nach Tagen geordnet die Uhrzeit, zu der sie auftaucht, und wie hoch sie dabei "
      "höchstens steht. Je nach Display passen drei oder vier in die Liste."),
    P("Aufgeführt ist nur, was man mit bloßem Auge sehen kann: Der Himmel ist dunkel, die Station "
      "wird von der Sonne beschienen, und sie steht mindestens eine Minute lang 10° oder höher. Die "
      "meisten ihrer rund sechs Überflüge am Tag fallen deshalb weg; manchmal vergehen mehrere Tage "
      "ohne einen einzigen. Das Display rechnet zehn Tage voraus."),
    P("Ein <b>Tipp</b> auf einen Überflug öffnet die Vorschau. Die Karte zeigt dann den Himmel, wie "
      "er zu dieser Zeit aussehen wird:"),
    FIG("p23_1", cap="Vorschau auf einen Überflug am nächsten Morgen"),
    LEG([
        "„Vorschau“ mit Wochentag und Uhrzeit in Gelb: Die Karte gilt für den Augenblick, in dem die "
        "ISS am höchsten zu sehen ist, nicht für jetzt.",
        "Der Weg der ISS: golden, solange sie zu sehen ist, grau gepunktet, solange sie im "
        "Erdschatten fliegt. Die weißen Punkte markieren volle Minuten, der Pfeil die Flugrichtung; "
        "die Uhrzeiten nennen Anfang, höchsten Punkt und Ende.",
        "Der gewählte Überflug ist gelb hinterlegt. Überflüge ab 40° Höhe stehen weiß, flachere "
        "bläulich.",
        "Wohin Sie schauen müssen: wie lange und von wann bis wann die ISS zu sehen ist, dann "
        "Himmelsrichtung und Höhe beim Auftauchen (ab), am höchsten Punkt (max) und beim Verschwinden"
        " (bis)."]),
    P("Ein weiterer Tipp auf denselben Überflug oder auf eine andere Stelle führt zurück zum jetzigen"
      " Himmel, ein Tipp auf einen anderen Überflug zeigt diesen."),
    BOX("Zu den Uhrzeiten",
        "Das Display berechnet die Überflüge täglich mit frischen Bahndaten neu. Je weiter einer in "
        "der Zukunft liegt, desto eher verschiebt er sich noch, denn die Bahn der ISS wird von Zeit "
        "zu Zeit angehoben. Schauen Sie deshalb am selben Tag noch einmal nach."),
    BOX("Satelliten beobachten",
        "Satelliten sind nur zu sehen, wenn der Himmel dunkel ist, sie selbst aber noch Sonnenlicht "
        "abbekommen – meist in den ersten zwei Stunden nach Sonnenuntergang und vor Sonnenaufgang. "
        "Die ISS ist dann heller als jeder Stern. Verschwindet ein Satellit mitten am Himmel, ist er "
        "in den Erdschatten eingetreten."),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Einstellungen“:"),
    TAB(["Feld", "Bedeutung"], [
         ["Sternkarte: Sterne bis Größe",
          "Bis zu welcher Helligkeit die Sternkarte (siehe oben) Sterne zeigt, in Größenklassen von 1"
          " bis 5,5: Je größer die Zahl, desto schwächere Sterne kommen hinzu. Voreinstellung: 4, "
          "etwa so viele, wie man am Stadthimmel sieht."],
         ["Satelliten",
          "Welche Satelliten die Sternkarte zeigt: keine, nur die ISS, ISS, Tiangong und Hubble "
          "(Voreinstellung) oder die rund 160 hellsten. Ohne die ISS entfallen auch ihre Überflüge "
          "(siehe oben)."],
         ["Weitere Satelliten",
          "Bis zu acht zusätzliche Satelliten über ihre NORAD-Katalognummer, durch Kommas getrennt – "
          "zum Beispiel 25544 für die ISS. Die Nummern stehen etwa auf celestrak.org."]],
        [144.3, 337.6]),
    H3("Woher die Daten kommen"),
    P("Die Bahndaten der Satelliten kommen einmal am Tag von CelesTrak; daraus rechnet das Display "
      "ihre Positionen und die Überflüge der ISS. Sterne, Sternbilder, Planeten, Mond und Sonne "
      "rechnet es ganz selbst aus (Sternkatalog: Yale Bright Star Catalogue, Sternbildlinien: "
      "d3-celestial). Fehlen die Bahndaten noch, steht auf der Karte „warte auf Bahndaten“; das "
      "Display versucht es nach zwei Stunden erneut."),

    # --------------------------------------------------------------------------------------------
    H2("info", "Systeminfo", page=True),
    P("Ein Tipp auf den <b>Tagesbogen</b> der Wetterseite – auf dem kleinsten Display auf die Uhr – öffnet "
      "ein Fenster mit Angaben zum Display selbst: für welchen Ort es Daten zeigt, welche Firmware darauf "
      "läuft, wie es im Netzwerk zu erreichen ist und wie aktuell seine Daten sind. Die Adresse des "
      "Standorts steht oben in der Mitte (Kapitel {location}). Die Werte laufen jede Sekunde mit. Ein "
      "weiterer Tipp schließt das Fenster; nach einer Minute oder beim Wechsel der Seite schließt es sich "
      "von selbst."),
    FIG("info", width=400, cap="Das Fenster auf dem 7-Zoll-Display von Waveshare (erfundene Werte)"),
    LEG([
        "Die <b>Firmware</b>: ihre Versionsnummer und in Klammern der genaue Stand des Programms; ein"
        " „+“ dahinter heißt, dass danach noch etwas geändert wurde. Darunter steht, wann sie gebaut "
        "wurde und für welches Gerät: der Prozessor und die Ausführung des Displays.",
        "Der <b>Takt</b> des Prozessors (CPU) und der beiden Speicherbausteine Flash und PSRAM.",
        "Der freie <b>Speicher</b>, beim RAM auch der niedrigste Stand seit dem Start, und die "
        "Temperatur des <b>Chips</b> jetzt und beim Start.",
        "Das <b>Netzwerk</b>: Name und Empfangsstärke des WLANs. Je näher der Wert an null liegt, "
        "desto besser: Grün reicht bis −70 dBm, Orange bis −80 dBm, darunter ist er rot. IP-Adresse "
        "und mDNS-Name führen im Browser zur Statusseite (Kapitel {status}). MQTT ist die Verbindung "
        "zu Home Assistant (Kapitel {mqtt}).",
        "Die <b>Laufzeit</b> seit dem letzten Start. Den PSRAM-Test darunter gibt es nur auf dem "
        "7-Zoll-Display 7C von Waveshare und dem CrowPanel mit ESP32-S3: Es prüft laufend seinen "
        "Speicher, und die Zahl der Fehler sollte null sein.",
        "Der <b>Datenstand</b>: wann jede Quelle zuletzt Daten geliefert hat. Grün ist aktuell; "
        "orange heißt, dass mindestens zwei Abrufe hintereinander ausgefallen sind. „--:--“ bedeutet:"
        " noch nichts geladen, „aus“: abgeschaltet (Kapitel {pagesel}).",
        "Der <b>QR-Code</b> öffnet die Statusseite auf einem Smartphone, das im selben WLAN ist."]),
    BOX("Wenn die Laufzeit unerwartet kurz ist",
        "Dann hat das Display von selbst neu gestartet. Den Grund nennt das Protokoll auf der "
        "Statusseite (Kapitel {settings}) ganz am Anfang, auf Englisch hinter „reset reason“: "
        "„brownout“ deutet auf ein zu schwaches Netzteil oder USB-Kabel hin, „PANIC“ und „watchdog“ "
        "auf eine Störung. Einmal ist das kein Grund zur Sorge. Sehen Sie bald nach: Ist das "
        "Protokoll voll, fallen seine ältesten Zeilen weg."),

    # --------------------------------------------------------------------------------------------
    H2("nina", "Amtliche Warnungen", page=True),
    P("Gibt es für Ihren Standort eine Warnung des Bevölkerungsschutzes – etwa vor Rauch, "
      "verunreinigtem Trinkwasser, einer Bombenentschärfung oder Hochwasser –, erscheint ganz oben auf "
      "der Wetterseite ein <b>rotes Band</b>. Zeigt das Display gerade eine andere "
      "Seite, wechselt es dorthin. Es sind die Meldungen, die auch die Warn-App NINA zeigt. "
      "Wetterwarnungen gehören nicht dazu, sie stehen auf der Seite Regenradar (Kapitel {radar})."),
    FIG("warning", width=481.9, cap="Das rote Band auf der Wetterseite und das Fenster, das ein Tipp darauf öffnet (erfundenes "
        "Beispiel)"),
    LEG([
        "Das Band mit der schwersten Warnung. Eine Zahl am rechten Rand, etwa „+2“, heißt: Es gibt "
        "noch zwei weitere.",
        "Die Warnstufe: Gefahreninformation, Gefahr, Erhebliche Gefahr oder Extreme Gefahr. Rechts "
        "die Seite, wenn der Text mehrere füllt.",
        "Wovor gewarnt wird, darunter wer warnt, seit wann und, falls angegeben, bis wann.",
        "Das betroffene Gebiet und wie weit es entfernt ist – oder dass das Display darin steht.",
        "Der ganze Text und was zu tun ist. <b>Nach oben wischen</b> blättert weiter, nach unten "
        "zurück.",
        "Ein <b>Tipp</b> irgendwo ins Fenster schließt es und erledigt die Warnung: Das Band "
        "verschwindet oder zeigt die nächste. Ohne Berührung schließt sich das Fenster nach fünf "
        "Minuten von selbst; die Warnung gilt dann nicht als erledigt, und das Band bleibt."]),
    P("Das Band verschwindet auch von selbst, sobald die Warnung aufgehoben wird (Entwarnung) oder "
      "abgelaufen ist. Eine erledigte Warnung bleibt weg, auch nach einem Neustart; wird sie "
      "aktualisiert, erscheint sie als neue. Angezeigt wird, was Ihren Standort betrifft oder "
      "höchstens fünf Kilometer entfernt ist. Auf der Statusseite stehen alle geltenden Warnungen "
      "ganz oben, auch die erledigten; dort lassen sie sich auch abschalten (siehe unten)."),
    WARN("Kein Ersatz für andere Warnungen",
        "Das Display fragt alle drei Minuten nach und braucht dazu Strom, WLAN und Internet. "
        "Verlassen Sie sich nicht allein darauf: Achten Sie auf Sirenen, Radio, Warnungen auf dem "
        "Handy und Durchsagen."),
    BOX("Was dabei übertragen wird",
        "Abgefragt werden alle Warnungen für Ihren Landkreis und die Kreise in der Nähe. Ob eine Sie "
        "betrifft, rechnet das Display selbst aus. Nur um die Kreise zu finden, erfährt das Bundesamt"
        " für Kartographie und Geodäsie einmal Ihren Standort, auf etwa einen Kilometer gerundet."),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Seiten und Warnungen“:"),
    TAB(["Feld", "Bedeutung"], [
         ["Katastrophenwarnungen (NINA)",
          "Schaltet die amtlichen Warnungen (siehe oben) ein oder aus. Sind sie aus, fragt das "
          "Display sie nicht ab."],
         ["Dunkles Display einschalten",
          "Welche Warnungen die Beleuchtung einschalten dürfen, wenn sie aus ist: keine, nur schwere "
          "– das sind „Erhebliche Gefahr“ und „Extreme Gefahr“ – oder jede. Voreinstellung: nur "
          "schwere."],
         ["Warnungen",
          "Wie viele Warnungen gerade gelten, für welche Landkreise das Display nachfragt und wann es"
          " das zuletzt getan hat."]],
        [144.3, 337.6]),
    P("Wie eine schwere Warnung den Nachtmodus durchbricht, steht in Kapitel {night}."),

    # --------------------------------------------------------------------------------------------
    H2("guests", "Gäste am Himmel"),
    P("Durch den Himmel hinter dem Tagesbogen zieht ab und zu ein Gast: Möwen, ein Heißluftballon, ein Schiff "
      "auf der Elbe, nachts eine Eule oder ein Drache. Wer kommt, hängt vom Wetter, von der Uhrzeit und von der "
      "Jahreszeit ab. Es kommt immer nur einer, und nach einer Pause von einigen Minuten ein anderer."),
    FIG("guests", width=481.9, cap="Neun der 51 Gäste (erfundene Werte)"),
    P("Gäste gibt es auf allen Displays mit Wetterhimmel (Kapitel {wx}), solange die Wetterseite zu sehen ist "
      "und der Himmel sich bewegt. Diese bringt das Display mit:"),
    TAB(["Wann", "Wer"], [
         ["Am Tag, das ganze Jahr",
          "Möwen, Hund am Baum, Katze und Maus; bis Windstärke 6 Eichhörnchen und Dachs mit Propellermütze, bis "
          "Windstärke 8 der Airbus Beluga. Ab 5 °C bis Windstärke 7 stiehlt eine Möwe ein Fischbrötchen."],
         ["Tag und Nacht",
          "Schiff auf der Elbe; bis Windstärke 7 ein Hubschrauber; bei klarem oder wolkigem Himmel ein "
          "Verkehrsflugzeug. Nachts sehen Sie vor allem ihre Lichter."],
         ["Am Tag, je nach Jahreszeit",
          "Bussard (März bis September), Segelflugzeug und Heißluftballon (ab April, der Ballon morgens bis 10 Uhr "
          "und ab 17:30 Uhr bei wenig Wind), Mauersegler (1. Mai bis 5. August), ein Drachen an der Schnur (September "
          "bis November bei Windstärke 4 bis 5), Storch mit Bündel (1. März bis 20. August, bis Windstärke 6), Entenfamilie "
          "(April bis Juli), Gänse (zur Zugzeit im Frühjahr und im Herbst)"],
         ["Ab 30 °C",
          "Kamelkarawane, Flamingo-Schwimmreifen und Eis am Fallschirm, am Tag bis Windstärke 5"],
         ["In der Nacht",
          "Eule, feuerspeiender Drache, Fledermäuse (April bis Oktober, ab 7 °C), Sternschnuppen (bei klarem Himmel, "
          "besonders viele um den 12. August und den 14. Dezember), bei bedecktem Himmel ein Waschbär an der Mülltonne, ganz "
          "selten ein UFO. Von 23 bis 4 Uhr springen Schäfchen zum Zählen über einen Zaun, wenn es trocken ist."],
         ["In klarer Nacht, wie am echten Himmel",
          "Die Planeten stehen dort, wo sie wirklich sind; ab und zu erscheinen ihre Namen. Die Raumstation ISS zieht "
          "vorbei, wenn sie es draußen gerade sichtbar tut (Kapitel {stars}). Polarlicht erscheint, wenn die Vorhersage "
          "es für möglich hält (Kapitel {aurora})."],
         ["Bei Regen",
          "Am Tag bis Windstärke 6 ein Kind im Friesennerz (ab 4 °C) und ein Frosch mit Blattschirm (März bis Oktober, ab "
          "8 °C), nachts ein Igel mit Laterne (April bis November, bis Windstärke 6), ab Windstärke 6 ein Regenschirm. "
          "Ab 2 mm pro Stunde kommen bis Windstärke 7 ein U-Boot und ein Delfin mit Nachwuchs, ab 8 mm bis Windstärke 8 die Arche Noah, alle bei Tag und Nacht. "
          "Möwen, Enten, Schiff und Hubschrauber kommen auch bei Regen."],
         ["Bei Schnee und Frost",
          "Räumfahrzeug und Schneemann, der seinem Hut nachläuft, wenn es schneit; eine Schlittschuhläuferin am Tag, wenn "
          "es trocken ist, bei -2 °C und darunter, bis Windstärke 6; in trockener Nacht bei "
          "-5 °C und darunter ein Eisbär beim Eisangeln, bis Windstärke 6"],
         ["Im Nebel",
          "Ein Geisterschiff, am Tag auch ein Hirsch. Je dichter der Nebel, desto blasser sind sie."],
         ["Bei Sturm",
          "Wäsche an der Leine, am Tag ab Windstärke 7, wenn es trocken ist; ab Windstärke 9 eine Kuh, auch bei Regen und in der Nacht"],
         ["An besonderen Tagen",
          "Osterhase (Ostersamstag bis Ostermontag), Schafe im Strickpulli (Schafskälte, 4. bis 20. Juni, am Tag bis 12 °C), Hexe (31. Oktober ab 17 Uhr), Weihnachtsschlitten (24. Dezember "
          "ab 17 Uhr), Feuerwerk (Silvester von 18 bis 2 Uhr, um Mitternacht ohne Pause)"]],
        [144.3, 337.6]),
    P("Bei Gewitter bleibt der Himmel leer; nur das Feuerwerk kommt bei jedem Wetter."),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Gäste am Himmel“. Alles wirkt sofort, ohne „Speichern“:"),
    FIG("guest_card", width=481.9, cap="Der Bereich „Gäste am Himmel“ an einem Nachmittag im Mai (Auswahl). Unter jedem Namen steht, ob der "
        "Gast jetzt kommen kann oder was ihm dazu fehlt."),
    TAB(["Feld", "Bedeutung"], [
         ["Wie oft einer kommt",
          "„selten“ alle 8 bis 15 Minuten, „normal“ alle 3 bis 5 (ab Werk), „oft“ alle 1 bis 2. Bei „aus“ kommt keiner, "
          "und nachts fehlen auch die Planeten."],
         ["Haken vor dem Namen",
          "Ohne Haken kommt dieser Gast nicht mehr."],
         ["Zeigen",
          "Holt den Gast gleich auf die Wetterseite, auch wenn er bei diesem Wetter sonst nicht käme."],
         ["Datei",
          "Lädt die Datei des Gastes auf Ihr Gerät, zum Ansehen oder als Vorlage. Die vier mit dem Vermerk „Firmware“ "
          "haben keine."],
         ["Löschen",
          "Entfernt einen eigenen Gast. Mitgelieferte lassen sich nur abschalten."],
         ["Gäste laden",
          "Fügt eigene Gäste hinzu (siehe unten)."]],
        [144.3, 337.6]),
    H3("Eigene Gäste"),
    P("Ein Gast ist eine kleine Textdatei mit der Endung <b>.json</b>. Weitere lassen sich jederzeit laden: Datei "
      "auswählen, auch mehrere oder ein Zip, und auf „Gäste laden“ klicken. Das Display prüft jede Datei und nimmt sie "
      "ohne Neustart auf. Stimmt etwas nicht, steht die Stelle mit dem Grund daneben. Platz ist für 32 eigene Gäste mit "
      "zusammen 160 kB; sie bleiben erhalten, wenn Sie später neue Firmware oder Bilder aufspielen."),
    P("Wie Sie einen Gast selbst zeichnen und bewegen, steht in Anhang {guestdev}, mit einer Befehlsreferenz und "
      "sechs fertigen Beispielen. Abschnitt {gdstart} nennt auch den Editor zum Herunterladen, mit dem Sie einen Gast "
      "vor dem Laden am PC ansehen können."),
    H3("Woher die Daten kommen"),
    P("Die Gäste richten sich nach dem Wetter, das die Wetterseite zeigt, und nach der Uhr. Für ISS, Planeten und "
      "Polarlicht nutzt das Display die Daten der Sternkarte und der Polarlicht-Vorhersage (Kapitel {stars} und "
      "{aurora}). Eigene Abrufe gibt es dafür nicht."),

    # ============================================================================================
    H1("pages", "Die anderen sechs Seiten"),

    # --------------------------------------------------------------------------------------------
    H2("radar", "Regenradar"),
    P("Die Karte zeigt den Niederschlag rund um Ihren Standort als kurzen Film: vom aktuellen Bild in"
      " Fünf-Minuten-Schritten in die Zukunft. Am Ende hält der Film kurz an und beginnt von vorn. "
      "Neue Radarbilder kommen alle fünf Minuten; der Film läuft dabei weiter. Wie weit er reicht, "
      "hängt von der Ausführung des Displays ab (Tabelle bei den Einstellungen unten)."),
    FIG("p11_1"),
    LEG([
        "Fadenkreuz: Ihr Standort, immer in der Kartenmitte",
        "Niederschlag als farbige Flächen – je kräftiger die Farbe, desto stärker regnet oder schneit"
        " es",
        "Warnbalken: amtliche Wetterwarnung mit dem Ende ihrer Gültigkeit. Antippen zeigt die "
        "Einzelheiten. Ohne Warnung fehlt der Balken.",
        "Regen-Ansage für Ihren Standort in der nächsten Stunde: „in 23 min“, „Regen jetzt“ oder "
        "„kein Regen“",
        "Minutenbalken: Regenstärke Minute für Minute für die nächste Stunde; feine Striche teilen "
        "sie in Viertelstunden. Hellblau = leicht, Blau = mäßig, Gelb = stark, Rot = sehr stark. Der "
        "Balken rückt jede Minute weiter; zwischen zwei Abrufen wird er deshalb rechts etwas kürzer. "
        "Ein weißer Zeiger markiert die Uhrzeit des gerade gezeigten Radarbildes; er wandert mit dem "
        "Film nach rechts. Liegt das Bild außerhalb der nächsten Stunde – etwa das Messbild, das "
        "einige Minuten alt ist –, zeigt ein kleiner Pfeil am linken oder rechten Ende in diese "
        "Richtung.",
        "Fußzeile: Uhrzeit des gezeigten Bildes, dahinter „jetzt“ oder bei Vorhersagebildern der "
        "Abstand („+30 min“), die Nummer des Bildes im Film und die Größe des Kartenausschnitts. Die "
        "Angabe in ms ganz rechts ist ein technischer Wert ohne Bedeutung für die Bedienung."]),
    FIGS(("p11_2", None, "Angehalten: Tippen auf die Karte, in der Fußzeile steht „Pause“."),
         ("p11_3", None, "Tippen auf den Warnbalken zeigt die Warnung im Einzelnen."),
         ("p11_4", None, "„veraltet“ oben links: Die Bilder sind nicht mehr aktuell (siehe Text).")),
    P("Solange das erste Bild geladen wird, steht „Lade Regenradar …“ auf dem Bildschirm. Erscheint "
      "oben in Orange eine Zeile, die mit „veraltet“ beginnt, konnte das Display keine neuen Bilder "
      "laden und zeigt vorerst die letzten. Es versucht es jede Minute erneut; die Zeile verschwindet"
      " von selbst, sobald wieder Bilder ankommen."),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Einstellungen“:"),
    TAB(["Feld", "Bedeutung"], [
         ["Radar-Maßstab",
          "Meter je Bildpunkt der Radarkarte. Ein kleinerer Wert holt die Karte näher heran, ein "
          "größerer zeigt mehr Umgebung. Voreinstellung: 300."],
         ["Zeitschritt, Zeitraum",
          "Abstand der Radarbilder und wie weit der Film in die Zukunft reicht. Voreinstellung: 5 "
          "und 60 Minuten, auf manchen Displays weniger (siehe unten)."],
         ["Bilddauer, Endpause",
          "Tempo des Radarfilms: wie lange jedes Bild steht und wie lange der Film am Ende anhält."]],
        [144.3, 337.6]),
    P("Wie viele Radarbilder das Display speichern kann, begrenzt den Zeitraum. So weit reicht der "
      "Film höchstens, mit einem Bild alle fünf Minuten; ein größerer Zeitschritt verlängert ihn, aber "
      "nicht über die zwei Stunden hinaus, die der Wetterdienst vorausberechnet:"),
    TAB(["Display", "Zeitraum"], [
         ["480 × 320 Bildpunkte",
          "2 Stunden"],
         ["800 × 480 Bildpunkte, 7 Zoll (Waveshare 7C)",
          "2 Stunden"],
         ["1024 × 600 Bildpunkte, 7 und 9 Zoll (Elecrow CrowPanel mit ESP32-P4)",
          "60 Minuten"],
         ["800 × 480 Bildpunkte, 5 Zoll, und 7 Zoll (Waveshare ohne „C“)",
          "25 Minuten"],
         ["800 × 480 Bildpunkte, 7 Zoll (Elecrow CrowPanel mit ESP32-S3)",
          "20 Minuten"],
         ["1024 × 600 Bildpunkte, 5 Zoll",
          "5 Minuten"]],
        [337.6, 144.3]),
    H3("Woher die Daten kommen"),
    P("Die Radarbilder kommen vom Deutschen Wetterdienst (DWD), alle fünf Minuten. Die Regen-Ansage "
      "für die nächste Stunde und die Wetterwarnungen kommen mit den Wetterdaten von OpenWeather, "
      "alle zehn Minuten."),
    BOX("Wetterwarnungen",
        "Die Wetterwarnungen gehören zur Seite Regenradar. Ist sie abgeschaltet, zeigt das Display "
        "keine mehr an; auf der Statusseite und in Home Assistant bleiben sie sichtbar."),

    # --------------------------------------------------------------------------------------------
    H2("hourly", "Stunden", page=True),
    P("Der Verlauf der nächsten 24 Stunden – nach einem Tipp der nächsten 48 Stunden. Unter den "
      "Kurven stehen die Uhrzeiten."),
    FIG("p13_1"),
    LEG([
        "Temperatur als gelbe Linie; der Punkt links ist „jetzt“, die Zahlen am linken Rand sind °C",
        "Dunkelblau hinterlegt: die Nacht zwischen Sonnenuntergang und Sonnenaufgang",
        "Blaue Balken: Niederschlag je Stunde in Millimetern",
        "Dünne graue Linie: die Regenwahrscheinlichkeit",
        "Zusammenfassung des gezeigten Zeitraums: tiefste / höchste Temperatur, höchste "
        "Regenwahrscheinlichkeit, Niederschlagssumme und UV-Index; darunter Sonnenaufgang / "
        "Sonnenuntergang"]),
    FIG("p13_2", cap="Nach einem Tipp: die nächsten 48 Stunden mit zwei Nächten"),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Einstellungen“:"),
    TAB(["Feld", "Bedeutung"], [
         ["Stundenkurve glätten",
          "Wie ruhig die Kurven der Seite „Stunden“ gezeichnet werden. Bei 0 laufen sie genau durch "
          "jeden Stundenwert; höhere Zahlen bis 6 glätten das Auf und Ab zunehmend. Die Zahlen unter "
          "den Kurven bleiben davon unberührt."]],
        [144.3, 337.6]),
    H3("Woher die Daten kommen"),
    P("Die Werte kommen mit der Wettervorhersage von OpenWeather, die das Display ohnehin alle zehn "
      "Minuten holt; die Seite braucht keinen eigenen Abruf."),

    # --------------------------------------------------------------------------------------------
    H2("elbe", "Wasserstand", page=True),
    P("Die Seite zeigt den Wasserstand der Elbe am Pegel Hamburg St. Pauli: gemessen in den letzten "
      "Stunden und vom Bundesamt für Seeschifffahrt und Hydrographie (BSH) vorhergesagt für die "
      "nächsten zweieinhalb Tage. Alle Höhen sind Meter über Normalhöhennull (NHN), wie sie auch "
      "Hamburg angibt. Sie liegt rechts neben der Seite Stunden; weil die Reihe ein Kreis ist, "
      "erreichen Sie sie von der Wetterseite aus auch mit zweimal nach rechts wischen."),
    FIG("p19_1", cap="Die Seite Wasserstand bei einer vorhergesagten Sturmflut"),
    LEG([
        "Kopfzeile: Name des Pegels; rechts, wann das BSH die Vorhersage gerechnet hat.",
        "„Jetzt“: der letzte Messwert mit der Tendenz der letzten halben Stunde (steigend, fallend, "
        "Stauwasser). Rechts die Lage für die kommenden Hochwasser: keine Sturmflut, erhöhtes "
        "Hochwasser (ab 1 m über dem mittleren Hochwasser), Sturmflut, schwere oder sehr schwere "
        "Sturmflut.",
        "Die nächsten drei Hoch- (HW) und Niedrigwasser (NW) mit Uhrzeit und Höhe. Ein Hochwasser ab "
        "1 m über dem mittleren Hochwasser steht gelb, ab 1,5 m orange, ab 2,5 m rot.",
        "Die Kurve: gelb gemessen, hellblau vorhergesagt, die weiße Linie ist jetzt. Gestrichelt das "
        "mittlere Hochwasser (MHW) und die Sturmflutgrenze 1,5 m darüber – in St. Pauli +3,65 m NHN "
        "–, bei höheren Vorhersagen auch die Grenze zur schweren Sturmflut. Senkrechte Linien alle "
        "sechs Stunden, um Mitternacht mit dem Wochentag.",
        "Fußzeile: die Datenquelle. Hat das BSH für das Gebiet eine amtliche Warnung ausgegeben, "
        "steht sie hier in Farbe, zum Beispiel „BSH: Sturmflut“. Rechts, was der nächste Tipp "
        "bewirkt."]),
    P("Ein <b>Tipp</b> wechselt zwischen den nächsten zwei Tagen (12 Stunden zurück, 48 voraus) und "
      "allem, was die Vorhersage hergibt (rund 21 Stunden zurück und 63 voraus). Das Display holt die"
      " Daten alle 15 Minuten. Welcher Pegel gezeigt wird, lässt sich auf der Statusseite einstellen "
      "(siehe unten)."),
    BOX("Zu den Sturmflutklassen",
        "Das BSH spricht an der Nordsee von einer Sturmflut, wenn ein Hochwasser 1,5 m über dem "
        "mittleren Hochwasser aufläuft, von einer schweren ab 2,5 m und von einer sehr schweren ab "
        "3,5 m. Das Display ordnet dafür das höchste Hochwasser der BSH-Modellvorhersage ein; ist die"
        " amtliche Warnung des BSH höher, gilt sie. Für Entscheidungen im Ernstfall sind die "
        "Warnungen von BSH, Hamburger Sturmflutwarndienst (WADI) und Katastrophenschutz maßgeblich – "
        "das Display ersetzt sie nicht."),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Einstellungen“:"),
    TAB(["Feld", "Bedeutung"], [
         ["Pegel (BSH-Id)",
          "Der Pegel für die Seite Wasserstand (siehe oben). Voreinstellung: hamburg_st-pauli. Für "
          "einen anderen Pegel tragen Sie den letzten Teil der Adresse seiner Seite auf "
          "wasserstand.bsh.de ein; ein leeres Feld schaltet den Abruf ab."]],
        [144.3, 337.6]),
    H3("Woher die Daten kommen"),
    P("Messwerte und Vorhersage kommen vom Bundesamt für Seeschifffahrt und Hydrographie (BSH), "
      "Lizenz CC BY 4.0, alle 15 Minuten. Bis sie da sind, steht „Warte auf den Wasserstand“ auf der "
      "Seite; steht darunter „Pegel … unbekannt“, stimmt die Pegel-Id nicht."),

    # --------------------------------------------------------------------------------------------
    H2("flights", "Flugzeuge", page=True),
    P("Diese Seite zeigt, was gerade über Ihnen und in der Umgebung fliegt – auf derselben Karte und "
      "im selben Maßstab wie das Regenradar, nur dunkler und ohne Regen. Sie liegt zwischen "
      "Wasserstand und Wetter: Von der Wetterseite aus wischen Sie einmal nach rechts."),
    FIG("p24_1", cap="Flugzeuge in der Umgebung, eines ist angetippt"),
    LEG([
        "Das Fadenkreuz: Ihr Standort, immer in der Kartenmitte. Die gepunkteten Kreise geben die "
        "Entfernung an.",
        "Ein Flugzeug mit seiner Flugnummer. Das Symbol steht für die Art des Flugzeugs (nächste "
        "Seite) und zeigt in Flugrichtung; der Strich davor ist umso länger, je schneller es fliegt. "
        "Die Farbe steht für die Höhe: orange unter 3 km, gelb bis 9 km, weiß darüber, grau "
        "unbekannt. Rot ist ein Flugzeug, das einen Notfallcode sendet.",
        "Das angetippte Flugzeug: ein gelber Kreis.",
        "Das Fenster dazu: Flugnummer, Fluggesellschaft, Typ und Kennzeichen, Start und Ziel, die "
        "Höhe mit Steigen oder Sinken, Tempo, Kurs und Entfernung. „Am Himmel“ sagt, wohin Sie "
        "schauen müssen: wie hoch über dem Horizont und in welcher Richtung.",
        "Fußzeile: Uhrzeit der Daten, Zahl der Flugzeuge auf der Karte, die Farben der Höhen und die "
        "Datenquellen. Steht dort in Orange „veraltet“, kamen zuletzt keine neuen Daten an."]),
    P("Ein <b>Tipp</b> auf ein Flugzeug öffnet das Fenster, der nächste Tipp – egal wohin – schließt "
      "es. Solange die Seite offen ist, holt das Display etwa alle zehn Sekunden neue Positionen und "
      "rechnet sie dazwischen weiter. Wird es auf der Karte eng, bleiben einige Flugnummern weg; "
      "antippen lassen sich die Flugzeuge trotzdem. Der „Radar-Maßstab“ (Kapitel {radar}) gilt auch "
      "für diese Karte."),
    BOX("Was die Seite nicht zeigt",
        "Zu sehen sind Flugzeuge, die ihre Position per Funk (ADS-B) aussenden und die ein Empfänger "
        "des Netzwerks adsb.fi hört. Sehr tief fliegende, kleine und militärische können fehlen. "
        "Start und Ziel suchen hexdb.io und adsbdb.com nach der Flugnummer heraus; Fracht-, Charter- "
        "und Überführungsflüge kennen sie meist nicht, und manche Einträge sind veraltet. Mit einem "
        "FlightAware-Key (Kapitel {fakey}) fragt das Display dann dort nach. Findet sich keine "
        "passende Strecke, steht dort „Strecke unbekannt“ – bei Hubschraubern und Sportflugzeugen "
        "oft, denn viele fliegen ohne Flugplan."),
    H3("Die Symbole"),
    FIG("p25_1", cap="Die vier Symbole, viermal so groß wie auf dem Display mit 800 × 480 Bildpunkten"),
    P("Welches Symbol ein Flugzeug bekommt, leitet das Display aus zwei Angaben ab: seinem Typ, etwa "
      "A20N für einen Airbus A320neo, und der Gewichtsklasse (Kategorie), die es selbst aussendet. "
      "Hubschrauber, Großraumflugzeuge und die gängigen Verkehrsjets erkennt das Display an 168 "
      "bekannten Typen, alle übrigen an der Gewichtsklasse. Das Symbol für die Langstrecke ist größer"
      " als die anderen."),
    TAB(["Symbol", "Steht für", "Erkannt an"], [
         ["Jet",
          "Verkehrs-, Regional- und Geschäftsreisejets mit einem Gang, etwa Airbus A320, Boeing 737 "
          "oder Embraer 190",
          "einer von 56 Typen, Gewichtsklasse 7 bis 136 Tonnen (Kategorie A2 bis A4) oder sehr "
          "schnell (A6)"],
         ["Langstrecke",
          "Großraumflugzeuge mit zwei Gängen und große Frachter, etwa Airbus A330, A350, A380, Boeing"
          " 747, 777 oder 787",
          "einer von 47 Typen oder Gewichtsklasse über 136 Tonnen (A5)"],
         ["Kleinflugzeug",
          "Sport- und Reiseflugzeuge wie Cessna 172 oder Piper PA-28, kleine Turboprops und leichte "
          "Geschäftsreisejets; auch Segelflugzeuge, Ballone und Ultraleichte",
          "Gewichtsklasse unter 7 Tonnen (A1), Kategorie B1 bis B7 – oder keine Angabe und kein "
          "bekannter Typ (siehe unten)"],
         ["Hubschrauber",
          "Hubschrauber, etwa von Polizei und Rettungsdienst",
          "einer von 65 Typen oder Kategorie A7 (Drehflügler)"]],
        [92.3, 200, 189.6]),
    P("Manche Flugzeuge senden als Kategorie nur „keine Angabe“ (A0), auch einzelne Verkehrsjets; die"
      " erkennt das Display am Typ. Andere senden gar keine: Dann hört das Netzwerk sie nicht per "
      "ADS-B, sondern ortet sie nur über die Laufzeit ihrer Signale zu mehreren Empfängern (MLAT). In"
      " Europa muss jedes Flugzeug über 5,7 Tonnen ADS-B senden; ist auch der Typ nicht bekannt, ist "
      "es deshalb meist ein kleines. Fehlt der Kurs, zeigt das Display statt des Symbols eine Raute, "
      "beim Hubschrauber nur den Ring mit einem Punkt."),
    BOX("Grenzen",
        "Die Gewichtsklasse sagt nichts über den Antrieb: Propellermaschinen wie ATR 72 oder Dash 8 "
        "erscheinen deshalb als Jet. Ein Militärjet, den das Netzwerk nur per MLAT ortet, erscheint "
        "als Kleinflugzeug, und ein Flugzeug mit falsch eingestellter Kategorie mit dem falschen "
        "Symbol, wenn sein Typ nicht zu den bekannten gehört."),
    BOX("Was dabei übertragen wird",
        "Solange die Seite offen ist, erfährt adsb.fi Ihren Standort, auf etwa zehn Kilometer "
        "gerundet, und beim Antippen erfahren hexdb.io und adsbdb.com die Flugnummer; mit "
        "FlightAware-Key erfährt FlightAware das Kennzeichen, wenn beide nichts wissen. Die Städte zu"
        " den Flughäfen kennt das Display selbst. Ist die Seite geschlossen, fragt es nichts ab. Auf "
        "der Statusseite lässt sie sich ganz abschalten (Kapitel {pagesel})."),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Einstellungen“; dazu kommt der "
      "FlightAware-Key unter „Zugangsdaten“ (Kapitel {fakey}):"),
    TAB(["Feld", "Bedeutung"], [
         ["FlightAware-Abfragen pro Tag",
          "So oft fragt das Display FlightAware am Tag höchstens (Kapitel {fakey}), 0 (nie) bis 100. "
          "Voreinstellung: 30. Unter „Speichern“ stehen die heutigen Abfragen."]],
        [144.3, 337.6]),
    H3("Woher die Daten kommen"),
    P("Die Positionen kommen von adsb.fi, etwa alle zehn Sekunden, solange die Seite offen ist. "
      "Fluggesellschaft, Start und Ziel fragt das Display beim Antippen bei hexdb.io und adsbdb.com "
      "ab, mit eigenem Key auch bei FlightAware. Die Städte der Flughäfen stammen aus OurAirports und"
      " sind im Display gespeichert, die Karte vom Deutschen Wetterdienst."),

    # --------------------------------------------------------------------------------------------
    H2("climate", "Raumklima", page=True),
    P("Diese Seite vergleicht drinnen und draußen. <b>Gelb steht überall für innen, Blau für "
      "außen.</b> Links stehen die aktuellen Werte, rechts die Kurven; die kleinen Zahlen am rechten "
      "Rand jeder Kurve nennen den höchsten und den niedrigsten Wert im gezeigten Zeitraum."),
    FIG("p14_1"),
    LEG([
        "Temperatur",
        "Relative Luftfeuchte",
        "Luftdruck",
        "Taupunkt innen und außen",
        "Lüftungsempfehlung mit Dauer, etwa „Lüften trocknet · 15 min“ (Kapitel {inbox}). Links davon"
        " die absolute Feuchte innen / außen in Gramm Wasser je Kubikmeter Luft.",
        "Änderung des Luftdrucks in den letzten drei Stunden und die Tendenz in Worten, von "
        "„gleichbleibend“ bis „schnell steigend“ oder „schnell fallend“"], split=4),
    P("Die <b>Lüftungsempfehlung</b> vergleicht, wie viel Wasser die Luft drinnen und draußen "
      "tatsächlich enthält; kalte Außenluft ist oft trockener, als ihre hohe relative Feuchte "
      "vermuten lässt. Sie rät aber nur dann zum Lüften, wenn der Raum es braucht – wann das ist, "
      "steht in Kapitel {inbox}. Fallender <b>Luftdruck</b> kündigt häufig schlechteres Wetter an, "
      "steigender eine Wetterberuhigung."),
    FIGS(("p14_2", None, "Nach einem Tipp: die letzten 7 Tage"),
         ("p14_3", None, "Nach einem weiteren Tipp: das letzte Jahr")),
    P("Die 24-Stunden-Kurve beginnt nach jedem Neustart von vorn. Die Aufzeichnung für 7 Tage und 1 "
      "Jahr bleibt erhalten, auch wenn das Display zwischendurch ohne Strom war; in dieser Zeit fehlt"
      " lediglich ein Stück der Kurve."),
    H3("Mit CO2-Sensor"),
    FIG("p16_2", cap="Raumklima: eine vierte Kurve für CO2"),
    P("Auf der Seite Raumklima hat die CO2-Kurve dieselben Farben: Sie ist grün, gelb oder rot, je "
      "nachdem, in welchem Bereich sie gerade verläuft. Die gepunkteten Linien markieren die beiden "
      "Grenzen. Solange der CO2-Wert im grünen Bereich liegt, richtet sich die Lüftungsempfehlung "
      "nach der Feuchte (Kapitel {inbox})."),
    P("Der Luftdruck wird bei diesen Geräten nicht im Raum gemessen, sondern stammt aus den "
      "Wetterdaten; seine Kurve zeigt deshalb nur die blaue Linie. Die beiden Grenzen lassen sich auf"
      " der Statusseite ändern (Kapitel {inbox})."),
    BOX("Gut zu wissen",
        "Nach dem Einschalten dauert es einige Sekunden bis zum ersten CO2-Wert. Der Sensor gleicht "
        "sich selbst ab und geht dabei davon aus, dass der Raum mindestens einmal in der Woche "
        "gründlich gelüftet wird."),
    H3("Einstellungen"),
    P("Die Einstellungen des CO2-Sensors stehen in Kapitel {inbox}. Der Bereich „Sensorkorrektur "
      "BME280“ der Statusseite dient dem Abgleich des anderen Sensors mit einem Thermometer; im "
      "Alltag brauchen Sie ihn nicht."),
    WARN("Vorsicht",
        "Die Schaltfläche „Verlauf löschen“ im Bereich Sensorkorrektur entfernt die gesamte "
        "Aufzeichnung des Raumklimas – auch die für das letzte Jahr. Das lässt sich nicht rückgängig "
        "machen."),
    H3("Woher die Daten kommen"),
    P("Alle Werte misst der angeschlossene Sensor, nur die Werte für draußen kommen von OpenWeather. "
      "Aufgezeichnet wird alle fünf Minuten für die 24-Stunden-Kurve und stündlich für 7 Tage und 1 "
      "Jahr – auch dann, wenn die Seite abgeschaltet ist."),

    # --------------------------------------------------------------------------------------------
    H2("air", "Luft &amp; Pollen", page=True),
    P("Oben die Luftqualität am Standort, darunter der Pollenflug für die Region."),
    FIG("air", width=448.2),
    LEG([
        "Luftqualität als Gesamturteil in fünf Stufen: gut, ordentlich, mittel, schlecht, sehr "
        "schlecht (AQI 1 bis 5)",
        "Die wichtigsten Schadstoffe in µg/m³: Feinstaub (PM2.5 und PM10), Stickstoffdioxid (NO2) und"
        " Ozon (O3). Ein voller Balken entspricht dem EU-Grenzwert.",
        "Pollenflug für acht Arten: Hasel, Erle, Esche, Birke, Gräser, Roggen, Beifuß und Ambrosia. "
        "Länge und Farbe des Balkens zeigen die Belastung.",
        "Die Belastung in Worten – von „keine“ über „gering“ und „mittel“ bis „hoch“, mit "
        "Zwischenstufen wie „keine-gering“"]),
    P("Über der Pollenliste steht, für welche Teilregion die Vorhersage gilt. Voreingestellt ist die "
      "Geest in der Region Schleswig-Holstein und Hamburg; für andere Gegenden lassen sich Region und"
      " Teilregion auf der Statusseite ändern (siehe unten). Ein Tipp wechselt zwischen heute und "
      "morgen."),
    FIG("air_tomorrow", width=289.1, cap="Nach einem Tipp: die Pollenvorhersage für morgen"),
    H3("Einstellungen"),
    P("Auf der Statusseite (Kapitel {status}) im Bereich „Einstellungen“:"),
    TAB(["Feld", "Bedeutung"], [
         ["Pollenregion, Teilregion",
          "Kennzahlen des Deutschen Wetterdienstes für die Region der Pollenvorhersage. Der zulässige"
          " Bereich steht unter dem Feld."]],
        [144.3, 337.6]),
    H3("Woher die Daten kommen"),
    P("Die Luftqualität kommt von OpenWeather, alle 30 Minuten (im kostenlosen Grundtarif enthalten),"
      " der Pollenflug vom Deutschen Wetterdienst, alle drei Stunden."),

    # ============================================================================================
    H1("browser", "Das Display im Browser"),
    P("Jedes Smartphone, Tablet oder jeder PC im selben WLAN kann das Display im Browser ansehen – "
      "etwa um vom Sofa aus nach dem Regen zu schauen oder um etwas einzustellen. Eine App ist nicht "
      "nötig."),

    # --------------------------------------------------------------------------------------------
    H2("status", "Statusseite aufrufen"),
    P("Geben Sie in die Adresszeile des Browsers den Namen Ihres Displays ein:"),
    TAB(["Display", "Adresse"], [
         ["480 × 320 Bildpunkte",
          "http://wetterdisplay-480.local/"],
         ["800 × 480 Bildpunkte, 5 Zoll, und 7 Zoll (Waveshare ohne „C“)",
          "http://wetterdisplay-800.local/"],
         ["800 × 480 Bildpunkte, 7 Zoll (Waveshare 7C)",
          "http://wetterdisplay-800c.local/"],
         ["800 × 480 Bildpunkte, 7 Zoll (Elecrow CrowPanel mit ESP32-S3)",
          "http://wetterdisplay-800e.local/"],
         ["1024 × 600 Bildpunkte, 5 Zoll",
          "http://wetterdisplay-1024.local/"],
         ["1024 × 600 Bildpunkte, 7 und 9 Zoll (Elecrow CrowPanel mit ESP32-P4)",
          "http://wetterdisplay-p4.local/"]],
        [307.6, 174.3]),
    P("Manche Geräte kennen solche „.local“-Namen nicht, und zwei Displays aus einer Zeile haben denselben. Dann hilft die Zahlenadresse, etwa "
      "http://192.168.178.57/. Das Display zeigt sie beim Start und im Fenster „Systeminfo“, dort "
      "auch als QR-Code (Kapitel {info})."),
    FIG("p31_1", cap="Der Kopf der Statusseite: Standort, Uhrzeit, eine laufende Wetterwarnung und die wichtigsten"
        " Werte. Der grüne Punkt oben rechts zeigt, dass die Verbindung steht."),
    P("Die Seite aktualisiert sich von selbst. Sie zeigt dieselben Werte wie das Display, dazu weiter"
      " unten das aktuelle Radarbild, den Wasserstand, Luftqualität und Pollenflug, Angaben "
      "zum Gerät und den Verlauf des Raumklimas."),
    FIG("p31_2", cap="Der Verlauf von Temperatur, Luftfeuchte und Luftdruck – innen gelb, außen blau – wahlweise "
        "über 24 Stunden, 7 Tage oder 1 Jahr"),

    # --------------------------------------------------------------------------------------------
    H2("settings", "Einstellungen", page=True),
    P("Im Bereich „Einstellungen“ lassen sich einige Dinge anpassen. „Speichern“ übernimmt die Werte,"
      " „Zurücksetzen“ stellt die Voreinstellung wieder her. Unzulässige Werte korrigiert das Display"
      " selbst."),
    FIG("set", width=310),
    TAB(["Feld", "Bedeutung"], [
         ["Sprache / Language",
          "Deutsch oder Englisch – für das Display, die Statusseite, das Einrichtungs-WLAN und die "
          "Namen in Home Assistant. Wirkt sofort."],
         ["Zeitzone",
          "Danach richten sich alle Uhrzeiten auf dem Display, auch der Nachtmodus. Wählen Sie den "
          "Ort in Ihrer Nähe; die Sommerzeit ist dabei. Ab Werk Berlin. Unter dem Feld steht, wie "
          "spät es für das Display gerade ist. Wirkt sofort."],
         ["Pollenregion, Teilregion",
          "Region der Pollenvorhersage, Kapitel {air}."],
         ["Radar-Maßstab, Zeitschritt, Zeitraum, Bilddauer, Endpause",
          "Karte und Film des Regenradars, Kapitel {radar}. Der Maßstab gilt auch für die Flugzeuge."],
         ["Stundenkurve glätten",
          "Kurven der Seite Stunden, Kapitel {hourly}."],
         ["Wetterhimmel animieren, Geschwindigkeit der Animation",
          "Himmel hinter dem Tagesbogen der Wetterseite, Kapitel {wx}. Nur bei Displays, die ihn haben."],
         ["Pegel (BSH-Id)",
          "Pegel der Seite Wasserstand, Kapitel {elbe}."],
         ["Sternkarte: Sterne bis Größe, Satelliten, Weitere Satelliten",
          "Sternkarte, Kapitel {stars}."],
         ["FlightAware-Abfragen pro Tag",
          "Seite Flugzeuge, Kapitel {flights}."]],
        [144.3, 337.6]),
    P("Die weiteren Bereiche der Statusseite: „Gäste am Himmel“ bei Displays mit Wetterhimmel (Kapitel "
      "{guests}), „Nachtmodus“ (Kapitel {night}), bei Geräten mit "
      "CO2-Sensor „CO2-Sensor“ (Kapitel {inbox}), „Seiten und Warnungen“ (Kapitel {pagesel}), „Home "
      "Assistant (MQTT)“, „WLAN“ und „Zugangsdaten“ (die folgenden Abschnitte) und „Wartung“ (Kapitel"
      " {maint})."),
    P("Die Bereiche „Sensorkorrektur BME280“ und „Protokoll“ weiter unten brauchen Sie im Alltag "
      "nicht; sie dienen dem Abgleich des Sensors und der Fehlersuche. Das Protokoll reicht je nach "
      "Ausführung etwa 45 Minuten bis zehn Stunden zurück und beginnt nach einem Neustart neu; "
      "„Ganzes Protokoll“ öffnet alles, was noch da ist. WLAN-Name, IP-Adressen, Koordinaten und Schlüssel stehen "
      "nicht darin, Sie können es also bei einer Frage weitergeben. Nur die Gegend lässt sich daraus ablesen, etwa an "
      "der Pegelstation."),
    BOX("Passwortabfrage",
        "Fragt der Browser beim Speichern nach Benutzername und Passwort, ist das Display geschützt. "
        "Der Benutzername lautet <b>admin</b>; das Passwort wurde im Bereich „Zugangsdaten“ "
        "festgelegt (Kapitel {creds}). Zum bloßen Ansehen der Seite ist kein Passwort nötig."),

    # --------------------------------------------------------------------------------------------
    H2("mqtt", "Home Assistant (MQTT)"),
    P("Wer Home Assistant betreibt, kann die Werte des Displays dort einbinden. Das Display meldet "
      "sie über das Protokoll MQTT an einen Broker – üblicherweise das Add-on „Mosquitto broker“ in "
      "Home Assistant. Sobald die Verbindung steht, erscheint das Display dort von selbst als Gerät "
      "„Wetterdisplay“ mit allen seinen Werten; von Hand anlegen müssen Sie nichts."),
    FIG("mqtt", width=481.9),
    TAB(["Feld", "Bedeutung"], [
         ["MQTT",
          "Schaltet die Übertragung ein oder aus."],
         ["Broker, Port",
          "Die IP-Adresse des Rechners, auf dem Home Assistant läuft, und der Port des Brokers – bei "
          "Mosquitto 1883."],
         ["Benutzer, Passwort",
          "Die Zugangsdaten, die der Broker verlangt. Ist MQTT eingeschaltet, wird ein neues Passwort"
          " nur gespeichert, wenn die Anmeldung damit klappt. Es wird danach nicht wieder angezeigt; "
          "bleibt das Feld leer, gilt das gespeicherte weiter."],
         ["Topic",
          "Der Name, unter dem das Display seine Nachrichten sendet. Ändern Sie ihn nur, wenn zwei "
          "gleich große Displays am selben Broker hängen."],
         ["Intervall",
          "Wie oft die Werte gesendet werden, in Sekunden."],
         ["Display im Browser",
          "Zeigt das Bild des Displays unter der angegebenen Adresse und lässt es dort bedienen, siehe unten. "
          "Ab Werk aus; braucht MQTT nicht."]],
        [144.3, 337.6]),
    P("Unter den Feldern steht der Zustand der Verbindung: „verbunden“ oder der Grund, warum sie "
      "nicht zustande kommt – etwa ein falsches Passwort oder ein nicht erreichbarer Broker."),
    P("In Home Assistant finden Sie danach das Raumklima (Temperatur, Luftfeuchte, Luftdruck oder "
      "CO2, Taupunkt und die Lüftungsempfehlung mit Dauer), die Werte von draußen samt Wind und "
      "Luftdrucktendenz, Luftqualität und Pollenflug, die Angabe, in wie vielen Minuten es regnet, "
      "eine laufende Wetterwarnung und die amtlichen Warnungen (Kapitel {nina}). Werte abgeschalteter"
      " Seiten (Kapitel {pagesel}) stehen dort als „nicht verfügbar“. Zum Wasserstand kommen der "
      "aktuelle Wert, das nächste Hoch- und Niedrigwasser, das höchste vorhergesagte Hochwasser sowie"
      " die Sturmflutlage als Text, als Stufe 0 bis 3 und als Warnung, die ab Stufe 1 anspringt. Zum "
      "Polarlicht (Kapitel {aurora}) gibt es den Kp-Index jetzt und heute Nacht, die Aussicht als "
      "Text und den Schalter „Polarlicht möglich“. Dazu kommen drei Bedienelemente: die angezeigte "
      "Seite wählen, die Hintergrundbeleuchtung ein- und ausschalten und das Display neu starten."),
    BOX("Dunkler Bildschirm",
        "Wurde die Hintergrundbeleuchtung über Home Assistant ausgeschaltet, bleibt der Bildschirm "
        "dunkel; das Display arbeitet aber weiter. Ein Tipp auf den Bildschirm schaltet das Licht "
        "wieder ein. Dieser erste Tipp löst sonst nichts aus."),
    H3("Das Display im Browser und im Dashboard"),
    P("Das Display kann sein Bild auch im Browser zeigen, am Rechner ebenso wie auf Tablet oder Smartphone. Dort "
      "bedienen Sie es wie am Gerät: Ein Tipp oder Klick wirkt wie ein Tipp auf den Bildschirm, und zum Blättern wischen "
      "Sie mit dem Finger oder ziehen mit gedrückter Maustaste. Stellen Sie dazu „Display im Browser“ auf „ein“ und "
      "klicken Sie auf „Speichern“. Unter dem Feld steht die Adresse, zum Beispiel "
      "`http://wetterdisplay-800.local/mirror`."),
    P("So kommt das Display in ein Dashboard von Home Assistant; eine fertige Vorlage finden Sie am Ende dieses Abschnitts:"),
    STEPS([
        "Öffnen Sie das Dashboard in Home Assistant und wählen Sie „Dashboard bearbeiten“.",
        "Soll das Display das ganze Fenster füllen, fügen Sie eine neue Ansicht hinzu und wählen als Layout „Panel "
        "(einzelne Karte)“. Sonst genügt eine vorhandene Ansicht.",
        "Wählen Sie „Karte hinzufügen“ und dort „Webseite“. Tragen Sie als URL die Adresse des Displays ein, mit "
        "<b>http://</b> davor und <b>/mirror</b> am Ende.",
        "Tragen Sie als Seitenverhältnis die Auflösung Ihres Displays ein: <b>800:480</b>, <b>1024:600</b> oder "
        "<b>480:320</b>. In einer Ansicht vom Typ „Panel“ ist das nicht nötig.",
        "Speichern Sie die Karte."]),
    P("Übertragen wird nur, was sich auf dem Bildschirm geändert hat. Uhr, Regen und Gäste bewegen sich deshalb gut; bei "
      "der Radaranimation und der Flugzeugseite ändert sich fast das ganze Bild, dort kommt weniger als ein Bild pro "
      "Sekunde. Das Bild gibt es auch, während der Bildschirm nachts dunkel ist; beim Bedienen im Browser bleibt er "
      "dunkel."),
    BOX("Wer zusehen und bedienen darf",
        "Ist „Display im Browser“ eingeschaltet, kann jeder in Ihrem Heimnetz zusehen und das Display auch bedienen. Haben Sie "
        "ein Web-Passwort gesetzt (Kapitel {creds}), geht das Zusehen weiterhin ohne, das Bedienen nur damit. Der Browser fragt "
        "dann beim ersten Tippen danach; innerhalb eines Dashboards tut er das möglicherweise nicht."),
    P("Bleibt die Karte leer, öffnen Sie die Adresse des Displays direkt im Browser. Erscheint das Bild dort, haben Sie das "
      "Dashboard wahrscheinlich über <b>https</b> geöffnet: Browser zeigen darin keine Seite, die wie das Display nur "
      "http spricht. Öffnen Sie Home Assistant dann im Heimnetz über http."),
    H3("Ein fertiges Dashboard"),
    P("Das Zusammenstellen nimmt Ihnen eine Vorlage ab. Sie enthält das Display im Vollbild und eine Ansicht „Werte“ mit dem "
      "Wichtigsten, was das Display über MQTT meldet, dazu Seitenwahl, Beleuchtung und Neustart. Es gibt sie zweimal, weil die "
      "Werte in Home Assistant je nach Sprache des Displays anders heißen: <b>dashboard.yaml</b> für ein Display auf Deutsch, "
      "<b>dashboard.en.yaml</b> für eines auf Englisch. Beide liegen hier:"),
    P("<a href=\"https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/tree/main/home-assistant\"><b>github.com/Skipper42-dev/Weatherdisplay-for-ESP32/tree/main/home-assistant</b></a>"),
    STEPS([
        "Richten Sie MQTT ein und stellen Sie „Display im Browser“ auf „ein“, wie oben beschrieben.",
        "Öffnen Sie die passende Datei unter der genannten Adresse und kopieren Sie ihren Inhalt in einen Texteditor. Eingetragen "
        "ist das Waveshare mit 5 oder 7 Zoll. Haben Sie ein anderes Display, auch das 7C, ersetzen Sie die Namen; am Anfang der Datei "
        "steht, welche.",
        "Legen Sie in Home Assistant unter „Einstellungen“ und „Dashboards“ ein neues, leeres Dashboard an und öffnen Sie es.",
        "Wählen Sie „Dashboard bearbeiten“ und im Menü mit den drei Punkten „Raw-Konfigurationseditor“. Ersetzen Sie den Inhalt "
        "durch Ihren Text und speichern Sie.",
        "Löschen Sie die Bild-Ansichten, die nicht zu Ihrem Display passen."]),
    P("Manche Karten erscheinen nur, wenn es etwas zu zeigen gibt: CO2 nur mit dem passenden Sensor, eine Warnung nur, solange "
      "sie gilt, Pollen nur, wenn welche fliegen. Findet Home Assistant einen Wert nicht, heißt er bei Ihnen anders; alle Namen stehen "
      "dort unter „Einstellungen“, „Geräte &amp; Dienste“ und „MQTT“."),

    # --------------------------------------------------------------------------------------------
    H2("wifichange", "WLAN wechseln"),
    P("Im Bereich „WLAN“ stellen Sie ein, mit welchem WLAN sich das Display verbindet – etwa nach "
      "einem Routerwechsel oder einem neuen WLAN-Passwort. Das Einrichtungs-WLAN aus Kapitel {wifi} "
      "brauchen Sie dafür nicht."),
    FIG("wifi", width=481.9),
    STEPS([
        "Wählen Sie unter „Netzwerk“ das WLAN aus der Liste mit bis zu 32 Namen; die Balken zeigen die Empfangsstärke. "
        "Fehlt es, tippen Sie auf „Neu suchen“. Ein verstecktes WLAN tragen Sie unter „Netzwerkname "
        "(SSID)“ von Hand ein.",
        "Geben Sie das WLAN-Passwort ein. Bleibt das Feld leer, gilt beim selben WLAN das "
        "gespeicherte Passwort weiter; bei einem anderen WLAN bedeutet leer: ein offenes WLAN ohne "
        "Passwort.",
        "Klicken Sie auf „Speichern“ und bestätigen Sie die Rückfrage. Das Display startet neu und "
        "probiert das neue WLAN aus.",
        "Klappt die Verbindung, merkt es sich das neue WLAN dauerhaft und ist dort unter seiner "
        "gewohnten Adresse erreichbar (Kapitel {status}). Hat Ihr Browser-Gerät das WLAN nicht "
        "gewechselt, verbinden Sie es zuerst mit dem neuen."]),
    BOX("Wenn es nicht klappt",
        "Kann sich das Display mit dem neuen WLAN nicht verbinden – etwa wegen eines Tippfehlers im "
        "Passwort –, kehrt es nach etwa 20 Sekunden von selbst zum bisherigen zurück und nennt den "
        "Grund im Bereich „WLAN“. Sein Einrichtungs-WLAN öffnet es nur, wenn auch das bisherige nicht"
        " mehr erreichbar ist (Kapitel {wifi})."),
    P("Soll das Display in ein WLAN, das von hier aus nicht erreichbar ist, klicken Sie auf „WLAN neu einrichten“ und "
      "bestätigen die Rückfrage. Das löscht die WLAN-Zugangsdaten. Das Display startet neu, ist danach <b>nicht mehr</b> "
      "über die Statusseite erreichbar und öffnet sein Einrichtungs-WLAN (Kapitel {wifi}). Alle anderen Einstellungen "
      "bleiben erhalten."),

    # --------------------------------------------------------------------------------------------
    H2("creds", "Zugangsdaten"),
    P("Im Bereich „Zugangsdaten“ stehen die Keys für die Internetdienste und das Passwort der "
      "Statusseite. Das Display prüft neue Werte, bevor es sie speichert. Besteht ein Key die Prüfung"
      " nicht, bleibt der alte gültig, und die Seite nennt den Grund. Meist dauert das nur Sekunden, bei"
      " langsamer Verbindung auch eine Minute oder länger; solange steht dort „wartet auf die Prüfung"
      " ...“ oder „prüfe ...“."),
    FIG("p36_1"),
    TAB(["Feld", "Bedeutung"], [
         ["OpenWeather-Key",
          "Für Wetter, Vorhersage, Warnungen und Luftqualität; ohne ihn bleiben diese Werte leer. Wie"
          " Sie ihn bekommen, steht in Kapitel {owapply}."],
         ["Google-Key",
          "Freiwillig. Damit bestimmt das Display seinen Standort und die Adresse dazu (Kapitel "
          "{location}). Wie Sie ihn bekommen, steht in Kapitel {gkey}. „Google-Key löschen“ entfernt "
          "ihn wieder; der gespeicherte Standort bleibt."],
         ["FlightAware-Key",
          "Freiwillig. Damit findet das Display Start und Ziel von Flugzeugen, die die freien Quellen"
          " nicht kennen (Kapitel {flights}). Wie Sie ihn bekommen und was Sie vorher klären sollten,"
          " steht in Kapitel {fakey}. „FlightAware-Key löschen“ entfernt ihn wieder."],
         ["Web-Passwort",
          "Freiwillig, 8 bis 64 Zeichen, zweimal einzugeben. Ist es gesetzt, verlangt die Seite für "
          "jede Änderung und für neue Firmware den Benutzernamen <b>admin</b> und dieses Passwort. "
          "Ohne Web-Passwort kann jeder in Ihrem WLAN das Display verstellen. „Web-Passwort "
          "entfernen“ hebt den Schutz auf."]],
        [145.3, 336.6]),
    H3("Der sichere Speicher"),
    P("Keys und Passwörter, auch die für WLAN und MQTT, liegen verschlüsselt im Display. Den "
      "Schlüssel dafür erzeugt es beim ersten Speichern zufällig und schreibt ihn fest in seinen "
      "Chip; vorher fragt die Seite nach. Auslesen lässt er sich nicht. Von einem gespeicherten Key "
      "zeigt die Statusseite nur die letzten vier Zeichen."),
    WARN("Einmalig und endgültig",
        "Das Einrichten des sicheren Speichers lässt sich nicht rückgängig machen. Dem Display "
        "schadet es nicht; es belegt einen der sechs Schlüsselplätze im Chip. Wird die Platine "
        "getauscht oder ihr Speicher gelöscht, geben Sie die Keys neu ein."),
    BOX("Gut zu wissen",
        "Notieren Sie das Web-Passwort: Ist es vergessen, hilft nur, das Display über USB vollständig"
        " zu löschen und neu zu bespielen (Kapitel {install}). Dabei gehen Einstellungen, Keys und Klimaaufzeichnung "
        "verloren. Die Statusseite überträgt Eingaben unverschlüsselt; geben Sie Keys und Passwörter "
        "deshalb nur in einem WLAN ein, dem Sie vertrauen."),

    # --------------------------------------------------------------------------------------------
    H2("pagesel", "Seiten und Warnungen"),
    P("Im Bereich „Seiten und Warnungen“ wählen Sie, welche Seiten das Display zeigt und ob es die "
      "amtlichen Warnungen meldet. Ab Werk ist alles eingeschaltet. „Speichern“ übernimmt die Auswahl"
      " sofort."),
    FIG("p37_1", cap="Der Bereich „Seiten und Warnungen“; hier ist der Wasserstand abgeschaltet"),
    TAB(["Feld", "Bedeutung"], [
         ["Seiten auf dem Display",
          "Ein Haken für jede Seite, die es geben soll. Seiten ohne Haken werden beim Wischen "
          "übersprungen. Die Wetterseite ist immer da."]],
        [142.3, 339.6]),
    P("Die übrigen Felder des Bereichs gehören zu den amtlichen Warnungen; sie sind in Kapitel {nina}"
      " erklärt."),
    P("Für eine abgeschaltete Seite ruft das Display keine Daten ab. Ihre Werte fehlen dann auch auf "
      "der Statusseite („Seite abgeschaltet“) und in Home Assistant („nicht verfügbar“). Wird die "
      "Seite wieder eingeschaltet, holt das Display die Daten gleich neu. Das Raumklima zeichnet es "
      "auch auf, wenn dessen Seite abgeschaltet ist."),
    P("Welche Abrufe für eine abgeschaltete Seite entfallen, steht jeweils am Ende ihres Abschnitts "
      "in Kapitel {pages}."),

    # ============================================================================================
    H1("maint", "Wartung"),
    P("Der Bereich „Wartung“ am Ende der Statusseite enthält die wenigen Handgriffe, die gelegentlich"
      " nötig werden. Vor jedem fragt die Seite noch einmal nach."),
    FIG("maint", width=450),
    TAB(["Schaltfläche", "Wozu"], [
         ["Neustart",
          "Startet das Display neu – der erste Versuch, wenn etwas hängt. Einstellungen und "
          "Klimaaufzeichnung bleiben erhalten."],
         ["Standort neu bestimmen",
          "Verwirft den gespeicherten Standort. Das Display startet neu und bestimmt ihn dabei frisch"
          " – sinnvoll nach einem Umzug oder wenn die Adresse in der Systeminfo nicht stimmt."]],
        [144.3, 337.6]),

    # --------------------------------------------------------------------------------------------
    H2("update", "Neue Firmware oder neue Symbole aufspielen"),
    P("Eine neue Firmware oder neue Symbole und Bilder für das Display lassen sich ohne Kabel "
      "einspielen. Welche der beiden Dateien Sie gewählt haben, erkennt das Display selbst:"),
    STEPS([
        "Prüfen Sie, dass die Datei passt. Die Firmware (<b>firmware.bin</b>) gibt es für jede "
        "Ausführung eigens – welche Sie haben, steht im Bereich „Wartung“ hinter „für dieses "
        "Display“. Für das CrowPanel mit ESP32-P4 gibt es zwei: aus dem Ordner <b>dsi1024p4_v1</b> "
        "für Platinen mit der Aufschrift V1.x, aus <b>dsi1024p4</b> für V2.0. Die Datei mit Symbolen "
        "und Bildern (<b>littlefs.bin</b>) ist für alle Ausführungen dieselbe.",
        "Wählen Sie die Datei aus, klicken Sie auf „Firmware / Daten aufspielen“ und bestätigen Sie "
        "die Rückfrage; sie nennt, was die Datei enthält. Warnt die Seite, die Firmware sei für ein "
        "anderes Board oder nenne keins, brechen Sie ab: Mit der falschen bleibt der Bildschirm "
        "dunkel. Den Fortschritt zeigt die Seite in Prozent.",
        "Warten Sie ein bis zwei Minuten, bis es neu gestartet ist. Die Version steht in der "
        "Systeminfo (Kapitel {info})."]),
    P("<b>Sind beide Dateien neu, kommt zuerst firmware.bin</b> und nach dem Neustart littlefs.bin. "
      "Nötig sind beide für den Wetterhimmel und seine Gäste (Kapitel {wx} und {guests}) und für neue Symbole, wenn vorher eine Version "
      "vor 3.10 lief, und "
      "immer bei einer Firmware von vor dem 21. Dezember 2026 (Systeminfo, „Gebaut“). "
      "Dazwischen können Symbole fehlen (beim Start „NO IMAGES“)."),
    P("<b>Beide gehen auch als Zip-Datei</b>, einzeln oder zusammen in einer. Dann hält die Seite die "
      "Reihenfolge selbst ein, und das Display startet zweimal neu. Lassen Sie sie offen, bis sie sich nach "
      "etwa zwei Minuten neu lädt. Nennt der Text unter der Schaltfläche kein Zip, braucht es vorher einmal "
      "die entpackte firmware.bin."),
    FIG("p38_2", width=62, side=True, cap="Während des Aufspielens zeigt das Display diesen Hinweis – bei Symbolen und Bildern mit der "
        "Überschrift „Daten-Update“."),
    WARN("Bitte nicht ausschalten",
        "Trennen Sie das Display dabei nicht vom Strom. Einstellungen, WLAN-Zugangsdaten, "
        "Klimaaufzeichnung und eigene Gäste bleiben bei beiden Dateien erhalten. Bricht das Aufspielen der Symbole ab, "
        "läuft das Display mit einfachen Symbolen weiter; spielen Sie die Datei dann noch einmal auf."),

    # --------------------------------------------------------------------------------------------
    H2("install", "Ein leeres Board bespielen"),
    P("Auf ein Board ohne Wetterdisplay, ob neu oder vollständig gelöscht, kommt die Firmware über USB. Dafür genügen "
      "ein PC mit Chrome und die Installationsseite im Internet; kompilieren müssen Sie nichts:"),
    P("<a href=\"https://skipper42-dev.github.io/Weatherdisplay-for-ESP32/\"><b>skipper42-dev.github.io/Weatherdisplay-for-ESP32</b></a>"),
    FIG("web_install", width=450, cap="Schritt 1 auf der Installationsseite: das Board auswählen"),
    STEPS([
        "Öffnen Sie die Seite auf dem PC und wählen Sie Ihr Board aus. Sehen Sie genau hin, denn die Seite erkennt nur den "
        "Chip, nicht das Board. Bleibt der Bildschirm am Ende dunkel, war es meist das falsche; installieren Sie dann noch "
        "einmal mit dem richtigen.",
        "Verbinden Sie das Board über ein USB-Kabel mit dem PC, das auch Daten überträgt. Beim CrowPanel mit ESP32-P4 "
        "schließen Sie beide Buchsen an; eine davon liefert nur Strom.",
        "Klicken Sie auf „Installieren …“, wählen Sie den Anschluss aus und klicken Sie auf „Verbinden“. Es öffnet sich ein "
        "Fenster auf Englisch: Klicken Sie dort auf „Install Weatherdisplay for ESP32“ und danach auf „Install“.",
        "Lassen Sie die Seite einige Minuten im Vordergrund und das Kabel stecken. Dann startet das Display, und Sie richten "
        "das WLAN ein (Kapitel {wifi})."]),
    WARN("Dabei wird alles gelöscht",
        "Einstellungen, WLAN-Zugangsdaten, Keys, Klimaaufzeichnung und eigene Gäste gehen verloren. Läuft Ihr Display schon, "
        "spielen Sie eine neue Version deshalb wie in Kapitel {update} auf."),
    BOX("Gut zu wissen",
        "Erprobt ist das mit Chrome und dem CrowPanel mit ESP32-S3. Edge und Firefox ab Version 151 können es auch, Safari "
        "nicht. Erscheint unter Windows bei einem CrowPanel kein Anschluss, fehlt meist der Treiber für den CH340; die Seite "
        "nennt die Adresse. Sonst halten Sie die Taste BOOT auf dem Board gedrückt, während Sie das Kabel einstecken. Bricht "
        "die Installation ab, beginnen Sie einfach noch einmal."),

    # ============================================================================================
    H1("sources", "Woher die Daten kommen"),
    P("Das Display braucht eine Internetverbindung über Ihr WLAN. Es holt die Daten in festen "
      "Abständen selbst ab:"),
    TAB(["Was", "Quelle", "Wie oft"], [
         ["Wetter und Vorhersage, Wetterwarnungen",
          "OpenWeather",
          "alle 10 Minuten"],
         ["Regenradar",
          "Deutscher Wetterdienst (DWD)",
          "alle 5 Minuten"],
         ["Luftqualität",
          "OpenWeather",
          "alle 30 Minuten"],
         ["Pollenflug",
          "Deutscher Wetterdienst (DWD)",
          "alle 3 Stunden"],
         ["Wasserstand",
          "Bundesamt für Seeschifffahrt und Hydrographie (BSH), Lizenz CC BY 4.0",
          "alle 15 Minuten"],
         ["Polarlicht (Kp-Index)",
          "Space Weather Prediction Center der NOAA (USA)",
          "alle 15 Minuten"],
         ["Satellitenbahnen",
          "CelesTrak",
          "einmal am Tag"],
         ["Sterne, Sternbilder, Planeten, Mond",
          "im Display berechnet; Sternkatalog: Yale Bright Star Catalogue, Sternbildlinien: "
          "d3-celestial",
          "bei jedem Bild der Sternkarte"],
         ["Raumklima",
          "angeschlossener Sensor (Kapitel {sensor})",
          "laufend; aufgezeichnet wird alle 5 Minuten (24 Stunden) und stündlich (7 Tage, 1 Jahr)"],
         ["Uhrzeit",
          "Zeitdienst im Internet",
          "automatisch; Zeitzone: Kapitel {settings}"],
         ["Flugzeuge",
          "adsb.fi (https://adsb.fi), für private Nutzung",
          "etwa alle 10 Sekunden, solange die Seite offen ist"],
         ["Fluggesellschaft, Start und Ziel",
          "hexdb.io, adsbdb.com; mit eigenem Key auch FlightAware (Kapitel {fakey}). Städte der "
          "Flughäfen: OurAirports",
          "beim Antippen eines Flugzeugs"],
         ["Amtliche Warnungen",
          "Bundesamt für Bevölkerungsschutz und Katastrophenhilfe (BBK), NINA",
          "alle 3 Minuten"],
         ["Landkreise für die Warnungen",
          "© BKG (2026), Lizenz dl-de/by-2-0",
          "einmal je Standort"],
         ["Standort und Adresse",
          "Google (Geolocation API, Geocoding API), nur mit Google-Key",
          "beim Start, höchstens alle 30 Tage (Kapitel {gkey})"]],
        [173.3, 145, 163.6]),

    # ============================================================================================
    H1("help", "Hilfe bei Problemen"),
    TAB(["Was Sie sehen", "Was es bedeutet und was hilft"], [
         ["„WLAN einrichten“ mit zwei QR-Codes",
          "Das Display kennt kein WLAN oder erreicht das gespeicherte nicht. Richten Sie das WLAN ein"
          " (Kapitel {wifi}). War es nur kurz aus, warten Sie: Das Display versucht es jede Minute "
          "erneut, solange niemand das Einrichtungs-WLAN nutzt."],
         ["„Lade Wetterdaten …“ bleibt stehen",
          "Die Wetterdaten kommen noch nicht an. Prüfen Sie, ob Ihr Internetzugang funktioniert; das "
          "Display versucht es von selbst weiter."],
         ["Orange Zeile „veraltet – …“ auf der Radarseite",
          "Das Nachladen der Radarbilder hat nicht geklappt, meist weil WLAN oder Internet kurz "
          "aussetzte. Es gibt jede Minute einen neuen Versuch."],
         ["Das WLAN bricht immer wieder ab",
          "Das Display verbindet sich von selbst neu. Anzahl und Grund der Abbrüche zeigt die "
          "Statusseite unter „System“. Oft helfen ein fester Funkkanal im Router (1, 6 oder 11) und "
          "ein eigener Name für das 2,4-GHz-WLAN."],
         ["Striche „--“ statt Zahlen",
          "Der Wert liegt gerade nicht vor. Nach dem Einschalten füllen sich die Felder in wenigen "
          "Minuten. Nur innen: Kein Sensor antwortet (Kapitel {sensor})."],
         ["Symbole fehlen, „NO IMAGES“, oder der Wetterhimmel fehlt",
          "Spielen Sie die aktuelle Datei littlefs.bin auf (Kapitel {update}). Den Wetterhimmel hat nicht "
          "jedes Display (Kapitel {wx})."],
         ["Am Himmel der Wetterseite kommt nie ein Gast",
          "Auf der Statusseite muss „Wetterhimmel animieren“ auf „ein“ stehen und „Wie oft einer kommt“ nicht auf "
          "„aus“. Fehlen die mitgelieferten Gäste in der Liste, spielen Sie littlefs.bin auf (Kapitel {update}). Bei "
          "Schnee und Nebel ist die Auswahl klein, bei Gewitter kommt keiner (Kapitel {guests})."],
         ["Wischen oder Tippen wirkt nicht",
          "Zügig und gerade wischen, kurz tippen (Kapitel {use}). Nach einem Seitenwechsel dauert "
          "es einen Augenblick bis zur nächsten Geste."],
         ["Falsche Adresse in der Systeminfo",
          "Den Standort auf der Statusseite neu bestimmen (Kapitel {maint})."],
         ["Die Statusseite lässt sich nicht öffnen",
          "Ist das Gerät im selben WLAN? Versuchen Sie die "
          "Zahlenadresse (Kapitel {status}) oder den QR-Code in der Systeminfo (Kapitel {info})."],
         ["Der Bildschirm ist dunkel",
          "Der Nachtmodus ist aktiv (Kapitel {night}), oder die Beleuchtung wurde über Home Assistant"
          " ausgeschaltet (Kapitel {mqtt}). Einmal tippen."],
         ["Das Display reagiert gar nicht mehr",
          "Es startet sich nach etwa drei Minuten von selbst neu. Andernfalls kurz vom Strom trennen "
          "und wieder anschließen."],
         ["„Warte auf den Wasserstand“",
          "Der Server des BSH war nicht erreichbar, oder die Pegel-Id stimmt nicht. Steht darunter "
          "„Pegel … unbekannt“, prüfen Sie die Id auf der Statusseite (Kapitel {elbe}); sonst holt "
          "das Display die Daten nach fünf Minuten erneut."],
         ["„warte auf Bahndaten“ auf der Sternkarte",
          "Die Bahndaten der Satelliten fehlen noch. Das Display versucht es "
          "nach zwei Stunden erneut; Sterne und Planeten zeigt die Karte trotzdem. Prüfen Sie bei "
          "„Weitere Satelliten“ auch die Nummern (Kapitel {stars})."],
         ["„OpenWeather-Key fehlt“ oder „Kein OpenWeather-Key“",
          "Tragen Sie auf der Statusseite den Key für die Wetterdaten ein (Kapitel {owkey})."],
         ["„OpenWeather lehnt den Key ab“ auf der Statusseite",
          "Ein neuer Key gilt erst nach bis zu zwei Stunden. Außerdem muss das Abo „One Call API“ "
          "gebucht sein (Kapitel {owapply})."],
         ["„Neues WLAN … nicht übernommen“ auf der Statusseite",
          "Das Passwort war falsch oder das WLAN außer Reichweite. Das Display ist beim bisherigen "
          "geblieben (Kapitel {wifichange})."],
         ["„keine in den nächsten 10 Tagen“ unter „ISS sichtbar“",
          "Kein Fehler: Die ISS fliegt zurzeit nur am Tag oder im Erdschatten über Sie hinweg "
          "(Kapitel {stars})."]],
        [160, 321.9]),

    # ============================================================================================
    H1("history", "Änderungsverlauf"),
    TAB(["Version", "Datum", "Änderung"], [
         ["1.0",
          "11. November 2026",
          "Erste Ausgabe."],
         ["1.1",
          "11. November 2026",
          "Neue Einstellung „Stundenkurve glätten“ auf der Statusseite (Kapitel 5.2). Versionsnummer "
          "und Ausgabedatum auf der Titelseite, Änderungsverlauf ergänzt."],
         ["1.2",
          "11. November 2026",
          "Neuer Abschnitt 5.3: Verbindung zu Home Assistant über MQTT. Hinweis zum dunklen "
          "Bildschirm in Kapitel 8."],
         ["1.3",
          "12. November 2026",
          "WLAN-Einrichtung mit QR-Codes (Kapitel 2.2)."],
         ["1.4",
          "12. November 2026",
          "Nachtmodus: Bedienung in Kapitel 3.3, Einstellungen in Kapitel 5.2."],
         ["1.5",
          "12. November 2026",
          "Wetterdaten alle 10 statt alle 2 Minuten; die Regenvorhersage für die nächste Stunde rückt"
          " dazwischen jede Minute weiter (Kapitel 4.1, 4.2 und 7)."],
         ["1.6",
          "12. November 2026",
          "Echtes Radarbild in den Abbildungen der Kapitel 1 und 4.2 statt der nachgezeichneten "
          "Karte."],
         ["1.7",
          "15. November 2026",
          "Geräte mit CO2-Sensor: Anzeige in Kapitel 4.6, Einstellungen in Kapitel 5.2."],
         ["1.8",
          "16. November 2026",
          "Regenradar: Zeiger im Minutenbalken für die Uhrzeit des gezeigten Bildes (Kapitel 4.2)."],
         ["1.9",
          "16. November 2026",
          "Neues Radarbild in den Abbildungen. Länge des Radarfilms je Display-Größe (Kapitel 4.2)."],
         ["2.0",
          "17. November 2026",
          "Sprache Deutsch oder Englisch (Kapitel 5.2); Wochentage, Windrichtungen und "
          "Einrichtungs-WLAN jetzt auf Deutsch (Kapitel 2.2, 4.1, 4.2, 8). WLAN auf der Statusseite "
          "wechseln (Kapitel 5.4). Eine englische Ausgabe dieser Anleitung gibt es jetzt ebenfalls."],
         ["2.1",
          "25. November 2026",
          "Neue Seite Wasserstand mit Sturmflutvorhersage (Kapitel 4.8); die Reihe zum seitlichen "
          "Wischen hat jetzt vier Seiten (Kapitel 1 und 3). Lüftungshinweis mit Fenster auf der "
          "Wetterseite, empfohlener Dauer und neuen Regeln (Kapitel 4.1, 4.4, 4.6 und 4.7). "
          "Pegel-Einstellung, Statusseite, Home Assistant und Datenquellen ergänzt (Kapitel 5.1, 5.2,"
          " 5.3 und 7)."],
         ["2.2",
          "26. November 2026",
          "Einzelheiten zum Lüften mit Lüftungsverlauf per Tipp auf das Feld IN (Kapitel 3.2, 4.1 und"
          " 4.7). Neu: Polarlicht-Hinweis (Kapitel 4.9) und Sternkarte mit Planeten und Satelliten "
          "(Kapitel 4.10). Einstellungen für die Sternkarte, Home Assistant, Datenquellen und Hilfe "
          "ergänzt (Kapitel 5.2, 5.3, 7 und 8)."],
         ["2.3",
          "27. November 2026",
          "Neue Symbole für Sonnenaufgang und Sonnenuntergang auf der Wetterseite (Kapitel 4.1, "
          "Abbildungen in 4.6 und 4.9)."],
         ["2.4",
          "27. November 2026",
          "Mondauf- und -untergang, neue Symbole, Nachtsymbole (Kapitel 4.1); Radarfilm läuft beim "
          "Laden weiter, 35 min bei 800 × 480 (4.2, 5.2); Symbole über die Statusseite aufspielen "
          "(6.1)."],
         ["2.5",
          "27. November 2026",
          "Wetterseite: Luftfeuchte statt Taupunkt in den Feldern IN und OUT, Temperatur und "
          "Luftfeuchte auf einer Höhe, CO2 an dritter Stelle (Kapitel 4.1)."],
         ["2.6",
          "29. November 2026",
          "Neu: das 7-Zoll-Display (Waveshare ESP32-S3-Touch-LCD-7C) mit 800 × 480 Bildpunkten "
          "(Titelseite, Kapitel 4.2 und 5.1). Von Mondaufgang und Monduntergang steht der frühere "
          "links (4.1). Die Statusseite zeigt bei „Heap frei“ auch den niedrigsten Stand seit dem "
          "Start."],
         ["2.7",
          "3. Dezember 2026",
          "Neu: Keys und Passwörter werden auf der Statusseite eingetragen, geprüft und verschlüsselt"
          " gespeichert (Kapitel 2.4 und 5.5). Die Sternkarte nennt die nächsten sichtbaren Überflüge"
          " der ISS und zeigt eine Vorschau (4.10). Klappt ein WLAN-Wechsel nicht, kehrt das Display "
          "ins bisherige WLAN zurück (5.4). Angepasst: Standort, Einstellungen, Home Assistant und "
          "Hilfe (2.3, 5.2, 5.3 und 8)."],
         ["2.8",
          "4. Dezember 2026",
          "Neue Seite Flugzeuge zwischen Wasserstand und Wetter (Kapitel 4.11). Dafür angepasst: "
          "Übersicht und Bedienung (1 und 3), Weg zum Wasserstand (4.8), Einstellungen (5.2) und "
          "Datenquellen (7)."],
         ["2.9",
          "4. Dezember 2026",
          "Amtliche Warnungen als rotes Band auf der Wetterseite (Kapitel 4.12); jede Seite außer der"
          " Wetterseite lässt sich abschalten (5.6). Dafür angepasst: Übersicht und Bedienung (1 und "
          "3), Wetter (4.1), Einstellungen (5.2), Home Assistant (5.3) und Datenquellen (7)."],
         ["3.0",
          "8. Dezember 2026",
          "Schritt für Schritt zum OpenWeather- und zum Google-Key, mit Obergrenzen, damit keine "
          "Kosten entstehen (Kapitel 2.5 und 2.6; angepasst: 2.3, 2.4, 5.5, 7 und 8). Flugzeuge: vier"
          " Symbole für Jet, Langstrecke, Kleinflugzeug und Hubschrauber; Start und Ziel auch von "
          "hexdb.io (Kapitel 1, 4.11 und 7)."],
         ["3.1",
          "12. Dezember 2026",
          "Start und Ziel der Flugzeuge auf Wunsch auch von FlightAware: der Weg zum Key, die Kosten "
          "und was die Lizenz verlangt (neues Kapitel 2.7; angepasst: 4.11, 5.2, 5.5 und 7). "
          "Verkehrsjets ohne Angabe der Gewichtsklasse erscheinen jetzt als Jet (4.11). Das Protokoll"
          " reicht Stunden statt Minuten zurück (5.2). Adresse für das Elecrow CrowPanel mit 7 Zoll, "
          "auf dem die Firmware noch nicht erprobt ist (5.1). Nachgetragen: Das Display findet ein "
          "WLAN, das nur vorübergehend aus war, von selbst wieder (2.2 und 8), und die Statusseite "
          "warnt vor der Firmware für ein anderes Board (6.1)."],
         ["3.2",
          "12. Dezember 2026",
          "Neue Symbole neben der Windrose: ob Sie einen Schirm brauchen, dazu Frost, bereifte "
          "Scheiben und Glätte; ein Tipp auf das Feld OUT zeigt die nächsten 24 Stunden (neues "
          "Kapitel 4.13; angepasst: 3.2 und 4.1). Neue Bilder der Wetterseite (Titelseite, Kapitel 1 "
          "und 4.1)."],
         ["3.3",
          "14. Dezember 2026",
          "Neues Fenster „Systeminfo“ mit Firmware-Version, Adressen, Laufzeit, freiem Speicher, "
          "Datenstand und QR-Code zur Statusseite; ein Tipp auf das Feld TIME/SUN öffnet es (neues "
          "Kapitel 4.14; angepasst: 3.2, 4.1, 5.1, 6.1 und 8)."],
         ["3.4",
          "17. Dezember 2026",
          "Neu gegliedert: Jede Seite ist an einer Stelle vollständig beschrieben, mit dem, was ein "
          "Tipp öffnet, ihren Einstellungen und ihren Datenquellen. Die Wetterseite hat das eigene "
          "Kapitel 4, die übrigen sechs Seiten stehen in Kapitel 5; die Felder der Statusseite sind "
          "dorthin verteilt (Übersicht in 6.2). Das Inhaltsverzeichnis nennt alle Abschnitte. "
          "Regenradar: 30 Minuten auf dem 5-Zoll-Display und dem Elecrow CrowPanel (5.1). PSRAM-Test "
          "auch auf dem CrowPanel (4.6)."],
         ["3.5",
          "23. Dezember 2026",
          "Neue Ausführung: Elecrow CrowPanel 7 Zoll mit ESP32-P4 und 1024 × 600 Bildpunkten (6.1, "
          "7.1). Fenster „Systeminfo“ neu geordnet, mit Prozessor und Taktfrequenzen (4.6). Länge des "
          "Radarfilms je Ausführung (5.1). Reihenfolge beim Aufspielen von Firmware und Bildern (7.1). "
          "Ergänzt: 2.1, 4.2, 4.7, 6.5 und 9. Bilder erneuert: 1, 4.2, 4.4, 4.6, 4.7, 5.6 und 6.2."],
         ["3.6",
          "25. Dezember 2026",
          "Nachtmodus: Nach dem Wecken lässt sich das Display bedienen wie am Tag; dunkel wird es nur "
          "noch von selbst (3.3). Das Display verbindet sich nach jedem WLAN-Abbruch neu, und die "
          "Statusseite zählt die Abbrüche (9)."],
         ["3.7",
          "25. Dezember 2026",
          "Neue Wetterseite: Tagesbogen mit Uhr und Datum, Außen und Innen statt OUT und IN, der Wind an "
          "jedem Tag der Vorhersage; Symbol und Regenmenge passen immer zusammen (4.1). Angepasst, was "
          "sich von ihr aus öffnen lässt (3.2, 4.2 bis 4.7). Die Adresse des Standorts steht jetzt in der "
          "Systeminfo (2.3 und 4.6). CrowPanel mit ESP32-P4: helle Flächen flimmern nicht mehr. Bilder "
          "erneuert: Titelseite, 1 und 4.1 bis 4.7."],
         ["3.8",
          "25. Dezember 2026",
          "Das Wetter von jetzt, gemalt hinter dem Tagesbogen, mit Bewegung, die sich abschalten und in "
          "der Geschwindigkeit einstellen lässt; auf dem CrowPanel mit ESP32-P4 und den Displays von "
          "Waveshare mit 800 × 480 Bildpunkten außer dem 7C (4.1 und 6.2). Dafür braucht es einmal auch "
          "die Datei littlefs.bin (7.1 und 9). Luftfeuchte draußen auf der Wetterseite, neben „Außen“ wie "
          "neben „Innen“ (4.1 und 4.2). Regenradar: 25 statt 30 Minuten auf diesen Displays von Waveshare "
          "(5.1). Firmware und Symbole auch als Zip-Datei (7.1). Bilder erneuert: Titelseite, 1, 4.1 bis "
          "4.3, 4.7 und 6.2."],
         ["3.9",
          "27. Dezember 2026",
          "Gäste am Himmel der Wetterseite, mit eigenem Bereich auf der Statusseite (neues Kapitel 4.8; ergänzt: 4.1, "
          "6.2, 7.1 und 9). Eigene Gäste schreiben: neuer Anhang A mit Befehlsreferenz und Beispielen. Auch das "
          "Waveshare 7C zeigt jetzt den Wetterhimmel (4.1). Dafür braucht es einmal auch die Datei littlefs.bin (7.1). "
          "Am 28. Dezember zehn weitere Gäste für Regen, Schnee, Frost, Nebel, Sturm und bedeckte Nächte, dazu `snow`, `fog` und "
          "`distance` in Gastdateien (4.8, A.2 und A.3), außerdem neu gezeichnete Wettersymbole (4.1). „WLAN neu einrichten“ steht "
          "jetzt im Bereich „WLAN“ (6.4)."],
         ["3.10",
          "28. Dezember 2026",
          "Das Display lässt sich im Browser ansehen und bedienen, auch in einem Dashboard von Home Assistant (6.3). Die "
          "Regentropfen im Symbol eines Tages richten sich nach der Menge darunter (4.1). Ein U-Boot als weiterer Gast (4.8), "
          "die Regenstärke `rain` in Gastdateien (A.3) und eine Sammlung mit weiteren Gästen im Projekt (A.8). Für die neuen "
          "Symbole und das U-Boot braucht es auch die Datei littlefs.bin (7.1)."],
         ["3.10.1",
          "28. Dezember 2026",
          "Im Protokoll der Statusseite stehen keine WLAN-Namen, IP-Adressen und Koordinaten mehr (6.2). Auf den Waveshare-Displays "
          "mit 5 und 7 Zoll bleibt die Uhr nicht mehr stehen, wenn der Speicher knapp ist. Auf dem CrowPanel mit ESP32-P4 zieht der "
          "Punkt auf dem Nachtbogen keine Spur mehr. Wer 3.10 hat, braucht nur die Firmware."],
         ["3.11",
          "28. Dezember 2026",
          "Die Zeitzone lässt sich auf der Statusseite einstellen (6.2), bisher galt immer die mitteleuropäische Zeit. Die "
          "Mondphase wird etwas genauer berechnet. Wer 3.10 oder 3.10.1 hat, braucht nur die Firmware."],
         ["3.12",
          "29. Dezember 2026",
          "Das Elecrow CrowPanel mit ESP32-S3 zeigt jetzt auch den Wetterhimmel (4.1) und seine Gäste (4.8). Der Speicher dafür kommt "
          "vom Regenradar: 20 statt 25 Minuten auf diesem Display (5.1). Auf den anderen Displays ändert sich nichts. Wer 3.10 oder "
          "neuer hat, braucht nur die Firmware. Ein leeres Board lässt sich jetzt im Browser bespielen (7.2). Neu "
          "beschrieben ist, wie der Sensor für das Raumklima angeschlossen wird (2.8). Für Home Assistant gibt es ein fertiges Dashboard (6.3)."],
         ["3.13",
          "30. Dezember 2026",
          "Sieben weitere Gäste: Arche Noah, Delfin, Eisbär, Kuh, Fischbrötchen, Schäfchen zählen und Schafe im Strickpulli "
          "(4.8). Acht andere neigen sich jetzt in beiden Richtungen richtig. Die Netzsuche auf der Statusseite "
          "dauert nur noch etwa drei Sekunden, bisher oft viel länger (6.4). Zur Auswahl stehen dort und bei der Einrichtung "
          "bis zu 32 statt 24 WLANs. Das Elecrow CrowPanel Advanced mit 9 Zoll und ESP32-P4 läuft mit derselben Firmware wie "
          "das mit 7 Zoll (6.1, 7.1). Für die Gäste braucht es auch die Datei littlefs.bin (7.1)."],
         ["3.13.1",
          "31. Dezember 2026",
          "Auf den Displays mit ESP32-P4 reicht der Himmel der Wetterseite rechts vom Bogen jetzt so weit wie links (4.1), und "
          "Wiese, Schnee und Wasser der Gäste gehen dort bis zum Rand (4.8). Dafür braucht es außer der Firmware auch die "
          "Datei littlefs.bin (7.1). Auf den anderen Displays ändert sich nichts."]],
        [62.3, 121, 298.6]),

    # ============================================================================================
    H1("guestdev", "Eigene Gäste schreiben", appendix=True),
    P("Dieser Anhang richtet sich an alle, die für den Himmel der Wetterseite (Kapitel {guests}) selbst eine Figur "
      "schreiben möchten. Programmieren im üblichen Sinn ist das nicht: Ein Gast ist eine Textdatei, die beschreibt, "
      "wann er kommt, wie er sich bewegt und wie er aussieht. Das Display rechnet die Formeln darin selbst aus. An "
      "Einstellungen, Zugangsdaten oder WLAN kommt eine solche Datei nicht heran, sie kann nur den Himmel bemalen."),
    P("Am schnellsten geht es, wenn Sie ein Beispiel aus Abschnitt {gdexamples} nehmen, es laden und dann Zeile für "
      "Zeile verändern."),

    # --------------------------------------------------------------------------------------------
    H2("gdstart", "Vom Text zum Gast"),
    TAB(["Format", "Verwendung"], [
         [".json",
          "Ein Gast. Text in UTF-8, höchstens 16 kB (16 384 Byte). Der Name der Datei ist gleichgültig, es zählt der "
          "Eintrag `id` darin."],
         [".zip",
          "Mehrere Gäste auf einmal. Das Zip darf Ordner enthalten; andere Dateien darin werden übergangen."]],
        [70, 411.9]),
    P("Zum Schreiben genügt jeder Texteditor. Bequemer ist der Editor, der zum Projekt gehört: eine einzelne Seite für "
      "den Browser, ohne Installation und ohne Internet. Er zeigt Gäste auch ganz ohne Display. Oben wählen Sie Deutsch oder Englisch."),
    P("Zum Herunterladen liegt er auf GitHub beim neuesten Release. Öffnen Sie "
      "<a href=\"https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/latest\"><b>github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/latest</b></a> "
      "und klicken Sie unter „Assets“ auf `Himmel_Gaeste_Editor.html` (7 MB), dann öffnen Sie die Datei im Browser. "
      "Aus dem Quelltext baut ihn der Befehl `python tools/guest_sim/build.py` in den Ordner `.pio/release`."),
    FIG("guest_editor", width=215, cap="Der Editor mit der Vorlage (Ausschnitt). Änderungen sind sofort im Bild zu sehen, Fehler "
        "werden mit ihrer Stelle genannt."),
    STEPS([
        "Klicken Sie im Editor auf „Neuer Gast aus Vorlage“, oder ziehen Sie die Datei eines vorhandenen Gastes auf die "
        "Seite; „Datei laden …“ geht auch. Der Gast kommt sofort, mit „Zeigen“ noch einmal. Oben wählen Sie den Himmel, unten Temperatur, Wind, Uhrzeit und Datum für die Auslöser.",
        "Ändern Sie den Text. Unter dem Feld steht „In Ordnung“ mit Größe und Dauer des Auftritts oder der Grund, "
        "warum die Datei nicht geht.",
        "„Als Datei speichern“ legt die Datei auf Ihrem Gerät ab.",
        "Laden Sie sie auf der Statusseite des Displays im Bereich „Gäste am Himmel“ mit „Gäste laden“. Klicken Sie "
        "dann bei Ihrem Gast auf „Zeigen“: Er kommt sofort auf die Wetterseite."]),
    P("Eine Datei mit derselben `id` ersetzt die vorige, auch die eines mitgelieferten Gastes. Löschen Sie Ihre, kommt "
      "wieder der mitgelieferte."),
    BOX("Von einem Skript aus laden",
        "Die Statusseite nutzt eine Schnittstelle, die auch anderen offensteht. `GET /api/guests` liefert die Liste, "
        "`GET /api/guests/file?id=…` eine Datei, `POST /api/guests` lädt eine Datei (als Formular-Upload), und "
        "`POST /api/guests/act` mit `do=on`, `off`, `show` oder `del` und `id=…` schaltet, zeigt oder löscht. Ist ein "
        "Web-Passwort gesetzt, braucht es auch hier Benutzername und Passwort (Kapitel {creds})."),

    # --------------------------------------------------------------------------------------------
    H2("gdfile", "Aufbau einer Datei"),
    H3("Koordinaten und Einheiten"),
    FIG("guest_axes", width=330, cap="Der Himmel in den Bildpunkten, mit denen eine Datei rechnet: x nach rechts, y nach unten"),
    P("Alle Längen sind Bildpunkte der Seite mit 800 × 480. Der Himmel ist `W` = 520 breit und `H` = 236 hoch. Das "
      "CrowPanel mit ESP32-P4 zeichnet alles 1,25-mal so groß, sein Himmel ist ein wenig breiter (`W` = 551); rechnen "
      "Sie deshalb mit `W` und `H` statt mit festen Zahlen. Winkel sind Grad, positive drehen im Uhrzeigersinn. Zeiten "
      "sind Sekunden."),
    H3("Ein vollständiges Beispiel"),
    P("Das ist ein vollständiger Gast, ein Luftballon, der aufsteigt und mit dem Wind treibt:"),
    CODE(example("luftballon")),
    FIG("ex_balloon", width=200, side=True, cap="Der Luftballon nach zehn Sekunden. Unter dem Bogen ist der Himmel dunkler, "
        "und der Gast mit ihm."),
    P("So liest das Display die Datei:"),
    STEPS([
        "`format`, `id` und `name` sagen, was für eine Datei es ist, wie der Gast intern heißt und wie er auf der "
        "Statusseite steht.",
        "`when`: Er kommt ab 5 °C, bis Windstärke 4 und nur am Tag.",
        "`start` wird einmal ausgerechnet, wenn der Gast kommt. `rnd(120, 400)` ist eine Zufallszahl; so startet jeder "
        "Ballon an einer anderen Stelle.",
        "`each` wird für jedes Bild neu ausgerechnet. `t` ist die Zeit in Sekunden seit dem Auftritt: Der Ballon steigt "
        "16 Bildpunkte je Sekunde, treibt mit dem Wind und schaukelt dabei um 5 Bildpunkte.",
        "`end`: Sobald das zutrifft, ist der Auftritt vorbei. Hier ist der Ballon dann oben aus dem Bild.",
        "`draw` ist die Zeichnung, von hinten nach vorn: eine Gruppe am Punkt `x`, `y`, leicht gedreht, darin die Schnur "
        "und davor der Ballon mit einem Farbverlauf von oben nach unten."]),
    H3("Alle Einträge"),
    TAB(["Eintrag", "Bedeutung"], [
         ["`format`", "Immer 1. Pflicht."],
         ["`id`", "1 bis 24 Zeichen aus a–z, 0–9 und -. Pflicht."],
         ["`name`", "Der angezeigte Name: `{ \"de\": \"…\", \"en\": \"…\" }`, je höchstens 60 Byte. Umlaute zählen doppelt. Pflicht."],
         ["`note`", "Eine Bemerkung für Leser der Datei; auch in Formen, Teilen und Vögeln erlaubt."],
         ["`when`", "Wann er kommen darf (Abschnitt {gdwhen}). Ohne diesen Eintrag bei jedem trockenen Himmel, Tag und Nacht."],
         ["`weight`", "Wie oft er im Vergleich zu den anderen kommt: über 0 bis 20, ohne Angabe 3. Möwen haben 3, das Schiff 2, "
          "der Weihnachtsschlitten 12."],
         ["`peak`", "Ein anderes Gewicht an einigen Tagen: `{ \"dates\": [\"08-10..08-14\"], \"weight\": 14 }`"],
         ["`behind`", "`\"clouds\"`: hinter den Wolken, zu sehen nur, wo der Himmel frei ist. `\"moon-front\"`: vor dem Mond als "
          "dunkler Umriss. Ohne Angabe vor den Wolken."],
         ["`distance`", "Entfernung in Metern, 5 bis 500, ohne Angabe 40. Zählt nur im Nebel: Je weiter weg der Gast und je dichter "
          "der Nebel, desto blasser ist er, aber nie unter 40 %."],
         ["`start`", "Werte, die für einen Auftritt feststehen. Nur hier gibt es den Zufall `rnd()`."],
         ["`functions`", "Eigene Funktionen: `\"f(x, y)\": \"Ausdruck\"`, höchstens 8 Werte. Sie kennen `start` und die Funktionen über sich."],
         ["`choose`", "`{ \"tries\": 12, \"best\": \"Ausdruck\" }` würfelt `start` 2- bis 24-mal und behält den Wurf, bei dem `best` "
          "am größten ist, zum Beispiel den Weg mit der freiesten Sicht."],
         ["`each`", "Werte, die für jedes Bild neu ausgerechnet werden."],
         ["`birds`", "Der Körperbau von Vögeln (Abschnitt {gdbirds})."],
         ["`parts`", "Zeichnungen, die mehrfach vorkommen (Abschnitt {gddraw})."],
         ["`draw`", "Was gezeichnet wird, von hinten nach vorn. Pflicht."],
         ["`end`", "Der Auftritt endet, sobald das zutrifft, spätestens nach 300 Sekunden. Pflicht."]],
        [76, 405.9]),
    P("Ein Name gilt von der Stelle an, an der er steht. Er hat höchstens 16 Buchstaben, Ziffern und _ und darf keiner "
      "von denen sein, die das Display schon vergeben hat (Abschnitt {gdexpr})."),
    BOX("Jedes Bild steht für sich",
        "Vom vorigen Bild bleibt nichts übrig: Ein Bild hängt nur von `start` und der Zeit `t` ab. Schreiben Sie eine Bewegung "
        "deshalb als „Wo ist er nach t Sekunden?“, nicht als „ein Stück weiter“. Dafür läuft sie auf jedem Display gleich "
        "schnell."),

    # --------------------------------------------------------------------------------------------
    H2("gdwhen", "Wann er kommt", page=True),
    P("Alle Bedingungen in `when` müssen zugleich erfüllt sein. Was fehlt, ist gleichgültig."),
    TAB(["Eintrag", "Beispiel", "Bedeutung"], [
         ["`temp`", "`[30, null]`", "Außentemperatur in °C, von und bis. `null` lässt eine Seite offen: hier ab 30 °C."],
         ["`wind`", "`[0, 5]`", "Windstärke in Beaufort, hier höchstens 5."],
         ["`rain`", "`[2, null]`", "Regen in mm pro Stunde, hier ab 2: mittlerer und starker Regen. Zählt nur, solange es regnet; dazu gehört "
          "`rain` in `sky`."],
         ["`sky`", "`[\"clear\", \"clouds\"]`", "`clear` klar, `clouds` wolkig, `overcast` bedeckt, `rain` Regen, `snow` Schnee, `fog` Nebel. "
          "Ohne Angabe jeder trockene Himmel; bei Gewitter kommt nie einer."],
         ["`light`", "`\"day\"`", "Nur am Tag, mit `\"night\"` nur in der Nacht. In der Dämmerung kommt keiner von beiden."],
         ["`hours`", "`[22, 4]`", "Uhrzeit, hier von 22 bis vor 4 Uhr. Halbe Stunden als 17.5."],
         ["`months`", "`[11, 2]`", "Monate, hier November bis Februar."],
         ["`dates`", "`[\"12-24\", \"08-10..08-14\"]`", "Bis zu 12 Tage oder Zeiträume, Monat-Tag, auch über Neujahr."],
         ["`easter`", "`[-1, 1]`", "Tage um den Ostersonntag, hier Samstag bis Montag. Rosenmontag ist -48, Pfingstsonntag 49; "
          "möglich sind -60 bis 60."]],
        [56, 142, 283.9]),
    P("Kann ein Gast gerade nicht kommen, nennt die Statusseite unter seinem Namen jede Bedingung, die fehlt. Wie lang die "
      "Pausen zwischen zwei Gästen sind, stellt der Bereich „Gäste am Himmel“ ein, nicht die Datei."),

    # --------------------------------------------------------------------------------------------
    H2("gdexpr", "Rechnen"),
    P("Wo eine Zahl stehen kann, darf auch ein Ausdruck in Anführungszeichen stehen: `\"40 + 5 * sin(90 * t)\"`. Das "
      "Dezimalzeichen ist der Punkt."),
    TAB(["Diese Namen kennt das Display", ""], [
         ["`t`", "Sekunden seit dem Auftritt"],
         ["`W`, `H`", "Breite und Höhe des Himmels"],
         ["`wind`, `side`", "Windstärke in Beaufort; wohin der Wind weht, von -1 (nach links) bis 1 (nach rechts)"],
         ["`temp`, `month`, `night`", "Temperatur in °C; Monat 1 bis 12; 1 in der Nacht, sonst 0"],
         ["`moon`, `moon_x`, `moon_y`", "1, wenn der Mond im Bild steht, und wo"]],
        [150, 331.9]),
    TAB(["Rechenzeichen", ""], [
         ["`+ - * / %`", "Grundrechenarten und Rest. Eine Division durch 0 ergibt 0."],
         ["`< > <= >= == !=`", "Vergleiche: Wahr ist 1, falsch ist 0."],
         ["`&& || !`", "und, oder, nicht"],
         ["`a ? b : c`", "`b`, wenn `a` zutrifft, sonst `c`"]],
        [150, 331.9]),
    TAB(["Funktion", "Ergebnis"], [
         ["`sin(a)`, `cos(a)`", "Sinus und Kosinus eines Winkels in Grad"],
         ["`acos(v)`, `atan2(y, x)`", "Winkel in Grad; `atan2` gibt die Richtung einer Bewegung"],
         ["`sqrt(v)`, `abs(v)`, `floor(v)`", "Wurzel, Betrag, abgerundete Zahl"],
         ["`min(a, b)`, `max(a, b)`", "der kleinere, der größere Wert"],
         ["`clamp(v, a, b)`", "`v`, aber nicht unter `a` und nicht über `b`"],
         ["`mix(a, b, v)`", "von `a` (bei v = 0) bis `b` (bei v = 1)"],
         ["`linear(a, b, v)`", "0 vor `a`, 1 nach `b`, dazwischen gleichmäßig"],
         ["`smooth(a, b, v)`", "ebenso, mit weichem Anfang und Ende – für alles, was anfährt und bremst"],
         ["`rnd(a, b)`", "Zufallszahl, nur in `start`"],
         ["`hash(n)`", "0 bis 1, für jede ganze Zahl `n` eine feste Zahl, bei jedem Auftritt eine andere"],
         ["`noise(v)`", "0 bis 1, ein sanftes Auf und Ab entlang `v`"],
         ["`pick(n, a, b, …)`", "`a` für n = 0, `b` für 1 und so weiter, bis zu 8 Werte, dann wieder von vorn"],
         ["`shade(farbe, 0.7)`", "dieselbe Farbe dunkler, über 1 heller"],
         ["`blend(a, b, 0.5)`", "zwei Farben gemischt"],
         ["`open(x, y)`", "0 bis 1: wie viel dort zu sehen ist, wenig hinter der Uhr"],
         ["`glare(x, y)`", "0 bis 1: wie hell die Wolken dahinter sind"]],
        [150, 331.9]),
    P("Farben schreiben Sie als `#rrggbb`, auch mitten im Ausdruck und dort ohne eigene Anführungszeichen: "
      "`\"pick(rnd(0, 2), #ff4a52, #2c8cd8)\"`."),

    # --------------------------------------------------------------------------------------------
    H2("gddraw", "Zeichnen"),
    FIG("guest_elements", width=481.9, cap="Die Elemente, aus denen ein Gast besteht"),
    P("Jeder Eintrag in `draw` ist ein Objekt mit genau einem dieser Elemente:"),
    TAB(["Element", "Bedeutung"], [
         ["`\"fill\": [x, y, x, y, …]`", "Fläche mit diesen Ecken, mindestens drei"],
         ["`\"line\": [x, y, x, y, …]`, `\"width\"`", "Linie durch diese Punkte, `width` breit"],
         ["`\"oval\": [x, y, rx, ry, drehung]`", "Ellipse um x, y; die Drehung kann fehlen"],
         ["`\"glow\": [x, y, r]`", "Lampe mit hellem Kern"],
         ["`\"wash\": [x, y, r]`", "weicher Lichtschein auf der Umgebung"],
         ["`\"trail\": [x, y, richtung]`, `\"length\"`", "Kondensstreifen. Er beginnt bei x, y und reicht 10 bis 1000 Bildpunkte entgegen der "
          "Flugrichtung zurück."],
         ["`\"group\": [ … ]`", "Mehrere zusammen: `at` [x, y] verschiebt, `scale` vergrößert (eine Zahl oder [x, y]), `turn` dreht, `alpha` "
          "blendet, `set` rechnet eigene Werte aus."],
         ["`\"repeat\": [ … ]`, `\"times\"`", "Dasselbe 1- bis 64-mal; `times` ist eine feste Zahl. Der Zähler heißt `i` oder wie in `as` angegeben "
          "und beginnt bei 0. `set` rechnet Werte für jedes Stück aus, `if` lässt Stücke weg."],
         ["`\"use\": \"bein\"`, `\"with\"`", "Eine Zeichnung aus `parts`, mit ihren Werten"],
         ["`\"bird\"`, `\"solid\"`", "Vögel und Körper im Raum (Abschnitte {gdbirds} und {gdsolid})"]],
        [180, 301.9]),
    P("Dazu kommen Angaben, die für fast alle gelten:"),
    TAB(["Angabe", "Bedeutung"], [
         ["`color`", "Eine Farbe oder zwei: von oben nach unten, bei Linien vom Anfang zum Ende. Pflicht für jede Fläche, Linie, "
          "Ellipse und jedes Licht."],
         ["`alpha`", "Deckkraft von 0 bis 1, ebenfalls eine oder zwei; für Gruppen, Vögel und Körper eine."],
         ["`light`", "Ohne Angabe folgen die Farben dem Licht des Himmels: abends gedämpft, nachts dunkel. `\"own\"` leuchtet selbst, "
          "`\"shade\"` liegt im Schatten, `\"high\"` fliegt so hoch, dass abends noch die Sonne darauf scheint. `glow` und `wash` "
          "leuchten immer."],
         ["`round`", "2 bis 4 macht aus den Ecken von `fill` und `line` eine glatte Kurve."],
         ["`if`", "Nur zeichnen, wenn der Ausdruck zutrifft."]],
        [76, 405.9]),
    H3("Kurven, Spiegeln, Verbiegen"),
    P("Statt einzelner Punkte darf in `fill` und `line` eine Kurve stehen. Diese hat 20 Punkte für v von 0 bis 1:"),
    CODE('{ "line": [{ "v": [0, 1, 20], "x": "300 * v", "y": "9 * sin(360 * v)" }], "width": 1, "color": "#ffffff" }'),
    P("Zeichnen Sie Tiere und Fahrzeuge nur einmal, nach rechts schauend. Mit `\"scale\": [\"d\", 1]` und `d` = -1 läuft "
      "dieselbe Zeichnung nach links."),
    P("`warp` in einer Gruppe verbiegt alles darin, etwa eine Fahne im Wind: `[\"x\", \"y + 3 * sin(9 * x - 200 * t)\"]` "
      "verschiebt jeden Punkt."),
    H3("Teile, die mehrfach vorkommen"),
    P("In `parts` steht eine Zeichnung einmal, mit den Namen der Werte, die sie braucht. `use` setzt sie ein:"),
    CODE('''"parts": {
  "leg": { "with": ["x", "a"], "draw": [
    { "at": ["x", 0], "turn": "a", "group": [
      { "line": [0, 0, 0, 12], "width": 2, "color": "#6a4a2c" }
    ] }
  ] }
},
"draw": [
  { "use": "leg", "with": { "x": -6, "a": "20 * sin(300 * t)" } },
  { "use": "leg", "with": { "x": 6, "a": "-20 * sin(300 * t)" } }
]'''),

    # --------------------------------------------------------------------------------------------
    H2("gdbirds", "Vögel"),
    P("Für Vögel gibt es ein eigenes Modell mit schlagenden Flügeln. `birds` beschreibt den Körperbau in Teilen der "
      "Spannweite, `bird` in `draw` lässt einen fliegen. Das vollständige Beispiel ist der Storch in Abschnitt "
      "{gdexamples}."),
    TAB(["Körperbau in `birds`", "Bedeutung"], [
         ["`wing`", "3 bis 6 Zeilen vom Körper zur Spitze: wie weit außen (0 bis 1), Vorderkante, Hinterkante"],
         ["`wrist`", "Wo der Flügel knickt, 0 bis 1"],
         ["`wing_color`", "Je eine Farbe für jedes Stück zwischen zwei Zeilen von `wing`"],
         ["`body`", "2 bis 9 Zeilen vom Schwanz zum Schnabel: Stelle entlang des Körpers, Radius"],
         ["`color`", "Zwei Farben: Oberseite und Unterseite"],
         ["`tail`, `tail_color`", "[Länge, Breite] eines Schwanzfächers; kann fehlen"],
         ["`glide`", "Winkel des inneren und des äußeren Flügels beim Gleiten"],
         ["`flap`", "Wie weit beide beim Schlagen ausschwingen"],
         ["`through`", "Wie viel Licht durch die Flügel scheint, 0 bis 1"]],
        [130, 351.9]),
    TAB(["Flug in `draw`", "Bedeutung"], [
         ["`bird`, `at`, `span`", "Name aus `birds`, Ort [x, y] und Spannweite in Bildpunkten"],
         ["`heading`", "Flugrichtung: 0 nach rechts, 90 vom Betrachter weg, 180 nach links"],
         ["`bank`", "Schräglage nach rechts, in Grad"],
         ["`view`", "Aus welchem Winkel von unten man ihn sieht; ohne Angabe 40"],
         ["`beat`", "Stand der Flügel, 360 für einen Schlag: `\"900 * t\"` sind 2,5 Schläge je Sekunde"],
         ["`flap`", "1 schlägt, 0 gleitet, dazwischen ein Übergang; ohne Angabe 1"],
         ["`shade`", "unter 1 dunkler"]],
        [130, 351.9]),

    # --------------------------------------------------------------------------------------------
    H2("gdsolid", "Körper im Raum"),
    P("`solid` zeichnet ebene Flächen und runde Körper, die sich im Raum drehen und dabei das Licht einfangen, etwa ein "
      "Segelflugzeug oder ein Paket. Darin zeigt x nach vorn, y nach rechts und z nach oben; 1 ist so lang wie `size`."),
    TAB(["Angabe", "Bedeutung"], [
         ["`at`, `size`", "Ort [x, y] und Größe in Bildpunkten. Beide sind Pflicht."],
         ["`heading`, `bank`, `view`", "Wie bei Vögeln, für alles, was fliegt"],
         ["`\"tumble\": [a, b, c]`", "Stattdessen für alles, was taumelt. In Ruhe zeigt x nach rechts, y vom Betrachter weg und z nach oben; `c` "
          "dreht um die Hochachse, `b` kippt, `a` dreht in der Bildebene."],
         ["`sort`", "`true` zeichnet das Fernste zuerst, für bis zu 128 Formen. Sonst gilt die Reihenfolge in der Datei."]],
        [150, 331.9]),
    TAB(["In `solid` erlaubt", "Bedeutung"], [
         ["`\"face\": [[x, y, z], …]`", "Fläche mit 3 bis 8 Ecken in einer Ebene; `through` von 0 bis 1 lässt Licht durch (ohne Angabe 0.35)"],
         ["`\"body\": [[x, r], …]`", "Runder Körper: 2 bis 9 Radien entlang x, etwa ein Rumpf"],
         ["`\"rod\": [[x, y, z], …]`, `\"width\"`", "Stab oder Seil durch 2 bis 8 Punkte"],
         ["`\"glow\": [x, y, z, r]`", "Lampe"],
         ["`\"repeat\"`", "wie oben"]],
        [180, 301.9]),

    # --------------------------------------------------------------------------------------------
    H2("gdexamples", "Beispiele", page=True),
    P("Diese fünf Gäste zeigen mit dem Luftballon aus Abschnitt {gdfile} fast alles, was möglich ist. Sie laufen so, wie sie "
      "hier stehen. Entenfamilie und Storch bringt das Display schon mit, die anderen liegen als Dateien im Projekt im "
      "Ordner `guests`. Dort sammeln sich weitere Gäste zum Herunterladen, und Sie finden dort die Regeln, um einen eigenen "
      "beizusteuern. Einrückungen und Zeilenumbrüche sind für das Display gleichgültig."),
    H3("Papierflieger: eigene Funktionen und eine Flugbahn"),
    FIG("ex_plane", width=200, side=True, cap="Mitten im Looping: Die Nase zeigt immer dorthin, wohin er fliegt."),
    CODE(example("papierflieger")),
    P("`px(s)` und `py(s)` sagen, wo der Flieger nach s Sekunden ist. Weil es Funktionen sind, lässt sich auch nach dem Ort "
      "0,1 Sekunden später fragen; `atan2` macht daraus die Richtung der Nase. `smooth` lässt den Winkel `turned` in 3,2 "
      "Sekunden von 0 auf 360 Grad wachsen, das ist der Looping. Die äußere Gruppe spiegelt mit `d` alles, wenn er von rechts "
      "kommt."),
    H3("Himmelslaternen: viele gleiche Dinge und Licht"),
    FIG("ex_lanterns", width=200, side=True, cap="Die Laternen steigen nacheinander auf und werden mit der Entfernung kleiner."),
    CODE(example("himmelslaternen")),
    P("`repeat` zeichnet bis zu zehn Laternen, `if` lässt die weg, die es bei diesem Auftritt nicht gibt oder die noch nicht "
      "gestartet sind. `hash(i)` gibt jeder ihren festen Platz. Jede hat mit `s` ihre eigene Zeit, die 2,5 Sekunden nach der "
      "vorigen beginnt. `noise` lässt die Flamme flackern, `\"light\": \"own\"` das Papier leuchten."),
    H3("Entenfamilie: Teile wiederverwenden"),
    FIG("ex_ducks", width=200, side=True, cap="Eine Zeichnung, zwei Größen und zwei Farben"),
    CODE(example("ducks")),
    P("Die Ente steht einmal in `parts` und bekommt ihre Farben mit `with`. Die Küken folgen im Abstand von 21 Bildpunkten und "
      "holen mit `noise` mal auf, mal fallen sie zurück. Das Wasser liegt als halb durchsichtige Fläche davor. `seen` blendet "
      "alles am Anfang ein und am Ende aus."),
    H3("Storch mit Bündel: ein Vogel"),
    FIG("ex_stork", width=200, side=True, cap="Beine, Schnabel und Bündel sind über den Vogel gezeichnet."),
    CODE(example("stork")),
    P("`beat` läuft mit 560 Grad je Sekunde, das sind gut anderthalb Flügelschläge. `flap` wechselt mit `noise` zwischen "
      "Schlagen und Gleiten. Das Bündel hängt in einer eigenen Gruppe, deren `turn` pendelt."),
    H3("Geschenk am Fallschirm: ein Körper im Raum"),
    FIG("ex_present", width=200, side=True, cap="Das Paket dreht sich unter dem Schirm; das Licht fällt auf jede Seite anders."),
    CODE(example("geschenk")),
    P("Der Boden und vier gleiche Seiten ergeben das Paket. Die Ecken der Seite k liegen bei 90 · k Grad. `tumble` kippt es um 24 "
      "Grad zum Betrachter und dreht es mit 40 Grad je Sekunde. Mit `sort` verdecken die vorderen Seiten die hinteren. Er kommt "
      "nur vom 1. bis 26. Dezember."),

    # --------------------------------------------------------------------------------------------
    H2("gdlimits", "Grenzen und Fehlermeldungen"),
    P("Die Grenzen sorgen dafür, dass kein Gast das Display ausbremst. Beim Laden spielt es die Datei viermal zur Probe durch "
      "und nennt die Grenze, die nicht reicht."),
    TAB(["Für ein Bild", "höchstens", "Für die Datei", "höchstens"], [
         ["Formen", "800", "Größe", "16 384 Byte"],
         ["Punkte", "2 000", "Namen", "160"],
         ["Rechenschritte", "30 000", "Funktionen", "64, 8 ineinander"],
         ["Punkte einer Form", "48", "alle Ausdrücke zusammen", "3 000 Schritte"],
         ["Gruppen ineinander", "8", "ein Auftritt", "300 Sekunden"],
         ["", "", "Speicher", "64 kB"]],
        [130, 90, 150, 111.9]),
    P("Was außerhalb des Himmels liegt, zählt nicht als Form, seine Berechnung aber schon. `round` vervielfacht die Punkte: "
      "Eine Fläche mit 12 Ecken und `\"round\": 4` hat 48."),
    TAB(["Meldung", "Was zu tun ist"], [
         ["Zeile …, Spalte …: kein gültiges JSON",
          "Meist fehlt kurz davor ein Komma, eine Klammer oder ein Anführungszeichen, oder nach dem letzten Eintrag steht ein "
          "Komma zu viel."],
         ["unbekannter Eintrag „…“",
          "Tippfehler, oder die Angabe gehört nicht zu diesem Element. Die Meldung nennt alle erlaubten."],
         ["„…“ fehlt",
          "Eine Pflichtangabe fehlt, oft `color` oder `width`."],
         ["„…“ ist schon vergeben",
          "Der Name ist einer, den das Display kennt, oder Sie haben ihn schon benutzt."],
         ["rnd() gibt es nur in \"start\"",
          "Nehmen Sie `hash(n)` oder rechnen Sie den Zufallswert in `start` aus."],
         ["times: eine ganze Zahl von 1 bis 64",
          "`times` kann kein Ausdruck sein. Schreiben Sie die größte Zahl hin und lassen Sie den Rest mit `if` weg."],
         ["wird in 300 s nicht erreicht",
          "`end` trifft nie zu. Prüfen Sie Vorzeichen und Richtung; bei der Probe weht der Wind auch von der anderen Seite."],
         ["es ist nie etwas zu sehen",
          "Der Gast bleibt außerhalb des Himmels, oder ein `if` trifft nie zu."],
         ["rechnet nach … s zu viel für ein Bild",
          "Weniger Wiederholungen, oder Werte mit `set` und `each` einmal ausrechnen statt an jeder Ecke."],
         ["zu viel für den Speicher",
          "Zu viele Elemente; jedes braucht mit seinen Werten 300 bis 400 Byte. Schreiben Sie Gleiches nur einmal, mit `repeat` oder als Teil in `parts`."]],
        [160, 321.9]),

    # --------------------------------------------------------------------------------------------
    H2("gdtips", "Tipps"),
    TAB(["Thema", "Rat"], [
         ["Platz", "Die Uhr verdeckt etwa x 145 bis 385 und y 100 bis 215. Gut zu sehen sind das obere Drittel und beide Seiten."],
         ["Kommen und Gehen", "Lassen Sie ihn außerhalb beginnen, etwa bei x = -20 oder `W + 20`, und erst enden, wenn er wieder draußen ist. "
          "Verschwindet er mitten im Himmel, sieht das wie ein Fehler aus."],
         ["Größe und Tempo", "30 bis 60 Bildpunkte sind eine gute Größe, 20 bis 40 je Sekunde ein ruhiges Tempo. Die Displays mit 800 × 480 zeigen "
          "etwa 12 Bilder je Sekunde, das CrowPanel mit ESP32-P4 knapp 30; was schnell ist, ruckelt auf den kleineren."],
         ["Flug in die Ferne", "Vögel und Flugzeuge sieht man von unten. Was weiter weg ist, steht deshalb tiefer am Himmel: `\"y0 + sin(40) * "
          "away\"` bei `view` 40. Mit einem Minus flöge er rückwärts."],
         ["Kurven", "Wer eine Kurve fliegt, legt sich erst schräg und dreht dann, umso schneller, je schräger er liegt. Vorlage: `glider`"],
         ["Spuren", "Was liegen bleibt – eine Pfütze, ein Ei –, gehört nicht in die Gruppe, die sich bewegt, sonst läuft es mit."],
         ["Am Boden", "Wer läuft, braucht Boden. `dog` und `cat` bringen einen Streifen Wiese mit, der ein- und ausblendet."],
         ["Vorlagen", "Die mitgelieferten Gäste sind Dateien wie Ihre. „Datei“ auf der Statusseite lädt sie herunter. Lehrreich sind `meteor` "
          "(kurz), `kite` (Kurven), `gulls` (Vögel), `glider` (Körper), `camels` (Beine) und `airliner` (`choose`, `trail`)."]],
        [100, 381.9]),
]

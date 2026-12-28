"""The texts of manual 2.7 that differ from 2.6, German and English. Used by build27.py."""

DE = dict(
    version_old="Version 2.6", version_new="Version 2.7  ·  Ausgabe vom 3. Dezember 2026",
    footer_old="Wetterdisplay · Bedienungsanleitung · Version 2.6",
    footer_new="Wetterdisplay · Bedienungsanleitung · Version 2.7",
    page="Seite %d",
    subject="Bedienungsanleitung Wetterdisplay, Version 2.7",

    # ---- 2.3 and 2.4
    loc_first="Seinen Standort bestimmt",
    loc="Seinen Standort bestimmt das Display selbst anhand der WLAN-Netze in seiner Umgebung. Dafür braucht es "
        "einen Google-Key (Kapitel 5.5); ohne ihn gilt der zuletzt gespeicherte Standort, sonst Hamburg. Der "
        "Standort erscheint als Adresse oben auf der Wetterseite und entscheidet, für welchen Ort Wetter, Radar "
        "und Luftwerte gelten. Er wird gespeichert und etwa einmal im Monat aufgefrischt. Stimmt er nicht, lässt "
        "er sich über die Statusseite neu bestimmen (Kapitel 6).",
    key_h="2.4 Key für die Wetterdaten",
    key_p="Wetter, Vorhersage, Warnungen und Luftqualität liefert OpenWeather. Dafür braucht das Display einen "
          "eigenen Key – eine Zeichenfolge, die Sie dort einmalig anlegen. Solange er fehlt, meldet der Bildschirm "
          "beim Start „OpenWeather-Key fehlt“ und nennt die Adresse, unter der Sie ihn eintragen. Regenradar, "
          "Pollenflug, Wasserstand, Polarlicht und Sternkarte arbeiten auch ohne ihn.",
    key_steps=[
        "Legen Sie auf <b>openweathermap.org</b> ein Konto an und buchen Sie das Abo „One Call by Call“ (One Call "
        "API 3.0). 1000 Abrufe am Tag sind kostenlos, das Display braucht rund 150. Eine Zahlungskarte verlangt "
        "OpenWeather trotzdem; stellen Sie dort die Obergrenze auf 1000 Abrufe am Tag, dann entstehen keine "
        "Kosten (Stand Dezember 2026).",
        "Rufen Sie die Statusseite des Displays im Browser auf (Kapitel 5.1) und gehen Sie zum Bereich "
        "„Zugangsdaten“.",
        "Fügen Sie den Key bei „OpenWeather-Key“ ein und klicken Sie auf „Prüfen und speichern“. Beim allerersten "
        "Mal fragt die Seite, ob sie den sicheren Speicher einrichten darf – was das bedeutet, steht in Kapitel 5.5.",
        "Besteht der Key die Prüfung, holt das Display sofort die Wetterdaten. Lehnt OpenWeather ihn ab, warten Sie "
        "etwas: Ein neuer Key gilt erst nach bis zu zwei Stunden."],

    # ---- 4.10
    sky_h="4.10 Sternkarte",
    sky_p="Links neben dem Wort <b>MOON</b> auf der Wetterseite steht immer ein kleiner Stern (Abbildung in Kapitel "
          "4.9). Ein Tipp auf das Feld MOON öffnet die Sternkarte: den ganzen Himmel über Ihrem Standort, wie er "
          "gerade aussieht – mit Sternen, Sternbildern, Planeten, Mond, Sonne und Satelliten. Ist das "
          "Polarlicht-Symbol zu sehen, öffnet die rechte Hälfte des Felds stattdessen dessen Einzelheiten; dann "
          "tippen Sie auf die linke Hälfte.",
    sky_cap="Die Sternkarte am frühen Morgen, die ISS ist ausgewählt",
    sky_items=[
        "Titel, die Uhrzeit der Karte und bis zu welcher Helligkeit Sterne gezeigt werden (Kapitel 5.2). Auf dem "
        "kleinsten Display heißt der Titel kurz „Himmel“.",
        "Planeten: der Mond und die Planeten über dem Horizont, jeder in seiner Farbe auf der Karte.",
        "Die Karte: Der Rand ist der Horizont, die Mitte der Punkt senkrecht über Ihnen; die gepunkteten Kreise "
        "liegen 30° und 60° hoch. Norden ist oben und – weil man nach oben schaut – Osten links. Sterne sind in "
        "ihrer Farbe gezeichnet, Sternbilder als Linien, Planeten mit einem Ring, der Mond mit seiner Phase, die "
        "Sonne mit Strahlen. Die Farbe des Himmels folgt der Dämmerung.",
        "Die Auswahl: ein gelber Kreis um das angetippte Objekt. Satelliten sind Rauten; die gepunktete Linie zeigt "
        "ihre Bahn in den nächsten zehn Minuten.",
        "Satelliten über dem Horizont, die von der Sonne beschienenen zuerst, dann nach Höhe; die Zahl in Klammern "
        "zählt alle. Passen nicht alle hin, steht unten zum Beispiel „+3 weitere“.",
        "ISS sichtbar: die nächsten Überflüge, bei denen die Raumstation zu sehen ist, mit Uhrzeit und größter Höhe. "
        "Mehr dazu auf der nächsten Seite.",
        "Das ausgewählte Objekt: Name, Höhe über dem Horizont und Himmelsrichtung, dazu bei Planeten die Helligkeit, "
        "beim Mond der beleuchtete Teil, bei Satelliten die Entfernung und ob sie zu sehen sind.",
        "Die Rauten: Weiße Satelliten werden von der Sonne beschienen und sind am dunklen Himmel zu sehen, graue "
        "stehen im Erdschatten. Am Tag sind alle hellblau.",
        "Das X schließt die Sternkarte und führt zurück zur Wetterseite."],
    sky_tap="Ein <b>Tipp</b> auf ein Symbol in der Karte oder auf einen Namen in einer der beiden Listen wählt das "
            "Objekt aus; ein Tipp daneben hebt die Auswahl auf. Die Karte zeichnet sich alle zehn Sekunden neu, "
            "damit die Satelliten weiterziehen. Nach zehn Minuten oder beim Wechsel der Seite schließt sie sich von "
            "selbst.",
    sky_sats="Welche Satelliten gezeigt werden – ab Werk die ISS, die chinesische Raumstation Tiangong und das "
             "Hubble-Teleskop –, stellen Sie auf der Statusseite ein (Kapitel 5.2). Die Bahndaten kommen einmal am "
             "Tag von CelesTrak; die Positionen rechnet das Display selbst aus.",

    # ---- 4.10, second page
    iss_h="Wann die ISS zu sehen ist",
    iss_p=["Gehört die ISS zu den gewählten Satelliten, stehen rechts unter „ISS sichtbar“ ihre nächsten Überflüge: "
           "nach Tagen geordnet die Uhrzeit, zu der sie auftaucht, und wie hoch sie dabei höchstens steht. Je nach "
           "Display passen drei oder vier in die Liste.",
           "Aufgeführt ist nur, was man mit bloßem Auge sehen kann: Der Himmel ist dunkel, die Station wird von der "
           "Sonne beschienen, und sie steht mindestens eine Minute lang 10° oder höher. Die meisten ihrer rund sechs "
           "Überflüge am Tag fallen deshalb weg; manchmal vergehen mehrere Tage ohne einen einzigen. Das Display "
           "rechnet zehn Tage voraus.",
           "Ein <b>Tipp</b> auf einen Überflug öffnet die Vorschau. Die Karte zeigt dann den Himmel, wie er zu dieser "
           "Zeit aussehen wird:"],
    iss_cap="Vorschau auf einen Überflug am nächsten Morgen",
    iss_items=[
        "„Vorschau“ mit Wochentag und Uhrzeit in Gelb: Die Karte gilt für den Augenblick, in dem die ISS am "
        "höchsten zu sehen ist, nicht für jetzt.",
        "Der Weg der ISS: golden, solange sie zu sehen ist, grau gepunktet, solange sie im Erdschatten fliegt. Die "
        "weißen Punkte markieren volle Minuten, der Pfeil die Flugrichtung; die Uhrzeiten nennen Anfang, höchsten "
        "Punkt und Ende.",
        "Der gewählte Überflug ist gelb hinterlegt. Überflüge ab 40° Höhe stehen weiß, flachere bläulich.",
        "Wohin Sie schauen müssen: wie lange und von wann bis wann die ISS zu sehen ist, dann Himmelsrichtung und "
        "Höhe beim Auftauchen (ab), am höchsten Punkt (max) und beim Verschwinden (bis)."],
    iss_back="Ein weiterer Tipp auf denselben Überflug oder auf eine andere Stelle führt zurück zum jetzigen Himmel, "
             "ein Tipp auf einen anderen Überflug zeigt diesen.",
    iss_box=("Zu den Uhrzeiten",
             "Das Display berechnet die Überflüge täglich mit frischen Bahndaten neu. Je weiter einer in der Zukunft "
             "liegt, desto eher verschiebt er sich noch, denn die Bahn der ISS wird von Zeit zu Zeit angehoben. "
             "Schauen Sie deshalb am selben Tag noch einmal nach."),
    sat_box=("Satelliten beobachten",
             "Satelliten sind nur zu sehen, wenn der Himmel dunkel ist, sie selbst aber noch Sonnenlicht abbekommen – "
             "meist in den ersten zwei Stunden nach Sonnenuntergang und vor Sonnenaufgang. Die ISS ist dann heller "
             "als jeder Stern. Verschwindet ein Satellit mitten am Himmel, ist er in den Erdschatten eingetreten."),

    # ---- 5.2, 5.3
    row_sat=["Satelliten", "Welche Satelliten die Sternkarte zeigt: keine, nur die ISS, ISS, Tiangong und Hubble "
             "(Voreinstellung) oder die rund 160 hellsten. Ohne die ISS entfallen auch ihre Überflüge (Kapitel 4.10)."],
    pw_box=("Passwortabfrage",
            "Fragt der Browser beim Speichern nach Benutzername und Passwort, ist das Display geschützt. Der "
            "Benutzername lautet <b>admin</b>; das Passwort wurde im Bereich „Zugangsdaten“ festgelegt (Kapitel 5.5). "
            "Zum bloßen Ansehen der Seite ist kein Passwort nötig."),
    row_mqtt=["Benutzer, Passwort", "Die Zugangsdaten, die der Broker verlangt. Ist MQTT eingeschaltet, wird ein neues "
              "Passwort nur gespeichert, wenn die Anmeldung damit klappt. Es wird danach nicht wieder angezeigt; "
              "bleibt das Feld leer, gilt das gespeicherte weiter."],

    # ---- 5.4
    wifi_h="5.4 WLAN wechseln",
    wifi_p="Im Bereich „WLAN“ stellen Sie ein, mit welchem WLAN sich das Display verbindet – etwa nach einem "
           "Routerwechsel oder einem neuen WLAN-Passwort. Das Einrichtungs-WLAN aus Kapitel 2.2 brauchen Sie dafür "
           "nicht.",
    wifi_steps=[
        "Wählen Sie unter „Netzwerk“ das WLAN aus der Liste; die Balken zeigen die Empfangsstärke. Fehlt es, tippen "
        "Sie auf „Neu suchen“. Ein verstecktes WLAN tragen Sie unter „Netzwerkname (SSID)“ von Hand ein.",
        "Geben Sie das WLAN-Passwort ein. Bleibt das Feld leer, gilt beim selben WLAN das gespeicherte Passwort "
        "weiter; bei einem anderen WLAN bedeutet leer: ein offenes WLAN ohne Passwort.",
        "Klicken Sie auf „Speichern“ und bestätigen Sie die Rückfrage. Das Display startet neu und probiert das neue "
        "WLAN aus.",
        "Klappt die Verbindung, merkt es sich das neue WLAN dauerhaft und ist dort unter seiner gewohnten Adresse "
        "erreichbar (Kapitel 5.1). Hat Ihr Browser-Gerät das WLAN nicht gewechselt, verbinden Sie es zuerst mit dem "
        "neuen."],
    wifi_box=("Wenn es nicht klappt",
              "Kann sich das Display mit dem neuen WLAN nicht verbinden – etwa wegen eines Tippfehlers im Passwort –, "
              "kehrt es nach etwa 20 Sekunden von selbst zum bisherigen zurück und nennt den Grund im Bereich „WLAN“. "
              "Sein Einrichtungs-WLAN öffnet es nur, wenn auch das bisherige nicht mehr erreichbar ist (Kapitel 2.2)."),

    # ---- 5.5
    cred_h="5.5 Zugangsdaten",
    cred_p="Im Bereich „Zugangsdaten“ stehen die Keys für die Internetdienste und das Passwort der Statusseite. Das "
           "Display prüft neue Werte, bevor es sie speichert. Besteht ein Key die Prüfung nicht, bleibt der alte "
           "gültig, und die Seite nennt den Grund.",
    cred_head=["Feld", "Bedeutung"],
    cred_rows=[
        ["OpenWeather-Key", "Für Wetter, Vorhersage, Warnungen und Luftqualität; ohne ihn bleiben diese Werte leer. Wie "
         "Sie ihn bekommen, steht in Kapitel 2.4."],
        ["Google-Key", "Freiwillig. Damit bestimmt das Display seinen Standort und die Adresse dazu (Kapitel 2.3). Der "
         "Key muss bei Google für die „Geolocation API“ und die „Geocoding API“ freigeschaltet sein. „Google-Key "
         "löschen“ entfernt ihn wieder; der gespeicherte Standort bleibt."],
        ["Web-Passwort", "Freiwillig, 8 bis 64 Zeichen, zweimal einzugeben. Ist es gesetzt, verlangt die Seite für jede "
         "Änderung und für neue Firmware den Benutzernamen <b>admin</b> und dieses Passwort. Ohne Web-Passwort kann "
         "jeder in Ihrem WLAN das Display verstellen. „Web-Passwort entfernen“ hebt den Schutz auf."]],
    cred_safe_h="Der sichere Speicher",
    cred_safe="Keys und Passwörter, auch die für WLAN und MQTT, liegen verschlüsselt im Display. Den Schlüssel dafür "
              "erzeugt es beim ersten Speichern zufällig und schreibt ihn fest in seinen Chip; vorher fragt die Seite "
              "nach. Auslesen lässt er sich nicht. Von einem gespeicherten Key zeigt die Statusseite nur die letzten "
              "vier Zeichen.",
    cred_warn=("Einmalig und endgültig",
               "Das Einrichten des sicheren Speichers lässt sich nicht rückgängig machen. Dem Display schadet es nicht; "
               "es belegt einen der sechs Schlüsselplätze im Chip. Wird die Platine getauscht oder ihr Speicher "
               "gelöscht, geben Sie die Keys neu ein."),
    cred_box=("Gut zu wissen",
              "Notieren Sie das Web-Passwort: Ist es vergessen, hilft nur, das Display über USB vollständig zu löschen "
              "und neu aufzuspielen. Dabei gehen Einstellungen, Keys und Klimaaufzeichnung verloren. Die Statusseite "
              "überträgt Eingaben unverschlüsselt; geben Sie Keys und Passwörter deshalb nur in einem WLAN ein, dem "
              "Sie vertrauen."),

    # ---- 8
    help_rows=[
        ["„OpenWeather-Key fehlt“ oder „Kein OpenWeather-Key“", "Tragen Sie auf der Statusseite den Key für die "
         "Wetterdaten ein (Kapitel 2.4)."],
        ["„OpenWeather lehnt den Key ab“ auf der Statusseite", "Ein neuer Key gilt erst nach bis zu zwei Stunden. "
         "Außerdem muss das Abo „One Call by Call“ gebucht sein (Kapitel 2.4)."],
        ["„Neues WLAN … nicht übernommen“ auf der Statusseite", "Das Passwort war falsch oder das WLAN außer Reichweite. "
         "Das Display ist beim bisherigen geblieben (Kapitel 5.4)."],
        ["„keine in den nächsten 10 Tagen“ unter „ISS sichtbar“", "Kein Fehler: Die ISS fliegt zurzeit nur am Tag oder "
         "im Erdschatten über Sie hinweg (Kapitel 4.10)."]],

    # ---- 9
    hist_head=["Version", "Datum", "Änderung"],
    hist=["2.7", "3. Dezember 2026",
          "Neu: Keys und Passwörter werden auf der Statusseite eingetragen, geprüft und verschlüsselt gespeichert "
          "(Kapitel 2.4 und 5.5). Die Sternkarte nennt die nächsten sichtbaren Überflüge der ISS und zeigt eine "
          "Vorschau (4.10). Klappt ein WLAN-Wechsel nicht, kehrt das Display ins bisherige WLAN zurück (5.4). "
          "Angepasst: Standort, Einstellungen, Home Assistant und Hilfe (2.3, 5.2, 5.3 und 8)."],
)

EN = dict(
    version_old="Version 2.6", version_new="Version 2.7  ·  issued 3 December 2026",
    footer_old="Weather display · User manual · Version 2.6",
    footer_new="Weather display · User manual · Version 2.7",
    page="Page %d",
    subject="Weather display user manual, version 2.7",

    loc_first="The display determines its location",
    loc="The display determines its location itself from the WiFi networks around it. For this it needs a Google key "
        "(chapter 5.5); without one it uses the location stored last, or else Hamburg. The location appears as an "
        "address at the top of the weather page and decides for which place weather, radar and air values apply. It is "
        "stored and refreshed about once a month. If it is wrong, it can be determined again from the status page "
        "(chapter 6).",
    key_h="2.4 Key for the weather data",
    key_p="Weather, forecast, warnings and air quality come from OpenWeather. For these the display needs a key of its "
          "own – a string of characters that you create there once. As long as it is missing, the screen says "
          "“OpenWeather key missing” while starting and gives the address at which to enter it. Rain radar, pollen, "
          "water level, aurora and star map work without it.",
    key_steps=[
        "Create an account at <b>openweathermap.org</b> and take out the “One Call by Call” subscription (One Call API "
        "3.0). 1000 requests a day are free, and the display needs about 150. OpenWeather asks for a payment card all "
        "the same; set the limit there to 1000 requests a day and there will be no charges (as of December 2026).",
        "Open the display's status page in the browser (chapter 5.1) and go to the “Credentials” section.",
        "Paste the key into “OpenWeather key” and click “Check and save”. The very first time, the page asks whether it "
        "may set up the secure storage – chapter 5.5 explains what that means.",
        "If the key passes the check, the display fetches the weather data at once. If OpenWeather refuses it, wait a "
        "while: a new key takes up to two hours to become active."],

    sky_h="4.10 Star map",
    sky_p="To the left of the word <b>MOON</b> on the weather page there is always a small star (figure in chapter 4.9). A "
          "tap on the MOON box opens the star map: the whole sky above your location as it looks right now – with "
          "stars, constellations, planets, moon, sun and satellites. While the aurora symbol shows, the right half of "
          "the box opens the aurora details instead; tap the left half then.",
    sky_cap="The star map early in the morning, with the ISS selected",
    sky_items=[
        "Title, the time of the map and down to which brightness stars are shown (chapter 5.2).",
        "Planets: the moon and the planets above the horizon, each in its colour on the map.",
        "The map: the edge is the horizon, the centre the point straight above you; the dotted circles are 30° and 60° "
        "high. North is at the top and – because you look up – east on the left. Stars are drawn in their colour, "
        "constellations as lines, planets with a ring, the moon with its phase, the sun with rays. The colour of the "
        "sky follows the twilight.",
        "The selection: a yellow circle round the object you tapped. Satellites are diamonds; the dotted line shows "
        "their path over the next ten minutes.",
        "Satellites above the horizon, the sunlit ones first, then by altitude; the number in brackets counts all of "
        "them. If not all fit, the last line says, for example, “+3 more”.",
        "ISS visible: the next passes on which the space station can be seen, with the time and the greatest altitude. "
        "More about them on the next page.",
        "The selected object: name, altitude above the horizon and direction, plus the brightness of a planet, the lit "
        "part of the moon, or a satellite's distance and whether it can be seen.",
        "The diamonds: white satellites are lit by the sun and visible in a dark sky, grey ones are in the earth's "
        "shadow. In daytime all are light blue.",
        "The X closes the star map and returns to the weather page."],
    sky_tap="A <b>tap</b> on a symbol on the map or on a name in one of the two lists selects the object; a tap elsewhere "
            "clears the selection. The map redraws every ten seconds so that the satellites move on. It closes by "
            "itself after ten minutes or when you change the page.",
    sky_sats="Which satellites are shown – by default the ISS, the Chinese space station Tiangong and the Hubble telescope "
             "– is set on the status page (chapter 5.2). The orbit data come from CelesTrak once a day; the display "
             "computes the positions itself.",

    iss_h="When the ISS can be seen",
    iss_p=["If the ISS is among the chosen satellites, its next passes are listed on the right under “ISS visible”: by day, "
           "the time at which it appears and how high it gets at most. Depending on the display, three or four fit in "
           "the list.",
           "Only what can be seen with the naked eye is listed: the sky is dark, the station is lit by the sun, and it "
           "stands 10° or higher for at least a minute. Most of its six or so passes a day drop out for that reason; "
           "sometimes several days go by without a single one. The display looks ten days ahead.",
           "A <b>tap</b> on a pass opens the preview. The map then shows the sky as it will look at that time:"],
    iss_cap="Preview of a pass the next morning",
    iss_items=[
        "“Preview” with weekday and time in yellow: the map is for the moment at which the ISS is seen highest, not for "
        "now.",
        "The path of the ISS: golden while it can be seen, dotted grey while it flies in the earth's shadow. The white "
        "dots mark full minutes, the arrow the direction of flight; the times give the beginning, the highest point and "
        "the end.",
        "The chosen pass is highlighted in yellow. Passes of 40° and more are white, lower ones bluish.",
        "Where to look: for how long and from when to when the ISS can be seen, then direction and altitude when it "
        "appears (at), at the highest point (max) and when it disappears (to)."],
    iss_back="Another tap on the same pass, or a tap anywhere else, returns to the present sky; a tap on another pass shows "
             "that one.",
    iss_box=("About the times",
             "The display computes the passes anew every day from fresh orbit data. The further ahead a pass is, the more "
             "likely it is to shift, because the orbit of the ISS is raised from time to time. So have another look on "
             "the day itself."),
    sat_box=("Watching satellites",
             "Satellites can only be seen when the sky is already dark but they still catch sunlight – mostly in the first "
             "two hours after sunset and before sunrise. The ISS is then brighter than any star and crosses the sky in a "
             "few minutes. If a satellite vanishes in mid-sky, it has entered the earth's shadow."),

    row_sat=["Satellites", "Which satellites the star map shows: none, only the ISS, ISS, Tiangong and Hubble (default), or "
             "the brightest 160 or so. Without the ISS, its passes are not listed either (chapter 4.10)."],
    pw_box=("Password prompt",
            "If the browser asks for a user name and password when saving, the display is protected. The user name is "
            "<b>admin</b>; the password was set in the “Credentials” section (chapter 5.5). No password is needed just to "
            "look at the page."),
    row_mqtt=["User, Password", "The credentials the broker asks for. While MQTT is on, a new password is only stored if "
              "logging in with it works. It is not shown again afterwards; if the field stays empty, the stored one "
              "remains valid."],

    wifi_h="5.4 Changing the WiFi",
    wifi_p="In the “WiFi” section you set which WiFi the display joins – after a new router or a new WiFi password, for "
           "instance. You do not need the setup WiFi from chapter 2.2 for this.",
    wifi_steps=[
        "Under “Network” choose the WiFi from the list; the bars show the signal strength. If it is missing, click "
        "“Search again”. Enter a hidden WiFi by hand under “Network name (SSID)”.",
        "Enter the WiFi password. If the field stays empty, the stored password remains valid for the same WiFi; for a "
        "different WiFi, empty means an open WiFi without a password.",
        "Click “Save” and confirm the question. The display restarts and tries the new WiFi.",
        "If the connection works, it remembers the new WiFi permanently and can be reached there at its usual address "
        "(chapter 5.1). If your browser device has not changed WiFi, connect it to the new one first."],
    wifi_box=("If it does not work",
              "If the display cannot join the new WiFi – because of a typo in the password, for instance – it returns to "
              "the previous one by itself after about 20 seconds and gives the reason in the “WiFi” section. It only "
              "opens its setup WiFi if the previous one cannot be reached any more either (chapter 2.2)."),

    cred_h="5.5 Credentials",
    cred_p="The “Credentials” section holds the keys for the internet services and the password of the status page. The "
           "display checks new values before it stores them. If a key fails the check, the old one remains valid and the "
           "page gives the reason.",
    cred_head=["Field", "Meaning"],
    cred_rows=[
        ["OpenWeather key", "For weather, forecast, warnings and air quality; without it these values stay empty. Chapter "
         "2.4 explains how to get one."],
        ["Google key", "Optional. With it the display determines its location and the address that goes with it (chapter "
         "2.3). The key must be enabled at Google for the “Geolocation API” and the “Geocoding API”. “Remove Google key” "
         "deletes it again; the stored location is kept."],
        ["Web password", "Optional, 8 to 64 characters, to be entered twice. Once it is set, the page asks for the user "
         "name <b>admin</b> and this password for every change and for new firmware. Without a web password anyone on "
         "your WiFi can change the display's settings. “Remove web password” lifts the protection."]],
    cred_safe_h="The secure storage",
    cred_safe="Keys and passwords, including those for WiFi and MQTT, are kept encrypted in the display. It creates the key "
              "for this at random when something is saved for the first time and writes it permanently into its chip; "
              "the page asks before that. It cannot be read out. Of a stored key the status page only shows the last "
              "four characters.",
    cred_warn=("Once and for good",
               "Setting up the secure storage cannot be undone. It does the display no harm; it takes one of the six key "
               "slots in the chip. If the board is replaced or its memory erased, enter the keys again."),
    cred_box=("Good to know",
              "Make a note of the web password: if it is forgotten, the only way is to erase the display completely over "
              "USB and install it anew. Settings, keys and the climate recording are lost in the process. The status page "
              "sends what you enter unencrypted, so only enter keys and passwords on a WiFi you trust."),

    help_rows=[
        ["“OpenWeather key missing” or “No OpenWeather key”", "Enter the key for the weather data on the status page "
         "(chapter 2.4)."],
        ["“OpenWeather refuses the key” on the status page", "A new key takes up to two hours to become active. The “One "
         "Call by Call” subscription is needed as well (chapter 2.4)."],
        ["“New network … not taken” on the status page", "The password was wrong or the WiFi out of range. The display has "
         "stayed on the previous one (chapter 5.4)."],
        ["“none in the next 10 days” under “ISS visible”", "Not a fault: at present the ISS only passes over you by day or "
         "in the earth's shadow (chapter 4.10)."]],

    hist_head=["Version", "Date", "Change"],
    hist=["2.7", "3 December 2026",
          "New: keys and passwords are entered, checked and stored encrypted on the status page (chapters 2.4 and 5.5). "
          "The star map lists the next visible passes of the ISS and shows a preview (4.10). If changing the WiFi fails, "
          "the display returns to the previous one (5.4). Adapted: location, settings, Home Assistant and "
          "troubleshooting (2.3, 5.2, 5.3 and 8)."],
)

# Weatherdisplay for ESP32

**Deutsch** · [English](README.en.md)

Na toll, die gefühlte 543. Wetterstation auf GitHub. Aber warum? Nun, vor zwei Jahren fing ich an mit einem ESP32-S3
und einem kleinen 3.5" TFT Display zu experimentieren. Eine Wetterstation mit einem internen Sensor fand ich ein recht
passendes Versuchsobjekt, also ging ich ans Werk. Jede Zeile des Source Codes war an vielen Abenden von Hand geschrieben
und nach einer Zeit war ich sehr zufrieden. Viele Monate lief das Display, bis ich die Idee hatte, das Grundgerüst mit
Hilfe von Claude Code zu verbessern. Nunja, diese Experimente sind "etwas" ausgeartet... 😉

Meines Erachtens hat das Projekt inzwischen einen Stand und eine Qualität erreicht, die für andere Menschen interessant
sein könnten. Daher habe ich mich entschlossen dieses Projekt öffentlich zu machen. Über Anregungen, Kritik (und
natürlich auch Lob... 😉) würde ich mich freuen.

Das Projekt ist für die private Nutzung frei, aber falls es jemand kommerziell nutzen möchte, braucht er meine Erlaubnis.
Ich wünsche euch auf jeden Fall viel Spaß damit und bin gespannt, was ihr daraus macht 🙂

Wer mag, kann mir [einen Kaffee spendieren](https://buymeacoffee.com/skipper42) ☕ Das ist völlig freiwillig!

Auch würde ich mich freuen, von euren Projekten zu erfahren oder eure neuen Gäste in das Repository aufzunehmen. Ich bin
gespannt!

**Ein Wetterdisplay für Touchpanels mit ESP32-S3 und ESP32-P4**, eine Firmware für acht Displays: sechs mit ESP32-S3, zwei
mit ESP32-P4.

| Displays | Auflösung |
|---|---|
| Waveshare ESP32-S3-Touch-LCD-5, -7 und -7C | 800 × 480 |
| Elecrow CrowPanel Advance 7" mit ESP32-S3 (`rgb800e`) | 800 × 480 |
| Elecrow CrowPanel Advanced 7" und 9" mit ESP32-P4 | 1024 × 600 |
| Waveshare ESP32-S3-Touch-LCD-5B | 1024 × 600 |
| Eigenbau: ESP32-S3 mit ILI9488-Panel | 480 × 320 |

Genaueres steht unter [Boards](#boards).

**Für das Raumklima braucht es einen Sensor:** Schließen Sie per I2C einen **BME280** oder einen **SCD4x** (SCD40, SCD41 oder
SCD43) an. Das Display erkennt ihn beim Start von selbst.

| Sensor | Misst im Raum |
|---|---|
| BME280 | Temperatur, Luftfeuchte, Luftdruck |
| SCD4x | Temperatur, Luftfeuchte, **CO2** |

Alles andere läuft auch ohne Sensor, nur die Innenwerte bleiben dann leer. Pins und Adressen stehen unter
[Sensor anschließen](#sensor-anschließen).

- **Sieben Touch-Seiten**: Wetter, Regenradar mit Vorhersage, Stundenvorhersage, Wasserstand der Elbe,
  Flugzeuge in der Umgebung, Raumklima mit CO2, Luftqualität und Pollen
- **Mehr auf der Wetterseite**: Hinweise zu Schirm und Frost, Lüftungsempfehlung, Polarlicht-Vorhersage,
  Sternkarte mit den nächsten sichtbaren ISS-Überflügen, amtliche Bevölkerungsschutz-Warnungen (NINA) als
  rotes Band
- **Ein lebendiger Himmel** hinter der Uhr auf den Displays von Waveshare mit 800 × 480 und auf beiden CrowPanels: das
  Wetter des Augenblicks, und ab und zu kommt einer von 51 Gästen vorbei, von Möwen und Segelflugzeug bis zum Schneemann,
  der seinem Hut nachläuft
- **Statusseite im Browser**: aktuelle Werte, alle Einstellungen, Updates, Protokoll; deutsch und englisch
  wie das Display
- **Schnittstellen**: MQTT mit Home-Assistant-Erkennung, das Display im Browser zum Ansehen und Bedienen, z. B. in
  einem Dashboard, JSON, Prometheus
- Nachtmodus, verschlüsselt gespeicherte Keys, HTTPS mit Zertifikatsprüfung

Bedienungsanleitungen (PDF): [Deutsch](docs/Wetterdisplay_Bedienungsanleitung.pdf),
[English](docs/WeatherDisplay_UserManual.pdf). Sie beschreiben jede Seite, jede Einstellung und den Weg zu
den Keys; diese Datei ist der Überblick und beschreibt Bau und Installation.

**Ohne Kompilieren installieren:** Die [Installationsseite](https://skipper42-dev.github.io/Weatherdisplay-for-ESP32/?lang=de) spielt die fertige Firmware im Browser über USB auf ein neues
Board.

**Inhalt**

- **Was es kann:** [Bilder](#bilder) · [Seiten](#seiten) · [Gäste am Himmel](#gäste-am-himmel)
- **Einrichten:** [Boards](#boards) · [Erste Installation](#erste-installation) · [Selbst kompilieren](#selbst-kompilieren) · [Keys und Passwörter](#keys-und-passwörter) · [Updates](#updates)
- **Nachschlagen:** [Statusseite und Schnittstellen](#statusseite-und-schnittstellen) · [Datenquellen](#datenquellen) · [PSRAM mit 80 oder 120 MHz](#psram-mit-80-oder-120-mhz) · [Entwicklung](#entwicklung) · [Dokumentation](#dokumentation) · [Lizenz und Entstehung](#lizenz-und-entstehung)

## Bilder

<p align="center">
  <img src="docs/images/de/weather.png" width="620" alt="Wetterseite: der Tagesbogen mit Uhr und Datum, dahinter das Wetter des Augenblicks, die Werte außen und innen, vier Tage Vorhersage mit Wind und Regen und der Mond mit den Symbolen für Sternkarte und Polarlicht"><br>
  <em>Die Wetterseite, mit der das Display startet. Zu den anderen geht es durch Wischen.</em>
</p>

<div align="center">
<table>
  <tr>
    <td width="50%" align="center"><img src="docs/images/de/radar.png" width="400" alt="Regenradar rund um Hamburg mit einer roten Wetterwarnung"><br>
      <b>Regenradar</b> mit Vorhersage, Wetterwarnungen und dem Regen der nächsten Stunde</td>
    <td width="50%" align="center"><img src="docs/images/de/hourly.png" width="400" alt="Temperaturkurve und Regenbalken über 48 Stunden"><br>
      <b>Stundenvorhersage</b> für 24 oder 48 Stunden</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/de/elbe.png" width="400" alt="Tidekurve der Elbe mit den Sturmflut-Marken"><br>
      <b>Wasserstand</b> der Elbe mit Tiden und Sturmflut-Marken</td>
    <td width="50%" align="center"><img src="docs/images/de/aircraft.png" width="400" alt="Karte mit Flugzeugsymbolen und den Einzelheiten zu einem Flugzeug"><br>
      <b>Flugzeuge</b> in der Umgebung; ein Tipp zeigt Typ, Strecke und Höhe</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/de/climate.png" width="400" alt="Kurven für Temperatur, Feuchte, CO2 und Luftdruck"><br>
      <b>Raumklima</b> mit CO2, über 24 Stunden, 7 Tage oder ein Jahr</td>
    <td width="50%" align="center"><img src="docs/images/de/air.png" width="400" alt="Luftqualitätsindex und Pollenbalken"><br>
      <b>Luftqualität und Pollen</b>, heute und morgen</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/de/umbrella.png" width="400" alt="Außentemperatur und Luftfeuchte, daneben die Windrose, darunter ein gelber, geschlossener Schirm mit den Worten Regen ab 17:00"><br>
      <b>Außen</b>: Schirm mitnehmen, Regen ab 17:00</td>
    <td width="50%" align="center"><img src="docs/images/de/outlook.png" width="400" alt="Fenster mit den nächsten 24 Stunden: Temperaturkurve, Regenbalken und ein Streifen aus trockenen und nassen Stunden"><br>
      <b>Die nächsten 24 Stunden</b>, geöffnet mit einem Tipp auf Außen</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/de/symbols.png" width="400" alt="Ein Tag der Vorhersage und der Mond, links von ihm ein Sternsymbol, rechts ein Polarlichtsymbol"><br>
      <b>Ein Tag und der Mond</b>, mit den Symbolen für Sternkarte und Polarlicht</td>
    <td width="50%" align="center"><img src="docs/images/de/aurora.png" width="400" alt="Polarlicht-Fenster mit Kp-Werten, dunklen Stunden, Wolken und der Kp-Vorhersage als Balken"><br>
      <b>Polarlicht</b>: Kp-Index, dunkle Stunden und Wolken</td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/de/stars.png" width="400" alt="Sternkarte mit der Bahn eines ISS-Überflugs"><br>
      <b>Sternkarte</b> mit Planeten, Satelliten und den nächsten sichtbaren ISS-Überflügen</td>
    <td width="50%" align="center"><img src="docs/images/de/warning.png" width="400" alt="Text einer amtlichen Warnung mit Verhaltenshinweisen"><br>
      <b>Amtliche Warnung</b>, geöffnet mit einem Tipp auf das rote Band</td>
  </tr>
</table>
</div>

<p align="center">
  <img src="docs/images/de/guests.webp" width="820" alt="Neun Bilder des Himmels hinter der Uhr, bei Tag, bei Nacht, bei Regen, Schnee und Nebel, jedes mit einem anderen Gast"><br>
  <em>Neun der 51 Gäste: Heißluftballon, Airbus Beluga, Dachs mit Propellermütze · Feuerspeiender Drache, Kamelkarawane,
  Katze und Maus · Kind im Friesennerz, Schneemann mit Hut, Geisterschiff</em>
</p>

Alle Bilder zeigen Beispielwerte. Karten und Radar: © Deutscher Wetterdienst.

## Seiten

Wischen nach links und rechts führt reihum durch Wetter, Regenradar, Stundenvorhersage, Wasserstand und Flugzeuge;
von der Wetterseite geht es nach unten zum Raumklima und nach oben zu Luft und Pollen. Jede Seite außer der
Wetterseite lässt sich auf der Statusseite abschalten: Sie wird dann übersprungen, und was nur sie braucht, wird
nicht mehr abgerufen.

| Seite | Zeigt | Ein Tipp |
|---|---|---|
| Wetter | den Tagesbogen mit Uhr und Datum, außen, innen, vier Tage, Sonne und Mond | öffnet ein Fenster, siehe unten |
| Regenradar | gemessenen Regen und Vorhersage als Film in 5-Minuten-Schritten, amtliche Wetterwarnung, Regen der nächsten Stunde | hält den Film an; auf die Warnung: ihr Text |
| Stundenvorhersage | Temperatur, Niederschlag und dessen Wahrscheinlichkeit | 24 oder 48 Stunden |
| Wasserstand | die Elbe bei St. Pauli, gemessen und vorhergesagt, Tiden, Sturmflutklasse; jeden anderen Pegel des BSH über seine Kennung | zwei Tage oder die ganze Vorhersage |
| Flugzeuge | die Flugzeuge rund um das Display, Symbol nach Typ, Farbe nach Höhe | Einzelheiten mit Fluggesellschaft und Strecke |
| Raumklima | Temperatur, Feuchte, Luftdruck, Taupunkt, CO2, Lüftungsempfehlung | 24 Stunden, 7 Tage oder ein Jahr |
| Luft und Pollen | Luftqualitätsindex, Schadstoffe, Pollen von acht Arten | heute oder morgen |

Was ein Tipp auf der Wetterseite öffnet:

| Tipp auf | Öffnet |
|---|---|
| den Bogen (kleines Panel: die Uhr) | Systeminfo: Versionen, Speicher, Netz, Alter der Daten, QR-Code zur Statusseite |
| Außen | die nächsten 24 Stunden: wann es regnet, wie die Nacht wird |
| Innen | die Lüftungsempfehlung, solange ihr Fenstersymbol zu sehen ist |
| die letzte Spalte oder den Mond am Bogen | Sternkarte |
| die rechte Hälfte der letzten Spalte, solange das Polarlichtsymbol zu sehen ist | Polarlicht-Vorhersage; das Symbol erscheint, wenn für die Nacht Kp 5 oder mehr erwartet wird |
| das rote Band | den Text der amtlichen Warnung |

Schirm, Frost und Glätte werden aus der Vorhersage berechnet. In einem Test über elf Jahre Hamburger Wetter fand das
Warndreieck auf dem Display nur 3 bis 4 von 10 Tagen mit Glatteis. **Kein Dreieck ist also keine Entwarnung.** Auch die amtlichen
Warnungen sind nur eine Annehmlichkeit und ersetzen kein Warngerät: Ohne WLAN oder Strom zeigt das Display nichts.

Die Innenwerte kommen von einem SCD4x oder BME280 am I2C-Bus des Boards ([Sensor anschließen](#sensor-anschließen)). Ohne
Sensor bleiben sie leer.

## Gäste am Himmel

Alle paar Minuten zieht etwas Kleines am Himmel hinter der Uhr vorbei. Welcher Gast kommen kann, hängt von Himmel,
Temperatur, Wind, Uhrzeit und Jahreszeit ab, und manche halten sich an ihre Tage:

| Wann | Zum Beispiel |
|---|---|
| am Tag | Möwen (eine stiehlt ein Fischbrötchen), Bussard, Segelflugzeug, Airbus Beluga, Hund, Eichhörnchen, von März bis August ein Storch |
| in der Nacht | Eule, Fledermäuse, Sternschnuppe, Planeten mit ihren Namen, feuerspeiender Drache, bei bedecktem Himmel ein Waschbär an der Mülltonne, ab 23 Uhr Schäfchen zum Zählen |
| bei Regen, Schnee und Nebel | Kind im Friesennerz, Frosch, Igel, bei kräftigem Regen ein U-Boot und ein Delfin mit Nachwuchs, bei Starkregen die Arche Noah · Schneemann, Räumfahrzeug · Hirsch, Geisterschiff |
| bei Sturm, Frost und Hitze | fliegender Regenschirm, Wäsche, ab Windstärke 9 eine Kuh · Schlittschuhläuferin, Eisbär beim Angeln · Kamelkarawane, Flamingo-Schwimmreifen |
| an manchen Tagen | Osterhase, Schafe im Strickpulli zur Schafskälte im Juni, Hexe an Halloween, Schlitten an Heiligabend, Feuerwerk zu Silvester |

Im Bereich „Gäste am Himmel“ der Statusseite stellen Sie ein, wie oft einer kommt (aus, selten, normal, oft). Dort
stehen alle in einer Liste, mit dem Grund, warum einer gerade nicht kommt; jeder lässt sich sofort zeigen und einzeln
ausschalten.

Vier Gäste gehören zur Firmware, die anderen 47 sind kleine JSON-Dateien ohne Programmcode. Neue lassen sich ohne
neue Firmware und ohne Neustart schreiben und laden: [docs/GUEST_FILES.md](docs/GUEST_FILES.md) (englisch) oder
Anhang A der Bedienungsanleitungen mit Bildern und Beispielen.

Sieben Gäste sind am 30. Dezember 2026 dazugekommen: Arche Noah, Delfin, Eisbär, Kuh, Fischbrötchen, Schäfchen zählen und Schafe im
Strickpulli. Im Zip von Version 3.12 fehlen sie noch. Läuft auf Ihrem Display 3.12, genügt das neue Dateisystem
[littlefs.bin](https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/download/v3.12/littlefs.bin),
aufgespielt wie unter [Updates](#updates) beschrieben.

**Weitere Gäste** zum Herunterladen gibt es mit Bildern in [guests/](guests/README.md), dazu eine Seite, mit der Sie Gäste
[am PC ansehen](guests/README.md#am-pc-ansehen) und schreiben können. Dort ist auch Platz für einen eigenen: Wie Sie ihn
schicken, steht auf der Seite.

## Boards

| Umgebung | Board | Panel | Speicher | Radarfilm |
|---|---|---|---|---|
| `ili9488` | Eigenbau, ILI9488 + FT6236 | 480 × 320, 8 Bit i80 | N16R8 | 25 Bilder, 2 h |
| `rgb800` | Waveshare ESP32-S3-Touch-LCD-5 und -7 (nicht die -7C) | 800 × 480 RGB | N16R8 | 6 Bilder, 25 min |
| `rgb800c` (Standard) | Waveshare ESP32-S3-Touch-LCD-7C(-BOX) | 800 × 480 RGB | N32R16V, 120 MHz | 25 Bilder, 2 h |
| `rgb800e_120M` | Elecrow CrowPanel Advance 7.0" HMI, ESP32-S3, V1.3–V1.5 | 800 × 480 RGB | N16R8, 120 MHz | 5 Bilder, 20 min |
| `rgb1024` | Waveshare ESP32-S3-Touch-LCD-5B | 1024 × 600 RGB | N16R8 | 2 Bilder, 5 min |
| `dsi1024p4_v1` | Elecrow CrowPanel Advanced 7" und 9", ESP32-P4, V1.1–V1.3 | 1024 × 600 MIPI DSI | 16 MB Flash, 32 MB PSRAM | 13 Bilder, 1 h |
| `dsi1024p4` | dieselben, V2.0 – noch auf keinem Board erprobt | 1024 × 600 MIPI DSI | wie darüber | 13 Bilder, 1 h |

Die beiden Firmwares für den ESP32-P4 gehören zu verschiedenen Chip-Revisionen; die eine startet auf der
anderen nicht ([docs/P4_PORT_PLAN.md](docs/P4_PORT_PLAN.md)). Erprobt sind das 7" mit der Platine V1.3 und das 9" mit der
V1.2. Was die 120 MHz in der Tabelle bedeuten, steht unter
[PSRAM mit 80 oder 120 MHz](#psram-mit-80-oder-120-mhz).

`rgb800e_120M` heißt auf der Statusseite, im Protokoll und im Zip eines Releases kurz `rgb800e`.

Das gemalte Wetter hinter dem Sonnenbogen gibt es nur auf `rgb800`, `rgb800c`, `rgb800e_120M` und dem ESP32-P4, und mit ihm die
[Gäste am Himmel](#gäste-am-himmel). Das CrowPanel mit ESP32-S3 hat beides ab Version 3.12; bis 3.11 waren es dort ohne
Himmel 6 Radarbilder. Das Panel mit 480 × 320 hat für die Wetterseite eine eigene Aufteilung ohne
den Bogen.

<details>
<summary>Weitere Umgebungen aus demselben Quelltext</summary>

| Umgebung | Was sie ist |
|---|---|
| `ili9488_stock`, `rgb800_stock`, `rgb1024_stock` | die normale Plattform `espressif32` mit vorkompiliertem ESP-IDF, Code im Flash |
| `rgb800c_80` | das 7C mit PSRAM und Flash bei 80 MHz, als Ausweichlösung |
| `rgb800e` | das CrowPanel (ESP32-S3) bei 80 MHz; baut mit einer Warnung, weil sein Panel mehr PSRAM-Durchsatz braucht, als 80 MHz nachweislich schaffen. Ohne Himmel und Gäste, dafür 7 Radarbilder |
| `rgb800c_lvgl` | das 7C mit Testbildern und Fernsteuerung für die Entwicklung (`/api/lvtest`) |
| `dsi1024p4_v1_c6` | kein Display: aktualisiert den Funkchip des ESP32-P4-Boards (`tools/c6_update.cpp`) |

</details>

### Sensor anschließen

Ein BME280 oder SCD4x kommt mit 3,3 V, GND, SDA und SCL an den I2C-Bus des Boards:

| Umgebung | SDA | SCL |
|---|---|---|
| `ili9488` | GPIO 41 | GPIO 42 |
| `rgb800`, `rgb1024` | GPIO 8 | GPIO 9 |
| `rgb800c` | GPIO 47 | GPIO 48 |
| `rgb800e_120M` (Buchse I2C-OUT) | GPIO 15 | GPIO 16 |
| `dsi1024p4_v1`, `dsi1024p4` (Buchse I2C-OUT) | GPIO 45 | GPIO 46 |

- **Adresse:** Der BME280 muss auf 0x76 stehen (SDO an GND), unter 0x77 findet ihn das Display nicht. Der SCD4x hat immer 0x62.
- **Spannung:** Beim Waveshare ESP32-S3-Touch-LCD-7 lässt sie sich am I2C-Anschluss zwischen 3,3 und 5 V umschalten; stellen Sie
  3,3 V ein.
- Ein BMP280 geht nicht, ihm fehlt die Luftfeuchte.
- Gesucht wird nur beim Start. Haben Sie den Sensor im Betrieb angesteckt, starten Sie das Display neu.
- Sind beide angeschlossen, nimmt das Display den SCD4x.

### Gehäuse

Gehäuse für den 3D-Drucker liegen in [3D/](3D):

- `Waveshare-7-zoll.3mf` für das ESP32-S3-Touch-LCD-7 (nicht für das -7C, das schon ein Gehäuse hat)
- `displaygehäuse-crowpanel-advance-7-0-s3-complete.3mf` für das CrowPanel Advance 7" mit ESP32-S3, mit einem Fach für den Sensor im Fuß
- `crowpanel-7-zoll-komplett.3mf` für das CrowPanel Advanced 7" mit ESP32-P4 (nicht für das 9")

## Erste Installation

1. Die Firmware aufspielen, auf einem von zwei Wegen:

   **Im Browser:** Öffnen Sie auf einem PC die [Installationsseite](https://skipper42-dev.github.io/Weatherdisplay-for-ESP32/?lang=de), wählen Sie Ihr
   Board aus, schließen Sie es per USB an und klicken Sie auf „Installieren“. Ausprobiert ist das mit Chrome und dem CrowPanel
   Advance 7" mit ESP32-S3; Edge und Firefox ab Version 151 können es auch. Dabei wird der ganze Speicher des Boards gelöscht. Läuft
   das Wetterdisplay schon, nehmen Sie deshalb den Weg unter [Updates](#updates).

   **Selbst gebaut:** Das Board per USB anschließen und aufspielen, erst die Firmware und dann das Dateisystem (Bilder, Städte der Flughäfen,
   Gäste am Himmel). In VS Code: Ameisenkopf → **Project Tasks** → Ihre Umgebung → **General → Upload** und danach
   **Platform → Upload Filesystem Image**. Oder im Terminal:

   ```
   pio run -e <Umgebung> -t upload
   pio run -e <Umgebung> -t uploadfs
   ```

   Das CrowPanel mit ESP32-P4 hat zwei USB-Buchsen: Aufgespielt wird über die mit dem CH340K, die andere liefert nur Strom.
   Beide anschließen, denn der Bildschirm braucht viel davon. Wie der Quelltext auf den PC kommt und gebaut wird, steht unter
   [Selbst kompilieren](#selbst-kompilieren).
2. Das Display öffnet das WLAN **Wetterdisplay-Setup** (Passwort `wetter1234`). Verbinden Sie sich damit und
   öffnen Sie http://192.168.4.1, um Ihr WLAN auszuwählen. Nach jedem Verbindungsverlust meldet sich das Display
   von selbst wieder an.
3. Öffnen Sie die Statusseite (Adresse siehe unten, sie steht auch beim Start auf dem Display) und tragen Sie im
   Bereich „Zugangsdaten“ den OpenWeather-Key ein. Mit einem Google-Key bestimmt das Display beim nächsten Start
   seinen Standort selbst.
4. Steht das Display nicht in Mitteleuropa, wählen Sie auf der Statusseite im Bereich „Einstellungen“ die Zeitzone.

Die Statusseite steht unter `http://<Name>.local/`: `wetterdisplay-480`, `-800`, `-800c`, `-800e`, `-1024`
oder `-p4`. Das 5"- und das 7"-Display von Waveshare teilen sich `wetterdisplay-800`, die beiden
CrowPanels mit ESP32-P4 `wetterdisplay-p4`. Sind zwei Displays mit demselben Namen in einem Netz, hilft die IP-Adresse; für
MQTT geben Sie dann einem von beiden auf der Statusseite ein anderes „Topic“. Die Seite startet auf Deutsch.

## Selbst kompilieren

Nur nötig, wenn Sie etwas ändern möchten. Die fertige Firmware kommt ohne all das [aus dem Browser](#erste-installation) aufs Board.

Programmieren müssen Sie dafür nicht können. Sie brauchen einen PC mit Internet, rund 15 GB freien Platz und ein
USB-Kabel, das auch Daten überträgt, nicht nur Strom. Gebaut wurde das Projekt bisher nur unter Windows 11; Linux und macOS
hat noch niemand ausprobiert.

### 1. Programme installieren

1. **Git** von [git-scm.com](https://git-scm.com/downloads); die Vorgaben des Installationsprogramms passen. Es holt den
   Quelltext, und PlatformIO braucht es für die Plattform.
2. **Visual Studio Code** von [code.visualstudio.com](https://code.visualstudio.com/). War es schon offen, als Git
   dazukam, starten Sie es neu.

### 2. PlatformIO hinzufügen

1. In VS Code links auf das Symbol **Extensions** klicken (`Strg`+`Umschalt`+`X`).
2. Nach **PlatformIO IDE** suchen und die Erweiterung von *PlatformIO* installieren.
3. Warten, bis unten rechts gemeldet wird, dass die Installation fertig ist. Das dauert einige Minuten. Danach VS Code
   neu starten. Links erscheint ein Ameisenkopf: das Menü von PlatformIO.

Compiler, Python, ESP-IDF und alle Bibliotheken holt sich PlatformIO selbst, Sie müssen nichts davon einzeln installieren.
Es muss Version 6.2.0 oder neuer sein (`pio --version` im Terminal aus Schritt 5).

<details>
<summary>Und die Erweiterung „pioarduino IDE“?</summary>

Sie ist eine Abspaltung von PlatformIO IDE und kommt von den Entwicklern der Plattform, die dieses Projekt verwendet. Sie
sollte ebenso gehen, probiert ist sie hier nicht. Installieren Sie nur eine der beiden, sie stören sich gegenseitig.

</details>

### 3. Quelltext holen und öffnen

1. In VS Code `Strg`+`Umschalt`+`P` drücken, **Git: Clone** wählen und die Adresse dieses Repositorys einfügen:
   `https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32.git`
2. Einen Ordner mit **kurzem Pfad ohne Leerzeichen und Umlaute** wählen, zum Beispiel `C:\Projekte`. Ordner, die OneDrive
   abgleicht, sind ungeeignet.
3. Die Frage, ob der Ordner geöffnet werden soll, bejahen und den Autoren vertrauen. Es muss der Ordner sein, in dem
   `platformio.ini` liegt.

Wer lieber tippt: `git clone` mit derselben Adresse, danach in VS Code **File → Open Folder**. Als Zip heruntergeladen geht es
auch, dann fehlt nur der Git-Commit in der Versionsanzeige.

Beim ersten Öffnen richtet PlatformIO das Projekt ein und lädt dafür mehrere GB. Lassen Sie es damit fertig werden; den
Fortschritt zeigt die unterste Leiste.

### 4. Das richtige Board wählen

Jedes Board hat seine eigene **Umgebung**, sie steht in der Tabelle unter [Boards](#boards). In der untersten Leiste von
VS Code steht zuerst **Default**, das ist das Waveshare 7C. Klicken Sie darauf und wählen Sie Ihre, zum Beispiel
`env:rgb800` für das Waveshare 5".

- Mit der Firmware für ein anderes Board bleibt der Bildschirm meist dunkel. Spielen Sie dann die richtige auf.
- Beim CrowPanel mit ESP32-P4 entscheidet der Aufdruck auf der Platine: `dsi1024p4_v1` für V1.1 bis V1.3, `dsi1024p4` für
  V2.0.

### 5. Bauen

In der untersten Leiste auf das **Häkchen** (Build) klicken. Oder tippen: Ameisenkopf → **Quick Access → Miscellaneous →
New Terminal**, und dort

```
pio run -e rgb800
```

Am Ende steht `SUCCESS`, und die Firmware liegt unter `.pio/build/rgb800/firmware.bin`.

| | Dauer auf einem schnellen PC (Ryzen 9 9950X) |
|---|---|
| erster Bau für ein Board mit ESP32-S3, übersetzt auch ganz ESP-IDF | 4 bis 10 Minuten |
| erster Bau für den ESP32-P4, mit fertigen ESP-IDF-Bibliotheken | rund 3 Minuten |
| nach einer kleinen Änderung | unter 1 Minute |

Dazu kommt beim allerersten Mal das Herunterladen. Auf einem älteren PC dauert der erste Bau deutlich länger. Nach
einem Wechsel der Umgebung wird ESP-IDF oft neu übersetzt; das ist normal.

### 6. Aufspielen

Weiter geht es mit der [ersten Installation](#erste-installation). Läuft das Wetterdisplay auf dem Board schon, brauchen Sie
kein Kabel mehr: siehe [Updates](#updates).

### Wenn etwas nicht klappt

| Meldung oder Verhalten | Ursache und Abhilfe |
|---|---|
| `not compatible with PlatformIO Core … depends on PlatformIO Core >=6.2.0` | PlatformIO ist zu alt: `pio upgrade` im Terminal von PlatformIO, dann VS Code neu starten |
| `pio` wird nicht gefunden | Das Terminal muss das von PlatformIO sein (Schritt 5). Ein zweites, selbst installiertes PlatformIO verträgt sich nicht mit dem der Erweiterung |
| Dateien fehlen, obwohl sie da sein müssten, oder Pfade sind zu lang | den Projektordner näher an die Wurzel legen, zum Beispiel `C:\Projekte` |
| Der erste Bau für den ESP32-P4 bricht in Git Bash ab | aus VS Code oder PowerShell starten |
| Ein Download bricht ab | noch einmal bauen, es geht weiter, wo es aufgehört hat |
| Beim Aufspielen wird kein Anschluss gefunden | anderes USB-Kabel probieren; bei den CrowPanels den [Treiber für den CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html) installieren; sonst die Taste BOOT gedrückt halten, während Sie das Kabel einstecken |
| Der Bildschirm bleibt nach dem Aufspielen dunkel | Umgebung und Board vergleichen; das Protokoll ansehen (Steckersymbol in der untersten Leiste, 115200 Baud) |

## Keys und Passwörter

Alles wird auf der Statusseite eingetragen, nichts ist fest einkompiliert. Ein Key wird vor dem Speichern
ausprobiert; klappt das nicht, zeigt die Seite die Begründung des Dienstes.

| Was | Wofür | Womit geprüft |
|---|---|---|
| OpenWeather-Key (One Call 3.0) | Wetter und Luftqualität; **nötig** | eine Abfrage für den Standort des Displays; neue Keys brauchen bis zu 2 Stunden |
| Google-Key | Standort und Ortsname | je eine Abfrage bei Geocoding und Geolocation |
| FlightAware-Key (AeroAPI) | Flugstrecken, die die freien Quellen nicht kennen | eine Flugabfrage, 0,005 US-Dollar |
| MQTT-Passwort | Home Assistant | eine Anmeldung am Broker |
| WLAN-Passwort | alles | Anmeldung im Netz beim nächsten Start; klappt sie nicht, bleibt das alte |
| Web-Passwort (Benutzer `admin`) | schützt jede Änderung auf der Statusseite | zweimal eingeben, 8–64 Zeichen |

Gespeichert werden sie verschlüsselt im NVS. Der Schlüssel dafür ist ein zufälliger HMAC-Schlüssel mit 256 Bit.
Er wird beim ersten Speichern nach einer Rückfrage **einmal und endgültig** in einen freien eFuse-Block des Chips
geschrieben und lässt sich nicht auslesen; ein Abzug des Flash ist ohne den Chip also wertlos. Nach einem
vollständigen Löschen des Flash müssen die Keys neu eingetragen werden, der eFuse-Block wird weiterverwendet.
Vom Web-Passwort wird nur ein Hash mit Schlüssel gespeichert. Ist es vergessen, hilft nur das Löschen des Flash
(`pio run -e <Umgebung> -t erase`), das auch alle Einstellungen entfernt.

Nicht abgedeckt sind andere Firmware auf demselben Chip und der Weg zum Display: Die Statusseite läuft über
einfaches HTTP, beim Eintragen geht ein Key also im Klartext durchs LAN. Änderungen, die eine fremde Webseite im
selben Browser versucht, werden abgewiesen.

## Updates

Auf der Statusseite im Bereich „Wartung“ eine Datei aus `.pio/build/<Umgebung>/` wählen und auf
„Firmware / Daten aufspielen“ klicken:

| Datei | Gebaut mit | |
|---|---|---|
| `firmware.bin` | `pio run -e <Umgebung>` | für genau ein Board; die eines anderen wird nur nach einer Rückfrage aufgespielt |
| `littlefs.bin` | `pio run -e <Umgebung> -t buildfs` | Bilder, Städte und die Gäste am Himmel, gleich für alle Boards |

- Sind beide neu, kommt die Firmware zuerst. Nötig sind beide, wenn vorher eine Version vor 3.10 lief.
- Beide gehen auch als Zip, einzeln oder zusammen in einem; dann hält die Seite die Reihenfolge selbst ein.
  Lassen Sie sie offen, bis sie sich nach etwa zwei Minuten neu lädt. Nennt die Seite eines Displays noch kein
  Zip, braucht es einmal eine entpackte `firmware.bin`.
- **Ein Zip für alle Boards:** Es darf die Firmware mehrerer Boards enthalten, jede in einem eigenen Ordner, dazu
  ein `littlefs.bin`. Die Seite nimmt die Firmware, die für ihr Display gemacht ist.
- Das andere Dateifeld, „Gäste laden“ im Bereich „Gäste am Himmel“, ist nur für Gäste. Ein Update wird dort
  abgelehnt, von einer älteren Firmware mit den Worten „Datei zu groß“.
- Einstellungen, Keys, der Klimaverlauf und Ihre eigenen Gäste bleiben erhalten. `uploadfs` über USB löscht den
  Klimaverlauf und diese Gäste.
- Aus einem Skript, nur entpackte Dateien: `curl -F firmware=@firmware.bin http://<Display>/update`; mit
  `?force=1` auch die Firmware eines anderen Boards oder eine, die keines nennt.

Die Version steht als `FW_VERSION` in `include/app.h`; dahinter folgt der Git-Commit des Baus, mit einem „+“, wenn
der Quelltext seitdem geändert war.

## Statusseite und Schnittstellen

<p align="center">
  <img src="docs/images/de/status.png" width="800" alt="Oberer Teil der Statusseite: eine Wetterwarnung und die Karten für Innen, Außen, Druck und Lüften und Regenradar">
</p>

| Pfad | |
|---|---|
| `/` | die Statusseite |
| `/api/status` | alle aktuellen Werte als JSON, mit Version und freiem Speicher |
| `/api/warnings` | die geltenden amtlichen Warnungen mit ihren Texten |
| `/api/history`, `/climate.dat` | der Klimaverlauf als JSON und die Rohdatei |
| `/api/settings`, `/api/mqtt`, `/api/wifi` | die Einstellungen; nie ein Passwort |
| `/api/secrets` | welche Keys gespeichert sind, nie die Keys selbst; die letzte Prüfung |
| `/api/radar.bmp?scale=n` | das gerade gezeigte Radarbild |
| `/api/screen.bmp` | was das Display zeigt; Ort, WLAN-Name und IP-Adresse können darauf stehen |
| `/mirror` | das Display im Browser zum Ansehen und Bedienen, sobald es eingeschaltet ist ([siehe unten](#das-display-in-home-assistant)) |
| `/api/log?tail=n` | das Protokoll seit dem letzten Start: 768 kB auf dem 7C und dem ESP32-P4, 512 kB auf dem ILI9488, sonst 64 kB |
| `/api/guests` | die Gäste am Himmel und warum jeder gerade kommt oder nicht; einen laden ([docs/GUEST_FILES.md](docs/GUEST_FILES.md)) |
| `/metrics` | Messwerte für Prometheus |
| `/update` | Firmware oder Dateisystem hochladen (POST) |

Lesen geht ohne Passwort, auch wenn eines gesetzt ist. MQTT (ohne TLS, mit Benutzer und Passwort) wird im Bereich
„Home Assistant (MQTT)“ eingerichtet; danach erscheint das Display dort von selbst, mit allen Werten und mit
Bedienelementen für Seite, Beleuchtung und Neustart.

### Das Display in Home Assistant

Das Display kann sein Bild im Browser zeigen und dort bedient werden: Tippen und Wischen wirken wie auf dem Glas.
Eingeschaltet wird das auf der Statusseite im Bereich „Home Assistant (MQTT)“ mit dem Feld „Display im Browser“; MQTT
braucht es dafür nicht. Für ein Dashboard fügen Sie eine Karte „Webseite“ (`iframe`) hinzu, in einer Ansicht mit dem Layout
„Panel (einzelne Karte)“, wenn sie das ganze Fenster füllen soll:

```yaml
type: iframe
url: http://wetterdisplay-800.local/mirror
aspect_ratio: "800:480"
```

Den Namen Ihres Displays zeigt die Statusseite, das Seitenverhältnis ist die Auflösung des Panels. Übertragen wird nur,
was sich auf dem Glas geändert hat; Uhr, Regen und Gäste bewegen sich deshalb gut. Bei der Radaranimation und der
Flugzeugseite ändert sich fast alles, dort kommt weniger als ein Bild pro Sekunde.

**Ein fertiges Dashboard** liegt in [home-assistant/dashboard.yaml](home-assistant/dashboard.yaml): das Display im Vollbild und eine Ansicht mit den Werten,
die es über MQTT meldet, samt Bedienung. Für ein Display, das auf Englisch eingestellt ist, nehmen Sie
[dashboard.en.yaml](home-assistant/dashboard.en.yaml), denn die Entitäten heißen dann anders.

1. Legen Sie in Home Assistant unter **Einstellungen → Dashboards** ein neues, leeres Dashboard an und öffnen Sie es.
2. Wählen Sie **Dashboard bearbeiten** und im Menü mit den drei Punkten den **Raw-Konfigurationseditor**.
3. Ersetzen Sie den Inhalt durch den der Datei. Bei einem anderen Display als dem Waveshare 5" oder 7" passen Sie vorher die Namen
   an; welche das sind, steht am Anfang der Datei.
4. Speichern Sie und löschen Sie die Bild-Ansichten, die nicht zu Ihrem Display passen.

- **Wer was darf:** Ohne Web-Passwort kann jeder in Ihrem Netz zusehen und bedienen. Mit Web-Passwort geht das Zusehen
  weiterhin ohne, das Bedienen nur damit. Der Browser fragt dann danach; innerhalb eines Dashboards tut er das
  möglicherweise nicht.
- **https:** Ein per https geöffnetes Dashboard kann das Display nicht zeigen, denn es spricht nur http. Browser
  verbieten diese Mischung.
- **Nachtmodus:** Das Bild gibt es auch, während das Panel dunkel ist, und beim Bedienen im Browser bleibt es dunkel.
- Ausprobiert auf dem Waveshare 5" und dem CrowPanel Advanced 7" mit ESP32-P4.

<p align="center">
  <img src="docs/images/de/info.png" width="620" alt="Systeminfo: links Firmware, Netz, Speicher und Chip, rechts die Zeit der letzten Aktualisierung jeder Quelle, darunter ein QR-Code"><br>
  <em>Die Systeminfo auf dem Display</em>
</p>

## Datenquellen

| Daten | Quelle | Abruf |
|---|---|---|
| Wetter, Stundenvorhersage, Wetterwarnungen | [OpenWeather](https://openweathermap.org) One Call 3.0 | alle 10 min |
| Luftqualität | OpenWeather Air Pollution | alle 30 min |
| Regenradar, Karte, Pollen | [Deutscher Wetterdienst](https://www.dwd.de) | Radar alle 5 min, Pollen alle 3 h, Karte einmal je Ort und Maßstab |
| Wasserstand | [BSH](https://wasserstand.bsh.de), CC BY 4.0 | alle 15 min |
| amtliche Warnungen | [warnung.bund.de](https://warnung.bund.de) (BBK); Kreise: BKG, dl-de/by-2-0 | alle 3 min |
| Kp-Index | NOAA Space Weather Prediction Center | alle 15 min |
| Satellitenbahnen | [CelesTrak](https://celestrak.org) | einmal am Tag |
| Flugzeuge | [adsb.fi](https://adsb.fi), private, nicht kommerzielle Nutzung | alle 10 s, solange die Seite offen ist |
| Fluggesellschaft, Strecke | [adsbdb.com](https://www.adsbdb.com), [hexdb.io](https://hexdb.io), mit Key FlightAware AeroAPI | beim Tipp auf ein Flugzeug |
| Städte der Flughäfen | [OurAirports](https://ourairports.com), gemeinfrei | im Dateisystem |

adsb.fi bekommt den Standort des Displays auf 0,1° gerundet, das BKG auf 0,01°.

**Lizenz von FlightAware:** Der Tarif „Personal“ (Juli 2026) erlaubt die Daten neben Echtzeit-Flugdaten eines anderen
Anbieters nur mit schriftlicher Erlaubnis von FlightAware. Die Positionen hier kommen von adsb.fi, fragen Sie also
bei FlightAware nach, bevor Sie einen Key speichern (Bedienungsanleitung, Kapitel 2.7). Die Statusseite begrenzt die Abfragen pro
Tag (voreingestellt 30, das bleibt innerhalb der freien 5 US-Dollar im Monat).

## PSRAM mit 80 oder 120 MHz

Der PSRAM ist der große Arbeitsspeicher neben dem ESP32-S3. Darin liegt das Bild, und weil ein RGB-Panel selbst keinen
Bildspeicher hat, muss der Chip es ihm 30- bis 40-mal in der Sekunde von dort nachliefern. Auch das Programm läuft aus dem
PSRAM, ebenso das Zeichnen und die Radarbilder. Alle teilen sich denselben Speicher, und ein höherer Takt schafft mehr Luft.

### Was es bringt

Gemessen am Waveshare 7C:

| | 80 MHz | 120 MHz |
|---|---|---|
| Spitzenwert, gerechnet | 160 MB/s | 240 MB/s |
| ein ganzes Bild in den Bildspeicher kopieren | 31 bis 41 ms | 26 ms, jedes Mal |
| ein Radarbild auspacken | 66 bis 67 ms | 50 bis 52 ms |

Das Wischen läuft dadurch gleichmäßiger. WLAN und Abrufe werden nicht schneller. Beim CrowPanel mit
ESP32-S3 ist der hohe Takt mehr als ein Gewinn: Sein Panel braucht ständig 32,6 MB/s, und dass 80 MHz dafür reichen, ist
nicht gezeigt.

### Was dagegen spricht

Espressif nennt 120 MHz für den PSRAM experimentell. Der Chip misst beim Start einmal ein, zu welchem Zeitpunkt er lesen
muss. Ändert sich seine Temperatur danach um mehr als etwa 20 °C, kann das nicht mehr passen; dann drohen Bildfehler und
Abstürze. Außerdem muss der Flash mit auf 120 MHz, weil beide am selben Takt hängen, und das kann nicht jeder Flash-Baustein.

| Board | 120 MHz | Umgebung | Rückfall mit 80 MHz |
|---|---|---|---|
| Waveshare 7C | ja, voreingestellt; kein Fehler zwischen 20 und 51 °C | `rgb800c` | `rgb800c_80` |
| CrowPanel Advance 7" mit ESP32-S3 | ja, voreingestellt; kein Fehler zwischen 32 und 43 °C | `rgb800e_120M` | `rgb800e` |
| Waveshare 5" und 5B, Eigenbau mit ILI9488 (Modul N16R8) | nein, das 5" startet damit nicht | – | `rgb800`, `rgb1024`, `ili9488` |
| CrowPanel Advanced 7" und 9" mit ESP32-P4 | betrifft sie nicht, ihr PSRAM läuft mit 200 MHz | `dsi1024p4_v1`, `dsi1024p4` | – |

### So testen Sie Ihr Board

1. **Aufspielen:** die Umgebung mit 120 MHz bauen und über USB aufspielen. Machen Sie das nur, wenn Sie an die Taste BOOT und
   an das USB-Kabel herankommen.
2. **Start prüfen:** Im Protokoll (auf der Statusseite oder über USB mit 115200 Baud) müssen diese Zeilen stehen, und
   `SPI SRAM memory test fail` darf über USB nicht erscheinen (das CrowPanel prüft 128 kB statt 256):

   ```
   Framework  : PSRAM 120 MHz, code and constants run from PSRAM ...
   Flash      : 120 MHz, ...
   psram120: running check every 30 s on 256 kB, chip 31.0 degC at boot; ...
   ```

3. **Die eingebaute Prüfung laufen lassen:** Mit 120 MHz beschreibt die Firmware alle 30 Sekunden einen Block des PSRAM mit
   einem Zufallsmuster und liest ihn zurück. In der Systeminfo auf dem Display zeigt die Zeile **PSRAM-Test**, wie oft das
   geschah und mit wie vielen Fehlern. Im Protokoll steht alle 10 Minuten eine Zusammenfassung mit der Chiptemperatur:

   ```
   psram120: 20 checks, 0 errors, chip 44.1 degC (boot 31.0, seen 30.6..44.9)
   ```

4. **Die Temperatur ändern:** Darauf kommt es an. Schalten Sie das Display kalt ein, nachdem es einige Stunden aus war, und
   lassen Sie es warm werden. Danach im warmen Zustand auf der Statusseite neu starten und abkühlen lassen, zum Beispiel
   nachts. Hinter `seen` sollten Werte stehen, die mindestens 20 °C von `boot` entfernt sind, sonst sagt der Test wenig aus.
5. **Urteilen:** Ein Tag ohne Fehler, ohne Bildstörung und ohne ungewollten Neustart spricht dafür, dass Ihr Board den Takt
   verträgt. Ein Beweis ist es nicht, denn geprüft wird nur ein kleiner Teil des Speichers. Steht auch nur einmal
   `psram120: ERROR` im Protokoll, nehmen Sie die Umgebung mit 80 MHz.

**Startet das Board nicht** oder startet es immer wieder neu: Kabel abziehen, BOOT gedrückt halten, Kabel einstecken, BOOT
loslassen und die Umgebung mit 80 MHz aufspielen. Dauerhaft geändert wird am Board nichts.

<details>
<summary>Ein Board ausprobieren, für das es keine Umgebung mit 120 MHz gibt</summary>

Das ist ein Versuch, der auch damit enden kann, dass das Board erst nach dem Handgriff mit der Taste BOOT wieder startet.

1. Den Flash-Baustein bestimmen: `pio pkg exec -p tool-esptoolpy -- esptool flash-id`. Meldet er **Manufacturer 46, Device
   4018** (XMC), können Sie sich den Versuch sparen: Damit blieb das Waveshare 5" beim Einmessen des PSRAM hängen.
2. Bei einem anderen Baustein diese Zeilen ans Ende von `platformio.ini` setzen, hier für das Waveshare 5". Sie sind
   übersetzt, aber noch auf keinem Board mit einem anderen Flash gelaufen. Die Einrückung gehört dazu:

   ```ini
   [env:rgb800_120M]
   extends = env:rgb800
   custom_sdkconfig =
       ${env:rgb800.custom_sdkconfig}
       CONFIG_SPIRAM_BOOT_HW_INIT=y
       CONFIG_SPIRAM_BOOT_INIT=y
       CONFIG_SPIRAM_IGNORE_NOTFOUND=y
       CONFIG_SPIRAM_PRE_CONFIGURE_MEMORY_PROTECTION=y
       CONFIG_IDF_EXPERIMENTAL_FEATURES=y
       CONFIG_SPIRAM_SPEED_120M=y
       '# CONFIG_SPIRAM_SPEED_80M is not set'
       CONFIG_ESPTOOLPY_FLASHFREQ_120M=y
       '# CONFIG_ESPTOOLPY_FLASHFREQ_80M is not set'
       CONFIG_SPI_FLASH_HPM_DC_DISABLE=y
       '# CONFIG_SPI_FLASH_HPM_DC_AUTO is not set'
       CONFIG_SPIRAM_MEMTEST=y
   ```

3. `rgb800_120M` bauen, aufspielen und testen wie oben. Läuft es, freut sich das Projekt über eine Nachricht mit der
   Kennung des Bausteins.

</details>

## Entwicklung

- **Plattform:** Die Hauptumgebungen für den ESP32-S3 verwenden pioarduino 61.04.00 (Arduino-Core 4.0.0 auf
  ESP-IDF 6.1.1), das die ESP-IDF-Bibliotheken mit den Optionen dieses Projekts neu baut, und führen den Code aus dem
  PSRAM aus. `platformio.ini` begründet jede Option. Zum Takt des PSRAM siehe
  [PSRAM mit 80 oder 120 MHz](#psram-mit-80-oder-120-mhz).
- **Display:** LVGL 9.6.1 über `esp_lcd` aus ESP-IDF.
- **Bilder:** Die BMPs in `assets/` sind die Quellen; nach einer Änderung wandelt sie
  `python tools/bmp_to_lvgl.py assets data` um.
- **Statusseite:** `web/index.html`; `tools/gzip_webui.py` packt sie vor jedem Bau. Ihre Liste der Zeitzonen schreibt
  `tools/make_time_zones.py` aus der Datenbank der IANA (`pip install tzdata`).
- **Installationsseite:** `python tools/web_install/build.py <Zip des Releases>` stellt sie aus dem Zip und den Bauten in
  `.pio/build` zusammen und vergleicht beide. Das Aufspielen übernimmt [ESP Web Tools](https://github.com/esphome/esp-web-tools).
- **Gäste am Himmel:** Die Dateien liegen in `data/guests/`. `python tools/guest_sim/build.py` erzeugt eine Seite, auf der
  man sie im Browser schreibt und ausprobiert; `tools/guest_sim/check.py` prüft sie sowie Leser und Abspieler des Displays.
  Anhang A der Bedienungsanleitungen erklärt sechs Beispiele; zwei davon werden mitgeliefert,
  vier liegen in [guests/](guests/README.md), der Sammlung zum Aussuchen. `python tools/guest_sim/gallery.py` prüft diesen
  Ordner und erzeugt seine Bilder und Listen.
- **Diese Seite:** `README.en.md` sagt dasselbe auf Englisch, Änderungen gehören also in beide. Die Bilder für beide macht
  `docs/manual_tools/readme_pics.py`.
- **HTTPS:** Jede Verbindung prüft das Zertifikat des Servers (`TLS_VERIFY=1`, `include/tls.h`).

Quelltext, Kommentare und die Entwicklerdokumente sind englisch.

```
platformio.ini         Build-Umgebungen, mit der Begründung jeder Option
partitions_custom.csv  16 MB: 2 x 3 MB für Firmware (OTA), ~9,9 MB LittleFS, Core-Dump
src/                   main.cpp (Start), ui.cpp + page_*.cpp (Seiten), weather_*.cpp (Wetterseite),
                       net_task.cpp + eine Datei je Quelle (Daten), webserver.cpp (Statusseite),
                       panel.cpp + lv_*.cpp (Panel, LVGL), secret_store.cpp (Keys)
include/               Header; panel_geom.h enthält, was sich zwischen den Boards unterscheidet
web/index.html         die Statusseite
data/                  das Dateisystem: Bilder je Auflösung, Städte der Flughäfen, Gäste am Himmel
assets/                die Quellen der Bilder
home-assistant/        Vorlage für ein Dashboard in Home Assistant
3D/                    Gehäuse für den 3D-Drucker (3MF)
lib/Sgp4/              Satellitenbahnen
tools/                 Generatoren für Bilder, Schriften und Daten; Helfer für den Bau
docs/                  Bedienungsanleitungen, Notizen, Beispielgäste, Bilder der beiden README-Dateien
```

## Dokumentation

| Datei | |
|---|---|
| [README.en.md](README.en.md) | diese Seite auf Englisch |
| [CONTRIBUTING.md](CONTRIBUTING.md) | mitmachen: Fehler melden, Ideen, Gäste und Code beisteuern |
| [Wetterdisplay_Bedienungsanleitung.pdf](docs/Wetterdisplay_Bedienungsanleitung.pdf) | Bedienungsanleitung, deutsch |
| [WeatherDisplay_UserManual.pdf](docs/WeatherDisplay_UserManual.pdf) | Bedienungsanleitung, englisch |
| [home-assistant/dashboard.yaml](home-assistant/dashboard.yaml) | Vorlage für ein Dashboard in Home Assistant, auch [auf Englisch](home-assistant/dashboard.en.yaml) |
| [GUEST_FILES.md](docs/GUEST_FILES.md) | wie man einen Gast für den Himmel der Wetterseite schreibt (englisch) |
| [guests/README.md](guests/README.md) | weitere Gäste zum Herunterladen, und wie man einen eigenen beisteuert |
| [LCD-7C_bring-up.md](docs/LCD-7C_bring-up.md) | was das 7C braucht und warum (englisch) |
| [P4_PORT_PLAN.md](docs/P4_PORT_PLAN.md) | die Portierung auf den ESP32-P4, Plan und Ergebnisse (englisch) |
| [LVGL_PORT_PLAN.md](docs/LVGL_PORT_PLAN.md) | die Portierung von LovyanGFX auf LVGL (englisch) |
| [manual_tools/README.md](docs/manual_tools/README.md) | wie die Bedienungsanleitungen und die Bilder entstehen (englisch) |

## Lizenz und Entstehung

Das grundlegende Programm hat der Autor dieses Projekts geschrieben. Größere Teile hat
[Claude](https://claude.com/claude-code) ergänzt, das KI-Modell von Anthropic.

Für alles, was nicht kommerziell ist, dürfen Sie das Projekt nutzen, ändern und weitergeben. Eine kommerzielle Nutzung braucht
die Erlaubnis des Autors. Die Bedingungen stehen in [LICENSE.md](LICENSE.md) (englisch; PolyForm Noncommercial 1.0.0, für
Anleitungen, Bilder und Gehäuse CC BY-NC-SA 4.0), die Bibliotheken, die Schrift und die Bilder anderer in
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

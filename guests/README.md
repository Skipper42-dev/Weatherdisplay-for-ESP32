# Gäste für den Himmel

[English](README.en.md)

Kleine Animationen, die ab und zu am Himmel hinter der Uhr vorbeikommen. Dieser Ordner sammelt die Gäste, die das Display **nicht**
mitbringt: Suchen Sie sich aus, was Ihnen gefällt, und steuern Sie gern eigene bei. Die
[44 mitgelieferten Gäste](../README.md#gäste-am-himmel) liegen nicht hier.

Ein Gast ist eine einzelne JSON-Datei ohne Programmcode. Sie sagt, wann er kommt, wie er sich bewegt und wie er aussieht. Auf
dem Display erreicht sie nichts außer dem Bild des Himmels.

- [Einen Gast laden](#einen-gast-laden) · [Am PC ansehen](#am-pc-ansehen) · [Die Sammlung](#die-sammlung) ·
  [Einen eigenen schreiben](#einen-eigenen-schreiben) · [Den eigenen hier aufnehmen lassen](#den-eigenen-hier-aufnehmen-lassen)

## Einen Gast laden

1. Laden Sie die `.json`-Datei herunter: hier öffnen und den Download der Rohdatei wählen.
2. Wählen Sie die Datei auf der Statusseite Ihres Displays aus, im Bereich „Gäste am Himmel“ unter „Gäste laden“. Mehrere auf
   einmal oder ein `.zip` mit mehreren gehen auch.
3. Mit „Zeigen“ kommt er sofort. Sonst kommt er, sobald das Wetter zu ihm passt.

Dafür braucht es ein Display mit bewegtem Himmel: Waveshare 5", 7" oder 7C mit 800×480 oder ein CrowPanel (das mit
ESP32-S3 ab Version 3.12). Platz ist für 32 eigene Gäste mit zusammen 160 kB. Bei einem Update des Displays bleiben sie erhalten.

Lehnt das Display eine Datei ab, weil es einen Eintrag darin nicht kennt, ist seine Firmware älter als der Gast: Dann zuerst das
Display aktualisieren.

## Am PC ansehen

Wie ein Gast aussieht und sich bewegt, zeigt auch der PC, ganz ohne Display:

1. Laden Sie den Editor herunter: [Himmel_Gaeste_Editor.html](https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/latest/download/Himmel_Gaeste_Editor.html) (7 MB). Das ist eine einzelne Seite, die
   ohne Installation und ohne Internet läuft. Oben wählen Sie Deutsch oder Englisch.
2. Öffnen Sie die Datei im Browser und ziehen Sie eine oder mehrere `.json`-Dateien auf die Seite. Der Gast kommt sofort,
   mit „Zeigen“ in der Liste noch einmal.
3. Über dem Bild wählen Sie den Himmel, weiter unten Temperatur, Wind, Uhrzeit und Datum. In der Liste steht, ob der Gast bei
   diesem Wetter käme oder was ihn daran hindert.

Die mitgelieferten Gäste aus Dateien sind schon darin. Wie flüssig ein Gast läuft, zeigt erst das Display.

## Die Sammlung

<!-- gallery: made by tools/guest_sim/gallery.py -->

| | |
|---|---|
| <img src="pictures/ark.webp" width="332" alt="Arche Noah"> | **Arche Noah**<br>Regen · Wind bis 8 Bft · Regen ab 8 mm/h<br>*Nur bei richtigem Starkregen. Der Elefant pumpt das Wasser hinaus, zwei Giraffen schauen aus dem Dach, und zwei Pinguine, die zu spät kamen, paddeln im Zuber hinterher.*<br>[ark.json](ark.json), 11,3 kB |
| <img src="pictures/dolphin.webp" width="332" alt="Delfin mit Nachwuchs"> | **Delfin mit Nachwuchs**<br>Regen · Wind bis 7 Bft · Regen ab 2 mm/h<br>*Eine Flosse umkreist die Quietscheente, aber es ist gar kein Hai. Der Delfin springt über die Uhr. Sein Junges will das auch, und die Ente fliegt trotzdem.*<br>[dolphin.json](dolphin.json), 11,9 kB |
| <img src="pictures/ice-fishing.webp" width="332" alt="Eisbär beim Eisangeln"> | **Eisbär beim Eisangeln**<br>klar oder wolkig oder bedeckt · in der Nacht · bis -5 °C · Wind bis 6 Bft<br>*Er nickt über der Angel ein, etwas beißt an, und es ist ein Stiefel. Er passt. Das sieht sich auch der Fisch an.*<br>[ice-fishing.json](ice-fishing.json), 10,6 kB |
| <img src="pictures/geschenk.webp" width="332" alt="Geschenk am Fallschirm"> | **Geschenk am Fallschirm**<br>trocken · Wind bis 5 Bft · 1. Dezember bis 26. Dezember<br>[geschenk.json](geschenk.json), 1,6 kB |
| <img src="pictures/himmelslaternen.webp" width="332" alt="Himmelslaternen"> | **Himmelslaternen**<br>klar oder wolkig · in der Nacht · Wind bis 3 Bft<br>[himmelslaternen.json](himmelslaternen.json), 0,9 kB |
| <img src="pictures/cow.webp" width="332" alt="Kuh im Sturm"> | **Kuh im Sturm**<br>klar oder wolkig oder bedeckt oder Regen · Wind ab 9 Bft<br>*Der Sturm trägt sie hinter ihrem Eimer her. Sie schaut zurück, kaut und nimmt es gelassen. Das Huhn hinter ihr nicht.*<br>[cow.json](cow.json), 8,9 kB |
| <img src="pictures/luftballon.webp" width="332" alt="Luftballon"> | **Luftballon**<br>trocken · am Tag · ab 5 °C · Wind bis 4 Bft<br>[luftballon.json](luftballon.json), 0,6 kB |
| <img src="pictures/fish-roll.webp" width="332" alt="Möwe und Fischbrötchen"> | **Möwe und Fischbrötchen**<br>klar oder wolkig oder bedeckt · am Tag · ab 5 °C · Wind bis 7 Bft<br>*Jemand sitzt mit einem Fischbrötchen am Hafen, und eine Möwe ist schneller. In der Tüte ist noch ein zweites, und es gibt auch eine zweite Möwe.*<br>[fish-roll.json](fish-roll.json), 10,1 kB |
| <img src="pictures/papierflieger.webp" width="332" alt="Papierflieger"> | **Papierflieger**<br>trocken · am Tag · Wind bis 4 Bft<br>[papierflieger.json](papierflieger.json), 0,9 kB |
| <img src="pictures/woolly-jumpers.webp" width="332" alt="Schafe im Strickpulli"> | **Schafe im Strickpulli**<br>klar oder wolkig oder bedeckt oder Regen · am Tag · bis 12 °C · 4. Juni bis 20. Juni<br>*Schafskälte&#58; Im Juni sind die Schafe frisch geschoren, und dann wird es noch einmal kalt. Zwei haben vorgesorgt, das dritte bibbert, bis ihm eine Mütze zufliegt.*<br>[woolly-jumpers.json](woolly-jumpers.json), 9,4 kB |
| <img src="pictures/counting-sheep.webp" width="332" alt="Schäfchen zählen"> | **Schäfchen zählen**<br>klar oder wolkig oder bedeckt · in der Nacht · 23 bis 4 Uhr<br>*Für alle, die noch wach sind&#58; Drei Schafe springen auf einer Wolke über den Zaun. Das vierte sieht ihn sich an, geht außen herum, legt sich hin und schläft als Erstes ein.*<br>[counting-sheep.json](counting-sheep.json), 7,2 kB |

<!-- end of the gallery -->

Luftballon, Papierflieger, Himmelslaternen und Geschenk erklärt Anhang A der
[Bedienungsanleitung](../docs/Wetterdisplay_Bedienungsanleitung.pdf) Zeile für Zeile.

## Einen eigenen schreiben

Nehmen Sie eine Datei von hier, ändern Sie sie, laden Sie sie und sehen Sie sich das Ergebnis an. Das Display prüft jede Datei,
bevor es sie annimmt, und nennt die Stelle eines Fehlers. Was in einer Datei stehen kann, steht vollständig in
[docs/GUEST_FILES.md](../docs/GUEST_FILES.md) (englisch) und mit Bildern in Anhang A der Bedienungsanleitung.

Am bequemsten geht das im Editor [am PC](#am-pc-ansehen): Er zeigt jede Änderung sofort und nennt Fehler mit ihrer Stelle, „Neuer
Gast aus Vorlage“ gibt einen Anfang vor, und „Als Datei speichern“ legt das Ergebnis ab. Aus dem Quelltext baut ihn
`python tools/guest_sim/build.py`; dafür braucht es Python mit Pillow, g++ und eine einmal übersetzte Firmware.

## Den eigenen hier aufnehmen lassen

Schicken Sie einen Pull Request mit Ihrer `.json`-Datei in `guests/`, oder öffnen Sie ein Issue und hängen Sie die Datei an. Bild und
Liste oben entstehen beim Aufnehmen, darum müssen Sie sich nicht kümmern.

**Was er sein muss**

- **Ihr eigenes Werk.** Zeichnen Sie ihn selbst. Keine Figuren aus Filmen, Büchern oder Spielen, keine Logos oder Marken, nichts
  von fremden Bildern abgezeichnet.
- **Freundlich.** Das Display hängt in Wohnungen, in denen auch Kinder zusehen: nichts Verletzendes, Erschreckendes oder
  Politisches, keine Werbung, keine Texte.
- **Ruhig.** Kein Blitzen und kein schneller Wechsel zwischen Hell und Dunkel. Er sollte von außerhalb des Himmels kommen oder sanft
  erscheinen und ebenso wieder gehen.
- **Zur passenden Zeit da.** Geben Sie in `when` an, welches Wetter, welche Jahres- oder Tageszeit zu ihm passt. Was nur an
  wenigen Tagen kommt, darf dann öfter kommen (`weight`).

**Was die Datei braucht**

- Ihr Name ist die `id`: `spielzeugboot.json` für `"id": "spielzeugboot"`, nur a–z, 0–9 und -, und nicht die `id` eines anderen Gastes.
- Einen Namen auf Deutsch und auf Englisch. Sind Sie bei einem unsicher, schreiben Sie es im Pull Request dazu.
- Höchstens 16 kB, und auch die übrigen [Grenzen](../docs/GUEST_FILES.md#limits) sind eingehalten.
- Wenn Sie mögen, eine `note`, zum Beispiel mit Ihrem Namen. Sie erscheint oben in der Liste, auf Wunsch zweisprachig wie der Name: `"note": { "de": "…", "en": "…" }`.

`python tools/guest_sim/gallery.py --check` prüft das meiste davon; nötig sind Python mit Pillow und Edge oder Chrome.

**Lizenz.** Gäste erscheinen unter der [Lizenz des Projekts](../LICENSE.md) und sind frei für alles, was nicht kommerziell ist. Lesen
Sie dort bitte den Absatz „Contributions“, bevor Sie einen schicken.

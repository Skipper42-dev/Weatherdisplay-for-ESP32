# Gäste für den Himmel

[English](README.md)

Kleine Animationen, die ab und zu am Himmel hinter der Uhr vorbeikommen. Dieser Ordner sammelt die Gäste, die das Display **nicht**
mitbringt: Suchen Sie sich aus, was Ihnen gefällt, und steuern Sie gern eigene bei. Die
[44 mitgelieferten Gäste](../README.de.md#gäste-am-himmel) liegen nicht hier.

Ein Gast ist eine einzelne JSON-Datei ohne Programmcode. Sie sagt, wann er kommt, wie er sich bewegt und wie er aussieht. Auf
dem Display erreicht sie nichts außer dem Bild des Himmels.

- [Einen Gast laden](#einen-gast-laden) · [Die Sammlung](#die-sammlung) · [Einen eigenen schreiben](#einen-eigenen-schreiben) ·
  [Den eigenen hier aufnehmen lassen](#den-eigenen-hier-aufnehmen-lassen)

## Einen Gast laden

1. Laden Sie die `.json`-Datei herunter: hier öffnen und den Download der Rohdatei wählen.
2. Wählen Sie die Datei auf der Statusseite Ihres Displays aus, im Bereich „Gäste am Himmel“ unter „Gäste laden“. Mehrere auf
   einmal oder ein `.zip` mit mehreren gehen auch.
3. Mit „Zeigen“ kommt er sofort. Sonst kommt er, sobald das Wetter zu ihm passt.

Dafür braucht es ein Display mit bewegtem Himmel: Waveshare 5", 7" oder 7C mit 800×480 oder das CrowPanel mit ESP32-P4. Platz ist
für 32 eigene Gäste mit zusammen 160 kB. Bei einem Update des Displays bleiben sie erhalten.

Lehnt das Display eine Datei ab, weil es einen Eintrag darin nicht kennt, ist seine Firmware älter als der Gast: Dann zuerst das
Display aktualisieren.

## Die Sammlung

<!-- gallery: made by tools/guest_sim/gallery.py -->

| | |
|---|---|
| <img src="pictures/geschenk.webp" width="332" alt="Geschenk am Fallschirm"> | **Geschenk am Fallschirm**<br>trocken · Wind bis 5 Bft · 1. Dezember bis 26. Dezember<br>[geschenk.json](geschenk.json), 1,6 kB |
| <img src="pictures/himmelslaternen.webp" width="332" alt="Himmelslaternen"> | **Himmelslaternen**<br>klar oder wolkig · in der Nacht · Wind bis 3 Bft<br>[himmelslaternen.json](himmelslaternen.json), 0,9 kB |
| <img src="pictures/luftballon.webp" width="332" alt="Luftballon"> | **Luftballon**<br>trocken · am Tag · ab 5 °C · Wind bis 4 Bft<br>[luftballon.json](luftballon.json), 0,6 kB |
| <img src="pictures/papierflieger.webp" width="332" alt="Papierflieger"> | **Papierflieger**<br>trocken · am Tag · Wind bis 4 Bft<br>[papierflieger.json](papierflieger.json), 0,9 kB |

<!-- end of the gallery -->

Luftballon, Papierflieger, Himmelslaternen und Geschenk erklärt Anhang A der
[Bedienungsanleitung](../docs/Wetterdisplay_Bedienungsanleitung.pdf) Zeile für Zeile.

## Einen eigenen schreiben

Nehmen Sie eine Datei von hier, ändern Sie sie, laden Sie sie und sehen Sie sich das Ergebnis an. Das Display prüft jede Datei,
bevor es sie annimmt, und nennt die Stelle eines Fehlers. Was in einer Datei stehen kann, steht vollständig in
[docs/GUEST_FILES.md](../docs/GUEST_FILES.md) (englisch) und mit Bildern in Anhang A der Bedienungsanleitung.

`python tools/guest_sim/build.py` erzeugt einen Editor für den Browser, der jede Änderung sofort zeigt.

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
- Wenn Sie mögen, eine `note`, zum Beispiel mit Ihrem Namen. Sie erscheint oben in der Liste.

`python tools/guest_sim/gallery.py --check` prüft das meiste davon; nötig sind Python mit Pillow und Edge oder Chrome.

**Lizenz.** Gäste erscheinen unter der [Lizenz des Projekts](../LICENSE.md) und sind frei für alles, was nicht kommerziell ist. Lesen
Sie dort bitte den Absatz „Contributions“, bevor Sie einen schicken.

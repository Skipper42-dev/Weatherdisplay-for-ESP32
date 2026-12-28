# Mitmachen

**Deutsch** · [English](CONTRIBUTING.en.md)

Schön, dass Sie etwas beitragen möchten! Das hier ist ein Hobbyprojekt: Eine Antwort kann ein paar Tage dauern, und nicht
jeder Wunsch passt hinein. Deutsch oder Englisch, beides ist recht.

## Einen Fehler melden

Öffnen Sie ein [Issue](https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/issues/new/choose) mit der Vorlage
„Fehler melden“. Am meisten helfen das Board, die Version (Statusseite, Bereich „System“, Zeile „Firmware“) und ein Foto.

**Achten Sie auf Ihre Daten, Issues sind öffentlich.** In Version 3.10 enthält das Protokoll des Displays nach jedem Start Ihren
WLAN-Namen, IP-Adressen und die Koordinaten Ihrer Wohnung. Schicken Sie deshalb nur die Zeilen rund um den Fehler, nicht das
ganze Protokoll, und keine Fotos von Seiten mit Keys oder Adressen.

## Eine Idee oder Ihr Projekt vorstellen

Auch dafür ist ein Issue der richtige Ort, ohne Vorlage. Sie haben ein eigenes Gehäuse gebaut oder das Display auf ein anderes
Board gebracht? Zeigen Sie es gern.

## Einen Gast für den Himmel beisteuern

Das ist der einfachste Weg mitzumachen, ganz ohne Programmieren: Ein Gast ist eine kleine JSON-Datei. Wie man ihn schreibt und
was er erfüllen muss, steht in [guests/README.md](guests/README.md). Schicken Sie ihn mit der Issue-Vorlage „Neuer Gast für
den Himmel“ oder als Pull Request.

## Code ändern

1. **Vor größeren Änderungen bitte erst ein Issue**, damit Sie nicht umsonst arbeiten.
2. Kompilieren und aufspielen: [Schritt für Schritt in der README](README.md#selbst-kompilieren), der Aufbau des Projekts
   steht unter [Entwicklung](README.md#entwicklung).
3. Schicken Sie einen Pull Request, der eine Sache ändert, und schreiben Sie dazu, auf welchem Board Sie ihn ausprobiert haben.
   Es gibt sechs Boards; „nur übersetzt“ ist auch eine nützliche Angabe.

Dabei gilt:

- Quelltext, Kommentare und Commit-Texte sind englisch. Was auf dem Display oder der Statusseite steht, braucht Deutsch und
  Englisch.
- Was in `README.md` geändert wird, gehört auch in `README.en.md`.
- Nach einer Änderung an `web/index.html` packt `python tools/gzip_webui.py` die Seite neu.
- Keine Keys, Passwörter oder eigenen Adressen in Dateien. Ins Protokoll kommen auch keine WLAN-Namen, IP-Adressen und
  Koordinaten, siehe `include/logring.h`.

**Ihr Pull Request wird hier nicht mit „Merge“ übernommen.** Das Projekt entsteht in einem eigenen Repository, und dieses
bekommt daraus jede Version als einen Commit. Ihre Änderung wird dort eingebaut, geprüft und kommt mit dem nächsten Commit
hierher zurück. Der Pull Request wird dann mit einem Hinweis darauf geschlossen.

## Lizenz

Was Sie schicken, erscheint unter der [Lizenz des Projekts](LICENSE.md) und ist frei für alles, was nicht kommerziell ist. Der
Autor des Projekts darf auch eine kommerzielle Nutzung erlauben. Lesen Sie dort bitte den Absatz „Contributions“ und schicken
Sie nur, was von Ihnen selbst stammt oder dessen Lizenz dazu passt.

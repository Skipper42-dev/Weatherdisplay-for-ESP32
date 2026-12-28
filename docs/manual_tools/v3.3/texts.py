"""The texts of manual 3.3 that differ from 3.2, German and English. Used by build33.py.

Chapter 4.14: the rows, the limits of the colours and the reasons for a start are those of
src/info_ui.cpp, start_reason() in src/main.cpp and data_late_min[] in src/net_task.cpp."""

DE = dict(
    version_old="Version 3.2", version_new="Version 3.3  ·  Ausgabe vom 14. Dezember 2026",
    footer_new="Wetterdisplay · Bedienungsanleitung · Version 3.3",
    page="Seite %d",
    subject="Bedienungsanleitung Wetterdisplay, Version 3.3",

    # ---- 3.2, the row of the weather page
    tap_row=["Wetter",
             "Ein Tipp auf das Feld <b>IN</b>, solange dort das Fenster steht, zeigt die Einzelheiten zum Lüften (Kapitel 4.7). Ein "
             "Tipp auf das Feld <b>OUT</b> zeigt Regen und Frost der nächsten 24 Stunden (Kapitel 4.13). Ein Tipp auf das Feld "
             "<b>MOON</b> öffnet die Sternkarte (Kapitel 4.10); ist dort das Polarlicht-Symbol zu sehen, öffnet die rechte Hälfte "
             "des Felds stattdessen die Einzelheiten zum Polarlicht (Kapitel 4.9). Ein Tipp auf das Feld <b>TIME/SUN</b> zeigt "
             "Angaben zum Display selbst (Kapitel 4.14). Ein weiterer Tipp schließt die Fenster, die "
             "Sternkarte schließt das X oben rechts. Steht ganz oben ein rotes Band, öffnet ein Tipp darauf die amtliche Warnung; "
             "der nächste Tipp erledigt sie (Kapitel 4.12)."],

    # ---- 4.1: the last two items of the legend
    w_first="TIME/SUN",
    w_items=["<b>TIME/SUN</b> – Uhrzeit, darunter Sonnenaufgang (gelbe Sonne) und Sonnenuntergang (orange Sonne). Ein Tipp zeigt "
             "Angaben zum Display selbst (Kapitel 4.14).",
             "Links der Windrose: ob Sie einen <b>Schirm</b> brauchen und ab wann. Rechts davon erscheint bei Bedarf ein Symbol "
             "für <b>Frost</b> und <b>Glätte</b> (Kapitel 4.13)."],

    # ---- 4.14, a new page
    sys_h="4.14 Systeminfo",
    sys_p="Ein Tipp auf das Feld <b>TIME/SUN</b> der Wetterseite öffnet ein Fenster mit Angaben zum Display selbst: welche "
          "Firmware darauf läuft, unter welcher Adresse es zu erreichen ist und wie aktuell seine Daten sind. Die Werte laufen "
          "jede Sekunde mit. Ein weiterer Tipp schließt das Fenster; nach einer Minute oder beim Wechsel der Seite schließt es "
          "sich von selbst.",
    sys_cap="Das Fenster auf dem 7-Zoll-Display von Waveshare (erfundene Werte)",
    sys_items=[
        "Die <b>Firmware</b>: ihre Versionsnummer und in Klammern der genaue Stand des Programms; ein „+“ dahinter heißt, dass "
        "danach noch etwas geändert wurde. Darunter steht, wann sie gebaut wurde und für welche Ausführung des Displays.",
        "Das <b>Netzwerk</b>: Name und Empfangsstärke des WLANs. Je näher der Wert an null liegt, desto besser: Grün reicht bis "
        "−70 dBm, Orange bis −80 dBm, darunter ist er rot. IP-Adresse und mDNS-Name führen im Browser zur Statusseite "
        "(Kapitel 5.1). MQTT ist die Verbindung zu Home Assistant (Kapitel 5.3).",
        "Die <b>Laufzeit</b> seit dem letzten Start und dessen Grund: „Einschalten“, „Neustart gewollt“ – etwa von der Statusseite "
        "aus oder nach neuer Firmware – oder „über USB“. Rot steht für eine Störung (siehe unten).",
        "Der freie <b>Speicher</b>, beim RAM auch der niedrigste Stand seit dem Start, und die Temperatur des <b>Chips</b> jetzt "
        "und beim Start. Den PSRAM-Test gibt es nur auf dem 7-Zoll-Display von Waveshare: Es prüft laufend seinen Speicher, und "
        "die Zahl der Fehler sollte null sein.",
        "Der <b>Datenstand</b>: wann jede Quelle zuletzt Daten geliefert hat. Grün ist aktuell; orange heißt, dass mindestens zwei "
        "Abrufe hintereinander ausgefallen sind. „--:--“ bedeutet: noch nichts geladen, „aus“: abgeschaltet (Kapitel 5.6).",
        "Der <b>QR-Code</b> öffnet die Statusseite auf einem Smartphone, das im selben WLAN ist."],
    sys_warn=("Wenn bei „Letzter Start“ etwas in Rot steht",
              "„Spannungseinbruch“ deutet auf ein zu schwaches Netzteil oder USB-Kabel hin. „Absturz“ und „Watchdog“ heißen: Das "
              "Display hat sich nach einer Störung selbst neu gestartet. Einmal ist das kein Grund zur Sorge; kommt es öfter vor, "
              "steht Genaueres am Anfang des Protokolls auf der Statusseite (Kapitel 5.2)."),

    # ---- 5.1, 6.1, 8
    addr_first="Manche Geräte kennen solche",
    addr_old="Verwenden Sie dann die Zahlenadresse, die das Display beim Start hinter „Start webserver...“ anzeigt, zum Beispiel "
             "http://192.168.178.57/.",
    addr_new="Dann hilft die Zahlenadresse, etwa http://192.168.178.57/. Das Display zeigt sie beim Start und im Fenster "
             "„Systeminfo“, dort auch als QR-Code (Kapitel 4.14).",
    step_first="Warten Sie, bis das Display von selbst",
    step="Warten Sie ein bis zwei Minuten, bis es neu gestartet ist. Die Version steht in der Systeminfo (Kapitel 4.14).",
    help_row=["Die Statusseite lässt sich nicht öffnen",
              "Ist das Gerät im selben WLAN wie das Display? Versuchen Sie statt des Namens die Zahlenadresse (Kapitel 5.1) oder "
              "den QR-Code in der Systeminfo (Kapitel 4.14)."],

    hist_head=["Version", "Datum", "Änderung"],
    hist=["3.3", "14. Dezember 2026",
          "Neues Fenster „Systeminfo“ mit Firmware-Version, Adressen, Laufzeit, freiem Speicher, Datenstand und QR-Code zur "
          "Statusseite; ein Tipp auf das Feld TIME/SUN öffnet es (neues Kapitel 4.14; angepasst: 3.2, 4.1, 5.1, 6.1 und 8)."],
)

EN = dict(
    version_old="Version 3.2", version_new="Version 3.3  ·  issued 14 December 2026",
    footer_new="Weather display · User manual · Version 3.3",
    page="Page %d",
    subject="Weather display user manual, version 3.3",

    tap_row=["Weather",
             "A tap on the <b>IN</b> box while the window shows there opens the airing details (chapter 4.7). A tap on the <b>OUT</b> "
             "box shows rain and frost of the next 24 hours (chapter 4.13). A tap on the <b>MOON</b> box opens the star map (chapter "
             "4.10); while the aurora symbol shows there, the right half of the box opens the aurora details instead (chapter 4.9). "
             "A tap on the <b>TIME/SUN</b> box shows information about the display itself (chapter 4.14). "
             "Another tap closes these windows; the star map is closed with the X at the top right. If there is a red band across the "
             "top, a tap on it opens the official warning; the next tap settles it (chapter 4.12)."],

    w_first="TIME/SUN",
    w_items=["<b>TIME/SUN</b> – the time, below it sunrise (yellow sun) and sunset (orange sun). A tap shows information about the "
             "display itself (chapter 4.14).",
             "Left of the compass: whether you need an <b>umbrella</b>, and from when. Right of it a symbol for <b>frost</b> and "
             "<b>slippery roads</b> appears when needed (chapter 4.13)."],

    sys_h="4.14 System information",
    sys_p="A tap on the <b>TIME/SUN</b> box of the weather page opens a window with information about the display itself: which "
          "firmware it runs, at which address it can be reached and how recent its data are. The values follow every second. "
          "Another tap closes the window; after a minute, or when you change the page, it closes by itself.",
    sys_cap="The window on the 7-inch display by Waveshare (made-up values)",
    sys_items=[
        "The <b>firmware</b>: its version number and, in brackets, the exact state of the program; a “+” behind it means that "
        "something has been changed since. Below it, when it was built and for which model of the display.",
        "The <b>network</b>: name and signal strength of the WiFi. The closer the value is to zero, the better: green goes down to "
        "−70 dBm, orange to −80 dBm, below that it is red. In a browser the IP address and the mDNS name lead to the status page "
        "(chapter 5.1). MQTT is the connection to Home Assistant (chapter 5.3).",
        "The <b>uptime</b> since the last start and the reason for that start: “power-on”, “restart wanted” – from the status page, "
        "say, or after new firmware – or “over USB”. Red means a fault (see below).",
        "The free <b>memory</b>, for the RAM also its lowest value since the start, and the temperature of the <b>chip</b> now and at "
        "the start. Only the 7-inch display by Waveshare has the PSRAM test: it checks its memory all the time, and the number of "
        "errors should be zero.",
        "The <b>last update</b> of the data from each source. Green is recent; orange means that at least two fetches in a row have "
        "failed. “--:--” means nothing loaded yet, “off” switched off (chapter 5.6).",
        "The <b>QR code</b> opens the status page on a smartphone that is on the same WiFi."],
    sys_warn=("If “Last start” shows something in red",
              "“Supply sagged” points to a power adapter or USB cable that is too weak. “Crash” and “Watchdog” mean that the display "
              "restarted itself after a fault. Once is no reason to worry; if it happens more often, the beginning of the log on the "
              "status page has the details (chapter 5.2)."),

    addr_first="Some devices do not know such",
    addr_old="Then use the numeric address the display shows at start-up after “Start webserver...”, for example "
             "http://192.168.178.57/.",
    addr_new="Then use the numeric address, such as http://192.168.178.57/. The display shows it at start-up and in the window "
             "“System information”, there as a QR code too (chapter 4.14).",
    step_first="Wait until the display has restarted",
    step="Wait one to two minutes until it has restarted. The system information shows the version (chapter 4.14).",
    help_row=["The status page does not open",
              "Is the device on the same WiFi as the display? Instead of the name try the numeric address (chapter 5.1) or the QR "
              "code in the system information (chapter 4.14)."],

    hist_head=["Version", "Date", "Change"],
    hist=["3.3", "14 December 2026",
          "New window “System information” with the firmware version, addresses, uptime, free memory, age of the data and a QR code "
          "for the status page; a tap on the TIME/SUN box opens it (new chapter 4.14; adapted: 3.2, 4.1, 5.1, 6.1 and 8)."],
)

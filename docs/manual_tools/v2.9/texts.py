"""The texts of manual 2.9 that differ from 2.8, German and English. Used by build29.py."""

DE = dict(
    version_old="Version 2.8", version_new="Version 2.9  ·  Ausgabe vom 4. Dezember 2026",
    footer_new="Wetterdisplay · Bedienungsanleitung · Version 2.9",
    page="Seite %d",
    subject="Bedienungsanleitung Wetterdisplay, Version 2.9",

    cover_first="Wetter, Regenradar,",
    cover="Wetter, Regenradar, Stundenvorhersage, Wasserstand, Raumklima sowie Luftqualität und Pollenflug auf einen "
          "Blick, dazu Flugzeuge, amtliche Warnungen, Polarlicht-Hinweis und Sternkarte – für die Ausführungen mit "
          "480 × 320, 800 × 480 (5 und 7 Zoll) und 1024 × 600 Bildpunkten.",

    # ---- 1, 3
    one=("Das Wetterdisplay zeigt", "Im Alltag müssen Sie nichts einstellen.",
         "Im Alltag müssen Sie nichts einstellen. Seiten, die Sie nicht brauchen, lassen sich abschalten (Kapitel 5.6)."),
    swipe_row=["Nach links oder rechts wischen", "Wechselt zwischen Wetter, Regenradar, Stunden, Wasserstand und Flugzeugen, "
               "die einen Kreis bilden. Abgeschaltete Seiten (Kapitel 5.6) werden übersprungen."],
    tap_row=["Wetter", "Ein Tipp auf das Feld <b>IN</b>, solange dort das Fenster steht, zeigt die Einzelheiten zum Lüften "
             "(Kapitel 4.7). Ein Tipp auf das Feld <b>MOON</b> öffnet die Sternkarte (Kapitel 4.10); ist dort das "
             "Polarlicht-Symbol zu sehen, öffnet die rechte Hälfte des Felds stattdessen die Einzelheiten zum Polarlicht "
             "(Kapitel 4.9). Ein weiterer Tipp schließt die Fenster, die Sternkarte schließt das X oben rechts. Steht ganz "
             "oben ein rotes Band, öffnet ein Tipp darauf die amtliche Warnung; der nächste Tipp erledigt sie "
             "(Kapitel 4.12)."],
    night_after="Nichts tun",
    night_row=["Amtliche Warnung", "Eine schwere Warnung (Kapitel 4.12) schaltet die Beleuchtung ein. Sie bleibt an, bis die "
               "Warnung erledigt oder aufgehoben ist. Das rote Band lässt sich auch nachts antippen. Welche Warnungen das "
               "Licht einschalten dürfen, stellen Sie auf der Statusseite ein (Kapitel 5.6)."],

    # ---- 4.1, 4.11
    weather=("Den Taupunkt", "statt der Sonne im Symbol.",
             "statt der Sonne im Symbol. Ein <b>rotes Band</b> an der Stelle der Adresse ist eine amtliche Warnung "
             "(Kapitel 4.12)."),
    fl_ref="abschalten (Kapitel 5.2)",

    # ---- 4.12
    tap="tippen",
    nina_h="4.12 Amtliche Warnungen",
    nina_p="Gibt es für Ihren Standort eine Warnung des Bevölkerungsschutzes – etwa vor Rauch, verunreinigtem Trinkwasser, "
           "einer Bombenentschärfung oder Hochwasser –, erscheint auf der Wetterseite anstelle der Adresse ein <b>rotes "
           "Band</b>. Zeigt das Display gerade eine andere Seite, wechselt es dorthin. Es sind die Meldungen, die auch die "
           "Warn-App NINA zeigt. Wetterwarnungen gehören nicht dazu, sie stehen auf der Seite Regenradar (Kapitel 4.2).",
    nina_cap="Das rote Band auf der Wetterseite und das Fenster, das ein Tipp darauf öffnet (erfundenes Beispiel)",
    nina_items=[
        "Das Band mit der schwersten Warnung. Eine Zahl am rechten Rand, etwa „+2“, heißt: Es gibt noch zwei weitere.",
        "Die Warnstufe: Gefahreninformation, Gefahr, Erhebliche Gefahr oder Extreme Gefahr. Rechts die Seite, wenn der Text "
        "mehrere füllt.",
        "Wovor gewarnt wird, darunter wer warnt, seit wann und, falls angegeben, bis wann.",
        "Das betroffene Gebiet und wie weit es entfernt ist – oder dass das Display darin steht.",
        "Der ganze Text und was zu tun ist. <b>Nach oben wischen</b> blättert weiter, nach unten zurück.",
        "Ein <b>Tipp</b> irgendwo ins Fenster schließt es und erledigt die Warnung: Das Band verschwindet oder zeigt die "
        "nächste."],
    nina_p2="Das Band verschwindet auch von selbst, sobald die Warnung aufgehoben wird (Entwarnung) oder abgelaufen ist. Eine "
            "erledigte Warnung bleibt weg, auch nach einem Neustart; wird sie aktualisiert, erscheint sie als neue. Angezeigt "
            "wird, was Ihren Standort betrifft oder höchstens fünf Kilometer entfernt ist. Auf der Statusseite stehen alle "
            "geltenden Warnungen ganz oben, auch die erledigten; dort lassen sie sich auch abschalten (Kapitel 5.6).",
    nina_warn=("Kein Ersatz für andere Warnungen",
               "Das Display fragt alle drei Minuten nach und braucht dazu Strom, WLAN und Internet. Verlassen Sie sich nicht "
               "allein darauf: Achten Sie auf Sirenen, Radio, Warnungen auf dem Handy und Durchsagen."),
    nina_priv=("Was dabei übertragen wird",
               "Abgefragt werden alle Warnungen für Ihren Landkreis und die Kreise in der Nähe. Ob eine Sie betrifft, rechnet "
               "das Display selbst aus. Nur um die Kreise zu finden, erfährt das Bundesamt für Kartographie und Geodäsie "
               "einmal Ihren Standort, auf etwa einen Kilometer gerundet."),

    # ---- 5.2, 5.3, 5.6
    set_gone="Flugzeug-Seite",
    ha=("In Home Assistant finden Sie", "es regnet, und eine laufende Wetterwarnung.",
        "es regnet, eine laufende Wetterwarnung und die amtlichen Warnungen (Kapitel 4.12). Werte abgeschalteter Seiten "
        "(Kapitel 5.6) stehen dort als „nicht verfügbar“."),
    pg_h="5.6 Seiten und Warnungen",
    pg_p="Im Bereich „Seiten und Warnungen“ wählen Sie, welche Seiten das Display zeigt und ob es die amtlichen Warnungen "
         "meldet. Ab Werk ist alles eingeschaltet. „Speichern“ übernimmt die Auswahl sofort.",
    pg_cap="Der Bereich „Seiten und Warnungen“; hier ist der Wasserstand abgeschaltet",
    pg_head=["Feld", "Bedeutung"],
    pg_rows=[["Seiten auf dem Display", "Ein Haken für jede Seite, die es geben soll. Seiten ohne Haken werden beim Wischen "
              "übersprungen. Die Wetterseite ist immer da."],
             ["Katastrophenwarnungen (NINA)", "Schaltet die amtlichen Warnungen (Kapitel 4.12) ein oder aus. Sind sie aus, "
              "fragt das Display sie nicht ab."],
             ["Dunkles Display einschalten", "Welche Warnungen die Beleuchtung einschalten dürfen, wenn sie aus ist: keine, nur "
              "schwere – das sind „Erhebliche Gefahr“ und „Extreme Gefahr“ – oder jede. Voreinstellung: nur schwere."],
             ["Warnungen", "Wie viele Warnungen gerade gelten, für welche Landkreise das Display nachfragt und wann es das "
              "zuletzt getan hat."]],
    pg_p2="Für eine abgeschaltete Seite ruft das Display keine Daten ab. Ihre Werte fehlen dann auch auf der Statusseite "
          "(„Seite abgeschaltet“) und in Home Assistant („nicht verfügbar“). Wird die Seite wieder eingeschaltet, holt das "
          "Display die Daten gleich neu. Das Raumklima zeichnet es auch auf, wenn dessen Seite abgeschaltet ist.",
    pg_box=("Wetterwarnungen",
            "Die Wetterwarnungen gehören zur Seite Regenradar. Ist sie abgeschaltet, zeigt das Display keine mehr an; auf der "
            "Statusseite und in Home Assistant bleiben sie sichtbar."),

    # ---- 7, 9
    src_after="Fluggesellschaft",
    src_rows=[["Amtliche Warnungen", "Bundesamt für Bevölkerungsschutz und Katastrophenhilfe (BBK), NINA", "alle 3 Minuten"],
              ["Landkreise für die Warnungen", "© BKG (2026), Lizenz dl-de/by-2-0", "einmal je Standort"]],
    hist_head=["Version", "Datum", "Änderung"],
    hist=["2.9", "4. Dezember 2026",
          "Amtliche Warnungen als rotes Band auf der Wetterseite (Kapitel 4.12); jede Seite außer der Wetterseite lässt sich "
          "abschalten (5.6). Dafür angepasst: Übersicht und Bedienung (1 und 3), Wetter (4.1), Einstellungen (5.2), Home "
          "Assistant (5.3) und Datenquellen (7)."],
)

EN = dict(
    version_old="Version 2.8", version_new="Version 2.9  ·  issued 4 December 2026",
    footer_new="Weather display · User manual · Version 2.9",
    page="Page %d",
    subject="Weather display user manual, version 2.9",

    cover_first="Weather, rain radar,",
    cover="Weather, rain radar, hourly forecast, water level, indoor climate, air quality and pollen at a glance, plus "
          "aircraft, official warnings, an aurora outlook and a star map – for the models with 480 × 320, 800 × 480 (5″ and "
          "7″) and 1024 × 600 pixels.",

    one=("On seven pages", "In everyday use there is nothing to set.",
         "In everyday use there is nothing to set. Pages you do not need can be switched off (chapter 5.6)."),
    swipe_row=["Swipe left or right", "Changes between Weather, Rain radar, Hourly, Water level and Aircraft, in a ring. Pages "
               "that are off (chapter 5.6) are skipped."],
    tap_row=["Weather", "A tap on the <b>IN</b> box while the window shows there opens the airing details (chapter 4.7). A tap "
             "on the <b>MOON</b> box opens the star map (chapter 4.10); while the aurora symbol shows there, the right half "
             "of the box opens the aurora details instead (chapter 4.9). Another tap closes these windows; the star map is "
             "closed with the X at the top right. If there is a red band across the top, a tap on it opens the official "
             "warning; the next tap settles it (chapter 4.12)."],
    night_after="Do nothing",
    night_row=["Official warning", "A severe warning (chapter 4.12) switches the backlight on. It stays on until the warning has "
               "been settled or lifted. The red band can be tapped at night, too. Which warnings may switch on the light is "
               "set on the status page (chapter 5.6)."],

    weather=("The dew point", "instead of the sun.",
             "instead of the sun. A <b>red band</b> in place of the address is an official warning "
             "(chapter 4.12)."),
    fl_ref="status page (chapter 5.2)",

    tap="tap",
    nina_h="4.12 Official warnings",
    nina_p="When there is a civil protection warning for your location – of smoke, contaminated drinking water, a bomb "
           "disposal or a flood, for instance – a <b>red band</b> appears on the weather page in place of the address. If the "
           "display is showing another page, it changes there. These are the messages of the German warning app NINA. Weather "
           "warnings are not among them; they are on the Rain radar page (chapter 4.2).",
    nina_cap="The red band on the weather page and the window a tap on it opens (made-up example)",
    nina_items=[
        "The band with the most severe warning. A number at the right edge, such as “+2”, means: there are two more.",
        "The level: Hazard information, Danger, Severe danger or Extreme danger. On the right the page, if the text fills "
        "several.",
        "What the warning is about; below it who issued it, when and, if given, until when it is valid.",
        "The area concerned and how far away it is – or that the display is in it.",
        "The whole text and what to do. <b>Swiping up</b> reads on, swiping down goes back.",
        "A <b>tap</b> anywhere in the window closes it and settles the warning: the band disappears or shows the next one."],
    nina_p2="The band also disappears by itself as soon as the warning is lifted or has expired. A warning that has been settled "
            "stays away, even after a restart; if it is updated, it appears as a new one. What concerns your location or is "
            "at most five kilometres away is shown. The texts are issued in German; parts that also come in English are shown "
            "in English. On the status page all warnings in force are at the very top, the settled ones too; they can also be "
            "switched off there (chapter 5.6).",
    nina_warn=("No substitute for other warnings",
               "The display asks every three minutes and needs power, WiFi and the internet for it. Do not rely on it alone: "
               "pay attention to sirens, the radio, warnings on your phone and announcements."),
    nina_priv=("What is sent",
               "The display asks for all warnings for your county and the counties close by. Whether one concerns you it works "
               "out by itself. Only to find the counties, the German mapping agency BKG learns your location once, rounded to "
               "about one kilometre."),

    set_gone="Aircraft page",
    ha=("In Home Assistant you then find", "and a current weather warning.",
        "a current weather warning and the official warnings (chapter 4.12). Values of pages that are switched off "
        "(chapter 5.6) are shown as unavailable."),
    pg_h="5.6 Pages and warnings",
    pg_p="In the “Pages and warnings” section you choose which pages the display shows and whether it reports the official "
         "warnings. Everything is on when delivered. “Save” applies the choice at once.",
    pg_cap="The “Pages and warnings” section; here the water level is switched off",
    pg_head=["Field", "Meaning"],
    pg_rows=[["Pages on the display", "A tick for every page that is to be there. Pages without one are skipped when swiping. The "
              "weather page is always there."],
             ["Civil protection warnings (NINA)", "Switches the official warnings (chapter 4.12) on or off. When they are off, the "
              "display does not ask for them."],
             ["Light a dark display", "Which warnings may switch the backlight on when it is off: none, only severe ones – that "
              "is “Severe danger” and “Extreme danger” – or every one. Default: only severe ones."],
             ["Warnings", "How many warnings are in force, for which counties the display asks and when it last did."]],
    pg_p2="For a page that is switched off the display fetches no data. Its values are then missing on the status page (“page "
          "switched off”) and in Home Assistant (unavailable) as well. When the page is switched on again, the display fetches "
          "the data at once. The indoor climate is recorded even while its page is off.",
    pg_box=("Weather warnings",
            "The weather warnings belong to the Rain radar page. If that is switched off, the display does not show them any "
            "more; they remain visible on the status page and in Home Assistant."),

    src_after="Airline",
    src_rows=[["Official warnings", "Federal Office of Civil Protection and Disaster Assistance (BBK), NINA", "every 3 minutes"],
              ["Counties for the warnings", "© BKG (2026), licence dl-de/by-2-0", "once per location"]],
    hist_head=["Version", "Date", "Change"],
    hist=["2.9", "4 December 2026",
          "Official warnings as a red band on the weather page (chapter 4.12); every page but the weather page can be switched "
          "off (5.6). Adapted for it: overview and operation (1 and 3), weather (4.1), settings (5.2), Home Assistant (5.3) "
          "and data sources (7)."],
)

"""The texts of manual 3.2 that differ from 3.1, German and English. Used by build32.py.

Chapter 4.13: the rules are those of include/outlook.h and src/outlook.cpp, the words in the
window those of src/outlook_ui.cpp, the success rates those in docs/CONTEXT.md, section 5,
point 27 (hourly weather of Hamburg, 2011 to 2022, against the DWD's observers)."""

DE = dict(
    version_old="Version 3.1", version_new="Version 3.2  ·  Ausgabe vom 12. Dezember 2026",
    footer_new="Wetterdisplay · Bedienungsanleitung · Version 3.2",
    page="Seite %d",
    subject="Bedienungsanleitung Wetterdisplay, Version 3.2",

    # ---- 3.2, the row of the weather page
    tap_row=["Wetter",
             "Ein Tipp auf das Feld <b>IN</b>, solange dort das Fenster steht, zeigt die Einzelheiten zum Lüften (Kapitel 4.7). Ein "
             "Tipp auf das Feld <b>OUT</b> zeigt Regen und Frost der nächsten 24 Stunden (Kapitel 4.13). Ein Tipp auf das Feld "
             "<b>MOON</b> öffnet die Sternkarte (Kapitel 4.10); ist dort das Polarlicht-Symbol zu sehen, öffnet die rechte Hälfte "
             "des Felds stattdessen die Einzelheiten zum Polarlicht (Kapitel 4.9). Ein weiterer Tipp schließt die Fenster, die "
             "Sternkarte schließt das X oben rechts. Steht ganz oben ein rotes Band, öffnet ein Tipp darauf die amtliche Warnung; "
             "der nächste Tipp erledigt sie (Kapitel 4.12)."],

    # ---- 4.1: legend and paragraph
    w_left=["Standort des Displays",
            "Datum",
            "Wochentag und Wettersymbol",
            "Tiefst- und Höchsttemperatur des Tages",
            "Erwartete Niederschlagsmenge in Millimetern",
            "Luftdruck",
            "Wind: Stärke / Böen / Richtung. Stärke und Böen in Beaufort, die Richtung abgekürzt (O = Ost, also "
            "WSW = West-Südwest)",
            "<b>IN</b> – drinnen, vom eingebauten Sensor: Temperatur, Luftfeuchte und Luftdruck (mit CO2-Sensor: CO2)"],
    w_right=["<b>OUT</b> – draußen: Temperatur und Luftfeuchte. In der Windrose steht der rote Pfeil dort, woher der Wind weht "
             "(oben = Norden); die Zahl ist die Windstärke in Beaufort.",
             "<b>MOON</b> – die Mondphase, darunter der nächste Mondauf- und -untergang, der frühere links",
             "<b>TIME/SUN</b> – Uhrzeit, darunter Sonnenaufgang (gelbe Sonne) und Sonnenuntergang (orange Sonne)",
             "Links der Windrose: ob Sie einen <b>Schirm</b> brauchen und ab wann. Rechts davon erscheint bei Bedarf ein Symbol "
             "für <b>Frost</b> und <b>Glätte</b> (Kapitel 4.13)."],
    w_p="Den <b>Taupunkt</b> – die Temperatur, unter der Flächen beschlagen – zeigt die Seite Raumklima (Kapitel 4.4). Die "
        "Wetterdaten werden alle zehn Minuten aufgefrischt – häufiger erneuert OpenWeather sie ohnehin nicht. Steht oben rechts im "
        "Feld <b>IN</b> ein kleines <b>Fenster</b>, ist Lüften empfohlen; seine Farbe nennt den Grund, ein Tipp auf das Feld zeigt die "
        "Einzelheiten (Kapitel 4.7). Im Feld <b>MOON</b> steht links ein kleiner <b>Stern</b>: Ein Tipp öffnet die Sternkarte "
        "(Kapitel 4.10). Ist in der Nacht Polarlicht möglich, erscheint rechts ein <b>Polarlicht-Symbol</b> (Kapitel 4.9). Nach "
        "Sonnenuntergang zeigt die erste Spalte bis Mitternacht das Wetter der laufenden Stunde; bei klarem oder aufgelockertem "
        "Himmel, Nebel und Schauern steht dann der <b>Mond</b> statt der Sonne im Symbol. Ein <b>rotes Band</b> an der Stelle der "
        "Adresse ist eine amtliche Warnung (Kapitel 4.12).",

    # ---- 4.13, three new pages
    sk_h="4.13 Schirm und Frost",
    sk_p="Im Feld <b>OUT</b> der Wetterseite stehen neben der Windrose bis zu zwei Symbole. Das <b>linke</b> sagt, ob Sie in den "
         "nächsten zwölf Stunden einen Schirm brauchen, das <b>rechte</b>, was die Nacht bringt: Frost, bereifte Scheiben oder "
         "Glätte. Beides rechnet das Display aus der Wettervorhersage aus, die es ohnehin alle zehn Minuten holt.",
    sk_cap="Das Feld OUT bei vier Wetterlagen (erfundene Werte)",
    sk_col="Die <b>Form</b> sagt, worum es geht, die <b>Farbe</b>, was zu tun ist: <b>Grün</b> heißt nichts, <b>Gelb</b> einplanen, "
           "<b>Orange</b> aufpassen, <b>Rot</b> Gefahr. <b>Blau</b> ist nur eine Auskunft.",
    rain_h="Links: Brauche ich einen Schirm?",
    rain_head=["", "Bedeutung", "Erscheint, wenn …", "Uhrzeit darunter"],
    rain_rows=[
        ["Kein Schirm nötig", "es mindestens zwölf Stunden trocken bleibt", "keine"],
        ["Schirm mitnehmen", "es jetzt trocken ist und der Regen in einer bis zwölf Stunden beginnt", "Beginn"],
        ["Gleich regnet es", "der Regen in der nächsten Stunde beginnt", "Beginn, auf die Minute"],
        ["Es regnet", "es jetzt regnet oder schneit", "Ende; fehlt sie, dauert es länger als zwölf Stunden"],
        ["Gewitter", "in den nächsten sechs Stunden ein Gewitter vorhergesagt ist – auch wenn es schon regnet",
         "Beginn; ist das Gewitter da, sein Ende"]],
    cold_h="Rechts: Was bringt die Nacht?",
    cold_p="Dieses Symbol erscheint nur bei Bedarf und nur von 15 Uhr bis 10 Uhr am nächsten Morgen. Die Zahl darunter ist die "
           "tiefste Temperatur bis 10 Uhr.",
    cold_head=["", "Bedeutung", "Erscheint, wenn …"],
    cold_rows=[
        ["Frost", "es auf 0 °C oder darunter abkühlt, die Scheiben aber wohl frei bleiben. Schützen Sie empfindliche Pflanzen und "
         "den Wasserhahn draußen."],
        ["Scheiben kratzen", "Autoscheiben in einer klaren, windarmen Nacht bereifen. Das geschieht schon, wenn die Luft noch ein "
         "paar Grad über null hat."],
        ["Glätte möglich", "bei höchstens 1 °C Regen oder Schnee fällt, oder wenn es innerhalb von sechs Stunden nach Regen oder "
         "Schnee friert."],
        ["Gefrierender Regen", "gefrierender Regen vorhergesagt ist. Wege und Straßen werden dann schlagartig spiegelglatt."]],
    cold_p2="Trifft mehreres zu, erscheint das Wichtigere: zuerst das rote Dreieck, dann das orange, das Auto und zuletzt der "
            "Schneekristall. Zwischen 10 und 15 Uhr erscheinen nur die beiden Dreiecke, und zwar für die Stunden bis 20 Uhr.",

    win_h="Die nächsten 24 Stunden",
    win_p="Ein Tipp auf das Feld OUT öffnet ein Fenster, das die beiden Symbole in Worte fasst und die nächsten 24 Stunden als "
          "Diagramm zeigt. Ein weiterer Tipp schließt es; nach einer Minute oder beim Wechsel der Seite schließt es sich von selbst. Sein "
          "Rahmen hat die Farbe des wichtigeren der beiden Symbole.",
    win_cap="Das Fenster an einem Winterabend: Es bleibt trocken, aber am Morgen sind die Scheiben bereift (erfundene Werte)",
    win_items=[
        "Der <b>Schirm</b> in Worten, zum Beispiel „ab 17:00“, „jetzt, bis 19:00“ oder „trocken bis morgen 16:00“. Statt „Regen“ "
        "steht davor „Schneeregen“, „Schnee“ oder „Gewitter“, je nachdem, womit es beginnt.",
        "Die <b>Nacht</b> in Worten: die tiefste Temperatur mit Uhrzeit oder ab wann es glatt werden kann. Vor 15 Uhr steht hier "
        "„Vorschau ab 15:00“; droht schon am Tag Glätte, heißt die Zeile „Straße“.",
        "Ein Hinweis: was dahintersteckt oder was zu tun ist.",
        "Die <b>Temperatur</b> als Linie, über 0 °C gelb, darunter hellblau, mit dem höchsten und dem tiefsten Wert. Die gestrichelte "
        "Linie liegt bei 0 °C; sie fehlt, wenn es weit davon entfernt bleibt. Dunkelblau hinterlegt ist die Nacht.",
        "Blaue Balken: der <b>Niederschlag</b> je Stunde.",
        "Der Streifen: grün für trockene, blau für nasse Stunden. Darunter stehen die Uhrzeiten.",
        "Die Niederschlagsmenge der ganzen 24 Stunden; rechts, was der nächste Tipp bewirkt."],
    win_two=(("outlook_day", "Am frühen Nachmittag: Regen von 17 bis 20 Uhr, die Vorschau auf die Nacht folgt ab 15 Uhr"),
             ("outlook_ice", "An einem Winterabend mit Regen: Glätte ist ab 19 Uhr möglich")),
    wet_p="Eine Stunde zählt als <b>nass</b>, wenn mindestens 0,2 mm Niederschlag mit mindestens 30 % Wahrscheinlichkeit "
          "vorhergesagt sind. Für die nächste Stunde gilt die Vorhersage Minute für Minute, wie auf der Seite Regenradar "
          "(Kapitel 4.2); eine Pause unter zehn Minuten beendet einen Schauer nicht.",
    pane_p="<b>Scheiben</b> strahlen unter klarem Himmel Wärme ab und werden kälter als die Luft, um bis zu 5 °C. Wolken und Wind "
           "verringern den Unterschied; ab Windstärke 5 oder bei Sonne ist er null. Reif erwartet das Display, wenn die Scheibe auf "
           "0 °C oder darunter abkühlt und dabei den Taupunkt unterschreitet.",
    sk_warn=("Kein Dreieck ist keine Entwarnung",
             "Nachgerechnet am Hamburger Wetter von 2011 bis 2022, gab es in knapp drei von vier Nächten mit dem Auto-Symbol wirklich "
             "Reif. Glatteis ist schwerer vorherzusehen: Nur etwa jeden dritten Glatteistag hätte das Dreieck angekündigt. Achten Sie "
             "deshalb auch auf die Wetterwarnungen (Kapitel 4.2) und auf die Straße selbst."),
    sk_box=("Gut zu wissen",
            "Auf dem kleinsten Display (480 × 320) ist für die Zahlen unter den Symbolen kein Platz; sie stehen im Fenster. Fehlt "
            "der Schirm ganz, liegt noch keine Vorhersage vor."),

    hist_head=["Version", "Datum", "Änderung"],
    hist=["3.2", "12. Dezember 2026",
          "Neue Symbole neben der Windrose: ob Sie einen Schirm brauchen, dazu Frost, bereifte Scheiben und Glätte; ein Tipp auf "
          "das Feld OUT zeigt die nächsten 24 Stunden (neues Kapitel 4.13; angepasst: 3.2 und 4.1). Neue Bilder der Wetterseite "
          "(Titelseite, Kapitel 1 und 4.1)."],
)

EN = dict(
    version_old="Version 3.1", version_new="Version 3.2  ·  issued 12 December 2026",
    footer_new="Weather display · User manual · Version 3.2",
    page="Page %d",
    subject="Weather display user manual, version 3.2",

    tap_row=["Weather",
             "A tap on the <b>IN</b> box while the window shows there opens the airing details (chapter 4.7). A tap on the <b>OUT</b> "
             "box shows rain and frost of the next 24 hours (chapter 4.13). A tap on the <b>MOON</b> box opens the star map (chapter "
             "4.10); while the aurora symbol shows there, the right half of the box opens the aurora details instead (chapter 4.9). "
             "Another tap closes these windows; the star map is closed with the X at the top right. If there is a red band across the "
             "top, a tap on it opens the official warning; the next tap settles it (chapter 4.12)."],

    w_left=["Location of the display",
            "Date",
            "Day of the week and weather symbol",
            "Lowest and highest temperature of the day",
            "Expected precipitation in millimetres",
            "Air pressure",
            "Wind: force / gusts / direction. Force and gusts in Beaufort, the direction abbreviated (WSW = west-south-west)",
            "<b>IN</b> – indoors, from the built-in sensor: temperature, humidity and air pressure (with a CO2 sensor: CO2)"],
    w_right=["<b>OUT</b> – outdoors: temperature and humidity. In the compass the red arrow points to where the wind comes from "
             "(top = north); the number is the wind force in Beaufort.",
             "<b>MOON</b> – the moon phase, below it the next moonrise and moonset – the earlier on the left",
             "<b>TIME/SUN</b> – the time, below it sunrise (yellow sun) and sunset (orange sun)",
             "Left of the compass: whether you need an <b>umbrella</b>, and from when. Right of it a symbol for <b>frost</b> and "
             "<b>slippery roads</b> appears when needed (chapter 4.13)."],
    w_p="The <b>dew point</b> – the temperature below which surfaces mist up – is shown on the Indoor climate page (chapter 4.4). The "
        "weather data are refreshed every ten minutes – OpenWeather does not renew them more often anyway. A small <b>window</b> at "
        "the top right of the <b>IN</b> box means that airing is advised; its colour gives the reason, and a tap on the box shows the "
        "details (chapter 4.7). The <b>MOON</b> box has a small <b>star</b> on the left: a tap opens the star map (chapter 4.10). When an "
        "aurora is possible at night, an <b>aurora symbol</b> appears on the right (chapter 4.9). After sunset, until midnight, the "
        "first column shows the weather of the current hour; with a clear or partly cloudy sky, fog or showers its symbol then shows "
        "the <b>moon</b> instead of the sun. A <b>red band</b> in place of the address is an official warning (chapter 4.12).",

    sk_h="4.13 Umbrella and frost",
    sk_p="Beside the compass in the <b>OUT</b> box of the weather page there are up to two symbols. The <b>left</b> one tells whether "
         "you need an umbrella in the next twelve hours, the <b>right</b> one what the night brings: frost, frosted windscreens or "
         "slippery roads. The display works both out from the weather forecast it fetches every ten minutes anyway.",
    sk_cap="The OUT box in four kinds of weather (made-up values)",
    sk_col="The <b>shape</b> tells what it is about, the <b>colour</b> what to do: <b>green</b> means nothing, <b>yellow</b> plan for it, "
           "<b>orange</b> watch out, <b>red</b> danger. <b>Blue</b> just tells you how things are.",
    rain_h="Left: do I need an umbrella?",
    rain_head=["", "Meaning", "Appears when …", "Time below it"],
    rain_rows=[
        ["No umbrella needed", "it stays dry for at least twelve hours", "none"],
        ["Take an umbrella", "it is dry now and the rain begins in one to twelve hours", "start"],
        ["Rain any moment", "the rain begins within the next hour", "start, to the minute"],
        ["It is raining", "it is raining or snowing now", "end; if missing, it lasts for more than twelve hours"],
        ["Thunderstorm", "a thunderstorm is forecast within the next six hours – even if it is raining already",
         "start; once the storm is here, its end"]],
    cold_h="Right: what does the night bring?",
    cold_p="This symbol appears only when needed, and only from 15:00 until 10:00 the next morning. The number below it is the lowest "
           "temperature until 10:00.",
    cold_head=["", "Meaning", "Appears when …"],
    cold_rows=[
        ["Frost", "it cools down to 0 °C or below but windscreens probably stay clear. Protect delicate plants and the outdoor tap."],
        ["Scrape the windscreen", "windscreens frost over in a clear, calm night. That happens even while the air is still a few "
         "degrees above zero."],
        ["Slippery roads possible", "rain or snow falls at 1 °C or below, or when it freezes within six hours after rain or snow."],
        ["Freezing rain", "freezing rain is forecast. Paths and roads then turn into sheer ice within minutes."]],
    cold_p2="If more than one applies, the more important one appears: first the red triangle, then the orange one, the car, and last "
            "the snow crystal. Between 10:00 and 15:00 only the two triangles appear, for the hours until 20:00.",

    win_h="The next 24 hours",
    win_p="A tap on the OUT box opens a window that puts the two symbols into words and shows the next 24 hours as a chart. Another "
          "tap closes it; after a minute, or when you change the page, it closes by itself. Its frame has the colour of the more "
          "important of the two symbols.",
    win_cap="The window on a winter evening: it stays dry, but windscreens are frosted in the morning (made-up values)",
    win_items=[
        "The <b>umbrella</b> in words, for example “from 17:00”, “now, until 19:00” or “dry until tomorrow 16:00”. In front of it "
        "stands “Sleet”, “Snow” or “Storm” instead of “Rain”, depending on what it begins with.",
        "The <b>night</b> in words: the lowest temperature and its time, or from when roads may be slippery. Before 15:00 it says "
        "“outlook from 15:00 on”; if roads may be slippery during the day already, the row is called “Roads”.",
        "A note: what lies behind it, or what to do.",
        "The <b>temperature</b> as a line, yellow above 0 °C, pale blue below, with the highest and the lowest value. The dashed line "
        "is 0 °C; it is missing when the temperature stays far from it. The night is shaded dark blue.",
        "Blue bars: the <b>precipitation</b> in each hour.",
        "The strip: green for dry hours, blue for wet ones. Below it are the times.",
        "The precipitation of all 24 hours; on the right, what the next tap does."],
    win_two=(("outlook_day", "Early in the afternoon: rain from 17:00 to 20:00; the outlook for the night follows at 15:00"),
             ("outlook_ice", "On a winter evening with rain: roads may be slippery from 19:00")),
    wet_p="An hour counts as <b>wet</b> when at least 0.2 mm of precipitation are forecast with a probability of at least 30 %. For the "
          "next hour the forecast minute by minute applies, as on the rain radar page (chapter 4.2); a break of less than ten minutes "
          "does not end a shower.",
    pane_p="<b>Windscreens</b> radiate heat under a clear sky and get colder than the air, by up to 5 °C. Clouds and wind reduce the "
           "difference; from wind force 5, or in sunshine, it is zero. The display expects hoar frost when the glass cools down to "
           "0 °C or below and falls below the dew point.",
    sk_warn=("No triangle is no all-clear",
             "Checked against the weather of Hamburg from 2011 to 2022, there really was hoar frost in almost three out of four "
             "nights with the car symbol. Glaze is harder to foresee: the triangle would have announced only about every third day "
             "with glaze. So keep an eye on the weather warnings (chapter 4.2) and on the road itself."),
    sk_box=("Good to know",
            "The smallest display (480 × 320) has no room for the numbers below the symbols; they are in the window. If the umbrella "
            "is missing altogether, there is no forecast yet."),

    hist_head=["Version", "Date", "Change"],
    hist=["3.2", "12 December 2026",
          "New symbols beside the compass: whether you need an umbrella, and frost, frosted windscreens and slippery roads; a tap on "
          "the OUT box shows the next 24 hours (new chapter 4.13; adapted: 3.2 and 4.1). New pictures of the weather page (cover, "
          "chapters 1 and 4.1)."],
)

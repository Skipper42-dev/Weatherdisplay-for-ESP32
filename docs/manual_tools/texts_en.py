"""The English user manual. make_manual.py en builds it; book.py says what the blocks are."""
from book import *

META = {
    "title": "Weather display",
    "subtitle": "User manual",
    "version": "3.13.1",
    "issued": "issued 31 December 2026",
    "author": "Weather display",
    "footer": "Weather display · User manual · Version %s",
    "page": "Page %d",
    "toc": "Contents",
    "appendix": "Appendix",
    "pdf_title": "Weather display – User manual",
    "subject": "Weather display user manual, version %s",
    "cover_fig": "weather_plain",
    "cover_text": "Weather, rain radar, hourly forecast, water level, indoor climate, air quality and"
                  " pollen at a glance, plus aircraft, official warnings, an aurora outlook and a "
                  "star map – for the models with 480 × 320, 800 × 480 and 1024 × 600 "
                  "pixels.",
}

DOC = [

    # ============================================================================================
    H1("intro", "The essentials"),
    P("On seven pages the weather display shows the current weather with a forecast, the rain radar, "
      "the next hours, the water level of the Elbe, the aircraft in the area, the indoor climate, and"
      " air quality and pollen – always for the place where it stands. It fetches the data by itself "
      "over your WiFi. In everyday use there is nothing to set. Pages you do not need can be switched"
      " off (chapter {pagesel})."),
    P("You operate it with your finger: <b>swiping</b> changes the page, <b>tapping</b> shows a "
      "second view of the page. In addition, any device on the same WiFi can look at the display in a"
      " web browser (chapter {browser})."),
    P("Chapter {weather} describes the weather page with everything that opens from it, chapter {pages} "
      "the other six pages. Each page is described in one place there: what it shows, what a tap "
      "does, what can be set for it on the status page and where its data come from. Appendix {guestdev} "
      "is for everyone who wants to write figures of their own for the sky of the weather page."),
    FIG("overview", width=481.9, cap="The seven pages and how to get from one to another. After switching on, the weather page in "
        "the middle appears."),
    BOX("About the figures",
        "The screenshots show made-up example data on the display with 800 × 480 pixels; the aircraft"
        " are made up, too. The layout is the same on the other two sizes. The radar picture itself "
        "is real – a recording of the display over Hamburg –; the information above and below it "
        "(rain announcement, warning) are examples like the other values. The display can be switched"
        " between English and German (chapter {settings}); this manual describes it set to English."),

    # ============================================================================================
    H1("setup", "Getting started"),
    P("If the board is still empty, install the firmware first (chapter {install}). Then carry on here. "
      "A sensor for the indoor climate is best connected before switching on (chapter {sensor})."),

    # --------------------------------------------------------------------------------------------
    H2("power", "Switching on"),
    P("Power the display through its USB cable. It starts at once and shows, one after the other, "
      "what it is setting up. Each finished step is followed by “OK” or by its result."),
    FIGS(("p3_1", None, "Start-up, first part: screen, storage, touch sensor, WiFi"),
         ("p3_2", None, "Start-up, second part: time, location and the address of the status page")),
    TAB(["Message", "Meaning"], [
         ["Setting up TFT / file system / touch",
          "The screen, the storage and the touch sensor are prepared. “NO IMAGES” after the storage "
          "means that the symbols and pictures are missing or out of date (chapter {update})."],
         ["Setting up Wifi",
          "The display joins the WiFi (the first time, see {wifi})."],
         ["Get current time",
          "The time is fetched from the internet."],
         ["Get position / Get location",
          "The location and its address are determined (see {location})."],
         ["Start webserver",
          "The address of the status page in a browser (chapter {browser}). Note it down if you want "
          "to use the status page."],
         ["Loading weather data",
          "The first weather data are loaded. Then the weather page appears."]],
        [173.3, 308.6]),

    # --------------------------------------------------------------------------------------------
    H2("wifi", "Setting up WiFi"),
    P("On its first start the display does not know any WiFi yet. It then opens a setup WiFi of its "
      "own and shows how to join it as a QR code and as text. The same happens when it cannot reach "
      "the stored WiFi for about 20 seconds at start-up."),
    FIGS(("p3_3", None, "Left the QR code to join, right the one for the setup page"),
         ("p3_4", None, "The setup page on a smartphone")),
    STEPS([
        "Point your smartphone's camera at the left QR code (“1. Join WiFi”) and tap the message that"
        " appears. The phone joins the setup WiFi without you typing anything. It works by hand too: "
        "in the WiFi settings choose the network <b>Wetterdisplay-Setup</b>, password "
        "<b>wetter1234</b>.",
        "The setup page usually opens by itself. If not, scan the right QR code (“2. Open setup "
        "page”) or open the address <b>http://192.168.4.1</b> in the browser.",
        "Under “Network” choose your WiFi and enter its password under “Password”. If your WiFi is "
        "missing from the list, tap “Rescan networks”.",
        "Tap “Connect”. The display shows “Trying to join:” and the name of your WiFi.",
        "If the connection works, the setup WiFi disappears and the display usually restarts once. If"
        " not, the setup page comes back and gives the reason – usually a typo in the password."]),
    BOX("About the QR code",
        "The cameras of Android from version 10 and of iPhones from iOS 11 understand the QR code for"
        " joining. Join older phones by hand as described in step 1. Hold the phone so that the code "
        "fills about half the width of the picture."),
    BOX("Good to know",
        "The display only uses the 2.4 GHz band; it cannot find a WiFi that is 5 GHz only. The "
        "credentials are kept while the display has no power. How to change to another WiFi later is "
        "described in chapter {wifichange}."),

    # --------------------------------------------------------------------------------------------
    H2("location", "Location"),
    P("The display determines its location itself from the WiFi networks around it. For this it needs"
      " a Google key (chapter {gkey}); without one it uses the location stored last, or else Hamburg."
      " The location decides for which place weather, radar and air values apply; its address is at the "
      "top of the system information (chapter {info}). It is stored and refreshed about once a month. "
      "If it is wrong, it can be determined again from the status page (chapter {maint})."),

    # --------------------------------------------------------------------------------------------
    H2("owkey", "Key for the weather data"),
    P("Weather, forecast, warnings and air quality come from OpenWeather. For these the display needs"
      " a key of its own – a string of characters that you create there once. As long as it is "
      "missing, the screen says “OpenWeather key missing” while starting and gives the address at "
      "which to enter it. Rain radar, pollen, water level, aurora and star map work without it."),
    STEPS([
        "Get a key from <b>OpenWeather</b>; chapter {owapply} explains how, step by step. With the "
        "limit described there it stays free of charge.",
        "Open the display's status page in the browser (chapter {status}) and go to the “Credentials”"
        " section.",
        "Paste the key into “OpenWeather key” and click “Check and save”. The very first time, the "
        "page asks whether it may set up the secure storage – chapter {creds} explains what that "
        "means.",
        "If the key passes the check, the display fetches the weather data at once. If OpenWeather "
        "refuses it, wait a while: a new key takes up to two hours to become active."]),

    # --------------------------------------------------------------------------------------------
    H2("owapply", "Getting an OpenWeather key"),
    P("For the weather data you need an account at OpenWeather and the “One Call API” subscription. "
      "It includes 1000 free calls a day; each further call costs US$ 0.0015, and there is no monthly"
      " fee. The display needs about 150 calls a day. As the subscription allows more, OpenWeather "
      "asks for a means of payment – with the limit of step 4 nothing is ever charged all the same. "
      "The buttons are named here as they are on OpenWeather's pages (as of December 2026)."),
    STEPS([
        "Create an account at <b>home.openweathermap.org/users/sign_up</b> and confirm the link in "
        "the e-mail OpenWeather sends you afterwards.",
        "Open <b>openweathermap.org/price</b>, choose “One Call API” and take out the subscription "
        "(“Subscribe”), giving a card or another means of payment. The subscription covers all "
        "versions of the One Call API, including version 3.0, which the display uses. It used to be "
        "called “One Call by Call”.",
        "Under <b>API keys</b> in your account (home.openweathermap.org/api_keys) there is already a "
        "key named “Default”. Use it, or create one of your own there, named “Weather display”, say. "
        "A new key takes up to two hours to become active.",
        "Go to <b>Billing plans</b> in your account. It shows the daily limit for the One Call API, "
        "2000 calls by default. Set it to <b>1000</b> and save.",
        "Enter the key on the status page (chapter {owkey}). After a day, “View usage statistics” "
        "under “Billing plans” shows how many calls there were: about 150."]),
    TAB(["Call", "When", "A day"], [
         ["Weather, forecast, warnings (One Call API)",
          "every 10 minutes, and once at every start and every check of a key",
          "about 150"],
         ["Air quality (Air Pollution API)",
          "every 30 minutes while the Air &amp; pollen page is switched on; part of the free basic "
          "plan",
          "48"],
         ["After a failure",
          "weather again after one minute, air quality after five minutes",
          "weather: up to 1440"]],
        [150.3, 240, 91.6]),
    WARN("Without a limit it can cost money",
        "By default OpenWeather allows 2000 calls a day. If something goes wrong – say OpenWeather "
        "sends answers the display cannot read – the display asks again every minute, up to 1440 "
        "times a day. Above 1000 each call costs US$ 0.0015, which would add up to as much as $0.66 a"
        " day or $20 a month. With the limit at 1000, OpenWeather refuses every further call and "
        "charges nothing. The display then shows the last values until the count starts again at "
        "midnight UTC – 1 a.m. in Germany, 2 a.m. in summer."),
    BOX("Good to know",
        "OpenWeather bills at the end of each subscription month what went beyond the free calls; "
        "with the limit at 1000 that is nothing. The statistics under “Billing plans” show whether "
        "the display asks unusually often. Keep the key to yourself: anyone who knows it can use up "
        "your free calls with it."),

    # --------------------------------------------------------------------------------------------
    H2("gkey", "Getting a Google key"),
    P("The Google key is optional (chapter {location}). With it the display uses two services of "
      "Google: the <b>Geolocation API</b>, which determines the location from the WiFi networks "
      "around, and the <b>Geocoding API</b>, which gives the address. Each of them is free up to "
      "10,000 calls a month; above that, 1000 calls cost US$ 5. The display needs only a few of each "
      "a month, but Google asks for a billing account with a means of payment all the same. The menu "
      "items are named here as the Google Cloud Console calls them in English; the addresses lead to "
      "the right place in any language (as of December 2026)."),
    STEPS([
        "Sign in with a Google account at <b>console.cloud.google.com</b> and accept the terms of "
        "service the first time. Create a new project with the project picker at the top left (“New "
        "project”), named “Weather display”, say.",
        "Link the project to a billing account (<b>Billing</b>). If you have none yet, create it on "
        "the way and give a card. New customers get a trial credit; it does not matter for the "
        "display, which stays within the free calls afterwards as well.",
        "In the <b>API Library</b> (console.cloud.google.com/apis/library) switch on the “Geolocation"
        " API” and the “Geocoding API”: search, click, “Enable”.",
        "Under <b>Keys &amp; Credentials</b> (console.cloud.google.com/google/maps-apis/credentials) "
        "create a key with “Create credentials” › “API key” and restrict it right away: under “API "
        "restrictions” choose “Restrict key”, tick only “Geolocation API” and “Geocoding API”, save. "
        "Leave out a restriction to your internet address (“Application restrictions”): most "
        "connections get a new one now and then, and Google would refuse the key.",
        "Limit the calls under <b>Quotas</b> (console.cloud.google.com/google/maps-apis/quotas): "
        "choose “Geolocation API”, click “Edit” at the calls per day (“Requests per day”), enter "
        "<b>20</b> and confirm with “Submit request”. Do the same for the “Geocoding API”.",
        "Enter the key at “Google key” on the status page (chapter {creds}). The display checks it "
        "with one call to each service and uses it the next time it determines its location. To have "
        "that happen at once, click “Determine location again” under “Maintenance” (chapter {maint})."]),
    TAB(["Call", "When", "Per service"], [
         ["Location and address",
          "at start, if the stored location is older than 30 days or the display is on another WiFi, "
          "and after “Determine location again”",
          "one call"],
         ["Check of the key",
          "when it is saved on the status page",
          "one call"],
         ["After a failure",
          "if the display finds no address, it asks again at the next start",
          "one per start"]],
        [118.3, 286, 77.6]),
    P("In everyday use this comes to one to three calls a month."),
    WARN("Why the limit of 20 a day",
        "If the display finds no address, it tries again at every start. Were it to restart every few"
        " minutes because of a fault, that would be hundreds of calls a day and soon more than the "
        "10,000 free ones a month. With 20 a day it is 620 a month at most. In addition you can set "
        "up a budget with an e-mail alert under “Billing” › “Budgets &amp; alerts”, of 1 euro, say. "
        "It only warns, though, and stops no calls."),
    BOX("What is sent",
        "To determine the location, Google learns the identifiers (MAC addresses), channels and "
        "signal strengths of the WiFi networks the display receives, and the internet address of your"
        " connection; for the address, the location found. Without a Google key the display asks "
        "Google nothing."),

    # --------------------------------------------------------------------------------------------
    H2("fakey", "Getting a FlightAware key"),
    P("This key is optional. It only helps on the Aircraft page (chapter {flights}): if the free "
      "sources hexdb.io and adsbdb.com do not know an aircraft's origin and destination, the display "
      "uses it to ask FlightAware for the flight plan. The “Personal” tier of the <b>AeroAPI</b> "
      "interface has no monthly fee; queries worth US$ 5 a month are free, after that each costs US$ "
      "0.005. The buttons are named here as they are on FlightAware's pages (as of December 2026)."),
    WARN("Get permission first",
        "The “Personal” tier is for private use only. Its licence (as of July 2026) also asks for "
        "FlightAware's written permission if the data are used together with real-time flight data of"
        " another provider or to fill the gaps in them. That is just what the display does: the "
        "positions come from adsb.fi. So ask FlightAware's support before you enter the key."),
    STEPS([
        "Create a free account at <b>flightaware.com/account/join</b> and confirm the link in the "
        "e-mail FlightAware sends you afterwards.",
        "Open <b>flightaware.com/commercial/aeroapi</b>, go to the comparison of the tiers and click "
        "“Get started” in the “Personal” column. Follow the steps: accept the licence and give a "
        "card. It is only charged if a month costs more than the free US$ 5.",
        "Sign in and choose <b>My AeroAPI</b> › <b>API Keys</b> at the top. If there is no key yet, "
        "create one with “Add API Key”, named “Weather display”, say, and copy it. If the page is "
        "missing after you have just subscribed, FlightAware's support can help.",
        "Paste the key into “FlightAware key (AeroAPI)” in the “Credentials” section of the status "
        "page and click “Check and save” (chapter {creds}). The check is a real query.",
        "The “Settings” section says how often the display asks at most in a day: 30 times by default"
        " (chapter {flights}). Below that you see how many queries there were today and how many "
        "routes they found."]),
    TAB(["Query", "When", "Cost"], [
         ["Looking up a route",
          "when an aircraft is tapped and the free sources know no route that fits",
          "US$ 0.005"],
         ["Check of the key",
          "when it is saved on the status page; does not count towards the daily limit",
          "US$ 0.005"],
         ["At most in a month",
          "with 30 queries on each of 31 days",
          "US$ 4.65"]],
        [118.3, 272, 91.6]),
    WARN("The display sets the limit, not FlightAware",
        "FlightAware has no setting for a maximum amount. So keep to 30 queries a day at most; with "
        "100, the highest value, it would be up to US$ 15.50 a month, 5 of them free. Do not use the "
        "key for other programs at the same time: the display does not know about their queries. With"
        " 0 it never asks."),
    BOX("What is sent",
        "FlightAware learns the registration of the aircraft you tapped, or else its call sign, and "
        "the internet address of your connection, but not your location. Without a FlightAware key "
        "the display asks nothing there."),

    # --------------------------------------------------------------------------------------------
    H2("sensor", "Connecting a sensor for the indoor climate", page=True),
    P("Temperature and humidity in the room are measured by a small sensor that you connect to the board's I2C connector with "
      "four wires. The display knows two kinds and finds out by itself at start-up which one is there. Without a sensor "
      "everything else works just the same, only the indoor values and the airing advice are missing."),
    TAB(["Sensor", "Measures in the room"], [
         ["BME280",
          "temperature, humidity and air pressure"],
         ["SCD4x (SCD40, SCD41 or SCD43)",
          "temperature, humidity and CO2. With it the display also advises airing when the air is stale "
          "(chapter {inbox})."]],
        [173.3, 308.6]),
    STEPS([
        "Disconnect the display from power.",
        "Connect 3.3 V, GND, SDA and SCL of the sensor to the same pins of the board. Go by the labels, not by the colours of "
        "the wires; the table names the connector of your board.",
        "Switch the display on again. After a few seconds the weather page shows the values under <b>Inside</b>."]),
    TAB(["Board", "Connector", "SDA", "SCL"], [
         ["Waveshare ESP32-S3-Touch-LCD-5, -5B and -7", "I2C", "GPIO 8", "GPIO 9"],
         ["Waveshare ESP32-S3-Touch-LCD-7C", "I2C", "GPIO 47", "GPIO 48"],
         ["Elecrow CrowPanel Advance 7\" with ESP32-S3", "I2C-OUT", "GPIO 15", "GPIO 16"],
         ["Elecrow CrowPanel Advanced 7\", 9\" with ESP32-P4", "I2C-OUT", "GPIO 45", "GPIO 46"],
         ["Own build with ILI9488 (480 × 320)", "wired freely", "GPIO 41", "GPIO 42"]],
        [232, 89.9, 80, 80]),
    WARN("3.3 volts, not 5 volts",
        "Not every sensor board tolerates 5 volts. On the Waveshare ESP32-S3-Touch-LCD-7 the voltage of the I2C connector can "
        "be switched: set it to 3.3 volts. The Waveshare displays of 5 inches are set to 3.3 volts at the factory."),
    BOX("If dashes remain under Inside",
        "The display looks for the sensor at start-up only, so restart it if you connected the sensor later. A BME280 has to "
        "be set to the address 0x76 (SDO to GND); at 0x77 the display does not find it. A BMP280 looks almost the same but "
        "does not measure humidity and will not do. With both kinds connected, the SCD4x is used."),
    P("Do not put the sensor right against the warm back of the display, or it will read too high a temperature and too low a "
      "humidity. A piece of cable in between helps."),

    # ============================================================================================
    H1("use", "Operation"),
    P("The display has no buttons. Everything is done with two gestures on the screen."),

    # --------------------------------------------------------------------------------------------
    H2("swipe", "Swiping: changing the page"),
    TAB(["Gesture", "Effect"], [
         ["Swipe left or right",
          "Changes between Weather, Rain radar, Hourly, Water level and Aircraft, in a ring. Pages "
          "that are off (chapter {pagesel}) are skipped."],
         ["Swipe down on the weather page",
          "Indoor climate – the page slides in from the top."],
         ["Swipe up on the weather page",
          "Air &amp; pollen – the page slides in from the bottom."],
         ["Back to the weather page",
          "Swipe up on Indoor climate, down on Air &amp; pollen. Swiping sideways also leads from "
          "both to the weather page."]],
        [183.3, 298.6]),

    # --------------------------------------------------------------------------------------------
    H2("tap", "Tapping: the second view"),
    TAB(["Page", "A short tap"], [
         ["Weather",
          "A tap on the <b>arc</b> with the clock shows information about the display itself (chapter "
          "{info}), a tap on <b>Outside</b> rain and frost of the next 24 hours (chapter {outbox}). A "
          "tap on <b>Inside</b> shows the airing details while the window shows there (chapter "
          "{inbox}). A tap on the <b>last column</b> with the star opens the star map (chapter "
          "{stars}); while the aurora symbol shows there, the right half of the column opens the "
          "aurora details instead (chapter {aurora}). Another tap closes these windows; the star map "
          "is closed with the X at the top right. If there is a red band across the top, a tap on it "
          "opens the official warning; the next tap settles it (chapter {nina})."],
         ["Rain radar",
          "Pauses the radar film or lets it run on. A tap on the red warning bar shows the details of"
          " the weather warning; another tap closes them."],
         ["Hourly",
          "Changes between 24 and 48 hours."],
         ["Water level",
          "Changes between the next two days and the whole forecast."],
         ["Indoor climate",
          "Changes the period: 24 hours, 7 days, 1 year."],
         ["Air &amp; pollen",
          "Changes the pollen forecast between today and tomorrow."],
         ["Aircraft",
          "A tap on an aircraft opens a window with its details; the next tap closes it (chapter "
          "{flights})."]],
        [115.3, 366.6]),
    P("Two aids on the screen help with orientation: bottom right says what the next tap does, for "
      "example “tap: 48 h”. On the pages Hourly, Water level, Indoor climate and Air &amp; pollen a "
      "small dot pattern top right shows where you are."),
    BOX("When a gesture is not taken",
        "Swipe briskly and fairly straight – a finger's width is enough. The display does not take "
        "very slow dragging (longer than about a second) or diagonal swiping as a gesture. Tapping "
        "means a short touch, not holding."),

    # --------------------------------------------------------------------------------------------
    H2("night", "Night mode"),
    P("If you wish, the display switches its backlight off every night, for example from 23:00 to "
      "07:00. Night mode is switched on and set on the status page (see below). The display keeps "
      "working in the dark and fetches its data as usual."),
    TAB(["During the night", "Effect"], [
         ["Tap on the dark screen",
          "The backlight comes on. This tap does nothing else."],
         ["Go on tapping or swiping",
          "As long as the backlight is on, the display works as during the day: a swipe changes the "
          "page, a tap opens its second view (chapter {tap})."],
         ["Do nothing",
          "After the set time without a touch (2 minutes by default) it goes dark again by itself. "
          "Every touch starts this time anew."],
         ["Official warning",
          "A severe warning (chapter {nina}) switches the backlight on. It stays on until the warning"
          " has been settled or lifted. Which warnings may "
          "switch on the light is set on the status page (chapter {nina})."]],
        [173.3, 308.6]),
    P("At the end of the night the backlight comes back on by itself. If the display restarts in the "
      "middle of the night, for instance after a power cut, it goes dark as soon as it has the time "
      "from the internet."),
    H3("Settings"),
    P("The status page (chapter {status}) has the section “Night mode” for it:"),
    FIG("night", width=443),
    TAB(["Field", "Meaning"], [
         ["Night mode",
          "Switches night mode on or off. It is off when delivered."],
         ["Start, End",
          "When the backlight goes off and when it comes back on. The time may run past midnight, "
          "e.g. 23:00 to 07:00. Equal times mean: no night."],
         ["Dark again after",
          "How many minutes (1 to 60) the backlight stays on at night after the last touch."]],
        [144.3, 337.6]),

    # ============================================================================================
    H1("weather", "The weather page"),

    # --------------------------------------------------------------------------------------------
    H2("wx", "Overview"),
    P("The start page: at the top left the arc of the day with time and date, to its right the values "
      "outside and inside, below them the forecast for today and the next three days."),
    FIG("weather", width=384),
    LEG([
        "The <b>arc of the day</b>: the sun stands where the day has got to. At the bottom left is "
        "sunrise, on the right sunset.",
        "Time and date. A tap on the arc shows information about the display itself (chapter {info}).",
        "<b>Outside</b>: the outdoor temperature, beside the word the humidity. A tap shows the next 24 "
        "hours (chapter {outbox}).",
        "<b>Wind</b>: the red arrow stands where the wind comes from (top = north); the number is the "
        "wind force in Beaufort.",
        "From when or until when it <b>rains</b>; beside it a symbol for <b>frost</b> or <b>slippery "
        "roads</b> appears when needed (chapter {outbox}).",
        "<b>Inside</b>: temperature and humidity from the connected sensor, with a CO2 sensor the CO2 "
        "value too (chapter {inbox}).",
        "Today and the next three days",
        "The weather of the day",
        "The wind of the day: its force in Beaufort; the red triangle stands where it comes from.",
        "Highest and lowest temperature",
        "Expected precipitation in millimetres. If it stays dry, there is nothing here.",
        "The <b>moon</b> with its phase, below it the next moonrise and moonset, the earlier on top. A "
        "tap opens the star map (chapter {stars})."], split=6),
    P("A small <b>window</b> beside <b>Inside</b> means that airing is advised (chapter {inbox}). To the "
      "left of the word <b>Moon</b> there is always a small <b>star</b> for the star map; when an aurora "
      "is possible at night, an <b>aurora symbol</b> appears to its right (chapter {aurora}). A <b>red "
      "band</b> across the top is an official warning (chapter {nina})."),
    P("Symbol and amount belong together: when the symbol of a day shows rain or snow, there is an amount "
      "below it, with one decimal below 1 mm. Only a thunderstorm can be announced without an amount. "
      "With rain and showers the number of <b>drops</b> tells how much falls that day as well: one below 2 mm, two below 5 mm, "
      "three below 20 mm, five from 20 mm. "
      "<b>Air pressure</b> and the <b>dew point</b> – the temperature below which surfaces mist up – are "
      "on the Indoor climate page (chapter {climate})."),
    H3("The weather behind the arc"),
    P("Behind the arc of the day the weather of the moment is painted: sun, clouds, night sky, fog, snow "
      "and thunderstorm, from wind force 5 on with drifting leaves. Rain shows as drops on a window pane: "
      "the harder it rains, the more and the larger the drops that run down, and the darker the sky."),
    FIG("skies", width=481.9, cap="The sky behind the arc in six kinds of weather (made-up values)"),
    P("Both CrowPanels have this weather sky, and so do all Waveshare displays with 800 × 480 "
      "pixels: 5 inch, 7 inch and 7C. On the CrowPanel with ESP32-P4 clouds and fog drift as well; on the "
      "others they stand still, and only what falls, blows or flashes moves. On the remaining "
      "displays the arc is plain blue and the sky behind it black."),
    P("Now and then a guest crosses this sky, such as a hot-air balloon or, at night, an owl "
      "(chapter {guests})."),
    H3("In the evening and at night"),
    P("After sunset the <b>moon</b> stands on the arc for as long as it is above the horizon: moonrise at "
      "the bottom left, moonset on the right. The last column is then called <b>Sun</b> and gives the "
      "next sunrise and sunset. When there is no moon in the sky, a bright dot moves from sunset to "
      "sunrise, and the moon keeps its column."),
    FIG("weather_night", width=233.9, side=True, cap="At night the moon stands on the arc. A tap on it opens the star map too."),
    P("After sunset the column “Today” shows only what is still to come until midnight: the symbol stands "
      "for the wettest hour or, if it stays dry, for the current one; the amount is the precipitation "
      "until midnight. With a clear or partly cloudy sky, fog or showers the symbol shows the <b>moon</b> "
      "instead of the sun."),
    FIG("night_symbols", width=240, cap="Some of the night symbols", side=True),
    H3("On the smallest display"),
    P("With 480 × 320 pixels there is no room for the arc. At the top are the date and the four days, "
      "below them Inside, Outside with the wind, the moon, and the clock with sunrise and sunset. The "
      "humidity is below the temperature here. A tap on the clock shows the information about the "
      "display; otherwise a tap does the same as on the larger ones."),
    FIG("weather_small", width=190, side=True, cap="The weather page on the display with 480 × 320 pixels"),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Settings”; only on displays with the weather "
      "sky:"),
    TAB(["Field", "Meaning"], [
         ["Animate the weather sky",
          "“On” from the factory. With “off” the sky still shows the weather of the moment, but stands "
          "still."],
         ["Speed of the animation",
          "How fast everything moves: 25 to 200 percent, 100 is normal."]],
        [144.3, 337.6]),
    P("Who crosses the sky, and how often, is set in the section “Guests in the sky” (chapter {guests})."),
    H3("Where the data come from"),
    P("Weather, forecast, wind and the times of sun and moon come from OpenWeather, every ten minutes – "
      "OpenWeather does not renew them more often anyway. The display needs a key for it (chapter "
      "{owkey}). The values under <b>Inside</b> are measured by the connected sensor. The weather page "
      "cannot be switched off."),

    # --------------------------------------------------------------------------------------------
    H2("inbox", "Inside: indoor climate and airing", page=True),
    P("<b>Inside</b> shows what the connected sensor measures in the room: beside the word the humidity "
      "with two blue drops before it, below them the temperature. A small <b>window</b> appears to the "
      "right of the humidity when airing is advised; a tap on this area then shows the details. How the values have developed over hours, days and a year is shown on the page Indoor "
      "climate (chapter {climate}). Without a sensor both show dashes; how to connect "
      "one is described in chapter {sensor}."),
    H3("Displays with a CO2 sensor"),
    P("With an SCD4x connected instead of a BME280 (chapter {sensor}) the display measures CO2 as well. "
      "It then also shows how stale the air in the "
      "room is: people breathe out CO2, and the higher the value rises, the sooner concentration and "
      "well-being suffer. It is measured in ppm (parts per million); fresh outdoor air has a little "
      "over 400 ppm."),
    FIG("inside", width=190, side=True, cap="Inside with a CO2 sensor: the humidity at the top, the CO2 value at the bottom right. The "
        "window advises airing, in amber here because the CO2 value is raised."),
    TAB(["Colour", "CO2 value", "Meaning"], [
         ["Green",
          "below 1000 ppm",
          "Good air."],
         ["Amber",
          "1000 to 2000 ppm",
          "Raised – air the room when convenient. The advice reads “Air out, CO2” with the duration; "
          "the window on the weather page is amber."],
         ["Red",
          "from 2000 ppm",
          "High – air the room now. The advice reads “Air out! CO2 high” with the duration; the "
          "window is red."]],
        [67.3, 125, 289.6]),
    H3("Airing advice"),
    P("The display advises airing when the air in the room is stale (on devices with a CO2 sensor, "
      "see above) or when the room is too humid and the air outside is drier. The weather page then "
      "shows a small <b>window</b> beside <b>Inside</b>; its colour gives the reason. When there is "
      "nothing to do, the spot stays empty."),
    P("The full advice with the suggested duration is on the Indoor climate page (chapter {climate}),"
      " on the status page and in Home Assistant – and in the details that a tap on Inside opens "
      "(below):"),
    TAB(["Advice", "Meaning", "Window"], [
         ["Air out! CO2 high · 5 min",
          "CO2 above the “high” limit (see above)",
          "red"],
         ["Air out, CO2 · 10 min",
          "CO2 above the “raised” limit",
          "amber"],
         ["Airing dries · 15 min",
          "room above 60 % relative humidity, and the air outside is clearly drier",
          "green"],
         ["Airing humidifies",
          "room above 60 %, but outside is wetter still – better air later",
          "–"],
         ["Air briefly: dry",
          "room below 35 %; airing would dry it out further",
          "–"],
         ["No need to air",
          "none of the above",
          "–"]],
        [150.3, 272, 59.6]),
    P("The <b>duration</b> follows the outdoor temperature, as in the usual advice on short, "
      "wide-open airing: below 0 °C 5 minutes, up to 10 °C 10 minutes, up to 15 °C 15, up to 20 °C 20"
      " and above that 25 minutes. The colder it is outside, the faster the air in the room is "
      "exchanged."),
    P("For <b>humidity</b> the display compares how much water the air indoors and outdoors actually "
      "contains (absolute humidity in g/m³). Differences below 0.5 g/m³ do not count. Between 35 and "
      "60 % relative humidity the room counts as fine: the display then reports no need, even when "
      "the air outside is drier – in winter it almost always is. CO2 comes first: when it is raised, "
      "the display advises airing whatever the humidity."),
    BOX("Good to know",
        "The advice applies to the room the display is in. After a shower or cooking, a short airing "
        "of bathroom and kitchen is worthwhile even when the display reports no need."),
    H3("The details"),
    P("While the window shows beside <b>Inside</b>, a tap on this area opens the details. They stay open "
      "until you tap again – even if you swipe to another page in between – and refresh every ten "
      "seconds."),
    FIG("vent", width=300, cap="The airing details with a raised CO2 value"),
    LEG([
        "The advice with its duration, in the colour of the window. While airing is under way it says"
        " “Window open”.",
        "Indoors and outdoors side by side: temperature, relative and absolute humidity, dew point "
        "and – on devices with a CO2 sensor – the CO2 value in the colour of its range. For outdoors "
        "it shows the usual value of outside air, about 420 ppm. A relative humidity above 60 % or "
        "below 35 % is amber.",
        "The last three hours: the CO2 value with its two limits when it decides the advice, "
        "otherwise the absolute humidity indoors (yellow) and outdoors (blue). A blue dotted line "
        "marks when airing began.",
        "Why airing is advised and how – or, while airing is under way, the airing progress (see "
        "below).",
        "When the room was last aired and for how long, otherwise the two CO2 limits. On the right, "
        "what the next tap does: it closes the details."]),
    H3("Airing progress"),
    P("The display notices by itself when a window is opened: when the CO2 value drops clearly – by "
      "at least 100 ppm below the highest value of the last ten minutes – and keeps falling, the "
      "airing progress begins. Devices without a CO2 sensor recognise airing by the temperature "
      "falling by 0.7 °C. When the CO2 value rises 40 ppm above its lowest point again, or the "
      "temperature recovers, the window counts as closed. While airing is under way, the table is "
      "followed by three lines such as:"),
    LINES("<b>Airing for 6 min, 10 min recommended</b><br/><b>CO2 1340 to 760 ppm · 21.8 to 20.1 "
          "°C</b><br/><b>About 3 min more until CO2 is below 600 ppm</b>"),
    P("The display estimates the time left from the way the CO2 value has fallen so far, once airing "
      "has run for about two minutes. Then, in green, comes “The air is good again – close the "
      "window” when the value is 400 ppm below the “raised” limit (below 600 ppm with the default, "
      "but never lower than 550 ppm), or “Recommended time reached – close the window” when the time "
      "is up and the CO2 value is below the “raised” limit. If the room has become 3 °C colder "
      "meanwhile, the display advises in amber: “The room is cooling down – close the window”."),
    BOX("About the detection",
        "The display infers airing from its readings – it has no window contact. It reliably "
        "recognises a wide open window, a tilted one often not, because the values then fall only "
        "slowly. When someone leaves the room, the CO2 value also falls only slowly; that does not "
        "count as airing."),
    H3("Settings"),
    P("On displays with a CO2 sensor the status page (chapter {status}) has the section “CO2 sensor”:"),
    FIG("p33_2", width=390),
    TAB(["Field", "Meaning"], [
         ["Limit “raised”, Limit “high”",
          "From which CO2 value the display turns amber and from which it turns red. Defaults: 1000 "
          "and 2000 ppm."],
         ["Altitude above sea level",
          "The altitude of where you live in metres. The sensor needs it to measure correctly; at "
          "higher altitudes it would otherwise read too low."],
         ["Temperature offset",
          "Compensates for the sensor's own heat. If the display reads higher than a thermometer next"
          " to it, raise the value by the difference."]],
        [144.3, 337.6]),
    H3("Where the data come from"),
    P("All values under Inside are measured by the connected sensor. Only the outdoor values that "
      "the airing advice compares with come from the internet: from OpenWeather, every ten minutes."),

    # --------------------------------------------------------------------------------------------
    H2("outbox", "Outside: rain and frost", page=True),
    P("Below the outdoor temperature the weather page says what is coming: with an <b>umbrella</b>, whether "
      "and when it rains or snows in the next twelve hours, and beside it what the <b>night</b> brings: "
      "frost, frosted windscreens or slippery roads. If it stays dry and free of frost, the line is "
      "empty. The display works both out from the weather forecast it fetches every ten minutes anyway."),
    FIG("outside", width=481.9, cap="Outside in four kinds of weather (made-up values)"),
    P("The <b>shape</b> tells what it is about, the <b>colour</b> what to do: <b>green</b> means "
      "nothing, <b>yellow</b> plan for it, <b>orange</b> watch out, <b>red</b> danger. <b>Blue</b> "
      "just tells you how things are."),
    H3("Do I need an umbrella?"),
    TAB(["", "Meaning", "Appears when …", "Text beside it"], [
         [IMG("p27_2", 30.0, 30.0),
          "Take an umbrella",
          "it is dry now and the rain begins in one to twelve hours",
          "“Rain from” with the start"],
         [IMG("p27_3", 30.0, 30.0),
          "Rain any moment",
          "the rain begins within the next hour",
          "“Rain from” with the start to the minute"],
         [IMG("p27_4", 30.0, 30.0),
          "It is raining",
          "it is raining or snowing now",
          "“Rain until” with the end; without a time it lasts for more than twelve hours"],
         [IMG("p27_5", 30.0, 30.0),
          "Thunderstorm",
          "a thunderstorm is forecast within the next six hours – even if it is raining already",
          "“Storm from” with the start; once it is here, “Storm until”"],
         [IMG("p27_1", 30.0, 30.0),
          "No umbrella needed",
          "it stays dry for at least twelve hours",
          "only in the window with the next 24 hours; on the weather page the spot stays empty"]],
        [42.3, 108, 172, 159.6], valign="MIDDLE"),
    P("Instead of “Rain” it says “Snow” or “Sleet” when it begins with that. If there is not enough room "
      "beside a frost symbol, the word is left out, as in “until 04:00”."),
    P("An hour counts as <b>wet</b> when at least 0.2 mm of precipitation are forecast with a "
      "probability of at least 30 %. For the next hour the forecast minute by minute applies, as on "
      "the rain radar page (chapter {radar}); a break of less than ten minutes does not end a shower."),
    BOX("Good to know",
        "No umbrella on the weather page means: it stays dry for at least twelve hours. Only shortly "
        "after switching on can it be missing because no forecast has been loaded yet."),
    H3("What does the night bring?"),
    P("This symbol stands to the right of the umbrella or, if it stays dry, in its place. It appears only "
      "when needed, and only from 15:00 until 10:00 the next morning. The number beside it is the lowest "
      "temperature until 10:00."),
    TAB(["", "Meaning", "Appears when …"], [
         [IMG("p28_1", 30.0, 30.0),
          "Frost",
          "it cools down to 0 °C or below but windscreens probably stay clear. Protect delicate "
          "plants and the outdoor tap."],
         [IMG("p28_2", 30.0, 30.0),
          "Scrape the windscreen",
          "windscreens frost over in a clear, calm night. That happens even while the air is still a "
          "few degrees above zero."],
         [IMG("p28_3", 30.0, 30.0),
          "Slippery roads possible",
          "rain or snow falls at 1 °C or below, or when it freezes within six hours after rain or "
          "snow."],
         [IMG("p28_4", 30.0, 30.0),
          "Freezing rain",
          "freezing rain is forecast. Paths and roads then turn into sheer ice within minutes."]],
        [42.3, 118, 321.6], valign="MIDDLE"),
    P("If more than one applies, the more important one appears: first the red triangle, then the "
      "orange one, the car, and last the snow crystal. Between 10:00 and 15:00 only the two triangles"
      " appear, for the hours until 20:00."),
    P("<b>Windscreens</b> radiate heat under a clear sky and get colder than the air, by up to 5 °C. "
      "Clouds and wind reduce the difference; from wind force 5, or in sunshine, it is zero. The "
      "display expects hoar frost when the glass cools down to 0 °C or below and falls below the dew "
      "point."),
    WARN("No triangle is no all-clear",
        "Checked against the weather of Hamburg from 2011 to 2022, there really was hoar frost in "
        "almost three out of four nights with the car symbol. Glaze is harder to foresee: the "
        "triangle would have announced only about every third day with glaze. So keep an eye on the "
        "weather warnings (chapter {radar}) and on the road itself."),
    H3("The next 24 hours"),
    P("A tap on <b>Outside</b> opens a window that puts the two symbols into words and shows the next 24"
      " hours as a chart. Another tap closes it; after a minute, or when you change the page, it "
      "closes by itself. Its frame has the colour of the more important of the two symbols."),
    FIG("outlook", width=448, cap="The window on a winter evening: it stays dry, but windscreens are frosted in the morning "
        "(made-up values)"),
    LEG([
        "The <b>umbrella</b> in words, for example “from 17:00”, “now, until 19:00” or “dry until "
        "tomorrow 16:00”. In front of it stands “Sleet”, “Snow” or “Storm” instead of “Rain”, "
        "depending on what it begins with.",
        "The <b>night</b> in words: the lowest temperature and its time, or from when roads may be "
        "slippery. Before 15:00 it says “outlook from 15:00 on”; if roads may be slippery during the "
        "day already, the row is called “Roads”.",
        "A note: what lies behind it, or what to do.",
        "The <b>temperature</b> as a line, yellow above 0 °C, pale blue below, with the highest and "
        "the lowest value. The dashed line is 0 °C; it is missing when the temperature stays far from"
        " it. The night is shaded dark blue.",
        "Blue bars: the <b>precipitation</b> in each hour.",
        "The strip: green for dry hours, blue for wet ones. Below it are the times.",
        "The precipitation of all 24 hours; on the right, what the next tap does."]),
    FIGS(("outlook_day", 234, "Early in the afternoon: rain from 17:00 to 20:00; the outlook for the night follows at "
            "15:00"),
         ("outlook_ice", 234, "On a winter evening with rain: roads may be slippery from 19:00")),

    # --------------------------------------------------------------------------------------------
    H2("aurora", "Aurora", page=True),
    P("During strong space weather, auroras can be seen in northern Germany too – low on the northern"
      " horizon, often only as a greenish or reddish glow. The display follows the forecast of the Kp"
      " index issued by the Space Weather Prediction Center of the US weather agency NOAA. When a Kp "
      "value of 5 or more is expected for the coming night, an aurora symbol appears on the weather "
      "page in the last column, to the right of the word <b>Moon</b> – or <b>Sun</b>. Otherwise the spot "
      "stays empty."),
    FIG("moon", width=100, side=True, cap="The last column of the weather page with the star for the star map (left, chapter "
        "{stars}) and the aurora symbol (right)"),
    TAB(["Symbol", "Meaning"], [
         ["green to violet, tall curtains",
          "Kp 6 or more at night: good chances"],
         ["turquoise, lower curtains",
          "Kp 5: an aurora is possible"],
         ["with a grey cloud in front",
          "75 % or more of the sky is covered – the aurora will probably be hidden."],
         ["no symbol",
          "Kp below 5: not expected in northern Germany"]],
        [170.3, 311.6]),
    P("The <b>night</b> is the hours in which the sun is more than 12° below the horizon. What counts"
      " is the highest Kp value forecast for that time, and for the clouds the average of the weather"
      " forecast over the night. Once it is dark, the current cloud cover counts."),
    H3("The details"),
    P("While the symbol shows, a tap on the right half of the column opens the details; another tap"
      " closes them. They also close by themselves after a minute or when you change the page."),
    FIG("aurora", width=360, cap="The aurora details with good chances tonight"),
    LEG([
        "The outlook for the night – or, once it is dark, for now and tonight: good chances, possible"
        " or not expected.",
        "Kp now: the current value, from Kp 5 with the level on NOAA's scale for geomagnetic storms "
        "(G1 to G5), and in brackets whether it is observed, estimated or predicted.",
        "Kp tonight: the highest value forecast for the dark hours, with its three-hour window.",
        "Dark: from when to when it is dark enough; once it is dark, “now until …”.",
        "Clouds: now and on average over the night, from the weather forecast.",
        "The Kp curve from 12 hours back to 48 hours ahead in three-hour steps. Filled bars are "
        "observed or estimated, hollow ones predicted; green from Kp 6, turquoise from Kp 5. The dark"
        " blue areas are the nights, the white line is now, the dashed lines are at Kp 5 and 6.",
        "Footer: when the forecast was loaded. On the right, what the next tap does."]),
    P("The display fetches the forecast every 15 minutes. Home Assistant (chapter {mqtt}) shows the "
      "Kp index now and tonight, the outlook as text and the switch “Aurora possible”. It is on when "
      "it is dark, the Kp value now is 5 or more and less than 75 % of the sky is covered – a good "
      "trigger for a notification on your phone."),
    BOX("Where and when to look",
        "Best from a dark spot with a clear view north, away from street lights. Auroras often come "
        "in bursts of a few minutes; smartphone cameras usually show them more clearly than the eye. "
        "The Kp index is a forecast: even with high values the sky sometimes stays empty."),

    # --------------------------------------------------------------------------------------------
    H2("stars", "Star map", page=True),
    P("In the last column of the weather page there is always a small star beside the word <b>Moon</b> – or "
      "<b>Sun</b> – (figure in chapter {aurora}). A tap on the column opens the star map: the whole sky "
      "above your location as it looks right now – with stars, constellations, planets, moon, sun and "
      "satellites. When the moon stands on the arc at night, a tap on it does the same. While the aurora "
      "symbol shows, the right half of the column opens the aurora details; tap the left half then."),
    FIG("p22_1", cap="The star map early in the morning, with the ISS selected"),
    LEG([
        "Title, the time of the map and down to which brightness stars are shown (see below).",
        "Planets: the moon and the planets above the horizon, each in its colour on the map.",
        "The map: the edge is the horizon, the centre the point straight above you; the dotted "
        "circles are 30° and 60° high. North is at the top and – because you look up – east on the "
        "left. Stars are drawn in their colour, constellations as lines, planets with a ring, the "
        "moon with its phase, the sun with rays. The colour of the sky follows the twilight.",
        "The selection: a yellow circle round the object you tapped. Satellites are diamonds; the "
        "dotted line shows their path over the next ten minutes.",
        "Satellites above the horizon, the sunlit ones first, then by altitude; the number in "
        "brackets counts all of them. If not all fit, the last line says, for example, “+3 more”.",
        "ISS visible: the next passes on which the space station can be seen, with the time and the "
        "greatest altitude. More about them on the next page.",
        "The selected object: name, altitude above the horizon and direction, plus the brightness of "
        "a planet, the lit part of the moon, or a satellite's distance and whether it can be seen.",
        "The diamonds: white satellites are lit by the sun and visible in a dark sky, grey ones are "
        "in the earth's shadow. In daytime all are light blue.",
        "The X closes the star map and returns to the weather page."]),
    P("A <b>tap</b> on a symbol on the map or on a name in one of the two lists selects the object; a"
      " tap elsewhere clears the selection. The map redraws every ten seconds so that the satellites "
      "move on. It closes by itself after ten minutes or when you change the page."),
    P("Which satellites are shown – by default the ISS, the Chinese space station Tiangong and the "
      "Hubble telescope – is set on the status page (see below). The orbit data come from CelesTrak "
      "once a day; the display computes the positions itself."),
    H3("When the ISS can be seen"),
    P("If the ISS is among the chosen satellites, its next passes are listed on the right under “ISS "
      "visible”: by day, the time at which it appears and how high it gets at most. Depending on the "
      "display, three or four fit in the list."),
    P("Only what can be seen with the naked eye is listed: the sky is dark, the station is lit by the"
      " sun, and it stands 10° or higher for at least a minute. Most of its six or so passes a day "
      "drop out for that reason; sometimes several days go by without a single one. The display looks"
      " ten days ahead."),
    P("A <b>tap</b> on a pass opens the preview. The map then shows the sky as it will look at that "
      "time:"),
    FIG("p23_1", cap="Preview of a pass the next morning"),
    LEG([
        "“Preview” with weekday and time in yellow: the map is for the moment at which the ISS is "
        "seen highest, not for now.",
        "The path of the ISS: golden while it can be seen, dotted grey while it flies in the earth's "
        "shadow. The white dots mark full minutes, the arrow the direction of flight; the times give "
        "the beginning, the highest point and the end.",
        "The chosen pass is highlighted in yellow. Passes of 40° and more are white, lower ones "
        "bluish.",
        "Where to look: for how long and from when to when the ISS can be seen, then direction and "
        "altitude when it appears (at), at the highest point (max) and when it disappears (to)."]),
    P("Another tap on the same pass, or a tap anywhere else, returns to the present sky; a tap on "
      "another pass shows that one."),
    BOX("About the times",
        "The display computes the passes anew every day from fresh orbit data. The further ahead a "
        "pass is, the more likely it is to shift, because the orbit of the ISS is raised from time to"
        " time. So have another look on the day itself."),
    BOX("Watching satellites",
        "Satellites can only be seen when the sky is already dark but they still catch sunlight – "
        "mostly in the first two hours after sunset and before sunrise. The ISS is then brighter than"
        " any star and crosses the sky in a few minutes. If a satellite vanishes in mid-sky, it has "
        "entered the earth's shadow."),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Settings”:"),
    TAB(["Field", "Meaning"], [
         ["Star map: stars down to magnitude",
          "Down to which brightness the star map (see above) shows stars, in magnitudes from 1 to "
          "5.5: the larger the number, the fainter the stars added. Default: 4, about as many as you "
          "see in a town sky."],
         ["Satellites",
          "Which satellites the star map shows: none, only the ISS, ISS, Tiangong and Hubble "
          "(default), or the brightest 160 or so. Without the ISS, its passes are not listed either "
          "(see above)."],
         ["More satellites",
          "Up to eight additional satellites by their NORAD catalogue number, separated by commas – "
          "for example 25544 for the ISS. The numbers can be found on celestrak.org, for instance."]],
        [144.3, 337.6]),
    H3("Where the data come from"),
    P("The orbits of the satellites come from CelesTrak once a day; from them the display works out "
      "their positions and the passes of the ISS. Stars, constellations, planets, moon and sun it "
      "computes entirely by itself (star catalogue: Yale Bright Star Catalogue, constellation lines: "
      "d3-celestial). While the orbits are missing, the map says “waiting for orbit data”; the "
      "display tries again after two hours."),

    # --------------------------------------------------------------------------------------------
    H2("info", "System information", page=True),
    P("A tap on the <b>arc</b> of the weather page – on the smallest display on the clock – opens a window "
      "with information about the display itself: for which place it shows data, which firmware it runs, "
      "how it can be reached in the network and how recent its data are. The address of the location is at "
      "the top in the middle (chapter {location}); a long one is cut off with “...”. The values follow "
      "every second. Another tap closes the window; after a minute, or when you change the page, it closes "
      "by itself."),
    FIG("info", width=400, cap="The window on the 7-inch display by Waveshare (made-up values)"),
    LEG([
        "The <b>firmware</b>: its version number and, in brackets, the exact state of the program; a "
        "“+” behind it means that something has been changed since. Below it, when it was built and "
        "for which device: the processor and the model of the display.",
        "The <b>clock</b> of the processor (CPU) and of the two memory chips, flash and PSRAM.",
        "The free <b>memory</b>, for the RAM also its lowest value since the start, and the "
        "temperature of the <b>chip</b> now and at the start.",
        "The <b>network</b>: name and signal strength of the WiFi. The closer the value is to zero, "
        "the better: green goes down to −70 dBm, orange to −80 dBm, below that it is red. In a "
        "browser the IP address and the mDNS name lead to the status page (chapter {status}). MQTT is"
        " the connection to Home Assistant (chapter {mqtt}).",
        "The <b>uptime</b> since the last start. Only the 7-inch display 7C by Waveshare and the "
        "CrowPanel with ESP32-S3 have the PSRAM test below it: it checks its memory all the time, and"
        " the number of errors should be zero.",
        "The <b>last update</b> of the data from each source. Green is recent; orange means that at "
        "least two fetches in a row have failed. “--:--” means nothing loaded yet, “off” switched off"
        " (chapter {pagesel}).",
        "The <b>QR code</b> opens the status page on a smartphone that is on the same WiFi."]),
    BOX("If the uptime is shorter than expected",
        "Then the display has restarted by itself. The log on the status page (chapter {settings}) "
        "gives the reason at its very beginning, after “reset reason”: “brownout” points to a power "
        "adapter or USB cable that is too weak, “PANIC” and “watchdog” to a fault. Once is no reason "
        "to worry. Look soon: when the log is full, its oldest lines are dropped."),

    # --------------------------------------------------------------------------------------------
    H2("nina", "Official warnings", page=True),
    P("When there is a civil protection warning for your location – of smoke, contaminated drinking "
      "water, a bomb disposal or a flood, for instance – a <b>red band</b> appears across the top of the "
      "weather page. If the display is showing another page, it changes there. These "
      "are the messages of the German warning app NINA. Weather warnings are not among them; they are"
      " on the Rain radar page (chapter {radar})."),
    FIG("warning", width=481.9, cap="The red band on the weather page and the window a tap on it opens (made-up example)"),
    LEG([
        "The band with the most severe warning. A number at the right edge, such as “+2”, means: "
        "there are two more.",
        "The level: Hazard information, Danger, Severe danger or Extreme danger. On the right the "
        "page, if the text fills several.",
        "What the warning is about; below it who issued it, when and, if given, until when it is "
        "valid.",
        "The area concerned and how far away it is – or that the display is in it.",
        "The whole text and what to do. <b>Swiping up</b> reads on, swiping down goes back.",
        "A <b>tap</b> anywhere in the window closes it and settles the warning: the band disappears "
        "or shows the next one. Without a touch the window closes by itself after five minutes; the "
        "warning then does not count as settled, and the band stays."]),
    P("The band also disappears by itself as soon as the warning is lifted or has expired. A warning "
      "that has been settled stays away, even after a restart; if it is updated, it appears as a new "
      "one. What concerns your location or is at most five kilometres away is shown. The texts are "
      "issued in German; parts that also come in English are shown in English. On the status page all"
      " warnings in force are at the very top, the settled ones too; they can also be switched off "
      "there (see below)."),
    WARN("No substitute for other warnings",
        "The display asks every three minutes and needs power, WiFi and the internet for it. Do not "
        "rely on it alone: pay attention to sirens, the radio, warnings on your phone and "
        "announcements."),
    BOX("What is sent",
        "The display asks for all warnings for your county and the counties close by. Whether one "
        "concerns you it works out by itself. Only to find the counties, the German mapping agency "
        "BKG learns your location once, rounded to about one kilometre."),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Pages and warnings”:"),
    TAB(["Field", "Meaning"], [
         ["Civil protection warnings (NINA)",
          "Switches the official warnings (see above) on or off. When they are off, the display does "
          "not ask for them."],
         ["Light a dark display",
          "Which warnings may switch the backlight on when it is off: none, only severe ones – that "
          "is “Severe danger” and “Extreme danger” – or every one. Default: only severe ones."],
         ["Warnings",
          "How many warnings are in force, for which counties the display asks and when it last did."]],
        [144.3, 337.6]),
    P("How a severe warning breaks through night mode is described in chapter {night}."),

    # --------------------------------------------------------------------------------------------
    H2("guests", "Guests in the sky"),
    P("Now and then a guest crosses the sky behind the arc of the day: gulls, a hot-air balloon, a ship on the "
      "Elbe, at night an owl or a dragon. Who comes depends on the weather, the time of day and the season. "
      "There is only ever one at a time, and after a break of some minutes another."),
    FIG("guests", width=481.9, cap="Nine of the 51 guests (made-up values)"),
    P("There are guests on all displays with the weather sky (chapter {wx}), as long as the weather page is shown "
      "and the sky moves. These come with the display:"),
    TAB(["When", "Who"], [
         ["By day, all year",
          "Gulls, dog at the tree, cat and mouse; up to wind force 6 squirrel and badger with a propeller hat, up to "
          "wind force 8 the Airbus Beluga. From 5 °C and up to wind force 7 a gull steals a fish roll."],
         ["Day and night",
          "Ship on the Elbe; up to wind force 7 a helicopter; with a clear or partly cloudy sky an airliner. At night "
          "you mostly see their lights."],
         ["By day, depending on the season",
          "Buzzard (March to September), glider and hot-air balloon (from April, the balloon in the morning until 10:00 "
          "and from 17:30 in light wind), swifts (1 May to 5 August), a kite on its string (September to November at wind "
          "force 4 to 5), stork with a bundle (1 March to 20 August, up to wind force 6), duck family (April to July), geese "
          "(when they migrate in spring and autumn)"],
         ["From 30 °C",
          "Camel caravan, flamingo swim ring and ice cream on a parachute, by day up to wind force 5"],
         ["At night",
          "Owl, fire-breathing dragon, bats (April to October, from 7 °C), shooting stars (with a clear sky, especially "
          "many around 12 August and 14 December), with an overcast sky a raccoon at the dustbin, very rarely a UFO. "
          "From 23:00 to 4:00 sheep to count jump over a fence in dry weather."],
         ["On a clear night, as in the real sky",
          "The planets stand where they really are; now and then their names appear. The space station ISS passes when it "
          "can be seen doing so outside (chapter {stars}). Northern lights appear when the forecast considers them possible "
          "(chapter {aurora})."],
         ["In rain",
          "By day up to wind force 6 a child in a yellow raincoat (from 4 °C) and a frog under a leaf (March to October, from "
          "8 °C), at night a hedgehog with a lantern (April to November, up to wind force 6), from wind force 6 an umbrella. "
          "From 2 mm per hour a submarine and a dolphin with her calf come, up to wind force 7, from 8 mm Noah's Ark, up to wind "
          "force 8, all by day and night. "
          "Gulls, ducks, ship and helicopter come in rain too."],
         ["In snow and frost",
          "Snow plough and a snowman who runs after his hat, when it snows; an ice skater by day in dry weather at -2 °C or "
          "less, up to wind force 6; a polar bear ice fishing on a dry night at -5 °C or less, up to wind force 6"],
         ["In fog",
          "A ghost ship, by day also a stag. The thicker the fog, the paler they are."],
         ["In a gale",
          "Laundry on the line, by day from wind force 7 in dry weather; from wind force 9 a cow, in rain and at night too"],
         ["On special days",
          "Easter bunny (Easter Saturday to Easter Monday), sheep in woolly jumpers (4 to 20 June, by day up to 12 °C), witch (31 October from 17:00), Santa's sleigh (24 December "
          "from 17:00), fireworks (New Year's Eve from 18:00 to 2:00, without a break at midnight)"]],
        [144.3, 337.6]),
    P("In a thunderstorm the sky stays empty; only the fireworks come in any weather."),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Guests in the sky”. Everything takes effect at once, without "
      "“Save”:"),
    FIG("guest_card", width=481.9, cap="The section “Guests in the sky” on an afternoon in May (a selection). Below each name it says "
        "whether the guest can come now, or what it lacks."),
    TAB(["Field", "Meaning"], [
         ["How often one comes",
          "“rarely” every 8 to 15 minutes, “normal” every 3 to 5 (from the factory), “often” every 1 to 2. With “off” none "
          "comes, and at night the planets are missing too."],
         ["Tick before the name",
          "Without the tick this guest no longer comes."],
         ["Show",
          "Brings the guest to the weather page at once, even if it would not come in this weather."],
         ["File",
          "Saves the guest's file on your device, to look at or as a template. The four marked “Firmware” have none."],
         ["Delete",
          "Removes a guest of your own. Those that come with the display can only be switched off."],
         ["Load guests",
          "Adds guests of your own (see below)."]],
        [144.3, 337.6]),
    H3("Your own guests"),
    P("A guest is a small text file ending in <b>.json</b>. More can be loaded at any time: choose a file, also several or "
      "a zip, and click “Load guests”. The display checks each file and adds it without a restart. If something is wrong, "
      "it names the place and the reason. There is room for 32 guests of your own with 160 kB together; they are kept when "
      "you install new firmware or pictures later."),
    P("How to draw and move a guest yourself is described in appendix {guestdev}, with a reference and six complete "
      "examples. Section {gdstart} also names the editor to download, with which you can see a guest on the PC before "
      "loading it."),
    H3("Where the data come from"),
    P("The guests follow the weather shown on the weather page, and the clock. For the ISS, the planets and the northern "
      "lights the display uses the data of the star map and of the aurora outlook (chapters {stars} and {aurora}). Nothing "
      "extra is fetched for them."),

    # ============================================================================================
    H1("pages", "The other six pages"),

    # --------------------------------------------------------------------------------------------
    H2("radar", "Rain radar"),
    P("The map shows precipitation around your location as a short film: from the current picture in "
      "five-minute steps into the future. At the end the film pauses briefly and starts again. New "
      "radar pictures arrive every five minutes; the film keeps running meanwhile. How far it reaches"
      " depends on the model of the display (table with the settings below)."),
    FIG("p11_1"),
    LEG([
        "Crosshair: your location, always in the middle of the map",
        "Precipitation as coloured areas – the stronger the colour, the heavier the rain or snow",
        "Warning bar: official weather warning with the end of its validity. Tapping shows the "
        "details. Without a warning there is no bar.",
        "Rain announcement for your location in the next hour: “in 23 min”, “rain now” or “no rain”",
        "Minute bar: rain intensity minute by minute for the next hour; fine lines divide it into "
        "quarter hours. Light blue = light, blue = moderate, yellow = heavy, red = very heavy. The "
        "bar moves on every minute, so between two downloads it gets a little shorter on the right. A"
        " white pointer marks the time of the radar picture being shown; it moves to the right with "
        "the film. If the picture lies outside the next hour – like the measured picture, which is a "
        "few minutes old – a small arrow at the left or right end points that way.",
        "Footer: time of the picture shown, followed by “now” or, for forecast pictures, how far "
        "ahead (“+30 min”), the number of the picture in the film and the size of the map. The value "
        "in ms on the far right is technical and of no importance for operation."]),
    FIGS(("p11_2", None, "Paused: a tap on the map, the footer says “paused”."),
         ("p11_3", None, "A tap on the warning bar shows the warning in detail."),
         ("p11_4", None, "“stale” top left: the pictures are out of date (see text).")),
    P("While the first picture loads, the screen says “Loading rain radar...”. If an orange line "
      "beginning with “stale” appears at the top, the display could not load new pictures and shows "
      "the last ones for now. It tries again every minute; the line disappears by itself as soon as "
      "pictures arrive again."),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Settings”:"),
    TAB(["Field", "Meaning"], [
         ["Radar scale",
          "Metres per pixel of the radar map. A smaller value zooms in, a larger one shows more of "
          "the surroundings. Default: 300."],
         ["Time step, Span",
          "The interval between radar pictures and how far into the future the film reaches. Default:"
          " 5 and 60 minutes, less on some displays (see below)."],
         ["Frame time, End pause",
          "Speed of the radar film: how long each picture stays and how long the film pauses at the "
          "end."]],
        [144.3, 337.6]),
    P("The number of radar pictures the display can store limits the span. This is how far the film "
      "reaches at most, with a picture every five minutes; a larger time step makes it longer, but "
      "not beyond the two hours that the weather service forecasts:"),
    TAB(["Display", "Span"], [
         ["480 × 320 pixels",
          "2 hours"],
         ["800 × 480 pixels, 7 inch (Waveshare 7C)",
          "2 hours"],
         ["1024 × 600 pixels, 7 and 9 inch (Elecrow CrowPanel with ESP32-P4)",
          "60 minutes"],
         ["800 × 480 pixels, 5 inch, and 7 inch (Waveshare without “C”)",
          "25 minutes"],
         ["800 × 480 pixels, 7 inch (Elecrow CrowPanel with ESP32-S3)",
          "20 minutes"],
         ["1024 × 600 pixels, 5 inch",
          "5 minutes"]],
        [337.6, 144.3]),
    H3("Where the data come from"),
    P("The radar pictures come from the German Weather Service (DWD), every five minutes. The rain "
      "forecast for the next hour and the weather warnings come with the weather data from "
      "OpenWeather, every ten minutes."),
    BOX("Weather warnings",
        "The weather warnings belong to the Rain radar page. If that is switched off, the display "
        "does not show them any more; they remain visible on the status page and in Home Assistant."),

    # --------------------------------------------------------------------------------------------
    H2("hourly", "Hourly", page=True),
    P("The next 24 hours – after a tap the next 48 hours. The times are below the curves."),
    FIG("p13_1"),
    LEG([
        "Temperature as a yellow line; the dot on the left is “now”, the numbers on the left edge are"
        " °C",
        "Dark blue background: the night between sunset and sunrise",
        "Blue bars: precipitation per hour in millimetres",
        "Thin grey line: the probability of rain",
        "Summary of the period shown: lowest / highest temperature, highest probability of rain, "
        "total precipitation and UV index; below it sunrise / sunset"]),
    FIG("p13_2", cap="After a tap: the next 48 hours with two nights"),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Settings”:"),
    TAB(["Field", "Meaning"], [
         ["Smooth hourly curve",
          "How smoothly the curves on the Hourly page are drawn. At 0 they pass exactly through every"
          " hourly value; higher numbers up to 6 smooth out the ups and downs more and more. The "
          "figures under the curves are not affected."]],
        [144.3, 337.6]),
    H3("Where the data come from"),
    P("The values come with the weather forecast from OpenWeather that the display fetches every ten "
      "minutes anyway; the page needs no fetch of its own."),

    # --------------------------------------------------------------------------------------------
    H2("elbe", "Water level", page=True),
    P("The page shows the water level of the Elbe at the Hamburg St. Pauli tide gauge: measured over "
      "the last hours and forecast for the next two and a half days by the Federal Maritime and "
      "Hydrographic Agency (BSH). All heights are metres above NHN (German standard height zero), the"
      " way Hamburg quotes them. It sits to the right of the Hourly page; as the row is a ring, it is"
      " also two swipes to the right from the weather page."),
    FIG("p19_1", cap="The Water level page with a storm surge in the forecast"),
    LEG([
        "Header: name of the gauge; on the right, when the BSH ran the forecast.",
        "“Now”: the latest measurement with the trend over the last half hour (rising, falling, "
        "slack). On the right the outlook for the coming high waters: no storm surge, raised high "
        "water (1 m or more above mean high water), storm surge, severe or very severe storm surge.",
        "The next three high (HW) and low waters (LW) with time and height. A high water 1 m or more "
        "above mean high water is yellow, from 1.5 m amber, from 2.5 m red.",
        "The curve: yellow measured, light blue forecast, the white line is now. Dashed: mean high "
        "water (MHW) and the storm-surge line 1.5 m above it – +3.65 m NHN at St. Pauli – and, when "
        "the forecast goes higher, the line for a severe surge. Vertical lines every six hours, with "
        "the weekday at midnight.",
        "Footer: the data source. When the BSH has issued an official warning for the area, it is "
        "shown here in colour, for example “BSH: Sturmflut”. On the right, what the next tap does."]),
    P("A <b>tap</b> changes between the next two days (12 hours back, 48 ahead) and everything the "
      "forecast holds (about 21 hours back and 63 ahead). The display fetches the data every 15 "
      "minutes. Which gauge is shown can be set on the status page (see below)."),
    BOX("About the storm-surge classes",
        "At the North Sea the BSH calls it a storm surge when a high water runs 1.5 m above mean high"
        " water, a severe one from 2.5 m and a very severe one from 3.5 m. The display classifies the"
        " highest high water of the BSH model forecast this way; if the BSH's official warning is "
        "higher, that one counts. In an emergency the warnings of the BSH, Hamburg's storm-surge "
        "warning service (WADI) and civil protection are what matter – the display does not replace "
        "them."),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Settings”:"),
    TAB(["Field", "Meaning"], [
         ["Tide gauge (BSH id)",
          "The gauge for the Water level page (see above). Default: hamburg_st-pauli. For another "
          "gauge, enter the last part of the address of its page on wasserstand.bsh.de; an empty "
          "field switches the fetch off."]],
        [144.3, 337.6]),
    H3("Where the data come from"),
    P("Measurements and forecast come from the Federal Maritime and Hydrographic Agency (BSH), "
      "licence CC BY 4.0, every 15 minutes. Until they are there, the page says “Waiting for the "
      "water level”; if it says “gauge … unknown” underneath, the gauge id is wrong."),

    # --------------------------------------------------------------------------------------------
    H2("flights", "Aircraft", page=True),
    P("This page shows what is flying above you and in the area at the moment – on the same map and "
      "at the same scale as the rain radar, only darker and without the rain. It sits between Water "
      "level and Weather: from the weather page, swipe right once."),
    FIG("p24_1", cap="Aircraft in the area, with one of them tapped"),
    LEG([
        "The cross-hairs: your location, always in the middle of the map. The dotted circles give the"
        " distance.",
        "An aircraft with its call sign. The symbol stands for the kind of aircraft (next page) and "
        "points the way it flies; the line in front of it is the longer, the faster it goes. The "
        "colour stands for the altitude: orange below 3 km, yellow up to 9 km, white above, grey "
        "unknown. An aircraft that sends an emergency code is red.",
        "The aircraft you tapped: a yellow circle.",
        "Its window: call sign, airline, type and registration, origin and destination, the altitude "
        "with climbing or sinking, speed, course and distance. “In the sky” tells you where to look: "
        "how high above the horizon and in which direction.",
        "Footer: time of the data, number of aircraft on the map, the colours of the altitudes and "
        "the data sources. If it says “stale” in orange, no new data have arrived lately."]),
    P("A <b>tap</b> on an aircraft opens the window, the next tap – wherever it lands – closes it. "
      "While the page is open, the display fetches new positions about every ten seconds and carries "
      "them on in between. Where the map gets crowded some call signs are left out; the aircraft can "
      "be tapped all the same. The “Radar scale” (chapter {radar}) applies to this map as well."),
    BOX("What the page does not show",
        "It shows aircraft that send out their position by radio (ADS-B) and that a receiver of the "
        "adsb.fi network hears. Very low, small and military ones may be missing. Origin and "
        "destination are looked up by call sign at hexdb.io and adsbdb.com; they mostly do not know "
        "cargo, charter and ferry flights, and some entries are out of date. With a FlightAware key "
        "(chapter {fakey}) the display then asks there. If no route fits, it says “route unknown” – "
        "often so for helicopters and light aircraft, as many of them fly without a flight plan."),
    BOX("What is sent",
        "While the page is open, adsb.fi learns your location, rounded to about ten kilometres, and "
        "when you tap an aircraft, hexdb.io and adsbdb.com learn its call sign; with a FlightAware "
        "key, FlightAware learns its registration if neither of them knows the route. The display "
        "knows the cities of the airports itself. While the page is closed it asks for nothing. The "
        "page can be switched off altogether on the status page (chapter {pagesel})."),
    H3("The symbols"),
    FIG("p25_1", cap="The four symbols, four times as large as on the display with 800 × 480 pixels"),
    P("Which symbol an aircraft gets, the display takes from two things: its type, such as A20N for "
      "an Airbus A320neo, and the weight class (category) it sends out itself. The display tells "
      "helicopters, wide-body aircraft and the common airliners by 168 known types, all others by the"
      " weight class. The long-range symbol is larger than the others."),
    TAB(["Symbol", "Stands for", "Told by"], [
         ["Jet",
          "Single-aisle airliners, regional and business jets, such as Airbus A320, Boeing 737 or "
          "Embraer 190",
          "one of 56 types, weight class 7 to 136 tonnes (category A2 to A4) or very fast (A6)"],
         ["Long-range jet",
          "Wide-body aircraft with two aisles and large freighters, such as Airbus A330, A350, A380, "
          "Boeing 747, 777 or 787",
          "one of 47 types, or weight class above 136 tonnes (A5)"],
         ["Small aircraft",
          "Light aircraft such as Cessna 172 or Piper PA-28, small turboprops and light business "
          "jets; also gliders, balloons and ultralights",
          "weight class below 7 tonnes (A1), category B1 to B7 – or no category and no known type "
          "(see below)"],
         ["Helicopter",
          "Helicopters, of the police and rescue services for example",
          "one of 65 types, or category A7 (rotorcraft)"]],
        [92.3, 200, 189.6]),
    P("Some aircraft only send “no information” as their category (A0), a few airliners among them; "
      "the display tells those by the type. Others send none at all: then the network does not hear "
      "them by ADS-B but locates them only by the time their signals take to several receivers "
      "(MLAT). In Europe every aircraft above 5.7 tonnes must send ADS-B, so if the type is not a "
      "known one either, it is mostly a small aircraft. Without a course the display shows a diamond "
      "instead of the symbol, and for a helicopter only the ring with a dot."),
    BOX("Limits",
        "The weight class says nothing about the engines: propeller aircraft such as the ATR 72 or "
        "Dash 8 therefore appear as jets. A military jet that the network locates by MLAT only "
        "appears as a small aircraft, and an aircraft with a wrongly set category with the wrong "
        "symbol if its type is not one of the known ones."),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Settings”; the FlightAware key goes under "
      "“Credentials” (chapter {fakey}):"),
    TAB(["Field", "Meaning"], [
         ["FlightAware queries per day",
          "How often the display asks FlightAware for a route in a day at most, 0 (never) to 100 "
          "(chapter {fakey}). Default: 30. Today's queries are given below “Save”."]],
        [144.3, 337.6]),
    H3("Where the data come from"),
    P("The positions come from adsb.fi, about every ten seconds while the page is open. Airline, "
      "origin and destination are asked of hexdb.io and adsbdb.com when you tap an aircraft, with a "
      "key of your own also of FlightAware. The cities of the airports come from OurAirports and are "
      "stored in the display, the map from the German Weather Service."),

    # --------------------------------------------------------------------------------------------
    H2("climate", "Indoor climate", page=True),
    P("This page compares indoors and outdoors. <b>Yellow always stands for indoors, blue for "
      "outdoors.</b> The current values are on the left, the curves on the right; the small numbers "
      "at the right edge of each curve give the highest and lowest value in the period shown."),
    FIG("p14_1"),
    LEG([
        "Temperature",
        "Relative humidity",
        "Air pressure",
        "Dew point indoors and outdoors",
        "Airing advice with a duration, e.g. “Airing dries · 15 min” (chapter {inbox}). To its left "
        "the absolute humidity indoors / outdoors in grams of water per cubic metre of air.",
        "Change of air pressure over the last three hours and the trend in words, from “steady” to "
        "“rising fast” or “falling fast”"], split=4),
    P("The <b>airing advice</b> compares how much water the air indoors and outdoors actually "
      "contains; cold outdoor air is often drier than its high relative humidity suggests. It only "
      "advises airing when the room needs it, though – chapter {inbox} says when that is. Falling "
      "<b>air pressure</b> often announces worse weather, rising pressure a calmer spell."),
    FIGS(("p14_2", None, "After a tap: the last 7 days"),
         ("p14_3", None, "After another tap: the last year")),
    P("The 24-hour curve starts afresh after every restart. The 7-day and 1-year recording is kept "
      "even if the display was without power in between; only a piece of the curve is missing for "
      "that time."),
    H3("With a CO2 sensor"),
    FIG("p16_2", cap="Indoor climate: a fourth curve for CO2"),
    P("On the Indoor climate page the CO2 curve has the same colours: it is green, amber or red "
      "depending on the range it is in. The dotted lines mark the two limits. As long as the CO2 "
      "value is in the green range, the airing advice follows the humidity (chapter {inbox})."),
    P("On these displays the air pressure is not measured in the room but taken from the weather "
      "data; its curve therefore shows only the blue line. The two limits can be changed on the "
      "status page (chapter {inbox})."),
    BOX("Good to know",
        "After switching on it takes a few seconds until the first CO2 value. The sensor calibrates "
        "itself and assumes that the room is aired thoroughly at least once a week."),
    H3("Settings"),
    P("The settings of the CO2 sensor are in chapter {inbox}. The section “Sensor correction BME280” "
      "of the status page is for matching the other sensor to a thermometer; you do not need it in "
      "everyday use."),
    WARN("Caution",
        "The “Clear history” button in the sensor correction section removes the entire "
        "indoor-climate recording – including the one for the last year. This cannot be undone."),
    H3("Where the data come from"),
    P("All values are measured by the connected sensor, only the outdoor values come from "
      "OpenWeather. They are recorded every five minutes for the 24-hour curve and every hour for 7 "
      "days and 1 year – even while the page is switched off."),

    # --------------------------------------------------------------------------------------------
    H2("air", "Air &amp; pollen", page=True),
    P("At the top the air quality at the location, below it the pollen count for the region."),
    FIG("air", width=448.2),
    LEG([
        "Air quality as an overall verdict in five steps: good, fair, moderate, poor, very poor (AQI "
        "1 to 5)",
        "The most important pollutants in µg/m³: particulates (PM2.5 and PM10), nitrogen dioxide "
        "(NO2) and ozone (O3). A full bar corresponds to the EU limit.",
        "Pollen for eight kinds: hazel, alder, ash, birch, grasses, rye, mugwort and ragweed. Length "
        "and colour of the bar show the load.",
        "The load in words – from “none” via “low” and “moderate” to “high”, with steps in between "
        "such as “none-low”"]),
    P("Above the pollen list it says for which subregion the forecast applies; the names are those of "
      "the German Weather Service. The default is the Geest in the region Schleswig-Holstein and "
      "Hamburg; for other areas region and subregion can be changed on the status page (see below). A"
      " tap changes between today and tomorrow."),
    FIG("air_tomorrow", width=289.1, cap="After a tap: the pollen forecast for tomorrow"),
    H3("Settings"),
    P("On the status page (chapter {status}), section “Settings”:"),
    TAB(["Field", "Meaning"], [
         ["Pollen region, Subregion",
          "Numbers of the German Weather Service for the region of the pollen forecast. The permitted"
          " range is given under the field."]],
        [144.3, 337.6]),
    H3("Where the data come from"),
    P("The air quality comes from OpenWeather, every 30 minutes (included in the free basic plan), "
      "the pollen forecast from the German Weather Service, every three hours."),

    # ============================================================================================
    H1("browser", "The display in a browser"),
    P("Any smartphone, tablet or PC on the same WiFi can look at the display in a browser – to check "
      "for rain from the sofa, say, or to change a setting. No app is needed."),

    # --------------------------------------------------------------------------------------------
    H2("status", "Opening the status page"),
    P("Type the name of your display into the browser's address bar:"),
    TAB(["Display", "Address"], [
         ["480 × 320 pixels",
          "http://wetterdisplay-480.local/"],
         ["800 × 480 pixels, 5 inch, and 7 inch (Waveshare without “C”)",
          "http://wetterdisplay-800.local/"],
         ["800 × 480 pixels, 7 inch (Waveshare 7C)",
          "http://wetterdisplay-800c.local/"],
         ["800 × 480 pixels, 7 inch (Elecrow CrowPanel with ESP32-S3)",
          "http://wetterdisplay-800e.local/"],
         ["1024 × 600 pixels, 5 inch",
          "http://wetterdisplay-1024.local/"],
         ["1024 × 600 pixels, 7 and 9 inch (Elecrow CrowPanel with ESP32-P4)",
          "http://wetterdisplay-p4.local/"]],
        [307.6, 174.3]),
    P("Some devices do not know such “.local” names, and two displays from one row share theirs. Then use the numeric address, such as "
      "http://192.168.178.57/. The display shows it at start-up and in the window “System "
      "information”, there as a QR code too (chapter {info})."),
    FIG("p31_1", cap="The top of the status page: location, time, a current weather warning and the most important"
        " values. The green dot top right shows that the connection is up."),
    P("The page updates itself. It shows the same values as the display, and further down the current"
      " radar picture, the water level, air quality and pollen, some information about the device and"
      " the history of the indoor climate."),
    FIG("p31_2", cap="The history of temperature, humidity and air pressure – indoors yellow, outdoors blue – over"
        " 24 hours, 7 days or 1 year"),

    # --------------------------------------------------------------------------------------------
    H2("settings", "Settings", page=True),
    P("A few things can be adjusted in the “Settings” section. “Save” applies the values, “Reset” "
      "restores the defaults. The display corrects values that are out of range by itself."),
    FIG("set", width=310),
    TAB(["Field", "Meaning"], [
         ["Sprache / Language",
          "German or English – for the display, the status page, the setup WiFi and the names in Home"
          " Assistant. Takes effect at once."],
         ["Time zone",
          "All times on the display follow it, the night mode too. Choose the place nearest to you; "
          "summer time is included. Berlin by default. Below the field stands what time it is for "
          "the display now. Takes effect at once."],
         ["Pollen region, sub-region",
          "Region of the pollen forecast, chapter {air}."],
         ["Radar scale, time step, time span, frame time, end pause",
          "Map and film of the rain radar, chapter {radar}. The scale applies to the aircraft as "
          "well."],
         ["Smooth hourly curve",
          "Curves of the page Hourly, chapter {hourly}."],
         ["Animate the weather sky, speed of the animation",
          "Sky behind the arc of the weather page, chapter {wx}. Only on displays that have it."],
         ["Gauge (BSH id)",
          "Gauge of the page Water level, chapter {elbe}."],
         ["Star map: stars down to magnitude, satellites, more satellites",
          "Star map, chapter {stars}."],
         ["FlightAware queries per day",
          "Page Aircraft, chapter {flights}."]],
        [144.3, 337.6]),
    P("The other sections of the status page: “Guests in the sky” on displays with the weather sky (chapter "
      "{guests}), “Night mode” (chapter {night}), on displays with a CO2 "
      "sensor “CO2 sensor” (chapter {inbox}), “Pages and warnings” (chapter {pagesel}), “Home "
      "Assistant (MQTT)”, “WiFi” and “Credentials” (the following sections) and “Maintenance” "
      "(chapter {maint})."),
    P("The sections “BME280 sensor correction” and “Log” further down are not needed in everyday use;"
      " they serve to adjust the sensor and to find faults. Depending on the model the log goes back "
      "about 45 minutes to ten hours, and it starts anew after a restart; “Full log” opens all that "
      "is still there. It holds no WiFi name, IP addresses, coordinates or keys, so you can pass it on with a question. Only "
      "the region can be read from it, by the river gauge for example."),
    BOX("Password prompt",
        "If the browser asks for a user name and password when saving, the display is protected. The "
        "user name is <b>admin</b>; the password was set in the “Credentials” section (chapter "
        "{creds}). No password is needed just to look at the page."),

    # --------------------------------------------------------------------------------------------
    H2("mqtt", "Home Assistant (MQTT)"),
    P("If you run Home Assistant, you can bring the display's values into it. The display reports "
      "them via the MQTT protocol to a broker – usually the “Mosquitto broker” add-on in Home "
      "Assistant. As soon as the connection is up, the display appears there by itself as the device "
      "“Wetterdisplay” with all its values; you do not have to create anything by hand."),
    FIG("mqtt", width=481.9),
    TAB(["Field", "Meaning"], [
         ["MQTT",
          "Switches the transmission on or off."],
         ["Broker, Port",
          "The IP address of the computer running Home Assistant and the broker's port – 1883 for "
          "Mosquitto."],
         ["User, Password",
          "The credentials the broker asks for. While MQTT is on, a new password is only stored if "
          "logging in with it works. It is not shown again afterwards; if the field stays empty, the "
          "stored one remains valid."],
         ["Topic",
          "The name under which the display sends its messages. Only change it if two displays of the"
          " same size use the same broker."],
         ["Interval",
          "How often the values are sent, in seconds."],
         ["Display in the browser",
          "Shows the display's picture at the address given and lets you operate it there, see below. Off by default; "
          "does not need MQTT."]],
        [144.3, 337.6]),
    P("Below the fields is the state of the connection: “connected” or the reason it cannot be made –"
      " a wrong password or an unreachable broker, for instance."),
    P("In Home Assistant you then find the indoor climate (temperature, humidity, air pressure or "
      "CO2, dew point and the airing advice with its duration), the outdoor values including wind and"
      " pressure trend, air quality and pollen, in how many minutes it will rain, a current weather "
      "warning and the official warnings (chapter {nina}). Values of pages that are switched off "
      "(chapter {pagesel}) are shown as unavailable. For the water level there are the current value,"
      " the next high and low water, the highest forecast high water and the storm-surge outlook as "
      "text, as class 0 to 3 and as a warning that comes on from class 1. For the aurora (chapter "
      "{aurora}) there are the Kp index now and tonight, the outlook as text and the switch “Aurora "
      "possible”. There are also three controls: choose the page shown, switch the backlight on and "
      "off, and restart the display. The names in Home Assistant follow the display's language."),
    BOX("Dark screen",
        "If the backlight was switched off from Home Assistant, the screen stays dark; the display "
        "keeps working, though. A tap on the screen switches the light back on. This first tap does "
        "nothing else."),
    H3("The display in the browser and in a dashboard"),
    P("The display can also show its picture in a browser, on a computer as well as on a tablet or smartphone. You operate it "
      "there as on the device: a tap or click works like a tap on the screen, and to turn the pages you swipe with a finger or "
      "drag with the mouse button held down. Set “Display in the browser” to “on” and click “Save”. The address is below "
      "the field, for example `http://wetterdisplay-800.local/mirror`."),
    P("This is how the display gets into a dashboard of Home Assistant; a ready-made template is at the end of this section:"),
    STEPS([
        "Open the dashboard in Home Assistant and choose “Edit dashboard”.",
        "If the display is to fill the whole window, add a new view and choose the layout “Panel (single card)”. Otherwise "
        "a view you already have will do.",
        "Choose “Add card” and then “Webpage”. As the URL enter the address of the display, with <b>http://</b> in front "
        "and <b>/mirror</b> at the end.",
        "As the aspect ratio enter the resolution of your display: <b>800:480</b>, <b>1024:600</b> or <b>480:320</b>. In a "
        "view of the type “Panel” this is not needed.",
        "Save the card."]),
    P("Only what has changed on the screen is sent. Clock, rain and guests therefore move well; with the radar animation and on "
      "the aircraft page nearly the whole picture changes, and less than one picture a second arrives. The picture is there even "
      "while the screen is dark at night; operating it from the browser leaves the screen dark."),
    BOX("Who can look and operate",
        "While “Display in the browser” is on, everybody in your home network can look at the display and operate it. If you "
        "have set a web password (chapter {creds}), looking still needs none, operating does. The browser then asks for it at "
        "the first tap; inside a dashboard it may not do so."),
    P("If the card stays empty, open the address of the display directly in the browser. If the picture appears there, you have "
      "probably opened the dashboard over <b>https</b>: browsers do not show a page in it that, like the display, only speaks "
      "http. In that case open Home Assistant over http in your home network."),
    H3("A ready-made dashboard"),
    P("A template saves you putting it together. It holds the display filling the window and a view “Values” with the most "
      "important things the display reports over MQTT, along with the choice of page, the backlight and a restart. There are two "
      "of it, because the names of the values in Home Assistant depend on the language of the display: <b>dashboard.en.yaml</b> for "
      "a display in English, <b>dashboard.yaml</b> for one in German. Both are here:"),
    P("<a href=\"https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/tree/main/home-assistant\"><b>github.com/Skipper42-dev/Weatherdisplay-for-ESP32/tree/main/home-assistant</b></a>"),
    STEPS([
        "Set up MQTT and set “Display in the browser” to “on”, as described above.",
        "Open the file that fits at the address given and copy its content into a text editor. The Waveshare of 5 or 7 inches is "
        "entered in it. If you have another display, the 7C included, replace the names; which ones is at the top of the file.",
        "In Home Assistant add a new, empty dashboard under “Settings” and “Dashboards” and open it.",
        "Choose “Edit dashboard” and, in the menu with the three dots, “Raw configuration editor”. Replace what is there with your "
        "text and save.",
        "Delete the picture views that do not fit your display."]),
    P("Some cards appear only when there is something to show: CO2 only with the sensor for it, a warning only while it is in force, "
      "pollen only when there is some in the air. If Home Assistant does not find a value, it has another name with you; all names are "
      "there under “Settings”, “Devices &amp; services” and “MQTT”."),

    # --------------------------------------------------------------------------------------------
    H2("wifichange", "Changing the WiFi"),
    P("In the “WiFi” section you set which WiFi the display joins – after a new router or a new WiFi "
      "password, for instance. You do not need the setup WiFi from chapter {wifi} for this."),
    FIG("wifi", width=481.9),
    STEPS([
        "Under “Network” choose the WiFi from the list of up to 32 names; the bars show the signal strength. If it is "
        "missing, click “Search again”. Enter a hidden WiFi by hand under “Network name (SSID)”.",
        "Enter the WiFi password. If the field stays empty, the stored password remains valid for the"
        " same WiFi; for a different WiFi, empty means an open WiFi without a password.",
        "Click “Save” and confirm the question. The display restarts and tries the new WiFi.",
        "If the connection works, it remembers the new WiFi permanently and can be reached there at "
        "its usual address (chapter {status}). If your browser device has not changed WiFi, connect "
        "it to the new one first."]),
    BOX("If it does not work",
        "If the display cannot join the new WiFi – because of a typo in the password, for instance – "
        "it returns to the previous one by itself after about 20 seconds and gives the reason in the "
        "“WiFi” section. It only opens its setup WiFi if the previous one cannot be reached any more "
        "either (chapter {wifi})."),
    P("If the display is to join a WiFi that cannot be reached from here, click “Set up WiFi again” and confirm the "
      "question. This deletes the WiFi credentials. The display restarts, can then <b>no longer</b> be reached via the "
      "status page and opens its setup WiFi (chapter {wifi}). All other settings are kept."),

    # --------------------------------------------------------------------------------------------
    H2("creds", "Credentials"),
    P("The “Credentials” section holds the keys for the internet services and the password of the "
      "status page. The display checks new values before it stores them. If a key fails the check, "
      "the old one remains valid and the page gives the reason. This usually takes only "
      "seconds, on a slow connection also a minute or more; meanwhile the page says “waiting to be "
      "checked ...” or “checking ...”."),
    FIG("p36_1"),
    TAB(["Field", "Meaning"], [
         ["OpenWeather key",
          "For weather, forecast, warnings and air quality; without it these values stay empty. "
          "Chapter {owapply} explains how to get one."],
         ["Google key",
          "Optional. With it the display determines its location and the address that goes with it "
          "(chapter {location}). Chapter {gkey} explains how to get one. “Remove Google key” deletes "
          "it again; the stored location is kept."],
         ["FlightAware key",
          "Optional. With it the display finds the origin and destination of aircraft that the free "
          "sources do not know (chapter {flights}). Chapter {fakey} explains how to get one and what "
          "to settle first. “Remove FlightAware key” deletes it again."],
         ["Web password",
          "Optional, 8 to 64 characters, to be entered twice. Once it is set, the page asks for the "
          "user name <b>admin</b> and this password for every change and for new firmware. Without a "
          "web password anyone on your WiFi can change the display's settings. “Remove web password” "
          "lifts the protection."]],
        [145.3, 336.6]),
    H3("The secure storage"),
    P("Keys and passwords, including those for WiFi and MQTT, are kept encrypted in the display. It "
      "creates the key for this at random when something is saved for the first time and writes it "
      "permanently into its chip; the page asks before that. It cannot be read out. Of a stored key "
      "the status page only shows the last four characters."),
    WARN("Once and for good",
        "Setting up the secure storage cannot be undone. It does the display no harm; it takes one of"
        " the six key slots in the chip. If the board is replaced or its memory erased, enter the "
        "keys again."),
    BOX("Good to know",
        "Make a note of the web password: if it is forgotten, the only way is to erase the display "
        "completely over USB and install it anew (chapter {install}). Settings, keys and the climate recording are lost "
        "in the process. The status page sends what you enter unencrypted, so only enter keys and "
        "passwords on a WiFi you trust."),

    # --------------------------------------------------------------------------------------------
    H2("pagesel", "Pages and warnings"),
    P("In the “Pages and warnings” section you choose which pages the display shows and whether it "
      "reports the official warnings. Everything is on when delivered. “Save” applies the choice at "
      "once."),
    FIG("p37_1", cap="The “Pages and warnings” section; here the water level is switched off"),
    TAB(["Field", "Meaning"], [
         ["Pages on the display",
          "A tick for every page that is to be there. Pages without one are skipped when swiping. The"
          " weather page is always there."]],
        [142.3, 339.6]),
    P("The other fields of the section belong to the official warnings; they are explained in chapter"
      " {nina}."),
    P("For a page that is switched off the display fetches no data. Its values are then missing on "
      "the status page (“page switched off”) and in Home Assistant (unavailable) as well. When the "
      "page is switched on again, the display fetches the data at once. The indoor climate is "
      "recorded even while its page is off."),
    P("Which fetches a switched-off page saves is said at the end of its section in chapter {pages}."),

    # ============================================================================================
    H1("maint", "Maintenance"),
    P("The “Maintenance” section at the end of the status page holds the few actions that are needed "
      "now and then. The page asks once more before each one."),
    FIG("maint", width=450),
    TAB(["Button", "What for"], [
         ["Restart",
          "Restarts the display – the first thing to try when something hangs. Settings and the "
          "climate recording are kept."],
         ["Determine location again",
          "Discards the stored location. The display restarts and determines it afresh – useful after"
          " a move or when the address in the system information is wrong."]],
        [144.3, 337.6]),

    # --------------------------------------------------------------------------------------------
    H2("update", "Installing new firmware or new symbols"),
    P("New firmware or new symbols and pictures for the display can be installed without a cable. The"
      " display recognises by itself which of the two files you have chosen:"),
    STEPS([
        "Check that the file fits. The firmware (<b>firmware.bin</b>) is made for each model "
        "separately – which model you have is given in the “Maintenance” section after “for this "
        "display”. There are two for the CrowPanel with ESP32-P4: from the folder "
        "<b>dsi1024p4_v1</b> for boards marked V1.x, from <b>dsi1024p4</b> for V2.0. The file with "
        "the symbols and pictures (<b>littlefs.bin</b>) is the same for all models.",
        "Choose the file, click “Install firmware / data” and confirm the question, which names what "
        "the file contains. If the page warns that the firmware is for another board or names none, "
        "cancel: with the wrong one the screen stays dark. The page shows the progress in percent.",
        "Wait one to two minutes until it has restarted. The system information shows the version "
        "(chapter {info})."]),
    P("<b>If both files are new, firmware.bin goes first</b> and littlefs.bin after the restart. Both "
      "are needed for the weather sky and its guests (chapters {wx} and {guests}) and for new symbols when a version before 3.10 "
      "ran until now, and always "
      "with firmware built before 21 December 2026 (system information, “Built”). Between the "
      "two steps symbols can be missing; the start then says “NO IMAGES”."),
    P("<b>Either may come as a zip file</b>, or both together in one. The page then keeps to this order by "
      "itself, and the display restarts twice. Leave the page open until it reloads after about two minutes. "
      "If the text below the button mentions no zip, install an unpacked firmware.bin once before."),
    FIG("p38_2", width=62, side=True, cap="While installing, the display shows this notice – headed “Data update” for symbols and "
        "pictures."),
    WARN("Please do not switch off",
        "Do not disconnect the display from power while installing. Settings, WiFi credentials, "
        "the climate recording and your own guests are kept with either file. If installing the symbols breaks off, the "
        "display carries on with simple symbols – just install the file once more."),

    # --------------------------------------------------------------------------------------------
    H2("install", "Installing on an empty board"),
    P("A board without the weather display, whether new or completely erased, gets the firmware over USB. All you need is a "
      "PC with Chrome and the installation page on the internet; there is nothing to compile:"),
    P("<a href=\"https://skipper42-dev.github.io/Weatherdisplay-for-ESP32/\"><b>skipper42-dev.github.io/Weatherdisplay-for-ESP32</b></a>"),
    FIG("web_install", width=450, cap="Step 1 on the installation page: choosing the board"),
    STEPS([
        "Open the page on the PC and choose your board. Look closely, for the page recognises the chip only, not the board. If "
        "the screen stays dark at the end, it was mostly the wrong one; then install once more with the right one.",
        "Connect the board to the PC with a USB cable that carries data. With the CrowPanel with ESP32-P4 connect both sockets; "
        "one of them is for power only.",
        "Click “Install …”, choose the port and click “Connect”. In the window that opens click “Install Weatherdisplay for "
        "ESP32” and then “Install”.",
        "Keep the page in the foreground and the cable connected for a few minutes. Then the display starts, and you set up the "
        "WiFi (chapter {wifi})."]),
    WARN("This erases everything",
        "Settings, WiFi credentials, keys, the climate recording and your own guests are lost. If your display is running "
        "already, install a new version as described in chapter {update} instead."),
    BOX("Good to know",
        "This has been tried with Chrome and the CrowPanel with ESP32-S3. Edge and Firefox 151 or later can do it too, Safari "
        "cannot. If no port appears on Windows with a CrowPanel, the driver for the CH340 is mostly missing; the page gives the "
        "address. Otherwise hold the BOOT button on the board while you plug the cable in. If the installation breaks off, just "
        "start again."),

    # ============================================================================================
    H1("sources", "Where the data come from"),
    P("The display needs an internet connection through your WiFi. It fetches the data itself at "
      "fixed intervals:"),
    TAB(["What", "Source", "How often"], [
         ["Weather and forecast, weather warnings",
          "OpenWeather",
          "every 10 minutes"],
         ["Rain radar",
          "German Weather Service (DWD)",
          "every 5 minutes"],
         ["Air quality",
          "OpenWeather",
          "every 30 minutes"],
         ["Pollen",
          "German Weather Service (DWD)",
          "every 3 hours"],
         ["Water level",
          "Federal Maritime and Hydrographic Agency (BSH), licence CC BY 4.0",
          "every 15 minutes"],
         ["Aurora (Kp index)",
          "NOAA Space Weather Prediction Center (USA)",
          "every 15 minutes"],
         ["Satellite orbits",
          "CelesTrak",
          "once a day"],
         ["Stars, constellations, planets, moon",
          "computed in the display; star catalogue: Yale Bright Star Catalogue, constellation lines: "
          "d3-celestial",
          "with every picture of the star map"],
         ["Indoor climate",
          "connected sensor (chapter {sensor})",
          "continuously; recorded every 5 minutes (24 hours) and every hour (7 days, 1 year)"],
         ["Time",
          "time service on the internet",
          "automatic; time zone: chapter {settings}"],
         ["Aircraft",
          "adsb.fi (https://adsb.fi), for personal use",
          "about every 10 seconds while the page is open"],
         ["Airline, origin and destination",
          "hexdb.io, adsbdb.com; with a key of your own also FlightAware (chapter {fakey}). Cities of"
          " the airports: OurAirports",
          "when an aircraft is tapped"],
         ["Official warnings",
          "Federal Office of Civil Protection and Disaster Assistance (BBK), NINA",
          "every 3 minutes"],
         ["Counties for the warnings",
          "© BKG (2026), licence dl-de/by-2-0",
          "once per location"],
         ["Location and address",
          "Google (Geolocation API, Geocoding API), only with a Google key",
          "at start, at most every 30 days (chapter {gkey})"]],
        [173.3, 145, 163.6]),
    P("The weather warnings come from the German Weather Service in German. In English the display "
      "translates their usual wording, such as “Official WARNING of WIND GUSTS”; a rare term it does "
      "not know is shown in German. The storm-surge warning of the BSH is likewise shown in German, "
      "for example “BSH: Sturmflut”."),

    # ============================================================================================
    H1("help", "Troubleshooting"),
    TAB(["What you see", "What it means and what helps"], [
         ["“WiFi setup” with two QR codes",
          "The display knows no WiFi or cannot reach the stored one. Set up the WiFi (chapter "
          "{wifi}). If it was only off for a while, just wait: the display tries again every minute as "
          "long as nobody uses the setup WiFi."],
         ["“Loading weather data...” stays",
          "The weather data are not arriving yet. Check that your internet access works; the display "
          "keeps trying by itself."],
         ["Orange line “stale – …” on the radar page",
          "The radar pictures are out of date because loading failed. Usually a short drop-out of "
          "WiFi or internet; the display tries again every minute."],
         ["The WiFi drops again and again",
          "The display joins it again by itself. The status page shows number and reason of the drops "
          "under “System”. A fixed channel in the router (1, 6 or 11) and a name of its own for the "
          "2.4 GHz WiFi often help."],
         ["Dashes “--” instead of numbers",
          "This value is not available yet or right now. After switching on the fields fill within a "
          "few minutes. Only indoors: no sensor answers (chapter {sensor})."],
         ["Symbols missing, “NO IMAGES”, or no weather sky",
          "Install the current file littlefs.bin (chapter {update}). Not every display has the weather sky "
          "(chapter {wx})."],
         ["No guest ever comes to the sky of the weather page",
          "On the status page “Animate the weather sky” has to be “on” and “How often one comes” must not be “off”. "
          "If the guests that come with the display are missing in the list, install littlefs.bin (chapter {update}). "
          "In snow and fog the choice is small, in a thunderstorm none comes (chapter {guests})."],
         ["Swiping or tapping has no effect",
          "Swipe briskly and straight, tap briefly (chapter {use}). After a page change the display "
          "needs a moment before it takes the next gesture."],
         ["The address in the system information is wrong",
          "Determine the location again on the status page under “Maintenance” (chapter {maint})."],
         ["The status page does not open",
          "Is the device on the same WiFi as the display? Try the numeric address"
          " (chapter {status}) or the QR code in the system information (chapter {info})."],
         ["The screen is dark",
          "Night mode is active (chapter {night}), or the backlight was switched off from Home "
          "Assistant (chapter {mqtt}). Tap the screen once."],
         ["The display does not respond at all",
          "It restarts by itself after about three minutes. Otherwise disconnect it from power "
          "briefly and connect it again."],
         ["“Waiting for the water level”",
          "The BSH server could not be reached, or the gauge id is wrong. If it says “gauge … "
          "unknown” underneath, check the id on the status page (chapter {elbe}); otherwise the "
          "display tries again after five minutes."],
         ["“waiting for orbits” on the star map",
          "The satellite orbit data could not be loaded yet. The display tries again after two hours;"
          " the map still shows stars and planets. Also check the numbers under “More satellites” "
          "(chapter {stars})."],
         ["“OpenWeather key missing” or “No OpenWeather key”",
          "Enter the key for the weather data on the status page (chapter {owkey})."],
         ["“OpenWeather refuses the key” on the status page",
          "A new key takes up to two hours to become active. The “One Call API” subscription is "
          "needed as well (chapter {owapply})."],
         ["“New network … not taken” on the status page",
          "The password was wrong or the WiFi out of range. The display has stayed on the previous "
          "one (chapter {wifichange})."],
         ["“none in the next 10 days” under “ISS visible”",
          "Not a fault: at present the ISS only passes over you by day or in the earth's shadow "
          "(chapter {stars})."]],
        [160, 321.9]),

    # ============================================================================================
    H1("history", "Revision history"),
    TAB(["Version", "Date", "Change"], [
         ["2.0",
          "17 November 2026",
          "First English edition, matching version 2.0 of the German manual."],
         ["2.1",
          "25 November 2026",
          "New Water level page with storm-surge forecast (chapter 4.8); the row of pages for "
          "sideways swiping now has four pages (chapters 1 and 3). Ventilation flag on the weather "
          "page, suggested duration and new rules for the airing advice (chapters 4.1, 4.4, 4.6 and "
          "4.7). Gauge setting, status page, Home Assistant and data sources added (chapters 5.1, "
          "5.2, 5.3 and 7)."],
         ["2.2",
          "26 November 2026",
          "Airing details with airing progress from a tap on the IN box (chapters 3.2, 4.1 and 4.7). "
          "New: aurora outlook (chapter 4.9) and star map with planets and satellites (chapter 4.10)."
          " Star map settings, Home Assistant, data sources and troubleshooting updated (chapters "
          "5.2, 5.3, 7 and 8)."],
         ["2.3",
          "27 November 2026",
          "New sunrise and sunset symbols on the weather page (chapter 4.1, figures in 4.6 and 4.9)."],
         ["2.4",
          "27 November 2026",
          "Moonrise and moonset, new symbols in IN and OUT, night symbols (chapter 4.1); radar film "
          "keeps running while loading, 35 min at 800 × 480 (4.2, 5.2); symbols and pictures "
          "installed from the status page (6.1)."],
         ["2.5",
          "27 November 2026",
          "Weather page: humidity instead of the dew point in the IN and OUT boxes, temperature and "
          "humidity level with each other, CO2 in third place (chapter 4.1)."],
         ["2.6",
          "29 November 2026",
          "New: the 7-inch display (Waveshare ESP32-S3-Touch-LCD-7C) with 800 × 480 pixels (cover, "
          "chapters 4.2 and 5.1). Of moonrise and moonset, the earlier is now on the left (4.1). The "
          "status page also shows the lowest level since the start at “Heap free”."],
         ["2.7",
          "3 December 2026",
          "New: keys and passwords are entered, checked and stored encrypted on the status page "
          "(chapters 2.4 and 5.5). The star map lists the next visible passes of the ISS and shows a "
          "preview (4.10). If changing the WiFi fails, the display returns to the previous one (5.4)."
          " Adapted: location, settings, Home Assistant and troubleshooting (2.3, 5.2, 5.3 and 8)."],
         ["2.8",
          "4 December 2026",
          "New Aircraft page between Water level and Weather (chapter 4.11). Adapted for it: overview"
          " and operation (1 and 3), the way to the water level (4.8), settings (5.2) and data "
          "sources (7)."],
         ["2.9",
          "4 December 2026",
          "Official warnings as a red band on the weather page (chapter 4.12); every page but the "
          "weather page can be switched off (5.6). Adapted for it: overview and operation (1 and 3), "
          "weather (4.1), settings (5.2), Home Assistant (5.3) and data sources (7)."],
         ["3.0",
          "8 December 2026",
          "Step by step to the OpenWeather and the Google key, with limits so that nothing is charged"
          " (chapters 2.5 and 2.6; adapted: 2.3, 2.4, 5.5, 7 and 8). Aircraft: four symbols for jet, "
          "long-range jet, small aircraft and helicopter; origin and destination from hexdb.io as "
          "well (chapters 1, 4.11 and 7)."],
         ["3.1",
          "12 December 2026",
          "Origin and destination of aircraft from FlightAware as well, if wanted: how to get the "
          "key, the cost and what the licence asks for (new chapter 2.7; adapted: 4.11, 5.2, 5.5 and "
          "7). Airliners that send no weight class now appear as jets (4.11). The log goes back hours"
          " instead of minutes (5.2). Address of the Elecrow CrowPanel with 7 inches, on which the "
          "firmware has not been tried yet (5.1). Added later: the display finds a WiFi that was only"
          " off for a while by itself (2.2 and 8), and the status page warns of firmware for another "
          "board (6.1)."],
         ["3.2",
          "12 December 2026",
          "New symbols beside the compass: whether you need an umbrella, and frost, frosted "
          "windscreens and slippery roads; a tap on the OUT box shows the next 24 hours (new chapter "
          "4.13; adapted: 3.2 and 4.1). New pictures of the weather page (cover, chapters 1 and 4.1)."],
         ["3.3",
          "14 December 2026",
          "New window “System information” with the firmware version, addresses, uptime, free memory,"
          " age of the data and a QR code for the status page; a tap on the TIME/SUN box opens it "
          "(new chapter 4.14; adapted: 3.2, 4.1, 5.1, 6.1 and 8)."],
         ["3.4",
          "17 December 2026",
          "Rearranged: every page is described completely in one place, with what a tap opens, its "
          "settings and its data sources. The weather page has chapter 4 of its own, the other six "
          "pages are in chapter 5; the fields of the status page have been spread there (overview in "
          "6.2). The contents list every section. Rain radar: 30 minutes on the 5-inch display and "
          "the Elecrow CrowPanel (5.1). PSRAM test on the CrowPanel as well (4.6)."],
         ["3.5",
          "23 December 2026",
          "New model: Elecrow CrowPanel 7 inch with ESP32-P4 and 1024 × 600 pixels (6.1, 7.1). Window "
          "“System information” rearranged, with processor and clocks (4.6). Length of the radar film "
          "for each model (5.1). Order when installing firmware and pictures (7.1). Added to: 2.1, "
          "4.2, 4.7, 6.5 and 9. New figures: 1, 4.2, 4.4, 4.6, 4.7, 5.6 and 6.2."],
         ["3.6",
          "25 December 2026",
          "Night mode: once woken, the display works as during the day; it only goes dark by itself "
          "(3.3). The display joins the WiFi again after every loss, and the status page counts them "
          "(9)."],
         ["3.7",
          "25 December 2026",
          "New weather page: arc of the day with time and date, Outside and Inside instead of OUT and IN, "
          "the wind on every day of the forecast; symbol and amount of rain always agree (4.1). Adapted: "
          "what opens from it (3.2, 4.2 to 4.7). The address of the location is now in the system "
          "information (2.3 and 4.6). CrowPanel with ESP32-P4: bright areas no longer flicker. New "
          "figures: cover, 1 and 4.1 to 4.7."],
         ["3.8",
          "25 December 2026",
          "The weather of the moment, painted behind the arc of the day, with movement that can be switched "
          "off and set in speed; on the CrowPanel with ESP32-P4 and the Waveshare displays with 800 × 480 "
          "pixels except the 7C (4.1 and 6.2). It needs the file littlefs.bin once as well (7.1 and 9). "
          "Outdoor humidity on the weather page, beside “Outside” like the one beside “Inside” (4.1 and "
          "4.2). Rain radar: 25 instead of 30 minutes on these Waveshare displays (5.1). Firmware and "
          "symbols also as a zip file (7.1). New figures: cover, 1, 4.1 to 4.3, 4.7 and 6.2."],
         ["3.9",
          "27 December 2026",
          "Guests in the sky of the weather page, with a section of their own on the status page (new chapter 4.8; "
          "added to: 4.1, 6.2, 7.1 and 9). Writing guests of your own: new appendix A with a reference and examples. The "
          "Waveshare 7C now shows the weather sky as well (4.1); it needs the file littlefs.bin once too (7.1). "
          "On 28 December ten more guests for rain, snow, frost, fog, gales and overcast nights, and in guest files `snow`, `fog` "
          "and `distance` (4.8, A.2 and A.3), and the weather symbols are drawn anew (4.1). “Set up WiFi again” is now in the "
          "“WiFi” section (6.4)."],
         ["3.10",
          "28 December 2026",
          "The display can be looked at and operated in a browser, also in a dashboard of Home Assistant (6.3). The drops in the "
          "symbol of a day go by the amount below it (4.1). A submarine as another guest (4.8), the strength of rain, `rain`, "
          "in guest files (A.3) and a collection of more guests in the project (A.8). The new symbols and the submarine need the "
          "file littlefs.bin as well (7.1)."],
         ["3.10.1",
          "28 December 2026",
          "The log on the status page no longer contains WiFi names, IP addresses and coordinates (6.2). On the Waveshare displays "
          "of 5 and 7 inches the clock no longer stops when memory is short. On the CrowPanel with ESP32-P4 the dot on the arc of "
          "the night no longer leaves a trail. Coming from 3.10, only the firmware is needed."],
         ["3.11",
          "28 December 2026",
          "The time zone can be set on the status page (6.2); until now it was always Central European Time. The phase of the "
          "moon is calculated a little more exactly. Coming from 3.10 or 3.10.1, only the firmware is needed."],
         ["3.12",
          "29 December 2026",
          "The Elecrow CrowPanel with ESP32-S3 now shows the weather sky (4.1) and its guests (4.8) too. The memory for it comes from "
          "the rain radar: 20 instead of 25 minutes on this display (5.1). Nothing changes on the other displays. Coming from 3.10 or "
          "later, only the firmware is needed. An empty board can now be installed from the browser (7.2). New is "
          "the description of how to connect the sensor for the indoor climate (2.8). For Home Assistant there is a ready-made dashboard (6.3)."],
         ["3.13",
          "30 December 2026",
          "Seven more guests: Noah’s Ark, dolphin, polar bear, cow, fish roll, counting sheep and sheep in woolly jumpers (4.8). "
          "Eight others now lean the right way in both directions. The search for networks on the status page takes "
          "about three seconds, until now often much longer (6.4). There and in the setup up to 32 WiFi networks can be chosen "
          "from, not 24. The Elecrow CrowPanel Advanced of 9 inches with ESP32-P4 runs with the same firmware as the one of 7 "
          "inches (6.1, 7.1). The guests need the file littlefs.bin as well (7.1)."],
         ["3.13.1",
          "31 December 2026",
          "On the displays with ESP32-P4 the sky of the weather page now reaches as far to the right of the arc as to the left "
          "(4.1), and the guests’ meadow, snow and water go on to the edge there (4.8). That needs the file littlefs.bin "
          "besides the firmware (7.1). Nothing changes on the other displays."]],
        [62.3, 121, 298.6]),

    # ============================================================================================
    H1("guestdev", "Writing your own guests", appendix=True),
    P("This appendix is for everyone who wants to write a figure of their own for the sky of the weather page (chapter "
      "{guests}). It is not programming in the usual sense: a guest is a text file that describes when it comes, how it "
      "moves and what it looks like. The display works out the formulas in it by itself. Such a file cannot reach settings, "
      "credentials or the WiFi; all it can do is paint the sky."),
    P("The quickest way is to take an example from section {gdexamples}, load it, and then change it line by line."),

    # --------------------------------------------------------------------------------------------
    H2("gdstart", "From text to guest"),
    TAB(["Format", "Use"], [
         [".json",
          "One guest. Text in UTF-8, at most 16 kB (16,384 bytes). The name of the file does not matter; what counts is the "
          "entry `id` inside it."],
         [".zip",
          "Several guests at once. The zip may contain folders; other files in it are skipped."]],
        [70, 411.9]),
    P("Any text editor will do for writing. The editor that belongs to the project is more convenient: a single page for the "
      "browser, without installation and without internet. It can also just show guests, without any display. At the top "
      "you choose English or German."),
    P("It can be downloaded from the latest release on GitHub. Open "
      "<a href=\"https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/latest\"><b>github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/latest</b></a> "
      "and click `Himmel_Gaeste_Editor.html` (7 MB) under “Assets”, then open the file in the browser. From the source, the "
      "command `python tools/guest_sim/build.py` builds it into the folder `.pio/release`."),
    FIG("guest_editor", width=215, cap="The editor with the template, a toy balloon (detail). Every change shows in the "
        "picture at once; an error is named with its place."),
    STEPS([
        "In the editor click “New guest from template”, or drag the file of an existing guest onto "
        "the page; “Load a file …” does the same. The guest comes at once, and again with “Show”. Choose the sky at the top; temperature, wind, time and date for the conditions are at the "
        "bottom.",
        "Change the text. Below the field it says “All right” with the size and the length of the visit, or the "
        "reason why the file does not work.",
        "“Save as a file” stores the file on your device.",
        "Load it on the display's status page, section “Guests in the sky”, with “Load guests”. Then click “Show” beside your "
        "guest: it comes to the weather page at once."]),
    P("A file with the same `id` replaces the previous one, even that of a guest that came with the display. When you delete "
      "yours, the original returns."),
    BOX("Loading from a script",
        "The status page uses an interface that is open to others too. `GET /api/guests` returns the list, "
        "`GET /api/guests/file?id=…` one file, `POST /api/guests` loads a file (as a form upload), and "
        "`POST /api/guests/act` with `do=on`, `off`, `show` or `del` and `id=…` switches, shows or deletes. If a web password "
        "is set, user name and password are needed here as well (chapter {creds})."),

    # --------------------------------------------------------------------------------------------
    H2("gdfile", "Structure of a file"),
    H3("Coordinates and units"),
    FIG("guest_axes", width=330, cap="The sky in the pixels a file counts in: x to the right, y downwards"),
    P("All lengths are pixels of the page with 800 × 480. The sky is `W` = 520 wide and `H` = 236 high. The CrowPanel with "
      "ESP32-P4 draws everything 1.25 times as large, and its sky is slightly wider (`W` = 551); so calculate with `W` and "
      "`H` rather than with fixed numbers. Angles are degrees, positive ones turn clockwise. Times are seconds."),
    H3("A complete example"),
    P("This is a complete guest, a toy balloon that rises and drifts with the wind:"),
    CODE(example("luftballon")),
    FIG("ex_balloon", width=200, side=True, cap="The balloon after ten seconds. Below the arc the sky is darker, and the guest "
        "with it."),
    P("This is how the display reads the file:"),
    STEPS([
        "`format`, `id` and `name` say what kind of file it is, what the guest is called internally and how it appears on the "
        "status page.",
        "`when`: it comes from 5 °C, up to wind force 4 and only by day.",
        "`start` is worked out once, when the guest comes. `rnd(120, 400)` is a random number, so every balloon starts in a "
        "different place.",
        "`each` is worked out anew for every picture. `t` is the time in seconds since it came: the balloon rises 16 pixels a "
        "second, drifts with the wind and sways by 5 pixels.",
        "`end`: as soon as this is true, the visit is over. Here the balloon has then left the picture at the top.",
        "`draw` is the drawing, from back to front: a group at the point `x`, `y`, slightly turned, in it the string and in "
        "front of it the balloon, with a colour running from top to bottom."]),
    H3("All entries"),
    TAB(["Entry", "Meaning"], [
         ["`format`", "Always 1. Required."],
         ["`id`", "1 to 24 characters from a–z, 0–9 and -. Required."],
         ["`name`", "The name shown: `{ \"de\": \"…\", \"en\": \"…\" }`, at most 60 bytes each. Umlauts count twice. Required."],
         ["`note`", "A remark for readers of the file; also allowed in shapes, parts and birds."],
         ["`when`", "When it may come (section {gdwhen}). Without this entry in every dry sky, day and night."],
         ["`weight`", "How often it comes compared with the others: above 0 up to 20, 3 if not given. Gulls have 3, the ship 2, "
          "Santa's sleigh 12."],
         ["`peak`", "Another weight on some days: `{ \"dates\": [\"08-10..08-14\"], \"weight\": 14 }`"],
         ["`behind`", "`\"clouds\"`: behind the clouds, seen only where the sky is free. `\"moon-front\"`: a dark outline in front of the "
          "moon. If not given, in front of the clouds."],
         ["`distance`", "How far away it is, 5 to 500 metres, 40 if not given. It counts in fog only: the further away the guest and the "
          "thicker the fog, the paler it is, but never below 40 %."],
         ["`start`", "Values fixed for one visit. Chance, `rnd()`, exists only here."],
         ["`functions`", "Functions of your own: `\"f(x, y)\": \"expression\"`, at most 8 values. They know `start` and the functions above them."],
         ["`choose`", "`{ \"tries\": 12, \"best\": \"expression\" }` rolls `start` 2 to 24 times and keeps the roll with the largest `best`, for "
          "example the path with the clearest view."],
         ["`each`", "Values worked out anew for every picture."],
         ["`birds`", "The build of birds (section {gdbirds})."],
         ["`parts`", "Drawings that occur several times (section {gddraw})."],
         ["`draw`", "What is drawn, from back to front. Required."],
         ["`end`", "The visit ends as soon as this is true, after 300 seconds at the latest. Required."]],
        [76, 405.9]),
    P("A name is valid from the place where it stands. It has at most 16 letters, digits and _, and must not be one the display "
      "already uses (section {gdexpr})."),
    BOX("Every picture stands alone",
        "Nothing is left of the previous picture: a picture depends only on `start` and the time `t`. So write a movement as “Where "
        "is it after t seconds?”, not as “a little further”. In return it runs at the same speed on every display."),

    # --------------------------------------------------------------------------------------------
    H2("gdwhen", "When it comes", page=True),
    P("All conditions in `when` have to be met at the same time. What is missing does not matter."),
    TAB(["Entry", "Example", "Meaning"], [
         ["`temp`", "`[30, null]`", "Outdoor temperature in °C, from and to. `null` leaves one side open: here from 30 °C."],
         ["`wind`", "`[0, 5]`", "Wind force in Beaufort, here at most 5."],
         ["`rain`", "`[2, null]`", "Rain in mm per hour, here from 2: moderate and heavy rain. Counts only while it rains; it needs `rain` in "
          "`sky`."],
         ["`sky`", "`[\"clear\", \"clouds\"]`", "`clear`, `clouds` (partly cloudy), `overcast`, `rain`, `snow`, `fog`. If not given, every dry sky; "
          "in a thunderstorm none ever comes."],
         ["`light`", "`\"day\"`", "Only by day, with `\"night\"` only at night. At dusk neither of them comes."],
         ["`hours`", "`[22, 4]`", "Time of day, here from 22:00 to before 4:00. Half hours as 17.5."],
         ["`months`", "`[11, 2]`", "Months, here November to February."],
         ["`dates`", "`[\"12-24\", \"08-10..08-14\"]`", "Up to 12 days or periods, month-day, also across New Year."],
         ["`easter`", "`[-1, 1]`", "Days around Easter Sunday, here Saturday to Monday. Whit Sunday is 49; -60 to 60 are possible."]],
        [56, 142, 283.9]),
    P("If a guest cannot come at the moment, the status page names every condition that is missing below its name. How long the "
      "breaks between two guests are is set in the section “Guests in the sky”, not in the file."),

    # --------------------------------------------------------------------------------------------
    H2("gdexpr", "Calculating"),
    P("Wherever a number can stand, an expression in quotation marks may stand as well: `\"40 + 5 * sin(90 * t)\"`."),
    TAB(["Names the display knows", ""], [
         ["`t`", "Seconds since it came"],
         ["`W`, `H`", "Width and height of the sky"],
         ["`wind`, `side`", "Wind force in Beaufort; where the wind blows to, from -1 (to the left) to 1 (to the right)"],
         ["`temp`, `month`, `night`", "Temperature in °C; month 1 to 12; 1 at night, otherwise 0"],
         ["`moon`, `moon_x`, `moon_y`", "1 when the moon is in the picture, and where"]],
        [150, 331.9]),
    TAB(["Operator", ""], [
         ["`+ - * / %`", "Basic arithmetic and remainder. A division by 0 gives 0."],
         ["`< > <= >= == !=`", "Comparisons: true is 1, false is 0."],
         ["`&& || !`", "and, or, not"],
         ["`a ? b : c`", "`b` if `a` is true, otherwise `c`"]],
        [150, 331.9]),
    TAB(["Function", "Result"], [
         ["`sin(a)`, `cos(a)`", "Sine and cosine of an angle in degrees"],
         ["`acos(v)`, `atan2(y, x)`", "Angle in degrees; `atan2` gives the direction of a movement"],
         ["`sqrt(v)`, `abs(v)`, `floor(v)`", "Square root, absolute value, number rounded down"],
         ["`min(a, b)`, `max(a, b)`", "the smaller, the larger value"],
         ["`clamp(v, a, b)`", "`v`, but not below `a` and not above `b`"],
         ["`mix(a, b, v)`", "from `a` (at v = 0) to `b` (at v = 1)"],
         ["`linear(a, b, v)`", "0 before `a`, 1 after `b`, evenly in between"],
         ["`smooth(a, b, v)`", "the same with a soft start and end – for everything that sets off and brakes"],
         ["`rnd(a, b)`", "Random number, only in `start`"],
         ["`hash(n)`", "0 to 1, one fixed number for every whole number `n`, different on every visit"],
         ["`noise(v)`", "0 to 1, a gentle up and down along `v`"],
         ["`pick(n, a, b, …)`", "`a` for n = 0, `b` for 1 and so on, up to 8 values, then from the start again"],
         ["`shade(color, 0.7)`", "the same colour darker, above 1 lighter"],
         ["`blend(a, b, 0.5)`", "two colours mixed"],
         ["`open(x, y)`", "0 to 1: how much can be seen there, little behind the clock"],
         ["`glare(x, y)`", "0 to 1: how bright the clouds behind it are"]],
        [150, 331.9]),
    P("Write colours as `#rrggbb`, also in the middle of an expression, and there without quotation marks of their own: "
      "`\"pick(rnd(0, 2), #ff4a52, #2c8cd8)\"`."),

    # --------------------------------------------------------------------------------------------
    H2("gddraw", "Drawing"),
    FIG("guest_elements", width=481.9, cap="The elements a guest is made of"),
    P("Every entry in `draw` is an object with exactly one of these elements:"),
    TAB(["Element", "Meaning"], [
         ["`\"fill\": [x, y, x, y, …]`", "Area with these corners, at least three"],
         ["`\"line\": [x, y, x, y, …]`, `\"width\"`", "Line through these points, `width` wide"],
         ["`\"oval\": [x, y, rx, ry, turn]`", "Ellipse around x, y; the turn may be left out"],
         ["`\"glow\": [x, y, r]`", "Lamp with a bright core"],
         ["`\"wash\": [x, y, r]`", "soft light on the surroundings"],
         ["`\"trail\": [x, y, direction]`, `\"length\"`", "Vapour trail. It starts at x, y and reaches back 10 to 1000 pixels against the direction of "
          "flight."],
         ["`\"group\": [ … ]`", "Several together: `at` [x, y] moves, `scale` enlarges (one number or [x, y]), `turn` turns, `alpha` fades, "
          "`set` works out values of its own."],
         ["`\"repeat\": [ … ]`, `\"times\"`", "The same 1 to 64 times; `times` is a fixed number. The counter is called `i` or as given in `as`, and "
          "starts at 0. `set` works out values for each piece, `if` leaves pieces out."],
         ["`\"use\": \"leg\"`, `\"with\"`", "A drawing from `parts`, with its values"],
         ["`\"bird\"`, `\"solid\"`", "Birds and bodies in space (sections {gdbirds} and {gdsolid})"]],
        [180, 301.9]),
    P("In addition there are entries that apply to nearly all of them:"),
    TAB(["Entry", "Meaning"], [
         ["`color`", "One colour or two: from top to bottom, for lines from start to end. Required for every area, line, ellipse and "
          "light."],
         ["`alpha`", "Opacity from 0 to 1, also one or two; one for groups, birds and bodies."],
         ["`light`", "If not given, the colours follow the light of the sky: dimmed in the evening, dark at night. `\"own\"` shines by itself, "
          "`\"shade\"` lies in the shade, `\"high\"` flies so high that the sun still reaches it in the evening. `glow` and `wash` always "
          "shine."],
         ["`round`", "2 to 4 turns the corners of `fill` and `line` into a smooth curve."],
         ["`if`", "Draw only if the expression is true."]],
        [76, 405.9]),
    H3("Curves, mirroring, bending"),
    P("Instead of single points, `fill` and `line` may contain a curve. This one has 20 points for v from 0 to 1:"),
    CODE('{ "line": [{ "v": [0, 1, 20], "x": "300 * v", "y": "9 * sin(360 * v)" }], "width": 1, "color": "#ffffff" }'),
    P("Draw animals and vehicles only once, looking to the right. With `\"scale\": [\"d\", 1]` and `d` = -1 the same drawing "
      "walks to the left."),
    P("`warp` in a group bends everything in it, such as a flag in the wind: `[\"x\", \"y + 3 * sin(9 * x - 200 * t)\"]` moves every "
      "point."),
    H3("Parts that occur several times"),
    P("`parts` holds a drawing once, with the names of the values it needs. `use` puts it in place:"),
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
    H2("gdbirds", "Birds"),
    P("Birds have a model of their own with beating wings. `birds` describes the build in parts of the wingspan, `bird` in `draw` "
      "lets one fly. The complete example is the stork in section {gdexamples}."),
    TAB(["Build in `birds`", "Meaning"], [
         ["`wing`", "3 to 6 rows from the body to the tip: how far out (0 to 1), leading edge, trailing edge"],
         ["`wrist`", "Where the wing bends, 0 to 1"],
         ["`wing_color`", "One colour for each piece between two rows of `wing`"],
         ["`body`", "2 to 9 rows from the tail to the beak: place along the body, radius"],
         ["`color`", "Two colours: upper side and underside"],
         ["`tail`, `tail_color`", "[length, width] of a tail fan; may be left out"],
         ["`glide`", "Angle of the inner and the outer wing when gliding"],
         ["`flap`", "How far both swing when beating"],
         ["`through`", "How much light shines through the wings, 0 to 1"]],
        [130, 351.9]),
    TAB(["Flight in `draw`", "Meaning"], [
         ["`bird`, `at`, `span`", "Name from `birds`, place [x, y] and wingspan in pixels"],
         ["`heading`", "Direction of flight: 0 to the right, 90 away from the viewer, 180 to the left"],
         ["`bank`", "Bank to the right, in degrees"],
         ["`view`", "From which angle below it is seen; 40 if not given"],
         ["`beat`", "Position of the wings, 360 for one beat: `\"900 * t\"` is 2.5 beats a second"],
         ["`flap`", "1 beats, 0 glides, in between a transition; 1 if not given"],
         ["`shade`", "below 1 darker"]],
        [130, 351.9]),

    # --------------------------------------------------------------------------------------------
    H2("gdsolid", "Bodies in space"),
    P("`solid` draws flat faces and round bodies that turn in space and catch the light as they do, such as a glider or a parcel. "
      "In it x points forward, y to the right and z up; 1 is as long as `size`."),
    TAB(["Entry", "Meaning"], [
         ["`at`, `size`", "Place [x, y] and size in pixels. Both are required."],
         ["`heading`, `bank`, `view`", "As for birds, for everything that flies"],
         ["`\"tumble\": [a, b, c]`", "Instead of them, for everything that tumbles. At rest x points to the right, y away from the viewer and z up; `c` "
          "turns about the vertical axis, `b` tilts, `a` turns in the plane of the picture."],
         ["`sort`", "`true` draws the farthest first, for up to 128 shapes. Otherwise the order in the file applies."]],
        [150, 331.9]),
    TAB(["Allowed in `solid`", "Meaning"], [
         ["`\"face\": [[x, y, z], …]`", "Area with 3 to 8 corners in one plane; `through` from 0 to 1 lets light through (0.35 if not given)"],
         ["`\"body\": [[x, r], …]`", "Round body: 2 to 9 radii along x, such as a fuselage"],
         ["`\"rod\": [[x, y, z], …]`, `\"width\"`", "Rod or rope through 2 to 8 points"],
         ["`\"glow\": [x, y, z, r]`", "Lamp"],
         ["`\"repeat\"`", "as above"]],
        [180, 301.9]),

    # --------------------------------------------------------------------------------------------
    H2("gdexamples", "Examples", page=True),
    P("Together with the toy balloon in section {gdfile} these five guests show nearly everything that is possible. They run just as "
      "printed here. The duck family and the stork already come with the display; the others are files in the project's folder "
      "`guests`. More guests to download are collected there, together with the rules for adding one of your own. Indents and line breaks do not matter to the display."),
    H3("Paper plane: functions of your own and a flight path"),
    FIG("ex_plane", width=200, side=True, cap="In the middle of the loop: the nose always points where it flies."),
    CODE(example("papierflieger")),
    P("`px(s)` and `py(s)` say where the plane is after s seconds. Because they are functions, one can also ask for the place 0.1 "
      "seconds later; `atan2` turns that into the direction of the nose. `smooth` lets the angle `turned` grow from 0 to 360 degrees "
      "in 3.2 seconds, and that is the loop. The outer group mirrors everything with `d` when it comes from the right."),
    H3("Sky lanterns: many things alike, and light"),
    FIG("ex_lanterns", width=200, side=True, cap="The lanterns rise one after the other and grow smaller with distance."),
    CODE(example("himmelslaternen")),
    P("`repeat` draws up to ten lanterns, `if` leaves out those that do not exist on this visit or have not set off yet. `hash(i)` gives "
      "each its fixed place. With `s` each has a time of its own, which starts 2.5 seconds after the one before. `noise` makes the "
      "flame flicker, `\"light\": \"own\"` makes the paper shine."),
    H3("Duck family: using parts again"),
    FIG("ex_ducks", width=200, side=True, cap="One drawing, two sizes and two sets of colours"),
    CODE(example("ducks")),
    P("The duck stands once in `parts` and gets its colours through `with`. The ducklings follow 21 pixels apart, and with `noise` they "
      "catch up at times and fall behind at others. The water lies in front as a half-transparent area. `seen` fades everything in at "
      "the start and out at the end."),
    H3("Stork with a bundle: a bird"),
    FIG("ex_stork", width=200, side=True, cap="Legs, beak and bundle are drawn over the bird."),
    CODE(example("stork")),
    P("`beat` runs at 560 degrees a second, a good one and a half beats. `flap` changes between beating and gliding with `noise`. The "
      "bundle hangs in a group of its own, whose `turn` swings."),
    H3("Present on a parachute: a body in space"),
    FIG("ex_present", width=200, side=True, cap="The parcel turns below the parachute; the light falls on each side differently."),
    CODE(example("geschenk")),
    P("The bottom and four equal sides make the parcel. The corners of side k are at 90 · k degrees. `tumble` tilts it by 24 degrees "
      "towards the viewer and turns it by 40 degrees a second. With `sort` the sides in front cover those behind. It comes only from 1 "
      "to 26 December."),

    # --------------------------------------------------------------------------------------------
    H2("gdlimits", "Limits and error messages"),
    P("The limits make sure that no guest slows the display down. When loading, it plays the file four times as a trial and names the "
      "limit that is exceeded."),
    TAB(["For one picture", "at most", "For the file", "at most"], [
         ["Shapes", "800", "Size", "16,384 bytes"],
         ["Points", "2,000", "Names", "160"],
         ["Calculating steps", "30,000", "Functions", "64, 8 within one another"],
         ["Points of one shape", "48", "all expressions together", "3,000 steps"],
         ["Groups within one another", "8", "one visit", "300 seconds"],
         ["", "", "Memory", "64 kB"]],
        [130, 90, 150, 111.9]),
    P("What lies outside the sky does not count as a shape, but calculating it does. `round` multiplies the points: an area with 12 "
      "corners and `\"round\": 4` has 48."),
    TAB(["Message", "What to do"], [
         ["line …, column …: no valid JSON",
          "Usually a comma, a bracket or a quotation mark is missing just before it, or there is a comma too many after the last "
          "entry."],
         ["unknown entry “…”",
          "A typing error, or the entry does not belong to this element. The message lists all that are allowed."],
         ["“…” is missing",
          "A required entry is missing, often `color` or `width`."],
         ["“…” is taken already",
          "The name is one the display knows, or you have used it before."],
         ["rnd() only works in \"start\"",
          "Use `hash(n)`, or work out the random value in `start`."],
         ["times: a whole number from 1 to 64",
          "`times` cannot be an expression. Write down the largest number and leave out the rest with `if`."],
         ["is not reached within 300 s",
          "`end` is never true. Check signs and direction; in the trial the wind also blows from the other side."],
         ["there is never anything to be seen",
          "The guest stays outside the sky, or an `if` is never true."],
         ["calculates too much for a picture after … s",
          "Fewer repetitions, or work out values once with `set` and `each` instead of at every corner."],
         ["too much for the memory",
          "Too many elements; each takes 300 to 400 bytes with its values. Write what is alike only once, with `repeat` or as a part in `parts`."]],
        [160, 321.9]),

    # --------------------------------------------------------------------------------------------
    H2("gdtips", "Tips"),
    TAB(["Topic", "Advice"], [
         ["Room", "The clock covers about x 145 to 385 and y 100 to 215. The upper third and both sides can be seen well."],
         ["Coming and going", "Let it start outside, at x = -20 or `W + 20` for instance, and end only when it is outside again. If it vanishes in "
          "the middle of the sky, it looks like a fault."],
         ["Size and speed", "30 to 60 pixels are a good size, 20 to 40 a second a calm speed. The displays with 800 × 480 show about 12 pictures a "
          "second, the CrowPanel with ESP32-P4 nearly 30; what is fast jerks on the smaller ones."],
         ["Flying away", "Birds and aircraft are seen from below. What is farther away therefore stands lower in the sky: `\"y0 + sin(40) * away\"` "
          "at `view` 40. With a minus it would fly backwards."],
         ["Turns", "Whoever flies a turn banks first and then turns, the faster the steeper the bank. Template: `glider`"],
         ["Traces", "What stays behind – a puddle, an egg – does not belong into the group that moves, or it walks along."],
         ["On the ground", "Whoever walks needs ground. `dog` and `cat` bring a strip of meadow along that fades in and out."],
         ["Templates", "The guests that come with the display are files like yours. “File” on the status page downloads them. Good to learn from are "
          "`meteor` (short), `kite` (curves), `gulls` (birds), `glider` (body), `camels` (legs) and `airliner` (`choose`, `trail`)."]],
        [100, 381.9]),
]

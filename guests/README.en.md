# Guests for the sky

[Deutsch](README.md)

Small animations that pass the sky behind the clock now and then. This folder collects those that do **not** come with the
display: pick the ones you like, and add your own. The [44 guests it brings with it](../README.en.md#guests-in-the-sky) are not here.

A guest is one JSON file without program code. It says when it comes, how it moves and what it looks like. It can reach
nothing on the display but the picture of the sky.

- [Loading a guest](#loading-a-guest) · [Seeing one on the PC](#seeing-one-on-the-pc) · [The collection](#the-collection) ·
  [Writing your own](#writing-your-own) · [Adding yours to this folder](#adding-yours-to-this-folder)

## Loading a guest

1. Download the `.json` file: open it here and choose the download of the raw file.
2. On the status page of your display, in the section "Guests in the sky", choose the file under "Load guests". Several at once
   or a `.zip` with several work as well.
3. "Show" lets it come at once. Otherwise it comes when the weather suits it.

It needs a display with the animated sky: Waveshare 5", 7" or 7C with 800×480, or a CrowPanel (the one with
ESP32-S3 from version 3.12 on). There is room for 32 guests of your own, 160 kB together. An update of the display keeps them.

If the display refuses a file because it does not know an entry in it, its firmware is older than the guest: update the display
first.

## Seeing one on the PC

What a guest looks like and how it moves can be seen on the PC as well, without a display:

1. Download the editor: [Himmel_Gaeste_Editor.html](https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/latest/download/Himmel_Gaeste_Editor.html) (7 MB). It is a single page that runs without
   installation and without the internet. English or German is chosen at the top.
2. Open the file in a browser and drag one or more `.json` files onto the page. The guest comes at once, and again with
   "Show" in the list.
3. Choose the sky above the picture, and temperature, wind, time and date further down. The list says whether the guest would come
   in this weather, or what keeps it away.

The guests that come with the display as files are in it already. How smoothly a guest runs is seen on the display only.

## The collection

<!-- gallery: made by tools/guest_sim/gallery.py -->

| | |
|---|---|
| <img src="pictures/counting-sheep.webp" width="332" alt="Counting sheep"> | **Counting sheep**<br>clear or cloudy or overcast · by night · 23 to 4 h<br>*For those who are still awake&#58; three sheep jump over the fence on a cloud. The fourth looks at it, walks round, lies down and falls asleep first.*<br>[counting-sheep.json](counting-sheep.json), 7.2 kB |
| <img src="pictures/cow.webp" width="332" alt="Cow in the storm"> | **Cow in the storm**<br>clear or cloudy or overcast or rain · wind force from 9<br>*A storm carries her along behind her bucket. She looks back, chews and does not mind. The hen behind her does.*<br>[cow.json](cow.json), 8.9 kB |
| <img src="pictures/dolphin.webp" width="332" alt="Dolphin and calf"> | **Dolphin and calf**<br>rain · wind force up to 7 · rain from 2 mm/h<br>*A fin circles the rubber duck, but it is no shark. The dolphin leaps over the clock. Its calf wants to do that too, and it is the duck that flies.*<br>[dolphin.json](dolphin.json), 11.9 kB |
| <img src="pictures/fish-roll.webp" width="332" alt="Gull and fish roll"> | **Gull and fish roll**<br>clear or cloudy or overcast · by day · from 5 °C · wind force up to 7<br>*Someone sits on the quay with a fish roll, and a gull is faster. There is a second roll in the bag, and there is a second gull.*<br>[fish-roll.json](fish-roll.json), 10.1 kB |
| <img src="pictures/ark.webp" width="332" alt="Noah&&#35;x27;s Ark"> | **Noah&&#35;x27;s Ark**<br>rain · wind force up to 8 · rain from 8 mm/h<br>*Only in a real downpour. The elephant bails out, two giraffes look through the roof, and two penguins who are late paddle after them in a tub.*<br>[ark.json](ark.json), 11.3 kB |
| <img src="pictures/papierflieger.webp" width="332" alt="Paper plane"> | **Paper plane**<br>dry · by day · wind force up to 4<br>[papierflieger.json](papierflieger.json), 0.9 kB |
| <img src="pictures/ice-fishing.webp" width="332" alt="Polar bear ice fishing"> | **Polar bear ice fishing**<br>clear or cloudy or overcast · by night · up to -5 °C · wind force up to 6<br>*He nods off over his rod, something bites, and it is a boot. It fits. The fish has a look at that as well.*<br>[ice-fishing.json](ice-fishing.json), 10.6 kB |
| <img src="pictures/geschenk.webp" width="332" alt="Present on a parachute"> | **Present on a parachute**<br>dry · wind force up to 5 · 1 December to 26 December<br>[geschenk.json](geschenk.json), 1.6 kB |
| <img src="pictures/woolly-jumpers.webp" width="332" alt="Sheep in woolly jumpers"> | **Sheep in woolly jumpers**<br>clear or cloudy or overcast or rain · by day · up to 12 °C · 4 June to 20 June<br>*Cold days in June, when the sheep have just been shorn, are called Schafskälte in Germany. Two have dressed for it, the third one shivers until it is thrown a hat.*<br>[woolly-jumpers.json](woolly-jumpers.json), 9.4 kB |
| <img src="pictures/himmelslaternen.webp" width="332" alt="Sky lanterns"> | **Sky lanterns**<br>clear or cloudy · by night · wind force up to 3<br>[himmelslaternen.json](himmelslaternen.json), 0.9 kB |
| <img src="pictures/luftballon.webp" width="332" alt="Toy balloon"> | **Toy balloon**<br>dry · by day · from 5 °C · wind force up to 4<br>[luftballon.json](luftballon.json), 0.6 kB |

<!-- end of the gallery -->

Toy balloon, paper plane, sky lanterns and the present are explained line by line in appendix A of the
[user manual](../docs/WeatherDisplay_UserManual.pdf).

## Writing your own

Take a file from here, change it, load it, look at it. The display checks each file before it takes it and names the place of a
mistake. Everything a file can contain is in [docs/GUEST_FILES.md](../docs/GUEST_FILES.md); the user manual has the same with pictures.

The easiest way is the editor [on the PC](#seeing-one-on-the-pc): it shows every change at once and names the place of a mistake.
"New guest from template" gives you a start, "Save as a file" stores the result. To build the editor from the
source, run `python tools/guest_sim/build.py`; it needs Python with Pillow, g++, and one build of the firmware.

## Adding yours to this folder

Send a pull request with your `.json` file in `guests/`, or open an issue and attach the file. The picture and the list
above are made when it is taken in, you need not touch them.

**What it has to be**

- **Your own work.** Draw it yourself. No characters from films, books or games, no logos or brands, nothing traced from someone
  else's picture.
- **Friendly.** The display hangs in homes where children look at it: nothing hurtful, frightening or political, no
  advertising, no texts.
- **Calm.** No flashing and no quick change between light and dark. It should come from outside the sky, or fade in, and leave
  the same way.
- **At the right time.** Say in `when` which weather, season or time of day suits it. What comes on some days only can come more
  often then (`weight`).

**What the file needs**

- Its name is its `id`: `toy-boat.json` for `"id": "toy-boat"`, only a–z, 0–9 and -, and not the id of another guest.
- A name in German and in English. If you are not sure of one of them, say so in the pull request.
- At most 16 kB, and within the other [limits](../docs/GUEST_FILES.md#limits).
- If you like, a `note`, for example with your name. It is shown in the list above, in both languages if you write it like the name: `"note": { "de": "…", "en": "…" }`.

`python tools/guest_sim/gallery.py --check` tests most of this; it needs Python with Pillow, and Edge or Chrome.

**Licence.** Guests are published under the [licence of the project](../LICENSE.md), free for everything that is not commercial. Please
read the paragraph "Contributions" there before you send one.

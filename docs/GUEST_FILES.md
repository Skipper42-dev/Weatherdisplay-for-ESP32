# Guest files: animations for the sky of the weather page

A guest is something small that passes the sky behind the arc now and then: gulls, a glider, a camel
caravan on a hot day. Four of them are part of the firmware (ISS, the planets' names, northern lights,
fireworks). All others are files, and anyone can add more without building a firmware.

A guest file is a JSON text of at most 16 kB. It says when the guest comes, how it moves and what it
looks like. It holds no program code: the display calculates its expressions, and nothing in a file can
reach anything but the picture of the sky.

- [Loading one](#loading-one) · [Writing one](#writing-one) · [The file](#the-file) ·
  [When it comes](#when-it-comes) · [Expressions](#expressions) · [Drawing](#drawing) · [Birds](#birds) ·
  [Bodies in space](#bodies-in-space) · [Limits](#limits) · [Tips](#tips)
- For users the same is in appendix A of both manuals, with pictures, six explained examples and the error
  messages. Four of the examples are files of the collection in [guests/](../guests/README.en.md): toy balloon, paper plane, sky
  lanterns, present on a parachute. The other two, duck family and stork, come with the display (`data/guests`).

Boards: CrowPanel Advanced 7" and 9" with ESP32-P4 (1024×600), and with 800×480 Waveshare's 5", 7" and 7C and the
CrowPanel Advance 7" with ESP32-S3 (environments `dsi1024p4`, `dsi1024p4_v1`, `rgb800`, `rgb800c`,
`rgb800e_120M`). The others have no animated sky.

## Loading one

Status page, card **Gäste am Himmel** (Guests in the sky): choose one or more `.json` files, or a `.zip`
with several. Each file is checked, tried out and kept on its own. The display does not restart and no
filesystem image is needed. The card lists all guests, says why one does not come at the moment, and
switches them off, shows them at once, hands out their files or deletes them.

| Where | What | Deleted by |
|---|---|---|
| in the firmware | the four named above | cannot be, only switched off |
| `/guests/<id>.json` | the files of `data/guests`, part of the filesystem image | cannot be, only switched off |
| `/plugins/<id>.json` | the user's own | the button in the list |

An own file with the `id` of a shipped one takes its place until it is deleted. Room: 32 own files,
160 kB together, and 96 guests in the list with those of the firmware and the image (`GUESTS_OWN`,
`GUESTS_OWN_KB`, `GUESTS_ALL` in `include/guest_store.h`). Only the one that is on its way is in memory, so
their number does not slow anything down; each just comes more rarely. A new filesystem image does not cost them: the display holds them in memory meanwhile
and writes them back.

The same over HTTP: `GET /api/guests` (the list), `GET /api/guests/file?id=…`, `POST /api/guests` (one
file as a form upload), `POST /api/guests/act` with `do=on|off|del|show` and `id=…`.

## Writing one

`Himmel_Gaeste_Editor.html` is one page for any browser, to download from the
[latest release](https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/releases/latest/download/Himmel_Gaeste_Editor.html);
it speaks English and German. `python tools/guest_sim/build.py` makes it in `.pio/release`.
It shows the sky of both sizes with all guests of `data/guests`, plays the `.json` files dragged onto it, and
has an editor: a change is seen at once, a mistake is named with its place. "New guest from template" starts with a toy
balloon. The page can save the result as a file for the display.

`python tools/guest_sim/check.py` plays all files of `data/guests` in the display's code and in the
browser's and compares every shape, those of the collection in `guests/` as well. A file added to `data/guests` also comes with the next filesystem image, one
in `guests/` does not: that folder is for guests to choose from, with a gallery and the rules for adding one
([guests/README.en.md](../guests/README.en.md)). `python tools/guest_sim/gallery.py` makes the gallery.

```json
{
  "format": 1,
  "id": "luftballon",
  "name": { "de": "Luftballon", "en": "Toy balloon" },
  "when": { "temp": [5, null], "wind": [0, 4], "light": "day" },

  "start": { "x0": "rnd(120, 400)", "p": "rnd(0, 360)" },
  "each":  { "x": "x0 + side * wind * 3 * t + 5 * sin(60 * t + p)", "y": "H + 20 - 16 * t" },
  "end": "y < -60",

  "draw": [
    { "at": ["x", "y"], "turn": "8 * cos(60 * t + p)", "group": [
      { "line": [0, 17, 2, 34, 0, 51], "round": 4, "width": 0.6, "color": "#e8e8e8" },
      { "oval": [0, 0, 13, 16], "color": ["#ff4a52", "#a2232a"] }
    ] }
  ]
}
```

## The file

Lengths are pixels of the page with 800×480. The sky is `W` = 520 wide and `H` = 236 high, x to the right,
y **down**, 0, 0 at the top left. The CrowPanel P4 draws everything 1.25 times as large; its sky is a
little wider (`W` = 532). Angles are degrees, positive ones clockwise on the screen. Times are seconds.

| Entry | Meaning |
|---|---|
| `format` | 1 |
| `id` | 1 to 24 characters of a–z, 0–9 and -; also the name of the file on the display |
| `name` | `{ "de": …, "en": … }`, at most 60 bytes each |
| `note` | a remark for whoever reads the file; also allowed in shapes, parts and birds. That of the file is shown in the list of the collection [`guests/`](../guests/README.en.md) and may be given in both languages there, like `name` |
| `when` | when it may come, see below; without it, on any dry day and night |
| `weight` | how often, compared with the others that may come: above 0 up to 20, 3 if not said. Gulls have 3, the ship 2, the sleigh on Christmas Eve 12 |
| `peak` | `{ "dates": […], "weight": … }`: another weight on some days, as for the shooting stars in August |
| `behind` | `"clouds"`: behind the clouds, seen only where the sky is clear or dark. `"moon-front"`: a dark outline where it passes the moon. Without it: in front of the clouds |
| `distance` | how far away it is, 5 to 500 metres, 40 if not said. Matters in fog only: the further away and the thicker the fog, the paler it is, but never below 40 % |
| `start` | values fixed once for each visit, the only place for chance |
| `functions` | own functions, `"f(x, y)": "expression"`, at most 8 arguments. They know `start` and the functions above them |
| `choose` | `{ "tries": 12, "best": "expression" }`: draws the values of `start` 2 to 24 times and keeps those with the highest `best` |
| `each` | values worked out anew for each picture |
| `birds` | the build of birds, see below |
| `parts` | drawings to be used several times: `"leg": { "with": ["x"], "set": {…}, "draw": […] }` |
| `draw` | what is drawn, from the back to the front |
| `end` | the visit is over as soon as this is true, after 300 s at the latest |

`format`, `id`, `name`, `draw` and `end` are required. A name can be used from the place on where it is
defined. It has at most 16 letters, digits and `_`, and must not be one of those the display defines.

A picture depends on the values of `start` and on the time `t` alone; nothing else is remembered from one
picture to the next. So a movement is written as "where is it after t seconds", not as "a bit further".

## When it comes

All conditions given in `when` must be met.

| Entry | Example | Meaning |
|---|---|---|
| `temp` | `[30, null]` | 30 °C or more outside; `null` leaves a side open |
| `wind` | `[0, 5]` | up to force 5 on the Beaufort scale |
| `rain` | `[2, null]` | 2 mm/h of rain or more: moderate and heavy rain. Drizzle has about 0.3, a downpour 10 and more. Counts only while it rains; `sky` has to contain `rain` |
| `sky` | `["clear", "clouds"]` | of `clear`, `clouds`, `overcast`, `rain`, `snow`, `fog`; without it every dry sky. Never in a thunderstorm |
| `light` | `"day"` | or `"night"`; neither of them comes in the twilight |
| `hours` | `[22, 4]` | from 22:00 until before 4:00 |
| `months` | `[11, 2]` | November to February |
| `easter` | `[-1, 1]` | whole days from Easter Sunday, here Saturday to Monday; −60 to 60. Rose Monday is −48, Whit Sunday 49 |
| `dates` | `["12-24", "08-10..08-14"]` | at most 12, month-day; also over New Year |

How long the pauses between guests are is set in the same card (off, rarely, normal, often).

## Expressions

Wherever a number is wanted there may be an expression in quotes: `"40 + 5 * sin(90 * t)"`.

| | |
|---|---|
| Known | `t` seconds since it came, `W`, `H`, `wind` force, `side` where the wind blows to, −1 left to 1 right, `temp` °C, `night` 0 or 1, `month` 1–12, `moon` 1 if it is in the picture, `moon_x`, `moon_y` |
| Operators | `+ - * / %`, `< > <= >= == !=`, `&& \|\| !`, `a ? b : c`, brackets. True is 1. A division by 0 gives 0 |
| Angles | `sin cos` take degrees, `acos atan2(y, x)` give them |
| Numbers | `sqrt abs floor min(a, b) max(a, b) clamp(v, a, b)`, `mix(a, b, v)` from a to b for v from 0 to 1 |
| Ramps | `linear(a, b, v)` 0 before a, 1 after b, straight in between; `smooth(a, b, v)` the same with soft ends |
| Chance | `rnd(a, b)` in `start` only; `hash(n)` 0..1, a fixed number for each whole n, another in each visit; `noise(v)` 0..1, a smooth hill and dale along v |
| Choice | `pick(n, a, b, …)`: a for n = 0, b for 1 and so on, up to 8, then from the start again |
| Colours | `"#rrggbb"`, `shade(colour, 0.7)` darker, `blend(a, b, 0.5)` mixed |
| The sky | `open(x, y)` 0..1, how much is to be seen there (little behind the clock); `glare(x, y)` 0..1, how bright the clouds behind it are |

## Drawing

Each entry of `draw` is an object with exactly one of these:

| Entry | Meaning |
|---|---|
| `"fill": […]` | an area with the corners `[x, y, x, y, …]` |
| `"line": […]`, `"width"` | a line through these points |
| `"oval": [x, y, rx, ry, turn]` | an ellipse; `turn` may be left out |
| `"glow": [x, y, r]` | a lamp |
| `"wash": [x, y, r]` | soft light on what is around |
| `"trail": [x, y, direction]`, `"length"` | what an airliner leaves behind it: two lines that spread into one and break up. It begins at x, y and reaches back against the direction of flight, 10 to 1,000 long |
| `"bird"`, `"solid"` | see below |
| `"group": […]` | several together: `at` [x, y], `scale` (one value or [x, y]), `turn`, `alpha`, `set` |
| `"repeat": […]`, `"times"` | 1 to 64 times, a plain number and no expression; `as` names the counter (`i`), `set` works out values for each, `if` skips some |
| `"use": "leg"`, `"with": { "x": 4 }` | a drawing from `parts` |

- `color`: one, or two from top to bottom (for a line: from its start to its end); required for all but
  `group`, `repeat`, `use`, `bird` and `solid`. `alpha`: 0 to 1,
  likewise one or two; one for a `group`, `bird` or `solid`.
- `light`: colours follow the light of the sky, darker at dusk and at night. `"own"` for what shines by
  itself, `"shade"` for what the sun does not reach, `"high"` for what is so far up that the sun still shines
  there in the evening. `glow` and `wash` always shine.
- `if`: drawn only when true.
- `round`: 2 to 4 makes a curve through the corners of a `fill` or `line`.
- A curve in place of points: `{ "v": [0, 1, 20], "x": "300 * v", "y": "9 * sin(360 * v)" }`, 20 points for v from
  0 to 1. It may stand between other points.
- `scale: ["d", 1]` with `d` = −1 turns a drawing round, so one is enough for both directions. `turn` in the same group is turned
  round with it: leave `d` out of it, or the guest leans the wrong way in one of the two directions. A slope taken from the
  sky (`atan2` of the path) is the exception, it needs `d *`.
- `warp` in a group bends all in it: `["x + 3 * sin(9 * y + 200 * t)", "y"]` moves each point.

## Birds

`birds` describes the build, in parts of the span; `bird` in `draw` lets one fly.

```json
"birds": { "gull": {
  "wing": [[0, 0.055, -0.075], [0.45, 0.085, -0.045], [1, -0.05, -0.062]],
  "wrist": 0.45, "wing_color": ["#d8dce3", "#42444a"],
  "body": [[-0.215, 0.032], [0, 0.048], [0.212, 0.005]], "color": ["#fafafa", "#cdd2da"],
  "glide": [13, -21], "flap": [24, 22], "through": 0.75 } }
```

- `wing`: 3 to 6 rows from the body to the tip: how far out (0 to 1), front edge, rear edge. `wing_color` has
  one colour for each piece between two rows. `wrist`: where the wing bends.
- `body`: 2 to 9 rows of [along, radius] from tail to beak. `color`: above and below.
- `tail` [length, width] with `tail_color`: a fan, as a buzzard has.
- `glide`: the angles of the inner and outer wing at rest. `flap`: how far they swing. `through`: how much light
  shines through the wings, 0 to 1.

`{ "bird": "gull", "at": ["x", "y"], "span": 40, "heading": …, "bank": …, "view": 36, "beat": …, "flap": …,
"shade": … }`: `heading` 0 to the right, 90 away from the viewer, 180 to the left; `bank` to its right;
`view` from how far below it is seen; `beat` the phase of the wings, 360 for one beat, so `"900 * t"` is 2.5
beats a second; `flap` 1 beating to 0 gliding; `shade` 1, less makes it darker.

## Bodies in space

`solid` draws flat faces and round bodies that turn in space and catch the light:

`{ "at": ["x", "y"], "size": 78, "heading": …, "bank": …, "view": 40, "solid": [ … ] }`

In it x points forward, y to its right, z up, and 1 is as long as `size`. The angles are those of birds. For
something that tumbles there is `"tumble": [a, b, c]` instead: at rest x points to the right, y away from the
viewer and z up; `c` turns it about its upright axis, then `b` tips it over, then `a` turns it in the plane of
the picture.

| In `solid` | |
|---|---|
| `"face": [[x, y, z], …]` | 3 to 8 corners in one plane; `through` 0 to 1 as for a wing |
| `"body": [[x, r], …]` | 2 to 9 radii along x, a fuselage |
| `"rod": [[x, y, z], …]`, `"width"` | 2 to 8 points |
| `"glow": [x, y, z, r]` | a lamp |
| `"repeat"` | as above |

They are drawn in the order of the file. `"sort": true` draws the far ones first, for up to 128 shapes.

## Limits

They keep a file from slowing the display down. The status page and the simulation try a file for four
visits before they take it, and name the limit it breaks.

| For one picture | | For the file | |
|---|---|---|---|
| shapes | 800 | size | 16,384 bytes |
| points | 2,000 | names | 160 |
| steps of calculation | 30,000 | functions | 64, 8 deep |
| points of one shape | 48 | expressions together | 3,000 steps |
| groups in groups | 8 | one visit | 300 s |
| | | memory | 64 kB; an element with its values takes 300 to 400 bytes |

A part drawn outside the sky does not count as a shape, but its calculation does.

## Tips

- The clock is in the middle, about x 145 to 385 and y 100 to 215. What passes there is hidden behind it.
  Good places are the upper third and both sides; the horizon is y = `H`.
- Let it start outside, `x` = −20 or `W + 20`, and `end` when it is outside again. A guest that is cut off
  in the middle of the sky looks like a fault.
- 30 to 60 pixels are a good size, and 20 to 40 pixels a second a calm speed. The 800×480 displays show some
  12 pictures a second: what moves fast jerks there.
- Birds and bodies are seen from below. So what is further away stands **lower** in the sky: with `away` pixels
  away from the viewer and `view` 40, `y` is `"y0 + sin(40) * away"`. With a minus it flies backwards.
- What flies a curve leans over first and turns as fast as it leans: see `veer`, `ahead` and `aside` in `glider`.
- Many similar things: `repeat` with `hash(i)` for what differs between them. A number that changes from visit to
  visit: `times` with the largest, and `"if": "i < n"`.
- What a guest leaves behind (a puddle, an egg, a heap of earth) goes outside the group that moves, at a place
  worked out in `start`; otherwise it runs along.
- What stands on the ground needs some ground: `squirrel`, `dog` and `cat` bring a strip of meadow that fades in
  and out.
- Good examples: `meteor` (short), `kite` (curves), `gulls` (birds), `glider` (solid), `camels` (parts, legs),
  `airliner` (`choose`, `trail`), `badger` (stops on its way).

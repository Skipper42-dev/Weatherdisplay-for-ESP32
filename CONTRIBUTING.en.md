# Contributing

[Deutsch](CONTRIBUTING.md) · **English**

Great that you would like to contribute! This is a hobby project: an answer can take a few days, and not every wish will fit
in. German or English, both are fine.

## Reporting a fault

Open an [issue](https://github.com/Skipper42-dev/Weatherdisplay-for-ESP32/issues/new/choose) with the form "Report a fault".
What helps most is the board, the version (status page, section "System", line "Firmware") and a photo.

**Mind your data, issues are public.** Please send no photos of pages with keys or addresses. Of the log, the lines around the
fault are enough. Before version 3.10.1 it contains your WiFi name, IP addresses and the coordinates of your home after every
start, since then it does not.

## Showing an idea or your project

An issue is the right place for that too, without a form. You have built a case of your own, or brought the display to another
board? Please show it.

## Adding a guest for the sky

This is the easiest way to take part, without any programming: a guest is a small JSON file. How to write one and what it has to
be is in [guests/README.en.md](guests/README.en.md). Send it with the issue form "A new guest for the sky" or as a pull request.

## Changing the code

1. **Please open an issue first for larger changes**, so that you do not work in vain.
2. Compiling and installing: [step by step in the README](README.en.md#compile-it-yourself); how the project is laid out is under
   [Development](README.en.md#development).
3. Send a pull request that changes one thing, and say on which board you have tried it. There are eight displays; "only compiled" is
   useful to know as well.

Please keep to this:

- Source code, comments and commit messages are in English. What the display or the status page shows needs German and English.
- What changes in `README.en.md` belongs in `README.md` too.
- After a change to `web/index.html`, `python tools/gzip_webui.py` packs the page again.
- No keys, passwords or addresses of your own in files. No WiFi names, IP addresses or coordinates in the log either, see
  `include/logring.h`.

**Your pull request will not be taken over with "Merge" here.** The project is developed in a repository of its own, and this one
gets each version from there as one commit. Your change is built in and checked there and comes back here with the next commit.
The pull request is then closed with a note about it.

## Licence

What you send is published under the [licence of the project](LICENSE.md), free for everything that is not commercial. The
author of the project may also permit its commercial use. Please read the paragraph "Contributions" there, and send only what
is your own work or comes under a licence that fits.

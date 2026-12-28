"""Build the user manual from texts_de.py or texts_en.py: python make_manual.py de|en [out.pdf]
Without out.pdf it writes the manual in docs/."""
import importlib
import os
import sys

from book import Book, HERE

NAMES = {"de": "Wetterdisplay_Bedienungsanleitung.pdf", "en": "WeatherDisplay_UserManual.pdf"}


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in NAMES:
        raise SystemExit(__doc__)
    lang = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(HERE), NAMES[lang])
    texts = importlib.import_module("texts_" + lang)
    n = Book(lang, texts.META, texts.DOC).build(out)
    print("%s: %d pages" % (out, n))


if __name__ == "__main__":
    main()

"""Where the fonts are, Carlito and one of fixed width: name -> file, for Linux (fonts-crosextra-carlito) and Windows
(installed for all users or for one)."""
import os

_DIRS = ["/usr/share/fonts/truetype/crosextra", "/usr/share/fonts/truetype/carlito",
         os.path.join(os.environ.get("LOCALAPPDATA", ""), "Microsoft", "Windows", "Fonts"),
         os.path.join(os.environ.get("WINDIR", "C:/Windows"), "Fonts")]
_NAMES = ("Carlito-Regular", "Carlito-Bold", "Carlito-Italic", "Carlito-BoldItalic")

DIR = next((d for d in _DIRS if all(os.path.exists(os.path.join(d, n + ".ttf")) for n in _NAMES)), None)
if DIR is None:
    raise SystemExit("Carlito not found - install the four .ttf files (Google Fonts) or the package "
                     "fonts-crosextra-carlito")
CARLITO = {n: os.path.join(DIR, n + ".ttf") for n in _NAMES}

# one with letters of the same width, for the guest files in the appendix
MONO = next((p for p in (os.path.join(os.environ.get("WINDIR", "C:/Windows"), "Fonts", "consola.ttf"),
                         "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf") if os.path.exists(p)), None)
if MONO is None:
    raise SystemExit("neither Consolas nor DejaVu Sans Mono found")

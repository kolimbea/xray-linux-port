#!/usr/bin/env python3
"""Makes tools/launcher/assets: the launcher's fonts, icons and wordmark, which are built into it.

    tools/packaging/make_launcher_assets.py        (needs fontTools and Inkscape; the results are committed)

Exo 2 (titles) and Golos Text (everything else), both SIL OFL 1.1 without reserved names, from google/fonts at a
fixed commit; the icons are Lucide 1.96.0 (ISC). Each is cut down to the characters the launcher draws.
"""
import hashlib
import io
import re
import subprocess
import tarfile
import tempfile
import urllib.request
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tools/launcher/assets"
FONTS = "https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/"
EXO = (FONTS + "exo2/Exo2%5Bwght%5D.ttf", "205a448676a2586f9c57c25f3d5c58ca8db7e6cf5edf7506783a010c6fe2bfb5")
GOLOS = (FONTS + "golostext/GolosText%5Bwght%5D.ttf", "7beaf350d662e9304e61f0781d90ff340ed013c04b2e56607a160db444be2a4c")
LUCIDE = ("https://registry.npmjs.org/lucide-static/-/lucide-static-1.96.0.tgz",
          "55faf332b704730797ac13af8158324f35ac6e700076f9850c537d342a21ee58")
# as the ranges in ui.cpp: Latin with accents, Cyrillic, punctuation, arrows
TEXT = [*range(0x20, 0x180), *range(0x400, 0x500), *range(0x2010, 0x205F), 0x20B4, 0x2116, 0x2190, 0x2192, 0x2212]


def fetch(source):
    url, want = source
    data = urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "curl"})).read()
    got = hashlib.sha256(data).hexdigest()
    if got != want:
        raise SystemExit(f"{url}: sha256 {got}, expected {want}")
    return data


def cut(font, codepoints, name):
    options = subset.Options(layout_features=["kern"], hinting=False, name_IDs=[0, 1, 2, 13, 14], notdef_outline=True)
    s = subset.Subsetter(options)
    s.populate(unicodes=codepoints)
    s.subset(font)
    font.save(OUT / name)
    print(name, (OUT / name).stat().st_size)


OUT.mkdir(parents=True, exist_ok=True)
for source, weight, name in ((EXO, 700, "title.ttf"), (GOLOS, 400, "text.ttf"), (GOLOS, 600, "text-bold.ttf")):
    cut(instantiateVariableFont(TTFont(io.BytesIO(fetch(source))), {"wght": weight}), TEXT, name)
for folder, name in (("exo2", "Exo2-OFL.txt"), ("golostext", "GolosText-OFL.txt")):
    (OUT / name).write_bytes(urllib.request.urlopen(FONTS + folder + "/OFL.txt").read())

with tarfile.open(fileobj=io.BytesIO(fetch(LUCIDE))) as package:
    icons = package.extractfile("package/font/lucide.ttf").read()
    (OUT / "Lucide-LICENSE.txt").write_bytes(package.extractfile("package/LICENSE").read())
used = [int(c, 16) for c in re.findall(r"return 0x(E[0-9A-F]{3});", (ROOT / "tools/launcher/ui.cpp").read_text())]
font = TTFont(io.BytesIO(icons))
del font["GSUB"]  # names typed as ligatures: not used here, and fontTools cannot read the table
cut(font, used, "icons.ttf")

# the wordmark without its background
svg = (ROOT / "tools/packaging/xray-native-wordmark.svg").read_text()
svg, n = re.subn(r'<rect width="780" height="260"[^>]*/>', "", svg)
assert n == 1
with tempfile.TemporaryDirectory() as tmp:
    plain = Path(tmp) / "wordmark.svg"
    plain.write_text(svg.replace('width="780" height="260" viewBox="0 0 780 260"', 'width="760" height="190" viewBox="8 42 760 190"'))
    subprocess.run(["inkscape", str(plain), "--export-type=png", "--export-width=752", f"--export-filename={OUT / 'wordmark.png'}"],
                   check=True, capture_output=True)
print("wordmark.png", (OUT / "wordmark.png").stat().st_size)

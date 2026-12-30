"""Fige les polices variables du jeu (assets/ui/fonts) aux graisses utilisées par Godot (src/core/ui_fonts.gd).

Slate (Unreal) lit l'instance par défaut d'une police variable : Cormorant y est en Light 300 et Source Sans 3 en
ExtraLight 200, trop maigres pour le HUD. Ce script produit des .ttf statiques dans unreal/BestSlayer/Fonts/.
Slate n'active pas non plus les options d'une police : les chiffres de Cormorant, elzéviriens par défaut (le 7 de
« Niveau 7 » descend sous la ligne), sont remplacés ici par ses chiffres alignés (option lnum).
Usage : python3 unreal/tools/make_hud_fonts.py   (pip install fonttools)
"""
from pathlib import Path
import shutil
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "assets" / "ui" / "fonts"
OUT = ROOT / "unreal" / "BestSlayer" / "Fonts"
# fichier source, graisse (ui_fonts.gd), nom de sortie
JOBS = [
    ("Cormorant-Variable.ttf", 600, "Cormorant-SemiBold.ttf"),    # titres (celeste_title)
    ("SourceSans3-Variable.ttf", 450, "SourceSans3-Body.ttf"),     # texte courant (body)
    ("SourceSans3-Variable.ttf", 600, "SourceSans3-SemiBold.ttf"), # libellés, touches (celeste_tech)
    ("SourceSans3-Variable.ttf", 700, "SourceSans3-Bold.ttf"),     # chiffres (number)
]


def line_up_digits(font):
    """Les chiffres deviennent ceux de l'option lnum : à hauteur de capitale, posés sur la ligne."""
    gsub = font["GSUB"].table
    swap = {}
    for record in gsub.FeatureList.FeatureRecord:
        if record.FeatureTag != "lnum":
            continue
        for index in record.Feature.LookupListIndex:
            for sub in gsub.LookupList.Lookup[index].SubTable:
                swap.update(getattr(sub, "ExtSubTable", sub).mapping)
    for table in font["cmap"].tables:
        for code, glyph in list(table.cmap.items()):
            if 0x30 <= code <= 0x39 and glyph in swap:
                table.cmap[code] = swap[glyph]
    ink = font["glyf"][font.getBestCmap()[ord("7")]]
    ink.recalcBounds(font["glyf"])
    assert ink.yMin >= -20, "le 7 descend encore sous la ligne"


OUT.mkdir(parents=True, exist_ok=True)
for src, weight, name in JOBS:
    font = TTFont(SRC / src)
    static = instancer.instantiateVariableFont(font, {"wght": weight}, updateFontNames=False)
    if src.startswith("Cormorant"):
        line_up_digits(static)
    static.save(OUT / name)
    print(f"{name} : {src} à {weight}")
for lic in ("Cormorant-OFL.txt", "SourceSans3-OFL.txt"):
    shutil.copy(SRC / lic, OUT / lic)

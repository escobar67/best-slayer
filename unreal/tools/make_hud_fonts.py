"""Fige les polices variables du jeu (assets/ui/fonts) aux graisses utilisées par Godot (src/core/ui_fonts.gd).

Slate (Unreal) lit l'instance par défaut d'une police variable : Cormorant y est en Light 300 et Source Sans 3 en
ExtraLight 200, trop maigres pour le HUD. Ce script produit des .ttf statiques dans unreal/BestSlayer/Fonts/.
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

OUT.mkdir(parents=True, exist_ok=True)
for src, weight, name in JOBS:
    font = TTFont(SRC / src)
    static = instancer.instantiateVariableFont(font, {"wght": weight}, updateFontNames=False)
    static.save(OUT / name)
    print(f"{name} : {src} à {weight}")
for lic in ("Cormorant-OFL.txt", "SourceSans3-OFL.txt"):
    shutil.copy(SRC / lic, OUT / lic)

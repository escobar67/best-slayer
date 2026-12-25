"""Fonds des écrans de fin : l'arène où la partie s'est jouée, rendue avec les vrais décors du jeu, sans personnage.

  python3 unreal/tools/fonds_fin.py [arène_fin …] [--brouillon] [--garde DOSSIER]
      (demande les paquets de arena/fonderie/preview.py et arena/cour/preview_hlsl.py)

Victoire : le repère de l'arène, là où se tiendra le héros (anneaux de la Cour, dôme du Radôme, rosace de braise de la Fonderie).
Défaite : le sol vu de bas, tourné vers la porte ou l'horizon d'où ils sont venus. Écrit unreal/BestSlayer/Data/lieux/fin_<arène>_<fin>.jpg,
1920 × 1080 : l'écran les couvre d'ombre sous ses textes, plus grand ne se verrait pas. La fin de partie n'en lit qu'un.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ICI = Path(__file__).resolve().parent
SORTIE = ICI.parent / "BestSlayer/Data/lieux"
# œil et cible en mètres (x est, z sud, hauteur), champ en largeur ; puis exposition, saturation, teinte (r, v, b) et soleil peint (x, y, force)
VUES = {
    "cour_victoire": ((2, 10, 1.7), (-14.5, -30, 3.2), 66, 1.45, 1.0, (1, 1, 1), None),
    "cour_defaite": ((12, 7, 1.0), (27, -4.4, 2.9), 74, 1.15, 0.92, (1, 1, 1), None),
    "cour_jour_victoire": ((2, 10, 1.7), (-14.5, -30, 3.2), 66, 1.0, 1.0, (1.03, 1, 0.97), None),
    "cour_jour_defaite": ((12, 7, 1.0), (27, -4.4, 2.9), 74, 0.44, 0.62, (0.95, 1, 1.07), None),
    "radome_victoire": ((-14.5, 8.0, 1.1), (-31, -64, 17), 90, 0.80, 1.0, (1, 1, 1), None),
    "radome_defaite": ((4, -10, 1.0), (-10, 40, 8), 90, 0.36, 1.12, (1.06, 0.93, 0.98), (0.70, 0.40, 1.0)),
    "fonderie_victoire": ((-2, -5, 1.2), (-8.4, -26, 5), 80, 0.60, 1.05, (1, 1, 1), None),
    "fonderie_defaite": ((-4, -4, 0.9), (17, 3, 5), 84, 0.31, 0.85, (0.95, 1, 1.08), None),
}
COUR = {"cour": "nuit", "cour_jour": "jour"}


def rendre(nom, dossier, brouillon):
    """Un processus par vue : chaque aperçu charge sa scène en s'important."""
    arene, _ = nom.rsplit("_", 1)
    oeil, cible, champ = VUES[nom][:3]
    if arene in COUR:
        lieu, decor = COUR[arene], dossier / f"{COUR[arene]}.bin"
        if not decor.exists():
            subprocess.run(["bash", str(ICI / "arena/cour/preview_export.sh"), lieu, "7", str(decor)], check=True)
        px, spp = (704, 8) if brouillon else (1152, 40)  # calculé en double (2304 × 1296), puis agrandi ; plus large dépasse 6 Go de mémoire
        haut = lambda p: f"{p[0]},{p[2]},{p[1]}"
        subprocess.run([sys.executable, str(ICI / "arena/cour/preview_hlsl.py"), str(decor), lieu, str(dossier), "fin", f"--nom={nom}", "--sans=1",
                        f"--px={px}", f"--spp={spp}", f"--pos={haut(oeil)}", f"--to={haut(cible)}", f"--fov={champ}"], check=True)
        os.replace(dossier / f"{lieu}_{nom}.png", dossier / f"{nom}.png")
        return
    taille, ech = ((640, 360), 12) if brouillon else ((1920, 1080), 72)
    code = (f"import sys; sys.path.insert(0, {str(ICI / 'cartes')!r}); import vues_arenes as v; "
            f"v.{arene}({str(dossier)!r}, {arene!r}, ({oeil}, {cible}, {champ}), {taille}, {ech})")
    subprocess.run([sys.executable, "-c", code], check=True)
    os.replace(dossier / f"{arene}.png", dossier / f"{nom}.png")


def etalonner(nom, dossier):
    """L'heure et l'humeur : une défaite s'assombrit et se vide de ses couleurs, une victoire garde celles du jeu."""
    _, _, _, expo, sature, teinte, soleil = VUES[nom]
    im = np.asarray(Image.open(dossier / f"{nom}.png").convert("RGB").resize((1920, 1080), Image.LANCZOS), np.float32) / 255
    lin = im ** 2.2
    if soleil:
        x, y, force = soleil
        v, u = np.mgrid[0:1080, 0:1920].astype(np.float32)
        r = np.hypot(u - x * 1920, (v - y * 1080) * 1.15)
        ciel = np.clip((0.50 * 1080 - v) / 40, 0, 1)
        for rayon, gain in ((34, 3.4), (120, 0.95), (420, 0.42)):
            lin += (np.exp(-(r / rayon) ** (6 if rayon < 50 else 1.4)) * gain * force * (ciel if rayon < 200 else 1))[..., None] * np.array([1.0, 0.50, 0.20], np.float32)
    lin = lin * expo * np.array(teinte, np.float32)
    gris = (lin @ np.array([0.2126, 0.7152, 0.0722], np.float32))[..., None]
    lin = np.clip(gris + (lin - gris) * sature, 0, None)
    lin = lin / (1 + np.maximum(lin - 0.7, 0))  # les blancs s'arrondissent au lieu de se couper
    out = Image.fromarray((np.clip(lin, 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8))
    out = out.filter(ImageFilter.UnsharpMask(1.2, 45, 2))
    out.save(SORTIE / f"fin_{nom}.jpg", quality=82, optimize=True, progressive=True)
    print("fond", nom, round((SORTIE / f"fin_{nom}.jpg").stat().st_size / 1024), "Ko", flush=True)


if __name__ == "__main__":
    args = sys.argv[1:]
    garde = Path(args.pop(args.index("--garde") + 1)) if "--garde" in args else None
    brouillon = "--brouillon" in args
    dossier = garde or Path(tempfile.mkdtemp())
    dossier.mkdir(parents=True, exist_ok=True)
    for un in [a for a in args if not a.startswith("--")] or list(VUES):
        if not (garde and (dossier / f"{un}.png").exists()):
            rendre(un, dossier, brouillon)
        etalonner(un, dossier)
    if garde is None:
        shutil.rmtree(dossier)

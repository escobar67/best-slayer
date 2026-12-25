#!/usr/bin/env python3
"""Vignettes des arènes d'Unreal : vues des vraies arènes, repeintes avec le pinceau des cartes.

    python3 unreal/tools/cartes/arenes.py SOURCES    → unreal/BestSlayer/Data/maps/<arène>.jpg (1600×667)

SOURCES contient des rendus hors moteur des décors du jeu, sans personnage, nommés comme dans VUES :
- radome.png, fonderie.png, duel.png : `python3 unreal/tools/cartes/vues_arenes.py SOURCES` ;
- cour_nuit.png, cour_jour.png : vue « nord » de `unreal/tools/arena/cour/preview_hlsl.py <decor.bin> nuit|jour SOURCES nord`.
Chaque vue garde l'heure du jeu : la Cour de nuit et de jour, le Radôme au crépuscule, la Fonderie sous la lune.
"""
import os
import sys

import numpy as np
from PIL import Image

import peinture as P

L, H = 1600, 667
RACINE = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
SORTIE = os.path.join(RACINE, "unreal/BestSlayer/Data/maps")
# nom : fichier, haut du cadre (part de la hauteur), exposition
VUES = {
    "cour": ("cour_nuit.png", .0, 1.75),
    "cour_jour": ("cour_jour.png", .0, 1.0),
    "radome": ("radome.png", .0, 1.10, (545, 468, 95, 46, (.27, .19, .19))),
    "fonderie": ("fonderie.png", .0, 1.3),
    "defaut": ("duel.png", .0, .72),  # l'arène de duel, qui sert aussi d'image de repli
}


def braises(im, graine, n=42):
    """Quelques éclats dans l'air, comme sur les cartes, plus denses près des feux."""
    r = np.random.default_rng(graine)
    chaud = P.flou(np.clip(im[..., 0] - im[..., 2] * 1.15 - .25, 0, 1), 40)
    p = chaud.ravel().astype(np.float64) + 1e-6
    out = np.zeros(im.shape[:2], np.float32)
    ou = r.choice(p.size, n, p=p / p.sum())
    for k in ou:
        y, x = divmod(int(k), im.shape[1])
        x, y = x + r.normal(0, 60), y + r.normal(-60, 50)
        c, s = np.cos(a := r.uniform(0, 6.28)), np.sin(a)
        for t in np.linspace(-1, 1, 14):
            u, v = int(x + c * t * r.uniform(2, 4)), int(y + s * t * 3)
            if 1 < u < im.shape[1] - 2 and 1 < v < im.shape[0] - 2:
                out[v:v + 2, u:u + 2] = r.uniform(.5, 1)
    return out


def peindre(nom, source):
    f, haut, expo, *releve = VUES[nom]
    im = np.asarray(Image.open(os.path.join(source, f)).convert("RGB"), np.float32) / 255
    h = int(im.shape[1] * H / L)
    y = min(int(haut * im.shape[0]), im.shape[0] - h)
    im = np.asarray(Image.fromarray((np.clip(im[y:y + h], 0, 1) * 255).astype(np.uint8)).resize((L, H), Image.LANCZOS), np.float32) / 255
    im = 1 - (1 - np.clip(im, 0, 1)) ** expo  # les coins sombres se lisent à la taille d'une vignette
    un = np.ones(im.shape[:2], np.float32)
    im = P.brosse(im, un, 6) * .55 + P.brosse(im, un, 3) * .45
    masse = P.flou(im, 38)
    im = np.clip(im + (im - masse) * .55, 0, 1)
    lum = im.mean(-1, keepdims=True)
    vif = im.max(-1, keepdims=True) - im.min(-1, keepdims=True)
    im = np.clip(lum + (im - lum) * (1.32 - .40 * P.lisse(vif, .15, .55)), 0, 1)  # les gris se teintent, les couleurs vives ne crient pas
    if releve:  # une ombre portée sur un mur au crépuscule garde la couleur du ciel et laisse voir le mur
        x, y, rx, ry, couleur = releve[0]
        yy, xx = np.mgrid[0:H, 0:L].astype(np.float32)
        ici = P.lisse(np.hypot((xx - x) / rx, (yy - y) / ry), 1.25, .8)[..., None]
        noir = P.lisse(im.max(-1, keepdims=True), .40, .16) * ici
        im = im * (1 - noir * .35) + np.array(couleur, np.float32) * (.7 + 2.2 * im.mean(-1, keepdims=True)) * noir
    # Trait d'encre là où les valeurs s'opposent
    g = P.flou(im.mean(-1), 1.1)
    trait = np.hypot(*np.gradient(g))
    im = im * (1 - np.clip(P.lisse(trait, .045, .16) * .55 * (.5 + .8 * P.bruit(g.shape, 46, 7)), 0, .8))[..., None]
    b = braises(im, sum(map(ord, nom)))
    lueur = np.clip(b + P.flou(b, 3) * 1.6 + P.flou(b, 9) * 2.0, 0, 1)
    im = 1 - (1 - im) * (1 - P.colorer(lueur, "feu") * .85)
    im = im * (1 + (P.bruit(g.shape, 3, 11, 2) - .5) * .055)[..., None]
    # Bas et côtés tenus : le nom de l'arène s'écrit dessus
    yy, xx = np.mgrid[0:H, 0:L].astype(np.float32)
    bas = .80 * np.clip((yy / H - .52) / .48, 0, 1) ** 1.3
    gauche = .45 * np.clip(1 - xx / (L * .6), 0, 1) ** 1.5 * (.35 + .65 * yy / H)
    im = im * (1 - np.maximum(bas, gauche))[..., None] + np.array([.018, .022, .034]) * np.maximum(bas, gauche)[..., None]
    os.makedirs(SORTIE, exist_ok=True)
    Image.fromarray((np.clip(im, 0, 1) * 255 + .5).astype(np.uint8)).save(os.path.join(SORTIE, nom + ".jpg"), quality=88, optimize=True)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    for n in sys.argv[2:] or VUES:
        peindre(n, sys.argv[1])
        print("peint", n, flush=True)

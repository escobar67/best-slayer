#!/usr/bin/env python3
"""Fabrique les images des cartes, des objets et des mutateurs d'Unreal : objets modelés, une seule lumière, un seul pinceau.

    python3 unreal/tools/cartes/cartes.py rendre  TRAVAIL [nom…]    objets → TRAVAIL/<nom>.exr (Blender, un seul à la fois)
    python3 unreal/tools/cartes/cartes.py peindre TRAVAIL [nom…]    → Data/cards/emblem_<nom>.png ; forge_<nom> → Data/forge/mut_<nom>.png
    python3 unreal/tools/cartes/cartes.py reprendre DOSSIER [nom…]  images déjà peintes (familles) → même sortie, même finition
    python3 unreal/tools/cartes/cartes.py fond .                    mur peint derrière l'objet d'une carte

Sans nom : tout. Demande bpy, numpy, scipy, Pillow, OpenEXR, pyoxipng, shapely. Recettes : recettes.py. Direction artistique : README.md.
"""
import json
import os
import sys
import time
import zlib

ICI = os.path.dirname(os.path.abspath(__file__))
SORTIE = os.path.normpath(os.path.join(ICI, "..", "..", "BestSlayer", "Data", "cards"))
sys.path.insert(0, ICI)
PX = 384
CHAUDES = ("melee", "tir", "feu", "or", "seve", "ivoire")
RONDES = ("ram_wave_mult_rare", "ram_wave_mult_epique", "storm_undertow", "boomerang_jumeau", "repli_anticipe")  # anneau plus large que l'objet : sa petite image le fond en rond


def recettes():
    import recettes as base
    import recettes_action  # noqa: F401
    import recettes_autres  # noqa: F401 : ajoutent les leurs à la même table
    import recettes_forge  # noqa: F401
    import recettes_heros  # noqa: F401
    return base.RECETTES


def graine(nom):
    return zlib.crc32(nom.encode()) % 99991


def rendre(travail, noms):
    import studio
    RECETTES = recettes()
    for nom in noms or RECETTES:
        r = RECETTES[nom]
        t = time.time()
        studio.vider(graine(nom))
        r["objet"]()
        points = studio.photographier(os.path.join(travail, nom + ".exr"), remplit=r.get("remplit", 0.80), focale=r.get("focale", 110))
        with open(os.path.join(travail, nom + ".json"), "w") as f:
            json.dump(points, f)
        print(f"rendu {nom} {time.time() - t:.0f} s", flush=True)


class Geste:
    """Ce que l'énergie fait, écrit dans les recettes sans répéter la graine. Rend (intensité, teinte, force)."""

    def __init__(self, g):
        self.g = g

    def _g(self):
        self.g += 17
        return self.g

    def traine(self, chemin, large=70, brins=16, teinte=None, inverse=False):
        import peinture as P
        return P.filante(chemin[::-1] if inverse else chemin, self._g(), large, brins), teinte, 0.95

    def eclair(self, a, b, large=9, branches=4, saut=0.16, teinte=None):
        import peinture as P
        return P.eclair(a, b, self._g(), large, branches, saut), teinte, 1.0

    def etincelles(self, p, n=24, portee=0.4, vers=None, ouvert=3.14, gros=1.0, depart=0.10, teinte=None):
        import peinture as P
        return P.etincelles(p, self._g(), n, portee, vers, ouvert, gros, depart), teinte, 1.0

    def onde(self, c, rayon, large=10, ecrase=1.0, de=0, a=360, casse=0.35, tourne=0, brins=5, teinte=None):
        import peinture as P
        return P.onde(c, rayon, self._g(), ecrase, de, a, large, brins, casse, tourne), teinte, 0.95

    def flammes(self, p, large=0.3, haut=0.42, n=11, penche=0.0, teinte=None):
        import peinture as P
        return P.flammes(p, self._g(), large, haut, n, penche), teinte, 1.0

    def fumee(self, p, rayon=0.4, ecrase=1.0, teinte=None):
        import peinture as P
        return P.fumee(p, self._g(), rayon, ecrase) * 0.62, teinte, 0.0


def peindre_carte(travail, nom, r):
    import numpy as np
    from scipy import ndimage as nd

    import peinture as P
    g = graine(nom)
    with open(os.path.join(travail, nom + ".json")) as f:
        points = json.load(f)
    p = P.lire(os.path.join(travail, nom + ".exr"))
    rgb, a, vif = P.peindre(p, g, r["teinte"], r.get("expo", 1.0))
    toile, geste = P.Toile(g, r["teinte"]), Geste(g)

    def poser(calques):
        for i, teinte, force in calques or ():
            if force == 0.0:
                toile.brume(i, teinte)
            else:
                toile.energie(i, teinte, fort=force)

    poser(r["arriere"](geste, points) if r["arriere"] else ())
    corps = np.array(P.ENERGIES[r["teinte"]][1], np.float32)
    for dx, dy, force in r.get("doubles", ())[::-1]:  # échos : l'objet déjà passé, en lumière
        d = (dy * P.GRAND, dx * P.GRAND)
        lum = nd.shift(rgb.mean(-1), d, order=1)
        toile.calque(np.clip(corps * (0.35 + 1.5 * lum[..., None]) + 0.5 * lum[..., None] ** 2, 0, 1), nd.shift(a, d, order=1) * force * toile.libre)
    toile.calque(rgb, a).rougir(vif, force=r.get("rougir", 0.9))
    masque = a
    for dx, dy, force in r.get("doubles", ()):  # un écho fort fait partie du sujet : la petite image le garde
        if force >= .8:
            masque = np.maximum(masque, nd.shift(a, (dy * P.GRAND, dx * P.GRAND), order=1))
    reduite = P.petit(toile.rgb, toile.a, masque, chaud=r["teinte"] in CHAUDES, rond=nom in RONDES)
    poser(r["avant"](geste, points) if r["avant"] else ())
    if nom + "~" in recettes():  # un objet plus simple pour la case de 32 px
        reduite = _petite(travail, nom + "~", g, r["teinte"])
    return toile.finir(256 if nom.startswith("forge_") else PX), reduite


def _petite(travail, nom, g, teinte):
    import peinture as P
    rgb, a, vif = P.peindre(P.lire(os.path.join(travail, nom + ".exr")), g, teinte)
    toile = P.Toile(g, teinte)
    toile.calque(rgb, a).rougir(vif)
    return P.petit(toile.rgb, toile.a, a, chaud=teinte in CHAUDES)


def ecrire(image, chemin):
    """PNG serré sans perte : 15 % de moins à livrer."""
    import oxipng
    image.save(chemin)
    oxipng.optimize(chemin, level=4)


def garder(nom, image, reduite, dossier=None):
    dossier, fichier = dossier or SORTIE, f"emblem_{nom}.png"
    if nom.startswith("forge_"):  # les mutations de geste vivent avec les pièces de la forge
        dossier, fichier = os.path.join(os.path.dirname(SORTIE), "forge"), f"mut_{nom[6:]}.png"
    os.makedirs(os.path.join(dossier, "petit"), exist_ok=True)
    ecrire(image, os.path.join(dossier, fichier))
    ecrire(reduite, os.path.join(dossier, "petit", fichier))


# Images déjà peintes de la bonne main (les six familles) : nom → teintes à déplacer (de, à, nouvelle teinte, part de saturation gardée), degrés
REPRISES = {"puissance": None, "canalisation": None, "cadence": (20, 65, 38, .50), "armure": (240, 310, 212, .42), "vitalite": (-35, 62, 156, .92)}


def reprendre(source, noms):
    """Dernière main commune sur une image déjà peinte ; ses énergies passent aux couleurs réservées du jeu."""
    import numpy as np
    from PIL import Image

    import peinture as P
    os.makedirs(SORTIE, exist_ok=True)
    for nom in noms or REPRISES:
        im = Image.open(os.path.join(source, f"emblem_{nom}.png")).convert("RGBA").resize((P.GRAND, P.GRAND), Image.LANCZOS)
        a = np.asarray(im, np.float32) / 255
        rgb, a = a[..., :3], a[..., 3]
        if REPRISES.get(nom):
            de, fin, vers, garde = REPRISES[nom]
            hsv = np.asarray(Image.fromarray((rgb * 255).astype(np.uint8)).convert("HSV"), np.float32) / 255
            h = (hsv[..., 0] * 360 - de) % 360
            dans = (h <= fin - de) * P.lisse(hsv[..., 1], .22, .42)
            ecart = (h / (fin - de) - .5) * 26  # un peu de jeu dans la teinte : le cœur ne devient pas un aplat
            neuf = np.stack([((vers + ecart) % 360) / 360, hsv[..., 1] * garde, np.clip(hsv[..., 2] * 1.04, 0, 1)], -1)
            neuf = np.asarray(Image.fromarray((neuf * 255).astype(np.uint8), "HSV").convert("RGB"), np.float32) / 255
            dans = P.flou(dans.astype(np.float32), 1.2)[..., None]
            rgb = rgb * (1 - dans) + neuf * dans
        garder(nom, P.finir(rgb, a, graine(nom), PX), P.petit(rgb, a, P.lisse(a, .55, .85)))
        print("repris", nom, flush=True)


def fond():
    """Mur de forge derrière l'objet d'une carte : gris, le jeu le teinte à la rareté."""
    import numpy as np
    from PIL import Image, ImageDraw

    import peinture as P
    h, l = 396, 760
    r = np.random.default_rng(23)
    y, x = np.mgrid[0:h, 0:l].astype(np.float32)
    d = np.hypot((x / l - .5) * 1.5, (y / h - .46) * 1.05)
    im = Image.fromarray((np.clip(.68 - d * .75, .05, 1) * 255).astype(np.uint8))
    t = ImageDraw.Draw(im)
    for k in range(900):  # coups de brosse larges, en couronne autour de l'objet
        a, q = r.uniform(0, 6.283), r.uniform(.0, 1.0) ** .7
        px, py = l * (.5 + .62 * q * np.cos(a)), h * (.46 + .85 * q * np.sin(a))
        b, n = a + 1.571 + r.normal(0, .35), r.uniform(18, 74)
        v = int(np.clip(150 * (1 - q) ** 1.15 + r.normal(24, 9), 4, 170))
        t.line([(px - n * np.cos(b), py - n * np.sin(b) * .8), (px + n * np.cos(b), py + n * np.sin(b) * .8)], fill=v, width=int(r.uniform(5, 26)))
    v = P.flou(np.asarray(im, np.float32) / 255, 3.2)
    v = P.brosse(np.repeat(v[..., None], 3, -1), np.ones((h, l), np.float32), 8)[..., 0]
    v = v * (.62 + .55 * P.bruit((h, l), 60, 5)) * (1.08 - .95 * P.lisse(d, .12, .80))
    v = np.clip(v * .80 + (P.bruit((h, l), 3, 9, 2) - .5) * .035, 0, 1)
    # Trois canaux : lu en gris 8 bits, le moteur en ferait une image rouge
    Image.fromarray((v * 255).astype(np.uint8)).convert("RGB").save(os.path.join(SORTIE, "fond.png"), optimize=True)


def _un(args):
    travail, nom = args
    RECETTES = recettes()
    garder(nom, *peindre_carte(travail, nom, RECETTES[nom]))
    return nom


def peindre(travail, noms):
    from multiprocessing import Pool

    RECETTES = recettes()
    os.makedirs(SORTIE, exist_ok=True)
    noms = [n for n in (noms or RECETTES) if not n.endswith("~") and os.path.exists(os.path.join(travail, n + ".exr"))]
    with Pool(3) as eq:
        for n in eq.imap_unordered(_un, [(travail, n) for n in noms]):
            print("peint", n, flush=True)


if __name__ == "__main__":
    if len(sys.argv) < 3 or sys.argv[1] not in ("rendre", "peindre", "reprendre", "fond"):
        raise SystemExit(__doc__)
    os.makedirs(sys.argv[2], exist_ok=True)
    {"rendre": rendre, "peindre": peindre, "reprendre": reprendre, "fond": lambda *_: fond()}[sys.argv[1]](sys.argv[2], sys.argv[3:])

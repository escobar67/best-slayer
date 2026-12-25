"""Le pinceau commun : un rendu du studio (ou une image déjà peinte) devient une image de carte.

Dans l'ordre : coups de brosse, trait d'encre, contraste, énergie, grain, bords libres. Demande numpy, scipy, Pillow, OpenEXR.
Images de travail : couleur (h, l, 3) en sRGB 0..1, et matte (h, l) à part.
"""
import math
import random

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
from scipy.interpolate import CubicSpline
from scipy.signal import fftconvolve

GRAND = 768
# Cœur, corps et ombre de chaque énergie (sRGB). Le corps donne la couleur lue, le cœur reste presque blanc.
ENERGIES = {
    "melee": ((1.0, 0.86, 0.74), (1.0, 0.20, 0.11), (0.42, 0.02, 0.02)), "tir": ((0.97, 1.0, 0.78), (0.66, 0.95, 0.12), (0.12, 0.28, 0.02)),
    "feu": ((1.0, 0.94, 0.70), (1.0, 0.50, 0.10), (0.48, 0.09, 0.0)), "foudre": ((0.90, 0.97, 1.0), (0.28, 0.60, 1.0), (0.03, 0.10, 0.42)),
    "faille": ((0.96, 0.88, 1.0), (0.66, 0.32, 1.0), (0.18, 0.04, 0.42)), "or": ((1.0, 0.97, 0.80), (1.0, 0.76, 0.27), (0.38, 0.19, 0.02)),
    "seve": ((0.90, 1.0, 0.92), (0.20, 0.88, 0.54), (0.01, 0.26, 0.15)), "lame": ((0.90, 1.0, 1.0), (0.18, 0.80, 0.95), (0.01, 0.22, 0.32)),
    "canal": ((0.92, 1.0, 0.98), (0.24, 0.93, 0.82), (0.01, 0.28, 0.26)), "acier": ((1.0, 1.0, 1.0), (0.78, 0.87, 0.98), (0.17, 0.22, 0.31)),
    "ivoire": ((1.0, 0.99, 0.94), (0.98, 0.87, 0.68), (0.30, 0.22, 0.13)), "froid": ((0.96, 0.99, 1.0), (0.55, 0.80, 1.0), (0.07, 0.18, 0.34)),
}


def lisse(v, a, b):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def flou(a, s):
    return nd.gaussian_filter(a, (s, s, 0) if a.ndim == 3 else s, mode="nearest")


def bruit(forme, pas, graine, couches=3):
    r = np.random.default_rng(graine)
    out, poids = np.zeros(forme, np.float32), 0
    for k in range(couches):
        p = max(pas / 2 ** k, 1.5)
        g = r.random((int(forme[0] / p) + 4, int(forme[1] / p) + 4)).astype(np.float32)
        z = nd.zoom(g, p, order=3)[:forme[0], :forme[1]]
        out += z * 0.55 ** k
        poids += 0.55 ** k
    return np.clip(out / poids, 0, 1)


def lire(exr, px=GRAND):
    """Passes du rendu : couleur linéaire, matte, profondeur, normales, numéros d'objets, émission."""
    import OpenEXR
    canaux = {}
    for part in OpenEXR.File(exr).parts:
        for k, v in part.channels.items():
            canaux[k.split("ViewLayer.")[-1]] = np.asarray(v.pixels, np.float32)
    rgba = canaux["Combined"]
    n = np.stack([canaux["Normal." + c] for c in "XYZ"], -1)
    p = {"rgb": rgba[..., :3] / np.maximum(rgba[..., 3:], 1e-3), "a": np.clip(rgba[..., 3], 0, 1), "z": canaux["Depth.Z"], "n": n, "id": canaux["Object Index.X"], "e": canaux["Emission"]}
    if rgba.shape[0] != px:
        for k, v in p.items():
            z = (px / v.shape[0], px / v.shape[1]) + ((1,) if v.ndim == 3 else ())
            p[k] = nd.zoom(v, z, order=0 if k in ("id", "z") else 1)
    return p


def developper(lin, expo=1.0):
    """Pellicule commune : noirs chauds et denses, clairs qui ne brûlent jamais au blanc plat."""
    x = np.maximum(lin * expo, 0)
    lum = x @ np.array([0.2126, 0.7152, 0.0722], np.float32)
    t = lum * 1.9
    t = (t * (2.51 * t + 0.03)) / (t * (2.43 * t + 0.59) + 0.14)
    y = x * (t / np.maximum(lum, 1e-5))[..., None]
    trop = np.maximum(y.max(-1, keepdims=True), 1)
    y = y / trop + (1 - 1 / trop) * 0.55  # une couleur trop vive pâlit au lieu de saturer
    return np.clip(y, 0, 1) ** (1 / 2.2)


def brosse(im, poids, rayon):
    """Kuwahara à huit pans : chaque pan garde sa teinte plate, les frontières restent vives, comme une touche posée."""
    w = np.maximum(poids, 1e-3)[..., None]
    y, x = np.mgrid[-rayon:rayon + 1, -rayon:rayon + 1].astype(np.float32)
    ang = np.arctan2(y, x)
    d = np.hypot(x, y) / rayon
    lum = im.mean(-1)
    haut = np.zeros_like(im)
    bas = np.zeros(im.shape[:2], np.float32)
    for k in range(8):
        da = (ang - k * math.pi / 4 + math.pi) % (2 * math.pi) - math.pi
        noyau = np.exp(-(da / 0.42) ** 2) * (d <= 1) * np.exp(-1.2 * d ** 2)
        noyau[rayon, rayon] = 1
        noyau /= noyau.sum()
        c = lambda a: fftconvolve(a, noyau[::-1, ::-1], "same").astype(np.float32)
        s = np.maximum(c(w[..., 0]), 1e-4)
        moy = np.stack([c(im[..., j] * w[..., 0]) / s for j in range(3)], -1)
        l1 = c(lum * w[..., 0]) / s
        var = np.maximum(c(lum * lum * w[..., 0]) / s - l1 * l1, 0)
        q = 1 / (1e-5 + var) ** 2.2
        q = np.minimum(q, 1e12)
        haut += moy * q[..., None]
        bas += q
    return haut / bas[..., None]


def couleur_vive(e, rgb, teinte):
    """Émission → couleur peinte ; une seconde énergie dans la même image garde la sienne (la plus proche des douze)."""
    i = e / (e + 2.1) * 1.06
    out = colorer(i, teinte)
    ton = rgb / np.maximum(e, 1e-4)[..., None]
    ref = np.array(ENERGIES[teinte][1], np.float32) ** 2.2
    loin = np.abs(ton - ref / ref.max()).sum(-1) > 1.35
    propre = loin & (e > 0.05)
    if propre.sum() > 40:
        autres = {k: np.array(v[1], np.float32) ** 2.2 for k, v in ENERGIES.items()}
        m = np.median(ton[propre], 0)
        k = min(autres, key=lambda n: np.abs(autres[n] / autres[n].max() - m).sum())
        if k != teinte:
            out = np.where(propre[..., None], colorer(i, k), out)
    return out.astype(np.float32)


def encre(p, graine, epais=2.3):
    """Trait d'encre : contour plein, plis et recouvrements plus fins. Il s'interrompt et varie comme à la main."""
    a, z, n, ident = p["a"], np.minimum(p["z"], 50), p["n"], p["id"]
    dx = lambda v: np.abs(np.roll(v, 1, 1) - v)
    dy = lambda v: np.abs(np.roll(v, 1, 0) - v)
    autre = ((dx(np.round(ident)) + dy(np.round(ident))) > 0.5).astype(np.float32)
    saut = lisse(dx(z) + dy(z), 0.05, 0.12)
    pli = lisse(dx(n).sum(-1) + dy(n).sum(-1), 0.75, 1.5) * 0.65
    dedans = np.clip(np.maximum(np.maximum(autre * saut, saut), np.maximum(pli, autre * 0.6)), 0, 1)
    main = 0.55 + 0.75 * bruit(a.shape, 46, graine)
    fin = flou(dedans, epais * 0.42) * 2.3 * main
    bord = np.clip((nd.grey_dilation(a, size=(5, 5)) - nd.grey_erosion(a, size=(5, 5))), 0, 1)
    gros = flou(bord, epais * 0.5) * 1.15 * main
    return np.clip(np.maximum(fin * 0.80, gros), 0, 1)


def peindre(p, graine, teinte="melee", expo=1.0, rayon=7):
    """Rendu → objet peint. Rend couleur, matte et part lumineuse (0..1) de chaque point."""
    a = p["a"]
    e = p["e"].max(-1)
    vif = lisse(e, 0.30, 1.30) * a
    im = developper(p["rgb"], expo)
    # Une matière chargée suit la même échelle que l'énergie peinte : ombre, couleur franche, cœur clair
    reflet = developper(np.maximum(p["rgb"] - p["e"], 0), expo)
    vive = 1 - (1 - couleur_vive(e, p["e"], teinte)) * (1 - 0.75 * lisse(reflet.mean(-1, keepdims=True), 0.50, 1.0))
    im = im * (1 - vif[..., None]) + vive * vif[..., None]
    plat = brosse(im, a, rayon)
    fin = brosse(im, a, 3)
    im = plat * 0.62 + fin * 0.38
    # Contraste de peintre : les grandes masses s'opposent, les détails s'effacent
    masse = flou(im * a[..., None], 26) / np.maximum(flou(a, 26), 1e-2)[..., None]
    im = np.clip(im + (im - masse) * 0.34, 0, 1)
    lum = im.mean(-1, keepdims=True)
    im = np.clip(lum + (im - lum) * 1.14, 0, 1)
    # Haut plus chaud et clair, bas plus froid et sombre : la forge éclaire d'en haut
    y = np.linspace(0, 1, a.shape[0], dtype=np.float32)[:, None, None]
    im = im * (1.06 - 0.20 * y) * (np.array([1.02, 1.0, 0.97]) * (1 - y) + np.array([0.96, 0.99, 1.05]) * y)
    trait = encre(p, graine) * (1 - 0.6 * flou(vif, 2))
    im = im * (1 - trait[..., None]) + np.array([0.040, 0.030, 0.030]) * trait[..., None]
    return np.clip(im, 0, 1).astype(np.float32), np.clip(np.maximum(a, trait * lisse(flou(a, 2), 0.02, 0.4)), 0, 1).astype(np.float32), vif.astype(np.float32)


# --- Énergie : intensités (h, l) à colorer ensuite ---------------------------------------------------------------------------

def _toile(s=GRAND):
    im = Image.new("F", (s, s), 0)
    return im, ImageDraw.Draw(im)


def _trait(d, pts, largeurs, force=1.0):
    for (x0, y0), (x1, y1), w0, w1 in zip(pts, pts[1:], largeurs, largeurs[1:]):
        dx, dy = x1 - x0, y1 - y0
        k = math.hypot(dx, dy) or 1
        nx, ny = -dy / k / 2, dx / k / 2
        d.polygon([(x0 + nx * w0, y0 + ny * w0), (x1 + nx * w1, y1 + ny * w1), (x1 - nx * w1, y1 - ny * w1), (x0 - nx * w0, y0 - ny * w0)], fill=force)
        d.ellipse((x1 - w1 / 2, y1 - w1 / 2, x1 + w1 / 2, y1 + w1 / 2), fill=force)


def _maxi(*c):
    out = c[0]
    for x in c[1:]:
        out = np.maximum(out, x)
    return out


def eclair(p, q, graine, large=9, branches=4, saut=0.16):
    """Foudre peinte : cassures franches, branches courtes, trait qui s'amincit."""
    r = random.Random(graine)
    im, d = _toile()

    def brise(a, b, n):
        pts = [a, b]
        amp = math.dist(a, b) * saut
        for _ in range(n):
            neuf = [pts[0]]
            for u, v in zip(pts, pts[1:]):
                k = math.dist(u, v) or 1
                e = r.uniform(-1, 1) * amp
                t = r.uniform(0.35, 0.65)
                neuf += [(u[0] + (v[0] - u[0]) * t - (v[1] - u[1]) / k * e, u[1] + (v[1] - u[1]) * t + (v[0] - u[0]) / k * e), v]
            pts, amp = neuf, amp * 0.52
        return pts

    a, b = [(x * GRAND, y * GRAND) for x, y in (p, q)]
    pts = brise(a, b, 4)
    n = len(pts)
    _trait(d, pts, [large * (1 - 0.72 * k / n) * r.uniform(0.75, 1.2) for k in range(n)])
    for _ in range(branches):
        k = r.randrange(1, n - 3)
        u = pts[k]
        ang = math.atan2(b[1] - a[1], b[0] - a[0]) + r.choice((-1, 1)) * r.uniform(0.5, 1.15)
        l = math.dist(a, b) * r.uniform(0.14, 0.34)
        bp = brise(u, (u[0] + math.cos(ang) * l, u[1] + math.sin(ang) * l), 3)
        _trait(d, bp, [large * 0.5 * (1 - 0.85 * j / len(bp)) for j in range(len(bp))])
    return np.asarray(im, np.float32)


def etincelles(p, graine, n=26, portee=0.40, vers=None, ouvert=math.pi, gros=1.0, depart=0.10):
    """Éclats projetés : losanges étirés dans le sens de la course, gros près de la source."""
    r = random.Random(graine)
    im, d = _toile()
    for _ in range(n):
        a = r.uniform(-math.pi, math.pi) if vers is None else math.radians(vers) + r.gauss(0, ouvert / 2.2)
        u = r.random() ** 1.3
        dist = (depart + (portee - depart) * u) * GRAND
        x, y = p[0] * GRAND + math.cos(a) * dist, p[1] * GRAND + math.sin(a) * dist
        l = (26 - 15 * u) * r.uniform(0.35, 1.25) * gros
        w = l * r.uniform(0.10, 0.26)
        b = a + r.uniform(-0.25, 0.25)
        c, s = math.cos(b), math.sin(b)
        d.polygon([(x + c * l, y + s * l), (x - s * w, y + c * w), (x - c * l * 0.6, y - s * l * 0.6), (x + s * w, y - c * w)], fill=r.uniform(0.55, 1.0) * (1 - 0.4 * u))
    return np.asarray(im, np.float32)


def filante(chemin, graine, large=70, brins=16, effile=(0.0, 1.0)):
    """Traînée de mouvement : brins de brosse sèche le long d'un chemin, du plus éteint au plus vif."""
    r = random.Random(graine)
    pts = np.array(chemin, np.float64) * GRAND
    t = np.linspace(0, 1, len(pts))
    u = np.linspace(0, 1, 60)
    x, y = (CubicSpline(t, pts[:, 0])(u), CubicSpline(t, pts[:, 1])(u)) if len(pts) > 2 else (np.interp(u, t, pts[:, 0]), np.interp(u, t, pts[:, 1]))
    dx, dy = np.gradient(x), np.gradient(y)
    k = np.maximum(np.hypot(dx, dy), 1e-6)
    out = np.zeros((GRAND, GRAND), np.float32)
    for _ in range(brins):
        im, d = _toile()
        e = r.uniform(-0.5, 0.5)
        a, b = r.uniform(0, 0.45), r.uniform(0.72, 1.0)
        i, j = int(a * 59), int(b * 59)
        w = r.uniform(2, 9) * large / 70 * (1.25 - abs(e))
        ouv = effile[0] + (effile[1] - effile[0]) * u
        off = e * large * (0.35 + 0.65 * ouv)
        xs, ys = x - dy / k * off, y + dx / k * off
        m = j - i + 1
        larg = [w * math.sin(math.pi * min(1, (q + 0.5) / m) ** 1.6) + 0.6 for q in range(m)]
        forces = [0.25 + 0.75 * (q / m) ** 1.4 for q in range(m)]
        for q in range(m - 1):
            _trait(d, [(xs[i + q], ys[i + q]), (xs[i + q + 1], ys[i + q + 1])], [larg[q], larg[q + 1]], forces[q] * r.uniform(0.9, 1))
        out = np.maximum(out, np.asarray(im, np.float32) * r.uniform(0.45, 1))
    return out


def onde(c, rayon, graine, ecrase=1.0, de=0, a=360, large=10, brins=5, casse=0.35, tourne=0):
    """Front d'onde au pinceau : arcs superposés, rompus, jamais un cercle de compas."""
    r = random.Random(graine)
    out = np.zeros((GRAND, GRAND), np.float32)
    rot = math.radians(tourne)
    for _ in range(brins):
        im, d = _toile()
        k = rayon * GRAND * r.uniform(0.90, 1.06)
        n = 90
        ph = [r.uniform(0, 6.28) for _ in range(3)]
        lp = []
        for i in range(n + 1):
            t = math.radians(de + (a - de) * i / n)
            q = k * (1 + 0.014 * math.sin(3 * t + ph[0]) + 0.009 * math.sin(7 * t + ph[1]))
            x, y = q * math.cos(t), q * math.sin(t) * ecrase
            lp.append((c[0] * GRAND + x * math.cos(rot) - y * math.sin(rot), c[1] * GRAND + x * math.sin(rot) + y * math.cos(rot)))
        w0 = large * r.uniform(0.2, 1.7)
        i = 0
        while i < n:
            m = r.randint(8, 46)
            j = min(i + m, n)
            if r.random() > casse:
                l = [w0 * math.sin(math.pi * (q + 0.4) / (j - i + 0.8)) + 0.5 for q in range(j - i + 1)]
                _trait(d, lp[i:j + 1], l, r.uniform(0.5, 1))
            i = j
        out = np.maximum(out, np.asarray(im, np.float32))
    return out


def flammes(p, graine, large=0.30, haut=0.42, n=11, penche=0.0):
    """Langues de feu : larges au pied, tordues, pointues. p : milieu du foyer."""
    r = random.Random(graine)
    im, d = _toile()
    langues = []
    for k in range(n):
        f = r.uniform(-1, 1)
        x0 = p[0] + f * large * 0.5
        h = haut * (1 - 0.62 * abs(f) ** 1.3) * r.uniform(0.55, 1.05)
        ph, amp = r.uniform(0, 6.28), r.uniform(0.012, 0.030)
        w = large * r.uniform(0.13, 0.26) * GRAND
        m = 26
        pts, l = [], []
        for i in range(m + 1):
            t = i / m
            x = x0 + (p[0] - x0) * 0.30 * t + amp * math.sin(ph + 5.5 * t) * t * 1.6 + penche * t * t * haut
            pts.append((x * GRAND, (p[1] - h * t) * GRAND))
            l.append(max(w * (1 - t) ** 0.85 * (0.75 + 0.5 * math.sin(math.pi * min(t * 1.8, 1))), 0.8))
        langues.append((pts, l))
    for ep, long, f in ((1.0, 1.0, 0.22), (0.74, 0.84, 0.44), (0.48, 0.62, 0.72), (0.24, 0.42, 1.0)):  # du bord rouge au cœur blanc
        for pts, l in langues:
            m = max(int(len(pts) * long), 3)
            _trait(d, pts[:m], [max(w * ep * (1 - (q / m) ** 3), 0.6) for q, w in enumerate(l[:m])], f)
    brut = np.asarray(im, np.float32)
    y, x = np.mgrid[0:GRAND, 0:GRAND].astype(np.float32)
    v1, v2 = bruit(brut.shape, 60, graine) - 0.5, bruit(brut.shape, 60, graine + 1) - 0.5
    brut = nd.map_coordinates(brut, [y + v1 * 46, x + v2 * 46], order=1)
    return np.clip(flou(brut, 1.6), 0, 1)


def fumee(p, graine, rayon=0.30, ecrase=1.0):
    """Aura déchirée : la lumière dans la fumée de la forge, jamais un halo rond."""
    y, x = np.mgrid[0:GRAND, 0:GRAND].astype(np.float32) / GRAND
    b = bruit((GRAND, GRAND), 150, graine, 5)
    d = np.hypot(x - p[0], (y - p[1]) / ecrase) / rayon + (b - 0.5) * 1.5
    return np.clip(1 - d, 0, 1) ** 1.5


def colorer(i, teinte):
    """Intensité 0..1 → lumière colorée (à ajouter) : ombre, corps, cœur presque blanc."""
    coeur, corps, ombre = (np.array(c, np.float32) for c in ENERGIES[teinte])
    i = np.clip(i, 0, 1.2)[..., None]
    bas = ombre * np.clip(i / 0.35, 0, 1) + (corps - ombre) * lisse(i, 0.18, 0.58)
    return bas + (coeur - corps) * lisse(i, 0.62, 1.05)


class Toile:
    """L'image en cours, fond transparent. L'énergie se pose derrière ou devant l'objet."""

    def __init__(self, graine, teinte="melee"):
        self.rgb = np.zeros((GRAND, GRAND, 3), np.float32)
        self.a = np.zeros((GRAND, GRAND), np.float32)
        self.graine, self.teinte = graine, teinte
        # L'énergie s'use en brins avant le bord de l'image : jamais coupée net au carré
        y, x = np.abs(np.mgrid[0:GRAND, 0:GRAND].astype(np.float32) / (GRAND - 1) - 0.5)
        self.libre = lisse(np.maximum(x, y) + (bruit((GRAND, GRAND), 26, graine + 9) - 0.5) * 0.10, 0.495, 0.425)

    def calque(self, rgb, a):
        a = np.clip(a, 0, 1)
        n = a + self.a * (1 - a)
        self.rgb = (rgb * a[..., None] + self.rgb * (self.a * (1 - a))[..., None]) / np.maximum(n, 1e-4)[..., None]
        self.a = n
        return self

    def energie(self, i, teinte=None, halo=11, fort=1.0):
        """Traits vifs et leur lueur courte. Opacité tirée de la lumière elle-même : se lit sur tous les fonds."""
        teinte = teinte or self.teinte
        i = np.clip(i, 0, 1) * self.libre
        lueur = np.clip(flou(i, 3.2) * 0.75 + flou(i, halo) * 1.5 + flou(i, halo * 2.8) * 1.2, 0, 0.60)
        t = np.maximum(i * 1.05, lueur * 0.75) * fort
        c = colorer(t, teinte)
        m = np.maximum(c.max(-1), 1e-4)
        a = np.clip(np.maximum(lisse(i, 0.05, 0.5), lueur * 1.15) * min(fort, 1), 0, 1)
        return self.calque(np.clip(c / m[..., None] * np.maximum(m, 0.55)[..., None], 0, 1), a)

    def brume(self, i, teinte=None):
        """Fumée éclairée : sombre au bord, à la couleur au cœur, jamais opaque."""
        _, corps, ombre = (np.array(c, np.float32) for c in ENERGIES[teinte or self.teinte])
        i = np.clip(i, 0, 1) * self.libre
        c = ombre * 0.75 + (corps * 0.80 - ombre * 0.75) * lisse(i, 0.12, 0.62)[..., None]
        return self.calque(c, np.clip(i * 1.35, 0, 0.82))

    def rougir(self, vif, teinte=None, force=0.9):
        """La lumière des matières chargées déborde sur ce qui les entoure."""
        teinte = teinte or self.teinte
        corps = np.array(ENERGIES[teinte][1], np.float32)
        g = np.clip(flou(vif, 9) * 0.8 + flou(vif, 28) * 1.1, 0, 1) * force
        self.rgb = 1 - (1 - self.rgb) * (1 - corps * (g * self.a)[..., None] * 0.62)
        dehors = np.clip(g * 0.85, 0, 0.8) * (1 - self.a)
        n = self.a + dehors
        self.rgb = (self.rgb * self.a[..., None] + corps * dehors[..., None]) / np.maximum(n, 1e-4)[..., None]
        self.a = n
        return self

    def finir(self, px=384):
        return finir(self.rgb, self.a, self.graine, px)


def petit(rgb, a, matte, px=112, chaud=False, rond=False):
    """La même image pour une case de 32 à 64 px : objet agrandi, contour d'encre épais, valeurs franches, ni fumée ni étincelle isolée."""
    ys, xs = np.nonzero(matte > 0.5)
    y0, y1, x0, x1 = ys.min(), ys.max(), xs.min(), xs.max()
    cote = int(max(y1 - y0, x1 - x0) * 1.10)
    cy, cx = (y0 + y1) // 2, (x0 + x1) // 2
    m = cote
    pre = np.pad(np.concatenate([rgb, a[..., None], matte[..., None]], -1), ((m, m), (m, m), (0, 0)))
    pre = pre[cy + m - cote // 2:cy + m - cote // 2 + cote, cx + m - cote // 2:cx + m - cote // 2 + cote]
    c, q, o = pre[..., :3], pre[..., 3], pre[..., 4]
    y, x = np.mgrid[0:cote, 0:cote].astype(np.float32) / (cote - 1) - 0.5
    q = q * lisse(np.maximum(np.abs(x), np.abs(y)), 0.5, 0.42)  # l'énergie s'éteint avant le bord recadré
    if rond:  # un anneau plus large que l'objet serait coupé au carré
        q = q * lisse(np.hypot(x, y), 0.55, 0.45)
    c = brosse(c, np.maximum(o, q * 0.5), 6)
    lum = c.mean(-1, keepdims=True)  # contraste sur la valeur seule : sur la couleur, l'acier voisin du rouge virait au vert
    c = np.clip(c + (lum - flou(lum, cote * 0.06)) * 0.55, 0, 1) ** 0.82
    lum = c.mean(-1, keepdims=True)
    c = np.clip(lum + (c - lum) * (0.55 + 0.80 * lisse(lum, 0.10, 0.34)), 0, 1)  # l'ombre reste neutre, sinon l'obsidienne vire au bleu
    if chaud:  # la nuit froide borde l'objet de bleu : en petit, cela se lirait comme de la foudre
        c[..., 2] -= np.clip(c[..., 2] - c[..., :2].mean(-1), 0, 1) * 0.85
    trait = lisse(flou((o > 0.5).astype(np.float32), cote * 0.009), 0.05, 0.40)  # l'encre déborde autour de l'objet
    n = np.maximum(np.maximum(o, q * lisse(q, 0.25, 0.75)), trait)
    dedans = np.maximum(o, q * lisse(q, 0.35, 0.8) * (1 - trait))
    c = c * dedans[..., None] + np.array([0.03, 0.025, 0.03], np.float32) * (1 - dedans[..., None])
    s = np.concatenate([c * n[..., None], n[..., None]], -1)
    s = np.stack([np.asarray(Image.fromarray(s[..., k].astype(np.float32)).resize((px, px), Image.LANCZOS)) for k in range(4)], -1)
    n = np.clip(s[..., 3], 0, 1)
    c = np.clip(s[..., :3] / np.maximum(n, 1e-3)[..., None], 0, 1)
    c[n < 0.02] = 0
    return Image.fromarray(np.minimum(np.round(np.concatenate([c, n[..., None]], -1) * 127.5) * 2, 255).astype(np.uint8), "RGBA")


def finir(rgb, a, graine, px=384):
    """Dernière main, la même pour toutes : grain dans la matière, bords libres, taille du jeu."""
    s = a.shape[0]
    g = (bruit((s, s), 3.2, graine + 5, 2) - 0.5) * 0.075 + (bruit((s, s), 22, graine + 6, 2) - 0.5) * 0.07
    lum = rgb.mean(-1)
    rgb = np.clip(rgb * (1 + (g * (1 - 0.6 * lisse(lum, 0.6, 1.0)))[..., None]), 0, 1)
    y, x = np.mgrid[0:s, 0:s].astype(np.float32) / (s - 1) - 0.5
    bord = np.maximum(np.abs(x), np.abs(y))
    a = a * lisse(bord, 0.499, 0.462)
    pre = np.concatenate([rgb * a[..., None], a[..., None]], -1)
    pre = np.stack([np.asarray(Image.fromarray(pre[..., k].astype(np.float32)).resize((px, px), Image.LANCZOS)) for k in range(4)], -1)
    q = np.clip(pre[..., 3], 0, 1)
    c = np.clip(pre[..., :3] / np.maximum(q, 1e-3)[..., None], 0, 1)
    net = c + (c - flou(c, 0.8)) * 0.35
    c = np.clip(np.where(q[..., None] > 0.5, net, c), 0, 1)
    c[q < 0.012] = 0
    q = np.where(q < 0.012, 0, q)
    # Un niveau sur deux : l'œil n'y voit rien et le fichier perd 12 %
    return Image.fromarray(np.minimum(np.round(np.concatenate([c, q[..., None]], -1) * 127.5) * 2, 255).astype(np.uint8), "RGBA")

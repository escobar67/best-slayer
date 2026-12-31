#!/usr/bin/env python3
"""Banc de mixage des bruitages : prises réelles, couches calées à la milliseconde, coup de bélier, nef de fonte.

Tout part des prises CC0 du dépôt (Audio/sources/cc0/oga_aaa_*.ogg) ; la synthèse ne fait que le grave et les notes.
Hasard à graine fixe (nom de l'événement + numéro de prise) : relancer redonne exactement les mêmes sons.
"""
import os
import sys
import zlib

import numpy as np
from scipy import signal

sys.path.insert(0, os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")))
import derive_world_sounds as D  # noqa: E402

SR = D.SR
db, n, hp, lp, bp, sat, fade, dec = D.db, D.n, D.hp, D.lp, D.bp, D.sat, D.fade, D.dec


def norme(x):
    return x / (np.abs(x).max() + 1e-9)


def enveloppe(x, w=0.002):
    k = max(n(w), 1)
    return np.sqrt(np.convolve(x ** 2, np.ones(k) / k, "same") + 1e-18)


def attaque(x):
    """Instant (échantillon) où la prise frappe : première fois à la moitié de son maximum."""
    e = enveloppe(x)
    return int(np.argmax(e > 0.5 * e.max()))


class Geste:
    """Le contexte d'une prise : hasard fixe, calage T et durée d de l'ancien son, couches posées puis mélangées."""

    def __init__(self, nom, i, temps=0.0, duree=0.5, vieux=()):
        self.nom, self.i, self.T, self.d = nom, i, temps, duree
        self.r = np.random.default_rng(zlib.crc32("{}/{}".format(nom, i).encode()))
        self.g0 = zlib.crc32(nom.encode())
        self.couches, self.vieux = [], vieux

    # -- matières
    def choix(self, famille):
        """Prise de la famille (« epee_ » ou liste) : l'ordre est tiré par événement, deux prises voisines ne se répètent pas."""
        if isinstance(famille, str):
            if not famille.endswith("_"):
                return famille
            stem = "oga_aaa_" + famille
            famille = sorted((f[8:-4] for f in os.listdir(D.CC0) if f.startswith(stem) and f[len(stem):-4].isdigit()),
                             key=lambda k: int(k.rsplit("_", 1)[1]))
        o = np.random.default_rng(self.g0 + zlib.crc32(famille[0].encode())).permutation(len(famille))
        return famille[o[self.i % len(famille)]]

    def p(self, famille, r=1.0, a=0.0, d=None, ecart=0.045):
        """Prise à la hauteur r (petit écart fixe par prise), de a à a + d s, crête à 1."""
        return D.S("aaa_" + self.choix(famille), r * (1 + ecart * self.r.uniform(-1, 1)), a, d)

    def matiere(self, famille, d, r=1.0):
        """d s de matière continue (souffle, feu, vapeur), prises à un endroit tiré au hasard, bouclées sans raccord audible."""
        x = sans_raies(self.p(famille, r))
        m = n(d + 0.05)
        if len(x) > m:
            v = enveloppe(x, 0.05)       # certaines prises ont des silences : on garde le tirage le plus plein
            a = max((int(self.r.integers(0, len(x) - m)) for _ in range(12)), key=lambda k: min(v[k:k + m:480].min(), 0.1 * v.max()))
            x = x[a:a + m]
        e = np.maximum(enveloppe(x, 0.05), 0.02 * enveloppe(x, 0.05).max())
        return norme(D.fit(x / e, d))

    def b(self, cles, r=1.0, a=0.0, d=None):
        """Prise déjà dans le dépôt avant la refonte (sources/cc0/oga_<clé>.ogg), choisie à tour de rôle."""
        cles = [cles] if isinstance(cles, str) else cles
        cles = sorted(k for c in cles for k in ([c] if not c.endswith("_") else
                      [f[4:-4] for f in os.listdir(D.CC0) if f.startswith("oga_" + c) and f[4 + len(c):-4].isdigit()]))
        return D.S(cles[(self.i + self.g0) % len(cles)], r * (1 + 0.04 * self.r.uniform(-1, 1)), a, d)

    def ancien(self, r=1.0, cale=False):
        """Le son d'avant la refonte, comme une couche : il garde la voix ou le rythme que le joueur connaît. Cale T sur lui."""
        x = self.vieux[self.i % len(self.vieux)]
        tour = self.i // len(self.vieux)
        r *= (1.0, 0.955, 1.05, 0.92)[tour % 4]
        x = D.rate(norme(x), r)
        e = np.convolve(D.K(x) ** 2, np.ones(480) / 480, "same")
        pic = int(np.argmax(e))
        if cale:         # toutes les prises frappent au même instant : celui de l'animation
            k = pic - n(self.T)
            return fade(x[k:], 0.004) if k > 0 else np.concatenate([np.zeros(-k), x])
        self.T = pic / SR
        return x

    # -- couches
    def pose(self, x, t=0.0, g=0.0, frappe=True, jeu=0.0):
        """Ajoute x à g dB ; frappe : c'est son attaque qui tombe à t, pas son début."""
        t += jeu * self.r.uniform(-1, 1)
        g += self.r.uniform(-1.2, 1.2)
        k = n(t) - (attaque(x) if frappe else 0)
        if k < 0:
            x, k = fade(x[-k:], 0.0015), 0
        self.couches.append((x * db(g), k))
        return self

    def mix(self, colle=4.0):
        """Somme des couches ; colle : saturation commune, elle soude les couches en un seul objet."""
        y = np.zeros(max(k + len(x) for x, k in self.couches))
        for x, k in self.couches:
            y[k:k + len(x)] += x
        self.couches = []
        y = norme(y)
        return sat(y, colle) if colle else y

    # -- synthèse
    def belier(self, f0=115.0, f1=43.0, tau=0.045, t60=0.35, drive=9.0):
        """Coup de bélier : grave qui tombe de f0 à f1, saturé pour rester entendu sur de petites enceintes."""
        v = 1 + 0.07 * self.r.uniform(-1, 1)
        t = np.arange(n(t60 * 1.15)) / SR
        f = v * (f1 + (f0 - f1) * np.exp(-t / tau))
        x = np.sin(2 * np.pi * np.cumsum(f) / SR + 0.4 * self.r.uniform(-1, 1)) * 10 ** (-3 * t / t60)
        return fade(lp(sat(x, drive), 900), 0.0015, 0.02)

    def modes(self, partiels, d, t60, flou=0.0, jeu=0.012):
        """Objet qui sonne : partiels (Hz, dB) ; flou : jumeau désaccordé de chaque partiel, le battement d'un métal fêlé. jeu : écart de hauteur entre prises."""
        t = np.arange(n(d)) / SR
        y = np.zeros(len(t))
        for f, g in partiels:
            f *= 1 + jeu * self.r.uniform(-1, 1)
            tau = t60 / (1 + (f / 2600.0) ** 1.2)
            for ff, gg in ((f, 0), (f * (1 + flou), -3)) if flou else ((f, 0),):
                y += db(g + gg) * np.sin(2 * np.pi * ff * t + self.r.uniform(0, 6.28)) * 10 ** (-3 * t / tau)
        return fade(norme(y), 0.0012, 0.02)

    def note(self, accord, d, t60, timbre=(0, -9, -17, -26), up=0.004):
        """Notes justes (Hz), timbre de barre frappée : partiels 1, 2,76, 5,4, 8,9."""
        parts = [(f * k, g + (0 if k == 1 else self.r.uniform(-5, 4))) for f in accord for k, g in zip((1, 2.756, 5.404, 8.933), timbre) if f * k < 15000]
        return fade(self.modes(parts, d, t60, jeu=0.0025), up)

    def souffle(self, famille, d, pic, f=(400.0, 2600.0, 500.0), larg=1.3, montee=2.6, chute=0.09, r=1.0):
        """Air fendu : matière réelle filtrée par une bande qui monte puis retombe (effet Doppler), au plus fort à pic s."""
        x = self.matiere(famille, d, r)
        u = np.arange(len(x)) / SR
        fc = np.where(u < pic, f[0] * (f[1] / f[0]) ** np.clip(u / max(pic, 1e-3), 0, 1) ** 1.6,
                      f[2] + (f[1] - f[2]) * np.exp(-(u - pic) / (chute * 1.1)))
        x = bande(x, fc, larg)
        x = x / np.maximum(enveloppe(x, 0.03), 1e-6)
        e = np.where(u < pic, np.clip(u / max(pic, 1e-3), 0, 1) ** montee, np.exp(-(np.maximum(u - pic, 0) / chute) ** 1.25))
        return norme(fade(x * e, 0.002, 0.03))

    def grains(self, famille, d, combien, r=(0.8, 1.4), pente=1.6, coupe=0.12):
        """Pluie d'éclats (étincelles, gravats, verre) : beaucoup au choc, de plus en plus rares."""
        y = np.zeros(n(d + coupe / r[0] + 0.05))
        for _ in range(combien):
            a = d * self.r.random() ** pente
            x = dec(D.S("aaa_" + (famille if not famille.endswith("_") else self._au_hasard(famille)), self.r.uniform(*r), 0, coupe), coupe * 1.4)
            k = n(a)
            y[k:k + len(x)] += x * db(-34 * a / d - self.r.uniform(3, 12) - (6 if a > 0.12 else 0))
        return norme(y)

    def _au_hasard(self, famille):
        garde, self.i = self.i, int(self.r.integers(0, 64))
        k = self.choix(famille)
        self.i = garde
        return k


def bande(x, fc, larg):
    """Filtre passe-bande dont le centre fc(t) bouge ; larg en octaves (cloche)."""
    N = 1024
    f, t, Z = signal.stft(x, SR, nperseg=N, noverlap=N * 3 // 4)
    c = np.interp(t * SR, np.arange(len(fc)), fc)
    o = np.log2(np.maximum(f, 20)[:, None] / c[None, :])
    _, y = signal.istft(Z * np.exp(-0.5 * (o / (larg / 2)) ** 2), SR, nperseg=N, noverlap=N * 3 // 4)
    y = y[:len(x)]
    return np.concatenate([y, np.zeros(len(x) - len(y))])


_NEFS = {}
COIN = [1]      # endroit de la halle où tombe la prise en cours (posé par construire.py) : même lieu, jamais les mêmes reflets


def nef(t60=1.1, graine=1, metal=0.35):
    """Réponse de la « nef de fonte » : une halle sombre dont les tôles résonnent. Le même lieu derrière tous les sons."""
    cle = (round(t60, 2), graine, metal)
    if cle not in _NEFS:
        rng = np.random.default_rng(graine)
        t = np.arange(n(t60)) / SR
        y = np.zeros(len(t))
        for lo, hi, k, g in ((60, 250, 0.9, 1.0), (250, 900, 1.0, 1.0), (900, 2800, 0.7, 0.6), (2800, 8000, 0.36, 0.3)):
            b = signal.sosfilt(signal.butter(2, [lo, hi], "bp", fs=SR, output="sos"), rng.standard_normal(len(t)))
            y += g * b / b.std() * 10 ** (-3 * t / (t60 * k))
        y *= np.minimum(1, (t / 0.02) ** 0.7)                       # la salle se remplit
        for f in (187, 263, 411, 587, 742, 1090, 1533, 2210):      # tôles : partiels serrés, jamais une note
            y += metal * 1.6 * np.sin(2 * np.pi * f * (1 + 0.07 * rng.uniform(-1, 1)) * t + rng.uniform(0, 6.28)) * 10 ** (-3 * t / (t60 * 0.8))
        for a, g in ((0.011, 9), (0.017, -7), (0.026, 6), (0.041, -5)):   # premiers murs
            y[n(a)] += g
        _NEFS[cle] = y / np.sqrt((y ** 2).sum())
    return _NEFS[cle]


def salle(x, g=-15.0, t60=1.1, metal=0.35, bas=90.0, graine=None):
    """Ajoute la nef derrière x : g = niveau du plus fort de la queue sous la crête du son."""
    w = hp(signal.fftconvolve(hp(x, bas), nef(t60, graine or COIN[0], metal * 0.4)), bas)
    w = w / (enveloppe(w, 0.02).max() + 1e-9) * enveloppe(x, 0.02).max() * db(g)
    w[:len(x)] += x
    return fade(w, 0, 0.05)


def ecrase(x, seuil=-16.0, ratio=4.0, att=0.004, rel=0.09):
    """Compresseur : l'attaque passe, le corps remonte. C'est lui qui donne la densité d'un coup."""
    e = enveloppe(x, 0.004) / (np.abs(x).max() + 1e-9)
    want = np.minimum(0, (seuil - 20 * np.log10(e + 1e-6)) * (1 - 1 / ratio))
    k = 48
    w = want[::k]
    out, y = np.empty(len(w)), 0.0
    ca, cr = np.exp(-k / SR / att), np.exp(-k / SR / rel)
    for j, v in enumerate(w):
        y = v + (y - v) * (ca if v < y else cr)
        out[j] = y
    return norme(x * db(np.interp(np.arange(len(x)), np.arange(len(w)) * k, out)))


def mord(x, t, g=5.0, tau=0.045):
    """Rend au choc sa place : +g dB à l'instant t, qui s'efface en tau s. Le roulement suit, il ne dépasse plus."""
    u = np.arange(len(x)) / SR - t
    return norme(x * db(g * np.exp(-np.maximum(u, 0) / tau) * np.clip(u / 0.002 + 1, 0, 1)))


def sans_raies(x, garde=3.0):
    """Ôte les ronflements d'une matière bruitée : une raie tenue ressortirait en sifflement une fois la prise égalisée et filtrée."""
    N = 4096
    if len(x) < N:
        return x
    _, _, Z = signal.stft(x, SR, nperseg=N)
    v = 10 * np.log10((np.abs(Z) ** 2).mean(1) + 1e-16)
    trop = np.maximum(v - signal.medfilt(v, 31) - garde, 0)
    trop[:2] = 0
    trop = D.maxf(trop, 1) if trop.max() > 0 else trop
    return signal.istft(Z * db(-trop)[:, None], SR, nperseg=N)[1][:len(x)]


def devant(x, t, marge):
    """Le choc reste devant : passé t + 70 ms, rien ne remonte à moins de marge dB de lui (éclat isolé, roulement, écho)."""
    v = np.sqrt(np.maximum(signal.fftconvolve(x ** 2, np.hanning(n(0.012)) / np.hanning(n(0.012)).sum(), "same"), 1e-14))
    ref = v[max(n(t - 0.012), 0):n(t + 0.05)].max() * db(-marge)
    u = np.arange(len(x)) / SR - t
    crete = np.abs(x)[max(n(t - 0.012), 0):n(t + 0.05)].max() * db(-0.7 * marge)       # un éclat très bref passe sous la moyenne
    besoin = np.where(u > 0.06, np.minimum(np.minimum(1, ref / v), crete / np.maximum(D.maxf(np.abs(x), n(0.002)), 1e-9)), 1.0)
    k = n(0.012)
    besoin = -D.maxf(-besoin, k) if besoin.min() < 1 else besoin
    w = np.hanning(k + 2)[1:-1]
    return x * np.convolve(np.pad(besoin, k, "edge"), w / w.sum(), "same")[k:-k]


def dense(x, cible_db, plafond=-2.0, reste=3.0):
    """Crêtes arrondies avant le limiteur : il ne garde que `reste` dB à prendre, le début du coup n'est plus écrasé."""
    for _ in range(5):
        x = x * db(cible_db - D.punch(x))
        haut = db(plafond + reste)
        if np.abs(x).max() <= haut * 1.02:
            break
        g = 0.55 * haut
        a = np.abs(x)
        x = np.where(a > g, np.sign(x) * (g + (haut - g) * np.tanh((a - g) / (haut - g))), x)
    return x


def envers(x, d):
    """Le son à l'envers sur d s : l'air est aspiré avant le coup."""
    return fade(D.rev(x[:n(d)]), 0.01, 0.002)


BANDES = ((20, 90), (90, 300), (300, 1500), (1500, 5000), (5000, 20000))


def equilibre(x, cible, limite=16.0, tours=4):
    """Ramène l'énergie des cinq bandes vers la cible par une courbe douce (jamais plus de `limite` dB) : la balance d'un ingénieur du son."""
    total = np.zeros(5)
    centres = np.log2([45, 165, 670, 2700, 9000])
    N = 2 ** int(np.ceil(np.log2(len(x) + 4096)))
    f = np.fft.rfftfreq(N, 1 / SR)
    X = np.fft.rfft(x, N)
    y = x
    for _ in range(tours):
        P = np.abs(np.fft.rfft(y, N)) ** 2
        b = np.array([P[(f >= lo) & (f < hi)].sum() for lo, hi in BANDES])
        total = np.clip(total + 0.8 * 10 * np.log10(np.maximum(cible, 1e-4) / np.maximum(b / b.sum(), 1e-7)), -limite, limite)
        total -= max(total.min() + limite * 0.6, 0) if total.min() > 0 else 0
        g = np.interp(np.log2(np.maximum(f, 10)), centres, total)
        # phase minimale : aucun pré-écho devant l'attaque
        c = np.fft.irfft(g * np.log(10) / 20, N)
        w = np.zeros(N)
        w[0] = w[N // 2] = 1
        w[1:N // 2] = 2
        y = np.fft.irfft(X * np.exp(np.fft.rfft(c * w)), N)[:len(x)]
    return norme(fade(y, 0.0005, 0.02))

#!/usr/bin/env python3
"""Table de montage : de vraies prises de studio, posées telles quelles ou presque.

Une couche = une prise + son niveau, sa hauteur, son instant. Aucun son n'est fabriqué ici : on choisit, on coupe, on cale les attaques, on mélange.
La banque (BOOM Library, Flame Sound, 99Sounds, Sonniss GDC) reste sur le PC : ses licences interdisent de la publier.
"""
import json
import os
import zlib

import numpy as np
import soundfile as sf
from scipy import signal

import derive_world_sounds as D

SR = D.SR
BANQUE = os.environ.get("BS_BANQUE", "/root/bank")      # dossiers pc/ et sn/ de fichiers .flac 48 kHz, plus index.json (analyser.py)
RECETTES = {}
_INDEX, _LUS = {}, {}


def index():
    """{nom de fichier: [[début, durée, instant du pic, crête, bandes], …]} : les coups trouvés dans chaque prise."""
    if not _INDEX:
        with open(os.path.join(BANQUE, "index.json")) as h:
            _INDEX.update(json.load(h))
    return _INDEX


def trouve(cle):
    """Une clé = numéro de prise Sonniss (« 4031 ») ou morceau de nom, plus « #2 » pour le deuxième coup seulement."""
    nom, _, k = cle.partition("#")
    if nom.isdigit():
        r = [f for f in index() if f.startswith("%04d__" % int(nom))]
    else:
        r = [f for f in index() if nom in f]
    assert len(r) == 1, (cle, r[:4])
    coups = index()[r[0]]
    assert coups, cle
    return [(r[0], c) for c in ([coups[int(k) - 1]] if k else coups)]


def lit(f):
    if f not in _LUS:
        p = next(q for q in (os.path.join(BANQUE, d, f) for d in ("sn", "pc")) if os.path.exists(q))
        x, sr = sf.read(p, always_2d=True, dtype="float64")
        assert sr == SR, f
        _LUS[f] = x if x.shape[1] == 2 else np.repeat(x[:, :1], 2, 1)
    return _LUS[f]


def filtre(x, f, genre):
    return signal.sosfilt(signal.butter(2, f, genre, fs=SR, output="sos"), x, axis=0)


def mono(x):
    """Somme des deux côtés, sauf si elle s'annule : alors le côté le plus fort."""
    m = x.mean(1)
    c = x[:, int((x[:, 1] ** 2).sum() > (x[:, 0] ** 2).sum())]
    return m if (m ** 2).sum() > 0.4 * (c ** 2).sum() else c


def ouverture(m):
    """Instant où la prise frappe : l'enveloppe (2 ms, pondérée comme l'oreille) atteint 45 % de son maximum."""
    e = np.sqrt(np.convolve(D.K(m) ** 2, np.ones(96) / 96, "same"))
    return int(np.argmax(e > 0.45 * e.max()))


def sommet(m):
    return int(np.argmax(np.convolve(D.K(m) ** 2, np.ones(480) / 480, "same")))


class L:
    """Une couche. src : clés de prises (chaque prise du jeu prend la suivante) ; g dB ; st demi-tons ; t s après le temps fort ;
    hp/lp Hz ; d : longueur gardée après le coup ; cale « coup » (attaque) ou « pic » (sommet, pour un passage d'air) ; env : à l'envers."""

    def __init__(self, src, g=0.0, st=0.0, t=0.0, hp=None, lp=None, d=None, cale="coup", jeu=0.6, env=False, avant=None):
        self.src = src.split() if isinstance(src, str) else src
        self.g, self.st, self.t, self.hp, self.lp, self.d, self.cale, self.jeu, self.env, self.avant = g, st, t, hp, lp, d, cale, jeu, env, avant

    def rend(self, i, rng, decal, seul=False):
        """(onde stéréo au niveau entendu 0 dB, échantillon du temps fort)"""
        # les prises alternent d'abord entre fichiers, puis entre coups d'un même fichier
        listes = [trouve(c) for c in self.src]
        suite = [li[k] for k in range(max(map(len, listes))) for li in listes if k < len(li)]
        f, (a, dur, _, _, _) = suite[(i + decal) % len(suite)]
        x = lit(f)
        n0, n1 = max(D.n(a) - 240, 0), min(D.n(a + dur) + 1200, len(x))
        x = x[n0:n1].copy()
        if self.env:
            x = x[::-1].copy()
        tour = (i + decal) // len(suite)
        st = self.st + self.jeu * rng.uniform(-1, 1) + (0, -1.3, 1.1, -2.2)[tour % 4]
        r = 2 ** (st / 12)
        if abs(r - 1) > 1e-3:
            x = _hauteur(x, r)
        if self.hp:
            x = filtre(x, self.hp, "hp")
        if self.lp:
            x = filtre(x, self.lp, "lp")
        m = mono(x)
        k = ouverture(m) if self.cale == "coup" else sommet(m)
        if self.d:
            fin = min(k + D.n(self.d), len(x))
            x = x[:fin]
            x *= meurt(fin, min(k + D.n(0.25 * self.d), fin - 48), 30)[:, None]
        if self.avant is not None and k > D.n(self.avant):
            s = k - D.n(self.avant)
            x, k = x[s:], k - s
            q = min(max(D.n(0.4 * self.avant), 48), len(x))
            x[:q] *= np.linspace(0, 1, q)[:, None] ** 2
        q = min(240, len(x))
        x[-q:] *= np.linspace(1, 0, q)[:, None]
        return x * D.db(-D.punch(mono(x))), k


def _hauteur(x, r):
    """Plus aigu et plus court, ou plus grave et plus long : la prise est relue plus vite, comme une bande."""
    p = np.arange(0, len(x) - 1, r)
    if r > 1:
        x = signal.sosfiltfilt(signal.butter(8, min(0.92 / r, 0.98), output="sos"), x, axis=0)
    from scipy.interpolate import CubicSpline
    return CubicSpline(np.arange(len(x)), x, axis=0)(p)


def devant(x, t, marge, pente=0.0):
    """Le choc reste devant : passé t + 60 ms, rien ne remonte à moins de marge dB de lui, puis le plafond descend de « pente » dB par seconde
    (la chute d'un vrai choc : ni plateau, ni second coup). Un fader qu'on baisse, sans toucher au timbre."""
    m, w = mono(x), np.hanning(D.n(0.01))
    a, b = max(D.n(t - 0.015), 0), D.n(t + 0.055)
    besoin = np.ones(len(m))
    for z in (D.K(m), m):
        v = np.sqrt(np.maximum(signal.fftconvolve(z ** 2, w / w.sum(), "same"), 1e-14))
        plafond = marge + pente * np.maximum(np.arange(len(v)) / SR - t - 0.05, 0)
        besoin = np.minimum(besoin, v[a:b].max() * D.db(-plafond) / v)
    besoin[:b] = 1
    k = D.n(0.02)
    besoin = -D.maxf(-besoin, k)
    f = np.hanning(k + 2)[1:-1]
    return x * np.convolve(np.pad(besoin, k, "edge"), f / f.sum(), "same")[k:-k][:, None]


def allege(y, part=0.6):
    """Le grave cède, le reste ne bouge pas : assez de médium pour un portable, et au plus « part » de l'énergie sous 120 Hz."""
    bas = signal.sosfiltfilt(signal.butter(2, 150, "lp", fs=SR, output="sos"), y, axis=0)
    hz = np.fft.rfftfreq(len(y), 1 / SR) < 120
    for a in np.arange(0, 0.96, 0.06):
        m = mono(y - a * bas)
        p = np.abs(np.fft.rfft(m)) ** 2
        if D.punch(m) - D.punch(D.hp(m, 200)) < 3.7 and p[hz].sum() < part * p.sum():
            break
    return y - a * bas


def meurt(n, h, db=38.0):
    """Fin naturelle : tenue jusqu'à l'échantillon h, puis l'énergie s'en va jusqu'à -db, comme dans une pièce ; jamais de coupe nette."""
    u = np.clip((np.arange(n) - h) / max(n - h, 1), 0, 1)
    q = max(int(0.15 * (n - h)), 1)
    return D.db(-db * u ** 1.25) * np.clip((n - np.arange(n)) / q, 0, 1)


def mordant(x, t, plus):
    """Les 8 premières ms du choc passent devant son corps : +plus dB au-dessus de 1,5 kHz, éteints en 15 ms."""
    haut = filtre(x, 1500, "hp")
    u = np.arange(len(x)) / SR - t
    return x + haut * ((D.db(plus) - 1) * np.exp(-np.maximum(u - 0.008, 0) / 0.008) * np.clip(1 + u / 0.003, 0, 1))[:, None]


def tranche(x, t, plus=12.0):
    """L'attaque d'abord : si le grave s'ouvre après le choc, les 40 premières ms montent (de plus dB au maximum), comme un fader."""
    m = mono(x)
    v = np.sqrt(np.convolve(D.K(m) ** 2, np.ones(96) / 96, "same"))
    tot = v[:D.n(t + 0.014)].max() if len(v) else 1
    g = min(max(20 * np.log10(v.max() * 0.75 / (tot + 1e-9)), 0), plus)
    u = np.arange(len(m)) / SR - t
    return x * D.db(g * np.exp(-np.maximum(u - 0.012, 0) / 0.03))[:, None]


def arrondi(x, haut):
    """Pointes adoucies au-dessus de haut : quelques dB de densité pour un son très bref."""
    a = np.abs(x)
    g = 0.6 * haut
    return np.where(a > g, np.sign(x) * (g + (haut - g) * np.tanh((a - g) / (haut - g))), x)


def limite(x, haut=0.84):
    """Limiteur à anticipation (1,5 ms) : attrape les crêtes, laisse le corps."""
    pk = np.abs(x).max(1)
    if pk.max() <= haut:
        return x
    k = D.n(0.0015)
    fen = np.hanning(k + 2)[1:-1]
    g = np.convolve(np.minimum(1, haut / np.maximum(D.maxf(pk, k), 1e-9)), fen / fen.sum(), "same")
    # retour en 60 ms : pas de pompage dans la queue
    y, c = np.empty(len(g[::24])), np.exp(-24 / SR / 0.06)
    s = 1.0
    for j, v in enumerate(g[::24]):
        s = v if v < s else v + (s - v) * c
        y[j] = s
    g = np.minimum(g, np.interp(np.arange(len(g)), np.arange(len(y)) * 24, y))
    return np.clip(x * g[:, None], -0.88, 0.88)


def monte(nom, i, couches, T, niveau, long, stereo, marge=None, seul=False, part=0.6):
    """Pose les couches, le temps fort à T ; rend le son fini."""
    graine = zlib.crc32(nom.encode())
    rng = np.random.default_rng([graine, i])
    bouts, deb, fin = [], 0, 0
    for j, c in enumerate(couches):
        x, k = c.rend(i, rng, 0, seul and c.cale == "coup")
        a = D.n(T + c.t) - k
        bouts.append((x * D.db(c.g), a))
        fin = max(fin, a + len(x))
    y = np.zeros((fin, 2))
    for x, a in bouts:
        if a < 0:                        # le jeu lance le son au coup : l'élan d'avant est coupé, sur 3 ms
            x = x[-a:].copy()
            q = min(144, len(x))
            x[:q] *= np.linspace(0, 1, q)[:, None]
            a = 0
        y[a:a + len(x)] += x
    if not stereo:
        y = np.repeat(mono(y)[:, None], 2, 1)
    y = filtre(y, 30, "hp")
    n1 = min(len(y), D.n(long))
    y = y[:n1]
    h = min(D.n(T + (0.05 if seul else 0.12 if marge is not None else 0.5 * long)), n1 - D.n(0.05))
    y *= meurt(n1, h, 38 if marge is not None else 30)[:, None]
    y = allege(y, part)
    if marge is not None:
        for _ in range(4):
            if T < 0.05:
                y = tranche(y, T)
            y = devant(y, T, marge, (30 if seul else 16) / long)
        y = mordant(y, T, 7 if seul else 4)
    # le niveau de l'ancien son ; s'il faut trop prendre aux crêtes, on accepte jusqu'à 3 dB de moins plutôt qu'un pavé
    vise = niveau
    for tour in range(7):
        y *= D.db(vise - D.punch(mono(y)))
        if np.abs(y).max() <= 0.85:
            break
        if tour == 2:
            vise = max(niveau - 3, D.punch(mono(limite(arrondi(y, 1.1)))))
            y *= D.db(vise - D.punch(mono(y)))
        y = limite(arrondi(y, 1.1) if np.abs(y).max() > 1.1 else y)
        if marge is not None:
            y = devant(y, T, marge, (30 if seul else 16) / long)
    e = np.abs(y).max(1)
    dernier = np.nonzero(e > e.max() * D.db(-55))[0][-1]
    y = y[:min(dernier + D.n(0.02), len(y))]
    q = min(D.n(0.012), len(y))
    y[-q:] *= np.linspace(1, 0, q)[:, None]
    q = min(72, len(y))
    y[:q] *= np.linspace(0, 1, q)[:, None]
    return y if stereo else y[:, 0]


def son(nom, prises, *couches, niveau=0.0, long=None, stereo=False, T=None, marge=None, seul=False):
    """Déclare le son d'un événement. T : instant du temps fort, si l'ancien son ne fait pas foi."""
    assert nom not in RECETTES, nom
    RECETTES[nom] = dict(prises=prises, couches=couches, niveau=niveau, long=long, stereo=stereo, T=T, marge=marge, seul=seul)

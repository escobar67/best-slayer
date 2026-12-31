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


def tenue(x, duree, depart, rng):
    """Une matière continue tirée d'une vraie prise : de longs morceaux (0,3 s) pris là où elle vit, fondus les uns dans les autres, qui montent."""
    m = mono(x)
    v = np.sqrt(np.convolve(m ** 2, np.ones(D.n(0.05)) / D.n(0.05), "same"))
    ok = np.nonzero(v > v.max() * D.db(-14))[0]
    g = min(D.n(0.3), len(x))
    lo, hi = min(ok[0], len(x) - g), max(min(ok[-1], len(x) - g), 0)
    n, y = D.n(duree), np.zeros((D.n(duree) + 2 * g, 2))
    w = np.sqrt(np.hanning(g))[:, None]
    for a in range(0, n + g, g // 3):
        b = rng.integers(min(lo, hi), max(lo, hi) + 1)
        z = x[b:b + g]
        y[a:a + g] += z / (np.sqrt((z ** 2).mean()) + 1e-9) * w
    y = y[g // 2:g // 2 + n] * D.db(np.linspace(depart, 0, n))[:, None]
    q = min(D.n(0.05), n // 3)
    y[:q] *= np.linspace(0, 1, q)[:, None]
    y[-q:] *= np.linspace(1, 0, q)[:, None]
    return y * D.db(-D.punch(mono(y)))


class L:
    """Une couche. src : clés de prises (chaque prise du jeu prend la suivante) ; g dB ; st demi-tons ; t s après le temps fort ;
    hp/lp Hz ; d : longueur gardée après le coup ; cale « coup » (attaque) ou « pic » (sommet, pour un passage d'air) ; env : à l'envers.
    tend : (durée, dB au départ) : la matière de la prise, tenue sans trou pendant cette durée et qui monte jusqu'à 0 dB."""

    def __init__(self, src, g=0.0, st=0.0, t=0.0, hp=None, lp=None, d=None, cale="coup", jeu=0.6, env=False, avant=None, tend=None):
        self.src = src.split() if isinstance(src, str) else src
        self.g, self.st, self.t, self.hp, self.lp, self.d, self.cale, self.jeu, self.env, self.avant, self.tend = g, st, t, hp, lp, d, cale, jeu, env, avant, tend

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
        if self.tend:
            return tenue(x, *self.tend, rng), 0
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


def large(y, but=-7.0):
    """Le grave au centre (sous 180 Hz), le reste ouvert : l'écart entre les deux côtés vise but dB sous le centre, comme les prises pro."""
    m, c = y.mean(1), (y[:, 0] - y[:, 1]) / 2
    c = signal.sosfiltfilt(signal.butter(2, 180, "hp", fs=SR, output="sos"), c)
    e = np.sqrt((c ** 2).mean()) / (np.sqrt((D.hp(m, 180) ** 2).mean()) + 1e-9)
    if e > 1e-3:
        c = c * np.clip(D.db(but) / e, 0.25, 3)
    return np.stack([m + c, m - c], 1)


def comble(y, plus=14.0, creux=10.0):
    """Une annonce d'attaque monte d'un trait : entre ses deux temps forts, ce qui tombe à plus de creux dB remonte (de plus dB au maximum), comme un fader.
    Rien n'est ajouté : c'est la matière déjà là qui s'entend."""
    m, pas = D.K(mono(y)), 240
    v = 20 * np.log10(np.sqrt(np.convolve(m ** 2, np.ones(1440) / 1440, "same"))[::pas] + 1e-6)
    g = np.zeros(len(v))
    for i in range(1, len(v) - 1):
        bord = min(v[:i].max(), v[i + 1:].max())          # le plus faible des deux sommets qui l'entourent
        g[i] = np.clip(bord - creux - v[i], 0, plus)
    f = np.hanning(15)[1:-1]
    g = np.convolve(g, f / f.sum(), "same")
    z = y * D.db(np.interp(np.arange(len(y)), np.arange(len(g)) * pas, g))[:, None]
    return z * min(1, 0.85 / np.abs(z).max())


def mate(y, t, garde=11.0, plus=30.0):
    """Étouffe tout ce qui tinte : après le choc (t secondes), une raie qui dépasse ses voisines de plus de garde dB redescend à leur hauteur.
    Le fer garde son claquement et son souffle ; la note (« ding »), que l'on entend à chaque coup dans un combat, disparaît."""
    if len(y) < 2048:
        return y
    f, tt, z = signal.stft(y.T, SR, nperseg=2048, noverlap=1792)
    d = 20 * np.log10(np.abs(z).max(0) + 1e-7)
    from scipy.ndimage import median_filter, minimum_filter1d
    trop = np.clip(d - median_filter(d, size=(41, 1)) - garde, 0, plus)
    trop = -minimum_filter1d(-trop, 5, axis=0)                    # la raie et ses flancs
    trop *= np.clip((f - 240) / 120, 0, 1)[:, None] * np.clip((tt - t - 0.02) / 0.05, 0, 1)[None]
    _, x = signal.istft(z * D.db(-trop), SR, nperseg=2048, noverlap=1792)
    x = x.T[:len(y)]
    return np.pad(x, ((0, len(y) - len(x)), (0, 0)))


def tinte(x):
    """La note qui reste après le choc : de combien de dB la raie la plus forte (500 Hz à 9 kHz) dépasse ses voisines, de 60 à 350 ms après la crête."""
    from scipy.ndimage import median_filter
    m = mono(x) if x.ndim > 1 else x
    i = int(np.abs(m).argmax())
    a = m[i + D.n(0.06):i + D.n(0.35)]
    if len(a) < 4096 or np.sqrt((a ** 2).mean()) < np.abs(m).max() * D.db(-45):
        return 0.0
    f, p = signal.welch(a, SR, nperseg=4096)
    d = 10 * np.log10(p + 1e-14)
    e = (d - median_filter(d, 61))[(f > 500) & (f < 9000) & (d > d.max() - 30)]
    return float(e.max()) if len(e) else 0.0


def detache(y, t, plus=3.0, creux=6.0):
    """La claque se détache du corps : +plus dB pendant 12 ms, un creux de 30 à 65 ms, puis le corps revient. C'est ce contraste qui frappe."""
    u = np.arange(len(y)) / SR - t
    g = plus * np.clip(1 - np.maximum(u - 0.012, 0) / 0.012, 0, 1) * (u > -0.02) - creux * np.exp(-((u - 0.045) / 0.017) ** 2)
    return y * D.db(g)[:, None]


def entier(nom, i, couches, T, long, stereo=False, part=0.35, un_choc=False, serre=2.0, chute=(14, 32), eclats=None):
    """Un coup laissé entier : prises alignées et mélangées, leur queue vit. un_choc : une remontée qui passerait pour un second coup est
    tenue sous le choc, puis descend d'au moins « chute » dB par seconde (sous 1,2 kHz, au-dessus). Rendu à pleine échelle : c'est le volume de l'événement (construire.py) qui fait son niveau dans le jeu."""
    rng = np.random.default_rng([zlib.crc32(nom.encode()), i])
    bouts, fin = [], 0
    for c in couches:
        x, k = c.rend(i, rng, 0)
        a = D.n(T + c.t) - k
        if a < 0:
            x = x[-a:].copy()
            q = min(144, len(x))
            x[:q] *= np.linspace(0, 1, q)[:, None]
            a = 0
        bouts.append((x * D.db(c.g), a))
        fin = max(fin, a + len(x))
    if eclats:
        # une prise différente à gauche et à droite, plus fine et un peu en retard : la matière s'ouvre autour du choc
        for cote in (0, 1):
            x, k = L(eclats[0], hp=700, jeu=1.5).rend(i, rng, 1 + cote)
            x = np.stack([mono(x), mono(x)], 1) * D.db(eclats[1]) * ((1, 0.2) if cote == 0 else (0.2, 1))
            a = D.n(T + 0.012 + 0.016 * cote) - k
            x, a = (x[-a:], 0) if a < 0 else (x, a)
            bouts.append((x, a))
            fin = max(fin, a + len(x))
    y = np.zeros((fin, 2))
    for x, a in bouts:
        y[a:a + len(x)] += x
    if not stereo:
        y = np.repeat(mono(y)[:, None], 2, 1)
    else:
        y = large(y)
    y = allege(filtre(y, 30, "hp"), part)[:D.n(long)]
    y *= meurt(len(y), D.n(T + 0.45 * (long - T)), 36)[:, None]
    if un_choc:
        # l'aigu à part : un rebond net dans la prise (tôle, éclat) s'entend comme un second coup même sous un grave plus fort
        haut = signal.sosfiltfilt(signal.butter(2, 1200, "hp", fs=SR, output="sos"), y, axis=0)
        y = devant(y - haut, T, 4, chute[0]) + devant(haut, T, 6, chute[1])
        y = detache(y, T)
    # quelques dB de densité sur la pointe, comme une console poussée : le corps ne bouge pas
    y = arrondi(y * 0.84 * D.db(serre) / np.abs(y).max(), 0.84)
    e = np.abs(y).max(1)
    y = y[:min(np.nonzero(e > e.max() * D.db(-55))[0][-1] + D.n(0.02), len(y))]
    q = min(D.n(0.012), len(y))
    y[-q:] *= np.linspace(1, 0, q)[:, None]
    y[:48] *= np.linspace(0, 1, 48)[:, None]
    return y if stereo else y[:, 0]


def egales(prises):
    """Les prises d'un même coup s'entendent aussi fort : les faibles gagnent en densité (6 dB au plus), les fortes baissent."""
    but = min(np.median([D.punch(mono(x) if x.ndim == 2 else x) for x in prises]), -9.5)
    out = []
    for x in prises:
        for _ in range(4):
            x = x * D.db(np.clip(but - D.punch(mono(x) if x.ndim == 2 else x), -20, 6))
            x = arrondi(x, 0.84) if np.abs(x).max() > 0.84 else x
        out.append(x)
    return out


def son(nom, prises, *couches, niveau=0.0, long=None, stereo=False, T=None, marge=None, seul=False, coup=None, part=None, chute=(14, 32), eclats=None):
    """Déclare le son d'un événement. T : instant du temps fort, si l'ancien son ne fait pas foi.
    coup : le son reste entier (voir entier) et sonne à ce niveau dans le jeu, en dB ; « ancien » = au niveau de l'ancien. chute : voir entier.
    eclats : (prises, dB) ouvertes à gauche et à droite du choc."""
    assert nom not in RECETTES, nom
    RECETTES[nom] = dict(prises=prises, couches=couches, niveau=niveau, long=long, stereo=stereo, T=T, marge=marge, seul=seul, coup=coup, part=part, chute=chute, eclats=eclats, choc=False)

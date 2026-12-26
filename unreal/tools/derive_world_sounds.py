#!/usr/bin/env python3
"""Sons du corps, du danger et des lieux (audit 2026-12-24, S1, S2, S6 à S13, S15 à S17, S19).

Chaque son est un montage de prises CC0 (unreal/BestSlayer/Audio/sources/cc0/oga_*.ogg, auteurs dans son README) ; la
synthèse n'est qu'une couche, jamais tout le son. Sortie : unreal/BestSlayer/Audio/sfx/ue_*.ogg, 48 kHz, mono, attaque
nette, fin à zéro. Hasard à graine fixe : relancer redonne les mêmes sons.

  python3 unreal/tools/derive_world_sounds.py            tout refaire
  python3 unreal/tools/derive_world_sounds.py pas_ mort  seulement les sons dont le nom contient un de ces mots

Demande numpy, scipy et soundfile. Contrôle des niveaux, des attaques et des déclencheurs : check_sounds.py.
Les événements (volume, priorité, bus) sont dans unreal/BestSlayer/Data/audio_cues.json > audio_overlay.
"""
import os
import sys
import zlib

import numpy as np
import soundfile as sf
from scipy import signal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
CC0 = os.path.join(ROOT, "unreal", "BestSlayer", "Audio", "sources", "cc0")
GODOT = os.path.join(ROOT, "assets", "audio", "sfx")
OUT = os.path.join(ROOT, "unreal", "BestSlayer", "Audio", "sfx")
SR = 48000
SOUNDS = {}      # nom -> fabrique
CACHE = {}
ALT = 0          # 1 : autre prise d'un même geste (voir other)


# --- Outils ----------------------------------------------------------------------------------------------------------

def db(v):
    return 10.0 ** (v / 20.0)


def n(seconds):
    return int(round(seconds * SR))


def read(path):
    if path not in CACHE:
        x, sr = sf.read(path, dtype="float64", always_2d=True)
        x = x.mean(axis=1)
        if sr != SR:
            g = np.gcd(SR, sr)
            x = signal.resample_poly(x, SR // g, sr // g)
        CACHE[path] = x
    return CACHE[path]


def rate(x, r):
    """Hauteur et durée changées ensemble (r > 1 : plus aigu, plus court)."""
    if abs(r - 1.0) < 1e-6:
        return x
    m = max(int(len(x) / r), 8)
    if r > 1.0:
        x = signal.sosfiltfilt(signal.butter(6, 0.95 / r, output="sos"), x)
    return np.interp(np.arange(m) * r, np.arange(len(x)), x)


def head(x, thr=-38.0):
    """Coupe le silence de tête ; 2 ms de fondu, jamais de clic."""
    pk = np.abs(x).max()
    if pk <= 0:
        return x
    i = int(np.argmax(np.abs(x) > pk * db(thr)))
    y = x[max(i - n(0.001), 0):].copy()
    k = min(n(0.002), len(y))
    y[:k] *= np.linspace(0, 1, k)
    return y


STEADY = False   # vrai : la seconde prise garde ses matières (le temps fort du geste en dépend), hauteurs et départs seuls bougent


def other(key):
    """Autre prise de la même matière (enclume_1 -> enclume_4) ; la même si elle est seule ou si sa note fait le geste."""
    if key.startswith(("cloche_", "cristal_", "sirene_", "gong_", "ressort_", "rugit_")) or STEADY:
        return key
    if key in ("explosion_a", "explosion_b"):
        return "explosion_b" if key.endswith("a") else "explosion_a"
    stem = key.rstrip("0123456789")
    kin = sorted(f[4:-4] for f in os.listdir(CC0) if f.startswith("oga_" + stem) and f[4 + len(stem):-4].isdigit())
    return kin[(kin.index(key) + ALT) % len(kin)] if stem != key and key in kin else key


def drift(key, spread):
    """Petit écart fixe, propre à la prise et à la variante : ni deux hauteurs ni deux départs identiques."""
    return 1.0 + spread * ((zlib.crc32("{}/{}".format(key, ALT).encode()) % 1000) / 500.0 - 1.0)


def S(key, r=1.0, a=0.0, d=None, raw=False):
    """Prise CC0 : crête à 1, silence de tête coupé, à partir de a s, durée d s, hauteur r."""
    if ALT:
        r *= drift(key, 0.03) * (1.035 if other(key) == key else 1.0)
        key = other(key)
    x = read(os.path.join(CC0, "oga_" + key + ".ogg"))
    x = x if raw else head(x)
    x = x[n(a):n(a + d) if d else None]
    x = rate(x, r)
    x = x / (np.abs(x).max() + 1e-9)
    return fade(x, 0.002 if a > 0 else 0.0, min(0.02, len(x) / SR / 4))


def G(name, r=1.0):
    """Son du jeu Godot (assets/audio/sfx, lu, jamais modifié), pour garder l'identité et le calage d'un geste de boss."""
    x = head(read(os.path.join(GODOT, name + ".wav")))
    r *= 0.955 if ALT else 1.0
    return rate(x / (np.abs(x).max() + 1e-9), r)


def snap(x, thr=-12.0):
    """Ne garde que le geste : départ juste avant la partie forte."""
    return head(x, thr)


def fade(x, up=0.0, down=0.0):
    y = x.copy()
    if up > 0:
        k = min(n(up), len(y))
        y[:k] *= np.linspace(0, 1, k)
    if down > 0:
        k = min(n(down), len(y))
        y[-k:] *= np.linspace(1, 0, k) ** 1.5
    return y


def dec(x, t60, hold=0.0):
    """Décroissance exponentielle : −60 dB en t60 s après hold s."""
    t = np.arange(len(x)) / SR
    return x * 10 ** (-3.0 * np.maximum(t - hold, 0) / t60)


def swell(x, p=2.0):
    """Monte du silence au plein sur toute la durée."""
    return x * np.linspace(0, 1, len(x)) ** p


def fit(x, d):
    """Boucle ou coupe à d s."""
    m = n(d)
    if len(x) >= m:
        return fade(x[:m], 0, 0.01)
    k = min(n(0.03), len(x) // 4)
    y = x.copy()
    while len(y) < m:
        w = np.linspace(0, 1, k)
        y = np.concatenate([y[:-k], y[-k:] * (1 - w) + x[:k] * w, x[k:]])
    return fade(y[:m], 0, 0.01)


def sweep(x, r0, r1):
    """Hauteur qui glisse de r0 à r1 pendant la prise."""
    pos, out, i = 0.0, [], 0
    m = int(2 * len(x) / (r0 + r1))
    steps = np.linspace(r0, r1, max(m, 8))
    p = np.cumsum(steps) - steps[0]
    p = p[p < len(x) - 1]
    return np.interp(p, np.arange(len(x)), x)


def sos(kind, f, x, order=4):
    return signal.sosfilt(signal.butter(order, f, kind, fs=SR, output="sos"), x)


def hp(x, f):
    return sos("hp", f, x)


def lp(x, f):
    return sos("lp", f, x)


def bp(x, a, b):
    return sos("bp", [a, b], x, 2)


def sat(x, drive):
    """Grain : saturation douce, crête gardée."""
    g = db(drive)
    return np.tanh(x * g) / np.tanh(g)


def rev(x):
    return x[::-1].copy()


def noise(d, seed):
    return np.random.default_rng(seed).standard_normal(n(d)) * 0.3


def tone(freqs, d, t60, up=0.002, vib=0.0):
    """Partiels (Hz, dB) qui s'éteignent, les aigus plus vite : lame, verre, cloche."""
    t = np.arange(n(d)) / SR
    y = np.zeros(len(t))
    for i, (f, g) in enumerate(freqs):
        y += db(g) * np.sin(2 * np.pi * f * t * (1 + vib * np.sin(2 * np.pi * 5 * t)) + i) * 10 ** (-3 * t / (t60 / (1 + 0.35 * i)))
    return fade(y / (np.abs(y).max() + 1e-9), up, 0.01)


def room(x, t60=0.5, wet=-14.0, dark=5000.0, seed=7, pre=0.012):
    """Queue de salle (bruit qui s'éteint) : donne un lieu à une prise sèche."""
    ir = noise(t60, seed) * 10 ** (-3 * np.arange(n(t60)) / SR / t60)
    ir = np.concatenate([np.zeros(n(pre)), lp(ir, dark)])
    w = signal.fftconvolve(x, ir)
    w *= db(wet) / (np.abs(w).max() + 1e-9) * np.abs(x).max()
    w[:len(x)] += x
    return w


def body(x, key, wet=-8.0, r=1.0, d=0.12):
    """Fait résonner x dans un objet réel (casque, marmite, plaque) : la prise sert de réponse."""
    ir = S(key, r)[:n(d)]
    ir = dec(ir, d * 1.5)
    w = signal.fftconvolve(x, ir)
    w *= db(wet) * np.abs(x).max() / (np.abs(w).max() + 1e-9)
    w[:len(x)] += x
    return w


def M(*parts, d=None):
    """Mélange : (son, départ s, dB). Une autre prise décale un peu ses départs, comme une main."""
    if ALT:
        parts = [(x, t * drift("t{}".format(k), 0.05), g + 8 * (drift("g{}".format(k), 0.15) - 1)) for k, (x, t, g) in enumerate(parts)]
    size = max(n(p[1]) + len(p[0]) for p in parts)
    y = np.zeros(size)
    for x, t, g in parts:
        i = n(t)
        y[i:i + len(x)] += x * db(g)
    return fade(y[:n(d)], 0, 0.03) if d else y


def K(x):
    """Pondération K (ITU-R BS.1770)."""
    x = signal.lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], x)
    return signal.lfilter([1.0, -2.0, 1.0], [1, -1.99004745483398, 0.99007225036621], x)


def punch(x, window=0.1):
    """Niveau entendu : la fenêtre de 100 ms la plus forte, pondérée K (LUFS)."""
    m = n(window)
    p = np.concatenate([K(x), np.zeros(m)]) ** 2
    c = np.cumsum(np.concatenate([[0], p]))
    return -0.691 + 10 * np.log10(np.max(c[m:] - c[:-m]) / m + 1e-12)


def tail(x, floor=-58.0):
    """Coupe la fin inaudible (sous floor dB de la crête)."""
    m = np.convolve(np.abs(x), np.ones(240) / 240, "same")
    last = len(x) - int(np.argmax(m[::-1] > m.max() * db(floor)))
    return x[:min(last + n(0.02), len(x))]


def master(x, target, ceiling=-1.4):
    """Niveau entendu à target, crêtes tenues à ceiling par un limiteur à fenêtre de 3 ms."""
    x = tail(head(x, -45))
    x = hp(x, 28)
    x = fade(x, 0, min(0.03, len(x) / SR / 5))
    top = db(ceiling)
    for _ in range(6):
        x = x * db(target - punch(x))
        if np.abs(x).max() <= top:
            break
        k = n(0.003)
        pk = np.abs(x)
        need = np.minimum(1.0, top / np.maximum(signal.windows.boxcar(1)[0] * maxf(pk, k), 1e-9))
        w = np.hanning(k + 2)[1:-1]
        x = x * np.minimum(np.convolve(need, w / w.sum(), "same"), top / np.maximum(pk, top))
    x = np.clip(x, -top, top)
    x[-n(0.004):] *= np.linspace(1, 0, n(0.004))
    return x


def maxf(x, k):
    from scipy.ndimage import maximum_filter1d
    return maximum_filter1d(x, 2 * k + 1)


def alt(make, steady=False):
    """Le même geste rejoué : prise i > 0 = autres matières, autre hauteur, autres départs. Le rythme, lui, reste."""
    def full(i):
        global ALT, STEADY
        ALT, STEADY = i, steady
        try:
            return make(i)
        finally:
            ALT, STEADY = 0, False
    return full


def add(name, level, make, takes=1, **kw):
    """Déclare ue_<name>_<i>.ogg pour i = 1..takes ; make(i) rend l'onde (i part de 0)."""
    for i in range(takes):
        SOUNDS["ue_{}_{}".format(name, i + 1)] = (level, make, i, kw)


def pick(seq, i):
    return seq[i % len(seq)]


# Écart de hauteur d'une prise à l'autre, jamais régulier
VAR = [1.0, 0.94, 1.055, 0.97, 1.03, 0.915, 1.085]

# --- S2 : le corps du héros ------------------------------------------------------------------------------------------
# Un pas = le sol (matière x poids) + la tenue du héros, deux sons tirés à part : 6 x 5 combinaisons avant variation.

STONE = ["pasfz_stonel1", "pasfz_stonel2", "pasfz_stoner1", "pasfz_stoner2", "pasfz_stoner3", "pasfz_stonel3"]
SAND = ["pasfz_sandl1", "pasfz_sandr1", "pasfz_sandl3", "pasfz_sandr3", "pasfz_sandl2", "pasfz_sandr2"]
IRON = ["pasmetal_03", "pasmetal_09", "pasmetal_10", "pasmetal_12", "pasmetal_23", "pasmetal_25"]
SOLE = ["pasrpg_00", "pasrpg_04", "pasrpg_05", "pasrpg_07", "pasrpg_08", "pasrpg_09"]
PLATE = ["tole_01", "tole_05", "metalsourd_06", "metalsourd_01", "tole_02", "metalsourd_04"]
GLASSY = ["fiole_01", "fiole_05", "fiole_03", "fiole_02", "fiole_01", "fiole_05"]
WEIGHT = {"leger": (1.16, -9, 0.16), "moyen": (1.0, -4, 0.22), "lourd": (0.8, 1, 0.30), "geant": (0.56, 4, 0.55)}


def step(surface, weight):
    pitch, low, t60 = WEIGHT[weight]

    def make(i):
        v = pitch * pick(VAR, i)
        giant = weight == "geant"
        thud = M((lp(dec(S(pick(SOLE, i), v * 0.8), t60), 420), 0, low),
            (dec(S("boule_chute", 0.9 * v / pitch, 0.07), 0.5), 0, 4 if giant else -60))
        if surface == "pierre":
            top = M((hp(dec(S(pick(STONE, i), v), t60 * 1.3), 180), 0, -3), (hp(dec(S(pick(SAND, i + 2), v), t60), 900), 0.018, -17))
        elif surface == "metal":   # caillebotis de la Fonderie : la tôle répond après la semelle
            top = M((hp(dec(S(pick(IRON, i), v * 1.05), t60), 220), 0, -3), (bp(dec(S(pick(PLATE, i), v * 0.85), t60 * 1.6), 350, 3200), 0.012, -13))
        elif surface == "dalle":   # Radôme : dalle lisse et fine couche de gel
            top = M((bp(dec(S(pick(SOLE, i + 3), v * 1.5), t60 * 0.8), 300, 4500), 0, -2), (hp(dec(S(pick(SAND, i), v * 1.35), t60 * 0.7), 2200), 0.008, -10))
        else:                      # astre : pierre morte et poussière de verre
            top = M((hp(dec(S(pick(STONE, i + 1), v * 1.1), t60), 250), 0, -4), (hp(dec(S(pick(GLASSY, i), v * 1.2), 0.25), 2500), 0.02, -19))
        if giant:
            top = M((top, 0, -3), (hp(dec(S(pick(["rochetombe_01", "rochetombe_03", "rochetombe_02"], i), 0.8), 0.6), 500), 0.04, -11))
        return lp(M((thud, 0, 0), (top, 0, 0)), 5200 if weight != "geant" else 6500)   # pas d'aigus : un pas ne fatigue jamais
    return make


for sol in ("pierre", "metal", "dalle", "astre"):
    for poids, level in (("leger", -20), ("moyen", -19), ("lourd", -18), ("geant", -14)):
        add("pas_{}_{}".format(sol, poids), level, step(sol, poids), 6)

GEAR = {
    # Fantassin : ceinturon, boucles et une lame qui touche la cuisse
    "fantassin": lambda i: M((S(pick(["cuir_1", "cuir_2", "ceinture_1", "cuir_1", "ceinture_2"], i), pick(VAR, i) * (0.8 if i == 3 else 1.0)), 0, -4),
        (hp(dec(S(pick(["cle_01", "cle_02", "cle_04"], i), 0.8 * pick(VAR, i + 1)), 0.12), 1500), 0.03, -15)),
    # Sévère : la pierre d'obsidienne tinte sous le drap
    "severe": lambda i: M((bp(S(pick(["drap_1", "drap_2", "drap_3", "drap_4", "drap_2"], i), 0.9 * pick(VAR, i)), 150, 3500), 0, -2),
        (hp(dec(S(pick(["fiole_01", "fiole_03", "fiole_05"], i), 0.7 * pick(VAR, i + 2)), 0.3), 1200), 0.05, -13)),
    # Demain-9 : toile technique ; le pas s'annonce, 40 ms à l'envers, avant de se poser
    "demain_9": lambda i: M((fade(rev(dec(hp(S(pick(["tissuclic_1", "ceinture_1", "drap_4"], i), 1.4 * pick(VAR, i)), 900), 0.12)[:n(0.07)]), 0.01, 0.0), 0, -7),
        (hp(dec(S(pick(["ceinture_2", "tissuclic_2", "ceinture_1", "cuir_2", "ceinture_2"], i), 1.3 * [1.0, 1.0, 1.0, 1.25, 0.88][i % 5]), 0.14), 700), 0.07, -5)),
    # Brèche : plaques de pierre et cuir épais, un cran plus tard que le pied
    "breche": lambda i: M((bp(dec(S(pick(["objpierre_01", "pierres_04", "objpierre_03", "pierres_01", "objpierre_04"], i), 0.7 * pick(VAR, i)), 0.3), 120, 3800), 0.02, -3),
        (dec(S(pick(["cuir_1", "cuir_2"], i), 0.7), 0.3), 0, -6)),
}
for who, make in GEAR.items():
    add("tenue_" + who, -20, lambda i, m=make: lp(snap(m(i)), 7000), 5)


def rustle(who):
    """Départ, arrêt net, demi-tour : le tissu continue quand le corps s'arrête."""
    def make(i):
        a = {"fantassin": ("drap_1", 1.0), "severe": ("drap_3", 0.75), "demain_9": ("drap_4", 1.35), "breche": ("drap_2", 0.65)}[who]
        cloth = bp(S(a[0], a[1] * pick(VAR, i)), 110, 5000)
        air = bp(S(pick(["bambou_15", "bambou_16", "bambou_19"], i), a[1] * 0.8), 200, 2500)
        return M((cloth, 0, 0), (air, 0.02, -11), (GEAR[who](i), 0.09, -5))
    return make


for who in GEAR:
    add("froissement_" + who, -20, rustle(who), 3)

LEAP = {"fantassin": (1.0, "moyen"), "demain_9": (1.25, "leger"), "breche": (0.75, "lourd"), "severe": (0.95, "leger")}


def jump(who):
    def make(i):
        r, w = LEAP[who]
        return M((step("pierre", w)(i + 2), 0, -5), (bp(S(pick(["bambou_11", "bambou_12"], i), r * 0.9 * pick(VAR, i)), 250, 5000), 0.02, -7), (GEAR[who](i), 0.05, -4))
    return make


def land(who, hard):
    def make(i):
        r, w = LEAP[who]
        x = M((step("pierre", w)(i), 0, 0), (step("pierre", w)(i + 3), 0.045, -5), (GEAR[who](i), 0.03, -4))
        if hard:
            x = M((x, 0, -3), (lp(dec(S(pick(["claque_02", "misc_06"], i), r), 0.35), 1800), 0, 2),
                (hp(dec(S(pick(["rochetombe_08", "rochetombe_04"], i), r), 0.5), 400), 0.02, -8), (GEAR[who](i + 1), 0.14, -5))
        return x
    return make


for who in GEAR:
    add("saut_" + who, -19, jump(who), 3)
    add("reception_" + who, -19, land(who, False), 3)
    add("reception_dure_" + who, -14, land(who, True), 2)

# --- S1 : voix sans mots ---------------------------------------------------------------------------------------------


def V(key, r):
    """Prise de voix, ou morceau de prise : « nom » ou (nom, début s, durée s, hauteur relative)."""
    if isinstance(key, str):
        return S(key, r)
    name, a, d, rel = key
    return fade(S(name, r * rel, a, d), 0.008 if a else 0.0, 0.07)


def voice_fantassin(key, r=0.86):
    """Soldat fatigué : voix proche, un peu éraillée, et sa lame qui répond à peine."""
    x = sat(hp(V(key, r), 90), 5)
    return M((x, 0, 0), (hp(signal.fftconvolve(x, dec(S("tinte_2", 0.8), 0.25)[:n(0.2)])[:len(x) + n(0.2)] * 0.02, 1500), 0.0, -9))


def voice_severe(key, r=0.92):
    """Voix grave et posée ; un éclat d'obsidienne naît derrière elle et lui survit."""
    x = hp(V(key, r), 110)
    e = lp(np.abs(x), 14)
    e = np.concatenate([e, np.zeros(n(0.35))])
    shard = np.zeros(len(e))
    for k, (g, t, q) in enumerate((("verre_02", 0.03, 0.62), ("verrecasse_03", 0.09, 0.5), ("fiole_03", 0.17, 0.55))):
        s = hp(dec(S(g, q), 0.6), 900)
        i = n(t)
        m = min(len(s), len(shard) - i)
        shard[i:i + m] += s[:m] * db(-4 * k)
    return M((room(x, 0.7, -17, 4000), 0, 0), (shard, 0.0, -16), (fade(lp(V(key, r * 0.5), 500)[:len(x)], 0, 0.08), 0, -15))


def voice_demain(key, r=1.0):
    """La voix arrive avant la bouche : son propre écho à l'envers, 80 ms plus tôt, puis elle, nette."""
    x = hp(V(key, r), 160)
    early = fade(bp(rev(snap(x)[:n(0.1)]), 500, 5000), 0.04, 0.004)
    ghost = bp(V(key, r * 1.5), 1200, 7000)
    return M((early, 0, -7), (snap(x, -20), len(early) / SR - 0.03, 0), (ghost, len(early) / SR + 0.09, -19))


def voice_breche(key, r=0.85):
    """Un corps dans une armure de pierre : la voix résonne dedans, le souffle ressort après."""
    x = fade(snap(V(key, r), -20)[:n(1.0)], 0, 0.14)
    x = sat(lp(hp(x, 70), 5200), 4)
    y = hp(body(x, "gamelle_1", -10, 0.8, 0.14), 140)
    air = bp(S("souffle_fatigue", 0.8, 0.2, 0.5), 250, 2600)
    return M((y, 0, 0), (lp(y, 260), 0, -10), (air, len(x) / SR * 0.8, -17), (GEAR["breche"](1), 0.03, -15))


# Une actrice ou un acteur par héros, jamais deux ; genre et tessiture dans audio_cues.json > voices > casting (check_sounds.py).
# Une prise ne sert qu'à un moment : ni l'effort, ni la douleur, ni la mort ne se répètent l'un l'autre.
CAST = {
    # Fantassin : homme jeune, voix de poitrine (pack « Male Adventurer »), les prises les plus basses
    "fantassin": (voice_fantassin, ["aventurier_attack1", ("aventurier_attack5", 0, None, 1.32), "aventurier_jump0", ("aventurier_jump1", 0, None, 1.08), "aventurier_attack8"],
        ["aventurier_hurt5", "aventurier_hurt7", ("aventurier_hurt3", 0, .3, .85)], ["aventurier_hurt1", "aventurier_hurt4", ("aventurier_hurt6", 0, None, .82)],
        [("aventurier_death0", 0, 1.35, .82), ("aventurier_attackbig5", 0, 1.2, .8)], ["aventurier_attackbig4", ("aventurier_attackbig1", 0, None, 1.1), "aventurier_attackbig3"]),
    # Sévère : femme mûre, grave, tenue (cicifyre, type 3) ; elle meurt dans un soupir qui descend
    "severe": (voice_severe, ["femme3_attack1", "femme3_jump1", "femme3_jump2", "femme3_jump3", ("femme3_attack2", 0, .33, .95)],
        ["femme3_damaged1", ("femme3_damaged2", 0, .36, .92)], ["femme3_damaged3", ("femme3_t2damaged1", 0, None, .93), ("femme3_t2damaged3", 0, None, .76)],
        [("femme3_healed1", 0, .6, .95), ("femme3_healed2", 0, .7, 1.2)], [("femme3_attack3", 0, .4, .84), ("femme3_t2attack1", 0, None, .95), ("femme3_t2attack3", 0, None, .78)]),
    # Demain-9 : femme jeune, voix de gorge claire et cassante (Nocturnal_Vanguard) ; l'effort n'en garde que l'attaque
    "demain_9": (voice_demain, [("nocturne_3", 0, .46, .85), ("nocturne_7", 0, .24, 1.06), ("nocturne_5", 0, .22, 1.12), ("nocturne_7", .3, .24, 1.1)],
        [("nocturne_1", 0, .3, 1.0), ("nocturne_1", .28, .44, 1.12)], [("nocturne_6", 0, .62, 1.12), ("nocturne_2", 0, .6, .64), ("nocturne_6", .3, .5, 1.02)],
        ["nocturne_4", ("nocturne_4", .3, .8, 1.12)], [("nocturne_cri", .42, .6, .95), ("nocturne_cri", 0, .5, .66), ("nocturne_cri", .85, .6, .56)]),
    # Brèche : homme, une montagne ; une seule poitrine du souffle au cri (EmoPreben)
    "breche": (voice_breche, [("peine_3", 0, .26, 1.0), ("peine_3", .28, .28, 1.0), ("peine_3", .14, .24, .9), ("peine_3", .4, .26, 1.12)],
        ["peine_5", ("peine_1", 0, None, 1.22)], [("peine_4", 0, .62, .85), ("peine_4", .16, .46, .95), ("peine_4", .05, .5, .76)],
        [("peine_6", 0, .8, .8), ("peine_6", .12, .7, .9)], [("peine_2", 0, .57, .66), ("peine_2", .08, .49, .74), ("peine_2", 0, .5, .6)]),
}
for who, (voice, efforts, pains, big, dying, ult) in CAST.items():
    add("voix_{}_effort".format(who), -17, lambda i, v=voice, k=efforts: v(k[i]), len(efforts))
    add("voix_{}_douleur".format(who), -15, lambda i, v=voice, k=pains: v(k[i]), len(pains))
    add("voix_{}_douleur_forte".format(who), -13, lambda i, v=voice, k=big: v(k[i]), len(big))
    add("voix_{}_ultime".format(who), -13, lambda i, v=voice, k=ult: room(v(k[i]), 0.9, -13, 4500), len(ult))


def dying(who):
    """La mort du corps, sans la voix : la chute, puis ce que le héros laisse derrière lui. Elle s'entend voix coupées."""
    def make(i):
        parts = [(rustle(who)(0), 0, -8)]
        if who == "fantassin":   # la lame tombe et tourne sur la pierre
            parts += [(land(who, True)(0), 0.5, 0), (dec(S("fonte_27", 1.5), 1.6), 0.62, -10), (hp(S("pieces_4", 0.6), 800), 0.85, -14)]
        elif who == "severe":    # les éclats retombent un par un
            parts += [(rustle(who)(1), 0.35, -4), (S("verretombe_04", 0.6), 0.55, -8), (S("verrecasse_04", 0.55), 0.75, -10), (S("verretombe_01", 0.5), 1.2, -15)]
        elif who == "demain_9":  # la toile se vide à l'envers : elle est déjà ailleurs
            parts += [(swell(rev(dec(S("teleporte_02", 0.8), 1.4)[:n(1.0)]), 2), 0.05, -8), (land(who, False)(0), 1.05, -4), (hp(S("bizarre_04", 0.7, 0, 1.0), 900), 1.05, -20)]
        else:                    # Brèche : un mur qui tombe
            parts += [(S("boule_chute", 0.8), 0.55, 2), (S("rochecasse_01", 0.75), 0.6, -4), (S("eboulement", 0.9, 1.4, 1.4), 0.75, -11)]
        return room(M(*parts), 1.1, -18, 3500)
    return make


for who in CAST:
    add("mort_corps_" + who, -13, dying(who), 1)
    add("voix_{}_mort".format(who), -13, lambda i, w=who: room(fade(CAST[w][0](CAST[w][4][i])[:n(1.5)], 0, .2), 1.1, -16, 3500), 2)


# --- S11 : le coup reçu a trois tailles ------------------------------------------------------------------------------

def wound(size):
    def make(i):
        v = pick(VAR, i)
        crack = hp(dec(S(pick(["choc_03", "choc_01", "choc_05"], i), 0.9 * v), 0.12), 700)
        flesh = bp(dec(S(pick(["cuirtombe", "bois_08", "bois_05"], i), 0.85 * v), 0.22), 120, 2200)
        if size == 0:
            return M((crack, 0, -5), (flesh, 0.004, 0))
        low = lp(dec(S(pick(["claque_02", "misc_06"], i), 0.8 * v), 0.4), 700)
        if size == 1:
            return M((sat(crack, 6), 0, -2), (flesh, 0.004, 0), (low, 0, 0))
        return room(M((sat(crack, 9), 0, 0), (sat(flesh, 6), 0.004, 1), (low, 0, 4), (dec(S("fonte_10", 0.7), 0.5), 0.0, -9)), 0.5, -16, 3000)
    return make


for size, (name, level) in enumerate((("blessure_legere", -15), ("blessure", -13), ("blessure_forte", -11))):
    add(name, level, wound(size), 3)

# --- S12 : éléments, attaque nette de moins de 0,3 s, sous le coup ----------------------------------------------------

add("impact_foudre", -16, lambda i: M((hp(dec(S(pick(["etincelle", "arcsol", "etincelle"], i), pick([1.0, 0.9, 1.25], i)), 0.16), 900), 0, 0),
    (bp(dec(S("arcboucle", pick(VAR, i), 0.4 + 0.3 * i, 0.2), 0.2), 1500, 9000), 0.015, -7), (bp(noise(0.03, 60 + i), 400, 1500), 0, -8)), 3)
add("impact_faille", -16, lambda i: M((dec(S(pick(["bizarre_01", "bizarre_05", "laser_01"], i), 0.8 * pick(VAR, i)), 0.2), 0, -2),
    (fade(rev(dec(hp(S(pick(["verre_01", "verre_04", "verre_06"], i), 0.7), 800), 0.15))[-n(0.12):], 0.02, 0.01), 0.05, -5),
    (hp(dec(S("verre_04", 0.75), 0.1), 1500), 0, -6)), 3)
add("impact_feu", -16, lambda i: M((bp(dec(S(pick(["feu_02", "feu_04", "feu_06"], i), 1.1 * pick(VAR, i), 0.02), 0.28), 250, 6500), 0, 0),
    (hp(dec(S("bois_craque", pick(VAR, i)), 0.08), 1500), 0, -6)), 3)

# --- S6, S7 : annonces des ennemis -----------------------------------------------------------------------------------


# Pétard, Faucheur et Tireur : derive_mix_sounds.py
# Fissureur : la roche craque d'abord (500 Hz à 4 kHz), le grondement vient dessous
add("telegraph_fissureur", -11, lambda i: M((sat(bp(S(pick(["rochecasse_03", "rochetombe_04"], i), 0.8), 400, 5000), 7), 0, 2),
    (bp(S(pick(["rochecasse_02", "eboulement"], i), 0.9, 0.0, 0.7), 450, 4500), 0.12, -3), (sat(bp(S("rochetombe_08", 0.85), 400, 5000), 6), 0.34, 0),
    (sat(bp(S("rochecasse_03", 0.95), 400, 5000), 6), 0.52, 1), (lp(S("rocher_roule", 0.9), 300), 0, -8), d=0.85), 2)
add("fissureur_eruption", -10, lambda i: room(M((sat(S("roche_brise", 0.8 * pick(VAR, i)), 6), 0, 2), (bp(S(pick(["rochecasse_01", "rochetombe_01", "rochetombe_03"], i), 0.8), 350, 6000), 0.01, 1),
    (lp(dec(S("explosion_a", 0.9), 0.7), 400), 0, -2), (hp(S("pierres_03", 0.9), 500), 0.18, -10)), 0.6, -16, 3500), 3)
add("telegraph_astrarique", -11, lambda i: room(M((dec(S("cloche_2", 1.12), 0.7), 0, 0), (dec(S("verre_01", 0.9), 0.12), 0, -2), (dec(S("cloche_2", 1.68), 0.6), 0.16, -3),
    (swell(rev(dec(S("cloche_3", 1.0), 0.8)[:n(0.5)]), 2), 0.18, -7), d=0.75), 0.8, -17, 6000), 1)

# --- S8 : annonce commune courte des boss (0,3 s) : elle dit « attention », le geste dit quoi ---------------------------

SHORT = {
    "contremaitre": lambda i: M((dec(S("fonte_10", 1.0), 0.28), 0, 0), (dec(S("enclume_1", 0.8), 0.14), 0, -4)),
    "grand_recycleur": lambda i: M((sat(dec(S("tole_01", 0.7), 0.25), 9), 0, 0), (dec(bp(S("sirene_1", 0.6), 300, 3000), 0.25), 0.02, -5)),
    "mere_crachat": lambda i: M((dec(S("glu_02", 0.8), 0.28), 0, 0), (dec(S("cri_bete_02", 0.8), 0.25), 0.02, -3)),
    "astrarique": lambda i: M((dec(S("cloche_2", 0.84), 0.3), 0, 0), (dec(S("verre_01", 1.0), 0.1), 0, -5)),
}
for boss, make in SHORT.items():
    add("telegraph_court_" + boss, -14, lambda i, m=make: fade(m(i)[:n(0.3)], 0, 0.06), 1)


# --- S8, S17 : un geste de boss = un rythme et une matière ------------------------------------------------------------

def seq(keys, times, gains, rates, cut=None, low=120):
    """Une suite de coups : le rythme fait reconnaître l'attaque les yeux fermés."""
    return M(*[(hp(dec(S(pick(keys, k), r), cut or 0.5), low), t, g) for k, (t, g, r) in enumerate(zip(times, gains, rates))])


def base(name, gain):
    """Le geste d'origine (synthèse 24 kHz) reste en dessous : même calage, même identité."""
    return (hp(lp(G(name), 9000), 150), 0, gain)


SAME_STUFF = {"grand_recycleur_windup_magnet", "mere_crachat_windup_brood", "mere_crachat_windup_pounce", "mere_crachat_windup_pustules", "contremaitre_attack_purge", "grand_recycleur_attack_scrap", "grand_recycleur_windup_rebuild", "mere_crachat_windup_mortar", "astrarique_attack_orbits", "astrarique_attack_pendulum", "astrarique_windup_dial", "contremaitre_attack_chain", "contremaitre_windup_chain", "contremaitre_windup_hook", "contremaitre_windup_leap", "contremaitre_windup_ram", "grand_recycleur_attack_claws", "grand_recycleur_attack_cubes", "grand_recycleur_attack_meltdown", "grand_recycleur_windup_meltdown"}


# I1 : l'attaque franche d'une préparation, 60 à 120 ms, propre au geste. Sans elle, le son s'ouvrait presque muet et la mêlée
# le couvrait. Chacune met trois bandes au moins entre 800 Hz et 6 kHz : c'est là que les coups du héros laissent la place.
def snapped(*parts, t60=.13):
    """Des matières qui claquent ensemble, coupées court et serrées."""
    return fade(sat(hp(M(*[(dec(S(k, r), t60), t, g) for k, r, t, g in parts]), 350), 7)[:n(.12)], 0, .05)


EDGE = {
    "contremaitre_windup_exhaust": lambda: snapped(("verrou_1", 1.25, 0, 0), ("tole_04", 1.7, 0, -1), ("vapeur_2", 1.5, 0, -3)),
    "contremaitre_windup_purge": lambda: snapped(("clac_2", .8, 0, 0), ("fonte_33", 1.5, 0, 0), ("etincelle", .9, .005, -4)),
    "contremaitre_windup_pilon": lambda: snapped(("enclume_4", 1.5, 0, 0), ("lame_01", 1.0, 0, -2), ("fonte_2", 1.8, 0, -3)),
    "contremaitre_windup_ram": lambda: snapped(("vapeur_4", 1.4, 0, 0), ("metalclaque", 1.3, 0, 0), ("clac_1", .9, .03, -2)),
    "contremaitre_windup_hook": lambda: snapped(("griffe_1", 1.3, 0, 0), ("chaine_03", 1.5, 0, 0), ("tinte_3", 1.0, 0, -4)),
    "contremaitre_windup_chain": lambda: snapped(("chaine_01", 1.3, 0, 0), ("claque_04", 1.3, 0, -1), ("tinte_2", 1.2, 0, -5)),
    "mere_crachat_windup_mortar": lambda: snapped(("creature1_bug_01", .9, 0, 0), ("glu_03", 1.8, 0, 0), ("claque_06", 1.5, 0, -2)),
    "mere_crachat_windup_gulp": lambda: snapped(("cri_bete_02", 1.4, 0, 1), ("glu_01", 1.7, 0, 0), ("claque_02", 1.6, 0, -3)),
    "mere_crachat_windup_jet": lambda: snapped(("creature2_die_01", 1.0, 0, 1), ("vapeur_3", 1.6, 0, 0), ("glu_04", 1.8, 0, -1)),
    "mere_crachat_windup_glands": lambda: snapped(("creature1_hurt_01", 1.0, 0, 0), ("bulle_2", 2.2, 0, 0), ("cuir_2", 1.6, 0, 0)),
    "mere_crachat_windup_pounce": lambda: snapped(("griffe_1", .9, 0, 0), ("creature2_bug_07", .8, 0, 1), ("claque_01", 1.4, 0, -1)),
    "mere_crachat_windup_pustules": lambda: snapped(("slime_slime_05", 2.0, 0, 0), ("bois_craque", 1.1, 0, -1), ("creature1_cute_02", 1.0, .01, -4)),
    "mere_crachat_windup_brood": lambda: snapped(("insecte_2", 1.2, 0, 1), ("creature2_bug_10", 1.0, 0, 0), ("bulle_1", 2.0, 0, -4)),
    "astrarique_windup_dark_side": lambda: snapped(("verrecasse_03", .8, 0, 0), ("laser_01", 1.2, 0, 0), ("cloche_2", 1.9, 0, -4)),
    "astrarique_windup_perigee": lambda: snapped(("cristal_2", 1.5, 0, 0), ("objpierre_02", 1.4, 0, 0), ("verre_04", 1.0, 0, -2)),
    "astrarique_windup_orbits": lambda: snapped(("cristal_1", 1.2, 0, 0), ("verre_01", .9, 0, -1), ("fiole_05", 1.3, 0, -2)),
    "grand_recycleur_windup_scrap": lambda: snapped(("tole_03", 1.4, 0, 0), ("pieces_4", 1.0, 0, 0), ("metalclaque", 1.5, 0, -1)),
    "grand_recycleur_windup_claws": lambda: snapped(("couteau_2", .8, 0, 1), ("lame_03", 1.2, 0, 0), ("griffe_1", 1.1, 0, -2)),
    "grand_recycleur_windup_magnet": lambda: snapped(("arcsol", .8, 0, 0), ("aimant", 1.7, 0, 0), ("arcboucle", 1.0, 0, -3)),
    "grand_recycleur_windup_press": lambda: snapped(("metalsourd_01", .9, 0, 0), ("vapeur_4", .8, 0, 0), ("fonte_2", 1.0, 0, -2)),
    "grand_recycleur_windup_cubes": lambda: snapped(("gamelle_1", 1.3, 0, 0), ("froisse_1", 1.5, 0, 1), ("tole_05", 1.6, 0, -2)),
}


def pulsed(x, start, end):
    """Battement qui accélère de start à end coups par seconde."""
    turn = np.cumsum(np.linspace(start, end, len(x))) / SR
    return x * (.12 + .88 * (.5 + .5 * np.cos(2 * np.pi * turn)) ** 1.5)


def edge(x, name):
    """Pose l'attaque franche 1,5 dB sous le plus fort du geste."""
    if name not in EDGE:
        return x
    hit = EDGE[name]()
    return M((x, 0, 0), (hit, 0, punch(x) - punch(hit) - 1.5))


def boss(name, level, d, make, takes=2, wet=-19, old=None, old_gain=-17):
    def full(i):
        x = make(i)
        if old:
            x = M((x, 0, 0), base(old, old_gain))
        x = edge(x[:n(d)] if d else x, name)
        return room(fade(x[:n(d)], 0, 0.05), 0.7, wet, 4500, seed=11 + i) if d else room(x, 1.0, wet, 4500, seed=11 + i)
    add("bos_" + name, level, alt(full, name in SAME_STUFF), takes)


CT = "contremaitre_"
boss(CT + "windup_hook", -11, 0.7, lambda i: M((seq(["chaine_02", "chaine_01"], [0, .19, .34, .45, .53, .59, .64], [0, -2, -2, -1, -1, 0, 0], np.linspace(.75, 1.25, 7), .16), 0, 0),
    (swell(bp(sweep(fit(S("treuil_6"), .6), .8, 1.7), 500, 6000), 1.3), 0, -4), (dec(S("tinte_3", .7), .12), 0, -3)), old="bos_contremaitre_windup_hook_1")
boss(CT + "windup_pilon", -11, 0.55, lambda i: M((dec(S(pick(["enclume_1", "enclume_4"], i), .62), .35), 0, 0), (dec(S("fonte_2", .8), .4), .01, -5),
    (dec(S("enclume_1", .82), .3), .27, 2), (dec(S("fonte_10", 1.1), .3), .27, -3)), old="bos_contremaitre_windup_pilon_1")
boss(CT + "windup_chain", -11, 0.8, lambda i: M((seq(["bambou_20", "bambou_15"], [0, .3, .52, .68], [0, 0, 1, 2], [.7, .8, .95, 1.1], .3, 150), 0, 3),
    (seq(["chaine_03", "chaine_02"], [0, .3, .52, .68], [-2, -3, -2, 0], [.8, .85, .95, 1.05], .25, 900), 0, 0)), old="bos_contremaitre_windup_chain_1")
boss(CT + "windup_furnace", -11, 0.9, lambda i: M((S("allumage", 1.0, .3, .5), 0, 0), (swell(bp(fit(S("feu_04", .8), .85), 200, 6000), 1.5), .05, 3),
    (swell(lp(fit(S("machine_08", .8), .85), 900), 2), .05, -2), (dec(S("tole_05", .7), .15), 0, -2)), old="bos_contremaitre_windup_furnace_1")
boss(CT + "windup_ram", -11, 1.0, lambda i: M(*[p for k, t in enumerate([0, .36, .62, .8, .92]) for p in
    ((dec(S("vapeur_{}".format(1 + k % 3), .8 + .06 * k), .22), t, (-4, -4, -8, -3, 2)[k]), (dec(S("metalsourd_01", .7 + .07 * k), .2), t, (-3, -2, -2, -1, 3)[k]))]))
boss(CT + "windup_leap", -11, 0.9, lambda i: M((sweep(S("ressort_1", .9), 1.0, .5)[:n(.6)], 0, 0), (bp(S("grince_2", .7), 300, 4000), .05, -3),
    (dec(S("ressort_7", .8), .2), .58, 1), (dec(S("fonte_16", .9), .2), 0, -5), d=.78))
boss(CT + "attack_hook", -10, None, lambda i: M((S("bambou_16", .8), 0, 0), (S("chaine_03", .9 * pick(VAR, i)), .04, 0), (dec(S("enclume_4", .8), .5), .16, 0)), old="bos_contremaitre_attack_hook_1")
boss(CT + "attack_pilon", -9, None, lambda i: M((sat(S("enclume_1", .5 * pick(VAR, i)), 5), 0, 0), (dec(S("fonte_27", .7), 1.2), 0, -1), (dec(S("roche_brise", .7), .6), .005, 0),
    (lp(S("explosion_a", .8), 200), 0, -4)), old="bos_contremaitre_attack_pilon_1")
boss(CT + "attack_chain", -10, None, lambda i: M((S("bambou_20", .6), 0, 1), (S("metaltombe_1", .8 * pick(VAR, i)), .1, -1), (S("chaine_03", .7), .08, 0)), old="bos_contremaitre_attack_chain_1")
boss(CT + "attack_furnace", -10, None, lambda i: M((sat(S(pick(["feu_04", "feu_02"], i), .7), 4), 0, 0), (dec(S("explosion_b", .9), .7), 0, 0), (S("feu_01", .7), .2, -8)), old="bos_contremaitre_attack_furnace_1")
boss(CT + "attack_ram", -10, None, lambda i: M(*[(dec(S(pick(["metalsourd_01", "metalsourd_05"], k), .75 + .03 * k), .25), .13 * k, -2 + k * .5) for k in range(5)],
    (S("vapeur_4", .6), 0, -3), (bp(S("bambou_40", .6), 150, 3000), 0, 0), (dec(S("fonte_10", .8), .8), 0, 0)))
boss(CT + "attack_leap", -10, None, lambda i: M((S("ressort_7", .6 * pick(VAR, i)), 0, 0), (S("vapeur_1", .7), .01, -3), (S("bambou_36", .6), .0, 0), (dec(S("tole_01", .6), .4), 0, 0)))

MC = "mere_crachat_"
boss(MC + "windup_mortar", -11, 0.9, lambda i: M((seq(["glu_02", "glu_01", "glu_03"], [0, .3, .55, .74], [0, 0, -3, 6], [.6, .75, .95, 1.2], .3), 0, 0),
    (swell(bp(S("cri_bete_04", .8), 200, 3000), 1), .2, -5)), old="bos_mere_crachat_windup_mortar_1")
boss(MC + "windup_brood", -11, 0.7, lambda i: M((seq(["insecte_0", "insecte_4", "insecte_2"], [0, .11, .2, .3, .38, .47, .54], [0] * 7, [.9, 1.0, .95, 1.15, 1.1, 1.3, 1.45], .16, 1500), 0, 2),
    (seq(["bulle_1", "bulle_2"], [0, .2, .38, .54], [0, 0, 0, 1], [1.3, 1.5, 1.8, 2.1], .1, 900), 0, -5)), old="bos_mere_crachat_windup_brood_1", old_gain=-20)
boss(MC + "windup_gulp", -11, 1.4, lambda i: M((dec(S("glu_02", .7), .25), 0, 2), (swell(rev(S("rugit_3", .75, 0, 1.0)), 1.2)[-n(1.25):], .1, 0), (swell(bp(sweep(fit(S("souffle_fantome"), 1.4), .8, 1.8), 300, 5000), 1.5)[:n(1.25)], .08, 2)),
    old="bos_mere_crachat_windup_gulp_1")
boss(MC + "attack_mortar", -10, None, lambda i: M((dec(S("explosion_b", 1.1), .4), 0, 0), (S(pick(["glu_01", "glu_04"], i), .7), 0, 1), (S("cri_bete_04", .7), .02, -5)), old="bos_mere_crachat_attack_mortar_1")
boss(MC + "attack_brood", -10, None, lambda i: M((seq(["bulle_2", "glu_03", "bulle_1", "glu_01"], [0, .09, .17, .3], [0, 0, -1, -2], [.8, .9, 1.1, 1.0], .4), 0, 0), (S("insecte_0", .7), .1, -4)), old="bos_mere_crachat_attack_brood_1")
boss(MC + "attack_gulp", -10, None, lambda i: M((hp(sat(S("rugit_3", 1.0 * pick(VAR, i)), 12), 220), 0, 3), (S("rugit_2", .9), 0, -5), (hp(S("glu_02", .8), 250), .02, 4), (bp(S("cri_bete_02", .6), 300, 4000), 0, 1)), old="bos_mere_crachat_attack_gulp_1")
# Jet : trois secondes de pression. Elle inspire, la gorge se remplit de plus en plus serrée, puis le jet part.
boss(MC + "windup_jet", -11, 3.0, lambda i: M((swell(bp(sweep(fit(S("souffle_fantome"), 4.0), .7, 1.6)[:n(2.95)], 300, 5000), .8), 0, 0),
    (seq(["glu_01", "bulle_1", "glu_03", "bulle_2"], [.5, 1.0, 1.42, 1.78, 2.08, 2.33, 2.54, 2.72, 2.87], [-3, -3, -2, -2, -1, -1, 0, 1, 2], np.linspace(.9, 1.7, 9), .16, 300), 0, 1)),
    old="bos_mere_crachat_windup_jet_1", old_gain=-6)
# Ripostes : la note haute du geste tombe juste avant le coup (préparation dans reglages/bosses.json, tenue par check_sounds.py).
# Purge : la trappe du fourneau cède en deux crans. Échappements : trois tuyaux qui tapent, la pression monte derrière lui.
boss(CT + "windup_purge", -11, .54, lambda i: M((dec(S("fonte_21", .7), .25), 0, -5), (dec(S("verrou_1", .6), .1), .2, 0), (swell(bp(rev(S("feu_06", .8, 0, .45)), 200, 5000), 1.5), 0, 0),
    (dec(S("tole_05", .75), .16), .37, 5), (dec(S("fonte_16", .8), .16), .37, 3)))
boss(CT + "attack_purge", -10, None, lambda i: M((sat(S("feu_06", .6 * pick(VAR, i)), 6), 0, 0), (dec(S("metalclaque", .7), .3), 0, 1), (S("feu_01", .55), .12, -5), (lp(S("explosion_b", .7), 220), 0, -2)))
boss(CT + "windup_exhaust", -11, .74, lambda i: M((swell(hp(rev(S("vapeur_2", 1.3, 0, .6)), 1800), 1.2), 0, 6), (hp(tone([(1180, 0), (1770, -4)], .6, .9, .05, .02), 900), .08, -6),
    (hp(dec(S("tole_04", 1.7), .1), 1200), .55, 2)))
boss(CT + "attack_exhaust", -10, None, lambda i: M((S("vapeur_4", 1.1 * pick(VAR, i)), 0, 3), (sat(S("feu_02", .9), 5), 0, 0), (dec(S("fonte_10", 1.0), .4), 0, -2), (hp(S("vapeur_1", 1.2), 800), .1, -4)))
# Pustules : des cloques qui gonflent, chacune plus aiguë, puis la peau se tend. Glandes : une pression lente, un seul couinement.
boss(MC + "windup_pustules", -11, .54, lambda i: M((seq(["slime_slime_02", "slime_slime_05"], [0, .13, .24, .33, .4], [-1, -1, 0, 1, 4], [.55, .68, .85, 1.05, 1.35], .1, 120), 0, 2),
    (swell(bp(sweep(fit(S("cuir_1", .8), .7), .6, 1.1)[:n(.42)], 150, 1800), 1.5), 0, -6)))
boss(MC + "attack_pustules", -10, None, lambda i: M((dec(S(pick(["bulle_1", "bulle_2"], i), .6), .3), 0, 4), (dec(S("slime_slime_07", .7 * pick(VAR, i)), .25), 0, -3), (dec(S("claque_04", .8), .15), 0, 4), (dec(S("glu_03", .8), .4), .05, -9)))
boss(MC + "windup_glands", -11, .74, lambda i: M((swell(bp(sweep(fit(S("creature2_bug_12", .6), 1.0), .5, 1.3)[:n(.62)], 250, 5000), 1.6), 0, 0), (swell(hp(rev(S("glu_04", .7, 0, .6)), 200), 1.5), 0, -3),
    (dec(S("creature1_hurt_02", .7), .14), .54, 3)))
boss(MC + "attack_glands", -10, None, lambda i: M((hp(S("vapeur_3", 1.4 * pick(VAR, i)), 500), 0, -2), (S("glu_01", 1.1), 0, 2), (S("slime_slime_05", .8), .04, 0), (dec(S("claque_02", .7), .2), 0, 0)))
# Bond : elle se tasse (râle qui descend), les pattes grattent, la détente claque.
boss(MC + "windup_pounce", -11, .88, lambda i: M((fade(bp(sweep(S("rugit_1", 1.0, 0, 1.0), 1.0, .6)[:n(.6)], 260, 5000), .01, .2), 0, -12), (seq(["griffe_1"], [.3, .45, .57], [-13, -12, -11], [.9, 1.0, 1.15], .1, 500), 0, 0),
    (dec(S("claque_06", .8), .16), .68, 5), (dec(S("cuirtombe", .6), .16), .68, 5), (dec(S("slime_slime_07", 1.2), .15), .68, 9)))
boss(MC + "attack_pounce", -10, None, lambda i: M((dec(S("boule_chute", .7 * pick(VAR, i)), .5), 0, -3), (dec(S("explosion_b", .8), .4), 0, 5), (dec(S("glu_04", .6), .3), 0, 0), (lp(S("explosion_a", .7), 300), 0, -1), (dec(S("roche_brise", .8), .4), .01, -3)))

AS = "astrarique_"
boss(AS + "windup_orbits", -11, 0.8, lambda i: seq(["cristal_1", "verre_01", "cristal_2"], [0, .2, .36, .49, .59, .67, .73], [0, -1, -1, 0, 0, 0, 1],
    [.8, .9, 1.0, 1.12, 1.26, 1.41, 1.5], .3, 400), old="bos_astrarique_windup_orbits_1")
boss(AS + "windup_pendulum", -11, 0.7, lambda i: M((dec(S("cloche_3", .7), .5), 0, 0), (dec(S("verrou_2", .6), .12), 0, -2), (dec(S("cloche_3", .53), .5), .36, 1), (dec(S("verrou_2", .45), .12), .36, 0)), old="bos_astrarique_windup_pendulum_1")
boss(AS + "windup_alignment", -11, 1.2, lambda i: M((dec(S("gong_1", .7), .8), 0, 0), (dec(S("gong_1", .94), .8), .4, 0), (dec(S("gong_1", 1.05), .6), .8, 1),
    (swell(bp(rev(S("cloche_1", .8, 0, 1.1)), 400, 7000), 2), .05, 0)), old="bos_astrarique_windup_alignment_1")
boss(AS + "windup_dial", -11, 1.0, lambda i: M((seq(["verrou_1", "verrou_2"], np.arange(8) * .122, [0, -3] * 4, [1.0, .8] * 4, .1, 700), 0, 7), (seq(["cristal_2"], [0, .488, .854], [-6, -5, -3], [.8, .8, 1.2], .3, 500), 0, -2)), old="bos_astrarique_windup_dial_1", old_gain=-22)
boss(AS + "attack_orbits", -10, None, lambda i: M((S("verrecasse_04", .7 * pick(VAR, i)), 0, 0), (S("bambou_20", .7), 0, 0), (dec(S("cristal_1", .6), .8), 0, -2)), old="bos_astrarique_attack_orbits_1")
boss(AS + "attack_pendulum", -10, None, lambda i: M((dec(S("cloche_1", .5), 1.6), 0, 0), (dec(S("fonte_10", .7), .8), 0, 0), (S("bambou_40", .6), 0, 0)), old="bos_astrarique_attack_pendulum_1")
boss(AS + "attack_alignment", -10, None, lambda i: M((S("arcfoudre", .8 * pick(VAR, i), 0, .9), 0, 0), (dec(S("gong_1", .5), 1.4), 0, 0), (S("bizarre_02", .7), .02, -4)), old="bos_astrarique_attack_alignment_1")
boss(AS + "attack_dial", -10, None, lambda i: M((dec(S("cloche_2", .56), 1.3), 0, 0), (dec(S("enclume_4", .7), .3), 0, -1), (S("verrecasse_01", .7), .03, -2)), old="bos_astrarique_attack_dial_1")
# Périgée : trois lunes qui tombent de plus en plus bas, la dernière frôle. Face cachée : un souffle aspiré, l'œil bat deux fois.
boss(AS + "windup_perigee", -11, .59, lambda i: M((seq(["fiole_01", "fiole_02", "fiole_05"], [0, .15, .29, .42], [-5, -4, -2, 4], [1.9, 1.5, 1.15, .85], .16, 300), 0, 0),
    (swell(bp(sweep(fit(S("vent_1", 1.0, 1.0), 1.0), 1.5, .8)[:n(.5)], 400, 6000), 1.5), 0, -3)))
boss(AS + "attack_perigee", -10, None, lambda i: M((dec(S("cristal_1", .55 * pick(VAR, i)), .7), 0, 0), (dec(S("objpierre_03", .6), .3), 0, 1), (hp(dec(S("fiole_03", .7), .4), 500), .01, -2)))
boss(AS + "windup_dark_side", -11, .84, lambda i: M((swell(bp(rev(S("teleporte_02", .55, 0, .72)), 200, 6000), 2.2), 0, 0), (dec(S("coeur", 1.0, 0, .2), .2), .1, -4), (dec(S("coeur", 1.1, 0, .2), .2), .4, -2),
    (dec(S("verre_06", .5), .16), .64, 3), (dec(S("laser_01", .7), .16), .64, 1)))
boss(AS + "attack_dark_side", -10, None, lambda i: M((S("laser_01", .6 * pick(VAR, i)), 0, 1), (S("arcsol", .7, 0, .7), 0, 0), (dec(S("cloche_3", .4), 1.0), 0, -1), (hp(S("bizarre_01", .8), 400), .03, -4)))
boss(AS + "strike_perigee", -14, None, lambda i: M((dec(S("cristal_2", .7 * pick([1.0, 1.122, 1.26], i)), .35), 0, 0), (dec(S("objpierre_02", .7), .15), 0, 0)), 3)
boss(AS + "strike_dark_side", -11, None, lambda i: M((dec(S("laser_01", .75 * pick(VAR, i)), .5), 0, 0), (dec(S("arcfoudre", 1.1, 0, .4), .35), 0, -2), (dec(S("fonte_10", .8), .5), 0, -5)))
# Écho : le pendule repasse à l'envers. Parallaxe : la garde se fêle entre les deux héros.
boss(AS + "echo", -11, None, lambda i: M((swell(rev(S("cloche_3", .6, 0, .8)), 2), 0, 0), (dec(S("verrou_2", .5), .12), .8, 0), (dec(S("cloche_3", .6), .6), .8, -3)), 1)
boss(AS + "parallax", -9, None, lambda i: M((S("verrebrise", .7), 0, 0), (dec(S("cloche_2", .75), .9), 0, -1), (dec(S("cloche_2", .79), .9), .04, -2), (S("bizarre_05", .7), .05, -4)), 1)

GR = "grand_recycleur_"
boss(GR + "windup_claws", -11, 0.8, lambda i: seq(["couteau_1", "lame_03", "couteau_2"], [0, .2, .4, .6], [0, 0, 1, 2], [.7, .75, .85, .95], .4, 300), old="bos_grand_recycleur_windup_claws_1")
boss(GR + "windup_press", -11, 0.9, lambda i: M((swell(lp(S("vapeur_2", .45, 0, .66), 1400), .8), 0, 1), (swell(bp(sweep(fit(S("pompe_1"), .9), 1.3, .5), 100, 1300), .6)[:n(.66)], 0, 3), (dec(S("metalsourd_01", .5), .2), 0, 1), (dec(S("metalsourd_05", .5), .15), .72, 2)), old="bos_grand_recycleur_windup_press_1")
boss(GR + "windup_cubes", -11, 0.9, lambda i: M((dec(S("froisse_1", .8), .1), 0, -2), (seq(["gamelle_1", "tole_04", "gamelle_1"], [0, .22, .44, .66], [0, 0, 1, 2], [1.0, 1.15, 1.35, 1.6], .11, 500), 0, 3)), old="bos_grand_recycleur_windup_cubes_1")
boss(GR + "windup_saws", -11, 0.7, lambda i: M((hp(sweep(fit(S("scie"), 1.2), 1.0, 2.6)[:n(.68)], 1300), 0, 3), (dec(S("tinte_3", .8), .15), 0, 0)), old="bos_grand_recycleur_windup_saws_1")
boss(GR + "windup_magnet", -11, 0.8, lambda i: M((swell(pulsed(bp(sweep(fit(S("bourdon_elec"), 1.2), .5, 1.2)[:n(.78)], 120, 2200), 5.2, 13), .9), 0, 5), (swell(bp(fit(S("pieces_4", .7), .75), 900, 3500), 2.5), .03, -8), (dec(S("aimant", .9), .3), 0, 0), (dec(S("aimant", 1.1), .13), .66, 9)), old="bos_grand_recycleur_windup_magnet_1")
boss(GR + "windup_meltdown", -11, 1.0, lambda i: M(*[(fade(bp(S("sirene_1", r, 0, .22), 250, 4000), .003, .03), t, g) for t, r, g in ((0, .7, 0), (.25, .52, 0), (.5, .7, 1), (.75, .52, 4.5))],
    (swell(S("vapeur_5", .7, 0, .9), 1.5), .05, 0)), old="bos_grand_recycleur_windup_meltdown_1")
boss(GR + "attack_claws", -10, None, lambda i: M((S("lame_03", .7 * pick(VAR, i)), 0, 0), (S("metaltombe_2", .8), .06, 0), (S("bambou_16", .8), 0, 0)), old="bos_grand_recycleur_attack_claws_1")
boss(GR + "attack_press", -9, None, lambda i: M((sat(S("metalclaque", .7 * pick(VAR, i)), 6), 0, 0), (dec(S("fonte_33", .7), 1.0), 0, 0), (dec(S("explosion_a", .9), .5), 0, 0), (S("vapeur_3", .7), .15, -6)), old="bos_grand_recycleur_attack_press_1")
boss(GR + "attack_cubes", -10, None, lambda i: M((dec(S("explosion_b", 1.0), .4), 0, 0), (S("metaltombe_1", .7 * pick(VAR, i)), .02, 1), (S("froisse_1", .7), .05, -4)), old="bos_grand_recycleur_attack_cubes_1")
boss(GR + "attack_saws", -10, None, lambda i: M((bp(S("scie", 1.6, 0, 1.0), 300, 9000), 0, 0), (S("bambou_20", .7), 0, 0), (dec(S("tinte_3", .7), .3), 0, 0)), old="bos_grand_recycleur_attack_saws_1")
boss(GR + "attack_magnet", -10, None, lambda i: M((S("aimant", .7), 0, 0), (rev(dec(S("metaltombe_2", .8), .8)), 0, 0), (dec(S("fonte_33", .9), .6), .55, 1)), old="bos_grand_recycleur_attack_magnet_1")
boss(GR + "attack_meltdown", -9, None, lambda i: M((S("explosion_a", .8), 0, 0), (sat(S("feu_04", .6), 6), 0, 2), (S("vapeur_4", .5), .1, -2), (S("metaltombe_1", .6), .1, -4)), old="bos_grand_recycleur_attack_meltdown_1")
# Ferraille : les plaques glissent et se cognent, puis l'aimant lâche. Remontage : un cliquet qui ralentit, la griffe se verrouille.
boss(GR + "windup_scrap", -11, .59, lambda i: M((swell(bp(rev(S("metaltombe_2", .9, 0, .5)), 300, 7000), 1.2), 0, -2), (seq(["pieces_4", "couteau_3"], [0, .12, .22, .31], [-2, -3, -2, -1], [.8, .9, 1.0, 1.1], .1, 700), 0, 0),
    (dec(S("aimant", 1.3), .15), .4, 5), (dec(S("fonte_2", .9), .15), .4, 3)))
boss(GR + "attack_scrap", -10, None, lambda i: M((dec(S("metaltombe_2", .65 * pick(VAR, i)), .7), 0, -1), (dec(S("gamelle_1", .6), .4), 0, 3), (dec(S("fonte_33", .8), .4), 0, 2), (S("pieces_4", .7), .06, -4), (dec(S("explosion_a", 1.0), .3), 0, -3)))
boss(GR + "windup_rebuild", -11, .79, lambda i: M((seq(["cle_01", "cle_02", "cle_04"], [0, .07, .15, .25, .37, .5], [-1] * 6, [1.1, 1.05, 1.0, .95, .9, .85], .07, 500), 0, 0), (bp(sweep(fit(S("treuil_2"), 1.0), 1.4, .8)[:n(.6)], 300, 5000), 0, -6),
    (dec(S("metalsourd_06", .7), .16), .6, 9), (dec(S("verrou_2", .6), .12), .6, 9)))
boss(GR + "attack_rebuild", -10, None, lambda i: M((dec(S("lame_01", .6 * pick(VAR, i)), .4), 0, -2), (dec(S("metalsourd_04", .6), .5), 0, 0), (dec(S("metalclaque", .9), .25), 0, 5), (dec(S("rochecasse_02", .7), .35), .0, -4), (dec(S("treuil_8", .8, .3, .5), .4), .08, -5)))

PHASE = {
    "contremaitre": lambda: M((dec(S("fonte_27", .55), 2.0), 0, 0), (S("allumage", .7), .1, -3), (S("treuil_8", .7, .3, 1.8), .35, -5), (S("feu_03", .7), .5, -3)),
    "mere_crachat": lambda: M((hp(sat(S("rugit_3", .75), 12), 200), 0, 3), (S("rugit_1", .8), 0, -5), (hp(S("glu_02", .6), 250), .3, 4), (hp(sat(S("rugit_2", .9), 10), 250), .7, 2), (S("insecte_0", .5), 1.0, -6)),
    "astrarique": lambda: M((dec(S("cloche_1", .42), 2.5), 0, 0), (S("verrecasse_04", .5), .35, -3), (swell(rev(S("cloche_3", .5, 0, 1.6)), 2), .5, -2), (dec(S("gong_1", .55), 1.5), 1.5, 1)),
    "grand_recycleur": lambda: M((S("machine_coupe", .8, .3), 0, 0), (sweep(fit(S("scie"), 1.6), .5, 1.6), .5, -4), (dec(S("fonte_33", .5), 1.6), 0, 0), (seq(["sirene_1"], [.7, 1.1, 1.5], [0, 1, 2], [.5, .6, .7], .6), 0, -5)),
}
DEATH = {
    "contremaitre": lambda: M((sat(dec(S("fonte_27", .45), 2.5), 4), 0, 0), (S("chaine_03", .6), .25, -3), (S("metaltombe_1", .55), .5, 0), (S("vapeur_4", .4), .7, -3), (S("explosion_a", .6), 1.5, 1), (S("metaltombe_2", .5), 1.9, -4)),
    "mere_crachat": lambda: M((S("rugit_2", .55), 0, 0), (S("glu_04", .5), .5, 0), (S("rugit_1", .6), 1.0, 0), (S("explosion_b", .7), 1.7, 1), (S("glu_01", .45), 1.75, 1), (S("bulle_1", .5), 2.6, -8)),
    "astrarique": lambda: M((dec(S("cloche_1", .35), 3.0), 0, 0), (S("arcfoudre", .6, 0, 1.4), .4, -2), (S("verrebrise", .55), 1.3, 1), (S("verrecasse_06", .5), 1.7, -2), (dec(S("gong_1", .35), 2.0), 1.4, 0), (S("verretombe_04", .5), 2.6, -9)),
    "grand_recycleur": lambda: M((S("machine_coupe", .55), 0, 0), (S("explosion_a", .8), .1, -2), (S("metaltombe_1", .5), .6, 0), (sweep(fit(S("scie"), 1.4), 1.4, .3), .3, -5), (S("explosion_b", .6), 1.6, 1), (S("froisse_1", .5), 1.7, 0), (S("vapeur_5", .4), 2.0, -5)),
}
for who in PHASE:
    boss(who + "_phase", -10, None, lambda i, m=PHASE[who]: m(), 1, -14, old="bos_{}_phase_1".format(who))
    boss(who + "_death", -9, None, lambda i, m=DEATH[who]: m(), 1, -13, old="bos_{}_death_1".format(who))

# --- S9 : le coup part, le coup passe --------------------------------------------------------------------------------

add("tank_masse", -9, lambda i: room(M((sat(S(pick(["claque_01", "claque_06", "claque_04"], i), .75), 5), 0, 1), (dec(S(pick(["fonte_10", "fonte_2", "fonte_21"], i), .8), .6), 0, 0),
    (bp(S(pick(["rochecasse_01", "rochetombe_01", "rochetombe_03"], i), .8, 0 if i == 0 else .15), 300, 6000), .015, 0), (lp(dec(S("boule_chute", .9, .07), .5), 250), 0, -1)), .6, -17, 3500), 3)
add("ennemi_frappe", -13, lambda i: M((hp(S(pick(["bambou_14", "bambou_16"], i), 1.0 * pick(VAR, i)), 200), 0, 0), (dec(S("choc_01", .8), .1), 0, -8)), 2)
add("frolement", -15, lambda i: M((hp(sweep(S(pick(["bambou_12", "bambou_17", "bambou_11"], i), 1.2), 1.3, .75), 350), 0, 0), (hp(dec(S("bambou_15", 1.8), .15), 2000), 0, -7)), 3)
add("tir_boss_impact", -13, alt(lambda i: M((dec(S("explosion_b", 1.3), .25), 0, 0), (dec(S(pick(["choc_05", "choc_03"], i), .7), .2), 0, -1), (hp(S("etincelle", .8), 1500), 0, -6))), 2)

# --- S10 : prêt ------------------------------------------------------------------------------------------------------
# Une matière par héros ; la compétence tient en 0,25 s, l'ultime en 0,3 s puis une queue très basse.
READY = {
    "fantassin": ("lame_01", 1.5, [(988, 0), (2662, -9), (5200, -18)]),
    "severe": ("verre_01", 1.1, [(740, 0), (1985, -7), (3920, -14)]),
    "demain_9": ("cristal_2", 1.3, [(1318, 0), (2637, -8), (3300, -12)]),
    "breche": ("objpierre_02", 1.0, [(494, 0), (1310, -6), (2600, -13)]),
}


GRAIN = {"fantassin": ["lame_01", "couteau_2", "lame_03"], "severe": ["verre_01", "verre_03", "verre_05"],
    "demain_9": ["verrou_1", "clac_2", "verrou_2"], "breche": ["objpierre_02", "objpierre_04", "pierres_04"]}


def ready(who, ult):
    key, r, partials = READY[who]

    def make(i):
        grain = hp(dec(S(key, r), .16), 600)
        if not ult:   # un grain de sa matière, sans note : il revient souvent, il ne doit jamais chanter
            return M((hp(dec(S(pick(GRAIN[who], i), r * pick(VAR, i)), .09), 700), 0, 0), (bp(dec(S("cuir_1", 1.3 * pick(VAR, i + 2)), .06), 300, 2500), .035, -7))
        fifth = tone([(f * 1.5, g) for f, g in partials], .6, .7)
        octave = tone([(f * .5, g) for f, g in partials], .8, .8)
        early = fade(rev(grain)[-n(.07):], .02, .003)
        return room(M((early, 0, -8), (grain, .07, 1), (tone(partials, .7, .8), .07, -3), (fifth, .15, -4), (octave, .07, -3), (dec(S("cloche_2", 1.0), .5), .07, -9)), 1.0, -15, 6000)
    return make


for who in READY:
    add("pret_competence_" + who, -18, ready(who, False), 3)
    add("pret_ultime_" + who, -15, ready(who, True), 1)

# --- S15 : quatre raretés qui montent, et la victoire sur un boss ------------------------------------------------------
# Pas de fanfare : un éclat qu'on décolle de la pierre. Chaque rang garde le précédent et ajoute une matière.
NOTE = [293.66, 440.0, 587.33, 659.26, 880.0]       # ré, la, ré, mi, la : une quinte ouverte, sans tierce majeure


def glass(f, d=.9):
    return tone([(f, 0), (f * 2.76, -8), (f * 5.4, -17)], d, d)


def rarity(rank):
    def make(i):
        parts = [(dec(S(pick(["objpierre_02", "objpierre_04"], rank), 1.0), .2), 0, -2), (glass(NOTE[1], .5), .0, -6)]
        if rank >= 1:
            parts += [(glass(NOTE[2], .8), .09, -4), (dec(S("cristal_1", .9), .5), .09, -10)]
        if rank >= 2:
            parts += [(glass(NOTE[3], 1.0), .18, -4), (lp(tone([(NOTE[0] / 2, 0), (NOTE[0], -5)], 1.2, 1.4, .01), 900), .0, -1), (S("verretombe_04", .8), .1, -13)]
        if rank >= 3:
            parts += [(glass(NOTE[4], 1.4), .3, -3), (dec(S("cloche_1", .55), 1.8), .3, -3), (swell(rev(dec(S("cloche_3", .8), 1.0)[:n(.3)]), 1.5), 0, -5),
                (lp(dec(S("explosion_a", .7), .8), 160), .3, -2), (S("verrecasse_06", .7), .32, -12)]
        return room(M(*parts), .6 + .5 * rank, -17 + 2 * rank, 6000)
    return make


for rank, level in enumerate((-20, -18, -16, -14)):
    add("rarete_{}".format(rank + 1), level, rarity(rank), 1)
# Boss vaincu : le sol, le silence, puis l'accord s'ouvre du grave vers l'aigu
add("boss_vaincu", -13, lambda i: room(M((dec(S("gong_1", .45), 2.5), 0, 0), (lp(S("explosion_a", .6), 220), 0, -1), *[(tone([(f / 2, 0), (f, -3), (f * 2, -10), (f * 3.01, -16)], 2.6, 3.2, .02), .35 + .16 * k, -4) for k, f in enumerate(NOTE)],
    (dec(S("cloche_1", .5), 2.2), 1.0, -4), (S("verretombe_04", .6), 1.1, -14)), 2.2, -13, 5000), 1)

# --- S16, S19 : menus, cœur --------------------------------------------------------------------------------------------

add("menu_retour", -18, lambda i: M((dec(S("bois_05", .9), .1), 0, 0), (dec(S("cuir_1", 1.1), .12), .01, -8)), 1)
add("menu_survol", -18, lambda i: hp(dec(S(pick(["carte_1", "carte_2", "carte_3"], i), 1.2 * pick(VAR, i)), .07), 500), 3)
# Verrouillage de cible : une pince de forge se referme (mors, puis cran) ; changer de cible : le cran seul
add("cible_prise", -17, lambda i: M((hp(dec(S(pick(["clac_1", "clac_2"], i), 1.0), .12), 220), 0, 0), (bp(dec(S(pick(["metalsourd_04", "metalsourd_06"], i), 1.15), .14), 180, 2600), .012, -3), (hp(dec(S(pick(["verrou_1", "verrou_2"], i), 1.3 - .15 * i), .08), 700), .07, -7)), 2)
add("cible_change", -19, lambda i: M((hp(dec(S("verrou_2", 1.25 * pick(VAR, i)), .07), 500), 0, 0), (bp(dec(S("clac_3", 1.3), .06), 300, 4000), .008, -6)), 2)
# Deux battements : le grave pour le ventre (au-dessus du grave de la musique des boss, voir check_sounds.py), un « toc » autour de 800 Hz et son claquement (800 à 2400 Hz) pour les petites enceintes (M13)
add("coeur", -15, lambda i: M(*[p for t, g in ((0, 0), (.21, -4)) for p in ((sat(lp(dec(S("coeur", 1.1, 0, .25), .3), 160), 5), t, g + 7),
    (bp(dec(S("bois_09", 1.6), .1), 500, 1100), t, g + 2), (dec(tone([(620, -2), (840, 0)], .09, .1), .09), t, g - 1),
    (bp(dec(S("bois_09", 2.4), .06), 800, 2400), t + .004, g + 3))]), 1)

# --- S13 : les lieux ---------------------------------------------------------------------------------------------------


def loop(make, d, cross=.6):
    """Boucle sans couture : la fin se fond dans le début."""
    def full(i):
        x = make(i)
        x = fit(x, d + cross)
        c = n(cross)
        w = np.sqrt(np.linspace(0, 1, c))
        y = x[:n(d)].copy()
        y[:c] = y[:c] * w + x[n(d):n(d) + c] * w[::-1]
        return y
    return full


def place(name, level, make, d=None, takes=1):
    if d:
        add("lieu_" + name, level, loop(make, d), 1, seamless=True)
    else:
        add("lieu_" + name, level, lambda i: room(make(i), 1.6, -9, 2600, seed=31 + i, pre=.03), takes)


place("brasier", -20, lambda i: M((lp(S("feuhub", 1.0, 2.0, 9.0, raw=True), 1200), 0, 0), (hp(S("feuhub", 1.3, 1.0, 9.0, raw=True), 900), 0, -2)), 7.5)
place("tenture", -20, lambda i: M((bp(S(pick(["drap_1", "drap_3", "drap_2"], i), .5), 80, 2500), 0, 0), (bp(S("drap_2", .4), 60, 1800), .5, -4)), takes=3)
place("cloche_loin", -18, lambda i: lp(dec(S(pick(["cloche_1", "cloche_3"], i), pick([.4, .5], i)), 3.0), 1800), takes=2)
place("pierre_travaille", -19, lambda i: M((bp(S(pick(["rochetombe_03", "pierres_02", "rocher_roule"], i), .7), 90, 3000), 0, 0), (S("pierres_04", .8), .7, -9)), takes=3)
place("chaine", -19, lambda i: M((S(pick(["treuil_8", "treuil_2"], i), .7, .2, 1.6), 0, 0), (S("chaine_02", .6), .9, -6)), takes=2)
place("fourneau", -20, lambda i: M((lp(S("machine_08", .6, raw=True), 500), 0, 0), (lp(S("feuhub", .7, 4, 8, raw=True), 700), 0, 2), (bp(S("feuhub", 1.0, 2, 7, raw=True), 700, 4000), 0, -7)), 6.0)
place("marteau", -18, lambda i: M(*[(dec(S("enclume_4", .8 + .02 * k), .9), t, g) for k, (t, g) in enumerate(pick([[(0, 0), (.62, -2), (1.2, -1)], [(0, 0), (.6, -3)], [(0, -2), (.55, 0), (.75, -9), (1.25, -1)]], i))]), takes=3)
place("vapeur", -19, lambda i: M((dec(lp(S("vapeur_{}".format(1 + i), .6), 6000), 2.5), 0, 0), (dec(S("metalsourd_06", .7), .2), 0, -4)), takes=3)
place("generateur", -20, lambda i: M((S("generateur", 1.0, .1, 5.0, raw=True), 0, 0), (bp(S("machine_08", 1.0, raw=True), 200, 2500), 0, -3)), 4.5)
place("tole_qui_joue", -19, lambda i: bp(S(pick(["grince_1", "grince_2", "tole_03"], i), .5), 80, 2600), takes=3)
place("vent_dome", -20, lambda i: M((bp(S("vent_1", .8, raw=True), 90, 1800), 0, 0), (bp(S("vent_2", 1.3, raw=True), 700, 4500), 0, -8)), 5.0)
place("glace", -18, lambda i: M((hp(dec(S(pick(["verre_03", "bois_craque", "verre_05"], i), .5), .5), 350), 0, 0), (sweep(tone([(900, 0), (1730, -6)], .5, .4), 1.4, .6), .01, -4)), takes=3)
place("balise", -20, lambda i: M((fade(S("bip_1", .5), .01, .05), 0, 0), (fade(S("bip_1", .5), .01, .05), .5, -5)), takes=1)
place("oiseau", -20, lambda i: lp(S(pick(["oiseau_1", "oiseau_2"], i), .6), 5000), takes=2)
place("vent_astral", -20, lambda i: M((bp(S("vent_astral", .7, 6, 9, raw=True), 100, 2800), 0, 0), (lp(S("bourdon_grave", .8, raw=True), 400), 0, -4)), 8.0)
place("eclat_derive", -20, lambda i: M((hp(dec(S(pick(["cristal_1", "fiole_03", "cristal_2"], i), .5), 1.5), 300), 0, 0), (hp(dec(S("fiole_01", .6), 1.0), 800), .35, -7)), takes=3)
place("pas_etage", -20, lambda i: lp(M(*[(step("pierre", "moyen")(k + i), .56 * k + .03 * (k % 2), -1.5 * k) for k in range(4)]), 1300), takes=2)
place("goutte", -20, lambda i: S(pick(["bulle_1", "bulle_2"], i), 1.4), takes=2)


# --- Objets de forge : quatre gestes qu'on reconnaît sans les voir ---------------------------------------------------
# Paradoxe : le sablier se brise, puis la casse se rejoue à l'envers et se referme sur un claquement sec
def paradoxe(i):
    glass = M((dec(S(pick(["verrecasse_03", "verrecasse_01", "verrecasse_06"], i), .85 * pick(VAR, i)), .5), 0, 0), (hp(dec(S(pick(["verretombe_01", "verretombe_04"], i), .9), .35), 900), .03, -6),
        (hp(dec(S("pasfz_sandl1", .8), .4), 1800), .02, -9))
    back = fade(rev(glass[:n(.34)]), .12, .004)
    return M((glass[:n(.36)], 0, 0), (lp(dec(S("choc_01", .55), .22), 260), 0, 0), (back, .3, -3), (hp(dec(S("verrou_2", 1.1), .08), 400), .635, -4), (tone([(1480, 0), (2217, -7)], .3, .3), .635, -12))


# Temps mort : le mécanisme se bloque net, une cloche s'arrête de tourner, plus rien ; à 0,8 s un seul tic, le temps repart
def temps_mort(i):
    stop = M((dec(S(pick(["verrou_1", "fonte_33"], i), .62), .25), 0, 0), (dec(S(pick(["metalsourd_04", "metalsourd_06"], i), .7), .2), 0, -2))
    slow = sweep(dec(S("cloche_3", .9), .9)[:n(.42)], 1.15 - .05 * i, .22)
    return M((stop, 0, 1), (fade(lp(slow, 2600), .004, .12)[:n(.6)], .015, -3), (hp(dec(S("clac_3", 1.5), .05), 900), .8, -7))


# Mur roulant : trois rangs de plaques tombent en cadence, puis le mur part en grondant
def mur_roulant(i):
    ranks = [(sat(dec(S(pick(["tole_01", "tole_05", "tole_04", "tole_02"], i + k), .72 - .06 * k), .3), 4), .085 * k, -1.5 * k) for k in range(3)]
    feet = [(lp(dec(S("boule_chute", .75, .07), .3), 240), .085 * k, 1 - k) for k in range(3)]
    return M(*ranks, *feet, (fade(bp(fit(S("rocher_roule", .8 + .08 * i), .9), 90, 1800), .1, .4), .12, -5), (hp(dec(S("chaine_02", .8), .3), 700), .2, -11))


# Nid : la ferraille craque, l'œuf cède, les brins giclent en pluie de petits éclats secs
def nid(i):
    spray = [(hp(dec(S(pick(["fiole_01", "fiole_05", "fiole_03", "fiole_02"], i + k), 1.3 + .12 * ((k * 5) % 4)), .07), 700), .07 + .028 * k + .006 * ((k * 3) % 4), -6 - .8 * k) for k in range(8)]
    return M((dec(S("bois_craque", 1.05 * pick(VAR, i)), .16), 0, 0), (dec(S(pick(["rochecasse_01", "rochecasse_02"], i), 1.2), .14), .02, -3), (lp(dec(S("feu_03", .8), .3), 1400), .03, -4),
        (hp(dec(S(pick(["chaine_01", "chaine_03"], i), 1.3), .25), 900), .05, -9), *spray)


add("objet_paradoxe", -13, paradoxe, 2)
add("objet_temps_mort", -13, temps_mort, 2)
add("objet_mur_roulant", -12, mur_roulant, 2)
add("objet_nid", -13, nid, 2)


# Prise d'un piège : l'os casse net, puis une cloche courte monte d'une quinte. Aucun coup, aucune mort ne monte ainsi.
def mue_prise(i):
    v = pick(VAR, i)
    crack = M((sat(hp(dec(S(pick(["rochecasse_01", "rochecasse_02", "rochecasse_03"], i), 1.25 * v), .12), 220), 4), 0, -1), (hp(dec(S("bois_craque", 1.3 * v), .1), 500), .008, -4))
    bell = M((dec(S("cloche_3", 1.5 * v), .24), .05, -3), (dec(S("cloche_3", 2.25 * v), .34), .125, -2))
    return M((crack, 0, 0), (hp(bell, 380), 0, 0), (tone([(1244 * v, 0), (1866 * v, -5)], .3, .22), .125, -13), d=.55)


# Trois ennemis ou plus : la même, plus grave au départ, avec une troisième cloche à l'octave
def mue_prise_groupe(i):
    v = pick(VAR, i)
    return M((lp(dec(S("boule_chute", .8 * v, .07), .3), 300), 0, 2), (mue_prise(i), 0, 0), (mue_prise(i + 1), .07, -5), (hp(dec(S("cloche_3", 3.0 * v), .4), 600), .215, -3), d=.8)


add("mue_prise", -13, mue_prise, 3)
add("mue_prise_groupe", -12, mue_prise_groupe, 2)


def main():
    wanted = sys.argv[1:]
    os.makedirs(OUT, exist_ok=True)
    done = 0
    for name, (level, make, i, kw) in SOUNDS.items():
        if wanted and not any(w in name for w in wanted):
            continue
        np.random.seed(zlib.crc32(name.encode()) & 0xFFFF)
        x = make(i)
        if kw.get("seamless"):
            x = hp(np.concatenate([x, x]), 28)[len(x):]
            x = x * db(level - punch(x))
            x = np.clip(x, -.89, .89)
        else:
            x = master(x, level)
        path = os.path.join(OUT, name + ".ogg")
        for _ in range(4):   # le codage dépasse la crête demandée : on relit, on baisse
            with sf.SoundFile(path, "w", SR, 1, format="OGG", subtype="VORBIS") as out:   # par morceaux : un long son d'un bloc fait tomber la bibliothèque
                for k in range(0, len(x), SR):
                    out.write(x[k:k + SR].astype(np.float32))
            top = np.abs(sf.read(path)[0]).max()
            if top <= 0.97:
                break
            x = x * 0.95 / top
        done += 1
    print("{} sons écrits dans {}".format(done, OUT))


if __name__ == "__main__":
    main()

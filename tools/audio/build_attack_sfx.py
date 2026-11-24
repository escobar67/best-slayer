"""Monte les sons d'attaque « AAA » des héros (chantier attaques AAA, 2026-11-23) — Fantassin d'abord.

Chaque son est monté en couches, comme dans un jeu d'action : le SOUFFLE de la lame (avant l'impact), le TRANSITOIRE
(métal qui mord), le CORPS (choc sourd), le GRAVE (coup de poing dans le ventre, synthétisé) et la QUEUE (énergie qui
retombe, courte réverbération de cour de pierre). Plusieurs variantes par événement fréquent, pour ne jamais entendre
deux fois le même coup de suite.

Sources : « Oculus Audio Pack 01 » d'Oculus VR, LLC (CC BY 4.0, crédit dans assets/audio/CREDITS.md), récupéré depuis
github.com/facebookincubator/meta-open-sound (release oculus-audio-pack-v1.0.0, archive WAV), et synthèse maison
(numpy). Les fichiers bruts ne vont pas dans le dépôt ; seul le résultat monté est versionné.

    python3 tools/audio/build_attack_sfx.py --bank ~/banques/oculus-wav.zip
    python3 tools/audio/build_attack_sfx.py --bank ~/banques/oculus-wav.zip --only fantassin_swing,crit
    python3 tools/audio/build_attack_sfx.py --only severe_swing,severe_impact     # Sévère : synthèse seule
    python3 tools/audio/build_attack_sfx.py --only breche_swing,breche_quake      # Brèche : synthèse seule

Sortie : assets/audio/sfx/<événement>_<n>.wav (mono 48 kHz 16 bits). Déterministe (graine fixe).
Dépendances : numpy, scipy, soundfile.
"""
import argparse, io, os, sys, zipfile
import numpy as np
import soundfile as sf
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, gain, norm, hp, lp, pitch, rev, mix, court, finish, at_peak  # noqa: E402

RNG = np.random.default_rng(20261123)
_zip = None
_names = {}
_cache = {}


def bank(stem, take=1):
    """Extrait `stem` (ex. « SWSH_Swoosh ») prise n° `take` de l'archive, en mono 48 kHz."""
    key = "%s_OS_%02d.wav" % (stem, take)
    if key not in _cache:
        data, sr = sf.read(io.BytesIO(_zip.read(_names[key])), dtype="float32", always_2d=True)
        x = data.mean(axis=1)
        if sr != SR:
            x = signal.resample_poly(x, SR, sr).astype("float32")
        _cache[key] = x
    return _cache[key].copy()


def cut(x, start, length):
    a = int(start * SR)
    return x[a:a + int(length * SR)].copy()


def bp(x, lo, hi):
    return lp(hp(x, lo), hi)


# --- Synthèse ---------------------------------------------------------------------------------------------

def sub(f0=110.0, f1=42.0, dur=0.22, drive=1.6):
    """Coup grave : sinus dont la hauteur chute, légèrement saturé (le « poids » du coup)."""
    t = np.arange(int(dur * SR)) / SR
    f = f1 + (f0 - f1) * np.exp(-t / (dur * 0.22))
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / (dur * 0.35))
    return fade(np.tanh(x * drive).astype("float32"), 0.001, dur * 0.4)


def shimmer(dur=0.3, lo=2500.0, hi=9000.0, rise=False):
    """Énergie turquoise : bruit filtré en bande qui glisse, tremblé — le crépitement de la lame."""
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = RNG.standard_normal(n).astype("float32")
    # Glissement : mélange de deux bandes selon le temps
    k = (t / dur) if rise else (1.0 - t / dur)
    x = bp(x, lo, lo * 2.2) * (1.0 - k) + bp(x, hi * 0.6, hi) * k
    trem = 0.6 + 0.4 * np.sin(2 * np.pi * 47.0 * t + RNG.random() * 6.28)
    env = (t / dur) ** 2 if rise else np.exp(-t / (dur * 0.3))
    return fade((x * trem * env).astype("float32"), 0.003, dur * 0.3)


def ting(freqs=(2350.0, 3920.0, 5870.0, 8200.0), dur=0.28):
    """Tintement métallique clair (partiels inharmoniques qui s'éteignent) : la signature du coup critique."""
    t = np.arange(int(dur * SR)) / SR
    x = np.zeros_like(t)
    for i, f in enumerate(freqs):
        x += np.sin(2 * np.pi * f * t + i) * np.exp(-t / (dur * (0.32 - 0.05 * i))) / (1.0 + i * 0.6)
    return fade(x.astype("float32"), 0.0005, dur * 0.3)


def crack(dur=0.35, seed=0):
    """Pierre qui se fend : rafale de claquements de bruit grave, de plus en plus espacés."""
    r = np.random.default_rng(100 + seed)
    n = int(dur * SR)
    x = np.zeros(n, dtype="float32")
    pos = 0.0
    gap = 0.004
    while pos < dur - 0.02:
        a = int(pos * SR)
        ln = int(r.uniform(0.004, 0.012) * SR)
        x[a:a + ln] += (r.standard_normal(ln) * np.exp(-np.arange(ln) / (ln * 0.3)) * r.uniform(0.4, 1.0)).astype("float32")[:n - a]
        pos += gap
        gap *= r.uniform(1.15, 1.45)
    return fade(bp(x, 180, 3200), 0.001, 0.05)


# --- Recettes ---------------------------------------------------------------------------------------------

def fantassin_swing(v):
    """Coup de combo : souffle vif de la lame, fil d'acier, crépitement d'énergie. Court, sec, avant l'impact."""
    whoosh = [("SWSH_Swoosh", 1), ("SWSH_Swoosh", 3), ("WHSH_WhooshSmall", 1), ("SWSH_Swoosh", 5)][v]
    w = fade(hp(pitch(at_peak(bank(*whoosh), 0.07), [3, 5, 2, 4][v]), 280), 0.004, 0.12)[: int(0.34 * SR)]
    steel = gain(hp(pitch(cut(bank("WEAPSwrd_Sword", 1 + v % 2), 0.0, 0.5), [7, 5, 8, 6][v]), 2600), -13)
    return finish(mix((gain(w, -2), 0.0), (fade(steel, 0.002, 0.2)[: int(0.3 * SR)], 0.03),
                      (gain(shimmer(0.24, 2800, 9500), -15), 0.04)), -1.5)


def fantassin_spin(v):
    """Moulinet : deux souffles tournants qui se suivent (le second plus haut), fil d'acier qui chante, énergie."""
    w1 = fade(hp(pitch(at_peak(bank("WHSH_WhooshMedium", 1 + v), 0.09), 1), 220), 0.01, 0.15)[: int(0.36 * SR)]
    w2 = fade(hp(pitch(at_peak(bank("SWSH_Swoosh", 2 + v * 3), 0.06), 5), 320), 0.004, 0.15)[: int(0.34 * SR)]
    ring = fade(hp(pitch(cut(bank("WEAPSwrd_SwordScrape", 1 + v), 0.02, 0.4), 6), 2200), 0.03, 0.25)
    dry = mix((gain(w1, -2), 0.0), (gain(w2, -3), 0.11), (gain(ring, -9), 0.03), (gain(shimmer(0.42, 2600, 10000), -9), 0.03),
              (gain(sub(110, 50, 0.16), -15), 0.12))
    return finish(court(dry, 0.1, 0.6), -1.5, 0.12)


def fantassin_blade_throw(v):
    """Lancer de la lame boomerang : le bras fauche (souffle sec), l'acier quitte la main, puis le sifflement tournant."""
    arm = fade(hp(pitch(at_peak(bank("SWSH_Swoosh", 1 + v * 2), 0.05), 2), 300), 0.003, 0.1)[: int(0.26 * SR)]
    steel = fade(hp(pitch(cut(bank("WEAPSwrd_Sword", 1 + v % 2), 0.0, 0.35), 9), 2400), 0.002, 0.2)
    # Sifflement tournant : souffle moyen découpé par un tremblé rapide (les pales qui passent)
    spin = fade(hp(pitch(at_peak(bank("WHSH_WhooshMedium", 2 + v), 0.1), 4), 500), 0.02, 0.25)[: int(0.5 * SR)]
    t = np.arange(len(spin)) / SR
    spin = (spin * (0.55 + 0.45 * np.sin(2 * np.pi * (19.0 - 6.0 * t) * t))).astype("float32")
    dry = mix((gain(arm, -2), 0.0), (gain(steel, -8), 0.02), (gain(spin, -5), 0.05), (gain(shimmer(0.4, 2800, 10000), -10), 0.04))
    return finish(dry, -1.5, 0.1)


def fantassin_blade_catch(v):
    """Lame rattrapée : claquement de métal dans le gant, tintement court, énergie qui retombe."""
    clink = fade(hp(pitch(at_peak(bank("METLImpt_MetalHitSurface", 2 + v * 2), 0.003), 5 + v), 600), 0.0004, 0.1)[: int(0.2 * SR)]
    grab = fade(lp(pitch(at_peak(bank("FGHTImpt_PunchHarder", 2 + v), 0.003), 2), 2400), 0.0004, 0.06)[: int(0.12 * SR)]
    dry = mix((gain(clink, -2), 0.0), (gain(grab, -9), 0.0), (gain(ting((2640.0, 4180.0, 6240.0), 0.2), -10), 0.0),
              (gain(shimmer(0.22, 3000, 9000), -11), 0.01))
    return finish(dry, -2.0, 0.08)


def fantassin_dash(v):
    """Dash : il fend l'air. Départ sec (souffle court), filet d'énergie, léger grave au départ."""
    w = fade(hp(pitch(at_peak(bank("WHSH_WhooshSmall", 1 + v), 0.05), [1, 3, 0][v]), 260), 0.003, 0.14)[: int(0.3 * SR)]
    air = fade(hp(pitch(at_peak(bank("SWSH_Swoosh", 4 + v), 0.05), 7), 900), 0.004, 0.12)[: int(0.24 * SR)]
    dry = mix((gain(w, -1), 0.0), (gain(air, -7), 0.02), (gain(shimmer(0.26, 3200, 11000), -10), 0.02),
              (gain(sub(100, 55, 0.1), -16), 0.0))
    return finish(dry, -1.5, 0.06)


def fantassin_impact(v):
    """Coup qui touche : métal qui mord, choc sourd du corps, petit grave, étincelle d'énergie."""
    metal = at_peak(bank("METLImpt_MetalHitSurface", [1, 2, 4, 5][v]), 0.004)
    metal = fade(hp(pitch(metal, [-2, 0, -3, 1][v]), 350), 0.0005, 0.12)[: int(0.24 * SR)]
    body = at_peak(bank("FGHTImpt_PunchHarder", 1 + v), 0.004)
    body = fade(lp(pitch(body, -3), 2600), 0.0005, 0.1)[: int(0.22 * SR)]
    bite = fade(hp(pitch(at_peak(bank("WEAPSwrd_Sword", 1 + v % 2), 0.003), [4, 2, 5, 3][v]), 3000), 0.0005, 0.1)[: int(0.18 * SR)]
    return finish(mix((gain(metal, 0), 0.0), (gain(body, -5), 0.0), (gain(sub(120, 55, 0.13), -16), 0.0),
                      (gain(bite, -7), 0.0), (gain(shimmer(0.14, 3500, 10000), -9), 0.01)), -1.0)


def fantassin_finisher(v):
    """Finisher : grand souffle qui tombe, la lame frappe la dalle (enclume + choc), la pierre se fend, grave long."""
    w = fade(hp(pitch(at_peak(bank("WHSH_WhooshMedium", 1 + v), 0.11), -3), 160), 0.01, 0.15)[: int(0.4 * SR)]
    hit_t = 0.11
    anvil = fade(hp(pitch(at_peak(bank("METLImpt_HammerAnvil", 1), 0.004), [-5, -7, -4][v]), 220), 0.0005, 0.3)[: int(0.5 * SR)]
    clash = fade(hp(pitch(at_peak(bank("WEAPSwrd_SwordClash", 1), 0.004), [-2, -4, 0][v]), 900), 0.0005, 0.25)[: int(0.4 * SR)]
    body = fade(lp(pitch(at_peak(bank("FGHTImpt_PunchHardest", 1), 0.004), [-5, -4, -6][v]), 1100), 0.0005, 0.15)[: int(0.3 * SR)]
    bone = fade(lp(pitch(at_peak(bank("GOREBone_SkullCracking", 1 + v % 2), 0.004), -9), 2600), 0.0005, 0.2)[: int(0.4 * SR)]
    dry = mix((gain(w, -2), 0.0), (gain(anvil, -2), hit_t), (gain(clash, -4), hit_t), (gain(body, -5), hit_t),
              (gain(sub(130, 38, 0.42, 2.0), -12), hit_t), (gain(bone, -6), hit_t + 0.02),
              (gain(crack(0.4, v), -5), hit_t + 0.03), (gain(shimmer(0.4, 2200, 8000), -8), hit_t + 0.02))
    return finish(court(dry, 0.16, 0.8), -1.0, 0.12)


def fantassin_thrust(v):
    """Estoc chargé : l'air aspiré (souffle inversé), la lame part d'un trait, raclement d'acier, grave."""
    suck = fade(hp(rev(cut(at_peak(bank("WHSH_WhooshMedium", 2 + v), 0.1), 0.0, 0.3)), 300), 0.05, 0.01)
    go = fade(hp(pitch(at_peak(bank("SWSH_Swoosh", 2 + v * 2), 0.05), 6), 400), 0.002, 0.15)[: int(0.36 * SR)]
    scrape = fade(hp(pitch(cut(bank("WEAPSwrd_SwordScrape", 1 + v), 0.05, 0.35), 4), 1800), 0.01, 0.2)
    t = len(suck) / SR - 0.03
    dry = mix((gain(suck, -9), 0.0), (gain(go, -1), t), (gain(scrape, -7), t + 0.01), (gain(sub(150, 50, 0.2), -14), t),
              (gain(shimmer(0.35, 3000, 11000), -11), t))
    return finish(court(dry, 0.1, 0.6), -1.0, 0.1)


def fantassin_plunge(v):
    """Plongeon : la lame se plante dans la dalle. Choc profond, pierre fendue, éclats qui retombent."""
    deep = fade(lp(pitch(at_peak(bank("DSGNImpt_ImpactCreepyReverb", 1 + v), 0.006), -4), 1800), 0.0005, 0.4)[: int(0.8 * SR)]
    anvil = fade(hp(pitch(at_peak(bank("METLImpt_HammerAnvil", 1), 0.004), [-9, -11][v]), 180), 0.0005, 0.3)[: int(0.45 * SR)]
    debris = fade(hp(pitch(cut(bank("BLLTShel_ShellCasingConcrete", 1 + v), 0.0, 0.6), -7), 500), 0.002, 0.3)
    dry = mix((gain(deep, -7), 0.0), (gain(anvil, -3), 0.0), (gain(sub(140, 34, 0.5, 2.2), -11), 0.0),
              (gain(crack(0.45, 7 + v), -3), 0.02), (gain(debris, -8), 0.12), (gain(shimmer(0.3, 2000, 7000), -9), 0.01))
    return finish(court(dry, 0.2, 0.9), -1.0, 0.15)


def fantassin_ult_windup(_v):
    """Ultime, préparation (0,3 s) : l'énergie monte, les lames se rassemblent en raclant."""
    rise = shimmer(0.34, 1800, 10000, rise=True)
    scrape = fade(hp(pitch(cut(bank("WEAPSwrd_SwordScrape", 2), 0.0, 0.34), 2), 1200), 0.08, 0.02)
    suck = fade(hp(rev(cut(at_peak(bank("WHSH_WhooshMedium", 1), 0.1), 0.0, 0.34)), 200), 0.1, 0.01)
    return finish(mix((gain(rise, -4), 0.0), (gain(scrape, -10), 0.0), (gain(suck, -6), 0.0)), -3.0, 0.02)


def fantassin_ult_release(v):
    """Ultime, déclenchement : les lames partent en étoile. Détonation grave, volée de souffles décalés, acier, queue."""
    layers = [(gain(sub(160, 32, 0.7, 2.4), -10), 0.0)]
    deep = fade(lp(pitch(at_peak(bank("DSGNImpt_ImpactCreepyReverb", 3 - v), 0.006), -6), 2500), 0.0005, 0.5)[: int(1.0 * SR)]
    layers.append((gain(deep, -8), 0.0))
    clash = fade(hp(pitch(at_peak(bank("WEAPSwrd_SwordClash", 1), 0.004), -3 + v), 700), 0.0005, 0.3)[: int(0.5 * SR)]
    layers.append((gain(clash, -2), 0.0))
    for i in range(6):   # volée de lames : souffles courts, décalés, de hauteurs différentes
        w = fade(hp(pitch(at_peak(bank("SWSH_Swoosh", 1 + (i + v) % 6), 0.05), 2 + i * 1.5), 500), 0.003, 0.12)[: int(0.3 * SR)]
        layers.append((gain(w, -4 - i * 0.6), 0.02 + i * 0.035))
    layers.append((gain(shimmer(0.9, 2000, 9000), -6), 0.03))
    layers.append((gain(crack(0.5, 20 + v), -6), 0.03))
    return finish(court(mix(*layers), 0.22, 1.1), -1.0, 0.25)


def crit(v):
    """Coup critique (tous les héros) : tintement clair et bref par-dessus le coup, reconnaissable à l'oreille."""
    f = [(2350.0, 3920.0, 5870.0, 8200.0), (2640.0, 4180.0, 6240.0, 8900.0), (2090.0, 3520.0, 5500.0, 7800.0)][v]
    anvil = fade(hp(pitch(at_peak(bank("METLImpt_HammerAnvil", 1), 0.003), 12 + v), 2500), 0.0003, 0.1)[: int(0.2 * SR)]
    return finish(mix((gain(ting(f), -3), 0.0), (gain(anvil, -8), 0.0)), -2.0, 0.08)


# --- Sévère (2026-11-24) : feu, croissants qui tournent, braise ------------------------------------------------
# Tout en synthèse maison : la banque Oculus n'était pas accessible depuis la session du 2026-11-24 (dépôt source non
# autorisé). Les recettes n'appellent pas `bank()` et se montent sans --bank. Identité : souffle de flamme (bruit
# filtré qui glisse), ronflement de foyer, crépitement de braises, « fwoomp » d'embrasement ; aucun métal (≠ Fantassin).

def roar(dur=0.5, lo=140.0, hi=900.0, rate=11.0, seed=0):
    """Ronflement de foyer : bruit brun filtré en bande, modulé lentement (le feu qui respire)."""
    r = np.random.default_rng(300 + seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = np.cumsum(r.standard_normal(n)).astype("float32")
    x = bp(x - lp(x, 20), lo, hi)
    am = 0.65 + 0.35 * np.sin(2 * np.pi * rate * t + r.random() * 6.28) * np.sin(2 * np.pi * rate * 0.37 * t)
    return fade((x * am / (np.abs(x).max() + 1e-9)).astype("float32"), 0.01, dur * 0.3)


def crackle(dur=0.4, density=60.0, seed=0, decay=True):
    """Crépitement de braises : claquements brefs et aigus, plus rares à la fin."""
    r = np.random.default_rng(500 + seed)
    n = int(dur * SR)
    x = np.zeros(n, dtype="float32")
    pos = r.uniform(0.0, 0.01)
    while pos < dur - 0.006:
        a = int(pos * SR)
        ln = int(r.uniform(0.0008, 0.004) * SR)
        burst = r.standard_normal(ln) * np.exp(-np.arange(ln) / (ln * 0.25)) * r.uniform(0.25, 1.0)
        x[a:a + ln] += burst.astype("float32")[: n - a]
        k = (1.0 + 3.0 * pos / dur) if decay else 1.0
        pos += r.exponential(1.0 / density) * k
    return fade(hp(x, 1800), 0.001, 0.03)


def flame_whoosh(dur=0.32, f0=500.0, f1=2600.0, f2=900.0, spin=0.0, seed=0, early=1.0):
    """Souffle de flamme : bruit dont la bande monte de f0 à f1 puis retombe à f2 (le croissant passe), avec un
    tournoiement facultatif (`spin` Hz : la lame qui tourne sur elle-même). `early` < 1 avance le plus fort du souffle
    (un lancer doit sonner tout de suite)."""
    r = np.random.default_rng(700 + seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    noise = r.standard_normal(n).astype("float32")
    k = t / dur
    peak = 0.42
    centre = np.where(k < peak, f0 + (f1 - f0) * (k / peak) ** 1.5, f1 + (f2 - f1) * ((k - peak) / (1 - peak)))
    # Filtrage par blocs (bande glissante) : 48 blocs se recouvrant
    out = np.zeros(n, dtype="float32")
    blocks = 48
    size = n // blocks + 1
    win = np.hanning(size * 2).astype("float32")
    for b in range(blocks):
        a = max(b * size - size // 2, 0)
        seg = noise[a:a + size * 2]
        c = float(centre[min(a + size, n - 1)])
        y = bp(seg, max(c * 0.55, 60.0), min(c * 1.8, SR * 0.45))
        out[a:a + len(y)] += y * win[: len(y)]
    env = np.sin(np.pi * np.clip(k / 0.85, 0, 1) ** early) ** 1.6
    if spin > 0:
        env *= 0.7 + 0.3 * np.sin(2 * np.pi * spin * t) ** 2
    return fade((out * env).astype("float32"), 0.004, dur * 0.25)


def fwoomp(dur=0.35, seed=0, bright=1.0):
    """Embrasement : bouffée de flamme qui s'allume d'un coup (attaque de 5 ms) puis retombe, plus le grave."""
    r = np.random.default_rng(900 + seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = r.standard_normal(n).astype("float32")
    body = lp(hp(x, 180), 1400 + 1800 * bright) * np.exp(-t / (dur * 0.28))
    air = hp(x, 3000) * np.exp(-t / (dur * 0.12)) * 0.35 * bright
    att = np.clip(t / 0.005, 0, 1)
    return fade(((body + air) * att).astype("float32"), 0.0005, dur * 0.3)


def thud(dur=0.16, seed=0):
    """Corps du coup : bouffée de bruit grave-médium (200-700 Hz) qui s'éteint vite — le choc sur la cible."""
    r = np.random.default_rng(1300 + seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = bp(r.standard_normal(n).astype("float32"), 160, 750) * np.exp(-t / (dur * 0.22))
    return fade((x * np.clip(t / 0.002, 0, 1)).astype("float32"), 0.0005, dur * 0.3)


def snap(seed=0, hz=2200.0):
    """Transitoire d'impact : claquement de 4 ms (la braise qui éclate contre la cible)."""
    r = np.random.default_rng(1100 + seed)
    ln = int(0.012 * SR)
    x = r.standard_normal(ln) * np.exp(-np.arange(ln) / (0.0025 * SR))
    return hp(x.astype("float32"), hz)


def severe_swing(v):
    """Lancer d'un croissant : souffle de flamme qui tournoie et s'éloigne, crépitement dans son sillage."""
    w = flame_whoosh(0.34, [300, 340, 260, 320][v], [1500, 1750, 1300, 1600][v], [500, 600, 450, 550][v],
                     spin=[23.0, 27.0, 19.0, 25.0][v], seed=v, early=0.55)
    return finish(mix((gain(w, 0), 0.0), (gain(crackle(0.3, 70, v), -15), 0.06),
                      (gain(roar(0.3, 180, 900, 13, v), -8), 0.02)), -2.0)


def severe_impact(v):
    """Croissant qui touche : claquement de braise, bouffée de flamme sur la cible, grave court, crépitement."""
    return finish(mix((gain(snap(v, [1500, 1900, 1300, 1700][v]), -7), 0.0),
                      (gain(thud(0.16, v), 0), 0.0),
                      (gain(fwoomp(0.26, v, 0.35), -2), 0.002),
                      (gain(sub(135, 60, 0.14), -9), 0.0),
                      (gain(crackle(0.32, 80, 10 + v), -15), 0.03)), -1.0, 0.06)


def severe_finisher(v):
    """Les croissants s'écartent : deux souffles de flamme qui partent de chaque côté, embrasement, grave, braises."""
    a = flame_whoosh(0.42, 260, 1400, 450, spin=21.0, seed=20 + v)
    b = flame_whoosh(0.42, 290, 1600, 500, spin=24.0, seed=30 + v)
    dry = mix((gain(a, -1), 0.0), (gain(b, -2), 0.05), (gain(thud(0.2, 40 + v), -1), 0.08),
              (gain(fwoomp(0.5, 40 + v, 0.4), -2), 0.08),
              (gain(sub(120, 40, 0.4, 1.8), -9), 0.08), (gain(roar(0.6, 140, 800, 9, v), -6), 0.06),
              (gain(crackle(0.7, 70, 50 + v), -13), 0.12))
    return finish(court(dry, 0.14, 0.8), -1.0, 0.12)


def severe_thrust(v):
    """Éventail d'éclats (coup chargé) : le feu est aspiré, puis une volée de petites flammes part en éventail."""
    suck = rev(flame_whoosh(0.28, 400, 1600, 600, seed=60 + v))
    t0 = len(suck) / SR - 0.02
    layers = [(gain(fade(suck, 0.08, 0.01), -8), 0.0), (gain(snap(70 + v, 1400), -8), t0),
              (gain(thud(0.18, 70 + v), -2), t0), (gain(fwoomp(0.3, 70 + v, 0.5), -3), t0),
              (gain(sub(150, 55, 0.18), -10), t0)]
    for i in range(5):
        w = flame_whoosh(0.2, 420 + i * 50, 1900 + i * 100, 800, seed=80 + i + v * 7)
        layers.append((gain(w, -5 - i * 0.7), t0 + 0.01 + i * 0.022))
    layers.append((gain(crackle(0.4, 90, 90 + v), -14), t0 + 0.05))
    return finish(court(mix(*layers), 0.1, 0.6), -1.0, 0.1)


def severe_plunge(v):
    """Frappe céleste (attaque aérienne) : le sol entre en éruption. Embrasement profond, pierre fendue, braises."""
    dry = mix((gain(snap(110 + v, 1200), -8), 0.0), (gain(thud(0.3, 110 + v), 0), 0.0),
              (gain(fwoomp(0.7, 110 + v, 0.4), -1), 0.002),
              (gain(sub(140, 34, 0.55, 2.2), -11), 0.0), (gain(roar(0.9, 120, 700, 7, 10 + v), -5), 0.02),
              (gain(crack(0.4, 30 + v), -6), 0.02), (gain(crackle(1.0, 60, 120 + v), -12), 0.08))
    return finish(court(dry, 0.2, 0.9), -1.0, 0.18)


def severe_ult_windup(_v):
    """Couronne ardente, préparation (0,3 s) : la couronne s'allume au-dessus d'elle, le feu monte en ronflant."""
    rise = roar(0.36, 180, 1400, 15, 3)
    rise = rise * (np.arange(len(rise)) / len(rise)) ** 1.5
    return finish(mix((gain(rise.astype("float32"), -1), 0.0), (gain(shimmer(0.34, 1200, 5000, rise=True), -14), 0.0),
                      (gain(crackle(0.36, 40, 140, decay=False), -15), 0.0),
                      (gain(rev(flame_whoosh(0.3, 320, 1400, 500, seed=150)), -6), 0.05)), -3.0, 0.02)


def severe_ult_release(v):
    """Couronne ardente, déclenchement : la vague de feu déferle. Embrasement grave, rugissement, braises en pluie."""
    layers = [(gain(sub(150, 30, 0.8, 2.4), -10), 0.0), (gain(fwoomp(0.8, 160 + v, 0.7), -1), 0.0),
              (gain(roar(1.2, 110, 1000, 6, 20 + v), -3), 0.03)]
    for i in range(4):   # la vague : souffles de flamme décalés qui s'éloignent
        w = flame_whoosh(0.4, 260 + i * 30, 1300 - i * 80, 420, seed=170 + i + v * 5)
        layers.append((gain(w, -4 - i * 1.2), 0.04 + i * 0.07))
    layers.append((gain(crackle(1.3, 70, 180 + v), -11), 0.1))
    return finish(court(mix(*layers), 0.22, 1.1), -1.0, 0.25)


# --- Brèche (2026-11-24) : la pierre et la Faille -------------------------------------------------------------------
# Synthèse maison (la banque Oculus n'était toujours pas accessible depuis la session planifiée). Identité : poids de
# la pierre (souffle grave d'un rempart lancé, choc de basalte, roche qui se fend et s'éboule) et chant de la Faille
# (deux sons voisins qui battent et glissent vers le grave). Aucun métal (≠ Fantassin), aucun feu (≠ Sévère).

def rift_tone(dur=0.5, f0=880.0, f1=330.0, beat=5.5, seed=0, rise=False):
    """Chant de la Faille : trois partiels désaccordés qui battent et glissent (vers le grave, ou vers l'aigu si
    `rise`), bruité, voilé. La signature violette de Brèche."""
    r = np.random.default_rng(1500 + seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    k = t / dur
    f = (f1 + (f0 - f1) * k ** 0.7) if rise else (f1 + (f0 - f1) * np.exp(-k * 3.0))
    x = np.zeros(n, dtype="float32")
    for i, det in enumerate((1.0, 1.0 + beat / f0, 1.5 - beat / f0)):
        ph = 2 * np.pi * np.cumsum(f * det) / SR + r.random() * 6.28
        x += (np.sin(ph) / (1.0 + i * 0.8)).astype("float32")
    air = bp(r.standard_normal(n).astype("float32"), 1500, 6000) * 0.12
    env = (k ** 1.6) if rise else np.exp(-k * 2.2)
    return fade(((x * 0.6 + air) * env).astype("float32"), 0.01, dur * 0.25)


def grind(dur=0.4, lo=220.0, hi=1600.0, seed=0, rise=False):
    """Pierre qui frotte et se soulève : grondement granuleux (bruit brun en bande + grains de roche)."""
    r = np.random.default_rng(1700 + seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = np.cumsum(r.standard_normal(n)).astype("float32")
    x = bp(x - lp(x, 25), lo, hi)
    x = x / (np.abs(x).max() + 1e-9)
    grains = crackle(dur, 140, 40 + seed, decay=not rise)
    grains = bp(grains, 900, 4000) if len(grains) == n else grains
    env = (t / dur) ** 1.2 if rise else np.exp(-t / (dur * 0.45))
    return fade(((x * 0.8 + grains[:n] * 0.5) * env).astype("float32"), 0.004, dur * 0.25)


def stone_whoosh(dur=0.3, seed=0, lo=180.0, hi=950.0):
    """Souffle d'un rempart lancé : air déplacé par une masse, plus grave et plus large que celui d'une lame."""
    return flame_whoosh(dur, lo, hi, lo * 1.6, spin=0.0, seed=2000 + seed, early=0.6)


def breche_swing(v):
    """Rempart lancé (combo) : souffle grave de la masse qui part, petit chant de Faille qui la suit."""
    return finish(mix((gain(stone_whoosh(0.3, v, [190, 210, 175, 200][v], [900, 1050, 850, 980][v]), 0), 0.0),
                      (gain(rift_tone(0.32, [700, 760, 660, 720][v], 300, 6.0, v), -14), 0.03),
                      (gain(snap(30 + v, 2600), -20), 0.0)), -2.0)


def breche_impact(v):
    """Rempart qui touche : claquement de basalte, choc sourd, grave court, éclats de pierre, chant qui retombe."""
    return finish(mix((gain(snap(40 + v, [900, 1100, 800, 1000][v]), -5), 0.0),
                      (gain(thud(0.18, 40 + v), 0), 0.0),
                      (gain(crack(0.22, 50 + v), -6), 0.004),
                      (gain(sub(120, 55, 0.16), -13), 0.0),
                      (gain(rift_tone(0.3, 620, 260, 7.0, 10 + v), -13), 0.02)), -1.0, 0.06)


def breche_finisher(v):
    """Les deux remparts convergent (finisher) : deux souffles qui se rejoignent, le chant de la Faille monte."""
    a = stone_whoosh(0.34, 60 + v, 170, 850)
    b = stone_whoosh(0.34, 70 + v, 200, 1000)
    return finish(mix((gain(a, -1), 0.0), (gain(b, -2), 0.04),
                      (gain(rift_tone(0.36, 900, 420, 5.0, 20 + v, rise=True), -10), 0.0)), -1.5, 0.05)


def breche_quake(v):
    """Séisme de Faille (convergence, attaque en dash, chute) : la roche se fend, se soulève et retombe en éboulis."""
    dry = mix((gain(snap(80 + v, 900), -6), 0.0), (gain(thud(0.3, 80 + v), 0), 0.0),
              (gain(sub(130, 38, 0.5, 2.0), -14), 0.0), (gain(crack(0.45, 90 + v), -3), 0.01),
              (gain(grind(0.6, 200, 1400, 10 + v), -7), 0.02),
              (gain(crackle(0.8, 50, 300 + v), -14), 0.15),
              (gain(rift_tone(0.7, 520, 180, 4.0, 30 + v), -12), 0.03))
    return finish(court(dry, 0.18, 0.9), -1.0, 0.15)


def breche_thrust(v):
    """Poussée des remparts (coup chargé) : l'air est aspiré, puis la masse part et la pierre se soulève devant."""
    suck = rev(stone_whoosh(0.26, 100 + v, 220, 1100))
    t0 = len(suck) / SR - 0.02
    dry = mix((gain(fade(suck, 0.08, 0.01), -7), 0.0), (gain(snap(110 + v, 1000), -6), t0),
              (gain(thud(0.24, 110 + v), 0), t0), (gain(sub(140, 45, 0.3), -11), t0),
              (gain(crack(0.4, 120 + v), -5), t0 + 0.04), (gain(grind(0.45, 220, 1500, 20 + v), -8), t0 + 0.03),
              (gain(rift_tone(0.5, 700, 240, 5.0, 40 + v), -12), t0))
    return finish(court(dry, 0.14, 0.7), -1.0, 0.1)


def breche_guard(v):
    """Garde : les blocs se dressent devant elle (grondement qui monte, choc net), voile de Faille."""
    dry = mix((gain(grind(0.22, 240, 1600, 50 + v, rise=True), -2), 0.0), (gain(snap(140 + v, 1100), -8), 0.2),
              (gain(thud(0.16, 140 + v), -2), 0.2), (gain(crack(0.2, 150 + v), -9), 0.21),
              (gain(rift_tone(0.45, 500, 760, 6.5, 50 + v, rise=False), -11), 0.18))
    return finish(court(dry, 0.1, 0.6), -1.5, 0.08)


def breche_dash(v):
    """Bélier (dash) : la masse fonce (souffle grave court), la pierre est arrachée sous ses pas."""
    return finish(mix((gain(stone_whoosh(0.24, 160 + v, [220, 240, 200][v], [1200, 1300, 1100][v]), 0), 0.0),
                      (gain(crack(0.18, 170 + v), -10), 0.0), (gain(snap(170 + v, 1500), -14), 0.0)), -2.5)


def breche_ult_windup(_v):
    """Citadelle de Faille, préparation : la Faille s'ouvre en chantant, la pierre se détache et gronde en montant."""
    return finish(mix((gain(rift_tone(0.5, 260, 900, 4.0, 60, rise=True), -2), 0.0),
                      (gain(grind(0.5, 200, 1300, 70, rise=True), -6), 0.0),
                      (gain(shimmer(0.48, 1400, 6000, rise=True), -16), 0.0)), -3.0, 0.02)


def breche_ult_release(v):
    """Citadelle de Faille, déclenchement : la terre se soulève en vague, éboulis, grand chant de Faille."""
    layers = [(gain(snap(200 + v, 800), -5), 0.0), (gain(thud(0.4, 200 + v), 0), 0.0),
              (gain(sub(140, 30, 0.9, 2.4), -12), 0.0), (gain(crack(0.7, 210 + v), -3), 0.01),
              (gain(rift_tone(1.1, 600, 150, 3.5, 70 + v), -8), 0.02)]
    for i in range(4):   # la vague de pierre qui s'éloigne : grondements décalés
        layers.append((gain(grind(0.5, 190 + i * 20, 1300 - i * 120, 80 + i + v * 5), -6 - i * 1.5), 0.05 + i * 0.1))
    layers.append((gain(crackle(1.2, 45, 400 + v), -14), 0.2))
    return finish(court(mix(*layers), 0.22, 1.1), -1.0, 0.25)


RECIPES = {
    "fantassin_swing": (fantassin_swing, 4),
    "fantassin_spin": (fantassin_spin, 2),
    "fantassin_blade_throw": (fantassin_blade_throw, 2),
    "fantassin_blade_catch": (fantassin_blade_catch, 2),
    "fantassin_dash": (fantassin_dash, 3),
    "fantassin_impact": (fantassin_impact, 4),
    "fantassin_finisher": (fantassin_finisher, 3),
    "fantassin_thrust": (fantassin_thrust, 2),
    "fantassin_plunge": (fantassin_plunge, 2),
    "fantassin_ult_windup": (fantassin_ult_windup, 1),
    "fantassin_ult_release": (fantassin_ult_release, 2),
    "crit": (crit, 3),
    "severe_swing": (severe_swing, 4),
    "severe_impact": (severe_impact, 4),
    "severe_finisher": (severe_finisher, 3),
    "severe_thrust": (severe_thrust, 2),
    "severe_plunge": (severe_plunge, 2),
    "severe_ult_windup": (severe_ult_windup, 1),
    "severe_ult_release": (severe_ult_release, 2),
    "breche_swing": (breche_swing, 4),
    "breche_impact": (breche_impact, 4),
    "breche_finisher": (breche_finisher, 3),
    "breche_quake": (breche_quake, 3),
    "breche_thrust": (breche_thrust, 2),
    "breche_guard": (breche_guard, 2),
    "breche_dash": (breche_dash, 3),
    "breche_ult_windup": (breche_ult_windup, 1),
    "breche_ult_release": (breche_ult_release, 2),
}
## Recettes en synthèse seule : elles se montent sans --bank.
SYNTH_ONLY = {k for k in RECIPES if k.startswith(("severe_", "breche_"))}


def main():
    global _zip
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", default="", help="archive WAV de l'Oculus Audio Pack 01 (inutile pour les recettes en synthèse seule)")
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    if args.bank:
        _zip = zipfile.ZipFile(os.path.expanduser(args.bank))
        for n in _zip.namelist():
            _names[os.path.basename(n)] = n
    only = [s for s in args.only.split(",") if s]
    for event, (fn, count) in RECIPES.items():
        if only and event not in only:
            continue
        if _zip is None and event not in SYNTH_ONLY:
            print("%-28s sauté : il faut --bank" % event)
            continue
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(OUT, name), x, SR, subtype="PCM_16")
            print("%-28s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()

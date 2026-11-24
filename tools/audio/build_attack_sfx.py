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


RECIPES = {
    "fantassin_swing": (fantassin_swing, 4),
    "fantassin_spin": (fantassin_spin, 2),
    "fantassin_impact": (fantassin_impact, 4),
    "fantassin_finisher": (fantassin_finisher, 3),
    "fantassin_thrust": (fantassin_thrust, 2),
    "fantassin_plunge": (fantassin_plunge, 2),
    "fantassin_ult_windup": (fantassin_ult_windup, 1),
    "fantassin_ult_release": (fantassin_ult_release, 2),
    "crit": (crit, 3),
}


def main():
    global _zip
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", required=True, help="archive WAV de l'Oculus Audio Pack 01")
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    _zip = zipfile.ZipFile(os.path.expanduser(args.bank))
    for n in _zip.namelist():
        _names[os.path.basename(n)] = n
    only = [s for s in args.only.split(",") if s]
    for event, (fn, count) in RECIPES.items():
        if only and event not in only:
            continue
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(OUT, name), x, SR, subtype="PCM_16")
            print("%-28s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()

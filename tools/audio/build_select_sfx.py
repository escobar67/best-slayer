"""Monte les sons de l'écran de sélection des héros à partir d'ENREGISTREMENTS RÉELS (2026-11-25).

Demande de Juan David : de petits sons au survol d'un héros (comme le choix de champion de League of Legends), un son
plus imposant au verrouillage du héros, et un survol de compétence différent et encore plus discret. Même règle que les
sons d'attaque : AUCUN son fabriqué (deux versions synthétiques ont déjà été refusées) ; chaque couche est une prise
réelle, seulement découpée, transposée, filtrée, superposée, retournée et placée dans une réverbération de pierre.

- `hero_hover_1..3` : une note de carillon éolien (trois notes distinctes de la même prise) sur un souffle de bambou
  très léger. Court, aérien, cristallin.
- `skill_hover_1..2` : l'attaque d'une petite cloche à main, transposée vers l'aigu, très brève et plus discrète.
- `hero_lock_1` : crescendo de carillon retourné, puis gong très bas, boum grave et peau de tom, et une traîne de
  carillon. Environ 2,5 s : le son « imposant » du choix.

Sources (CC0 / domaine public ; fichiers bruts hors dépôt) : BigSoundBank de Joseph Sardin (bigsoundbank.com), lu depuis
le miroir github.com/mydevspace2/free-sfx-download (`sounds/`, SOURCES.md liste chaque original) : Chimes « butterfly »
#2 (2088), Chimes « Dream » #1 (2079), Bell #3 (2115), Gong strong #1 (1483), boum grave et tom grave du même miroir ;
« Swish - bamboo stick weapon swhoshes » de qubodup (OpenGameArt, CC0).

    git clone --depth 1 https://github.com/mydevspace2/free-sfx-download.git ~/banques/free-sfx-download
    python3 tools/audio/build_select_sfx.py --bsb ~/banques/free-sfx-download/sounds
    python3 tools/audio/check_attack_sfx.py hero_      # contrôle au spectre (on ne peut pas écouter depuis le cloud)

Sortie : assets/audio/sfx/{hero_hover_N,skill_hover_N,hero_lock_1}.wav (mono 48 kHz 16 bits). Déterministe.
Dépendances : numpy, scipy.
"""
import argparse
import os

import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
OUT = os.path.join(os.path.dirname(__file__), "..", "..", "assets", "audio", "sfx")
BSB = ""


def load(rel):
    """Prise réelle en mono, flottants entre -1 et 1."""
    sr, x = wavfile.read(os.path.join(BSB, rel + ".wav"))
    x = x.astype(np.float64)
    if x.ndim > 1:
        x = x.mean(axis=1)
    x /= max(np.abs(x).max(), 1e-9)
    if sr != SR:
        x = signal.resample_poly(x, SR, sr)
    return x


def cut(x, start, dur):
    a = int(start * SR)
    return x[a:a + int(dur * SR)].copy()


def pitch(x, semitones):
    """Transposition façon échantillonneur (la durée change avec la hauteur)."""
    f = 2.0 ** (semitones / 12.0)
    n = max(int(len(x) / f), 8)
    return signal.resample(x, n)


def band(x, lo=None, hi=None, order=4):
    if lo:
        x = signal.sosfilt(signal.butter(order, lo, "highpass", fs=SR, output="sos"), x)
    if hi:
        x = signal.sosfilt(signal.butter(order, hi, "lowpass", fs=SR, output="sos"), x)
    return x


def fades(x, fin=0.004, fout=0.1):
    x = x.copy()
    a, b = min(int(fin * SR), len(x) // 2), min(int(fout * SR), len(x) // 2)
    if a > 0:
        x[:a] *= np.linspace(0.0, 1.0, a) ** 1.5
    if b > 0:
        x[-b:] *= np.linspace(1.0, 0.0, b) ** 2.0
    return x


def gain(x, db):
    return x * 10.0 ** (db / 20.0)


def mix(parts, length):
    """parts : liste de (signal, instant en secondes)."""
    out = np.zeros(int(length * SR))
    for x, t in parts:
        a = int(t * SR)
        n = min(len(x), len(out) - a)
        if n > 0:
            out[a:a + n] += x[:n]
    return out


def stone_room(x, wet=0.16, tail=0.9, seed=7):
    """Petite réverbération de cour de pierre : réponse en bruit filtré qui décroît (traitement, pas une source)."""
    rng = np.random.default_rng(seed)
    n = int(tail * SR)
    t = np.arange(n) / SR
    ir = rng.standard_normal(n) * np.exp(-t / 0.22)
    ir = band(ir, 180.0, 5200.0)
    ir /= np.abs(ir).max()
    ir[:int(0.012 * SR)] *= np.linspace(0, 1, int(0.012 * SR))
    wet_sig = signal.fftconvolve(x, ir)[:len(x)]
    wet_sig *= np.abs(x).max() / max(np.abs(wet_sig).max(), 1e-9)
    return x * (1.0 - wet * 0.5) + wet_sig * wet


def finish(x, peak_db=-1.0, fout=0.08):
    x = x - np.mean(x)
    x = fades(x, 0.002, fout)
    x = x / max(np.abs(x).max(), 1e-9) * 10.0 ** (peak_db / 20.0)
    return (np.clip(x, -1.0, 1.0) * 32767.0).astype(np.int16)


def save(name, x):
    os.makedirs(OUT, exist_ok=True)
    wavfile.write(os.path.join(OUT, name + ".wav"), SR, x)
    print("OK", name, round(len(x) / SR, 2), "s")


def air():
    """Souffle de bambou très léger sous la note : la matière du survol."""
    x = band(cut(load("whooshes-transitions/bamboo-swoosh-light"), 0.0, 0.2), 600.0, 4200.0)
    return fades(x, 0.03, 0.12)


def hero_hover():
    chime = load("notifications-alerts/wind-chime-sparkle")
    for i, (onset, st) in enumerate([(0.70, 2.0), (1.09, 3.0), (1.29, 1.0)], start=1):
        note = band(pitch(cut(chime, onset - 0.004, 0.42), st), 500.0, 11000.0)
        note = fades(note, 0.003, 0.3)
        x = mix([(gain(air(), -15.0), 0.0), (note, 0.025)], 0.5)
        save("hero_hover_%d" % i, finish(stone_room(x, 0.1, 0.5, 11 + i), -3.0, 0.18))


def skill_hover():
    bell = load("notifications-alerts/small-hand-bell")
    for i, (onset, st) in enumerate([(0.02, 7.0), (0.10, 9.0)], start=1):
        tick = band(pitch(cut(bell, onset - 0.002, 0.2), st), 1200.0, 12000.0)
        tick = fades(tick, 0.002, 0.14)
        save("skill_hover_%d" % i, finish(stone_room(tick, 0.08, 0.4, 21 + i), -4.0, 0.12))


def hero_lock():
    dream = load("notifications-alerts/magic-chime-sparkle")
    gong = load("impacts-hits/gong-strike")
    boom = load("booms-explosions/deep-bass-boom")
    tom = load("impacts-hits/deep-tom-drum-hit")
    t_hit = 0.55
    # crescendo : un carillon retourné qui monte vers le coup
    swell = band(pitch(cut(dream, 0.3, 0.9)[::-1], -2.0), 400.0, 9000.0)
    swell = swell[-int(t_hit * SR):]
    swell = swell * np.linspace(0.0, 1.0, len(swell)) ** 2.2
    hit = band(pitch(cut(gong, 0.0, 2.4), -7.0), 70.0, 6500.0)
    low = band(pitch(cut(boom, 0.04, 1.3), -3.0), 25.0, 240.0)
    skin = band(pitch(cut(tom, 0.0, 0.7), -5.0), 40.0, 900.0)
    tail = band(cut(dream, 0.36, 1.5), 1500.0, 11000.0)
    x = mix([(gain(swell, -9.0), 0.0), (gain(hit, -4.0), t_hit), (gain(low, 0.0), t_hit),
             (gain(skin, -7.0), t_hit), (gain(tail, -11.0), t_hit + 0.05)], t_hit + 2.5)
    save("hero_lock_1", finish(stone_room(x, 0.2, 1.1, 31), -1.0, 0.5))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--bsb", required=True, help="dossier sounds/ du miroir free-sfx-download")
    ap.add_argument("--only", default="", help="hero_hover, skill_hover ou hero_lock")
    args = ap.parse_args()
    BSB = args.bsb
    for name, fn in (("hero_hover", hero_hover), ("skill_hover", skill_hover), ("hero_lock", hero_lock)):
        if not args.only or args.only == name:
            fn()

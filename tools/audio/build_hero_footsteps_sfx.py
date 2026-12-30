"""Monte les pas des héros (2026-12-30, idée tirée des réels de Juan David : « on doit entendre courir le héros »).

Un pas = trois couches : la SEMELLE (prise de pas réelle sur la pierre), le POIDS (grave court) et l'ÉQUIPEMENT (armure du
Fantassin, plaques de Brèche, semelle souple de Demain-9). Sur une plaque de métal du sol ou un îlot d'acier, la semelle
est plus claire et la tôle répond. Plusieurs prises par son : le même pas ne revient jamais deux fois de suite.
Sévère lévite : elle n'a pas de pas.

Sources (OpenGameArt, CC0, crédits dans assets/audio/CREDITS.md), jamais versionnées brutes :
  --pierre  dossier de « Fantozzi's Footsteps (Grass/Sand & Stone) »   (Fantozzi-Stone{L,R}{1,2,3}.flac)
  --armure  dossier de « Metal footsteps on concrete » de thimras      (metal_steps_01..25.wav)
  --tole    dossier de « 100 CC0 metal and wood SFX » de rubberduck    (metal_sheet_*.ogg, metal_hit_*.ogg)

    python3 -I tools/audio/build_hero_footsteps_sfx.py --pierre D1 --armure D2 --tole D3

Sortie : assets/audio/sfx/pas_<héros>_{pierre,metal,reception}_<n>.wav (mono 48 kHz 16 bits). Déterministe.
"""
import argparse, os, sys
import numpy as np
import soundfile as sf
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, gain, norm, hp, lp, pitch, mix, court, finish  # noqa: E402

ARGS = None
STONE = ["L1", "R1", "L2", "R2", "R3"]   # L3 écartée : un second contact tardif sonne comme un pas double
TRIM = {"R3": 0.078}   # un second contact aussi fort que le premier : on ne garde que le premier (s)
# Prises d'armure les plus nettes (attaque franche, pas de bruit de fond)
ARMOR = [3, 7, 9, 10, 11, 19, 23, 24]
# Tôles qui résonnent (fondamentale 200 à 1 100 Hz), jamais les claquements secs au-dessus de 5 kHz
SHEET = ["metal_sheet_01", "metal_hit_03", "metal_sheet_02", "metal_sheet_05"]

# Caractère de chaque héros : hauteur de la semelle (demi-tons), passe-bas (Hz), poids (Hz, dB), équipement (dB), semelle sous la tôle (dB)
HEROES = {
    "fantassin": {"semis": -1.5, "lp": 7000, "sub": 95, "sub_db": -9, "gear_db": -11, "gear_semis": 0, "plate_db": -7, "len": 0.26},
    "breche": {"semis": -5.0, "lp": 5200, "sub": 68, "sub_db": -4, "gear_db": -8, "gear_semis": -5, "plate_db": -5, "len": 0.34},
    "demain_9": {"semis": 1.5, "lp": 5600, "sub": 130, "sub_db": -16, "gear_db": None, "gear_semis": 0, "plate_db": -4, "len": 0.2},
}


def load(path):
    x, sr = sf.read(path, dtype="float32", always_2d=True)
    x = x.mean(axis=1)
    if sr != SR:
        x = signal.resample_poly(x, SR // np.gcd(SR, sr), sr // np.gcd(SR, sr)).astype("float32")
    # Départ calé sur l'attaque : le son doit tomber sur l'image où le pied touche
    a = np.argmax(np.abs(x) > np.abs(x).max() * 0.12)
    return x[max(0, a - int(0.002 * SR)):].copy()


def head(x, length, fout):
    return fade(x[: int(length * SR)].copy(), 0.0008, fout)


def thump(hz, dur=0.09):
    t = np.arange(int(dur * SR)) / SR
    f = hz * (0.62 + 0.38 * np.exp(-t / 0.018))
    return (np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / (dur * 0.3))).astype("float32")


def level(x, rms_db=-20.0, win=0.06):
    """Même force ressentie d'une prise à l'autre : moyenne quadratique des 60 premières ms, crête limitée en douceur."""
    n = int(win * SR)
    r = np.sqrt(np.mean(x[:n] ** 2)) + 1e-9
    x = x * (10 ** (rms_db / 20) / r)
    return (np.tanh(x * 1.1) / 1.1).astype("float32")


def sole(h, i, extra=0.0):
    name = STONE[i % len(STONE)]
    x = norm(load(os.path.join(ARGS.pierre, "Fantozzi-Stone%s.flac" % name)), -3)
    if name in TRIM:
        x = head(x, TRIM[name], 0.018)
    x = pitch(x, h["semis"] + extra)
    return lp(hp(x, 70), h["lp"])


def gear(h, i):
    x = norm(load(os.path.join(ARGS.armure, "metal_steps_%02d.wav" % ARMOR[i % len(ARMOR)])), -3)
    return lp(hp(pitch(x, h["gear_semis"]), 350), 8500)


def plate(h, i):
    x = norm(load(os.path.join(ARGS.tole, SHEET[i % len(SHEET)] + ".ogg")), -3)
    x = pitch(x, h["semis"] * 0.7)
    return level(lp(hp(x, 170), 6500), -20.0, 0.12)


def step(hero, i, surface):
    h = HEROES[hero]
    layers = [(head(sole(h, i), h["len"], 0.06), 0.0), (gain(thump(h["sub"]), h["sub_db"]), 0.0)]
    if h["gear_db"] is not None:
        # L'armure suit le pied d'un souffle : les plaques retombent après le talon
        layers.append((gain(head(gear(h, i * 3 + 1), 0.16, 0.05), h["gear_db"]), 0.012))
    if surface == "metal":
        layers[0] = (gain(level(hp(layers[0][0], 180)), h["plate_db"]), 0.0)
        layers.append((head(plate(h, i), h["len"] + 0.18, 0.2), 0.0))
    x = level(mix(*layers))
    return finish_keep(court(x, 0.07 if surface == "pierre" else 0.1, 0.5))


def landing(hero, i):
    """Réception d'un saut : les deux pieds à quelques millisecondes, plus de poids, un peu de gravier."""
    h = HEROES[hero]
    a = head(sole(h, i * 2, -2.0), h["len"] + 0.08, 0.1)
    b = head(sole(h, i * 2 + 1, -3.0), h["len"] + 0.08, 0.1)
    layers = [(a, 0.0), (gain(b, -2), 0.021), (gain(thump(h["sub"] * 0.8, 0.16), h["sub_db"] + 5), 0.0)]
    if h["gear_db"] is not None:
        layers.append((gain(head(gear(h, i * 2), 0.2, 0.08), h["gear_db"] + 3), 0.01))
        layers.append((gain(head(gear(h, i * 2 + 5), 0.2, 0.08), h["gear_db"] - 1), 0.055))
    return finish_keep(court(level(mix(*layers), -17.0), 0.1, 0.6))


def finish_keep(x):
    """Comme `finish`, sans renormaliser : la force relative des prises est déjà réglée par `level`."""
    peak = 20 * np.log10(np.abs(x).max() + 1e-9)
    return finish(x, min(peak, -1.0))


def main():
    global ARGS
    p = argparse.ArgumentParser()
    p.add_argument("--pierre", required=True)
    p.add_argument("--armure", required=True)
    p.add_argument("--tole", required=True)
    ARGS = p.parse_args()
    for hero in HEROES:
        takes = {"pierre": 5, "metal": 4, "reception": 3}
        for kind, n in takes.items():
            for i in range(n):
                x = landing(hero, i) if kind == "reception" else step(hero, i, kind)
                path = os.path.join(OUT, "pas_%s_%s_%d.wav" % (hero, kind, i + 1))
                sf.write(path, x, SR, subtype="PCM_16")
                X = np.abs(np.fft.rfft(x)) ** 2
                fr = np.fft.rfftfreq(len(x), 1 / SR)
                print("%-34s %.2f s crête %.1f dB, centre %4.0f Hz" % (os.path.basename(path), len(x) / SR,
                    20 * np.log10(np.abs(x).max()), (X * fr).sum() / X.sum()))


if __name__ == "__main__":
    main()

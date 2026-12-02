"""Monte les sons de PRÉPARATION propres à chaque ennemi (2026-12-02) à partir d'ENREGISTREMENTS RÉELS.

GDD Sons & musique R6 et CA-06 : « chaque attaque a un son de préparation distinct (aucun fichier partagé entre deux
types) » ; § Ressenti : « les télégraphes aigus et distincts (l'alerte) ». Jusqu'ici le Faucheur, le Tireur et le Tank
jouaient tous `telegraph_1.wav`. Chaque son reprend la SILHOUETTE et le GESTE de son ennemi, pour qu'on sache à
l'oreille qui va frapper, même hors champ :

- Faucheur (pointu, lame, fente rapide) : une lame qu'on tire du fourreau et qui siffle, finie par un tintement d'acier
  aigu — « shhhing ». Le plus court et le plus aigu des trois (préparation de 0,55 s).
  Les temps forts (tintement, aspiration, verrou) tombent avant la PLUS COURTE préparation possible du type (0,4 s pour le
  Faucheur et le Tireur, ~0,58 s pour le Tank : `prep_time`, gigue ±15 %, élite « rapide » ×0,85, plancher 0,4 s).
- Tireur (rond, un orifice, crachat acide) : une gorge qui se remplit — gargouillis transposé vers l'aigu, bulles, puis
  une ventouse retournée qui « aspire » juste avant le tir. Mouillé, médium, sans métal.
- Tank (large, carré, bouclier, coup de masse) : l'acier qui se tend — grincement lourd de porte transposé vers le grave
  (le bouclier qu'on lève), deux claquements de culasse transposés (le verrou), un grondement de fond. Le plus grave et
  le plus long (préparation de 0,8 s), avec assez d'aigu dans les claquements pour rester une alerte.
  (Le Pétard garde son bip de mèche `fuse_beep`, déjà propre à lui.)

Même règle que les sons des héros (GDD feedback-et-juice R-A9) : AUCUN son fabriqué, pas d'oscillateur ni de bruit
généré. Chaque couche est une prise réelle, seulement découpée, transposée, filtrée, retournée et superposée, puis placée
dans la réverbération de cour de pierre commune (`court`).

Sources : BigSoundBank de Joseph Sardin, CC0 / domaine public (bigsoundbank.com), lues depuis le miroir
github.com/mydevspace2/free-sfx-download (dossier `sounds/`, SOURCES.md liste chaque original) :
  guns-weapons/sword-unsheathe (#0129), guns-weapons/knife-sharpen-scrape (#0327),
  horror-suspense/knife-blade-vibrate (#2574), human-reactions/gargle (#1652), nature-weather/water-bubbles (#0150),
  pops/suction-cup-release (#1262), pops/juice-bottle-open-hiss (#0012), horror-suspense/creepy-door-creak (#3205),
  horror-suspense/creaking-door-slow (#0306), guns-weapons/pistol-slide-rack (#1984), guns-weapons/gun-hammer-cock
  (#1992), human-reactions/stomach-growl-hungry (#1280).

    git clone --depth 1 --filter=blob:none --sparse https://github.com/mydevspace2/free-sfx-download.git
    python3 tools/audio/build_telegraph_sfx.py --bsb free-sfx-download/sounds
    python3 tools/audio/build_telegraph_sfx.py --bsb … --only telegraph_tank

Sortie : assets/audio/sfx/telegraph_<ennemi>_N.wav (mono 48 kHz 16 bits). Déterministe. Dépendances : numpy, scipy,
soundfile.
"""
import argparse, os, sys
import numpy as np
import soundfile as sf
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, hp, lp, pitch, rev, mix, court  # noqa: E402

_bsb_dir = ""
_bsb_cache = {}


def bsb(rel):
    """Une prise de BigSoundBank (chemin sous `sounds/`, sans extension), en mono 48 kHz."""
    if rel not in _bsb_cache:
        data, sr = sf.read(os.path.join(_bsb_dir, rel + ".wav"), dtype="float32", always_2d=True)
        x = data.mean(axis=1)
        if sr != SR:
            x = signal.resample_poly(x, SR, sr).astype("float32")
        _bsb_cache[rel] = x
    return _bsb_cache[rel].copy()


def part(x, start, dur, fin=0.004, fout=0.04):
    """Extrait [start, start + dur] avec fondus (un extrait coupé net claque)."""
    a = int(start * SR)
    return fade(x[a:a + int(dur * SR)], fin, fout)


def level(x, db=-14.0, window=0.05):
    """Ramène une couche à un niveau ressenti commun : sa tranche de `window` s la plus forte à `db` dB efficaces."""
    n = min(int(window * SR), len(x))
    c = np.cumsum(np.concatenate(([0.0], x.astype("float64") ** 2)))
    top = ((c[n:] - c[:-n]) / n).max()
    return x if top < 1e-12 else (x * (10 ** (db / 20) / np.sqrt(top))).astype("float32")


def swell(x, power=1.5):
    """Enveloppe montante (la menace qui approche) : de 0,25 à 1 sur toute la couche."""
    t = np.linspace(0.0, 1.0, len(x), dtype="float32")
    return x * (0.25 + 0.75 * t ** power)


def dose(x, rms_db=-15.0, ceiling=0.89):
    """Niveau commun des trois préparations : la tranche de 300 ms la plus forte (le CORPS du son, pas un seul clic) à
    `rms_db` dB efficaces — l'ancien `telegraph_1` mesure -13,9 dB sur 300 ms —, puis un limiteur doux arrondit les
    transitoires (claquements, tintement) sous `ceiling`. Mesurer sur 50 ms rendait le Faucheur, continu, bien plus
    fort que le Tireur et le Tank, dont la tranche la plus forte était un clic (relecture audio du 2026-12-02)."""
    y = level(x, rms_db, 0.3)
    genou = 0.5 * ceiling
    a = np.abs(y)
    over = a > genou
    y[over] = np.sign(y[over]) * (genou + (ceiling - genou) * np.tanh((a[over] - genou) / (ceiling - genou)))
    return y


def cap(x, length):
    """Coupe à `length` s avec un fondu de sortie court : la préparation ne doit pas déborder sur le coup."""
    return fade(x[: int(length * SR)], 0.0, 0.05)


# --- Faucheur : la lame qui sort ------------------------------------------------------------------------------

def telegraph_faucheur(v):
    st = (-1.0, 1.0)[v]
    draw = swell(level(hp(pitch(part(bsb("guns-weapons/sword-unsheathe"), 0.12, 0.42), st), 700), -12.0), 1.2)
    scrape = level(hp(pitch(part(bsb("guns-weapons/knife-sharpen-scrape"), 0.10, 0.22), st + 2.0), 1500), -18.0)
    ting = level(hp(pitch(part(bsb("horror-suspense/knife-blade-vibrate"), 0.14, 0.30, 0.002, 0.12), st), 3000), -13.0)
    dry = mix((rev(scrape) if v == 0 else scrape, 0.0), (draw, 0.04), (ting, 0.28 if v == 0 else 0.25))
    return dose(fade(cap(lp(court(dry, 0.14, 0.7), 7000), 0.52), 0.001, 0.05))


# --- Tireur : la gorge qui se remplit --------------------------------------------------------------------------

def telegraph_tireur(v):
    st = (2.0, 4.0)[v]
    gorge = swell(level(lp(hp(pitch(part(bsb("human-reactions/gargle"), (0.55, 1.35)[v], 0.62), st), 260), 5000), -15.0))
    bulles = level(hp(pitch(part(bsb("nature-weather/water-bubbles"), (1.45, 2.10)[v], 0.30), st - 2.0), 500), -22.0)
    aspire = level(hp(pitch(rev(part(bsb("pops/suction-cup-release"), 0.0, 0.16, 0.002, 0.02)), 3.0), 300), -16.0)
    souffle = level(hp(rev(part(bsb("pops/juice-bottle-open-hiss"), 0.0, 0.12, 0.002, 0.03)), 1200), -24.0)
    dry = mix((gorge, 0.0), (bulles, 0.10), (souffle, 0.26), (aspire, 0.44 - len(aspire) / SR))
    return dose(fade(cap(court(dry, 0.12, 0.6), 0.52), 0.001, 0.04))


# --- Tank : l'acier qui se tend --------------------------------------------------------------------------------

def telegraph_tank(v):
    st = (-4.0, -6.0)[v]
    tension = swell(level(lp(hp(pitch(part(bsb("horror-suspense/creepy-door-creak"), (0.10, 1.60)[v], 0.62), st), 120),
                                 2600), -10.0), 1.3)
    grince = level(lp(hp(pitch(part(bsb("horror-suspense/creaking-door-slow"), (0.5, 2.5)[v], 0.55), -7.0), 900), 4000),
                   -30.0)
    fond = level(lp(pitch(part(bsb("human-reactions/stomach-growl-hungry"), 0.38, 0.55), -12.0), 260), -19.0)
    clac = level(hp(pitch(part(bsb("guns-weapons/pistol-slide-rack"), 0.0, 0.16, 0.001, 0.04), -7.0), 250), -16.0)
    verrou = level(hp(pitch(part(bsb("guns-weapons/gun-hammer-cock"), 0.0, 0.12, 0.001, 0.03), -5.0), 400), -15.0)
    dry = mix((clac, 0.0), (tension, 0.05), (grince, 0.12), (fond, 0.10), (verrou, 0.50 if v == 0 else 0.47))
    return dose(fade(cap(court(dry, 0.18, 0.9), 0.74), 0.001, 0.06))


RECIPES = {
    "telegraph_faucheur": (telegraph_faucheur, 2),
    "telegraph_tireur": (telegraph_tireur, 2),
    "telegraph_tank": (telegraph_tank, 2),
}


def main():
    global _bsb_dir
    ap = argparse.ArgumentParser()
    ap.add_argument("--bsb", required=True, help="dossier `sounds/` du miroir BigSoundBank (github.com/mydevspace2/free-sfx-download)")
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=OUT, help="dossier de sortie (par défaut assets/audio/sfx)")
    args = ap.parse_args()
    _bsb_dir = os.path.expanduser(args.bsb)
    only = [s for s in args.only.split(",") if s]
    for event, (fn, count) in RECIPES.items():
        if only and event not in only:
            continue
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(args.out, name), x, SR, subtype="PCM_16")
            print("%-24s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()

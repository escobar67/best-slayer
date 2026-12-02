"""Monte les sons des PORTES DE VAGUE (2026-12-02) à partir d'ENREGISTREMENTS RÉELS.

GDD Vagues & apparitions R9b et § Visual/Audio Requirements (« Son d'annonce : à faire ») ; GDD Sons & musique R2 et R5 :
l'annonce d'une porte est un avertissement (P1) spatialisé, qui reste audible hors champ et indique la direction.
Deux temps, comme la porte à l'écran (`src/vfx/wave_gate_marker.gd`) :

- `gate_announce` — la porte se dresse pendant la pause qui précède la vague : deux coups de tambour de guerre très
  graves (« boum… boum »), la pierre de l'arche qui frotte en se mettant en place, et un grondement du sol dessous.
  Volontairement sans cloche ni cuivre : `wave_start` (cloche + cuivre sombre) et `stage_start` (gong) gardent les leurs.
  Le premier coup de tambour est le temps fort, à 0 s : on entend d'où vient la porte dès qu'elle apparaît.
- `gate_open` — la vague commence et la porte s'ouvre : une herse de métal qui grince puis claque, un coup sourd
  dans le sol, et l'air qui s'engouffre vers l'arène. Plus court, il se superpose à `wave_start`.

Différent du Tank (`telegraph_tank` : grincement de porte en bois, déclics de culasse, 0,74 s) : ici ni bois ni
déclic, du tambour et de la pierre pour l'annonce, du métal lourd pour l'ouverture, et deux fois plus long.

Même règle que les autres sons (GDD feedback-et-juice R-A9) : AUCUN son fabriqué. Chaque couche est une prise réelle,
seulement découpée, transposée, filtrée et superposée, puis placée dans la réverbération de cour de pierre commune.

Sources, toutes CC0 1.0, lues depuis le miroir github.com/mydevspace2/free-sfx-download (dossier `sounds/`,
SOURCES.md liste chaque original) :
  impacts-hits/deep-tom-drum-hit (BigSoundBank #2338, « Bass Tom #1 »),
  horror-suspense/tombstone-slide-open (BigSoundBank #0580, « Tombstone: Opening »),
  nature-weather/distant-thunder-rumble (BigSoundBank #3179, « Thunder #6 »),
  impacts-hits/metal-gate-slam (BigSoundBank #2359, « Metal Barrier: Closure #2 »),
  booms-explosions/sub-boom-short (Kenney, Sci-fi Sounds, lowFrequency_explosion_001),
  whooshes-transitions/mega-swoosh (qubodup, OpenGameArt « Wind, hit, time morph »).

    git clone --depth 1 --filter=blob:none --sparse https://github.com/mydevspace2/free-sfx-download.git
    cd free-sfx-download && git sparse-checkout set --no-cone /sounds/impacts-hits/ /sounds/horror-suspense/ \\
        /sounds/nature-weather/ /sounds/booms-explosions/ /sounds/whooshes-transitions/
    python3 tools/audio/build_gate_sfx.py --bsb free-sfx-download/sounds
    python3 tools/audio/build_gate_sfx.py --bsb … --only gate_open

Sortie : assets/audio/sfx/gate_<temps>_N.wav (mono 48 kHz 16 bits). Déterministe. Dépendances : numpy, scipy,
soundfile.
"""
import argparse, os, sys
import numpy as np
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, hp, lp, pitch, mix, court  # noqa: E402
from build_telegraph_sfx import part, level, swell, dose  # noqa: E402
import build_telegraph_sfx as _tg  # noqa: E402


def bsb(rel):
    return _tg.bsb(rel)


def cap(x, length, fout=0.25):
    """Coupe à `length` s avec un fondu de sortie (la traîne de la cour s'éteint, elle ne s'arrête pas net)."""
    return fade(x[: int(length * SR)], 0.0, fout)


# --- Annonce : la porte se dresse --------------------------------------------------------------------------------

def gate_announce(v):
    st = (-5.0, -6.0)[v]
    # Tambour de guerre : la frappe tient le temps fort à 0 s, la seconde (plus douce) à ~0,4 s
    # Peau gardée jusqu'à 4 kHz : le claquement de la frappe porte la direction (un pur grave ne se localise pas et
    # disparaît sur des haut-parleurs de portable ou de télévision).
    tom = lp(pitch(part(bsb("impacts-hits/deep-tom-drum-hit"), 0.0, 0.9, 0.001, 0.25), st), 4000)
    boum1 = level(tom, -7.0)
    boum2 = level(tom, -11.0)
    # Pierre de l'arche qui frotte en se mettant en place (montée, puis s'efface sous la traîne) : la couche médium,
    # celle qu'on entend partout et qui dit « pierre » plutôt que « tonnerre »
    pierre = swell(level(lp(hp(pitch(part(bsb("horror-suspense/tombstone-slide-open"), (0.35, 2.6)[v], 1.25, 0.08, 0.35),
                                     st + 2.0), 300), 5000), -8.0), 0.6)
    # Le sol qui gronde dessous
    sol = level(lp(pitch(part(bsb("nature-weather/distant-thunder-rumble"), (0.5, 2.2)[v], 1.5, 0.15, 0.6), -4.0), 240),
                -26.0)
    dry = mix((boum1, 0.0), (sol, 0.02), (pierre, 0.08), (boum2, (0.40, 0.44)[v]))
    return dose(cap(court(hp(dry, 35), 0.24, 1.1), 2.1))


# --- Ouverture : la herse se lève et la vague sort ---------------------------------------------------------------

def gate_open(v):
    st = (-3.0, -4.5)[v]
    # La source commence par 0,2 s de silence : le grincement part à 0,2 s, le claquement à 0,98 s
    herse = level(lp(hp(pitch(part(bsb("impacts-hits/metal-gate-slam"), 0.2, 1.35, 0.01, 0.3), st), 90), 5200), -13.0)
    claque_t = 0.78 * 2 ** (-st / 12)   # claquement (0,98 s dans la source) après transposition (ralentie)
    coup = level(lp(part(bsb("booms-explosions/sub-boom-short"), 0.0, 0.7, 0.001, 0.3), 900), -12.0)
    air = level(hp(pitch(part(bsb("whooshes-transitions/mega-swoosh"), 0.0, 0.52, 0.002, 0.15), -4.0), 140), -20.0)
    dry = mix((herse, 0.0), (coup, claque_t), (air, claque_t + 0.02))
    return dose(cap(court(hp(dry, 35), 0.2, 0.9), 1.9))


RECIPES = {
    "gate_announce": (gate_announce, 2),
    "gate_open": (gate_open, 2),
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bsb", required=True, help="dossier `sounds/` du miroir (github.com/mydevspace2/free-sfx-download)")
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=OUT, help="dossier de sortie (par défaut assets/audio/sfx)")
    args = ap.parse_args()
    _tg._bsb_dir = os.path.expanduser(args.bsb)
    only = [s for s in args.only.split(",") if s]
    for event, (fn, count) in RECIPES.items():
        if only and event not in only:
            continue
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(args.out, name), x, SR, subtype="PCM_16")
            print("%-20s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()

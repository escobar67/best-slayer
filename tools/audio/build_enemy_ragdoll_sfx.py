"""Monte la chute d'un petit ennemi en pantin (2026-12-30, enemy_ragdoll.gd) : la carcasse touche le sol.

Un poids grave et court, la tôle qui répond, puis deux ou trois pièces qui retombent. « leger » : Faucheur, Tireur,
Pétard, Fissureur ; « lourd » : Tank. Discret exprès (priorité 4) : il ponctue la mort, il ne la remplace pas.
Source (OpenGameArt, CC0, assets/audio/CREDITS.md), jamais versionnée brute :
  --tole    dossier de « 100 CC0 metal and wood SFX » de rubberduck    (metal_sheet_*.ogg, metal_hit_*.ogg)

    python3 -I tools/audio/build_enemy_ragdoll_sfx.py --tole D3

Sortie : assets/audio/sfx/pantin_chute_{leger,lourd}_<n>.wav (mono 48 kHz 16 bits). Déterministe.
"""
import argparse, os, sys
import numpy as np
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, gain, norm, hp, lp, pitch, mix, court  # noqa: E402
from build_hero_footsteps_sfx import load, head, thump, level, finish_keep  # noqa: E402

KINDS = {   # poids (Hz, s), tôle (demi-tons, passe-bas), pièces qui retombent (s, dB)
    "leger": {"sub": 85, "sub_s": 0.12, "semis": -4, "lp": 5200, "bits": [(0.09, -11), (0.17, -15)], "len": 0.34},
    "lourd": {"sub": 52, "sub_s": 0.2, "semis": -10, "lp": 3600, "bits": [(0.12, -8), (0.21, -11), (0.33, -15)], "len": 0.5},
}
PLATES = ["metal_sheet_01", "metal_hit_03", "metal_sheet_02", "metal_sheet_05"]


def fall(folder, kind, i):
    k = KINDS[kind]
    def plate(n, semis):
        x = norm(load(os.path.join(folder, PLATES[n % len(PLATES)] + ".ogg")), -3)
        return level(lp(hp(pitch(x, semis), 120), k["lp"]), -20.0, 0.12)
    layers = [(gain(thump(k["sub"], k["sub_s"]), -3), 0.0), (gain(head(plate(i, k["semis"]), k["len"], 0.2), -2), 0.0)]
    for j, (at, db) in enumerate(k["bits"]):
        # Chaque pièce retombe un peu plus haut et plus sec que le corps ; écart propre à la prise, jamais régulier
        layers.append((gain(head(plate(i + j + 1, k["semis"] + 4 + 2 * j), 0.16, 0.1), db), at * (1.0 + 0.13 * i)))
    return finish_keep(court(level(mix(*layers), -18.0), 0.12, 0.6))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--tole", required=True)
    a = p.parse_args()
    for kind in KINDS:
        for i in range(3):
            x = fall(a.tole, kind, i)
            path = os.path.join(OUT, "pantin_chute_%s_%d.wav" % (kind, i + 1))
            sf.write(path, x, SR, subtype="PCM_16")
            X = np.abs(np.fft.rfft(x)) ** 2
            fr = np.fft.rfftfreq(len(x), 1 / SR)
            print("%-28s %.2f s crête %.1f dB, centre %4.0f Hz" % (os.path.basename(path), len(x) / SR,
                20 * np.log10(np.abs(x).max()), (X * fr).sum() / X.sum()))


if __name__ == "__main__":
    main()

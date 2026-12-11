#!/usr/bin/env python3
"""Sons de la très grande Faille de l'Astrarique (apparition A2, 2026-12-11).

Montés à partir de sons déjà dans le projet (voir assets/audio/CREDITS.md) : `gate_open_1.wav`, `gate_announce_1.wav`,
`boss_arrival_rumble_1.wav`, `breche_impact_3.wav`, `boss_slam_1.wav`, plus un souffle et un infra-grave de synthèse.
Usage :
    python3 tools/audio/build_rift_sfx.py
Écrit `faille_fissure_1.wav` (l'espace craque), `faille_dechirure_1.wav` (la Faille s'ouvre en grand),
`faille_sortie_1.wav` (le boss la franchit) et `faille_fermeture_1.wav` (elle se résorbe).
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from build_door_sfx import OUT, SR, hall, load, lowpass, norm, pitch, place, write  # noqa: E402
from build_leap_sfx import noise, sub, sweep_lowpass  # noqa: E402


def reverse(x):
    return x[::-1].copy()


def main():
    s = lambda n: load(os.path.join(OUT, n))  # noqa: E731
    gate = s("gate_open_1.wav")
    drum = s("gate_announce_1.wav")
    rumble = s("boss_arrival_rumble_1.wav")
    crack = s("breche_impact_3.wav")
    slam = s("boss_slam_1.wav")

    # fissure : l'air se fend, craquement sec et grave, sifflement aigu qui s'étire
    buf = np.zeros(int(1.6 * SR))
    place(buf, norm(pitch(crack, 0.7)), 0.0, 1.0)
    place(buf, norm(lowpass(pitch(rumble, 0.8), 400)), 0.0, 0.6)
    hiss = sweep_lowpass(noise(1.2, 11), 6000, 1200) * np.exp(-np.arange(int(1.2 * SR)) / SR / 0.5)
    place(buf, norm(hiss), 0.02, 0.35)
    write("faille_fissure_1.wav", hall(buf, 0.45, 1.5))

    # déchirure : la Faille s'ouvre sur 1,6 s, matière qui se déchire (porte inversée + grave), infra-grave qui monte
    n = 1.8
    buf = np.zeros(int(2.8 * SR))
    tear = lowpass(pitch(gate, 0.55), 2400)
    place(buf, norm(reverse(tear[: int(1.2 * SR)])), 0.0, 0.6)
    place(buf, norm(pitch(gate, 0.6)), 0.6, 0.8)
    place(buf, norm(sub(n, 30, 60, 4.0) * np.linspace(0.2, 1, int(n * SR))), 0.0, 0.9)
    place(buf, norm(pitch(drum, 0.7)), 1.1, 0.5)
    roar = sweep_lowpass(noise(n, 12), 300, 3500) * np.linspace(0.1, 1, int(n * SR)) ** 1.5
    place(buf, norm(roar), 0.0, 0.45)
    write("faille_dechirure_1.wav", hall(buf, 0.5, 1.6))

    # sortie : souffle qui s'inverse, coup grave, éclat
    buf = np.zeros(int(2.4 * SR))
    place(buf, norm(reverse(lowpass(noise(0.5, 13), 2500) * np.exp(-np.arange(int(0.5 * SR)) / SR / 0.15))), 0.0, 0.5)
    place(buf, norm(pitch(slam, 0.7)), 0.45, 1.0)
    place(buf, norm(pitch(crack, 0.55)), 0.45, 0.7)
    place(buf, norm(sub(1.4, 50, 28, 0.5)), 0.45, 0.8)
    write("faille_sortie_1.wav", hall(buf, 0.5, 1.5))

    # fermeture : aspiration (souffle inversé qui monte) puis claquement sourd
    buf = np.zeros(int(1.8 * SR))
    suck = reverse(sweep_lowpass(noise(0.9, 14), 4000, 400) * np.exp(-np.arange(int(0.9 * SR)) / SR / 0.35))
    place(buf, norm(suck), 0.0, 0.7)
    place(buf, norm(lowpass(pitch(slam, 0.9), 500)), 0.88, 0.8)
    place(buf, norm(pitch(crack, 0.9)), 0.88, 0.4)
    write("faille_fermeture_1.wav", hall(buf, 0.4, 1.2))


if __name__ == "__main__":
    main()

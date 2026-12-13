#!/usr/bin/env python3
"""Sons de l'assemblage du Grand Recycleur (apparition R1, 2026-12-11).

Montés uniquement à partir de sons déjà dans le projet (CC0, voir assets/audio/CREDITS.md) : l'aimant
`bos_grand_recycleur_attack_magnet_1.wav`, la presse `bos_grand_recycleur_attack_press_1.wav`, les coups de porte
`porte_coup_1.wav` / `porte_coup_3.wav`, le choc `boss_slam_1.wav`, plus du bruit filtré (vapeur, souffle)
et un infra-grave de synthèse. Usage :
    python3 tools/audio/build_recycler_sfx.py
Écrit `recycleur_envol_1.wav` (les morceaux s'arrachent et volent, aimantés), `recycleur_emboite_1.wav` (un morceau
s'emboîte) et `recycleur_vapeur_1.wav` (jet de vapeur de l'assemblage).
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from build_door_sfx import OUT, SR, hall, load, lowpass, norm, pitch, place, write  # noqa: E402
from build_leap_sfx import noise, sub, sweep_lowpass  # noqa: E402


def highpass(x, hz):
    return x - lowpass(x, hz)


def main():
    s = lambda n: load(os.path.join(OUT, n))  # noqa: E731
    magnet = s("bos_grand_recycleur_attack_magnet_1.wav")
    press = s("bos_grand_recycleur_attack_press_1.wav")
    hit1 = s("porte_coup_1.wav")
    hit3 = s("porte_coup_3.wav")
    slam = s("boss_slam_1.wav")

    # envol : arrachement sourd, ronflement d'aimant qui monte, souffle de ferraille qui file (2,4 s)
    buf = np.zeros(int(2.6 * SR))
    place(buf, norm(lowpass(pitch(press, 0.7), 500)), 0.0, 0.7)
    place(buf, norm(pitch(magnet, 0.8)), 0.05, 0.8)
    n = int(2.2 * SR)
    hum = sub(2.2, 60, 110, 10.0) * np.linspace(0.2, 1, n) ** 1.5 * np.linspace(1, 0.3, n)
    place(buf, norm(hum), 0.1, 0.45)
    air = sweep_lowpass(noise(2.0, 21), 400, 2400) * np.linspace(0.1, 1, int(2.0 * SR)) ** 1.6
    place(buf, norm(air), 0.3, 0.35)
    write("recycleur_envol_1.wav", hall(buf, 0.35, 1.2))

    # emboîtement : claquement métallique sec et clair, grave de masse, petite résonance (0,9 s)
    buf = np.zeros(int(1.0 * SR))
    place(buf, norm(highpass(pitch(hit1, 1.35), 300)), 0.0, 0.8)
    place(buf, norm(pitch(slam, 0.9)), 0.0, 0.6)
    place(buf, norm(lowpass(pitch(hit3, 0.8), 700)), 0.01, 0.5)
    write("recycleur_emboite_1.wav", hall(buf, 0.25, 0.8))

    # vapeur : chuintement puissant qui s'ouvre puis s'éteint, grondement dessous (1,8 s)
    n = int(1.8 * SR)
    t = np.arange(n) / SR
    env = np.minimum(t / 0.06, 1.0) * np.exp(-t / 0.7)
    hiss = highpass(noise(1.8, 22), 1800) * env
    body = lowpass(noise(1.8, 23), 600) * env * 0.6
    buf = np.zeros(int(2.0 * SR))
    place(buf, norm(hiss), 0.0, 0.75)
    place(buf, norm(body), 0.0, 0.45)
    place(buf, norm(sub(1.2, 70, 40, 0.5)), 0.0, 0.5)
    write("recycleur_vapeur_1.wav", hall(buf, 0.3, 1.0))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Sons du saut géant de la Mère-Crachat (apparition M2, 2026-12-11).

Montés uniquement à partir de sons déjà dans le projet (CC0, voir assets/audio/CREDITS.md) : le grave de
`boss_slam_1.wav`, la chute de battant `porte_chute_1.wav`, le coup `porte_coup_3.wav`, la déglutition
`bos_mere_crachat_attack_gulp_1.wav`, l'explosion `petard_explosion_1.wav`, plus un souffle (bruit filtré) et un
infra-grave de synthèse. Usage :
    python3 tools/audio/build_leap_sfx.py
Écrit `crachat_saut_1.wav` (départ), `crachat_chute_1.wav` (sifflement de la masse qui tombe) et
`crachat_atterrissage_1.wav` (impact).
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from build_door_sfx import OUT, SR, hall, load, lowpass, norm, pitch, place, write  # noqa: E402


def noise(seconds, seed):
    rng = np.random.default_rng(seed)   # graine fixe : le même fichier à chaque construction
    return rng.uniform(-1.0, 1.0, int(seconds * SR))


def sweep_lowpass(x, hz_from, hz_to):
    """Passe-bas dont la coupure glisse de hz_from à hz_to (souffle qui se rapproche)."""
    y = np.empty_like(x)
    acc = 0.0
    n = len(x)
    for i, v in enumerate(x):
        hz = hz_from + (hz_to - hz_from) * (i / n)
        a = np.exp(-2 * np.pi * hz / SR)
        acc = (1 - a) * v + a * acc
        y[i] = acc
    return y


def sub(seconds, hz_from, hz_to, decay):
    """Infra-grave qui descend (corps de l'impact)."""
    t = np.arange(int(seconds * SR)) / SR
    f = hz_from + (hz_to - hz_from) * (t / seconds)
    phase = 2 * np.pi * np.cumsum(f) / SR
    return np.sin(phase) * np.exp(-t / decay)


def main():
    s = lambda n: load(os.path.join(OUT, n))  # noqa: E731
    slam = s("boss_slam_1.wav")
    fall = s("porte_chute_1.wav")
    hit = s("porte_coup_3.wav")
    gulp = s("bos_mere_crachat_attack_gulp_1.wav")
    boom = s("petard_explosion_1.wav")

    # départ : la masse s'arrache du sol (grave étouffé, succion) et part en l'air (souffle qui s'éloigne)
    buf = np.zeros(int(2.0 * SR))
    place(buf, norm(lowpass(pitch(slam, 0.75), 260)), 0.0, 0.8)
    place(buf, norm(pitch(gulp, 0.55)), 0.0, 0.9)
    air = sweep_lowpass(noise(1.4, 1), 1800, 300) * np.linspace(1, 0, int(1.4 * SR)) ** 1.5
    place(buf, norm(air), 0.05, 0.45)
    write("crachat_saut_1.wav", hall(buf, 0.3))

    # chute : sifflement grave qui enfle et monte jusqu'à l'impact (1,5 s)
    n = int(1.5 * SR)
    whoosh = sweep_lowpass(noise(1.5, 2), 250, 2600) * np.linspace(0.05, 1, n) ** 2.2
    hum = sub(1.5, 55, 90, 10.0) * np.linspace(0, 1, n) ** 2
    buf = np.zeros(int(1.6 * SR))
    place(buf, norm(whoosh), 0.0, 0.8)
    place(buf, norm(hum), 0.0, 0.5)
    write("crachat_chute_1.wav", buf)

    # atterrissage : infra-grave, grave de boss, dalle qui encaisse, éclaboussure visqueuse, éboulis
    buf = np.zeros(int(3.6 * SR))
    place(buf, norm(sub(2.4, 48, 26, 0.6)), 0.0, 1.0)
    place(buf, norm(pitch(slam, 0.62)), 0.0, 1.0)
    place(buf, norm(lowpass(pitch(boom, 0.5), 900)), 0.0, 0.8)
    place(buf, norm(pitch(fall, 0.7)), 0.02, 0.7)
    place(buf, norm(lowpass(pitch(hit, 0.6), 1400)), 0.0, 0.5)
    place(buf, norm(pitch(gulp, 0.45)), 0.04, 0.55)
    debris = lowpass(noise(1.6, 3), 1800) * np.exp(-np.arange(int(1.6 * SR)) / SR / 0.5)
    place(buf, norm(debris), 0.12, 0.3)
    write("crachat_atterrissage_1.wav", hall(buf, 0.5, 1.4))


if __name__ == "__main__":
    main()

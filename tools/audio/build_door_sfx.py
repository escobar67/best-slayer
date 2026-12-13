#!/usr/bin/env python3
"""Sons de la porte de forge (apparition C2 du Contremaître, 2026-12-10).

Prises réelles CC0 d'OpenGameArt (« 100 CC0 metal and wood SFX », « Metal Impact Sounds »), transposées vers le
grave (une porte de fer de 6,5 × 11 m), superposées au grave de `boss_slam_1.wav` et passées dans une réverbération
de halle. Usage :
    python3 tools/audio/build_door_sfx.py <dossier des sources>
Le dossier contient `m100/` (archive 100-CC0-wood-metal-SFX.zip décompressée), `thud2.wav`, `bong1.wav`.
Sources : https://opengameart.org/content/100-cc0-metal-and-wood-sfx et
https://opengameart.org/content/metal-impact-sounds (CC0 1.0).
"""
import os
import subprocess
import sys
import wave

import numpy as np

SR = 48000
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets", "audio", "sfx")


def load(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, dtype=np.float32).astype(np.float64)


def pitch(x, k):
    """Transpose de k (0,5 = une octave plus bas, deux fois plus long)."""
    n = int(len(x) / k)
    return np.interp(np.arange(n) * k, np.arange(len(x)), x)


def lowpass(x, hz):
    a = np.exp(-2 * np.pi * hz / SR)
    y = np.empty_like(x)
    acc = 0.0
    for i, v in enumerate(x):
        acc = (1 - a) * v + a * acc
        y[i] = acc
    return y


def norm(x, peak=1.0):
    m = np.max(np.abs(x)) or 1.0
    return x * (peak / m)


def place(buf, x, at_s, gain):
    i = int(at_s * SR)
    end = min(len(buf), i + len(x))
    buf[i:end] += x[: end - i] * gain


def hall(x, wet=0.35, size=1.0):
    """Réverbération de halle : échos espacés, chaque retour plus sourd."""
    y = x.copy()
    taps = [(0.043, 0.55), (0.071, 0.45), (0.113, 0.38), (0.167, 0.3), (0.241, 0.22), (0.337, 0.15), (0.47, 0.1)]
    tail = np.zeros(len(x) + int(0.6 * size * SR))
    tail[: len(x)] = x
    out = np.zeros_like(tail)
    for d, g in taps:
        i = int(d * size * SR)
        out[i:] += tail[: len(tail) - i] * g
    out = lowpass(out, 2200)
    res = np.zeros_like(tail)
    res[: len(y)] = y
    return res + out * wet


def fade_out(x, s):
    n = min(len(x), int(s * SR))
    x[-n:] *= np.linspace(1, 0, n) ** 2
    return x


def write(name, x):
    x = norm(fade_out(x, 0.25), 0.95)
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    print("écrit", name, "%.2f s" % (len(x) / SR))


def main(src):
    m = lambda n: load(os.path.join(src, "m100", n))  # noqa: E731
    slam = m("metal_slam_01.ogg")
    sheet = m("metal_sheet_06.ogg")
    sheet2 = m("metal_sheet_03.ogg")
    hit = m("metal_hit_02.ogg")
    fall1 = m("metal_falling_01.ogg")
    fall2 = m("metal_falling_02.ogg")
    close = m("metal_close_01.ogg")
    creak = m("metal_open_01.ogg")
    spring = m("metal_spring_01.ogg")
    thud = load(os.path.join(src, "thud2.wav"))
    bong = load(os.path.join(src, "bong1.wav"))
    boom = load(os.path.join(OUT, "boss_slam_1.wav"))
    boom_low = lowpass(boom, 180)

    # 3 coups de plus en plus lourds : tôle frappée (grave), vibration de la tôle, grave de boss, coup sourd
    for i, (k, gb, gs, length) in enumerate([(0.62, 0.7, 0.35, 2.2), (0.56, 0.85, 0.5, 2.5), (0.5, 1.0, 0.65, 2.8)]):
        buf = np.zeros(int(length * SR))
        place(buf, norm(pitch(slam, k)), 0.0, 1.0)
        place(buf, norm(pitch(thud, k * 0.8)), 0.0, 0.8)
        place(buf, norm(boom_low), 0.0, gb)
        place(buf, norm(lowpass(pitch(sheet, k * 1.2), 3000)), 0.03, gs)
        place(buf, norm(lowpass(pitch(bong, 0.45 + 0.05 * i), 900)), 0.0, 0.25 + 0.1 * i)
        if i == 1:
            place(buf, norm(pitch(spring, 0.9)), 0.08, 0.25)   # rivets qui sautent
        write("porte_coup_%d.wav" % (i + 1), hall(buf, 0.4 + 0.05 * i, 1.0 + 0.15 * i))

    # grincement : charnières qui cèdent, très lent
    buf = np.zeros(int(1.8 * SR))
    place(buf, norm(pitch(creak, 0.55)), 0.0, 1.0)
    place(buf, norm(lowpass(pitch(sheet2, 0.5), 1500)), 0.25, 0.4)
    write("porte_grincement_1.wav", hall(buf, 0.3))

    # arrachement : barre qui casse, tôle déchirée, battant qui part
    buf = np.zeros(int(3.0 * SR))
    place(buf, norm(pitch(hit, 0.7)), 0.0, 0.9)
    place(buf, norm(pitch(slam, 0.45)), 0.0, 1.0)
    place(buf, norm(boom), 0.0, 1.0)
    place(buf, norm(pitch(fall1, 0.7)), 0.05, 0.75)
    place(buf, norm(pitch(close, 0.6)), 0.12, 0.5)
    place(buf, norm(lowpass(pitch(bong, 0.4), 700)), 0.0, 0.45)
    write("porte_arrachee_1.wav", hall(buf, 0.5, 1.3))

    # chute du battant arraché à plat sur la dalle
    buf = np.zeros(int(2.4 * SR))
    place(buf, norm(pitch(fall2, 0.55)), 0.0, 1.0)
    place(buf, norm(pitch(thud, 0.55)), 0.0, 0.9)
    place(buf, norm(boom_low), 0.0, 0.8)
    place(buf, norm(lowpass(pitch(sheet, 0.7), 2500)), 0.06, 0.45)
    write("porte_chute_1.wav", hall(buf, 0.45, 1.2))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else ".")

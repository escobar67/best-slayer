#!/usr/bin/env python3
"""Génère des boucles musicales PROVISOIRES (3 couches par thème) pour la musique adaptative.
Direction artistique : à remplacer par la vraie musique ; les noms de fichiers restent identiques.
Usage : python3 tools/gen_music_placeholders.py"""
import numpy as np, wave, os

SR = 22050
BARS = 4
OUT = os.path.join(os.path.dirname(__file__), "..", "assets", "audio", "music")
THEMES = {  # nom: (bpm, fondamentale Hz, gamme en demi-tons) ; « arena » a sa vraie piste CC0 (arena.ogg)
    "boss_contremaitre": (110, 49.0, [0, 1, 5, 7, 8]),
    "boss_grand_recycleur": (120, 46.2, [0, 2, 3, 7, 9]),
    "boss_mere_crachat": (104, 51.9, [0, 3, 6, 7, 10]),
}

def env(n, a=0.01, r=0.15):
    e = np.ones(n); na = max(1, int(a * SR)); nr = max(1, int(r * SR))
    e[:na] = np.linspace(0, 1, na); e[-nr:] = np.minimum(e[-nr:], np.linspace(1, 0, nr)); return e

def tone(freq, dur, wave_type="saw"):
    t = np.arange(int(dur * SR)) / SR
    ph = (t * freq) % 1.0
    w = (2 * ph - 1) if wave_type == "saw" else np.sign(np.sin(2 * np.pi * freq * t))
    return w * env(len(t))

def layer(theme, idx):
    bpm, root, scale = THEMES[theme]
    beat = 60.0 / bpm; total = int(BARS * 4 * beat * SR)
    buf = np.zeros(total)
    rng = np.random.default_rng(hash(theme) % 2**32 + idx)
    def put(sig, pos):
        s = int(pos * SR); e = min(total, s + len(sig)); buf[s:e] += sig[: e - s]
    if idx == 0:   # ambiance : nappe grave
        for b in range(BARS):
            f = root * 2 ** (scale[b % len(scale)] / 12)
            put(tone(f, 4 * beat, "square") * 0.25, b * 4 * beat)
    elif idx == 1:  # tension : arpège en croches
        for i in range(BARS * 8):
            f = root * 4 * 2 ** (scale[int(rng.integers(len(scale)))] / 12)
            put(tone(f, beat * 0.45) * 0.18, i * beat * 0.5)
    else:           # combat : kick + percussions bruitées
        for i in range(BARS * 4):
            k = np.sin(2 * np.pi * (60 * np.exp(-np.arange(int(0.2 * SR)) / (0.04 * SR))).cumsum() / SR) * env(int(0.2 * SR), 0.002, 0.1)
            put(k * 0.7, i * beat)
            n = rng.standard_normal(int(0.08 * SR)) * env(int(0.08 * SR), 0.001, 0.05)
            put(n * 0.2, i * beat + beat * 0.5)
    m = np.max(np.abs(buf)) or 1.0
    return (buf / m * 0.8)

os.makedirs(OUT, exist_ok=True)
for theme in THEMES:
    for idx in range(3):
        data = (layer(theme, idx) * 32767).astype(np.int16)
        with wave.open(os.path.join(OUT, f"{theme}_{idx}.wav"), "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(data.tobytes())
print("ok")

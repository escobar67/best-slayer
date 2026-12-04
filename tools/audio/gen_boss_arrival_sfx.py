"""Grondement de l'arrivée des boss (src/vfx/boss_arrival.gd, 2026-12-04), généré par synthèse : aucun échantillon tiers.

Usage :  python3 tools/audio/gen_boss_arrival_sfx.py [dossier de sortie, défaut assets/audio/sfx]

Le sol tremble de plus en plus fort jusqu'à l'impact : grave filtré qui monte, sous-basse qui pulse au rythme des
à-coups de secousse (feedback.json > boss_arrival > pulse_s = 0,3 s), craquements de roche de plus en plus serrés.
Durée = moment de l'impact du boss le plus court (intro_time 4,0 s × reveal_share 0,55 = 2,2 s) + une queue courte :
l'impact lui-même joue `boss_slam`. Même format que les autres effets : WAV mono 16 bits, 24 kHz. Graine fixe.
L'événement `boss_arrival_rumble` de assets/data/audio.json pointe sur boss_arrival_rumble_1.wav.
"""
import os
import sys
import wave

import numpy as np
from scipy.signal import butter, lfilter

RATE = 24000
OUT = sys.argv[1] if len(sys.argv) > 1 else "assets/audio/sfx"
rng = np.random.default_rng(20261204)
DURATION = 2.5
REVEAL = 2.2
PULSE = 0.3


def low(signal, cutoff):
    b, a = butter(2, min(cutoff / (RATE / 2), 0.99), btype="low")
    return lfilter(b, a, signal)


def band(signal, lo, hi):
    b, a = butter(2, [lo / (RATE / 2), min(hi / (RATE / 2), 0.99)], btype="band")
    return lfilter(b, a, signal)


count = int(RATE * DURATION)
x = np.arange(count) / RATE
ramp = np.clip(x / REVEAL, 0.0, 1.0) ** 1.6
tail = np.clip((DURATION - x) / (DURATION - REVEAL), 0.0, 1.0) ** 2
# Pulsations des à-coups : chaque à-coup frappe puis retombe
phase = (x % PULSE) / PULSE
pulses = 0.55 + 0.45 * np.exp(-phase * 5.0)

# 1) Grondement : bruit très grave qui s'ouvre vers le haut en montant
rumble = low(rng.standard_normal(count), 70.0) * 5.0 + low(rng.standard_normal(count), 160.0) * 1.5 * ramp
# 2) Sous-basse qui glisse de 32 à 46 Hz, vibrato lent (le sol qui roule)
f = 32.0 + 14.0 * ramp
sub = np.sin(2 * np.pi * np.cumsum(f) / RATE + 0.6 * np.sin(2 * np.pi * 3.1 * x))
# 3) Craquements de roche : impulsions filtrées, de plus en plus serrées
cracks = np.zeros(count)
t = 0.15
while t < REVEAL:
    i = int(t * RATE)
    length = int(RATE * rng.uniform(0.02, 0.06))
    burst = rng.standard_normal(length) * np.exp(-np.linspace(0, 6, length))
    cracks[i:i + length] += burst[: max(0, min(length, count - i))] * rng.uniform(0.5, 1.0) * (0.3 + 0.7 * t / REVEAL)
    t += rng.uniform(0.05, 0.22) * (1.2 - 0.8 * t / REVEAL)
cracks = band(cracks, 300.0, 2600.0)

signal = (rumble * 0.9 + sub * 0.8 * ramp) * pulses * (0.25 + 0.75 * ramp) + cracks * 0.35
signal *= tail
signal -= signal.mean()
fade = int(RATE * 0.02)
signal[:fade] *= np.linspace(0, 1, fade)
signal[-fade:] *= np.linspace(1, 0, fade)
signal = np.tanh(signal / np.abs(signal).max() * 1.6) / np.tanh(1.6) * 0.9
path = os.path.join(OUT, "boss_arrival_rumble_1.wav")
with wave.open(path, "wb") as fh:
    fh.setnchannels(1)
    fh.setsampwidth(2)
    fh.setframerate(RATE)
    fh.writeframes((signal * 32767).astype("<i2").tobytes())
print("%s %.2f s" % (path, DURATION))

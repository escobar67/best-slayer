"""Sons de lévitation de Sévère, générés par synthèse (numpy/scipy) : aucun échantillon tiers.

Usage :  python3 tools/audio/gen_severe_sfx.py [dossier de sortie, défaut assets/audio/sfx]

Palette : souffle d'air filtré (elle flotte), carillon de céramique (ses outils), braise grave (onde de choc).
Même format que les autres effets du projet : WAV mono 16 bits, 24 kHz. Graine fixe : sortie reproductible.
"""
import sys
import wave

import numpy as np
from scipy.signal import butter, lfilter

RATE = 24000
OUT = sys.argv[1] if len(sys.argv) > 1 else "assets/audio/sfx"
rng = np.random.default_rng(20261111)


def t(duration):
    return np.arange(int(RATE * duration)) / RATE


def band(signal, low, high):
    b, a = butter(2, [low / (RATE / 2), min(high / (RATE / 2), 0.99)], btype="band")
    return lfilter(b, a, signal)


def swept_noise(duration, f_start, f_end, width=0.45, blocks=24):
    """Bruit blanc filtré dont la bande glisse de f_start à f_end (souffle, glissement)."""
    n = int(RATE * duration)
    noise = rng.standard_normal(n)
    out = np.zeros(n)
    edges = np.linspace(0, n, blocks + 1).astype(int)
    window = np.zeros(n)
    for i in range(blocks):
        centre = f_start * (f_end / f_start) ** (i / (blocks - 1))
        a, b = max(0, edges[i] - 400), min(n, edges[i + 1] + 400)
        chunk = band(noise[a:b], centre * (1 - width), centre * (1 + width))
        fade = np.hanning(b - a)
        out[a:b] += chunk * fade
        window[a:b] += fade
    return out / np.maximum(window, 1e-3)


def envelope(duration, attack, release, curve=2.0):
    x = t(duration)
    env = np.minimum(x / max(attack, 1e-4), 1.0) * np.clip((duration - x) / max(release, 1e-4), 0.0, 1.0) ** curve
    return env


def chime(duration, freqs, decay, glide=0.0):
    """Partiels inharmoniques qui s'éteignent : timbre de céramique / verre."""
    x = t(duration)
    out = np.zeros_like(x)
    for i, f in enumerate(freqs):
        phase = 2 * np.pi * (f * x + 0.5 * glide * f * x * x)
        out += np.sin(phase + i) * np.exp(-x * decay * (1 + 0.35 * i)) / (1 + 0.6 * i)
    return out


def mix(duration, *layers):
    out = np.zeros(int(RATE * duration))
    for start, signal, gain in layers:
        a = int(RATE * start)
        b = min(len(out), a + len(signal))
        out[a:b] += signal[: b - a] * gain
    return out


def save(name, signal, peak=0.89):
    name += "_1"  # convention des variantes : <événement>_<n>.wav
    signal = signal - signal.mean()
    fade = int(RATE * 0.008)
    signal[:fade] *= np.linspace(0, 1, fade)
    signal[-fade:] *= np.linspace(1, 0, fade)
    signal = np.tanh(signal / np.abs(signal).max() * 1.4) / np.tanh(1.4) * peak
    with wave.open(f"{OUT}/{name}.wav", "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes((signal * 32767).astype("<i2").tobytes())
    print(name, f"{len(signal) / RATE:.2f} s")


# Envol : souffle qui monte + deux notes de céramique ascendantes. Doux, sans attaque.
d = 0.62
save("severe_envol", mix(
    d,
    (0.0, swept_noise(d, 260, 1900) * envelope(d, 0.16, 0.42), 1.0),
    (0.05, chime(0.5, [660, 993, 1487], 7.0, glide=0.22), 0.20),
    (0.19, chime(0.4, [880, 1321, 1979], 8.0, glide=0.18), 0.15),
), peak=0.72)

# Elle se pose : souffle court qui retombe, étoffe, petite note grave.
d = 0.42
save("severe_pose", mix(
    d,
    (0.0, swept_noise(d, 1300, 240) * envelope(d, 0.04, 0.36, 1.6), 1.0),
    (0.03, band(rng.standard_normal(int(RATE * 0.16)), 2200, 5200) * envelope(0.16, 0.01, 0.15, 3.0), 0.22),
    (0.06, chime(0.3, [330, 496], 11.0), 0.22),
), peak=0.62)

# Dash : glissement d'air rapide + crépitement de braise.
d = 0.34
crackle = (rng.random(int(RATE * d)) > 0.992) * rng.standard_normal(int(RATE * d))
save("severe_glisse", mix(
    d,
    (0.0, swept_noise(d, 500, 3400, width=0.5) * envelope(d, 0.03, 0.26, 1.4), 1.0),
    (0.0, swept_noise(d, 180, 420) * envelope(d, 0.02, 0.3), 0.45),
    (0.02, band(crackle, 1800, 7000) * envelope(d, 0.01, 0.3)[: len(crackle)], 1.6),
), peak=0.8)

# Outils lancés vers le sol : deux lames qui fendent l'air en piqué, tintement de céramique.
d = 0.36
blade = swept_noise(0.24, 4200, 900, width=0.35) * envelope(0.24, 0.015, 0.2, 1.3)
save("severe_outils", mix(
    d,
    (0.0, blade, 1.0),
    (0.07, blade, 0.9),
    (0.0, chime(0.3, [1568, 2349, 3520], 12.0, glide=-0.5), 0.30),
    (0.07, chime(0.28, [1760, 2637, 3951], 13.0, glide=-0.5), 0.26),
), peak=0.82)

# Onde de choc au sol : coup grave, souffle de braise qui s'étale, résonance de céramique.
d = 0.95
x = t(d)
thump = np.sin(2 * np.pi * (46 * x + 58 * (1 - np.exp(-x * 16)) / 16)) * np.exp(-x * 5.5)
save("severe_onde", mix(
    d,
    (0.0, thump, 1.25),
    (0.0, band(rng.standard_normal(int(RATE * 0.05)), 900, 6000) * envelope(0.05, 0.002, 0.045, 2.0), 0.9),
    (0.01, swept_noise(0.8, 2600, 220, width=0.6) * envelope(0.8, 0.02, 0.72, 1.8), 0.85),
    (0.02, chime(0.7, [196, 311, 523, 831], 4.2), 0.34),
), peak=0.92)

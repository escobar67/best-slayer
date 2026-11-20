"""Sons propres à chaque boss, générés par synthèse (numpy/scipy) : aucun échantillon tiers.

Usage :  python3 tools/audio/gen_boss_sfx.py [--no-json] [dossier de sortie, défaut assets/audio/sfx]

Un son par clip d'animation du modèle (`src/gameplay/bosses/boss_model.gd` joue `bos_<id>_<clip>` quand le clip
démarre, et `bos_<id>_step` pendant la marche). Le script écrit les WAV puis ajoute ou met à jour les événements
`bos_*` de `assets/data/audio.json` (les autres événements ne sont pas touchés).

Palettes (GDD Boss scriptés § Modèles, animations et sons) :
- Contremaître : fer frappé, vapeur, corne d'usine grave.
- Mère-Crachat : cuve qui bout, gargouillis, crachats humides, valve qui siffle.
- Astrarique : cloches de verre, bourdon grave, pierre qui glisse.
- Grand Recycleur : moteur, engrenages, vérins, tôle broyée.

Même format que les autres effets : WAV mono 16 bits, 24 kHz. Graine fixe : sortie reproductible.
Les préparations durent le temps de la préparation de l'attaque (`bosses.json > attacks > windup`) et montent
jusqu'au coup : elles doublent le signal générique « telegraph », elles ne le remplacent pas.
"""
import json
import os
import sys
import wave

import numpy as np
from scipy.signal import butter, fftconvolve, lfilter

RATE = 24000
ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
OUT = ARGS[0] if ARGS else "assets/audio/sfx"
WRITE_JSON = "--no-json" not in sys.argv
AUDIO_JSON = "assets/data/audio.json"
rng = np.random.default_rng(20261118)

# Volume et priorité par famille de clip (P1 = jamais coupé, P3 = premier réduit quand le mixage sature).
LEVELS = {
    "intro": (-3.0, 1), "phase": (-3.0, 1), "death": (-2.0, 1),
    "windup": (-8.0, 2), "attack": (-5.0, 2), "recover": (-9.0, 3), "stunned": (-7.0, 2),
    "hit": (-11.0, 3), "step": (-13.0, 3),
}
written = []


# ---------------------------------------------------------------- briques
def n(duration):
    return int(RATE * duration)


def t(duration):
    return np.arange(n(duration)) / RATE


def band(signal, low, high):
    b, a = butter(2, [max(low, 20) / (RATE / 2), min(high / (RATE / 2), 0.99)], btype="band")
    return lfilter(b, a, signal)


def low(signal, cutoff):
    b, a = butter(2, min(cutoff / (RATE / 2), 0.99), btype="low")
    return lfilter(b, a, signal)


def noise(duration):
    return rng.standard_normal(n(duration))


def env(duration, attack, release, curve=2.0):
    x = t(duration)
    return np.minimum(x / max(attack, 1e-4), 1.0) * np.clip((duration - x) / max(release, 1e-4), 0.0, 1.0) ** curve


def rise(duration, power=2.0):
    """Enveloppe qui monte jusqu'à la fin : la préparation culmine au moment du coup."""
    return (t(duration) / duration) ** power


def sweep(duration, f_start, f_end, width=0.45, blocks=24):
    """Bruit filtré dont la bande glisse de f_start à f_end (souffle, vapeur, frottement)."""
    count = n(duration)
    src = rng.standard_normal(count)
    out = np.zeros(count)
    window = np.zeros(count)
    edges = np.linspace(0, count, blocks + 1).astype(int)
    for i in range(blocks):
        centre = f_start * (f_end / f_start) ** (i / (blocks - 1))
        a, b = max(0, edges[i] - 400), min(count, edges[i + 1] + 400)
        fade = np.hanning(b - a)
        out[a:b] += band(src[a:b], centre * (1 - width), centre * (1 + width)) * fade
        window[a:b] += fade
    return out / np.maximum(window, 1e-3)


def tone(duration, f_start, f_end=None, shape="sine", vibrato=0.0, vib_rate=6.0):
    """Oscillateur à glissement exponentiel. shape : sine, saw, square."""
    x = t(duration)
    f_end = f_start if f_end is None else f_end
    freq = f_start * (f_end / f_start) ** (x / duration)
    freq = freq * (1.0 + vibrato * np.sin(2 * np.pi * vib_rate * x))
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    if shape == "saw":
        return 2.0 * ((phase / (2 * np.pi)) % 1.0) - 1.0
    if shape == "square":
        return np.sign(np.sin(phase))
    return np.sin(phase)


def clank(duration, base, decay, ratios=(1.0, 2.76, 5.4, 8.93, 13.34), detune=0.0):
    """Partiels inharmoniques qui s'éteignent : fer frappé (ratios d'une barre), cloche, tôle."""
    x = t(duration)
    out = np.zeros_like(x)
    for i, r in enumerate(ratios):
        f = base * r * (1.0 + detune * (rng.random() - 0.5))
        out += np.sin(2 * np.pi * f * x + rng.random() * 6.28) * np.exp(-x * decay * (1 + 0.5 * i)) / (1 + 0.7 * i)
    return out


def thud(duration, f_start=95.0, f_end=38.0, decay=9.0):
    """Coup sourd : sinus grave qui tombe + claquement."""
    x = t(duration)
    body = tone(duration, f_start, f_end) * np.exp(-x * decay)
    click = band(noise(duration), 600, 3000) * np.exp(-x * 70.0) * 0.5
    return body + click


def rumble(duration, f_low, f_high, wobble=7.0):
    """Grondement : bruit grave modulé lentement (moteur, charge)."""
    x = t(duration)
    return band(noise(duration), f_low, f_high) * (0.7 + 0.3 * np.sin(2 * np.pi * wobble * x + rng.random() * 6.28))


def ratchet(duration, rate_start, rate_end, freq=1800.0, sharp=260.0):
    """Train de cliquets dont la cadence glisse (engrenage, valve, chenille)."""
    count = n(duration)
    out = np.zeros(count)
    click_len = n(0.02)
    cx = np.arange(click_len) / RATE
    pos = 0.0
    while pos < duration:
        a = int(pos * RATE)
        b = min(count, a + click_len)
        f = freq * (0.85 + 0.3 * rng.random())
        out[a:b] += (np.sin(2 * np.pi * f * cx) * np.exp(-cx * sharp))[: b - a] * (0.7 + 0.3 * rng.random())
        k = pos / duration
        pos += 1.0 / (rate_start * (rate_end / rate_start) ** k)
    return out


def bubbles(duration, count, f_low, f_high, density_curve=1.0):
    """Bulles : petits sinus qui montent, tirés au hasard (cuve qui bout). density_curve > 1 : accélère vers la fin."""
    out = np.zeros(n(duration))
    for _ in range(count):
        start = duration * rng.random() ** (1.0 / density_curve)
        d = 0.03 + 0.07 * rng.random()
        f = f_low * (f_high / f_low) ** rng.random()
        a = int(start * RATE)
        blip = tone(d, f, f * (1.5 + rng.random())) * env(d, 0.004, d * 0.9, 1.5)
        b = min(len(out), a + len(blip))
        out[a:b] += blip[: b - a] * (0.4 + 0.6 * rng.random())
    return out


def spit(duration=0.16, f_start=1400.0, f_end=320.0):
    """Crachat humide : souffle qui tombe + goutte."""
    return sweep(duration, f_start, f_end, 0.5, 8) * env(duration, 0.006, duration * 0.9, 1.6) + \
        0.5 * tone(duration, f_end * 1.6, f_end * 0.7) * env(duration, 0.003, duration * 0.8, 2.5)


def reverb(signal, seconds=0.5, amount=0.25, dark=3200.0):
    """Petite salle : convolution avec un bruit qui s'éteint. Allonge le signal de `seconds`."""
    x = t(seconds)
    impulse = low(rng.standard_normal(len(x)) * np.exp(-x * (5.0 / seconds)), dark)
    impulse /= np.sqrt((impulse ** 2).sum())
    dry = np.concatenate([signal, np.zeros(len(x))])
    wet = fftconvolve(signal, impulse)
    dry[: len(wet)] += amount * wet[: len(dry)]
    return dry


def mix(duration, *layers):
    out = np.zeros(n(duration))
    for start, signal, gain in layers:
        a = int(RATE * start)
        b = min(len(out), a + len(signal))
        if b > a:
            out[a:b] += signal[: b - a] * gain
    return out


def save(boss, clip, signal, peak=0.85):
    name = "bos_%s_%s" % (boss, clip)
    signal = signal - signal.mean()
    fade = n(0.008)
    signal[:fade] *= np.linspace(0, 1, fade)
    signal[-fade:] *= np.linspace(1, 0, fade)
    signal = np.tanh(signal / np.abs(signal).max() * 1.4) / np.tanh(1.4) * peak
    with wave.open(os.path.join(OUT, name + "_1.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes((signal * 32767).astype("<i2").tobytes())
    written.append((name, clip))
    print("%-36s %.2f s" % (name, len(signal) / RATE))


# ---------------------------------------------------------------- Le Contremaître : fer, vapeur, corne
def horn(duration, f=73.0, growl=0.02):
    return low(tone(duration, f, f * 1.03, "saw", growl, 23.0) + 0.6 * tone(duration, f * 1.5, f * 1.52, "saw"), 900)


def contremaitre():
    b = "contremaitre"
    d = 2.0
    save(b, "intro", reverb(mix(
        d,
        (0.0, sweep(d, 400, 3200) * env(d, 0.5, 1.2), 0.35),
        (0.15, clank(0.7, 150, 6.0) + thud(0.7), 0.9),
        (0.75, clank(0.7, 132, 6.0) + thud(0.7), 1.0),
        (1.05, horn(0.9) * env(0.9, 0.12, 0.5), 0.8),
    ), 0.5, 0.3))
    save(b, "step", mix(0.28, (0.0, thud(0.28, 80, 36, 14.0), 1.0), (0.01, clank(0.2, 420, 30.0), 0.18)), peak=0.7)
    d = 0.7
    save(b, "windup_pilon", mix(
        d,
        (0.0, sweep(d, 300, 2000, 0.35) * rise(d, 1.6), 0.8),
        (0.0, tone(d, 180, 420, "saw", 0.01, 31.0) * rise(d, 2.2), 0.18),
        (0.05, ratchet(d - 0.05, 14, 40, 900) * rise(d - 0.05, 1.2), 0.3),
    ), peak=0.75)
    save(b, "attack_pilon", reverb(mix(
        0.7,
        (0.0, sweep(0.14, 2400, 300, 0.5, 8) * env(0.14, 0.02, 0.1), 0.6),
        (0.1, clank(0.6, 96, 5.0, detune=0.04), 1.0),
        (0.1, thud(0.5, 110, 30, 7.0), 1.1),
        (0.12, band(noise(0.3), 1500, 6000) * env(0.3, 0.002, 0.28, 3.0), 0.35),
    ), 0.45, 0.3))
    d = 0.8
    save(b, "windup_chain", mix(
        d,
        (0.0, sweep(d, 500, 4200, 0.4) * rise(d, 2.0), 0.6),
        (0.0, low(tone(d, 38, 96, "saw"), 700) * rise(d, 1.3), 0.8),
        (0.0, ratchet(d, 8, 30, 600, 120.0) * rise(d, 1.0), 0.4),
    ), peak=0.78)
    d = 1.2
    gallop = [(0.12 * i, thud(0.2, 90, 40, 16.0), 0.9) for i in range(9)]
    save(b, "attack_chain", mix(
        d,
        (0.0, rumble(d, 40, 260, 11.0) * env(d, 0.05, 0.3), 1.0),
        (0.0, sweep(d, 900, 2600, 0.5) * env(d, 0.08, 0.4), 0.3),
        *gallop,
    ))
    d = 0.6
    save(b, "windup_furnace", mix(
        d,
        (0.0, horn(d, 55.0) * rise(d, 1.5), 0.8),
        (0.0, sweep(d, 300, 1500) * rise(d, 2.0), 0.3),
    ), peak=0.72)
    d = 0.95
    save(b, "attack_furnace", reverb(mix(
        d,
        (0.0, horn(d, 110.0, 0.012) * env(d, 0.04, 0.3), 1.0),
        (0.0, low(tone(d, 164.8, 164.8, "saw", 0.01, 5.0), 1400) * env(d, 0.06, 0.3), 0.5),
        (0.0, clank(0.4, 210, 9.0), 0.3),
    ), 0.6, 0.35))
    save(b, "hit", mix(0.24, (0.0, clank(0.24, 310, 22.0, detune=0.1), 1.0), (0.0, thud(0.15, 140, 70, 30.0), 0.5)), peak=0.7)
    d = 0.9
    save(b, "stunned", mix(
        d,
        (0.0, sweep(d, 4200, 500, 0.4) * env(d, 0.01, 0.8, 1.4), 0.7),
        (0.0, low(tone(d, 150, 48, "saw", 0.04, 9.0), 600) * env(d, 0.02, 0.7), 0.6),
        (0.0, clank(0.4, 260, 12.0), 0.4),
    ), peak=0.78)
    d = 1.4
    save(b, "phase", reverb(mix(
        d,
        (0.0, horn(d, 62.0, 0.03) * env(d, 0.1, 0.5), 1.0),
        (0.0, sweep(d, 600, 5200) * env(d, 0.3, 0.7), 0.45),
        (0.1, clank(0.6, 120, 6.0), 0.6),
        (0.55, clank(0.6, 100, 6.0), 0.7),
    ), 0.5, 0.3))
    d = 2.2
    save(b, "death", reverb(mix(
        d,
        (0.0, low(tone(1.3, 120, 34, "saw", 0.05, 7.0), 700) * env(1.3, 0.03, 1.0), 0.9),
        (0.2, clank(0.5, 240, 9.0, detune=0.1), 0.5),
        (0.55, clank(0.5, 180, 8.0, detune=0.1), 0.6),
        (0.85, clank(0.5, 300, 10.0, detune=0.1), 0.5),
        (1.15, thud(0.8, 100, 26, 5.0) + clank(0.8, 84, 4.5), 1.2),
        (1.2, sweep(1.0, 3600, 400) * env(1.0, 0.02, 0.9, 1.5), 0.5),
    ), 0.5, 0.3), peak=0.88)


# ---------------------------------------------------------------- Mère-Crachat : cuve, bulles, crachats, valve
def gurgle(duration, f_start, f_end):
    x = t(duration)
    wob = 0.6 + 0.4 * np.sin(2 * np.pi * 13.0 * x + 3.0 * np.sin(2 * np.pi * 3.1 * x))
    return low(tone(duration, f_start, f_end, "saw", 0.06, 17.0), 520) * wob


def squeal(duration, f_start, f_end):
    return band(tone(duration, f_start, f_end, "saw", 0.015, 41.0), f_start * 0.7, f_end * 2.2)



def mere_crachat():
    b = "mere_crachat"
    d = 2.0
    save(b, "intro", reverb(mix(
        d,
        (0.0, bubbles(d, 70, 180, 900, 2.2), 0.8),
        (0.5, gurgle(1.2, 60, 130) * env(1.2, 0.3, 0.5), 0.9),
        (1.2, squeal(0.6, 1500, 2600) * env(0.6, 0.05, 0.4), 0.16),
        (1.3, sweep(0.7, 1200, 5200) * env(0.7, 0.08, 0.5), 0.4),
    ), 0.4, 0.25))
    save(b, "step", mix(
        0.2,
        (0.0, clank(0.12, 900, 45.0), 0.5),
        (0.01, band(noise(0.18), 300, 1400) * env(0.18, 0.004, 0.17, 2.5), 0.7),
    ), peak=0.6)
    d = 0.9
    save(b, "windup_mortar", mix(
        d,
        (0.0, bubbles(d, 60, 250, 1400, 3.0) * (0.3 + 0.7 * rise(d, 1.0)), 1.0),
        (0.0, sweep(d, 700, 4400, 0.4) * rise(d, 2.2), 0.45),
        (0.0, gurgle(d, 70, 150) * rise(d, 1.4), 0.5),
    ), peak=0.75)
    shots = [(0.09 * i, spit(0.15, 1300 + 200 * rng.random(), 280 + 80 * rng.random()), 0.9) for i in range(6)]
    save(b, "attack_mortar", mix(0.72, *shots, (0.0, sweep(0.5, 3000, 900) * env(0.5, 0.01, 0.45), 0.25)))
    d = 1.0
    save(b, "windup_gulp", mix(
        d,
        (0.0, gurgle(d, 48, 140) * rise(d, 1.2), 1.0),
        (0.0, bubbles(d, 45, 120, 600, 2.5) * (0.3 + 0.7 * rise(d, 1.0)), 0.7),
        (0.3, squeal(0.7, 600, 1900) * rise(0.7, 2.5), 0.12),
    ), peak=0.78)
    save(b, "attack_gulp", reverb(mix(
        0.7,
        (0.0, gurgle(0.5, 170, 46) * env(0.5, 0.01, 0.42), 1.0),
        (0.0, sweep(0.4, 1800, 260, 0.5, 12) * env(0.4, 0.01, 0.36), 0.7),
        (0.05, thud(0.5, 120, 40, 8.0), 0.8),
        (0.3, bubbles(0.4, 14, 200, 700), 0.5),
    ), 0.35, 0.25))
    d = 0.6
    save(b, "windup_jet", mix(
        d,
        (0.0, ratchet(d, 10, 46, 2300, 300.0) * (0.4 + 0.6 * rise(d, 1.0)), 0.7),
        (0.0, squeal(d, 700, 2400) * rise(d, 2.0), 0.16),
        (0.0, sweep(d, 900, 5000, 0.4) * rise(d, 2.0), 0.4),
    ), peak=0.72)
    d = 1.6
    volley = [(0.12 * i, spit(0.11, 1500 + 500 * np.sin(i * 0.8), 420 + 120 * np.sin(i * 0.8)), 0.8) for i in range(13)]
    save(b, "attack_jet", mix(
        d,
        *volley,
        (0.0, ratchet(d, 26, 26, 2100, 320.0) * env(d, 0.05, 0.3), 0.25),
        (0.0, sweep(d, 2200, 2600, 0.3) * env(d, 0.1, 0.4), 0.2),
    ), peak=0.8)
    save(b, "hit", mix(
        0.24,
        (0.0, clank(0.24, 176, 18.0, (1.0, 1.59, 2.14, 2.65, 3.16)), 1.0),
        (0.02, band(noise(0.2), 250, 1100) * env(0.2, 0.01, 0.18, 2.0), 0.5),
    ), peak=0.7)
    d = 0.9
    save(b, "stunned", mix(
        d,
        (0.0, sweep(d, 5000, 600, 0.4) * env(d, 0.01, 0.8, 1.4), 0.7),
        (0.0, gurgle(d, 150, 50) * env(d, 0.02, 0.7), 0.6),
        (0.1, bubbles(0.8, 20, 500, 150), 0.5),
    ), peak=0.78)
    d = 1.3
    save(b, "phase", reverb(mix(
        d,
        (0.0, bubbles(d, 120, 200, 1500, 1.5), 0.9),
        (0.0, gurgle(d, 80, 170) * env(d, 0.15, 0.5), 0.9),
        (0.2, squeal(0.9, 1300, 2900) * env(0.9, 0.2, 0.4), 0.2),
        (0.3, sweep(1.0, 1500, 6000) * env(1.0, 0.2, 0.6), 0.5),
    ), 0.4, 0.25))
    d = 2.0
    save(b, "death", reverb(mix(
        d,
        (0.0, bubbles(1.2, 60, 600, 150, 0.5), 0.8),
        (0.0, gurgle(1.2, 140, 40) * env(1.2, 0.02, 1.0), 0.9),
        (0.5, clank(0.5, 150, 7.0, (1.0, 1.59, 2.14, 2.65)), 0.5),
        (1.05, thud(0.6, 110, 30, 6.0), 1.1),
        (1.05, sweep(0.5, 2600, 300, 0.5, 12) * env(0.5, 0.005, 0.45), 0.9),
        (1.1, sweep(0.9, 5200, 900) * env(0.9, 0.02, 0.85, 1.6), 0.5),
    ), 0.4, 0.25), peak=0.88)


# ---------------------------------------------------------------- L'Astrarique : cloches, bourdon, pierre
BELL = (1.0, 2.0, 2.4, 3.0, 4.2, 5.4)


def drone(duration, f=55.0):
    x = t(duration)
    return (np.sin(2 * np.pi * f * x) + 0.6 * np.sin(2 * np.pi * f * 1.498 * x + 1.0)
            + 0.4 * np.sin(2 * np.pi * f * 2.003 * x + 2.0)) * (0.8 + 0.2 * np.sin(2 * np.pi * 0.9 * x))


def choir(duration, notes):
    x = t(duration)
    out = np.zeros_like(x)
    for i, f in enumerate(notes):
        for det in (-0.004, 0.0, 0.005):
            out += np.sin(2 * np.pi * f * (1 + det) * x + 0.3 * np.sin(2 * np.pi * (4.6 + i * 0.4) * x) + i)
    return low(out, 2600) / len(notes)


def stone(duration, f_low=90.0, f_high=700.0):
    x = t(duration)
    grain = 0.55 + 0.45 * np.abs(np.sin(2 * np.pi * 21.0 * x + 2.5 * np.sin(2 * np.pi * 2.7 * x)))
    return band(noise(duration), f_low, f_high) * grain



def astrarique():
    b = "astrarique"
    d = 2.0
    swell = clank(1.2, 196, 2.2, BELL)[::-1]
    save(b, "intro", reverb(mix(
        d,
        (0.0, drone(d, 49.0) * env(d, 0.6, 0.8), 0.8),
        (0.0, swell * env(1.2, 0.3, 0.05), 0.5),
        (1.2, clank(0.8, 196, 3.0, BELL), 0.9),
        (1.2, choir(0.8, (392, 466.2, 587.3)) * env(0.8, 0.05, 0.6), 0.3),
    ), 0.7, 0.4))
    d = 0.95
    save(b, "windup_alignment", mix(
        d,
        (0.0, drone(d, 55.0) * rise(d, 1.3), 0.9),
        (0.0, choir(d, (220, 261.6, 329.6)) * rise(d, 2.0), 0.5),
        (0.0, sweep(d, 2500, 7000, 0.25) * rise(d, 2.5), 0.18),
    ), peak=0.75)
    save(b, "attack_alignment", reverb(mix(
        0.8,
        (0.0, clank(0.8, 110, 3.2, BELL), 1.0),
        (0.0, thud(0.6, 90, 28, 5.0), 1.0),
        (0.0, choir(0.6, (110, 164.8)) * env(0.6, 0.01, 0.5), 0.5),
    ), 0.7, 0.4))
    d = 1.15
    save(b, "windup_pendulum", mix(
        d,
        (0.0, tone(d, 300, 1500, "sine", 0.01, 7.0) * rise(d, 1.5), 0.35),
        (0.0, tone(d, 450, 2250, "sine") * rise(d, 2.0), 0.2),
        (0.0, ratchet(d, 6, 22, 2600, 180.0) * (0.4 + 0.6 * rise(d, 1.0)), 0.35),
        (0.0, drone(d, 65.4) * rise(d, 1.2), 0.6),
    ), peak=0.75)
    save(b, "attack_pendulum", reverb(mix(
        0.9,
        (0.0, tone(0.3, 1700, 180) * env(0.3, 0.01, 0.1), 0.4),
        (0.0, sweep(0.3, 5000, 400, 0.4, 10) * env(0.3, 0.02, 0.08), 0.5),
        (0.27, thud(0.6, 100, 26, 5.5), 1.2),
        (0.27, stone(0.5, 120, 1400) * env(0.5, 0.003, 0.45, 2.5), 0.8),
        (0.28, clank(0.6, 147, 4.0, BELL), 0.6),
    ), 0.6, 0.35))
    d = 1.2
    save(b, "recover", reverb(mix(
        d,
        (0.0, stone(0.8) * env(0.8, 0.1, 0.4), 0.9),
        (0.55, clank(0.65, 523.3, 5.0, BELL), 0.3),
        (0.7, clank(0.5, 784, 6.0, BELL), 0.22),
        (0.0, drone(d, 98.0) * env(d, 0.4, 0.6), 0.25),
    ), 0.5, 0.35), peak=0.7)
    d = 0.9
    save(b, "stunned", reverb(mix(
        d,
        (0.0, clank(d, 311, 4.0, BELL, detune=0.06), 0.8),
        (0.12, clank(d - 0.12, 293.7, 4.0, BELL, detune=0.06), 0.7),
        (0.0, tone(d, 620, 210, "sine", 0.05, 11.0) * env(d, 0.01, 0.8), 0.3),
    ), 0.5, 0.35), peak=0.78)
    d = 1.5
    save(b, "phase", reverb(mix(
        d,
        (0.0, choir(d, (146.8, 174.6, 220, 277.2)) * env(d, 0.4, 0.5), 1.0),
        (0.0, drone(d, 36.7) * env(d, 0.3, 0.5), 0.9),
        (0.7, clank(0.8, 146.8, 2.8, BELL), 0.8),
        (0.0, sweep(d, 1500, 8000, 0.25) * env(d, 0.7, 0.5), 0.2),
    ), 0.8, 0.4))
    save(b, "hit", mix(
        0.24,
        (0.0, clank(0.24, 1244, 20.0, BELL, detune=0.05), 0.8),
        (0.0, stone(0.12, 400, 2600) * env(0.12, 0.002, 0.11, 3.0), 0.6),
    ), peak=0.65)
    d = 2.4
    cascade = [(0.16 * i, clank(0.9, 392 * 0.84 ** i, 3.5, BELL, detune=0.03), 0.6) for i in range(7)]
    save(b, "death", reverb(mix(
        d,
        *cascade,
        (0.0, drone(1.6, 55.0) * env(1.6, 0.05, 1.2), 0.7),
        (1.0, stone(1.0, 80, 1100) * env(1.0, 0.05, 0.8), 0.9),
        (1.55, thud(0.8, 80, 24, 4.5), 1.3),
    ), 0.8, 0.4), peak=0.88)


# ---------------------------------------------------------------- Le Grand Recycleur : moteur, engrenages, tôle
def engine(duration, f_start, f_end, rough=0.5):
    x = t(duration)
    freq = f_start * (f_end / f_start) ** (x / duration)
    chug = 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * np.cumsum(freq * 0.5) / RATE))
    return low(tone(duration, f_start, f_end, "saw") * (1.0 - rough + rough * chug), 800) + \
        0.5 * band(noise(duration), 60, 400) * chug


def servo(duration, f_start, f_end):
    return band(tone(duration, f_start, f_end, "square", 0.004, 53.0), min(f_start, f_end) * 0.8, max(f_start, f_end) * 3)


def crunch(duration):
    x = t(duration)
    gate = (rng.random(len(x)) > 0.9).astype(float)
    gate = low(gate, 400) * 6.0
    return band(noise(duration), 500, 5000) * np.clip(gate, 0, 1.5) + 0.6 * clank(duration, 230, 9.0, detune=0.2)



def grand_recycleur():
    b = "grand_recycleur"
    d = 2.5
    save(b, "intro", reverb(mix(
        d,
        (0.0, ratchet(0.7, 9, 22, 500, 90.0), 0.6),
        (0.5, engine(2.0, 24, 68) * env(2.0, 0.25, 0.5), 1.0),
        (1.2, crunch(0.9) * env(0.9, 0.1, 0.5), 0.45),
        (1.6, servo(0.7, 240, 520) * env(0.7, 0.05, 0.4), 0.14),
    ), 0.45, 0.25))
    save(b, "step", mix(
        0.26,
        (0.0, ratchet(0.2, 28, 20, 1100, 200.0), 0.8),
        (0.0, thud(0.24, 70, 38, 16.0), 0.7),
    ), peak=0.6)
    d = 0.8
    save(b, "windup_claws", mix(
        d,
        (0.0, servo(d, 180, 640) * rise(d, 1.4), 0.3),
        (0.0, engine(d, 40, 78) * rise(d, 1.0), 0.8),
        (0.0, sweep(d, 500, 2600, 0.4) * rise(d, 2.2), 0.3),
    ), peak=0.76)
    save(b, "attack_claws", reverb(mix(
        0.65,
        (0.0, sweep(0.4, 300, 2600, 0.6, 14) * env(0.4, 0.12, 0.25), 1.0),
        (0.05, rumble(0.5, 50, 300, 15.0) * env(0.5, 0.05, 0.4), 0.8),
        (0.22, crunch(0.4) * env(0.4, 0.005, 0.35, 2.0), 0.6),
    ), 0.35, 0.25))
    d = 0.6
    save(b, "windup_press", mix(
        d,
        (0.0, ratchet(d, 12, 34, 760, 140.0) * (0.4 + 0.6 * rise(d, 1.0)), 0.7),
        (0.0, low(tone(d, 90, 210, "saw", 0.02, 27.0), 1200) * rise(d, 1.6), 0.5),
        (0.0, servo(d, 300, 520) * rise(d, 2.0), 0.14),
    ), peak=0.74)
    save(b, "attack_press", reverb(mix(
        0.45,
        (0.0, clank(0.45, 190, 9.0, detune=0.1), 1.0),
        (0.0, thud(0.3, 130, 44, 12.0), 0.9),
        (0.02, crunch(0.35) * env(0.35, 0.003, 0.3, 2.0), 0.8),
    ), 0.3, 0.22))
    d = 0.7
    rattle = [(0.7 * rng.random() ** 0.6, clank(0.15, 380 + 500 * rng.random(), 30.0, detune=0.2), 0.5) for _ in range(12)]
    save(b, "windup_cubes", mix(
        d,
        *rattle,
        (0.0, engine(d, 36, 60) * rise(d, 1.0), 0.8),
        (0.0, sweep(d, 300, 1200, 0.5) * rise(d, 2.0), 0.4),
    ), peak=0.74)
    save(b, "attack_cubes", reverb(mix(
        0.6,
        (0.0, thud(0.35, 160, 50, 10.0), 1.1),
        (0.0, sweep(0.25, 700, 3600, 0.5, 10) * env(0.25, 0.005, 0.22), 0.8),
        (0.12, clank(0.3, 520, 16.0, detune=0.2), 0.35),
        (0.24, clank(0.3, 410, 16.0, detune=0.2), 0.3),
    ), 0.3, 0.22))
    d = 1.0
    save(b, "windup_saws", mix(
        d,
        (0.0, ratchet(d, 6, 30, 1300, 220.0) * (0.4 + 0.6 * rise(d, 1.0)), 0.7),
        (0.0, engine(d, 30, 72, 0.3) * rise(d, 1.2), 0.8),
        (0.0, servo(d, 150, 380) * rise(d, 2.0), 0.14),
    ), peak=0.74)
    d = 3.0
    save(b, "attack_saws", mix(
        d,
        (0.0, ratchet(d, 30, 30, 1300, 220.0) * env(d, 0.1, 0.6), 0.5),
        (0.0, rumble(d, 45, 320, 15.0) * env(d, 0.15, 0.7), 1.0),
        (0.0, engine(d, 72, 70, 0.3) * env(d, 0.1, 0.7), 0.5),
    ), peak=0.72)
    d = 0.8
    x = t(d)
    save(b, "windup_magnet", mix(
        d,
        (0.0, tone(d, 260, 1900, "saw") * rise(d, 1.6) * (0.6 + 0.4 * np.sin(2 * np.pi * (8 + 30 * x / d) * x)), 0.22),
        (0.0, tone(d, 130, 950) * rise(d, 1.2), 0.4),
        (0.0, sweep(d, 3000, 8000, 0.25) * rise(d, 2.5), 0.2),
    ), peak=0.74)
    d = 2.2
    x = t(d)
    crackle = (rng.random(len(x)) > 0.985) * rng.standard_normal(len(x))
    beam = low(tone(d, 110, 112, "saw") + tone(d, 164.5, 166, "saw") + 0.5 * tone(d, 331, 329, "saw"), 2400)
    save(b, "attack_magnet", mix(
        d,
        (0.0, beam * (0.8 + 0.2 * np.sin(2 * np.pi * 37.0 * x)) * env(d, 0.03, 0.35), 0.6),
        (0.0, band(crackle, 2000, 9000) * env(d, 0.02, 0.4), 1.2),
        (0.0, sweep(d, 5200, 5600, 0.2) * env(d, 0.03, 0.4), 0.2),
        (0.0, thud(0.4, 180, 60, 9.0), 0.6),
    ), peak=0.74)
    d = 0.6
    save(b, "windup_meltdown", mix(
        d,
        (0.0, crunch(d) * rise(d, 1.2), 0.6),
        (0.0, engine(d, 44, 110) * rise(d, 1.2), 0.9),
        (0.0, ratchet(d, 16, 60, 900, 150.0) * rise(d, 1.0), 0.4),
    ), peak=0.76)
    save(b, "attack_meltdown", reverb(mix(
        1.0,
        (0.0, crunch(0.7) * env(0.7, 0.01, 0.5), 0.8),
        (0.0, engine(0.7, 110, 50) * env(0.7, 0.01, 0.5), 0.8),
        (0.35, thud(0.6, 100, 26, 6.0) + clank(0.6, 90, 5.0), 1.2),
    ), 0.45, 0.28))
    save(b, "hit", mix(
        0.24,
        (0.0, clank(0.24, 228, 20.0, (1.0, 1.47, 2.09, 2.56, 3.4), detune=0.1), 1.0),
        (0.0, band(noise(0.1), 900, 4000) * env(0.1, 0.002, 0.09, 3.0), 0.4),
    ), peak=0.7)
    d = 1.0
    sputter = [(0.3 + 0.16 * i, thud(0.12, 120, 60, 26.0), 0.7 - 0.12 * i) for i in range(4)]
    save(b, "stunned", mix(
        d,
        (0.0, engine(d, 80, 18) * env(d, 0.01, 0.7), 1.0),
        (0.0, servo(0.5, 520, 140) * env(0.5, 0.01, 0.45), 0.14),
        *sputter,
        (0.3, sweep(0.7, 3200, 500) * env(0.7, 0.02, 0.6, 1.5), 0.4),
    ), peak=0.78)
    d = 1.5
    save(b, "phase", reverb(mix(
        d,
        (0.0, engine(d, 40, 120) * env(d, 0.1, 0.5), 1.0),
        (0.0, crunch(d) * env(d, 0.3, 0.6), 0.5),
        (0.25, low(tone(0.4, 440, 440, "square"), 2200) * env(0.4, 0.01, 0.1), 0.16),
        (0.8, low(tone(0.4, 440, 440, "square"), 2200) * env(0.4, 0.01, 0.1), 0.16),
        (0.2, sweep(1.2, 800, 6000) * env(1.2, 0.3, 0.6), 0.4),
    ), 0.45, 0.25))
    d = 2.6
    pops = [(0.25 + 0.3 * i, thud(0.35, 150 - 12 * i, 40, 9.0) + 0.5 * band(noise(0.35), 400, 3000) * env(0.35, 0.002, 0.3, 3.0),
             0.8) for i in range(4)]
    save(b, "death", reverb(mix(
        d,
        (0.0, engine(1.6, 90, 14) * env(1.6, 0.01, 1.0), 1.0),
        *pops,
        (1.2, crunch(0.8) * env(0.8, 0.02, 0.6), 0.7),
        (1.65, thud(0.9, 90, 22, 4.5) + clank(0.9, 70, 4.0, detune=0.1), 1.3),
        (1.7, sweep(0.9, 4200, 500) * env(0.9, 0.02, 0.85, 1.5), 0.5),
    ), 0.5, 0.28), peak=0.88)


def extras():
    """Sons des attaques ajoutées à la refonte (grappin, couvée, orbites, cadran)."""
    b = "contremaitre"
    # Grappin : la chaîne se dévide, le crochet claque au bout
    d = 0.7
    save(b, "windup_hook", mix(
        d,
        (0.0, ratchet(d, 10, 44, 700, 150.0) * (0.3 + 0.7 * rise(d, 1.0)), 0.7),
        (0.0, tone(d, 120, 300, "saw", 0.01, 29.0) * rise(d, 2.0), 0.16),
        (0.0, sweep(d, 400, 1800, 0.4) * rise(d, 2.0), 0.4),
    ), peak=0.74)
    save(b, "attack_hook", reverb(mix(
        0.9,
        (0.0, sweep(0.3, 600, 3200, 0.5, 10) * env(0.3, 0.02, 0.2), 0.8),
        (0.0, ratchet(0.45, 60, 30, 1500, 260.0) * env(0.45, 0.01, 0.3), 0.5),
        (0.42, clank(0.45, 210, 9.0, detune=0.08), 1.0),
        (0.42, thud(0.3, 120, 50, 12.0), 0.7),
    ), 0.4, 0.28))
    b = "mere_crachat"
    # Couvée : elle pousse, trois œufs tombent
    d = 0.7
    save(b, "windup_brood", mix(
        d,
        (0.0, gurgle(d, 44, 96) * rise(d, 1.2), 1.0),
        (0.0, bubbles(d, 30, 110, 480, 2.5) * (0.3 + 0.7 * rise(d, 1.0)), 0.6),
    ), peak=0.74)
    plops = [(0.26 * i, thud(0.22, 150, 60, 14.0) + 0.6 * spit(0.22, 900, 240), 0.9) for i in range(3)]
    save(b, "attack_brood", reverb(mix(0.9, *plops, (0.0, clank(0.3, 520, 18.0, (1.0, 1.59, 2.14)), 0.25)), 0.3, 0.22))
    b = "astrarique"
    # Orbites : les anneaux s'emballent
    d = 0.8
    save(b, "windup_orbits", mix(
        d,
        (0.0, choir(d, (196, 246.9, 293.7)) * rise(d, 1.6), 0.6),
        (0.0, ratchet(d, 5, 26, 3000, 200.0) * (0.3 + 0.7 * rise(d, 1.0)), 0.3),
        (0.0, drone(d, 61.7) * rise(d, 1.2), 0.7),
    ), peak=0.74)
    d = 1.6
    save(b, "attack_orbits", reverb(mix(
        d,
        (0.0, drone(d, 61.7) * env(d, 0.1, 0.6), 0.8),
        (0.0, ratchet(d, 26, 26, 3000, 200.0) * env(d, 0.05, 0.6), 0.22),
        (0.0, clank(0.8, 587.3, 4.0, BELL), 0.35),
        (0.7, clank(0.8, 784, 4.5, BELL), 0.25),
    ), 0.6, 0.35), peak=0.74)
    # Cadran : tic-tac qui s'accélère, puis deux coups d'horloge
    d = 1.0
    save(b, "windup_dial", mix(
        d,
        (0.0, ratchet(d, 3, 14, 2400, 140.0) * (0.5 + 0.5 * rise(d, 1.0)), 0.6),
        (0.0, drone(d, 49.0) * rise(d, 1.3), 0.7),
        (0.0, choir(d, (146.8, 220)) * rise(d, 2.0), 0.4),
    ), peak=0.74)
    save(b, "attack_dial", reverb(mix(
        1.7,
        (0.1, clank(0.9, 130.8, 2.8, BELL), 1.0), (0.1, thud(0.6, 90, 28, 5.0), 0.9),
        (0.95, clank(0.75, 98, 2.8, BELL), 1.0), (0.95, thud(0.6, 80, 24, 5.0), 1.0),
    ), 0.7, 0.4))


def update_audio_json():
    """Ajoute ou met à jour les événements bos_* ; le reste du fichier garde son contenu et son format (tabulations)."""
    with open(AUDIO_JSON, encoding="utf-8") as f:
        data = json.load(f)
    events = data["events"]
    keep = {name for name, _clip in written}
    for stale in [key for key in events if key.startswith("bos_") and key not in keep]:
        del events[stale]   # clips d'attaques retirées
        for ext in ("_1.wav", "_1.wav.import"):
            if os.path.exists(os.path.join(OUT, stale + ext)):
                os.remove(os.path.join(OUT, stale + ext))
    for name, clip in written:
        family = clip.split("_")[0]
        volume, priority = LEVELS[family]
        events[name] = {"volume_db": volume, "bus": "Effets", "priority": priority, "files": [name + "_1.wav"]}
    with open(AUDIO_JSON, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(data, indent="\t") + "\n")
    print("audio.json : %d événements bos_*" % len(written))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    contremaitre()
    mere_crachat()
    astrarique()
    grand_recycleur()
    extras()
    if WRITE_JSON:
        update_audio_json()

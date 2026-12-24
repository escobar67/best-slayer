#!/usr/bin/env python3
"""Couches d'intensité de la musique (S08), dérivées des pistes CC0 du jeu Godot (assets/audio/music, jamais modifiées).

Chaque thème de combat est séparé en trois couches synchronisées qui, additionnées, redonnent exactement la piste d'origine :
  <thème>_0 : le fond (parties tenues, sous CROSSOVER_HZ) ; seul en vague calme, à la pause et à l'entrée d'un boss
  <thème>_1 : la batterie et les attaques ; entre avec la pression (audio.json > music.thresholds, boss_layers)
  <thème>_2 : la brillance des parties tenues (au-dessus de CROSSOVER_HZ) ; seulement au plus fort du combat
Séparation tenu / percussif par filtres médians sur le spectrogramme (Fitzgerald 2010). Les bords sont traités en boucle :
la reprise reste aussi propre que celle de la piste. UBSAudioSubsystem::EnsureTheme prend ces trois fichiers s'ils sont là,
sinon la piste unique : pour revenir en arrière sur un thème, supprimer ses trois fichiers.

Sortie : unreal/BestSlayer/Audio/music/<thème>_{0,1,2}.ogg, importés par import_audio.py.
Lancer : python3 unreal/tools/derive_music_layers.py [thème…]   (numpy, scipy, ffmpeg)
Affiche, par thème, l'écart de la somme avec l'original et la sonie des trois paliers.
"""
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from scipy.ndimage import median_filter

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "assets/audio/music"
OUT = ROOT / "unreal/BestSlayer/Audio/music"
RATE = 44100
FFT = 4096
HOP = 1024
HARMONIC_FRAMES = 31      # ~0,7 s : une note tenue dure plus, un coup de batterie moins
PERCUSSIVE_BINS = 47      # ~500 Hz : une attaque est large, une note est étroite
CROSSOVER_HZ = 2500.0
CROSSOVER_OCTAVES = 1.0   # largeur du fondu entre le fond et la brillance
QUALITY = "4"
THEMES = sorted(p.stem for pattern in ("arena*.ogg", "boss_*.ogg") for p in SOURCE.glob(pattern))


def read(path):
    raw = subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-i", str(path), "-f", "f32le", "-ac", "2", "-ar", str(RATE), "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, 2)


def write(path, samples):
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "f32le", "-ac", "2", "-ar", str(RATE), "-i", "-",
                    "-c:a", "libvorbis", "-q:a", QUALITY, "-map_metadata", "-1", str(path)],
                   check=True, input=samples.astype(np.float32).tobytes())


def loudness(samples):
    with tempfile.NamedTemporaryFile(suffix=".f32") as handle:
        handle.write(samples.astype(np.float32).tobytes())
        handle.flush()
        log = subprocess.run(["ffmpeg", "-nostdin", "-f", "f32le", "-ac", "2", "-ar", str(RATE), "-i", handle.name,
                              "-af", "ebur128", "-f", "null", "-"], check=True, capture_output=True, text=True).stderr
    return float(re.findall(r"I:\s+(-?[\d.]+) LUFS", log)[-1])


def separate(track):
    """Trois couches (même forme que track), dont la somme est track."""
    count = len(track)
    window = np.sqrt(np.hanning(FFT + 1)[:FFT]).astype(np.float32)
    # Prolongée en boucle des deux côtés, plus que la portée des filtres médians
    pad = FFT + HARMONIC_FRAMES * HOP
    frames = -(-(count + 2 * pad - FFT) // HOP) + 1
    looped = track[np.arange(-pad, (frames - 1) * HOP + FFT - pad) % count]
    index = np.arange(FFT)[None, :] + HOP * np.arange(frames)[:, None]
    spectra = [np.fft.rfft(looped[:, c][index] * window, axis=1).astype(np.complex64) for c in range(2)]
    # Masques communs aux deux canaux : l'image stéréo ne bouge pas
    level = np.sqrt(np.abs(spectra[0]) ** 2 + np.abs(spectra[1]) ** 2)
    held = median_filter(level, size=(HARMONIC_FRAMES, 1), mode="nearest") ** 2
    struck = median_filter(level, size=(1, PERCUSSIVE_BINS), mode="nearest") ** 2
    held_mask = held / (held + struck + 1e-12)
    frequency = np.maximum(np.fft.rfftfreq(FFT, 1.0 / RATE), 1.0)
    bright = np.clip(np.log2(frequency / CROSSOVER_HZ) / CROSSOVER_OCTAVES + 0.5, 0.0, 1.0)
    bright = bright * bright * (3.0 - 2.0 * bright)
    layers = []
    for mask in (held_mask * (1.0 - bright), held_mask * bright):
        layer = np.zeros((len(looped), 2), np.float32)
        for c in range(2):
            pieces = np.fft.irfft(spectra[c] * mask, FFT, axis=1).astype(np.float32) * window
            for start in range(FFT // HOP):   # trames d'un même groupe disjointes : ajoutées d'un bloc
                group = pieces[start::FFT // HOP]
                first = start * HOP
                layer[first:first + group.size, c] += group.reshape(-1)
        layers.append(layer[pad:pad + count] / (FFT / HOP / 2.0))
    return layers[0], track - layers[0] - layers[1], layers[1]


def build(name):
    track = read(SOURCE / (name + ".ogg"))
    paths = [OUT / "{}_{}.ogg".format(name, i) for i in range(3)]
    for path, layer in zip(paths, separate(track)):
        write(path, layer)
    # Contrôle sur les fichiers relus, tels que le jeu les jouera
    back = [read(path) for path in paths]
    if any(len(layer) != len(track) for layer in back):
        raise SystemExit("{} : longueurs {} au lieu de {}".format(name, [len(b) for b in back], len(track)))
    error = 10.0 * np.log10(np.mean((sum(back) - track) ** 2) / np.mean(track ** 2))
    levels = [loudness(back[0]), loudness(back[0] + back[1]), loudness(sum(back))]
    return "{:22s} écart {:6.1f} dB   calme {:6.1f}  pression {:6.1f}  plein {:6.1f} LUFS   {:.1f} Mo".format(
        name, error, *levels, sum(p.stat().st_size for p in paths) / 1e6)


def main():
    names = sys.argv[1:] or THEMES
    OUT.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(2) as pool:
        for line in pool.map(build, names):
            print(line, flush=True)


if __name__ == "__main__":
    main()

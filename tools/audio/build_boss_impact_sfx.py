#!/usr/bin/env python3
"""Sons d'impact au sol propres à chaque boss (audit des ondes de choc du 2026-12-13, constat P0-6).

Avant : un seul fichier, `boss_slam_1.wav`, pour TOUS les impacts des 4 boss. Ici, trois couches par impact et
trois variantes par boss, montées à partir des prises réelles CC0 déjà dans le jeu (aucun son de synthèse) :
  - attaque (0-40 ms) : la matière du boss (`imp_<boss>_*.ogg`, porte de forge, presse, cristal du Cadran, pas du crapaud) ;
  - corps grave (40-600 ms) : `boss_slam_1.wav` filtré sous 180 Hz et transposé par boss ;
  - queue (0,8-1,5 s) : grondement `boss_arrival_rumble_1.wav` (ou vapeur, cristal) qui s'éteint.
Plus trois sons d'appoint : le crochet du grappin qui se plante (clang sec), le départ de charge du Bélier (jet de
vapeur) et le souffle de chaque vague de la Fonte.
Usage : python3 tools/audio/build_boss_impact_sfx.py   (lit et écrit assets/audio/sfx/)
Sources et licences : assets/audio/CREDITS.md (fichiers d'origine).
"""
import os
import subprocess

import numpy as np

SR = 48000
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SFX = os.path.join(ROOT, "assets", "audio", "sfx")


def load(name):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(SFX, name), "-ac", "1", "-ar", str(SR),
                          "-f", "f32le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, dtype=np.float32).astype(np.float64)


def pitch(x, k):
    """Transpose de k (0,5 = une octave plus bas, deux fois plus long)."""
    n = int(len(x) / k)
    return np.interp(np.arange(n) * k, np.arange(len(x)), x)


def onepole(x, hz, high=False):
    a = np.exp(-2 * np.pi * hz / SR)
    y = np.empty_like(x)
    acc = 0.0
    for i, v in enumerate(x):
        acc = (1 - a) * v + a * acc
        y[i] = acc
    return x - y if high else y


def lowpass(x, hz):
    return onepole(onepole(x, hz), hz)


def highpass(x, hz):
    return onepole(onepole(x, hz, True), hz, True)


def trim(x, start_s, length_s, fade_s=0.25):
    a = int(start_s * SR)
    y = x[a:a + int(length_s * SR)].copy()
    f = min(int(fade_s * SR), len(y))
    if f > 0:
        y[-f:] *= np.linspace(1.0, 0.0, f) ** 2
    return y


def norm(x, peak=1.0):
    m = np.max(np.abs(x)) if len(x) else 0.0
    return x * (peak / m) if m > 0 else x


def mix(layers, total_s):
    """layers = [(signal, départ s, gain)] → somme normalisée à -1 dBFS, avec un limiteur doux."""
    out = np.zeros(int(total_s * SR))
    for sig, at, gain in layers:
        i = int(at * SR)
        n = min(len(sig), len(out) - i)
        if n > 0:
            out[i:i + n] += norm(sig[:n]) * gain
    out = np.tanh(out * 1.4) / np.tanh(1.4)
    return norm(out, 0.89)


def save(name, x):
    path = os.path.join(SFX, name)
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(SR), "-ac", "1", "-i", "-",
                    "-c:a", "libvorbis", "-q:a", "6", path], input=pcm, check=True)
    print("écrit", name, round(len(x) / SR, 2), "s")


def body(k, length=0.9):
    """Corps grave commun : l'impact générique, sous 180 Hz, transposé de k."""
    return trim(lowpass(pitch(load("boss_slam_1.wav"), k), 180.0), 0.0, length, 0.35)


def tail(name, k, start, length, hp=0.0):
    x = pitch(load(name), k)
    if hp > 0:
        x = highpass(x, hp)
    return trim(x, start, length, length * 0.6)


def main():
    rumble = "boss_arrival_rumble_1.wav"
    for v in range(3):
        drift = [1.0, 0.94, 1.06][v]
        # Contremaître : tôle et enclume (porte de forge, sa propre matière), grave très bas, grondement de halle
        save("boss_impact_contremaitre_%d.ogg" % (v + 1), mix([
            (highpass(trim(load("porte_coup_%d.wav" % (v + 1)), 0.0, 0.6, 0.3), 160.0), 0.0, 0.8),
            (trim(load("imp_contremaitre_%d.ogg" % (v + 1)), 0.0, 0.5, 0.2), 0.0, 0.55),
            (body(0.62 * drift, 1.0), 0.01, 1.0),
            (tail(rumble, 0.85 * drift, 0.2, 1.3), 0.12, 0.45),
        ], 1.5))
        # Grand Recycleur : cisaille et presse hydraulique, ferraille, souffle de soupape
        save("boss_impact_grand_recycleur_%d.ogg" % (v + 1), mix([
            (trim(load("bos_grand_recycleur_attack_press_1.wav"), 0.0, 0.7, 0.25) if v == 0 else
             pitch(trim(load("bos_grand_recycleur_attack_press_1.wav"), 0.0, 0.7, 0.25), drift), 0.0, 0.8),
            (trim(load("imp_grand_recycleur_%d.ogg" % (v + 1)), 0.0, 0.5, 0.2), 0.0, 0.6),
            (body(0.72 * drift, 0.8), 0.01, 0.95),
            (tail("recycleur_vapeur_1.wav", 1.0 * drift, 0.1, 1.0, 400.0), 0.15, 0.35),
        ], 1.4))
        # Astrarique : cristal et cloche fêlée (le Cadran), grave plus léger, queue de verre
        save("boss_impact_astrarique_%d.ogg" % (v + 1), mix([
            (highpass(trim(load("imp_astrarique_%d.ogg" % (v + 1)), 0.0, 0.9, 0.4), 300.0), 0.0, 0.75),
            (tail("bos_astrarique_attack_dial_1.wav", 1.0 * drift, 0.0, 1.3), 0.0, 0.6),
            (body(0.9 * drift, 0.5), 0.02, 0.6),
        ], 1.4))
        # Mère-Crachat : chair lourde et éclaboussure, grave mou, gargouillis
        save("boss_impact_mere_crachat_%d.ogg" % (v + 1), mix([
            (trim(load("mc_pas_%d.ogg" % (v + 1)), 0.0, 0.8, 0.3), 0.0, 0.9),
            (trim(load("imp_mere_crachat_%d.ogg" % (v + 1)), 0.0, 0.6, 0.25), 0.02, 0.6),
            (pitch(load("boss_projectile_impact_1.wav"), 0.8 * drift), 0.03, 0.45),
            (body(0.55 * drift, 0.8), 0.02, 0.85),
        ], 1.2))
    # Appoints
    save("boss_grappin_plante_1.ogg", mix([
        (highpass(trim(load("porte_coup_1.wav"), 0.0, 0.35, 0.2), 600.0), 0.0, 1.0),
        (trim(load("imp_contremaitre_2.ogg"), 0.0, 0.3, 0.15), 0.0, 0.5),
    ], 0.45))
    save("boss_charge_depart_1.ogg", mix([
        (tail("recycleur_vapeur_1.wav", 0.8, 0.0, 1.1, 250.0), 0.0, 0.9),
        (trim(load("ct_pas_1.ogg"), 0.0, 0.5, 0.2), 0.0, 0.7),
        (body(0.7, 0.5), 0.0, 0.6),
    ], 1.2))
    for v in range(2):
        save("boss_fonte_vague_%d.ogg" % (v + 1), mix([
            (tail("recycleur_vapeur_1.wav", [1.0, 0.9][v], 0.0, 0.9, 200.0), 0.0, 0.8),
            (pitch(load("explosion_%d.wav" % (v + 1)), 0.7), 0.0, 0.6),
            (body(0.6, 0.9), 0.0, 0.9),
        ], 1.3))


if __name__ == "__main__":
    main()

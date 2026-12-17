#!/usr/bin/env python3
"""Sons du mode PvP Débordement (lot 8, 2026-12-16) : TOUS PROVISOIRES.

Aucun son propre au mode n'existait : la Brèche jouait les sons de la porte de vague, l'écran de fin n'avait ni
défaite ni égalité. Ici, chaque son est monté à partir de prises réelles DÉJÀ dans le jeu (aucune synthèse, aucune
nouvelle source) : découpe, transposition, filtre, superposition. À remplacer après écoute par des prises de la
banque de Juan David.

  pvp_breach_open_1     la herse se lève : herse de la porte de vague (`gate_open`) plus grave + chaîne du treuil
  pvp_breach_close_1    la herse retombe : chaîne qui file (aiguë), porte de fer qui tombe, coup sourd dans le sol
  pvp_send_in_1         envoi reçu : un coup de tambour de guerre (`gate_announce`) et un gong bref (`stage_start`) aigu
  pvp_foreuse_danger_1  Foreuse en danger : trois coups d'avertisseur (bip de mèche grave) sur moteur forcé et vapeur
  pvp_foreuse_destroyed_1  Foreuse détruite : machine qui meurt (Recycleur), porte de fer qui s'effondre, grondement
  pvp_defeat_1          défaite : le cor de la victoire une quinte plus bas, étouffé, sur un gong grave
  pvp_draw_1            égalité : deux coups de cloche égaux (`wave_start`), le second sans résolution
  pvp_miniboss_warn_1   mini-boss en approche : grondement du sol qui enfle, grognement du Fissureur très grave
  pvp_miniboss_emerge_1 sortie de terre : éruption du Fissureur plus grave + coup sourd

Usage : python3 tools/audio/build_pvp_sfx.py   (lit et écrit assets/audio/sfx/). Déterministe.
Sources et licences : celles des fichiers d'origine (assets/audio/CREDITS.md). Dépendances : numpy, ffmpeg.
"""
import os
import subprocess
import wave

import numpy as np

SR = 48000
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SFX = os.path.join(ROOT, "assets", "audio", "sfx")
PEAK = 0.89   # -1 dBFS


def load(name):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(SFX, name), "-ac", "1", "-ar", str(SR),
                          "-f", "f32le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, dtype=np.float32).astype(np.float64)


def pitch(x, k):
    """Transpose de k (0,5 = une octave plus bas, deux fois plus long)."""
    n = int(len(x) / k)
    return np.interp(np.arange(n) * k, np.arange(len(x)), x)


def sweep(x, k_from, k_to):
    """Transposition qui glisse de k_from à k_to (chaîne qui accélère ou ralentit)."""
    n = int(len(x) / ((k_from + k_to) * 0.5))
    pos = np.cumsum(np.linspace(k_from, k_to, n))
    pos = pos[pos < len(x) - 1]
    return np.interp(pos, np.arange(len(x)), x)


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


def trim(x, start_s, length_s, fade_s=0.25, fade_in_s=0.005):
    a = int(start_s * SR)
    y = x[a:a + int(length_s * SR)].copy()
    f = min(int(fade_s * SR), len(y))
    if f > 0:
        y[-f:] *= np.linspace(1.0, 0.0, f) ** 2
    g = min(int(fade_in_s * SR), len(y))
    if g > 0:
        y[:g] *= np.linspace(0.0, 1.0, g)
    return y


def swell(x, power=2.0):
    """Enveloppe qui enfle du silence au plein volume."""
    return x * np.linspace(0.0, 1.0, len(x)) ** power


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
    f = int(0.12 * SR)
    out[-f:] *= np.linspace(1.0, 0.0, f)
    out = np.tanh(out * 1.3) / np.tanh(1.3)
    return norm(out, PEAK)


def save(name, x):
    with wave.open(os.path.join(SFX, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    print("écrit", name, round(len(x) / SR, 2), "s")


def main():
    gate_open = load("gate_open_1.wav")
    gate_announce = load("gate_announce_1.wav")
    chain = load("ct_chaine_loop.wav")
    slam = load("boss_slam_1.wav")
    rumble = load("boss_arrival_rumble_1.wav")
    door_fall = load("porte_chute_1.wav")
    steam = load("recycleur_vapeur_1.wav")
    motor = load("rec_moteur_loop.wav")
    beep = load("fuse_beep_1.wav")
    gong = load("stage_start_1.wav")
    bell = load("wave_start_1.wav")
    horn = load("victory_1.wav")
    machine_death = load("bos_grand_recycleur_death_1.wav")
    fissureur_voc = load("enemy_fissureur_voc_1.ogg")
    eruption = load("fissureur_eruption_1.wav")

    # Brèche qui s'ouvre : la herse monte (plus lourde que celle d'une porte de vague) au treuil
    save("pvp_breach_open_1.wav", mix([
        (pitch(gate_open, 0.84), 0.0, 1.0),
        (trim(sweep(chain, 0.7, 1.15), 0.2, 1.3, 0.5, 0.08), 0.05, 0.4),
        (trim(lowpass(pitch(slam, 0.7), 160.0), 0.0, 0.9, 0.5), 1.05, 0.55),
    ], 2.4))
    # Brèche qui se ferme : la chaîne file, la herse retombe et claque dans le sol
    save("pvp_breach_close_1.wav", mix([
        (trim(sweep(chain, 1.0, 1.7), 0.4, 0.75, 0.12, 0.05), 0.0, 0.5),
        (trim(pitch(door_fall, 1.12), 0.0, 1.9, 0.9), 0.55, 1.0),
        (trim(lowpass(pitch(slam, 0.62), 150.0), 0.0, 1.2, 0.6), 0.62, 0.9),
    ], 2.6))
    # Envoi reçu : un coup de tambour sec et un gong bref : « quelque chose arrive chez vous »
    save("pvp_send_in_1.wav", mix([
        (trim(pitch(gate_announce, 1.18), 0.0, 0.55, 0.3), 0.0, 1.0),
        (trim(highpass(pitch(gong, 1.5), 300.0), 0.0, 0.9, 0.7), 0.04, 0.5),
    ], 1.0))
    # Foreuse en danger : avertisseur à trois coups, moteur qui force, soupape
    horn_beep = trim(lowpass(np.tile(pitch(beep, 0.42), 2), 1800.0), 0.0, 0.2, 0.05)
    save("pvp_foreuse_danger_1.wav", mix([
        (horn_beep, 0.0, 0.9), (horn_beep, 0.3, 0.9), (horn_beep, 0.6, 1.0),
        (trim(pitch(motor, 1.35), 0.5, 1.2, 0.5, 0.1), 0.0, 0.45),
        (trim(highpass(steam, 500.0), 0.1, 0.9, 0.6, 0.05), 0.75, 0.4),
    ], 1.6))
    # Foreuse détruite : la machine meurt, la charpente tombe, le sol gronde
    save("pvp_foreuse_destroyed_1.wav", mix([
        (pitch(machine_death, 0.8), 0.0, 1.0),
        (trim(pitch(door_fall, 0.8), 0.0, 3.0, 1.4), 0.35, 0.8),
        (trim(lowpass(pitch(slam, 0.55), 140.0), 0.0, 1.6, 0.9), 0.4, 1.0),
        (trim(pitch(rumble, 0.7), 0.0, 3.2, 2.0, 0.3), 0.6, 0.6),
    ], 4.2))
    # Défaite : le cor de la victoire une quinte plus bas, étouffé, sur un gong grave
    save("pvp_defeat_1.wav", mix([
        (trim(lowpass(pitch(horn, 0.667), 1500.0), 0.15, 4.6, 2.6, 0.05), 0.1, 1.0),
        (trim(lowpass(pitch(gong, 0.6), 900.0), 0.0, 4.2, 3.0), 0.0, 0.7),
    ], 4.9))
    # Égalité : deux coups de cloche égaux, le second ne résout rien
    stroke = trim(pitch(bell, 0.84), 0.0, 2.2, 1.6)
    save("pvp_draw_1.wav", mix([
        (stroke, 0.0, 1.0),
        (stroke, 1.0, 1.0),
    ], 3.4))
    # Mini-boss en approche (2,5 s) : le sol gronde de plus en plus fort, le Fissureur grogne dessous
    save("pvp_miniboss_warn_1.wav", mix([
        (swell(trim(pitch(rumble, 0.75), 0.0, 2.6, 0.2, 0.2), 1.6), 0.0, 1.0),
        (trim(lowpass(pitch(fissureur_voc, 0.5), 700.0), 0.0, 1.4, 0.5, 0.05), 0.35, 0.55),
        (swell(trim(lowpass(pitch(motor, 0.5), 220.0), 1.0, 2.4, 0.2, 0.2), 2.0), 0.1, 0.5),
    ], 2.7))
    # Sortie de terre : l'éruption du Fissureur en plus gros
    save("pvp_miniboss_emerge_1.wav", mix([
        (pitch(eruption, 0.7), 0.0, 1.0),
        (trim(lowpass(pitch(slam, 0.6), 160.0), 0.0, 1.4, 0.8), 0.02, 0.9),
        (trim(lowpass(pitch(fissureur_voc, 0.62), 1200.0), 0.0, 1.2, 0.5), 0.25, 0.5),
    ], 3.2))


if __name__ == "__main__":
    main()

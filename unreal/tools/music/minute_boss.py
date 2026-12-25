#!/usr/bin/env python3
"""Une minute de Contremaître, musique seule, avec toutes les baisses du jeu à la fois : annonces, vie basse, pont, pause.

  python3 unreal/tools/music/minute_boss.py [dossier des couches] [--somme] [--sortie fichier.wav]
--somme : ce qui se passerait si chaque baisse s'ajoutait (repère d'avant). Les règles recopiées ici viennent de
FBSMusicPush, FBSWorldSoundRules et FBSMusicModel ; l'essai BestSlayer.Audio.Mixage.LesBaissesNeSAdditionnentPas tient les vraies.
"""
import argparse
import json
from pathlib import Path

import numpy as np
import soundfile as sf

from banc import RATE, loudness

ROOT = Path(__file__).resolve().parents[3]
CUES = json.loads((ROOT / "unreal/BestSlayer/Data/audio_cues.json").read_text(encoding="utf-8"))["audio_overlay"]
SCORE, PUSH, LOW = CUES["music_score"], CUES["music_push"], CUES["low_life_filter"]
OPEN, PAUSE_HZ, DT = 20000.0, 900.0, 0.01
# Le moment choisi pour que tout tombe ensemble : le pont, puis la mêlée à vie basse, puis la pause, puis la dernière phase
START_BAR, MELEE, LOW_LIFE, PAUSE, LAST = 30, (24.0, 40.0), (30.0, 40.0), (43.0, 48.0), 48.0
MOMENTS = [("combat, phase 1", 2, 20), ("pont, phase 1", 21.5, 24), ("pont et mêlée", 25.5, 29.5), ("pont, mêlée, vie basse", 31, 37),
           ("pause", 44, 47.5), ("dernière phase", 49, 60)]


def push_db(times):
    """Creux des annonces : une attaque toutes les 1,8 s (annonce P1, geste, frappe sans creux)."""
    now = spent = hold = 0.0
    out, strike = [], 0.0
    budget = PUSH["budget_db_s"]
    for t in times:
        if t >= strike:
            hold, strike = (PUSH["attack_ms"] + PUSH["hold_ms"]) / 1000, strike + 1.8
        hold = max(hold - DT, 0)
        share = min(max(1 - (spent - budget * 0.5) / budget, 0), 1)
        goal = PUSH["p1_db"] * share if hold > 0 else 0.0
        depth = max(-PUSH["p1_db"] * (1 if goal < now else max(share, 0.2)), 0.1)
        step = depth * DT * 1000 / (PUSH["attack_ms"] if goal < now else PUSH["release_ms"])
        now = max(now - step, goal) if goal < now else min(now + step, goal)
        spent = max(spent + (-now - spent / PUSH["budget_s"]) * DT, 0)
        out.append(now)
    return np.array(out)


def lowpass(x, hz):
    """Passe-bas du deuxième ordre dont la coupure bouge, par blocs fondus."""
    size, hop = 2048, 512
    window = np.sqrt(np.hanning(size + 1)[:size])[:, None]
    f = np.fft.rfftfreq(size, 1 / RATE)
    padded = np.concatenate([x, np.zeros((size, 2))])
    out = np.zeros_like(padded)
    for k in range(0, len(x), hop):
        gain = 1 / np.sqrt(1 + (f / hz[min(k + size // 2, len(hz) - 1)]) ** 4)
        out[k:k + size] += np.fft.irfft(np.fft.rfft(padded[k:k + size] * window, axis=0) * gain[:, None], size, axis=0) * window / 2
    return out[:len(x)]


def play(folder, stacked, theme="boss_contremaitre"):
    load = lambda name: [sf.read(folder / "{}_{}.ogg".format(name, k), dtype="float32")[0] for k in range(3)]      # noqa: E731
    layers = load(theme)
    n, bar = 60 * RATE, 240 / SCORE["tempo"][theme]["bpm"]
    t = np.arange(n) / RATE
    at = (np.arange(n) + int(START_BAR * bar * RATE)) % len(layers[0])
    during = lambda span, fade: np.interp(t, [span[0], span[0] + fade, span[1], span[1] + fade], [0, 1, 1, 0])     # noqa: E731
    melee, pause, last = 0.0 if stacked else during(MELEE, 2.0), during(PAUSE, 0.4), np.interp(t, [LAST, LAST + 0.4], [0, 1])
    out = np.zeros((n, 2))
    for k, layer in enumerate(layers):
        first = SCORE["boss_first"][k]
        gain = first + (1 - first) * np.maximum(melee, last)
        gain = gain * (1 - pause) + SCORE["break"][k] * pause
        out += layer[at] * gain[:, None]
    end = theme + "_final"
    if not stacked and (folder / (end + "_0.ogg")).exists():      # la dernière phase a sa propre piste, prise sur son premier temps
        size = n - int(LAST * RATE)
        shift = 10 ** ((SCORE["theme_gain_db"].get(end, 0) - SCORE["theme_gain_db"][theme]) / 20)
        out *= np.interp(t, [LAST - 0.25, LAST], [1, 0])[:, None]
        out[-size:] += sum(load(end))[:size] * shift
    closed = during(LOW_LIFE, LOW["ramp_s"])
    hz = OPEN * (LOW["hz"] / OPEN) ** closed
    grid = np.arange(0, 60, DT)
    dip = np.interp(t, grid, push_db(grid)) * (t < PAUSE[0])
    if stacked:
        hz = np.minimum(hz, OPEN * (PAUSE_HZ / OPEN) ** pause)
    else:
        dip = dip * (1 + (LOW["push_share"] - 1) * closed) + LOW["music_db"] * closed
    return lowpass(out * 10 ** (dip / 20)[:, None], hz) * 10 ** (SCORE["theme_gain_db"][theme] / 20)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("dossier", nargs="?", type=Path, default=ROOT / "unreal/BestSlayer/Audio/music")
    parser.add_argument("--somme", action="store_true")
    parser.add_argument("--sortie", type=Path)
    args = parser.parse_args()
    sound = play(args.dossier, args.somme)
    base = None
    for label, a, b in MOMENTS:
        level = loudness(sound[int(a * RATE):int(b * RATE)].astype(np.float32))
        base = level if base is None else base
        print("{:24s} {:6.1f} LUFS  {:+5.1f}".format(label, level, level - base))
    print("{:24s} {:6.1f} LUFS".format("la minute entière", loudness(sound.astype(np.float32))))
    if args.sortie:
        sf.write(args.sortie, sound, RATE)

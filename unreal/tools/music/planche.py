#!/usr/bin/env python3
"""Planche d'écoute : avant puis après, en 90 s au plus, au niveau où le jeu joue (curseur Musique commun retiré).

  python3 unreal/tools/music/planche.py <dossier des anciennes couches> <sortie.mp3>
Anciennes couches : git show <commit>:unreal/BestSlayer/Audio/music/<thème>_<i>.ogg
Trois bips courts séparent « avant » et « après » ; un bip sépare les scènes. Le plan minuté s'affiche.
"""
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

from banc import RATE, band, loudness, peak_limit

ROOT = Path(__file__).resolve().parents[3]
AUDIO = ROOT / "unreal/BestSlayer/Audio"
SCORE = json.loads((ROOT / "unreal/BestSlayer/Data/audio_cues.json").read_text(encoding="utf-8"))["audio_overlay"]["music_score"]
OLD_BREAK, OLD_FULL, OLD_GAIN = (1.0, 0.25, 0.35), (1.0, 1.0, 1.0), 3.0     # réglages d'avant (arènes : +3 dB)


def read(path):
    return sf.read(path, dtype="float32")[0]


def db(value):
    return 10 ** (value / 20)


def climb(layers, start, seconds, states, fade=1.2):
    """Extrait dont les couches passent d'un état à l'autre : states = [(instant, gains)]."""
    t = np.arange(int(seconds * RATE)) / RATE
    out = np.zeros((len(t), 2), np.float32)
    begin = int(start * RATE)
    for k, layer in enumerate(layers):
        xs, ys = [0.0], [states[0][1][k]]
        for (at, g), (_, previous) in zip(states[1:], states[:-1]):
            xs += [at, at + fade]
            ys += [previous[k], g[k]]
        gain = np.interp(t, xs, ys)
        piece = layer[np.arange(begin, begin + len(t)) % len(layer)]
        out += piece * gain[:, None].astype(np.float32)
    return edges(out)


def edges(x, a=0.02, b=0.35):
    x = x.copy()
    n, m = int(a * RATE), int(b * RATE)
    x[:n] *= np.linspace(0, 1, n)[:, None]
    x[-m:] *= np.linspace(1, 0, m)[:, None]
    return x


def beep(times):
    out = np.zeros((int((0.16 * times + 0.4) * RATE), 2), np.float32)
    t = np.arange(int(0.07 * RATE)) / RATE
    for i in range(times):
        at = int((0.2 + 0.16 * i) * RATE)
        out[at:at + len(t)] += (0.12 * np.sin(2 * np.pi * 1000 * t) * np.hanning(len(t)))[:, None].astype(np.float32)
    return out


def main():
    old, target = Path(sys.argv[1]), Path(sys.argv[2])
    new = lambda name: [read(AUDIO / "music" / "{}_{}.ogg".format(name, i)) for i in range(3)]        # noqa: E731
    was = lambda name: [read(old / "{}_{}.ogg".format(name, i)) for i in range(3)]                    # noqa: E731
    sfx = lambda name: read(AUDIO / "sfx" / (name + ".ogg"))                                          # noqa: E731
    parts = []

    def scene(text, samples, gain=0.0):
        parts.append((text, samples * db(gain)))
        parts.append((None, beep(1)))

    before, after = was("arena_fonderie_a"), new("arena_fonderie_a")
    then = climb(before, 20, 8, [(0, OLD_BREAK), (4, OLD_FULL)])
    then[:4 * RATE] = band(then, high=900)[:4 * RATE]     # l'ancien passe-bas de la pause
    scene("AVANT, Fonderie : pause des cartes, puis plus fort du combat", then, OLD_GAIN)
    loop = was("boss_astrarique")
    size = len(loop[0]) / RATE
    scene("AVANT, Astrarique : la boucle se referme (trou)", climb(loop, size - 3, 5, [(0, OLD_FULL)]))
    parts.append((None, beep(3)))
    scene("APRÈS, Fonderie : même passage", climb(after, 20, 10, [(0, SCORE["break"]), (4, SCORE["wave"]), (6, (1, 1, 1))]))
    loop = new("boss_astrarique")
    size = len(loop[0]) / RATE
    scene("APRÈS, Astrarique : la boucle se referme", climb(loop, size - 3, 5, [(0, (1, 1, 1))]), 1.0)
    boss, bar = new("boss_contremaitre"), 240 / 113.0
    # Arrivée du Contremaître : le motif, puis son thème sur son premier temps
    hold = SCORE["boss_hold_s"]["contremaitre"]
    theme = climb(boss, 0, 6, [(0, SCORE["boss_intro"]), (2.12, (1, 1, 1))], 0.05) * db(1.0)
    sting = sfx("ue_mus_boss_contremaitre")
    entry = np.zeros((int((hold + 6) * RATE), 2), np.float32)
    entry[:len(sting)] += sting[:len(entry)]
    entry[int(hold * RATE):int(hold * RATE) + len(theme)] += theme[:len(entry) - int(hold * RATE)]
    scene("APRÈS, arrivée du Contremaître : motif, puis thème", edges(entry))
    scene("APRÈS, Contremaître, tour 2 : la batterie s'arrête, la forge mène", climb(boss, 20 * bar, 5, [(0, (1, 1, 1))]), 1.0)
    scene("APRÈS, Contremaître, tour 3 : le pont respire, puis la mêlée arrive", climb(boss, 39 * bar, 9, [(0, SCORE["boss_first"]), (4.2, (1, 1, 1))]), 1.0)
    # Dernière phase, comme dans le jeu : une mesure du thème, la batterie coupe sous le motif, la fin part sur la barre d'après
    for boss_id, seconds in (("contremaitre", 7.0), ("astrarique", 6.0)):
        name, end = "boss_" + boss_id, "boss_{}_final".format(boss_id)
        step = 240 / SCORE["tempo"][name]["bpm"]
        out = np.zeros((int((2 * step + seconds) * RATE), 2), np.float32)
        old_part = climb(new(name), 8 * step, 2 * step, [(0, SCORE["boss_first"]), (step, SCORE["break"])], SCORE["cut_fade_s"]) * db(SCORE["theme_gain_db"][name])
        out[:len(old_part)] += old_part
        for at, sound in ((step, sfx("ue_mus_finale_" + boss_id)),
                          (2 * step, climb(new(end), 0, seconds, [(0, (1, 1, 1))]) * db(SCORE["theme_gain_db"][end]))):
            k = int(at * RATE)
            out[k:k + len(sound)] += sound[:len(out) - k]
        scene("APRÈS, dernière phase, {} : le motif, puis sa musique de fin".format(boss_id.replace("ai", "aî")), edges(out))
    scene("APRÈS, ultime prêt", edges(sfx("ue_mus_ultime_0")), -2.0)
    scene("APRÈS, victoire (début)", edges(read(AUDIO / "music/bs_victoire.ogg")[:int(7 * RATE)], b=1.5), 1.0)
    out, at = [], 0.0
    for text, samples in parts[:-1]:
        if text:
            print("{:5.1f} s  {:6.1f} LUFS  {}".format(at, loudness(samples), text))
        out.append(samples)
        at += len(samples) / RATE
    full = peak_limit(np.concatenate(out), -1.0)
    print("total {:.1f} s".format(len(full) / RATE))
    assert len(full) / RATE <= 90.0
    target.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "f32le", "-ac", "2", "-ar", str(RATE), "-i", "-", "-c:a", "libmp3lame",
                    "-b:a", "192k", "-metadata", "title=Best Slayer, musique : avant puis après", str(target)], check=True,
                   input=full.astype(np.float32).tobytes())


if __name__ == "__main__":
    main()

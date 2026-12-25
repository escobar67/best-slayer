#!/usr/bin/env python3
"""Rend toute la musique propre à Unreal : couches des dix thèmes de combat, hub, fins de partie et motifs courts.

  python3 -m venv /tmp/bs-musique/venv && /tmp/bs-musique/venv/bin/pip install numpy scipy soundfile
  /tmp/bs-musique/venv/bin/python unreal/tools/music/construire.py [thème… | hub | motifs]     puis controle.py

Sources : assets/audio/music (pistes CC0 du jeu Godot, jamais modifiées) et deux banques de prises CC0 (banc.py, 2 Go téléchargés
une fois). Sorties : unreal/BestSlayer/Audio/music/*.ogg et Audio/sfx/ue_mus_*.ogg, importées par import_audio.py.
"""
import fcntl      # Linux et macOS
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

import banc
import couches
import motif

ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "assets/audio/music"
OUT = ROOT / "unreal/BestSlayer/Audio"


def write(path, samples, quality="4"):
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "f32le", "-ac", "2", "-ar", str(banc.RATE), "-i", "-",
                    "-c:a", "libvorbis", "-q:a", quality, "-map_metadata", "-1", str(path)],
                   check=True, input=samples.astype(np.float32).tobytes())


def read(name):
    samples, _ = sf.read(SOURCE / (name + ".ogg"), dtype="float32")
    return samples


def theme(name):
    layers, partition, _ = couches.compose(read(couches.THEMES[name].get("source", name)), couches.THEMES[name])
    for i, layer in enumerate(layers):
        write(OUT / "music" / "{}_{}.ogg".format(name, i), layer)
    keep_score(name, partition.notes)
    print(name, "motif :", [(q["bar"], q["move"], len(q["notes"]), q["score"]) for q in partition.quotes], flush=True)


def keep_score(name, notes):
    """Notes ajoutées, relues par controle.py. Verrou : deux rendus peuvent tourner ensemble."""
    with open(Path(__file__).parent / "partitions.json", "a+", encoding="utf-8") as book:
        fcntl.flock(book, fcntl.LOCK_EX)
        book.seek(0)
        text = book.read()
        scores = json.loads(text) if text else {}
        scores[name] = notes
        book.truncate(0)
        book.write("{\n" + ",\n".join("{}: {}".format(json.dumps(k), json.dumps(scores[k], separators=(",", ":"))) for k in sorted(scores)) + "\n}\n")


def hub():
    track = read("hub")
    chant, breath, places = motif.hub(track)
    level = banc.loudness(track)
    for i, (layer, relative) in enumerate(((track, 0.0), (chant, -4.0), (breath, -11.0))):
        write(OUT / "music" / "hub_{}.ogg".format(i), layer if i == 0 else banc.peak_limit(
            layer * 10 ** ((level + relative - banc.loudness(layer)) / 20), -6.0, circular=True))
    print("hub", places, flush=True)


def motifs():
    for boss_id, (tonic, bpm, last) in motif.BOSS.items():
        write(OUT / "sfx" / "ue_mus_boss_{}.ogg".format(boss_id), banc.master(motif.boss(tonic, 60 / bpm, last), -13.0), "5")
        write(OUT / "sfx" / "ue_mus_phase_{}.ogg".format(boss_id), banc.master(motif.phase(tonic, 60 / bpm), -13.5), "5")
        write(OUT / "sfx" / "ue_mus_finale_{}.ogg".format(boss_id), banc.master(motif.finale(motif.FINALES[boss_id], 60 / bpm), -13.0), "5")
    for tonic in motif.TONIQUES:
        write(OUT / "sfx" / "ue_mus_ultime_{}.ogg".format(tonic), banc.master(motif.ultime(tonic), -17.0), "5")
    for name, make, lufs in (("bs_victoire", motif.victoire, -14.0), ("bs_defaite", motif.defaite, -16.0), ("bs_egalite", motif.egalite, -15.0)):
        write(OUT / "music" / (name + ".ogg"), banc.master(make(), lufs), "5")
    print("motifs rendus", flush=True)


def main():
    banc.fetch()
    names = sys.argv[1:] or [*couches.THEMES, "hub", "motifs"]
    for name in names:
        {"hub": hub, "motifs": motifs}.get(name, lambda: theme(name))()


if __name__ == "__main__":
    main()

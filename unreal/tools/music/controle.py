#!/usr/bin/env python3
"""Contrôle rejouable de la musique propre à Unreal, sur les fichiers livrés (unreal/BestSlayer/Audio) et leurs réglages
(audio_cues.json > audio_overlay > music_score). Sort en erreur si une règle tombe.

Par thème : durée en mesures entières ; raccord de boucle dans la dynamique du morceau, sans clic ; écart de sonie de la pause au
plus fort (6 LU au moins) ; aigu gardé à la pause ; crête du mélange ; notes ajoutées déjà présentes dans la piste ; frappes
ajoutées calées sur celles de la piste.
Motifs : les notes attendues dominent à l'instant attendu.

Lancer : python3 unreal/tools/music/controle.py [thème…] [--json sortie.json]      (numpy, scipy, soundfile, ffmpeg)
"""
import json
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

import motif
from banc import RATE, loudness
from couches import THEMES, onsets, salience

ROOT = Path(__file__).resolve().parents[3]
AUDIO = ROOT / "unreal/BestSlayer/Audio"
SCORE = json.loads((ROOT / "unreal/BestSlayer/Data/audio_cues.json").read_text(encoding="utf-8"))["audio_overlay"]["music_score"]
QUIET_DB = 15.0      # sous la médiane : un trou


def read(path):
    samples, rate = sf.read(path, dtype="float32")
    assert rate == RATE, path
    return samples if samples.ndim == 2 else np.repeat(samples[:, None], 2, 1)


def frames_db(samples, seconds=0.05):
    size = int(seconds * RATE)
    power = (samples[:len(samples) // size * size] ** 2).mean(1).reshape(-1, size).mean(1)
    return 10 * np.log10(power + 1e-10)


def seam(samples):
    """(s de trou au raccord, creux au raccord par rapport à la médiane en dB, saut d'échantillon par rapport au 99,9e centile)."""
    level = frames_db(samples)
    median = np.median(level)
    around = np.concatenate([level[-40:], level[:40]])
    jump = np.abs(samples[0] - samples[-1]).max()
    usual = np.percentile(np.abs(np.diff(samples[::1], axis=0)).max(1), 99.9)
    return float((around < median - QUIET_DB).sum() * 0.05), float(around.min() - median), float(jump / max(usual, 1e-9))


def bright(samples):
    """Part d'énergie au-dessus de 2,5 kHz (dB)."""
    size, total, high = 8192, 0.0, 0.0
    f = np.fft.rfftfreq(size, 1 / RATE)
    for start in range(0, len(samples) - size, size * 4):
        p = np.abs(np.fft.rfft(samples[start:start + size].mean(1) * np.hanning(size))) ** 2
        total += p.sum()
        high += p[f > 2500].sum()
    return 10 * np.log10(high / total + 1e-12)


def foreign_share(track, layer, beats):
    """Part (0 à 1) des hauteurs de la couche que la piste ne joue pas au même moment."""
    ours, _ = salience(layer, beats)
    theirs, _ = salience(track, beats)
    out = ours * (theirs < 0.12)
    return float(out.sum() / max(ours.sum(), 1e-9))


def lag_ms(track, layer):
    """Avance ou retard des frappes ajoutées sur celles de la piste (ms), au plus près de zéro."""
    a, rate = onsets(track)
    b, _ = onsets(layer)
    n = min(len(a), len(b))
    a, b = a[:n] - a[:n].mean(), b[:n] - b[:n].mean()
    lags = np.arange(-14, 15)
    values = [float(np.dot(a[20:-20], np.roll(b, -k)[20:-20])) for k in lags]
    return float(lags[int(np.argmax(values))] * 1000 / rate), float(max(values) / np.sqrt((a ** 2).sum() * (b ** 2).sum()))


def theme_report(name):
    theme = THEMES[name]
    layers = [read(AUDIO / "music" / "{}_{}.ogg".format(name, i)) for i in range(3)]
    if len({len(l) for l in layers}) != 1:
        return {"errors": ["couches de durées différentes"]}
    mix = lambda gains: sum(l * g for l, g in zip(layers, gains))   # noqa: E731
    full = mix((1, 1, 1))
    tempo = SCORE["tempo"][name]["bpm"]
    bars = len(full) / RATE * tempo / 240.0
    hole, dip, click = seam(full)
    pause_hole, pause_dip, _ = seam(mix(SCORE["break"]))
    states = {k: round(loudness(mix(g)), 1) for k, g in
              (("pause", SCORE["break"]), ("vague calme", SCORE["wave"]), ("plein", (1, 1, 1)))}
    original = read(ROOT / "assets/audio/music" / (name + ".ogg"))
    sheen = bright(mix(SCORE["break"])) - bright(original)
    beats = np.arange(theme["bars"] * 4 + 1) * 60.0 / theme["bpm"]
    size = int(theme["bars"] * 240.0 / theme["bpm"] * RATE)
    foreign = foreign_share(layers[0][:size], layers[2][:size], beats)
    lag, tight = lag_ms(layers[0][:size] + 0.5 * layers[1][:size], layers[1][:size] - 0.0)
    out = {"duree_s": round(len(full) / RATE, 2), "mesures": round(bars, 3), "bpm": tempo, "trou_s": hole, "creux_dB": round(dip, 1),
           "creux_pause_dB": round(pause_dip, 1), "clic": round(click, 2), "sonie": states, "montee_LU": round(states["plein"] - states["pause"], 1),
           "aigu_pause_dB": round(sheen, 1), "crete": round(float(np.abs(full).max()), 3), "notes_etrangeres": round(foreign, 3),
           "decalage_ms": round(lag, 1)}
    rules = ((abs(bars - round(bars)) < 0.002, "durée hors mesure"), (hole == 0 and pause_hole == 0, "trou au raccord"),
             (dip > -10, "creux au raccord"), (click < 1.5, "clic au raccord"), (out["montee_LU"] >= 6.0, "montée sous 6 LU"),
             (sheen > -3.0, "pause ternie"), (out["crete"] <= 1.0, "écrêtage"), (foreign < 0.2, "notes étrangères"),
             (abs(lag) <= 25, "forge décalée"))
    out["errors"] = [text for ok, text in rules if not ok]
    return out


def hub_report():
    """Le hub n'a pas de batterie : seulement les durées, le raccord et la crête, aux niveaux du menu."""
    layers = [read(AUDIO / "music" / "hub_{}.ogg".format(i)) for i in range(3)]
    if len({len(l) for l in layers}) != 1:
        return {"errors": ["couches de durées différentes"]}
    mixed = sum(l * g for l, g in zip(layers, SCORE["menu"]))
    hole, dip, click = seam(mixed)
    rules = ((hole == 0, "trou au raccord"), (dip > -10, "creux au raccord"), (click < 1.5, "clic au raccord"),
             (np.abs(mixed).max() <= 1.0, "écrêtage"))
    return {"duree_s": round(len(mixed) / RATE, 2), "trou_s": hole, "creux_dB": round(dip, 1), "clic": round(click, 2),
            "LUFS": round(loudness(mixed), 1), "errors": [text for ok, text in rules if not ok]}


def motif_report(name, tonic, notes, starts, low=45, high=92):
    """À chaque départ de note, la classe attendue est-elle parmi les deux plus fortes (énergie de toutes ses octaves),
    jusqu'à la note suivante ? À l'égalité, le motif est à gauche et son miroir à droite : on lit l'oreille gauche."""
    path = next(p for p in (AUDIO / "sfx" / (name + ".ogg"), AUDIO / "music" / (name + ".ogg")) if p.exists())
    stereo = read(path)
    samples = np.pad(stereo[:, 0] if name == "bs_egalite" else stereo.mean(1), (0, RATE))
    f = np.fft.rfftfreq(65536, 1 / RATE)
    midi = 69 + 12 * np.log2(np.maximum(f, 1) / 440)
    heard = 0
    for i, (n, at) in enumerate(zip(notes, starts)):
        end = min(starts[i + 1] if i + 1 < len(starts) else at + 0.45, at + 0.45)
        piece = samples[int((at + 0.01) * RATE):int(end * RATE)]
        spectrum = np.abs(np.fft.rfft(piece * np.hanning(len(piece)), 65536))
        table = np.array([sum(spectrum[np.abs(midi - m) < 0.35].max() ** 2 for m in range(low, high) if m % 12 == k) for k in range(12)])
        heard += int((tonic + n) % 12 in np.argsort(-table)[:2])
    ok = heard >= len(notes) * 0.75
    return {"duree_s": round(len(stereo) / RATE, 2), "notes_entendues": "{}/{}".format(heard, len(notes)), "LUFS": round(loudness(stereo), 1),
            "crete": round(float(np.abs(stereo).max()), 2), "errors": [] if ok else ["motif noyé"]}


def main():
    args = sys.argv[1:]
    output = None
    if "--json" in args:
        k = args.index("--json")
        output = args[k + 1]
        del args[k:k + 2]
    report = {}
    for name in args or THEMES:
        if name in THEMES:
            report[name] = theme_report(name)
            print(name, json.dumps(report[name], ensure_ascii=False), flush=True)
    if not args or "hub" in args:
        report["hub"] = hub_report()
        print("hub", json.dumps(report["hub"], ensure_ascii=False), flush=True)
    if not args or "motifs" in args:
        for name, spec in motif.LIVRES.items():
            report[name] = motif_report(name, *spec)
            print(name, json.dumps(report[name], ensure_ascii=False), flush=True)
    if output:
        Path(output).write_text(json.dumps(report, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    bad = [n for n, r in report.items() if r["errors"]]
    print("musique : {} contrôlés, {} en défaut {}".format(len(report), len(bad), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

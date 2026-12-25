#!/usr/bin/env python3
"""Contrôle rejouable de la musique propre à Unreal, sur les fichiers livrés (unreal/BestSlayer/Audio) et leurs réglages
(audio_cues.json > audio_overlay > music_score). Sort en erreur si une règle tombe.

Par thème : durée en mesures entières ; raccord de boucle dans la dynamique du morceau, sans clic ; écart de sonie de la pause au
plus fort (6 LU au moins) ; aigu gardé à la pause ; crête du mélange ; notes ajoutées déjà présentes dans la piste ; forge isolée
à 8 ms au plus de la piste d'origine, en tout et par phrase ; pas de demi-ton tenu entre deux voix ajoutées, ni dans la partition
(partitions.json, écrite par construire.py) ni dans le son ; tours d'un même thème différents ; pas de marche de timbre au raccord ;
raccord sans marche à 1 s ni à 0,25 s ; pont en retrait en première phase, plein en mêlée ; dernière phase différente du thème.
Motifs : les notes attendues dominent à l'instant attendu.

Lancer : python3 unreal/tools/music/controle.py [thème…] [--json sortie.json]      (numpy, scipy, soundfile, ffmpeg)
"""
import json
import sys
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.ndimage import uniform_filter1d

import motif
from banc import RATE, loudness
import couches
from couches import THEMES, salience

ROOT = Path(__file__).resolve().parents[3]
AUDIO = ROOT / "unreal/BestSlayer/Audio"
SCORE = json.loads((ROOT / "unreal/BestSlayer/Data/audio_cues.json").read_text(encoding="utf-8"))["audio_overlay"]["music_score"]
PARTITIONS = json.loads((Path(__file__).parent / "partitions.json").read_text(encoding="utf-8")) if (Path(__file__).parent / "partitions.json").exists() else {}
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


def source_of(name):
    """La piste d'origine, coupée et calée comme le rendu, premier tour : (boucle, parties tenues, coups)."""
    theme = couches.THEMES[name]
    size = int(theme["bars"] * 240.0 / theme["bpm"] * RATE)
    return tuple(x[:size] for x in couches.prepare(read(ROOT / "assets/audio/music" / (theme.get("source", name) + ".ogg")), theme)[:3])


def forge_alone(layers, source, theme):
    """La forge sans la batterie de la piste, sur le premier tour : couche 1 moins la part de coups, au gain lu sur la couche 0."""
    _, held, hits = source
    size, window = len(held), int(0.1 * RATE)
    kept = theme.get("base_drums", couches.DRUMS_IN_BASE)
    base = held + kept * hits
    gain = uniform_filter1d((layers[0][:size] * base).mean(1), window) / np.maximum(uniform_filter1d((base ** 2).mean(1), window), 1e-7)
    return layers[1][:size] - (1 - kept) * hits * gain[:, None]


def lags_ms(track, forge, theme):
    """Avance (moins) ou retard de la forge sur la piste d'origine, en ms : en tout, et le pire par phrase de 8 mesures assez marquée."""
    a, rate = couches.attacks(track)
    b, _ = couches.attacks(forge)
    whole, _ = couches.lag_of(a, b, rate)
    size, parts = 8 * 240.0 / theme["bpm"] * rate, []
    for k in range(theme["bars"] // 8):
        late, alike = couches.lag_of(a[int(k * size):int((k + 1) * size)], b[int(k * size):int((k + 1) * size)], rate)
        if alike >= 0.15:
            parts.append(late)
    return whole * 1000, max(parts, key=abs, default=0.0) * 1000


def rubs(notes, seconds):
    """Part du temps où deux notes ajoutées tiennent ensemble à 1, 11 ou 13 demi-tons (croisement de 0,12 s toléré)."""
    marks = np.zeros((12, int(seconds * 100) + 1), np.int32)
    for midi, begin, length in notes:
        for part in ((begin, begin + length - 0.12),):
            marks[midi % 12, int(part[0] * 100):max(int(part[1] * 100), int(part[0] * 100))] = 1
    return float(((marks * np.roll(marks, 1, axis=0)).sum(0) > 0).mean())


def rubs_heard(layer, beats):
    """Même question posée au son de la couche 2 : demi-mesures où deux classes voisines dépassent 0,45 du plus fort."""
    table, _ = salience(layer, beats)
    strong = table >= 0.45
    return float((strong & np.roll(strong, 1, axis=1)).any(1).mean())


def color_step(samples, bar, seconds=1.0):
    """(écart moyen de spectre entre ce qui précède et ce qui suit la reprise (seconds), 90e centile des autres barres), en dB sur 12 bandes."""
    size = int(seconds * RATE)
    f = np.fft.rfftfreq(8192, 1 / RATE)
    edges = np.searchsorted(f, np.geomspace(60, 12000, 13))
    def color(first):
        x = samples[np.arange(first, first + size) % len(samples)].mean(1)
        power = sum(np.abs(np.fft.rfft(x[k:k + 8192] * np.hanning(8192))) ** 2 for k in range(0, size - 8191, 4096))
        return 10 * np.log10(np.array([power[a:b].sum() for a, b in zip(edges[:-1], edges[1:])]) + 1e-9)
    marks = [int(k * bar * RATE) for k in range(int(round(len(samples) / RATE / bar)))]
    steps = [float(np.abs(color(m) - color(m - size)).mean()) for m in marks]
    return [round(steps[0], 1), round(float(np.percentile(steps[1:], 90)), 1)]


def bridge_lufs(mix, name, theme):
    """Sonie (LUFS) du pont et du reste du thème, en première phase et toutes couches pleines (mêlée)."""
    scenes = couches.scenes_of(name, theme["bars"] * theme.get("passes", 1))
    if "pont" not in scenes:
        return {}
    size = 240.0 / theme["bpm"] * RATE
    def level(samples, inside):
        return round(loudness(np.concatenate([samples[int(k * size):int((k + 1) * size)] for k, kind in enumerate(scenes) if (kind == "pont") == inside])), 1)
    return {label: [level(mix(gains), True), level(mix(gains), False)] for label, gains in (("première phase", SCORE["boss_first"]), ("plein", (1, 1, 1)))}


def grain(samples, theme, turn, count):
    """32 bandes par double croche sur count doubles croches d'un tour, moyenne de chaque bande retirée (dB)."""
    step = 15.0 / theme["bpm"] * RATE
    f = np.fft.rfftfreq(4096, 1 / RATE)
    edges = np.searchsorted(f, np.geomspace(50, 14000, 33))
    rows = []
    for k in range(count):
        begin = int((turn * theme["bars"] * 16 + k) * step)
        piece = samples[begin:begin + min(int(step), 4096)].mean(1)
        power = np.abs(np.fft.rfft(piece * np.hanning(len(piece)), 4096)) ** 2
        rows.append([power[a:max(b, a + 1)].sum() for a, b in zip(edges[:-1], edges[1:])])
    rows = 10 * np.log10(np.array(rows) + 1e-6)
    return rows - rows.mean(0)


def alike(one, two):
    return round(float((one * two).sum() / np.sqrt((one ** 2).sum() * (two ** 2).sum())), 2)


def turns_alike(samples, theme):
    """Ressemblance des tours d'un thème, deux à deux (corrélation des grains)."""
    turns = [grain(samples, theme, t, theme["bars"] * 16) for t in range(theme.get("passes", 1))]
    return [alike(a, b) for i, a in enumerate(turns) for b in turns[i + 1:]]


def finale_alike(samples, theme):
    """Ressemblance de la dernière phase avec chaque tour du thème dont elle part, note à note malgré les deux tempos."""
    if "source" not in theme:
        return []
    first = THEMES[theme["source"]]
    count = min(theme["bars"], first["bars"]) * 16
    other = sum(read(AUDIO / "music" / "{}_{}.ogg".format(theme["source"], i)) for i in range(3))
    return [alike(grain(samples, theme, 0, count), grain(other, first, t, count)) for t in range(first.get("passes", 1))]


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
    original = read(ROOT / "assets/audio/music" / (theme.get("source", name) + ".ogg"))
    sheen = bright(mix(SCORE["break"])) - bright(original)
    beats = np.arange(theme["bars"] * 4 + 1) * 60.0 / theme["bpm"]
    size = int(theme["bars"] * 240.0 / theme["bpm"] * RATE)
    foreign = foreign_share(layers[0][:size], layers[2][:size], beats)
    source = source_of(name)
    lag, worst = lags_ms(source[0], forge_alone(layers, source, theme), theme)
    every = np.arange(theme["bars"] * theme.get("passes", 1) * 4 + 1) * 60.0 / theme["bpm"]
    heard = rubs_heard(layers[2], every)
    written = rubs(PARTITIONS[name], len(full) / RATE) if name in PARTITIONS else 1.0
    turns = turns_alike(mix(SCORE["boss_first"]), theme) + turns_alike(full, theme)
    finale = finale_alike(full, theme)
    step, near = color_step(full, 240.0 / tempo), color_step(full, 240.0 / tempo, 0.25)
    bridges = bridge_lufs(mix, name, theme)
    out = {"duree_s": round(len(full) / RATE, 2), "mesures": round(bars, 3), "bpm": tempo, "trou_s": hole, "creux_dB": round(dip, 1),
           "creux_pause_dB": round(pause_dip, 1), "clic": round(click, 2), "sonie": states, "montee_LU": round(states["plein"] - states["pause"], 1),
           "aigu_pause_dB": round(sheen, 1), "crete": round(float(np.abs(full).max()), 3), "notes_etrangeres": round(foreign, 3),
           "decalage_ms": round(lag, 1), "pire_phrase_ms": round(worst, 1),
           "demi_tons_ecrits": round(written, 3), "demi_tons_entendus": round(heard, 3), "tours_semblables": turns, "finale_semblable": finale, "marche_de_timbre_dB": step, "marche_de_pres_dB": near, "pont_LUFS": bridges}
    rules = ((abs(bars - round(bars)) < 0.002, "durée hors mesure"), (hole == 0 and pause_hole == 0, "trou au raccord"),
             (dip > -10, "creux au raccord"), (click < 1.5, "clic au raccord"), (out["montee_LU"] >= 6.0, "montée sous 6 LU"),
             (sheen > -3.0, "pause ternie"), (out["crete"] <= 1.0, "écrêtage"), (foreign < 0.2, "notes étrangères"),
             (abs(lag) <= 8 and abs(worst) <= 8, "forge décalée"),
             (written < 0.02 and heard < 0.1, "demi-tons entre voix"), (max(turns, default=0) < 0.65, "tours trop semblables"), (max(finale, default=0) < 0.65, "dernière phase sans matière propre"),
             (near[0] <= max(near[1], 5.0), "raccord repérable de près"),
             (step[0] <= max(step[1], 4.0), "timbre qui saute au raccord"), (not bridges or bridges["plein"][0] - bridges["plein"][1] > -1.5, "pont creux au plus fort"))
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

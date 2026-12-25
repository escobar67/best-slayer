#!/usr/bin/env python3
"""Contrôle des sons du jeu Unreal : niveaux, attaques, écart avec la musique, déclencheurs (audit 2026-12-24, S6 à S17).

  python3 unreal/tools/check_sounds.py               contrôle, code de sortie 1 au premier manquement
  python3 unreal/tools/check_sounds.py --mesures     la même chose, avec le tableau des mesures

Niveau « entendu » : fenêtre de 100 ms la plus forte, pondérée K (LUFS), volume de l'événement et bus compris. « Petites
enceintes » : la même mesure après un passe-haut à 200 Hz. Demande numpy, scipy, soundfile (comme derive_world_sounds.py).
"""
import glob
import itertools
import json
import os
import re
import sys

import numpy as np
from scipy import signal

import derive_world_sounds as D

UE = os.path.join(D.ROOT, "unreal", "BestSlayer")
SOURCE = os.path.join(UE, "Source", "BestSlayer")
DIRS = (os.path.join(D.ROOT, "assets", "audio", "sfx"), os.path.join(UE, "Audio", "sfx"))

ANNONCE_HP_MIN = -15.5     # une annonce perce sur un haut-parleur de portable (dB LUFS, bus compris)
ANNONCE_GAP_MIN = 6.0      # au-dessus de la musique qui s'écarte, mesurée elle aussi au-dessus de 200 Hz
ANNONCE_ATTACK_MAX = 0.040  # on l'entend dès les deux premières images (s)
ANNONCE_FRONT = -6.0        # I1 : une annonce s'ouvre franchement, 200 premières ms à 6 dB au plus sous son maximum
COURT_HP_MIN = -20.0       # signature du boss sous le geste de l'attaque : elle dit qui, le geste dit quoi
HEAL_HP_MIN = -20.0        # le soin du Soigneur se remarque ; il ne passe jamais devant un coup
STEP_MAX, STEP_MIN = -24.0, -40.0   # un pas se sent, il ne se remarque pas
BOSS_APART_MIN = 0.28      # deux préparations d'un même boss ne se confondent pas (0 = même son)
SEAM_MAX = 0.10            # saut au raccord d'une boucle
TWIN_MAX = 0.75            # deux prises d'un événement : corrélation d'onde maximale, tous décalages compris (1 = même son)
BEAT_MAX = 0.12            # temps fort d'un geste de boss : écart maximal entre ses prises (s)
VOICE_SPAN = 5             # demi-tons : une prise de voix ne s'éloigne pas plus de la hauteur de son héros
VOICE_TWIN = 0.6           # corrélation d'onde entre deux moments d'un même héros : au-delà, c'est la même prise
VOICE_APART = 3            # demi-tons entre deux héros de tessiture voisine
HEART_GAP_MIN = 3.0        # le cœur passe devant le grave de la musique, à vie basse
CLASH_LATE = 0.15          # choc d'une riposte de boss : son plus fort tombe au contact, pas après (s)
PEAK_MAX = 0.99            # crête du fichier décodé

fails, rows, cache = [], [], {}


def need(ok, text):
    if not ok:
        fails.append(text)


def load_json(*parts):
    with open(os.path.join(D.ROOT, *parts), encoding="utf-8") as handle:
        return json.load(handle)


def tuned(name):
    """Fichier de données du jeu, réglages Unreal fondus par-dessus."""
    def melt(low, up):
        for k, v in up.items():
            low[k] = melt(low[k], v) if isinstance(v, dict) and isinstance(low.get(k), dict) else v
        return low
    over = os.path.join(UE, "Data", "reglages", name)
    data = load_json("assets", "data", name)
    return melt(data, json.load(open(over, encoding="utf-8"))) if os.path.exists(over) else data


audio = tuned("audio.json")
cues_file = load_json("unreal", "BestSlayer", "Data", "audio_cues.json")
over = cues_file["audio_overlay"]
events = {k: v for k, v in {**audio["events"], **over["events"]}.items() if isinstance(v, dict)}
tables = {**audio, **over, "enemy_telegraphs": {**audio["enemy_telegraphs"], **over.get("enemy_telegraphs", {})}}


def path_of(name):
    for folder in DIRS:
        if os.path.exists(os.path.join(folder, name)):
            return os.path.join(folder, name)
    return None


def files_of(event):
    e = events[event]
    return e.get("files") or ([e["file"]] if e.get("file") else [])


def onset(x):
    """Temps jusqu'à −20 dB sous le maximum (enveloppe de 2 ms) : l'instant où l'oreille est prévenue."""
    m = D.n(0.002)
    env = np.sqrt(np.convolve(x * x, np.ones(m) / m, "same"))
    return float(np.argmax(env > env.max() * 0.1)) / D.SR


def measure(name):
    if name not in cache:
        x = D.read(path_of(name))
        cache[name] = {"level": D.punch(x), "hp": D.punch(D.hp(x, 200)), "onset": onset(x), "x": x}
    return cache[name]


def heard(event, key="level"):
    """Niveau effectif de chaque fichier de l'événement (dB LUFS)."""
    e = events[event]
    trim = e.get("volume_db", 0.0) + audio["buses"].get(e.get("bus", "Effets"), 0.0)
    return [measure(f)[key] + trim for f in files_of(event)]


def fingerprint(x):
    """Timbre et geste : 24 bandes × 8 moments de la première 1,2 s, en dB centrés."""
    x = np.pad(x, (0, max(D.n(1.2) - len(x), 0)))[: D.n(1.2)]
    f, _, p = signal.spectrogram(x, D.SR, nperseg=1024, noverlap=512)
    edges = np.geomspace(90, 12000, 25)
    bands = np.stack([p[(f >= a) & (f < max(b, a + 47))].sum(0) for a, b in zip(edges, edges[1:])])
    moments = np.stack([c.mean(1) for c in np.array_split(bands, 8, axis=1)], 1)
    d = 10 * np.log10(moments + moments.max() * 1e-4)
    return ((d - d.mean()) / (d.std() + 1e-9)).ravel()


def twin(a, b):
    """Corrélation d'onde la plus forte entre deux prises, au meilleur décalage : deux fois le même son donne 1."""
    a, b = D.hp(a, 150), D.hp(b, 150)
    return float(np.abs(signal.fftconvolve(a, b[::-1])).max() / np.sqrt((a * a).sum() * (b * b).sum() + 1e-12))


def pitch_of(x):
    """Hauteur médiane d'une voix (Hz) : autocorrélation normalisée, tranches de 40 ms assez fortes et assez justes."""
    x, size, out = D.lp(D.hp(x, 70), 1800), D.n(0.04), []
    top = np.sqrt(np.convolve(x * x, np.ones(size) / size, "same")).max()
    for k in range(0, len(x) - 2 * size, D.n(0.01)):
        w = x[k: k + size]
        if np.sqrt(np.mean(w * w)) < 0.25 * top:
            continue
        lags = np.arange(D.SR // 1500, D.SR // 70)
        c = np.array([np.dot(w, x[k + q: k + q + size]) / np.sqrt(np.dot(w, w) * np.dot(x[k + q: k + q + size], x[k + q: k + q + size]) + 1e-12) for q in lags])
        tops = np.nonzero((c[1:-1] >= c[:-2]) & (c[1:-1] >= c[2:]))[0] + 1   # de vrais sommets : le bord du souffle n'en est pas un
        tops = tops[c[tops] > max(0.6, 0.9 * c[tops].max())] if len(tops) else tops
        if len(tops):
            out.append(D.SR / lags[tops[0]])   # la période la plus courte : pas d'octave en dessous
    return float(np.median(out)) if out else 0.0


def beat(x):
    """Instant du plus fort (s) : début de la fenêtre de 100 ms la plus forte, pondérée K."""
    c = np.cumsum(np.pad(D.K(x), (0, D.n(0.1))) ** 2)
    return float(np.argmax(c[D.n(0.1):] - c[: -D.n(0.1)])) / D.SR


def beat_gap(x, y):
    """Écart entre les temps forts de deux prises : le plus fort de l'une doit tomber sur un temps presque aussi fort de l'autre."""
    def loud(z):
        c = np.cumsum(np.pad(D.K(z), (0, D.n(0.1))) ** 2)
        return c[D.n(0.1):] - c[: -D.n(0.1)]
    a, b = loud(x), loud(y)
    def far(p, q):
        strong = np.nonzero(q >= q.max() * 0.8)[0]
        return np.abs(strong - np.argmax(p)).min() / D.SR
    return float(max(far(a, b), far(b, a)))


def music_bed(theme, closed):
    """Sonie (LUFS, bus compris) au-dessus de 200 Hz des trois couches au plein, sous une annonce. closed : vie basse, filtre fermé, et le creux réduit qui va avec."""
    key = (theme, closed)
    if key not in cache:
        score, low = over["music_score"], over["low_life_filter"]
        x = sum(D.read(os.path.join(UE, "Audio", "music", f"{theme}_{k}.ogg")) for k in range(3))
        if closed:
            x = D.sos("lp", low["hz"], x, 2)
        x = D.K(D.hp(x, 200))
        dip = over["music_push"]["p1_db"] * (low["push_share"] if closed else 1.0) + (low.get("music_db", 0.0) if closed else 0.0)
        cache[key] = (-0.691 + 10 * np.log10(np.mean(x * x) + 1e-12) + audio["buses"]["Musique"] + score["theme_gain_db"].get(theme, 0.0) + dip)
    return cache[key]


def beds_of(event):
    """Musiques sous lesquelles cette annonce peut sonner : celles de son boss, sinon toutes les arènes (et chaque boss a ses sbires)."""
    score = over["music_score"]
    boss = next((b for b in score["boss_hold_s"] if b in event), None)
    themes = [t for t in score["tempo"] if (t.startswith("boss_" + boss) if boss else True)]
    return [(music_bed(t, closed), t, closed) for t in themes for closed in (False, True)]


# --- Fichiers -------------------------------------------------------------------------------------------------------------
cited = set()
for event in events:
    for f in files_of(event):
        cited.add(f)
        need(path_of(f), f"{event} : fichier absent ({f})")
orphans = sorted(os.path.basename(p) for p in glob.glob(os.path.join(DIRS[1], "ue_*")) if os.path.basename(p) not in cited)
need(not orphans, f"sons sans événement : {orphans[:8]}")

# --- Prises : crête, et vraies variantes ----------------------------------------------------------------------------------
for f in sorted(f for f in cited if f.startswith("ue_") and path_of(f)):
    crest = np.abs(measure(f)["x"]).max()
    need(crest <= PEAK_MAX, f"{f} : crête à {crest:.3f}")
seen = set()
for event in sorted(events):
    group = tuple(f for f in files_of(event) if f.startswith("ue_") and path_of(f))
    if len(group) < 2 or group in seen:
        continue
    seen.add(group)
    alike = max((twin(measure(p)["x"], measure(q)["x"]), p, q) for p, q in itertools.combinations(group, 2))
    rows.append(f"{event:36s} prises les plus proches {alike[0]:.2f}")
    if event.startswith("bos_"):
        late = max(beat_gap(measure(p)["x"], measure(q)["x"]) for p, q in itertools.combinations(group, 2))
        rows.append(f"{event:36s} écart de temps fort {late:.2f} s")
        need(late <= BEAT_MAX, f"{event} : le temps fort change de place d'une prise à l'autre ({late:.2f} s)")
    need(alike[0] <= TWIN_MAX, f"{event} : {alike[1]} et {alike[2]} sont le même son ({alike[0]:.2f})")

# --- Distribution : un acteur par héros, dans sa tessiture ------------------------------------------------------------------
middles = {}
for hero, card in over["voices"]["casting"].items():
    voice, *lines = D.CAST[hero]
    names = [k if isinstance(k, str) else k[0] for part in lines for k in (part if isinstance(part, list) else [part])]
    need(all(k.startswith(card["source"]) for k in names), f"{hero} : plus d'un acteur ({sorted(set(names))})")
    need(card.get("gender") and card.get("timbre"), f"{hero} : fiche de voix incomplète")
    low, high = card["f0_hz"]
    pitches = {m: [pitch_of(measure(f)["x"]) for f in files_of(f"voix_{hero}_{m}")] for m in ("effort", "douleur", "douleur_forte", "ultime", "mort")}
    rows.append(f"voix de {hero} : " + ", ".join(f"{m} {np.round(v).astype(int).tolist()}" for m, v in pitches.items()))
    every = [f0 for values in pitches.values() for f0 in values if f0]
    middle = float(np.median(every))
    need(low <= middle <= high, f"{hero} : voix à {middle:.0f} Hz, hors de sa fiche ({low} à {high})")
    for moment, values in pitches.items():
        for f0 in values:
            off = 12 * np.log2(f0 / middle) if f0 else 0.0
            need(abs(off) <= VOICE_SPAN, f"{hero} > {moment} : {f0:.0f} Hz, à {off:+.0f} demi-tons de sa voix ({middle:.0f} Hz)")
    middles[hero] = middle
    used = {}
    groups = {"effort": lines[0], "douleur": lines[1] + lines[2], "mort": lines[3], "ultime": lines[4]}
    for moment, part in groups.items():
        for k in {k if isinstance(k, str) else k[0] for k in part}:
            need(k not in used, f"{hero} : la prise {k} sert à {used.get(k)} et à {moment}")
            used[k] = moment
    clips = [(m, f) for m in pitches for f in files_of(f"voix_{hero}_{m}")]
    for (m, f), (q, g) in itertools.combinations(clips, 2):
        same = twin(measure(f)["x"], measure(g)["x"]) if m != q else 0.0
        need(same <= VOICE_TWIN, f"{hero} : {f} et {g} viennent de la même prise ({same:.2f})")
ranks = sorted(middles.items(), key=lambda kv: kv[1])
for (a, f0), (b, f1) in zip(ranks, ranks[1:]):
    need(12 * np.log2(f1 / f0) >= VOICE_APART, f"{a} ({f0:.0f} Hz) et {b} ({f1:.0f} Hz) se confondent")

# --- Annonces : percer, tout de suite, au-dessus de la musique (S6, S7, S8) -----------------------------------------------
bosses = tuned("bosses.json")
announces = {v for t in ("enemy_telegraphs", "boss_telegraphs") for k, v in tables[t].items() if not k.startswith("_")}
announces |= {e for e in events if e.startswith(("telegraph_petard", "telegraph_court_")) or re.match(r"bos_\w+_windup_", e)}
for event in sorted(announces):
    hp, attack = min(heard(event, "hp")), max(measure(f)["onset"] for f in files_of(event))
    bed, theme, closed = max(beds_of(event))
    rows.append(f"{event:36s} {min(heard(event)):6.1f}  >200 Hz {hp:6.1f}  écart musique {hp - bed:5.1f}  attaque {attack * 1000:4.0f} ms")
    least = COURT_HP_MIN if "court" in event else HEAL_HP_MIN if event == "telegraph_soigneur" else ANNONCE_HP_MIN
    need(hp >= least, f"{event} : {hp:.1f} dB au-dessus de 200 Hz (mini {least})")
    need(hp - bed >= ANNONCE_GAP_MIN, f"{event} : {hp - bed:.1f} dB au-dessus de {theme}{', vie basse' if closed else ''} (mini {ANNONCE_GAP_MIN})")
    front = min(D.punch(measure(f)["x"][: D.n(0.2)]) - measure(f)["level"] for f in files_of(event))
    need(front >= ANNONCE_FRONT or event == "telegraph_grand_recycleur", f"{event} : s'ouvre à {front:.1f} dB de son maximum (mini {ANNONCE_FRONT})")   # celui-là ne sert que de repli
    if not re.match(r"bos_\w+_windup_", event):
        need(attack <= ANNONCE_ATTACK_MAX, f"{event} : entendu après {attack * 1000:.0f} ms")
    need(events[event].get("priority") == 1 or "windup" in event or event == "telegraph_soigneur", f"{event} : pas prioritaire")

# --- Boss : chaque préparation a son geste, plus court que sa préparation (S7) ----------------------------------------------
for boss, block in bosses.items():
    if not isinstance(block, dict) or "attacks" not in block:
        continue
    prints = {}
    for attack, a in block["attacks"].items():
        event = f"bos_{boss}_windup_{attack}"
        if event not in events:
            print(f"  à savoir : {boss} > {attack} n'a pas de son dédié, le jeu joue telegraph_{boss} (repli)")
            continue
        x = measure(files_of(event)[0])["x"]
        prints[attack] = fingerprint(x)
        c = np.cumsum(np.pad(D.K(x), (0, D.n(0.1))) ** 2)
        top = float(np.argmax(c[D.n(0.1):] - c[: -D.n(0.1)])) / D.SR
        need(top < a.get("windup", 1.0), f"{event} : le plus fort tombe à {top:.2f} s, après le coup ({a.get('windup')} s)")
        clash = f"bos_{boss}_attack_{attack}"
        if a.get("riposte") and clash in events:
            for f in files_of(clash):
                need(beat(measure(f)["x"]) <= CLASH_LATE, f"{f} : le choc tombe {beat(measure(f)['x']):.2f} s après le coup")
    for p, q in itertools.combinations(prints, 2):
        apart = float(np.sqrt(np.mean((prints[p] - prints[q]) ** 2)) / 2)
        rows.append(f"{boss} : {p} / {q}  écart {apart:.2f}")
        need(apart >= BOSS_APART_MIN, f"{boss} : {p} et {q} se confondent ({apart:.2f})")

# --- Corps (S2) ----------------------------------------------------------------------------------------------------------
bodies = over["bodies"]
weights = {w["weight"] for w in bodies["walkers"].values() if w.get("weight")}
for ground, weight in itertools.product(set(v for k, v in bodies["floors"].items() if not k.startswith("_")), weights):
    event = f"pas_{ground}_{weight}"
    need(event in events, f"{event} : absent")
    if event not in events:
        continue
    level = np.mean(heard(event))
    rows.append(f"{event:36s} {level:6.1f}")
    need(len(files_of(event)) >= 4, f"{event} : moins de 4 variantes")
    if weight != "geant":
        need(STEP_MIN <= level <= STEP_MAX, f"{event} : {level:.1f} dB")

# --- Ce qui monte (S12) et la vie basse (S19) -----------------------------------------------------------------------------
stairs = [np.mean(heard(f"rarete_{i}")) for i in range(1, 5)]
need(all(b > a + 0.4 for a, b in zip(stairs, stairs[1:])), f"les 4 raretés ne montent pas : {np.round(stairs, 1)}")
rows.append(f"raretés 1 à 4 : {np.round(stairs, 1)}")
need(files_of("boss_victory") != files_of("level_up"), "boss vaincu = niveau gagné")

CLACK_MIN = 0.10           # part de l'énergie d'une explosion au-dessus de 2 kHz : sans claquement, elle se perd dans les graves

for blast in ("explosion", "petard_explosion"):
    for f in files_of(blast):
        x = measure(f)["x"]
        p = (np.abs(np.fft.rfft(x, axis=0)) ** 2).reshape(len(x) // 2 + 1, -1).sum(1)
        share = p[np.fft.rfftfreq(len(x), 1 / D.SR) >= 2000].sum() / p.sum()
        need(share >= CLACK_MIN, f"{f} : {share:.0%} de l'énergie au-dessus de 2 kHz (au moins {CLACK_MIN:.0%})")


def belly(x):
    """Le ventre du son : 40 à 90 Hz, tranches de 100 ms (dB)."""
    y = D.sos("bp", [40, 90], x)
    return 10 * np.log10(np.array([np.mean(y[k: k + D.n(0.1)] ** 2) for k in range(0, len(y) - D.n(0.1), D.n(0.05))]) + 1e-12)


heart = belly(measure(files_of("low_health")[0])["x"]).max() + events["low_health"]["volume_db"] + audio["buses"]["Effets"]
for theme in over["music_score"]["tempo"]:
    low = belly(sum(D.read(os.path.join(UE, "Audio", "music", f"{theme}_{k}.ogg")) for k in range(3))).copy()
    low = 10 * np.log10(np.mean(10 ** (low / 10))) + audio["buses"]["Musique"] + over["music_score"]["theme_gain_db"].get(theme, 0.0) + over["low_life_filter"].get("music_db", 0.0)
    rows.append(f"cœur contre {theme:28s} {heart:6.1f}  musique {low:6.1f}  (40 à 90 Hz)")
    need(heart - low >= HEART_GAP_MIN, f"cœur noyé sous {theme} : {heart:.1f} dB contre {low:.1f} (40 à 90 Hz)")

# --- Boucles -------------------------------------------------------------------------------------------------------------
for event, e in over["events"].items():
    if isinstance(e, dict) and e.get("loop"):
        for f in files_of(event):
            x = measure(f)["x"]
            jump = abs(x[0] - x[-1]) / (np.abs(x).max() + 1e-9)
            need(jump <= SEAM_MAX, f"{f} : saut de {jump:.2f} au raccord")

# --- Déclencheurs : tout événement d'ici est joué par le vrai jeu ------------------------------------------------------------
code = ""
for p in glob.glob(os.path.join(SOURCE, "**", "*.*"), recursive=True):
    if p.endswith((".h", ".cpp")) and os.sep + "Tests" + os.sep not in p:
        with open(p, encoding="utf-8") as handle:
            code += handle.read()
# « hero. » + SwingKey et « boss_impact_ » + boss (feedback.json) se composent en jeu
told = {"hero.spin", "hero.finisher"} | set(re.findall(r'TEXT\("([\w.@:+|-]+)"\)', code))
# Bestiaire : « type.coup » (enemies.json > moves) et les cinq notes du Bourdon se composent en jeu
told |= {f"{who}.{move}" for who, t in tuned("enemies.json")["types"].items() for move, m in t.get("moves", {}).items() if "windup" in m}
told |= {stem + str(k) for stem in re.findall(r'TEXT\("([\w.]+_)%d"\)', code) for k in range(1, 6)}
cues = cues_file["cues"]
told |= {stem + who for stem in re.findall(r'TEXT\("([\w.]+\.)%s"\)', code) for who in tuned("enemies.json")["types"]}   # « late. » + ennemi
quiet = {"hero.parry", "contremaitre.intro", "contremaitre.step", "ui.rarity_flash", "ui.rarity_flash_high"}   # audit, § Traçabilité ; anciens éclats
for cue in cues:
    need(cue.startswith("_") or cue in told or cue in quiet, f"déclencheur jamais appelé : {cue}")
played = set(told)
for value in cues.values():
    for part in re.split(r"[+|]", str(value)):
        kind, _, arg = part.strip().partition(":")
        if kind in ("@voice", "@who"):
            heroes = list(over["voices"]["casting"])
            played |= {f"voix_{h}_{arg}" if kind == "@voice" else f"{arg}_{h}" for h in heroes}
        else:
            played.add(part.strip())


def strings(v):
    if isinstance(v, dict):
        for k, w in v.items():
            if k not in ("events", "files"):
                yield from strings(w)
    elif isinstance(v, list):
        for w in v:
            yield from strings(w)
    elif isinstance(v, str):
        yield v


played |= set(strings(over)) | set(strings({k: v for k, v in audio.items() if k != "events"}))
for name in ("loot_items.json", "currencies.json", "arena_maps.json", "feedback.json", *(os.path.join("heroes", f) for f in os.listdir(os.path.join(D.ROOT, "assets", "data", "heroes")) if f.endswith(".json"))):
    played |= set(strings(tuned(name)))
played |= set(strings(load_json("unreal", "BestSlayer", "Data", "vfx.json")))   # sons des objets
composed = r"pas_\w+|bos_\w+_(windup|attack|strike|phase|death|hit|step|stunned|intro|recover)\w*|telegraph_court_\w+|\w+_(coup|swing|impact|dash|finisher|thrust|plunge)|mus_(boss|phase|finale|ultime)_\w+"
for event in over["events"]:
    if event.startswith("_") or not isinstance(over["events"][event], dict):
        continue
    need(event in played or re.fullmatch(composed, event), f"événement jamais joué : {event}")

if "--mesures" in sys.argv:
    print("\n".join(rows))
beds = ", ".join(f"{t} {v:.1f}" for (t, closed), v in sorted((k, v) for k, v in cache.items() if isinstance(k, tuple)) if not closed)
print(f"{len(events)} événements, {len(cited)} fichiers, {len(announces)} annonces ; musiques sous une annonce (>200 Hz) : {beds}")
print("\n".join("  MANQUE " + f for f in fails) if fails else "tout passe")
sys.exit(1 if fails else 0)

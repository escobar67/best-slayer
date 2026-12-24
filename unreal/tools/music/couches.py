"""Pistes de combat propres à Unreal : boucle refaite sur la mesure, puis trois vraies couches.

  <thème>_0  le morceau sans ses coups : toutes les parties tenues, aigu compris, et un tiers de la batterie. Seul, il ne
             sonne donc pas étouffé (S50) ; le jeu le baisse aux pauses.
  <thème>_1  la batterie du morceau, plus la forge : enclumes accordées, tambours de frein, cliquets, archets graves
  <thème>_2  les voix ajoutées : orgue à vapeur, cordes, cuivres, didgeridoo, scie, et le motif là où l'harmonie l'accepte
Les trois ensemble : le morceau d'origine entier, plus la forge.

Règle d'écriture : une note ajoutée est toujours une note que la piste joue déjà à cet instant (relevé des partiels, demi-mesure
par demi-mesure). Le rythme des enclumes est celui du motif (motif.py).
"""
import numpy as np
from scipy.ndimage import median_filter, uniform_filter1d
from scipy.signal import find_peaks

import motif
from banc import (RATE, Piste, archet, cordes, coup, cuivres, enclume, felee, loudness, peak_limit, reverb, scie, souffle_grave,
                  timbale, vapeur)

FFT, HOP = 4096, 1024
HARMONIC_FRAMES = 31      # ~0,7 s : une note tenue dure plus, un coup de batterie moins
PERCUSSIVE_BINS = 47      # ~500 Hz : une attaque est large, une note est étroite
DRUMS_IN_BASE = 0.32
FULL_LUFS = -14.0

# bpm = pulsation lente (4 par mesure) mesurée ; start = premier temps (s) ; bars = longueur de la boucle en mesures de 4 ;
# passes = tours écrits à la suite (variations) ; base_drums = part de batterie gardée sous la pause (l'aigu en dépend) ;
# tail = queue du morceau gardée par-dessus la reprise (s).
THEMES = {
    "arena":                {"bpm": 80.0, "start": 0.0, "bars": 36, "tonic": 0, "style": "nef"},
    "arena_cour_b":         {"bpm": 70.23, "start": 0.0, "bars": 20, "tonic": 2, "style": "nef", "tail": 1.6, "free": True},
    "arena_fonderie_a":     {"bpm": 95.0, "start": 0.0, "bars": 32, "tonic": 0, "style": "forge"},
    "arena_fonderie_b":     {"bpm": 85.0, "start": 0.0, "bars": 38, "tonic": 9, "style": "forge", "late": 0.03, "base_drums": 0.40},
    "arena_radome_a":       {"bpm": 90.0, "start": 0.366, "bars": 86, "tonic": 4, "style": "verre", "tail": 0.45},
    "arena_radome_b":       {"bpm": 80.0, "start": 36.0, "bars": 36, "tonic": 0, "style": "verre", "tail": 1.8},
    "boss_astrarique":      {"bpm": 94.0, "start": 0.036, "bars": 32, "tonic": 1, "style": "horloge", "tail": 1.7, "passes": 2},
    "boss_contremaitre":    {"bpm": 113.0, "start": 0.0, "bars": 20, "tonic": 4, "style": "forge", "passes": 3},
    "boss_grand_recycleur": {"bpm": 84.0, "start": 0.037, "bars": 40, "tonic": 4, "style": "broyeur", "tail": 0.015, "passes": 2},
    "boss_mere_crachat":    {"bpm": 87.5, "start": 0.0, "bars": 45, "tonic": 0, "style": "gorge", "base_drums": 0.40},
}


# --- Boucle -----------------------------------------------------------------------------------------------------------

def loop_of(track, theme):
    """Boucle d'un nombre entier de mesures. La fin du morceau résonne par-dessus la reprise, et sa levée passe avant la barre."""
    count = int(round(theme["bars"] * 4 * 60.0 / theme["bpm"] * RATE))
    first = int(round(theme["start"] * RATE))
    if first == 0 and "tail" not in theme and abs(count - len(track)) < 0.02 * RATE:
        return track[:count] if len(track) >= count else np.concatenate([track, track[:count - len(track)] * 0])
    out = track[first:first + count].copy()
    if len(out) < count:
        out = np.concatenate([out, np.zeros((count - len(out), 2), np.float32)])
    small = int(0.004 * RATE)
    if first > 0:
        out[:small] *= np.linspace(0, 1, small)[:, None]
    after = track[first + count:first + count + int(theme.get("tail", 0) * RATE)]
    if len(after):
        out[:len(after)] += after * (np.cos(np.linspace(0, np.pi, len(after))) * 0.5 + 0.5)[:, None]
    before = track[max(first - int(0.12 * RATE), 0):first]
    if len(before):
        out[-len(before):] += before * (np.linspace(0, 1, len(before)) ** 2)[:, None]
    return out


def level_ride(track, bar, amount=0.5, most=4.5):
    """Rapproche les passages faibles des passages forts : la montée vient du combat, pas du hasard de la piste."""
    size = int(bar * RATE)
    power = uniform_filter1d((track ** 2).mean(1), size * 2, mode="wrap") + 1e-9
    db = 10 * np.log10(power)
    ride = np.clip((np.percentile(db, 70) - db) * amount, -most, most)
    return track * (10 ** (uniform_filter1d(ride, size * 2, mode="wrap") / 20))[:, None].astype(np.float32)


def separate(track):
    """(parties tenues, coups), dont la somme est la piste. Filtres médians sur le spectrogramme (Fitzgerald 2010), bords en boucle."""
    count = len(track)
    window = np.sqrt(np.hanning(FFT + 1)[:FFT]).astype(np.float32)
    pad = FFT + HARMONIC_FRAMES * HOP
    frames = -(-(count + 2 * pad - FFT) // HOP) + 1
    looped = track[np.arange(-pad, (frames - 1) * HOP + FFT - pad) % count]
    index = np.arange(FFT)[None, :] + HOP * np.arange(frames)[:, None]
    spectra = [np.fft.rfft(looped[:, c][index] * window, axis=1).astype(np.complex64) for c in range(2)]
    level = np.sqrt(np.abs(spectra[0]) ** 2 + np.abs(spectra[1]) ** 2)   # masque commun aux deux canaux : l'image ne bouge pas
    tenu = median_filter(level, size=(HARMONIC_FRAMES, 1), mode="nearest") ** 2
    struck = median_filter(level, size=(1, PERCUSSIVE_BINS), mode="nearest") ** 2
    mask = tenu / (tenu + struck + 1e-12)
    layer = np.zeros((len(looped), 2), np.float32)
    for c in range(2):
        pieces = np.fft.irfft(spectra[c] * mask, FFT, axis=1).astype(np.float32) * window
        for start in range(FFT // HOP):
            group = pieces[start::FFT // HOP]
            layer[start * HOP:start * HOP + group.size, c] += group.reshape(-1)
    tenues = layer[pad:pad + count] / (FFT / HOP / 2.0)
    return tenues, track - tenues


# --- Écoute de la piste -----------------------------------------------------------------------------------------------

def beats_of(track, theme):
    """Instants des temps lents. Tempo constant mesuré, sauf « free » : le temps suit les attaques de la piste."""
    count = theme["bars"] * 4
    step = 60.0 / theme["bpm"]
    grid = np.arange(count + 1) * step + theme.get("late", 0.0)
    if not theme.get("free"):
        return grid
    strength, rate = onsets(track)
    # Chemin le plus fort : chaque demi-temps tombe à ±18 % du précédent + un demi-temps
    half = step / 2
    offsets = np.arange(-int(0.09 * half * 2 * rate), int(0.09 * half * 2 * rate) + 1)
    wander = np.arange(-int(0.22 * rate), int(0.22 * rate) + 1)
    base = np.round(np.arange(count * 2 + 1) * half * rate).astype(int)
    score = np.full((len(base), len(wander)), -1e9)
    back = np.zeros((len(base), len(wander)), int)
    def value(i):
        at = np.clip(base[i] + wander, 0, len(strength) - 1)
        return strength[at] - 0.4 * (wander / rate / 0.22) ** 2
    score[0] = np.where(np.abs(wander) < 0.02 * rate, value(0), -1e9)
    for i in range(1, len(base)):
        choices = np.stack([np.roll(score[i - 1], o) - 0.9 * (o / offsets[-1]) ** 2 for o in offsets])
        back[i] = choices.argmax(0)
        score[i] = choices.max(0) + value(i)
    # La fin retombe sur la barre : la boucle garde sa longueur
    k = int(np.where(np.abs(wander) < 0.02 * rate, score[-1], -1e9).argmax())
    path = [k]
    for i in range(len(base) - 1, 0, -1):
        k = (k - offsets[back[i][k]]) % len(wander)
        path.append(k)
    times = (base + wander[np.array(path[::-1])]) / rate
    return times[::2]


def onsets(track):
    """Force des attaques (0 à 1 environ) et sa cadence : montée d'énergie par bandes, sans retard."""
    hop, size = 256, 1024
    mono = np.pad(track.mean(1), (size // 2, size))
    frames = (len(mono) - size) // hop
    index = np.arange(size)[None, :] + hop * np.arange(frames)[:, None]
    spectrum = np.log1p(200 * np.abs(np.fft.rfft(mono[index] * np.hanning(size), axis=1)))
    rise = np.maximum(spectrum[2:] - spectrum[:-2], 0).mean(1)
    rise = np.concatenate([[0], rise, [0]])
    return rise / np.percentile(rise, 99), RATE / hop


def salience(tenues, beats, per=2):
    """Force de chaque classe de hauteur (12) par tranche de per temps, d'après les partiels de 60 à 1500 Hz ; et la basse."""
    size = 16384
    out, low = [], []
    mono = np.concatenate([tenues.mean(1), tenues[:size].mean(1)])
    f = np.fft.rfftfreq(size, 1 / RATE)
    window = np.hanning(size)
    for a in range(0, len(beats) - 1, per):
        begin, end = int(beats[a] * RATE), int(beats[min(a + per, len(beats) - 1)] * RATE)
        table, bass = np.zeros(12), np.zeros(12)
        for start in range(max(begin, 0), max(end - size // 2, begin + 1), 4096):
            piece = mono[start:start + size]
            if len(piece) < size:
                break
            spectrum = np.abs(np.fft.rfft(piece * window))
            spectrum[(f < 55) | (f > 1500)] = 0
            peaks, _ = find_peaks(spectrum, height=spectrum.max() * 0.04)
            for p in peaks:
                a3 = np.log(spectrum[p - 1:p + 2] + 1e-9)
                shift = 0.5 * (a3[0] - a3[2]) / (a3[0] - 2 * a3[1] + a3[2])
                midi = 69 + 12 * np.log2((p + shift) * RATE / size / 440)
                off = midi - round(midi)
                if abs(off) > 0.3:
                    continue
                table[int(round(midi)) % 12] += spectrum[p] ** 0.7 * (1 - abs(off))
                if midi < 53:
                    bass[int(round(midi)) % 12] += spectrum[p]
        out.append(table / max(table.max(), 1e-9))
        low.append(int(bass.argmax()) if bass.max() > 0 else int(table.argmax()))
    return np.array(out), np.array(low)


def nearest(allowed, wanted, low, high, avoid=()):
    """Note permise la plus proche de wanted, dans [low, high]."""
    options = [n for n in range(low, high + 1) if allowed[n % 12] and n not in avoid]
    return min(options, key=lambda n: abs(n - wanted)) if options else None


# --- Écriture ---------------------------------------------------------------------------------------------------------

STEPS = ((0, 0), (6, -5), (8, -4), (12, 3), (20, 2), (26, -1), (28, 0))   # le motif, en doubles croches sur deux mesures


class Partition:
    def __init__(self, count, beats, table, bass, theme, strength):
        self.count, self.beats, self.table, self.bass = count, beats, table, bass
        self.theme, self.tonic = theme, theme["tonic"]
        self.hits, self.hits_rate = strength
        self.forge = Piste(count=count, loop=True)      # couche 1
        self.archets = Piste(count=count, loop=True)
        self.voix = Piste(count=count, loop=True)       # couche 2
        self.quotes = []

    def at(self, step):
        """Instant d'une double croche (16 par mesure), selon les temps de la piste."""
        beat, rest = divmod(step, 4)
        beat = min(beat, len(self.beats) - 2)
        return self.beats[beat] + (self.beats[beat + 1] - self.beats[beat]) * rest / 4

    def allowed(self, step, need=0.3):
        return self.table[min(step // 8, len(self.table) - 1)] >= need

    def root(self, step):
        k = min(step // 8, len(self.bass) - 1)
        return int(self.bass[k]) if self.table[k][self.bass[k]] >= 0.25 else int(self.table[k].argmax())

    def struck(self, step):
        """Force du coup que la piste joue déjà ici."""
        k = int(self.at(step) * self.hits_rate)
        return float(self.hits[max(k - 3, 0):k + 4].max()) if k < len(self.hits) else 0.0


def write_forge(p, bars, dense):
    """Couche 1. dense (0 à 1) par mesure : la même forge joue plus ou moins de coups."""
    style = p.theme["style"]
    metal = {"nef": -9, "forge": -4, "verre": -10, "horloge": -7, "broyeur": -7, "gorge": -11}[style]
    for bar in range(bars):
        base, d = bar * 16, dense[bar]
        # Enclumes : le rythme du motif, sur les notes de l'accord
        for i, (step, n) in enumerate(STEPS):
            if step // 16 != bar % 2 or (d < 0.5 and i not in (0, 3, 6)):
                continue
            s = base + step % 16
            note = nearest(p.allowed(s, 0.4), motif.accorde(p.tonic, 67) + n, 60, 84)
            if note is not None and style != "gorge":
                p.forge.pose(enclume(note, 0.7, 2 if i in (0, 3) else 1, bar + i), p.at(s), metal - (0 if i in (0, 3) else 3), 0.35 * (-1) ** i)
        # Coups graves : seulement là où la piste frappe déjà, ou sur la barre
        for s in range(base, base + 16, 2):
            force = p.struck(s)
            if s % 16 == 0 or force > 0.62:
                p.forge.pose(coup("caisse", s // 2, 0.85), p.at(s), -9 + 3 * min(force, 1.0) - (0 if s % 16 == 0 else 3))
        # Machines : tambours de frein et cliquets, une couleur par style
        if style in ("forge", "broyeur"):
            for s, v in ((3, -8), (10, -5), (14, -9)) if d < 0.5 else ((2, -9), (3, -7), (7, -9), (10, -4), (11, -9), (14, -7)):
                p.forge.pose(coup("tambour" if v > -6 else "tambour_doux", s + bar, 0.8 if s % 3 else 1.0, 0.7), p.at(base + s), v - 6, 0.5 if s % 2 else -0.4)
        if style in ("broyeur", "horloge") or (style == "forge" and d >= 0.5):
            for s in range(0, 16, 4 if style == "horloge" else 2):
                p.forge.pose(coup("cliquet", s + bar, 1.3 if s % 8 else 1.1, 0.12), p.at(base + s + (2 if style == "horloge" else 1)), -19 + 2 * (s % 8 == 0), 0.6 * (-1) ** (s // 2))
        if style == "gorge":
            for s, v in ((0, -4), (3, -9), (6, -6), (10, -5), (12, -8), (13, -11)):
                p.forge.pose(coup("bois", s, 0.7, 0.8), p.at(base + s), v - 4, 0.4 * (-1) ** s)
                if v > -7:
                    p.forge.pose(coup("tom", s + bar, 0.75, 1.0), p.at(base + s), v - 3, -0.3 * (-1) ** s)
        if style in ("nef", "verre") and d >= 0.5:
            for s in (0, 6, 12):
                p.forge.pose(coup("etouffe", s + bar, 0.8, 0.8), p.at(base + s), -9, 0.3)
        if bar % 8 == 7:   # relance avant une nouvelle phrase
            p.forge.pose(coup("montee", 0, 1.0, 1.6), p.at(base + 15) + (p.at(base + 15) - p.at(base + 14)) - 1.45, -15)
            for k in range(4):
                p.forge.pose(timbale(motif.accorde(p.root(base + 15), 40), k, k > 1), p.at(base + 12 + k), -14 + 2 * k)
        # Archets graves : la fondamentale en croches, accent toutes les trois (la boiterie du marteau)
        for s in range(0, 16, 2):
            if d < 0.5 and s not in (0, 6, 12):
                continue
            root = motif.accorde(p.root(base + s), 38)
            strong = s in (0, 6, 12)
            p.archets.pose(archet(root, s // 2 + bar, strong), p.at(base + s), -7 if strong else -11, -0.15)
            if strong and d >= 0.5:
                p.archets.pose(archet(root + 12, s // 2, True), p.at(base + s), -11, 0.2)


def write_voices(p, bars, dense):
    """Couche 2 : nappes, puis le motif là où il est consonant."""
    style = p.theme["style"]
    quotes = find_quotes(p, bars)
    busy = {b for q in quotes for b in range(q["bar"], q["bar"] + q["span"])}
    top = motif.accorde(p.tonic, 65)
    for half in range(bars * 2):
        s, d = half * 8, dense[half // 2]
        # Une nappe tient tant que l'accord ne change pas
        chord = tuple(np.flatnonzero(p.allowed(s, 0.42)))
        if half and half % 8 and chord == previous and p.root(s) == p.root(s - 8):
            continue
        previous = chord
        length = 1
        while (half + length) % 8 and half + length < bars * 2 and tuple(np.flatnonzero(p.allowed(s + 8 * length, 0.42))) == chord \
                and p.root(s + 8 * length) == p.root(s):
            length += 1
        begin = p.at(s)
        end = p.at(min(s + 8 * length, bars * 16 - 1)) if s + 8 * length < bars * 16 else p.count / RATE
        seconds = round(max(end - begin - 0.05, 0.3), 2)
        allowed = p.allowed(s, 0.42)
        root = p.root(s)
        low = motif.accorde(root, 36)
        pedal = {"gorge": souffle_grave, "forge": None}.get(style, None)
        if pedal:
            p.voix.pose(pedal(motif.accorde(root, 38), seconds, half), begin, -5)
        else:
            p.voix.pose(cordes("basses", low, seconds, 0.05, 0.25), begin, -8)
        p.voix.pose(vapeur(low + 12, seconds, "Loud" if d >= 0.5 else "Quiet", half), begin, -8, -0.2)
        middle = nearest(allowed, low + 19, 50, 62, (low + 12,))
        if middle is not None:
            p.voix.pose(cuivres("cor" if style != "broyeur" else "trombone", middle, seconds, 0.08, 0.25) if d >= 0.5
                        else cordes("celli", middle, seconds), begin, -9, 0.3)
            p.voix.pose(vapeur(middle, seconds, "Quiet", half + 3), begin, -13, 0.3)
        if d >= 0.5 and half // 2 not in busy:
            high = nearest(allowed, top, 62, 76)
            if high is not None:
                top = high
                p.voix.pose(cordes("violons", high, seconds, 0.1, 0.3), begin, -8, -0.35)
                p.voix.pose(cordes("altos", nearest(allowed, high - 5, 55, high - 2, ()) or high, seconds), begin, -10, 0.25)
                if style in ("verre", "horloge"):
                    p.voix.pose(scie([(high + 12, seconds)], 0.4, half), begin, -14, 0.4)
        if style == "horloge" and half % 2 == 0:   # l'horloge de l'Astrarique : une cloche fêlée à chaque mesure
            bell = nearest(allowed, motif.accorde(p.tonic, 72), 67, 84)
            if bell is not None:
                p.voix.pose(felee(bell, 1.8), begin, -11, -0.4)
    for q in quotes:
        play_quote(p, q)
    p.quotes = quotes


def find_quotes(p, bars):
    """Endroits où le motif, dans le ton du morceau (ou à la quinte, à la quarte), ne joue que des notes que la piste joue."""
    found = []
    temps = np.array(motif.TEMPS)
    starts = motif.debuts()
    for bar in range(0, bars - 3, 2):
        for move in (0, 7, 5):
            for notes, whole in ((motif.NOTES, True), (motif.NOTES[:4], False)):
                marks = []
                for n, at, d in zip(notes, starts, temps):
                    s = int(bar * 16 + at * 4)
                    marks.append((p.table[min(s // 8, len(p.table) - 1)][(p.tonic + move + n) % 12], d))
                weights = np.array([m[1] for m in marks])
                values = np.array([m[0] for m in marks])
                mean = float((values * weights).sum() / weights.sum())
                if values[weights >= 1.5].min() >= 0.2 and mean >= 0.42:
                    found.append({"bar": bar, "move": move, "notes": notes, "span": 3 if whole else 2,
                                  "score": round(mean + 0.12 * whole + 0.06 * (move == 0) + 0.06 * (bar % 8 == 0), 3)})
    found.sort(key=lambda q: -q["score"])
    kept = []
    for q in found:
        if all(abs(q["bar"] - k["bar"]) >= 6 for k in kept) and len(kept) < max(2, bars // 14):
            kept.append(q)
    return sorted(kept, key=lambda q: q["bar"])


def play_quote(p, q):
    style = p.theme["style"]
    root = motif.accorde(p.tonic + q["move"], 60)
    starts = motif.debuts()
    line = []
    for i, n in enumerate(q["notes"]):
        s = q["bar"] * 16 + starts[i] * 4
        length = round(motif.TEMPS[i] * 60 / p.theme["bpm"], 3)
        begin = p.at(int(s))
        line.append((root + 12 + n, length))
        p.voix.pose(enclume(root + 12 + n, min(length, 1.2), 2, i), begin, -4, -0.1)
        p.voix.pose(cuivres("cor", root + n - (12 if root + n > 64 else 0), length * 0.95), begin, -3, 0.25)
        p.voix.pose(cuivres("trombone", root - 12 + n, length * 0.95), begin, -5, -0.25)
        p.voix.pose(cordes("violons", root + 12 + n, length, 0.04, 0.2), begin, -4, -0.3)
        p.voix.pose(vapeur(root + n, length, "Loud", i), begin, -7)
    if style in ("verre", "horloge", "nef"):
        p.voix.pose(scie(line, 0.5), p.at(q["bar"] * 16), -9, 0.35)


def dense_of(theme, bars_total):
    """Densité par mesure : phrases de 4 mesures, de plus en plus pleines d'un tour à l'autre."""
    shapes = {0: (0.3, 0.7, 0.4, 1.0), 1: (0.7, 1.0, 0.5, 1.0), 2: (0.2, 0.7, 1.0, 1.0), 3: (1.0, 1.0, 0.6, 1.0)}
    out = []
    for bar in range(bars_total):
        turn = bar // theme["bars"] if theme.get("passes", 1) > 1 else (bar // 16) % 2
        out.append(shapes[turn % 4][(bar // 4) % 4])
    return out


def compose(track, theme):
    """(trois couches, partition). Les couches ont la même durée : passes × boucle."""
    loop = loop_of(track, theme)
    bar = 4 * 60.0 / theme["bpm"]
    loop = level_ride(loop, bar)
    tenues, coups = separate(loop)
    beats = beats_of(loop, theme)
    table, bass = salience(tenues, beats)
    strength = onsets(np.concatenate([loop, loop[:RATE]]))
    passes = theme.get("passes", 1)
    size = len(loop)
    bars = theme["bars"] * passes
    beats_all = np.concatenate([beats[:-1] + k * size / RATE for k in range(passes)] + [[beats[-1] + (passes - 1) * size / RATE]])
    hits = (np.tile(strength[0][:int(round(size / RATE * strength[1]))], passes), strength[1])
    p = Partition(size * passes, beats_all, np.tile(table, (passes, 1)), np.tile(bass, passes), theme, hits)
    dense = dense_of(theme, bars)
    write_forge(p, bars, dense)
    write_voices(p, bars, dense)
    tenues, coups = np.tile(tenues, (passes, 1)), np.tile(coups, (passes, 1))
    full = loudness(loop)
    def at_level(samples, relative):
        return samples * 10 ** ((full + relative - loudness(samples)) / 20)
    forge = reverb(peak_limit(at_level(p.forge.samples, -7.0), -3.0, circular=True), 0.16, 1.6, 0.8, circular=True)
    archets = reverb(at_level(p.archets.samples, -10.0), 0.12, 1.4, 0.7, circular=True)
    voix = reverb(at_level(p.voix.samples, -6.5), 0.3, 2.6, 0.65, circular=True)
    kept = theme.get("base_drums", DRUMS_IN_BASE)
    layers = [tenues + kept * coups, (1 - kept) * coups + forge + archets, voix]
    # Même gain pour les trois : le mélange plein tient sous 0 dB à FULL_LUFS
    total = sum(layers)
    gain = 10 ** ((FULL_LUFS - loudness(total)) / 20)
    for _ in range(2):
        limited = peak_limit(total * gain, -1.0, circular=True)
        gain *= 10 ** ((FULL_LUFS - loudness(limited)) / 20)
    limited = peak_limit(total * gain, -1.0, circular=True)
    curve = np.abs(limited).max(1) / np.maximum(np.abs(total).max(1), 1e-6)
    curve = np.where(np.abs(total).max(1) > 1e-4, curve, gain)
    curve = uniform_filter1d(curve, 65, mode="wrap")[:, None].astype(np.float32)
    return [layer * curve for layer in layers], p, loop

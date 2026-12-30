"""Pistes de combat propres à Unreal : boucle refaite sur la mesure, puis trois vraies couches.

  <thème>_0  le morceau sans ses coups : toutes les parties tenues, aigu compris, et un tiers de la batterie. Seul, il ne
             sonne donc pas étouffé (S50) ; le jeu le baisse aux pauses.
  <thème>_1  la batterie du morceau, plus la forge : enclumes accordées, tambours de frein, cliquets, archets graves
  <thème>_2  les voix ajoutées : orgue à vapeur, cordes, cuivres, didgeridoo, scie, et le motif là où l'harmonie l'accepte
Les trois ensemble : le morceau d'origine entier, plus la forge.

Règle d'écriture : une note ajoutée est toujours une note que la piste joue déjà à cet instant (relevé des partiels, demi-mesure
par demi-mesure). Le rythme des enclumes est celui du motif (motif.py).

Dernière phase d'un boss : <thème>_final, la même piste passée par son caractère (prepare) puis son contre-chant (write_finale).
"""
import itertools

import numpy as np
from scipy.ndimage import median_filter, uniform_filter1d
from scipy.signal import find_peaks

import motif
from banc import (RATE, Piste, archet, band, bend, cordes, coup, cuivres, enclume, felee, loudness, peak_limit, reverb, scie, souffle_grave,
                  timbale, vapeur)

FFT, HOP = 4096, 1024
HARMONIC_FRAMES = 31      # ~0,7 s : une note tenue dure plus, un coup de batterie moins
PERCUSSIVE_BINS = 47      # ~500 Hz : une attaque est large, une note est étroite
DRUMS_IN_BASE = 0.32
FULL_LUFS = -14.0

# bpm = pulsation lente (4 par mesure) mesurée ; start = premier temps (s) ; bars = longueur de la boucle en mesures de 4 ;
# passes = tours écrits à la suite (variations) ; base_drums = part de batterie gardée sous la pause (l'aigu en dépend) ; air = aigu ajouté aux tenues ;
# couture = mesures de fondu de timbre au raccord (sewn) ; tail = queue du morceau gardée par-dessus la reprise (s).
THEMES = {
    "arena":                {"bpm": 80.0, "start": 0.0, "bars": 36, "tonic": 0, "style": "nef", "roll": 0.007, "couture": 2},
    "arena_cour_b":         {"bpm": 70.23, "start": 0.0, "bars": 20, "tonic": 2, "style": "nef", "tail": 1.6, "free": True, "couture": 1},
    "arena_fonderie_a":     {"bpm": 95.0, "start": 0.0, "bars": 32, "tonic": 0, "style": "forge"},
    "arena_fonderie_b":     {"bpm": 85.0, "start": 0.0, "bars": 38, "tonic": 9, "style": "forge", "roll": 0.048, "base_drums": 0.55, "air": 0.4, "couture": 2},
    "arena_radome_a":       {"bpm": 90.0, "start": 0.366, "bars": 86, "tonic": 4, "style": "verre", "tail": 0.45, "roll": -0.014, "couture": 2},
    "arena_radome_b":       {"bpm": 80.0, "start": 36.0, "bars": 36, "tonic": 0, "style": "verre", "tail": 1.8, "couture": 2},
    "boss_astrarique":      {"bpm": 94.0, "start": 0.036, "bars": 32, "tonic": 1, "style": "horloge", "tail": 1.7, "passes": 2},
    "boss_contremaitre":    {"bpm": 113.0, "start": 0.0, "bars": 20, "tonic": 4, "style": "forge", "passes": 3},
    "boss_grand_recycleur": {"bpm": 84.0, "start": 0.037, "bars": 40, "tonic": 11, "style": "broyeur", "tail": 0.015, "roll": 0.0205, "passes": 2, "base_drums": 0.40},
    "boss_mere_crachat":    {"bpm": 87.5, "start": 0.0, "bars": 45, "tonic": 0, "style": "gorge", "base_drums": 0.40, "couture": 2},
    # Dernière phase : la même piste, passée par le caractère du boss (FINALES), puis son propre contre-chant.
    # source = piste ; speed = demi-tons de bande accélérée ou ralentie (le tempo suit) ; bpm et tonic sont ceux du résultat
    "boss_contremaitre_final":    {"source": "boss_contremaitre", "speed": 2, "bpm": 126.838, "start": 0.0, "bars": 20, "tonic": 6, "style": "forge", "passes": 2, "couture": 1},
    "boss_grand_recycleur_final": {"source": "boss_grand_recycleur", "speed": 1, "bpm": 88.995, "start": 0.0349, "bars": 40, "tonic": 0, "style": "broyeur", "tail": 0.015, "roll": 0.0193, "base_drums": 0.40, "couture": 1},
    "boss_mere_crachat_final":    {"source": "boss_mere_crachat", "speed": -3, "bpm": 73.578, "start": 0.0, "bars": 24, "take": 45, "tonic": 9, "style": "gorge", "base_drums": 0.50, "couture": 1},
    "boss_astrarique_final":      {"source": "boss_astrarique", "bpm": 94.0, "start": 0.036, "bars": 32, "tonic": 1, "style": "horloge", "tail": 1.7, "couture": 1},
}


# Moments d'un thème à plusieurs tours : (mesure de départ, scène), sur la durée totale. Sans entrée : « plein » partout.
#   plein  tout joue            sec    ni voix ni croches d'archets : la piste et l'enclume
#   forge  la batterie de la piste s'arrête, la forge mène, archets en doubles croches
#   pont   la piste recule derrière un tapis d'orgue et de cloches ; deux enclumes par mesure, puis la pression remonte.
#          En couche 2, la relève : forge serrée et cuivres sur ce tapis. Le jeu la monte avec la mêlée ; le pont garde
#          sa couleur mais ne fait plus de creux
#   serre  tout joue, archets en doubles croches, voix pleines
SCENES = {
    "boss_contremaitre": ((0, "sec"), (4, "plein"), (20, "forge"), (32, "serre"), (40, "pont"), (48, "serre")),
    "boss_astrarique": ((0, "plein"), (32, "forge"), (44, "pont"), (52, "serre")),
    "boss_grand_recycleur": ((0, "plein"), (40, "forge"), (52, "pont"), (60, "serre")),
}


def scenes_of(name, total):
    """Scène de chaque mesure. Une dernière phase n'en a qu'une : tout joue, la forge en doubles croches."""
    if name.endswith("_final"):
        return ["final"] * total
    out = ["plein"] * total
    for begin, kind in SCENES.get(name, ()):
        out[begin:] = [kind] * (total - begin)
    return out


def only(kind, scenes):
    """Niveaux de gate : cette scène seule."""
    return {k: 0.0 for k in set(scenes) - {kind}}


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


def rolled(loop, theme):
    """roll (s, mesuré) : la première frappe de la piste tombe à l'instant zéro du fichier, donc sur la barre du jeu."""
    return np.roll(loop, -int(round(theme.get("roll", 0.0) * RATE)), axis=0)


def tinted(parts, theme, most=8.0, bars=None, look=1.0):
    """couture (mesures) : le timbre des dernières mesures glisse vers celui des premières, et l'inverse, à mi-chemin sur la
    reprise. Le même filtre pour toutes les parties, réglé sur leur somme : le raccord est un fondu de couleur, pas une marche."""
    bars, loop = bars or theme["couture"], sum(parts)
    size, hop = 4096, 1024
    span = int(bars * 240.0 / theme["bpm"] * RATE)
    look = int(look * RATE)
    f = np.fft.rfftfreq(size, 1 / RATE)
    def color(x):
        power = np.mean([np.abs(np.fft.rfft(x[k:k + size].mean(1) * np.hanning(size))) ** 2 for k in range(0, len(x) - size, hop)], axis=0)
        centres = np.geomspace(40, 14000, 20)
        bands = [10 * np.log10(power[(f >= c / 1.2) & (f < c * 1.2)].mean() + 1e-9) for c in centres]
        return np.interp(np.log(np.maximum(f, 20)), np.log(centres), uniform_filter1d(np.array(bands), 3))
    gap = np.clip(color(loop[:look]) - color(loop[-look:]), -2 * most, 2 * most) / 2     # ce que la reprise change, bande par bande (dB)
    window = np.sqrt(np.hanning(size + 1)[:size])[:, None]
    # Un seul passage à cheval sur la reprise : le filtre se retourne au milieu, sans clic
    around = np.arange(-span - size, span + size)
    result = []
    for part in parts:
        out = part.copy()
        piece = part[around % len(part)]
        done = np.zeros_like(piece, dtype=float)
        for k in range(0, len(piece) - size, hop):
            t = np.clip((k - span - size / 2) / span, -1, 1)
            gain = 10 ** (-np.sign(t) * gap * (1 - abs(t)) ** 1.5 / 20)
            done[k:k + size] += np.fft.irfft(np.fft.rfft(piece[k:k + size] * window, axis=0) * gain[:, None], size, axis=0) * window / 2
        out[around[size:-size] % len(part)] = done[size:-size]
        result.append(out.astype(np.float32))
    return result


def sewn(loop, theme):
    """La piste d'origine, teintée au raccord ; sa fin résonne par-dessus son début."""
    if not theme.get("couture"):
        return loop
    out, look = tinted([loop], theme)[0], RATE
    last = np.concatenate([out[-look:] * np.linspace(0, 1, look)[:, None] ** 2, np.zeros((int(2.4 * RATE), 2))]).astype(np.float32)
    ring = reverb(last, 0.5, 2.4, 0.5)[look:look + int(2.4 * RATE)]
    out[:len(ring)] += ring
    return out.astype(np.float32)


def taped(track, theme):
    """speed : la bande tourne plus vite ou plus lentement. Hauteur et tempo bougent ensemble, sans artefact."""
    return bend(track, 2 ** (theme["speed"] / 12)) if theme.get("speed") else track


def spliced(x, order, unit, fade):
    """Morceaux de unit secondes remis dans l'ordre voulu. Le fondu finit juste avant le premier temps : l'attaque reste entière."""
    count, f = int(round(len(order) * unit * RATE)), int(fade * RATE)
    total = int(round(len(x) / RATE / unit))
    out = np.zeros((count, 2), np.float32)
    starts = [k for k in range(len(order)) if k == 0 or order[k] != (order[k - 1] + 1) % total]
    ramp = np.linspace(0, 1, f, dtype=np.float32)[:, None]
    for k, end in zip(starts, starts[1:] + [len(order)]):
        a, b = int(round(k * unit * RATE)), int(round(end * unit * RATE))
        piece = x[(int(round(order[k] * unit * RATE)) + np.arange(-f, b - a)) % len(x)].copy()
        piece[:f] *= ramp
        piece[-f:] *= 1 - ramp
        out[np.arange(a - f, b) % count] += piece
    return out


def turn_orders(track, theme):
    """Tours : les mêmes phrases dans un autre ordre, jamais deux fois à la même place ; on garde l'ordre aux raccords les plus doux."""
    bars, passes = theme["bars"], theme.get("passes", 1)
    unit = 8 if bars % 8 == 0 else 4
    size, count = int(unit * 240.0 / theme["bpm"] * RATE), bars // unit
    f = np.fft.rfftfreq(RATE, 1 / RATE)
    edges = np.searchsorted(f, np.geomspace(60, 12000, 13))
    def color(first):
        x = track[np.arange(first, first + RATE) % len(track)].mean(1)
        power = np.abs(np.fft.rfft(x * np.hanning(RATE))) ** 2
        return 10 * np.log10([power[a:b].sum() + 1e-9 for a, b in zip(edges[:-1], edges[1:])])
    heads, tails = [color(k * size) for k in range(count)], [color((k + 1) * size - RATE) for k in range(count)]
    step = np.array([[np.abs(h - t).mean() for h in heads] for t in tails])
    turns = [tuple(range(count))]
    while len(turns) < passes:
        free = [o for o in itertools.permutations(range(count)) if all(a != b for t in turns for a, b in zip(o, t))]
        last = len(turns) == passes - 1
        turns.append(min(free, key=lambda o: step[turns[-1][-1], o[0]] + sum(step[a, b] for a, b in zip(o, o[1:])) + last * step[o[-1], 0]))
    return [k * unit + b for t in turns for k in t for b in range(unit)]


# Ce que la dernière phase fait à la piste, un traitement par boss :
#   contremaitre     la cadence s'emballe (un ton plus haut, 127 au lieu de 113) ; tous les huit temps forts, il coupe le souffle
#   grand_recycleur  il broie sa propre musique : croches découpées, redites, bloquées
#   mere_crachat     la bande ralentit (tierce mineure plus bas), le cœur bat double ; elle avale la fin de chaque phrase
#   astrarique       le ciel tourne à l'envers : tout ce qui tient est joué à rebours, les coups restent à l'endroit
BROYE = ((0, 1, 2, 3, 4, 5, 6, 7), (0, 1, 2, 0, 1, 2, 6, 7), (4, 5, 4, 5, 2, 3, 6, 7), (0, 1, 0, 1, 0, 0, 0, 0),
         (6, 7, 4, 5, 2, 3, 0, 1), (0, 0, 2, 2, 4, 4, 6, 6), (0, 1, 2, 3, 2, 3, 3, 3))
BROYAGE = (0, 1, 2, 3, 0, 4, 1, 6, 2, 5, 0, 3, 4, 1, 5, 6)      # seize mesures avant de se répéter ; il se bloque toutes les quatre


def swallowed(x, beat, every):
    """La fin de chaque phrase glisse vers le grave et s'éteint, comme une bande qu'on freine."""
    size, out = int(beat * RATE), x.copy()
    for end in range(int(round(every * beat * RATE)), len(x) + 1, int(round(every * beat * RATE))):
        t = np.arange(size) / size
        at = end - size + (t - 0.42 * t ** 2) * size
        low = at.astype(int)
        part = (at - low)[:, None]
        out[end - size:end] = ((1 - part) * x[low] + part * x[np.minimum(low + 1, len(x) - 1)]) * (1 - 0.75 * t ** 2)[:, None]
    return out.astype(np.float32)


def prepare(track, theme):
    """(morceau entier, parties tenues, coups, instants des temps), tous tours compris, traitement de dernière phase fait."""
    whole = {**theme, "bars": theme.get("take", theme["bars"])}
    bar, passes = 240.0 / theme["bpm"], theme.get("passes", 1)
    loop = level_ride(sewn(rolled(loop_of(taped(track, theme), whole), whole), whole), bar)
    tenues, coups = separate(loop)
    beats = beats_of(loop, whole)
    boss = theme["name"][5:-6] if theme["name"].endswith("_final") else ""
    if boss == "astrarique":
        tenues = tenues[::-1].copy()
    order, per = list(range(theme["bars"])), 1            # en mesures
    if passes > 1:
        order = turn_orders(loop, theme)
    if boss == "mere_crachat":
        order = list(range(16, 40))
    if boss == "grand_recycleur":
        order, per = [b * 8 + e for k, b in enumerate(order) for e in BROYE[BROYAGE[k % len(BROYAGE)]]], 8
    if order != list(range(whole["bars"] * per)):
        unit = bar / per
        tenues, coups = spliced(tenues, order, unit, 0.05 if per == 1 else 0.012), spliced(coups, order, unit, 0.006)
        drift = beats - np.arange(len(beats)) * bar / 4   # chaque temps garde le jeu de sa phrase
        source = [order[k * per // 4] // per * 4 + k % 4 for k in range(len(order) * 4 // per)]
        beats = np.arange(len(source) + 1) * bar / 4 + np.append(drift[source], 0.0)
    if boss == "contremaitre":      # le souffle coupé : dernier temps de la huitième mesure, rien ne sort
        t = np.arange(len(tenues)) / RATE % (8 * bar)
        hush = np.interp(t, [0, 7.75 * bar - 0.012, 7.75 * bar, 8 * bar - 0.012, 8 * bar - 0.004], [1, 1, 0.03, 0.03, 1])[:, None].astype(np.float32)
        tenues, coups = tenues * hush, coups * hush
    if boss == "mere_crachat":
        tenues, coups = swallowed(tenues, bar / 4, 32), swallowed(coups, bar / 4, 32)
    return tenues + coups, tenues, coups, beats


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

for _name, _theme in THEMES.items():
    _theme["name"], _theme["seed"] = _name, sum(map(ord, _name))


def beats_of(track, theme):
    """Instants des temps lents. Tempo constant mesuré, sauf « free » : le temps suit les attaques de la piste."""
    count = theme["bars"] * 4
    step = 60.0 / theme["bpm"]
    grid = np.arange(count + 1) * step
    if not theme.get("free"):
        return grid + local_drift(track, theme, count + 1)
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


def attacks(track, hop=48, size=512, span=8):
    """Attaques à la milliseconde (hop / RATE), pour mesurer un décalage."""
    mono = np.pad(track.mean(1), (size // 2, size))
    window, parts = np.hanning(size), []
    frames = (len(mono) - size) // hop
    for a in range(0, frames, 20000):
        index = np.arange(size)[None, :] + hop * np.arange(a, min(a + 20000, frames))[:, None]
        parts.append(np.log1p(200 * np.abs(np.fft.rfft(mono[index] * window, axis=1))).astype(np.float32))
    spectrum = np.concatenate(parts)
    rise = np.maximum(spectrum[span:] - spectrum[:-span], 0).mean(1)
    return np.concatenate([np.zeros(span // 2), rise, np.zeros(span - span // 2)]), RATE / hop


def lag_of(a, b, rate, most=0.07):
    """(retard de b sur a en s, ressemblance 0 à 1)."""
    n, k = min(len(a), len(b)), int(most * rate)
    a, b = a[:n] - a[:n].mean(), b[:n] - b[:n].mean()
    values = [float(np.dot(a[k:-k], np.roll(b, -j)[k:-k])) for j in range(-k, k + 1)]
    best = int(np.argmax(values))
    return (best - k) / rate, values[best] / max(np.sqrt(float((a ** 2).sum() * (b ** 2).sum())), 1e-9)


def local_drift(track, theme, count):
    """Écart (s) de la piste à la grille, par phrases de 4 mesures : une phrase jouée plus libre garde sa forge
    avec elle. Sans attaque franche (nappe d'intro, ressemblance sous 0,15) il n'y a rien à suivre : la grille reste."""
    strength, rate = attacks(track)
    bar, out = 240.0 / theme["bpm"], np.zeros(count)
    comb = np.zeros(len(strength))
    for t in np.arange(0, len(track) / RATE, bar / 8):
        comb[int(t * rate):int(t * rate) + 3] = 1
    for first in range(0, theme["bars"], 4):
        i, j = int(first * bar * rate), int(min(first + 4, theme["bars"]) * bar * rate)
        lag, alike = lag_of(strength[i:j], comb[i:j], rate)
        if alike >= 0.15 and 0.004 < abs(lag) < 0.055:
            out[first * 4:(first + 4) * 4] = -lag
    out[-1] = 0.0
    return out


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
            left = spectrum[peaks].copy()
            for i, p in enumerate(peaks):     # un partiel n'est pas une note : on ôte à chaque pic ce que ses fondamentales expliquent
                if left[i] <= 0:
                    continue
                ratio = peaks[i + 1:] / p
                h = np.round(ratio)
                partial = (h >= 3) & (h <= 12) & (h != 4) & (h != 8) & (np.abs(12 * np.log2(ratio / np.maximum(h, 1))) < 0.35)
                left[i + 1:] -= partial * left[i] * np.where(h <= 6, 0.9, 0.6)
            for p, force in zip(peaks, left):
                if force < spectrum.max() * 0.03:
                    continue
                a3 = np.log(spectrum[p - 1:p + 2] + 1e-9)
                shift = 0.5 * (a3[0] - a3[2]) / (a3[0] - 2 * a3[1] + a3[2])
                midi = 69 + 12 * np.log2((p + shift) * RATE / size / 440)
                off = midi - round(midi)
                if abs(off) > 0.3:
                    continue
                table[int(round(midi)) % 12] += force ** 0.7 * (1 - abs(off))
                if midi < 53:
                    bass[int(round(midi)) % 12] += force
        out.append(table / max(table.max(), 1e-9))
        low.append(int(bass.argmax()) if bass.max() > 0 else int(table.argmax()))
    return np.array(out), np.array(low)


SHAPES = ((0, 4, 7), (0, 3, 7), (0, 7), (0, 3, 6), (0, 5, 7))      # majeur, mineur, quinte vide, diminué, quarte tenue


def chords_of(table, bass):
    """Accord joué par demi-mesure : (masque de 12 classes, fondamentale). Jamais deux notes à un demi-ton l'une de l'autre."""
    masks, roots = np.zeros(table.shape, bool), np.zeros(len(table), int)
    for k, row in enumerate(table):
        best = (-1e9, None, 0)
        for root in range(12):
            for shape in SHAPES:
                notes = [(root + n) % 12 for n in shape]
                inside = float(row[notes].sum())
                score = inside - 0.45 * (float(row.sum()) - inside) - 0.22 * len(notes) + 0.35 * (root == bass[k]) + 0.15 * (bass[k] in notes)
                if score > best[0]:
                    best = (score, notes, root)
        kept = [n for n in best[1] if row[n] >= 0.2] or [int(row.argmax())]
        masks[k, kept] = True
        roots[k] = bass[k] if bass[k] in kept else (best[2] if best[2] in kept else kept[0])
    return masks, roots


def nearest(allowed, wanted, low, high, avoid=()):
    """Note permise la plus proche de wanted, dans [low, high]."""
    options = [n for n in range(low, high + 1) if allowed[n % 12] and n not in avoid]
    return min(options, key=lambda n: abs(n - wanted)) if options else None


# --- Écriture ---------------------------------------------------------------------------------------------------------

STEPS = ((0, 0), (6, -5), (8, -4), (12, 3), (20, 2), (26, -1), (28, 0))   # le motif, en doubles croches sur deux mesures


class Frappes(Piste):
    """Une main, pas une horloge : chaque coup tombe à ±5 ms et ±1,5 dB près (graine fixe : le rendu est rejouable)."""
    def __init__(self, count, rng):
        super().__init__(count=count, loop=True)
        self.rng = rng

    def pose(self, sound, at, db=0.0, pan=0.0):
        super().pose(sound, at + self.rng.uniform(-0.005, 0.005), db + self.rng.uniform(-1.5, 1.5), pan)


class Partition:
    def __init__(self, count, beats, table, bass, theme, strength):
        self.count, self.beats, self.table, self.bass = count, beats, table, bass
        self.theme, self.tonic = theme, theme["tonic"]
        self.hits, self.hits_rate = strength
        self.chords, self.roots = chords_of(table, bass)
        rng = np.random.default_rng(theme["seed"])
        self.forge = Frappes(count, rng)                # couche 1
        self.archets = Frappes(count, rng)
        self.releve = Frappes(count, rng)               # la forge que le pont retire, rendue par la couche 2
        self.voix = Piste(count=count, loop=True)       # couche 2
        self.tapis = Piste(count=count, loop=True)      # sous le pont, dans la couche 0 : la pause ne tombe pas dans le vide
        self.quotes = []
        self.sung = {}                                  # demi-mesure -> classes du motif qui y sonnent
        self.notes = []                                 # (hauteur, départ, durée) de tout ce qui tient : voir controle.py

    def at(self, step):
        """Instant d'une double croche (16 par mesure), selon les temps de la piste."""
        beat, rest = divmod(step, 4)
        beat = min(beat, len(self.beats) - 2)
        return self.beats[beat] + (self.beats[beat + 1] - self.beats[beat]) * rest / 4

    def allowed(self, step):
        """Notes de l'accord, moins celles qu'un motif chanté au même moment frotterait d'un demi-ton."""
        k = min(step // 8, len(self.chords) - 1)
        mask = self.chords[k].copy()
        for n in self.sung.get(k, ()):
            mask[[(n + 1) % 12, (n - 1) % 12]] = False
        if not mask.any():
            mask[list(self.sung[k])[0]] = True
        return mask

    def root(self, step):
        k = min(step // 8, len(self.roots) - 1)
        mask = self.allowed(step)
        return int(self.roots[k]) if mask[self.roots[k]] else int(np.flatnonzero(mask)[0])

    def held(self, midi, begin, seconds):
        self.notes.append((int(midi), round(float(begin), 3), round(float(seconds), 3)))

    def struck(self, step):
        """Force du coup que la piste joue déjà ici."""
        k = int(self.at(step) * self.hits_rate)
        return float(self.hits[max(k - 3, 0):k + 4].max()) if k < len(self.hits) else 0.0


def write_forge(p, bars, dense, scenes):
    """Couche 1. dense (0 à 1) par mesure : la même forge joue plus ou moins de coups."""
    style = p.theme["style"]
    metal = {"nef": -9, "forge": -4, "verre": -10, "horloge": -7, "broyeur": -7, "gorge": -11}[style]
    for bar in range(bars):
        base, d, scene = bar * 16, dense[bar], scenes[bar]
        if scene == "pont":
            left = next((k for k in range(1, 9) if bar + k >= bars or scenes[bar + k] != "pont"), 8)     # mesures avant la fin du pont
            for s in (0, 8):
                note = nearest(p.allowed(base + s), motif.accorde(p.tonic, 67), 60, 84)
                p.forge.pose(enclume(note, 1.6, 2, bar + s), p.at(base + s), metal + 1, 0.3 if s else -0.3)
            p.forge.pose(coup("caisse", bar, 0.85), p.at(base), -9)
            if left <= 2:       # la pression remonte : timbale de plus en plus serrée
                for s in range(0, 16, 4 if left == 2 else 2):
                    p.forge.pose(timbale(motif.accorde(p.root(base + s), 40), s, left == 1), p.at(base + s), -16 + s * 0.4 + 3 * (left == 1))
            scene = "serre"
        forge, archets = (p.releve, p.releve) if scenes[bar] == "pont" else (p.forge, p.archets)
        led = 3.0 if scene == "forge" else 0.0     # sans batterie, la forge porte le rythme
        # Enclumes : le rythme du motif, sur les notes de l'accord
        for i, (step, n) in enumerate(STEPS):
            if step // 16 != bar % 2 or (d < 0.5 and i not in (0, 3, 6)):
                continue
            s = base + step % 16
            note = nearest(p.allowed(s), motif.accorde(p.tonic, 67) + n, 60, 84)
            if note is not None and style != "gorge":
                forge.pose(enclume(note, 0.7, 2 if i in (0, 3) else 1, bar + i), p.at(s), metal + led - (0 if i in (0, 3) else 3), 0.35 * (-1) ** i)
        # Coups graves : seulement là où la piste frappe déjà, ou sur la barre
        for s in range(base, base + 16, 2):
            force = p.struck(s)
            if s % 16 == 0 or force > 0.62 or (led and s % 8 in (0, 6)):
                forge.pose(coup("caisse", s // 2, 0.85), p.at(s), led - 9 + 3 * min(force, 1.0) - (0 if s % 16 == 0 else 3))
        # Machines : tambours de frein et cliquets, une couleur par style
        if style in ("forge", "broyeur"):
            for s, v in ((3, -8), (10, -5), (14, -9)) if d < 0.5 else ((2, -9), (3, -7), (7, -9), (10, -4), (11, -9), (14, -7)):
                forge.pose(coup("tambour" if v > -6 else "tambour_doux", s + bar, 0.8 if s % 3 else 1.0, 0.7), p.at(base + s), v - 6 + led, 0.5 if s % 2 else -0.4)
        if style in ("broyeur", "horloge") or (style == "forge" and d >= 0.5):
            for s in range(0, 16, 4 if style == "horloge" else 2):
                forge.pose(coup("cliquet", s + bar, 1.3 if s % 8 else 1.1, 0.12), p.at(base + s + (2 if style == "horloge" else 1)), -19 + 2 * (s % 8 == 0), 0.6 * (-1) ** (s // 2))
        if style == "gorge":
            for s, v in ((0, -4), (3, -9), (6, -6), (10, -5), (12, -8), (13, -11)):
                forge.pose(coup("bois", s, 0.7, 0.8), p.at(base + s), v - 4, 0.4 * (-1) ** s)
                if v > -7:
                    forge.pose(coup("tom", s + bar, 0.75, 1.0), p.at(base + s), v - 3, -0.3 * (-1) ** s)
        if style in ("nef", "verre") and d >= 0.5:
            for s in (0, 6, 12):
                forge.pose(coup("etouffe", s + bar, 0.8, 0.8), p.at(base + s), -9, 0.3)
        if bar % 8 == 7 or bar == bars - 1:   # relance avant une nouvelle phrase, et avant la reprise
            forge.pose(coup("montee", 0, 1.0, 1.6), p.at(base + 15) + (p.at(base + 15) - p.at(base + 14)) - 1.45, -15)
            for k in range(4):
                forge.pose(timbale(motif.accorde(p.root(base + 15), 40), k, k > 1), p.at(base + 12 + k), -14 + 2 * k)
        # Archets graves : la fondamentale en croches, accent toutes les trois (la boiterie du marteau)
        fast = scene in ("forge", "serre", "final")
        for s in range(0, 16, 1 if fast else 2):
            if (d < 0.5 or scene == "sec") and s not in (0, 6, 12):
                continue
            if fast and s % 2 and s % 8 not in (3, 7):
                continue
            root = motif.accorde(p.root(base + s), 38)
            strong = s in (0, 6, 12)
            archets.pose(archet(root, s // 2 + bar, strong), p.at(base + s), -7 if strong else -11, -0.15)
            if strong and d >= 0.5:
                archets.pose(archet(root + 12, s // 2, True), p.at(base + s), -11, 0.2)


def write_voices(p, bars, dense, scenes):
    """Couche 2 : nappes, puis le motif là où il est consonant."""
    style = p.theme["style"]
    busy = {b for q in p.quotes for b in range(q["bar"], q["bar"] + q["span"])}
    top = motif.accorde(p.tonic, 65)
    for half in range(bars * 2):
        s, d, scene = half * 8, dense[half // 2], scenes[half // 2]
        if scene == "sec":
            previous = None
            continue
        # Une nappe tient tant que l'accord ne change pas
        chord = tuple(np.flatnonzero(p.allowed(s)))
        if half % 8 and chord == previous and p.root(s) == p.root(s - 8):
            continue
        previous = chord
        length = 1
        while (half + length) % 8 and half + length < bars * 2 and tuple(np.flatnonzero(p.allowed(s + 8 * length))) == chord \
                and p.root(s + 8 * length) == p.root(s):
            length += 1
        if scenes[half // 2] != scenes[min((half + length - 1) // 2, bars - 1)]:
            length = 2 - half % 2
        begin = p.at(s)
        end = p.at(min(s + 8 * length, bars * 16 - 1)) if s + 8 * length < bars * 16 else p.count / RATE
        seconds = round(max(end - begin - 0.05, 0.3), 2)
        allowed = p.allowed(s)
        root = p.root(s)
        low = motif.accorde(root, 36)
        if scene == "pont":
            write_bridge(p, half, begin, seconds, low, allowed)
            continue
        pedal = {"gorge": souffle_grave, "forge": None}.get(style, None)
        if pedal:
            p.voix.pose(pedal(motif.accorde(root, 38), seconds, half), begin, -5)
        else:
            p.voix.pose(cordes("basses", low, seconds, 0.05, 0.25), begin, -8)
        p.held(low, begin, seconds)
        p.voix.pose(vapeur(low + 12, seconds, "Loud" if d >= 0.5 else "Quiet", half), begin, -8, -0.2)
        middle = nearest(allowed, low + 19, 50, 62, (low + 12,))
        if middle is not None:
            p.held(middle, begin, seconds)
            p.voix.pose(cuivres("cor" if style != "broyeur" else "trombone", middle, seconds, 0.08, 0.25) if d >= 0.5
                        else cordes("celli", middle, seconds), begin, -9, 0.3)
            p.voix.pose(vapeur(middle, seconds, "Quiet", half + 3), begin, -13, 0.3)
        if d >= 0.5 and half // 2 not in busy:
            high = nearest(allowed, top, 62, 76)
            if high is not None:
                top = high
                p.voix.pose(cordes("violons", high, seconds, 0.1, 0.3), begin, -8, -0.35)
                inner = nearest(allowed, high - 5, 55, high - 2, ()) or high
                p.voix.pose(cordes("altos", inner, seconds), begin, -10, 0.25)
                p.held(high, begin, seconds)
                p.held(inner, begin, seconds)
                if style in ("verre", "horloge"):
                    p.voix.pose(scie([(high + 12, seconds)], 0.4, half), begin, -14, 0.4)
        if style == "horloge" and half % 2 == 0:   # l'horloge de l'Astrarique : une cloche fêlée à chaque mesure
            bell = nearest(allowed, motif.accorde(p.tonic, 72), 67, 84)
            if bell is not None:
                p.voix.pose(felee(bell, 1.8), begin, -11, -0.4)
                p.held(bell, begin, min(seconds, 1.0))
    for q in p.quotes:
        play_quote(p, q)


def write_bridge(p, half, begin, seconds, low, allowed):
    """Le pont : un tapis d'orgue et de cordes (couche 0), une cloche fêlée qui descend l'accord ; les cuivres enflent (couche 2)."""
    notes = [n for n in range(low + 7, low + 31) if allowed[n % 12]]
    spread = notes[::max(len(notes) // 4, 1)][:4] or [low + 12]
    p.tapis.pose(cordes("basses", low, seconds, 0.15, 0.5), begin, -6)
    p.held(low, begin, seconds)
    for k, n in enumerate(spread):
        p.tapis.pose(vapeur(n, seconds, "Quiet", half + k), begin, -8, 0.5 - 0.33 * k)
        p.tapis.pose(cordes("celli" if n < 55 else "altos", n, seconds, 0.2, 0.5), begin, -10, 0.33 * k - 0.5)
        p.voix.pose(cuivres("trombone" if n < 55 else "cor", n, seconds, 0.4, 0.3), begin, -9, 0.33 * k - 0.5)
        p.held(n, begin, seconds)
    bells = [n for n in range(67, 86) if allowed[n % 12]][::-1]
    if bells:
        p.tapis.pose(felee(bells[half % len(bells)], 2.6), begin, -9, 0.4 if half % 2 else -0.4)
        p.held(bells[half % len(bells)], begin, min(seconds, 1.0))


def find_quotes(p, bars, scenes):
    """Endroits où le motif, dans le ton du morceau (ou à la quinte, à la quarte), ne joue que des notes que la piste joue."""
    found = []
    temps = np.array(motif.TEMPS)
    starts = motif.debuts()
    for bar in range(0, bars - 3, 2):
        if {"sec", "pont"} & set(scenes[bar:bar + 3]):
            continue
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
    for q in kept:
        for n, at, d in zip(q["notes"], starts, temps):
            first = int(q["bar"] * 16 + at * 4)
            for k in range(first // 8, (first + int(d * 4) - 1) // 8 + 1):
                p.sung.setdefault(k, set()).add(int(p.tonic + q["move"] + n) % 12)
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
        p.held(root + n, begin, length * 0.95)
        p.voix.pose(enclume(root + 12 + n, min(length, 1.2), 2, i), begin, -4, -0.1)
        p.voix.pose(cuivres("cor", root + n - (12 if root + n > 64 else 0), length * 0.95), begin, -3, 0.25)
        p.voix.pose(cuivres("trombone", root - 12 + n, length * 0.95), begin, -5, -0.25)
        p.voix.pose(cordes("violons", root + 12 + n, length, 0.04, 0.2), begin, -4, -0.3)
        p.voix.pose(vapeur(root + n, length, "Loud", i), begin, -7)
    if style in ("verre", "horloge", "nef"):
        p.voix.pose(scie(line, 0.5), p.at(q["bar"] * 16), -9, 0.35)


MIROIR = tuple(-n for n in motif.NOTES)
REBOURS = tuple(motif.NOTES[::-1])


def chant(p, bars, notes, temps, every, low, high, hands, late=0, length=None):
    """Contre-chant : le contour voulu, sur les notes de l'accord du moment. Une note qui sort de l'accord s'arrête avec lui.
    late = départ en doubles croches (canon) ; hands = ((prise(note, s, tour), dB, côté)…)."""
    top = motif.accorde(p.tonic, low + 5)
    for first in range(0, bars, every):
        for i, (n, at, d) in enumerate(zip(notes, motif.debuts(temps), temps)):
            s, stop = first * 16 + late + int(at * 4), first * 16 + late + int((at + d) * 4)
            if s >= bars * 16:
                continue
            note = nearest(p.allowed(s), top + n, low, high)
            if note is None:
                continue
            end = s + 1
            while end < min(stop, bars * 16 - 1) and p.allowed(end)[note % 12]:
                end += 1
            begin = p.at(s)
            seconds = round(max(p.at(end) - begin, 0.12), 2)
            for take, db, pan in hands:
                p.voix.pose(take(note, seconds if length is None else min(seconds, length), i), begin, db, pan)
            p.held(note, begin, seconds * 0.95)


def write_finale(p, bars):
    """La dernière phase : une idée par boss, pas plus de bruit."""
    boss = p.theme["name"][5:-6]
    long = tuple(2 * t for t in motif.TEMPS)
    if boss == "contremaitre":
        # L'enclume doublée : chaque coup a son écho une double croche plus tard, à l'octave ; le motif élargi aux trombones dessous
        for bar in range(bars):
            for i, (step, n) in enumerate(STEPS):
                s = bar * 16 + step % 16
                if step // 16 != bar % 2 or (bar % 8 == 7 and step % 16 >= 12):
                    continue
                note = nearest(p.allowed(s), motif.accorde(p.tonic, 67) + n, 60, 84)
                if note is not None:
                    p.forge.pose(enclume(note + 12, 0.3, 2, bar + i), p.at(s) + (p.at(s + 1) - p.at(s)), -5, -0.5 * (-1) ** i)
            if bar % 8 == 7:        # le souffle coupé : seul le cliquet remonte, puis tout retombe
                for k in range(6):
                    p.forge.pose(coup("cliquet", k, 1.2 + 0.08 * k, 0.12), p.at(bar * 16 + 12) + k * (p.at(bar * 16 + 13) - p.at(bar * 16 + 12)) * 0.62, -12 + k, 0)
            if bar % 8 == 0:
                p.forge.pose(coup("gong_fort", bar, 1.0, 2.0), p.at(bar * 16), -14)
        chant(p, bars, motif.NOTES, long, 5, 40, 58, ((lambda n, s, i: cuivres("trombone", n, s, 0.02, 0.2), -1, -0.3), (lambda n, s, i: cuivres("tuba", max(n - 12, 29), s, 0.02, 0.2), -5, 0.3),
                                                     (lambda n, s, i: vapeur(n + 12, s, "Loud", i), -6, 0.0)))
    elif boss == "grand_recycleur":
        # Il recrache le motif à l'envers, chaque note hachée en croches, puis en doubles
        for first in range(0, bars, 4):
            s = first * 16
            for i, (n, d) in enumerate(zip(REBOURS, (8, 8, 8, 8, 12, 4, 16))):
                every = 1 if i in (4, 5) else 2
                for k in range(0, d - (6 if i == 6 else 0), every):
                    note = nearest(p.allowed(s + k), motif.accorde(p.tonic, 50) + n, 45, 62)
                    begin = p.at(s + k)
                    length = round((p.at(s + k + 1) - p.at(s + k)) * every * 0.62, 3)
                    p.voix.pose(cuivres("trombone", note, length, 0.008, 0.05), begin, -2 - 3 * (k % 4 > 0), 0.35 * (-1) ** i)
                    p.voix.pose(vapeur(note + 12, length, "Loud", i), begin, -6 - 3 * (k % 4 > 0), -0.35 * (-1) ** i)
                    p.held(note, begin, length)
                s += d
        for bar in range(3, bars, 4):       # la machine se bloque : tambours de frein en rafale
            for k in range(8):
                p.forge.pose(coup("tambour", k + bar, 0.7 + 0.05 * k, 0.4), p.at(bar * 16 + 8 + k), -13 + k, 0.5 * (-1) ** k)
    elif boss == "mere_crachat":
        # Le cœur bat double sous la bande ralentie ; tuba et souffle portent le motif au plus grave, l'orgue répond en miroir
        for bar in range(bars):
            for s, v in ((0, -2), (3, -6), (8, -3), (11, -7)):
                p.forge.pose(coup("caisse", s + bar, 0.7), p.at(bar * 16 + s), v - 2)
                p.forge.pose(coup("peau", s + bar, 0.62, 1.2), p.at(bar * 16 + s), v - 4, 0.15)
            for s in (2, 5, 6, 7, 10, 13, 14, 15):
                p.forge.pose(coup("bois", s + bar, 1.05 if s % 2 else 0.9, 0.35), p.at(bar * 16 + s), -15 + (s > 12) * 3, 0.5 * (-1) ** s)
        chant(p, bars, motif.NOTES, long, 6, 33, 50, ((lambda n, s, i: cuivres("tuba", n, s, 0.05, 0.3), -1, -0.2), (lambda n, s, i: cuivres("trombone", n + 12, s, 0.05, 0.3), -4, 0.2),
                                                     (lambda n, s, i: souffle_grave(n, s, i), -7, 0.0)))
        chant(p, bars, MIROIR, motif.TEMPS, 6, 62, 79, ((lambda n, s, i: vapeur(n, s, "Loud", i, 3.0), -6, 0.4), (lambda n, s, i: cordes("altos", n, s, 0.05, 0.3), -8, 0.4)), late=52)
    elif boss == "astrarique":
        # Deux horloges : cloches tous les trois temps contre la mesure de quatre ; le motif et son miroir en canon d'une mesure
        for k, s in enumerate(range(0, bars * 16, 12)):
            notes = [n for n in range(67, 89) if p.allowed(s)[n % 12]][::-1]
            bell = notes[k * 2 % len(notes)]
            p.voix.pose(felee(bell, 1.6), p.at(s), -6, 0.6 * np.cos(k * np.pi / 4))
            p.held(bell, p.at(s), 0.45)
            p.forge.pose(enclume(bell, 0.5, 1, k), p.at(s), -10, 0.6 * np.cos(k * np.pi / 4))
        for s in range(0, bars * 16):
            p.forge.pose(coup("cliquet", s, 1.5 if s % 3 else 1.2, 0.08), p.at(s), -21 + 4 * (s % 3 == 0), 0.7 * (-1) ** s)
        chant(p, bars, motif.NOTES, motif.TEMPS, 4, 64, 81, ((lambda n, s, i: cordes("violons", n, s, 0.03, 0.2), -2, -0.4), (lambda n, s, i: vapeur(n - 12, s, "Loud", i), -6, -0.4)))
        chant(p, bars, MIROIR, motif.TEMPS, 4, 50, 67, ((lambda n, s, i: cuivres("cor", min(n, 64), s, 0.03, 0.2), -2, 0.4), (lambda n, s, i: scie([(n + 12, s)], 0.3, i), -10, 0.4)), late=16)


def dense_of(theme, scenes):
    """Densité par mesure : phrases de 4 mesures, de plus en plus pleines d'un tour à l'autre."""
    shapes = {0: (0.3, 0.7, 0.4, 1.0), 1: (0.7, 1.0, 0.5, 1.0), 2: (0.2, 0.7, 1.0, 1.0), 3: (1.0, 1.0, 0.6, 1.0)}
    out = []
    for bar in range(len(scenes)):
        turn = bar // theme["bars"] if theme.get("passes", 1) > 1 else (bar // 16) % 2
        out.append({"forge": 1.0, "serre": 1.0, "final": 1.0, "sec": 0.3}.get(scenes[bar], shapes[turn % 4][(bar // 4) % 4]))
    return out


def gate(scenes, bar, count, levels, fade):
    """Gain par scène, qui change juste avant la barre (la frappe de la nouvelle scène reste entière)."""
    gains = np.array([levels.get(k, 1.0) for k in scenes])
    t = np.arange(count) / RATE
    xs, ys = [0.0], [gains[0]]
    for k in range(1, len(gains)):
        if gains[k] != gains[k - 1]:
            down = gains[k] < gains[k - 1]
            xs += [k * bar - 0.006 - (0 if down else 0.02), k * bar - 0.006 + (fade if down else 0.015)]
            ys += [gains[k - 1], gains[k]]
    return np.interp(t, xs, ys)[:, None].astype(np.float32)


def compose(track, theme):
    """(trois couches, partition, morceau de départ). Les couches ont la même durée : passes × boucle."""
    loop, tenues, coups, beats = prepare(track, theme)
    bar = 4 * 60.0 / theme["bpm"]
    table, bass = salience(tenues, beats)
    bars = theme["bars"] * theme.get("passes", 1)
    p = Partition(len(loop), beats, table, bass, theme, onsets(np.concatenate([loop, loop[:RATE]])))
    scenes = scenes_of(theme["name"], bars)
    dense = dense_of(theme, scenes)
    p.quotes = find_quotes(p, bars, scenes)
    write_forge(p, bars, dense, scenes)
    write_voices(p, bars, dense, scenes)
    if scenes[0] == "final":
        write_finale(p, bars)
    # Dernier réglage : l'attaque des prises a sa propre lenteur, on la mesure sur le rendu et on la rattrape
    size = int(theme["bars"] * bar * RATE)
    late, _ = lag_of(attacks(loop[:size])[0], attacks(p.forge.samples[:size])[0], RATE / 48)
    if abs(late) < 0.03:
        for part in (p.forge, p.archets, p.releve):
            part.samples = np.roll(part.samples, -int(round(late * RATE)), axis=0)
    if "air" in theme:       # piste sombre : sans sa batterie, il lui faut un peu d'aigu pour rester claire à la pause
        tenues = tenues + theme["air"] * band(tenues, low=2500)
    tenues = tenues * gate(scenes, bar, len(tenues), {"pont": 0.3}, 0.25)
    coups = coups * gate(scenes, bar, len(coups), {"pont": 0.0, "forge": 0.0}, 0.03)
    full = loudness(loop)
    def at_level(samples, relative):
        return samples * 10 ** ((full + relative - loudness(samples)) / 20)
    forge = reverb(peak_limit(at_level(p.forge.samples, -7.0), -3.0, circular=True), 0.16, 1.6, 0.8, circular=True)
    archets = reverb(at_level(p.archets.samples, -10.0), 0.12, 1.4, 0.7, circular=True)
    voix = reverb(at_level(p.voix.samples, -6.5 if scenes[0] != "final" else -4.0), 0.3, 2.6, 0.65, circular=True)
    kept = theme.get("base_drums", DRUMS_IN_BASE)
    if "pont" in scenes:       # le tapis du pont prend la place de la piste ; la relève, celle de sa batterie
        inside = gate(scenes, bar, len(tenues), only("pont", scenes), 0.4)[:, 0] > 0.99
        bed = reverb(p.tapis.samples, 0.4, 3.2, 0.6, circular=True)
        tenues = tenues + bed * 10 ** ((full - 5.0 - loudness(bed[inside])) / 20)
        releve = reverb(peak_limit(p.releve.samples, -4.0, circular=True), 0.16, 1.6, 0.8, circular=True)
        voix = voix + releve * 10 ** ((full - 1.0 - loudness(releve[inside])) / 20)
    layers = [tenues + kept * coups, (1 - kept) * coups + forge + archets, voix]
    if theme.get("couture"):       # les notes ajoutées ont leur propre couleur : le mélange entier passe aussi au raccord
        layers = tinted(layers, theme)
        layers = tinted(layers, theme, 4.0, 0.25, 0.25)      # et de près : le dernier temps vers le premier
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

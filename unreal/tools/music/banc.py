"""Instruments de la musique propre à Unreal : prises réelles CC0 (VCSL et VSCO 2 CE, Versilian Studios) retravaillées.

La couleur de Best Slayer tient à quatre instruments faits ici :
  enclume  : vraie enclume, ralentie ou accélérée jusqu'à la note, sur le corps d'une cloche tubulaire
  felee    : cloche tubulaire fêlée (deux corps à 32 centièmes l'un de l'autre, et un grain métallique qui s'éteint)
  vapeur   : orgue dont la pression monte (la note part un quart de ton trop bas) avec le souffle de la chaudière
  scie     : psaltérion à archet joué en glissé, avec un large vibrato : une scie musicale

Les prises ne sont pas dans le dépôt (2 Go) : fetch() les prend sur GitHub aux versions figées ci-dessous, dans BS_BANQUE
(défaut : /tmp/bs-banque). Tout rendu est déterministe (graines fixes).
"""
import functools
import os
import re
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import butter, fftconvolve, resample_poly, sosfiltfilt

RATE = 44100
BANK = Path(os.environ.get("BS_BANQUE", "/tmp/bs-banque"))
REPOS = {
    "VCSL": ("https://github.com/sgossner/VCSL.git", "c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e", [
        "Anvil", "Brake Drum", "Pipe Organ", "Didgeridoo", "Psaltery, Bowed and Plucked", "Wine Glasses", "Gong 1", "Ratchet",
        "Tubular Bells 1", "Tubular Bells 2", "Bass Drum 1", "Bass Drum 2", "Frame Drum", "Timpani 1", "Tom 1",
        "Suspended Cymbal 1", "Train Whistle, Toy", "Slit Drum"]),
    "VSCO-2-CE": ("https://github.com/sgossner/VSCO-2-CE.git", "440300901dfe9275fd84e0b7763af1f8443ae62e", [
        "Cello Section", "Viola Section", "Violin Section", "Solo Contrabass", "Tuba", "Tenor Trombone", "F Horn"]),
}
PITCH = {"C": 0, "C#": 1, "D": 2, "D#": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "A#": 10, "B": 11}


def fetch():
    """Prises des deux banques, versions figées ; ne fait rien si elles sont déjà là."""
    BANK.mkdir(parents=True, exist_ok=True)
    for name, (url, commit, folders) in REPOS.items():
        root = BANK / name
        if (root / "LICENSE").exists():
            continue
        def git(*args):
            subprocess.run(["git", "-C", str(root), *args], check=True)
        root.mkdir(exist_ok=True)
        git("init", "-q")
        git("remote", "add", "origin", url)
        git("fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", commit)
        git("sparse-checkout", "set", "--no-cone", "/LICENSE", *("**/{}/".format(f) for f in folders))
        git("checkout", "-q", "FETCH_HEAD")


def stereo(samples):
    return np.repeat(samples[:, None], 2, 1) if samples.ndim == 1 else samples[:, :2]


@functools.lru_cache(maxsize=300)
def take(path):
    """Prise calée sur son attaque (-34 dB sous la crête), 44,1 kHz stéréo, crête à 1."""
    samples, rate = sf.read(path, dtype="float32")
    samples = stereo(samples)
    if rate != RATE:
        samples = resample_poly(samples, RATE, rate, axis=0).astype(np.float32)
    level = np.abs(samples).max(1)
    first = int(np.argmax(level > level.max() * 0.02))
    samples = samples[max(first - 60, 0):].copy()
    samples[:60] *= np.linspace(0, 1, 60)[:, None]
    return samples / max(level.max(), 1e-6)


@functools.lru_cache(maxsize=None)
def find(folder, pattern):
    paths = sorted(p for root in REPOS for p in (BANK / root).rglob("*.wav")
                   if "/{}/".format(folder) in str(p) and re.search(pattern, p.name))
    if not paths:
        raise SystemExit("prises absentes : {} {}".format(folder, pattern))
    return [str(p) for p in paths]


def fundamental(samples, pitch_class):
    """Hauteur vraie (demi-tons MIDI) : la classe vient du nom, l'octave et la justesse de la mesure (somme d'harmoniques)."""
    mono = samples.mean(1)
    start = min(int(0.12 * RATE), len(mono) // 4)
    piece = mono[start:start + 65536]
    spectrum = np.abs(np.fft.rfft(piece * np.hanning(len(piece)), 262144))
    step = RATE / 262144
    best = None
    for octave in range(1, 8):
        for cents in range(-70, 71, 5):
            midi = 12 * octave + pitch_class + cents / 100
            f = 440.0 * 2 ** ((midi - 69) / 12)
            if f < 25 or f > 3000:
                continue
            harmonics = [spectrum[int(f * h / step) - 1:int(f * h / step) + 3].max() / h ** 0.35 for h in range(1, 9) if f * h < 9000]
            between = [spectrum[int(f * (h + 0.5) / step) - 1:int(f * (h + 0.5) / step) + 3].max() / h ** 0.35 for h in range(1, 7)]
            score = np.sqrt(harmonics[0]) * sum(np.sqrt(h) for h in harmonics) - 1.4 * np.sqrt(harmonics[0]) * sum(np.sqrt(b) for b in between)
            if best is None or score > best[0]:
                best = (score, midi)
    return best[1]


@functools.lru_cache(maxsize=64)
def keyboard(folder, pattern):
    """[(hauteur vraie, chemin)] des prises nommées par leur note ; justesse corrigée, voisins accordés en octave."""
    found = []
    for path in find(folder, pattern):
        note = re.search(r"_([A-G]#?)(-?\d)(?=[_.])", os.path.basename(path))
        found.append((int(note.group(2)) * 12 + PITCH[note.group(1)], path))
    found.sort()
    # Un même décalage d'octave pour tout le clavier : la médiane des mesures (une mesure seule peut se tromper d'octave)
    measured = [fundamental(take(p), k % 12) for k, p in found]
    shift = int(round(np.median([m - k for (k, _), m in zip(found, measured)]) / 12.0)) * 12
    keys = []
    for (k, p), m in zip(found, measured):
        fine = (m - k + 6) % 12 - 6
        keys.append((k + shift + (fine if abs(fine) < 0.6 else 0.0), p))
    return keys


def bend(samples, ratio):
    """Lecture à vitesse variable : ratio est un nombre ou un tableau par échantillon de sortie."""
    if np.isscalar(ratio):
        ratio = np.full(int(len(samples) / ratio), ratio)
    at = np.cumsum(ratio) - ratio[0]
    at = at[at < len(samples) - 2]
    base = at.astype(int)
    f = (at - base)[:, None]
    # Interpolation d'Hermite : pas de voile dans l'aigu comme avec une droite
    a, b, c, d = (samples[np.clip(base + k, 0, len(samples) - 1)] for k in (-1, 0, 1, 2))
    return (b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)))).astype(np.float32)


def band(samples, low=None, high=None, order=2):
    if low:
        samples = sosfiltfilt(butter(order, low, "high", fs=RATE, output="sos"), samples, axis=0)
    if high:
        samples = sosfiltfilt(butter(order, high, "low", fs=RATE, output="sos"), samples, axis=0)
    return samples.astype(np.float32)


def shape(samples, seconds, attack=0.004, release=0.18):
    """Coupe à la durée, avec entrée et relâchement doux."""
    count = min(int((seconds + release) * RATE), len(samples))
    out = samples[:count].copy()
    a = max(int(attack * RATE), 1)
    r = min(max(int(release * RATE), 1), count)
    out[:a] *= np.linspace(0, 1, a)[:len(out[:a]), None]
    out[-r:] *= (np.cos(np.linspace(0, np.pi, r)) * 0.5 + 0.5)[:, None]
    return out


def sustain(samples, seconds):
    """Prolonge une note tenue : la partie stable (25 % à 80 %) se répète en fondu enchaîné à puissance constante."""
    need = int(seconds * RATE)
    if len(samples) >= need:
        return samples
    a, b = int(len(samples) * 0.25), int(len(samples) * 0.8)
    fade = min(int(0.35 * RATE), (b - a) // 3)
    out = samples[:b]
    up = np.sin(np.linspace(0, np.pi / 2, fade))[:, None]
    while len(out) < need:
        piece = samples[a:b].copy()
        joined = out[-fade:] * up[::-1] + piece[:fade] * up
        out = np.concatenate([out[:-fade], joined, piece[fade:]])
    return out


def held(folder, pattern, midi, seconds, ratio=None, attack=0.02, release=0.3):
    """Note tenue d'une prise du clavier la plus proche ; ratio : courbe de hauteur (demi-tons selon le temps en s)."""
    keys = keyboard(folder, pattern)
    key, path = min(keys, key=lambda k: abs(k[0] - midi))
    base = 2 ** ((midi - key) / 12)
    total = seconds + release
    raw = sustain(take(path), total * base * 1.2 + 0.2)
    if ratio is None:
        out = bend(raw, base)
    else:
        t = np.arange(int(total * RATE)) / RATE
        out = bend(raw, base * 2 ** (ratio(t) / 12))
    return shape(out, seconds, attack, release)


def even(samples, target=0.12):
    """Même force pour toutes les notes : RMS de la première demi-seconde utile ramenée à target."""
    level = np.sqrt((samples[:int(0.6 * RATE)] ** 2).mean()) + 1e-9
    return samples * min(target / level, 8.0)


def noise(count, seed):
    return np.random.default_rng(seed).standard_normal((count, 2)).astype(np.float32)


def bell(folder, pattern, midi, seconds, release):
    """Cloche tubulaire ; dans le grave, son partiel de quinte (6,8 demi-tons) couvre la note : on le baisse de 14 dB."""
    ring = held(folder, pattern, midi, seconds, attack=0.001, release=release)
    if midi < 82:
        f = 440 * 2 ** ((midi + 6.77 - 69) / 12)
        ring = ring - 0.8 * sosfiltfilt(butter(1, [f * 0.96, f * 1.04], "band", fs=RATE, output="sos"), ring, axis=0).astype(np.float32)
    return ring


# --- Instruments de Best Slayer ---------------------------------------------------------------------------------------

@functools.lru_cache(maxsize=16)
def _anvil_partial(path):
    """Partiel dominant de l'enclume (300 à 2500 Hz), en demi-tons MIDI."""
    mono = take(path).mean(1)[int(0.03 * RATE):][:32768]
    spectrum = np.abs(np.fft.rfft(mono * np.hanning(len(mono)), 131072))
    f = np.fft.rfftfreq(131072, 1 / RATE)
    ok = (f > 300) & (f < 2500)
    return 69 + 12 * np.log2(f[ok][spectrum[ok].argmax()] / 440)


@functools.lru_cache(maxsize=160)
def enclume(midi, seconds=2.0, force=2, turn=0):
    """Enclume accordée : son partiel dominant tombe sur la note (à l'octave près), le corps d'une cloche porte la hauteur."""
    paths = find("Anvil", r"_v{}_".format(force + 1))
    path = paths[turn % len(paths)]
    own = _anvil_partial(path)
    shift = (midi - own + 6) % 12 - 6
    hit = bend(take(path), 2 ** (shift / 12))
    hit = shape(hit, min(seconds, 1.4), 0.0005, 0.5)
    ring = bell("Tubular Bells 2", r"_v4_", midi, seconds, 0.6)
    out = np.zeros((max(len(hit), len(ring)), 2), np.float32)
    out[:len(hit)] += np.tanh(band(hit, 180) * 2.2) * 0.32
    out[:len(ring)] += even(ring, 0.10)
    return even(out)


@functools.lru_cache(maxsize=160)
def felee(midi, seconds=5.0, force=4):
    """Cloche fêlée : deux corps qui battent, et un grain saturé qui meurt en un tiers de seconde."""
    body = bell("Tubular Bells 2", r"_v{}_".format(force), midi, seconds, 1.2)
    crack = bell("Tubular Bells 2", r"_v{}_".format(force), midi - 0.32, seconds, 1.2)
    hum = held("Tubular Bells 1", r"_ff_", midi - 12, seconds, attack=0.004, release=1.2)
    count = max(len(body), len(crack), len(hum))
    out = np.zeros((count, 2), np.float32)
    out[:len(body)] += body
    out[:len(crack)] += crack * np.array([0.34, 0.5], np.float32)
    out[:len(hum)] += hum * 0.45
    t = np.arange(count)[:, None] / RATE
    grain = band(np.tanh(out * 5.0), 1800, 7000) * np.exp(-t / 0.11)
    return even(out + 0.28 * grain)


@functools.lru_cache(maxsize=160)
def vapeur(midi, seconds, force="Loud", seed=0, falls=0.0):
    """Orgue à vapeur : la pression monte en 0,25 s ; falls > 0 : elle tombe à la fin (demi-tons perdus)."""
    def pressure(t):
        curve = -0.5 * np.exp(-t / 0.07) + 0.035 * np.sin(2 * np.pi * 4.6 * t + seed) * np.clip(t - 0.5, 0, 1)
        if falls:
            curve = curve - falls * np.clip((t - seconds * 0.35) / (seconds * 0.65), 0, 1.3) ** 2.2
        return curve
    pipe = held("Pipe Organ/{}".format(force), r"Man3(Open|Quiet)_", midi, seconds, pressure, attack=0.05, release=0.35)
    pipe = even(pipe)
    t = np.arange(len(pipe))[:, None] / RATE
    breath = band(noise(len(pipe), 900 + seed), 1500, 6500)
    puff = np.exp(-t / 0.09) * 0.030 + 0.0035
    if falls:
        puff = puff + 0.018 * np.clip((t - seconds * 0.4) / (seconds * 0.6), 0, 1)
    fade = np.clip((len(pipe) / RATE - t) / 0.3, 0, 1)
    return pipe + breath * puff * fade


def scie(line, tail=1.0, seed=0):
    """Scie musicale : un seul son qui glisse d'une note à l'autre. line = [(midi, secondes), …]."""
    total = sum(d for _, d in line)
    centre = float(np.median([m for m, _ in line]))
    ends = np.cumsum([d for _, d in line])
    def path(t):
        curve = np.full(len(t), line[0][0], float)
        for (m, _), start in zip(line[1:], ends[:-1]):
            glide = 0.13
            k = np.clip((t - start + glide * 0.4) / glide, 0, 1)
            curve += (m - curve) * k * k * (3 - 2 * k)
        since = np.zeros(len(t))
        for start in np.r_[0.0, ends[:-1]]:
            since = np.where(t >= start, t - start, since)
        vibrato = 0.22 * np.clip((since - 0.18) / 0.5, 0, 1) * np.sin(2 * np.pi * 5.7 * t + 0.4 * np.sin(2 * np.pi * 0.7 * t + seed))
        return curve - centre + vibrato
    out = held("LongBow", r"BowedPsaltery_[CDEFG]#?[45]", centre, total, path, attack=0.09, release=tail)
    out = band(out, 220, 5200)
    t = np.arange(len(out)) / RATE
    swell = np.ones(len(out))
    for (_, d), end in zip(line, ends):
        swell -= 0.45 * np.exp(-((t - end + 0.02) / 0.05) ** 2) * (end < total - 0.01)
    return even(out * swell[:, None])


@functools.lru_cache(maxsize=160)
def cordes(section, midi, seconds, attack=0.12, release=0.5):
    folder, pattern = {
        "violons": ("Violin Section/susVib", r"_v2"), "altos": ("Viola Section/susvib", r"_v2_"),
        "celli": ("Cello Section/susvib", r"_v3_"), "basses": ("Solo Contrabass/SusVib", r"_v[12]_rr1"),
        "trem": ("Cello Section/trem", r"_v2_")}[section]
    return even(held(folder, pattern, midi, seconds, attack=attack, release=release))


@functools.lru_cache(maxsize=160)
def cuivres(section, midi, seconds, attack=0.02, release=0.25):
    folder, pattern = {"tuba": ("Tuba/sus", r"_v3_"), "trombone": ("Tenor Trombone/sus", r"_v3_"),
                       "cor": ("F Horn/sus", r"_v3_")}[section]
    return even(held(folder, pattern, midi, seconds, attack=attack, release=release))


@functools.lru_cache(maxsize=160)
def archet(midi, turn=0, strong=False):
    """Coup d'archet court des violoncelles (moteur grave)."""
    out = held("Cello Section/spic", r"_v{}_RR{}".format(2 if strong else 1, 1 + turn % 2), midi, 0.22, attack=0.002, release=0.12)
    return even(out)


@functools.lru_cache(maxsize=160)
def souffle_grave(midi, seconds, turn=0):
    """Didgeridoo ramené à la note : la voix de la chaudière."""
    paths = find("Didgeridoo", r"_Sus[238]_")
    path = paths[turn % len(paths)]
    samples = take(path)
    mono = samples.mean(1)[RATE // 2:][:131072]
    spectrum = np.abs(np.fft.rfft(mono * np.hanning(len(mono)), 524288))
    f = np.fft.rfftfreq(524288, 1 / RATE)
    ok = (f > 45) & (f < 130)
    own = 69 + 12 * np.log2(f[ok][spectrum[ok].argmax()] / 440)
    shift = (midi - own + 6) % 12 - 6
    return even(shape(bend(sustain(samples, seconds * 2 ** (shift / 12) + 1.0), 2 ** (shift / 12)), seconds, 0.4, 0.8))


@functools.lru_cache(maxsize=160)
def coup(name, turn=0, speed=1.0, seconds=3.0):
    """Percussion sans hauteur utile ; turn change la prise."""
    folder, pattern = {
        "caisse": ("Bass Drum 1", r"_v7_"), "caisse_douce": ("Bass Drum 1", r"_v[35]_"),
        "tambour": ("Brake Drum", r"BrakeDrum\d_Hammer\d?_v3"), "tambour_doux": ("Brake Drum", r"BrakeDrum\d_Hammer\d?_v[12]"),
        "etouffe": ("Frame Drum", r"HDrumL_HitMuted_v3"), "peau": ("Frame Drum", r"HDrumL_Hit_v3"),
        "tom": ("Tom 1/Mallet", r"."), "bois": ("Slit Drum", r"."), "gong": ("Gong 1", r"gong_(f|mf)\."), "gong_fort": ("Gong 1", r"gong_fff"),
        "cymbale": ("Suspended Cymbal 1", r"_hit_f1"), "montee": ("Suspended Cymbal 1", r"cresc_1\.5s"), "montee_longue": ("Suspended Cymbal 1", r"cresc_4s"),
        "cliquet": ("Ratchet", r"Crank"), "cliquet_long": ("Ratchet", r"_Slow_"), "timbale": ("Timpani 1/Hit", r"Timpani[34]_Hit_v4"),
        "sifflet": ("Train Whistle, Toy", r"Low_Sus")}[name]
    paths = find(folder, pattern)
    samples = take(paths[turn % len(paths)])
    if speed != 1.0:
        samples = bend(samples, speed)
    return shape(samples, seconds, 0.0005, 0.4)


@functools.lru_cache(maxsize=160)
def timbale(midi, turn=0, strong=True):
    """Timbale accordée : la prise la plus proche, ramenée à la note."""
    best = None
    for drum in range(1, 6):
        paths = find("Timpani 1/Hit", r"Timpani{}_Hit_v{}_".format(drum, 4 if strong else 2))
        samples = take(paths[turn % len(paths)])
        mono = samples.mean(1)[int(0.08 * RATE):][:65536]
        spectrum = np.abs(np.fft.rfft(mono * np.hanning(len(mono)), 262144))
        f = np.fft.rfftfreq(262144, 1 / RATE)
        ok = (f > 60) & (f < 220)
        own = 69 + 12 * np.log2(f[ok][spectrum[ok].argmax()] / 440)
        shift = (midi - own + 6) % 12 - 6
        if best is None or abs(shift) < abs(best[0]):
            best = (shift, samples)
    return even(shape(bend(best[1], 2 ** (best[0] / 12)), 2.0, 0.0005, 0.8))


# --- Salle ------------------------------------------------------------------------------------------------------------

@functools.lru_cache(maxsize=8)
def hall(seconds, dark):
    """Réponse d'une nef de pierre et de tôle : premières réflexions, puis une queue dont l'aigu meurt avant le grave."""
    count = int(seconds * 1.3 * RATE)
    t = np.arange(count)[:, None] / RATE
    out = np.zeros((count, 2), np.float32)
    raw = noise(count, 7)
    for low, high, life in ((None, 300, 1.0), (300, 1500, 0.9), (1500, 5000, 0.62), (5000, 12000, 0.35)):
        out += band(raw, low, high) * np.exp(-6.9 * t / (seconds * life)) * (dark if (low or 0) >= 1500 else 1.0)
    out *= np.clip(t / 0.03, 0, 1)
    rng = np.random.default_rng(11)
    for _ in range(14):
        out[int(rng.uniform(0.012, 0.085) * RATE), rng.integers(2)] += rng.uniform(0.6, 1.6) * rng.choice([-1, 1])
    return (out / np.sqrt((out ** 2).sum(0))).astype(np.float32)


def reverb(samples, wet, seconds=2.6, dark=0.7, circular=False):
    """Ajoute la salle ; circular : la queue revient au début (boucle sans raccord)."""
    ir = hall(seconds, dark)
    count = len(samples)
    tail = np.stack([fftconvolve(band(samples, 140)[:, c], ir[:, c]) for c in range(2)], 1)
    if circular:
        folded = tail[:count].copy()
        for start in range(count, len(tail), count):
            piece = tail[start:start + count]
            folded[:len(piece)] += piece
        return (samples + wet * folded).astype(np.float32)
    out = tail * wet
    out[:count] += samples
    return out.astype(np.float32)


class Piste:
    """Bande sur laquelle on pose des notes ; en boucle, ce qui dépasse la fin revient au début."""

    def __init__(self, seconds=None, count=None, loop=False):
        self.loop = loop
        self.samples = np.zeros((count if count else int(seconds * RATE), 2), np.float32)

    def pose(self, sound, at, db=0.0, pan=0.0):
        gain = 10 ** (db / 20) * np.array([np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)], np.float32) * 1.4142
        sound = sound * gain
        count = len(self.samples)
        start = int(round(at * RATE))
        if self.loop:
            start %= count
        elif start < 0:
            sound, start = sound[-start:], 0
        while len(sound) and start < count:
            room = count - start
            self.samples[start:start + len(sound[:room])] += sound[:room]
            sound = sound[room:]
            if not self.loop:
                break
            start = 0
        return self


# --- Finition ---------------------------------------------------------------------------------------------------------

def peak_limit(samples, ceiling_db=-1.0, look=0.004, release=0.09, circular=False):
    """Limiteur à anticipation : aucune crête au-dessus du plafond, gain lissé, sans écrêtage."""
    from scipy.ndimage import maximum_filter1d, uniform_filter1d
    ceiling = 10 ** (ceiling_db / 20)
    mode = "wrap" if circular else "nearest"
    need = np.maximum(maximum_filter1d(np.abs(samples).max(1), int(look * RATE) * 2 + 1, mode=mode) / ceiling, 1.0)
    # Relâchement : maximum glissant puis moyenne ; la moyenne porte sur moins que le maximum, le plafond tient
    held_peak = maximum_filter1d(np.log(need), int(release * RATE), mode=mode)
    smooth = uniform_filter1d(uniform_filter1d(held_peak, int(release * RATE * 0.5), mode=mode), int(release * RATE * 0.5), mode=mode)
    return np.clip(samples * np.exp(-smooth)[:, None], -ceiling, ceiling).astype(np.float32)


def glue(samples, threshold_db=-20.0, ratio=2.5, attack=0.012, release=0.16):
    """Compresseur de bus : rapproche les coups et les tenues (l'enclume perce sans écraser le reste)."""
    from scipy.signal import lfilter
    level = np.sqrt(uniform_mean((samples ** 2).mean(1), int(0.01 * RATE)) + 1e-12)
    over = np.maximum(20 * np.log10(level) - threshold_db, 0) * (1 - 1 / ratio)
    fast = lfilter([1 - np.exp(-1 / (attack * RATE))], [1, -np.exp(-1 / (attack * RATE))], over)
    slow = lfilter([1 - np.exp(-1 / (release * RATE))], [1, -np.exp(-1 / (release * RATE))], over)
    return (samples * 10 ** (-np.maximum(fast, slow) / 20)[:, None]).astype(np.float32)


def uniform_mean(values, size):
    from scipy.ndimage import uniform_filter1d
    return uniform_filter1d(values, size, mode="nearest")


def loudness(samples):
    """Sonie intégrée (LUFS, ebur128 de ffmpeg)."""
    log = subprocess.run(["ffmpeg", "-nostdin", "-f", "f32le", "-ac", "2", "-ar", str(RATE), "-i", "-", "-af", "ebur128", "-f", "null", "-"],
                         check=True, capture_output=True, input=samples.astype(np.float32).tobytes()).stderr.decode()
    return float(re.findall(r"I:\s+(-?[\d.]+) LUFS", log)[-1])


def master(samples, lufs, ceiling_db=-1.0):
    """Forme courte prête à livrer : colle, sonie visée, crête tenue, queue coupée quand elle ne s'entend plus."""
    middle = samples.mean(1, keepdims=True)
    samples = middle + (samples - middle) * 0.72   # la salle est très large : l'image se resserre un peu
    out = samples / max(np.sqrt((samples ** 2).mean()) * 8, 1e-9)
    out = glue(out)
    for _ in range(3):
        out = peak_limit(out * 10 ** ((lufs - loudness(out)) / 20), ceiling_db)
    level = np.abs(out).max(1)
    last = len(level) - int(np.argmax(level[::-1] > level.max() * 0.004))
    out = out[:min(last + int(0.05 * RATE), len(out))].copy()
    fade = min(int(0.6 * RATE), len(out) // 4)
    out[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 1.5
    return out

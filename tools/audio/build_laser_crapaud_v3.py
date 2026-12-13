"""Laser du Crapaud v3, « ultra puissant » (Mère-Crachat, 2026-12-12, Juan David : « un truc ultra puissant, ultra
impactant, où on sente que c'est un laser, faut vraiment l'esquiver »).

La v2 (`build_laser_crapaud_presence.py`) était audible mais sonnait comme un grondement de bande-annonce, pas comme un
laser. Ici, le laser est porté par de vrais sons de rayon (banques CC0 d'OpenGameArt, voir CC0 ci-dessous) posés sur le
grave de la v1 (banque de Juan David). Rien n'est synthétisé : chaque couche est un extrait transposé, filtré, modulé.

  charge (3,0 s, `bos_mere_crachat_windup_jet`) — on doit sentir l'énergie qui monte et savoir QUAND ça part :
    - bourdonnement électrique (« charge », faxcorp) transposé en montée continue, ×0,7 → ×2,2 ;
    - charge du canon Doomsday (tad) : ses 2 s de montée, recalées pour que son départ tombe pile au tir ;
    - rayon continu (sfx_11c, rubberduck) qui monte en hauteur et en volume sur la dernière seconde ;
    - aspiration finale : tir laser Kenney (laserLarge) inversé, qui « se recharge » dans les 0,45 dernières s ;
    - grondement grave de la v1, en crescendo.
  tir (2,7 s, `bos_mere_crachat_attack_jet`) — claquement immédiat, puis un rayon qui hurle 2 s et s'éteint :
    - départ : laserLarge_000 + _003 (Kenney) superposés et transposés plus grave, départ du canon Doomsday,
      « BLAST Fatty » (banque, passe-haut) et grave de la v1 ;
    - rayon (0,03 → 2,2 s) : « laserbeam » (frosty-ham) + sfx_11c, vibrato rapide (31 Hz, l'onde du faisceau),
      grésillement électrique (« crackleelectricityloop », faxcorp) en boucle ;
    - extinction (2,0 → 2,5 s) : le rayon descend d'une octave en s'éteignant.

    python3 tools/audio/build_laser_crapaud_v3.py <dossier CC0> <dossier laser_src de la banque>

<dossier CC0> : fichiers téléchargés sur opengameart.org, licence CC0 (domaine public) :
  doomsday_laser_cannon_short.wav   https://opengameart.org/content/doomsday-laser-cannon-sound-effect (tad)
  laserbeam.wav                     https://opengameart.org/content/laser-beam (frosty-ham)
  charge.wav, crackleelectricityloop.wav
                                    https://opengameart.org/content/electricity-game-sound-pack (faxcorp)
  sci-fi_sounds/Audio/laserLarge_000.ogg, laserLarge_003.ogg
                                    https://opengameart.org/content/sci-fi-sounds (Kenney)
  60-sci-fi-sfx_0/sfx_11c.ogg       https://opengameart.org/content/60-cc0-sci-fi-sfx (rubberduck)
<dossier laser_src> : extraits de la banque de Juan David (voir build_laser_crapaud_sfx.py), s5 = BLAST Fatty.
Sortie : assets/audio/sfx/<événement>_1.wav (mono 48 kHz 16 bits), mêmes durées que la v1 (calées sur bosses.json).
"""
import io
import os
import subprocess
import sys

import numpy as np
import soundfile as sf
from scipy import signal

SR = 48000
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "assets", "audio", "sfx")
BED_REV = "aa6d0b0"  # v1 « tout en grave » : on n'en garde que le grave, sous les vrais sons de laser


def read(path):
    x, sr = sf.read(path, dtype="float32", always_2d=True)
    x = x.mean(axis=1)
    if sr != SR:
        x = signal.resample_poly(x, SR, sr).astype(np.float32)
    return x


def bed(name):
    raw = subprocess.check_output(["git", "-C", ROOT, "show", "%s:assets/audio/sfx/%s_1.wav" % (BED_REV, name)])
    x, sr = sf.read(io.BytesIO(raw), dtype="float32")
    assert sr == SR
    return x


def onset(x, thr=0.15):
    return int(np.argmax(np.abs(x) > thr * np.abs(x).max()))


def cut(x, start, dur):
    a = max(int(start * SR), 0)
    seg = x[a:a + int(dur * SR)]
    return np.pad(seg, (0, max(int(dur * SR) - len(seg), 0)))


def loop(x, dur):
    n = int(dur * SR)
    return np.tile(x, n // len(x) + 1)[:n]


def fade(x, fin=0.005, fout=0.05):
    n_in, n_out = int(fin * SR), int(fout * SR)
    y = x.copy()
    if n_in:
        y[:n_in] *= np.linspace(0, 1, n_in)
    if n_out:
        y[-n_out:] *= np.linspace(1, 0, n_out) ** 2
    return y


def filt(x, kind, f, order=4):
    sos = signal.butter(order, f, kind, fs=SR, output="sos")
    return signal.sosfilt(sos, x).astype(np.float32)


def norm(x, peak_db=-1.0):
    return x / (np.abs(x).max() + 1e-9) * 10 ** (peak_db / 20)


def rms(x, db):
    return x / (np.sqrt(np.mean(x ** 2)) + 1e-9) * 10 ** (db / 20)


def env(n, points):
    t = np.arange(n) / SR
    xs, ys = zip(*points)
    return np.interp(t, xs, ys).astype(np.float32)


def bend(x, n, points):
    """Transposition variable : `points` (t de sortie en s, rapport de vitesse) ; lit `x` en boucle si besoin."""
    rate = env(n, points)
    pos = np.cumsum(rate)
    pos = np.mod(pos, len(x) - 2)
    i = pos.astype(np.int64)
    fr = (pos - i).astype(np.float32)
    return (x[i] * (1 - fr) + x[i + 1] * fr).astype(np.float32)


def place(total, *layers):
    out = np.zeros(int(total * SR), np.float32)
    for at, sig, gain in layers:
        a = int(at * SR)
        seg = sig[: max(len(out) - a, 0)]
        out[a:a + len(seg)] += seg * gain
    return out


def glue(x, drive=2.2):
    """Compression douce de tout le mélange : plus fort sans dépasser le pic."""
    return np.tanh(norm(x, 0.0) * drive) / np.tanh(drive)


def save(name, x):
    path = os.path.join(OUT, name + "_1.wav")
    sf.write(path, norm(x).astype(np.float32), SR, subtype="PCM_16")
    print(path, "%.2f s" % (len(x) / SR))


def main(cc0, bank):
    doom = read(os.path.join(cc0, "doomsday_laser_cannon_short.wav"))
    beam = read(os.path.join(cc0, "laserbeam.wav"))
    hum = read(os.path.join(cc0, "charge.wav"))
    crackle = read(os.path.join(cc0, "crackleelectricityloop.wav"))
    pew0 = read(os.path.join(cc0, "sci-fi_sounds", "Audio", "laserLarge_000.ogg"))
    pew3 = read(os.path.join(cc0, "sci-fi_sounds", "Audio", "laserLarge_003.ogg"))
    ray = read(os.path.join(cc0, "60-sci-fi-sfx_0", "sfx_11c.ogg"))
    blast = read(os.path.join(bank, "s5.wav"))
    doom_fire = 2.0  # le canon Doomsday tire à 2,0 s dans son fichier

    # --- Charge : 3 s ----------------------------------------------------------------------------------------------
    T = 3.0
    n = int(T * SR)
    whine = bend(filt(hum, "highpass", 150), n, [(0, 0.7), (1.5, 1.2), (2.6, 1.9), (T, 2.2)])
    whine = rms(whine, -18) * env(n, [(0, 0.25), (1.5, 0.6), (T, 1.0)])
    doom_charge = rms(filt(cut(doom, 0.0, doom_fire), "highpass", 250), -18)
    rising_ray = bend(filt(ray, "bandpass", [300, 8000], 2), n, [(0, 0.6), (T, 1.5)])
    rising_ray = rms(rising_ray, -20) * env(n, [(0, 0.0), (1.8, 0.15), (T, 1.0)]) ** 1.3
    suck = filt(cut(pew0, onset(pew0) / SR, 0.45)[::-1].copy(), "highpass", 200)
    suck = rms(suck, -16) * env(len(suck), [(0, 0.0), (0.45, 1.0)])
    low = rms(filt(bed("bos_mere_crachat_windup_jet"), "lowpass", 220), -24) * env(n, [(0, 0.5), (T, 1.0)])
    charge = place(T, (0.0, low, 1.0), (0.0, whine, 1.0), (T - doom_fire, doom_charge, 1.0),
                   (0.0, rising_ray, 1.0), (T - 0.45, suck, 1.0))
    save("bos_mere_crachat_windup_jet", fade(glue(charge), 0.2, 0.01))

    # --- Tir : 2,7 s -----------------------------------------------------------------------------------------------
    D = 2.7
    n = int(D * SR)
    pew = place(0.9, (0.0, rms(signal.resample(cut(pew0, onset(pew0) / SR, 0.6), int(0.6 * SR / 0.8))
                                .astype(np.float32), -14), 1.0),
                (0.0, rms(signal.resample(cut(pew3, onset(pew3) / SR, 0.6), int(0.6 * SR / 0.7))
                          .astype(np.float32), -16), 1.0))  # deux tirs Kenney transposés plus grave
    doom_shot = rms(fade(filt(cut(doom, doom_fire - 0.01, 1.1), "highpass", 120, 2), 0.002, 0.6), -14)
    boom = rms(fade(filt(cut(blast, onset(blast) / SR, 1.2), "highpass", 200), 0.002, 0.7), -16)
    low = rms(filt(bed("bos_mere_crachat_attack_jet"), "lowpass", 200), -21) * env(n, [(0, 1.0), (2.2, 0.7), (D, 0.0)])
    t = np.arange(n) / SR
    tremolo = (1.0 + 0.3 * np.sin(2 * np.pi * 31.0 * t)).astype(np.float32)
    # Le rayon reste un cran sous le claquement du départ (on doit sentir le coup), puis tient 2 s
    shape = env(n, [(0, 0.0), (0.03, 0.45), (0.4, 0.7), (2.0, 0.7), (2.5, 0.0), (D, 0.0)])
    # Le rayon : vitesse 1 pendant le tir, puis il descend d'une octave en s'éteignant
    speed = [(0, 1.0), (2.0, 1.0), (2.5, 0.5), (D, 0.5)]
    core = rms(bend(filt(beam, "highpass", 200), n, speed), -17)
    edge = rms(bend(filt(ray, "highpass", 400), n, speed), -20)
    sizzle = rms(filt(loop(crackle, D), "highpass", 1500), -26)
    rayon = (core + edge) * tremolo * shape + sizzle * shape
    fire = place(D, (0.0, low, 1.0), (0.0, pew, 1.0), (0.0, doom_shot, 1.0), (0.0, boom, 0.9), (0.0, rayon, 1.0))
    save("bos_mere_crachat_attack_jet", fade(glue(fire), 0.002, 0.2))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "/mnt/project-files/banques-sfx-cc0/opengameart",
         sys.argv[2] if len(sys.argv) > 2 else
         "/mnt/user-data/uploads/Documents/best-slayer/tools/audio/SFX/.integration/laser_src")

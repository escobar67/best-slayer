"""Laser du Crapaud audible (Mère-Crachat, 2026-12-12, retour de Juan David : « il n'y a du son ni sur le chargement du
laser ni sur le laser lui-même »).

Cause mesurée : la charge (`bos_mere_crachat_windup_jet`) et le tir (`bos_mere_crachat_attack_jet`) de
`build_laser_crapaud_sfx.py` mettaient 90 % et 98 % de leur énergie sous 250 Hz (85 % du tir sous 80 Hz) : des
infra-graves que les haut-parleurs d'un PC portable ou un casque ne rendent pas, et que la musique masque. Le jeu les
lance bien (vérifié en jeu, Godot 4.7.2), mais on n'entend rien.

Ce script garde ces deux sons comme fond grave (version du commit BED_REV, lue par `git show`) et leur ajoute le
« corps » audible, toujours à partir de la banque de Juan David (extraits `laser_src` de `build_laser_crapaud_sfx.py`),
jamais synthétisé :

  charge : grondement saturé (harmoniques du grave, audibles sur petits haut-parleurs) + « Riser_Short_02 » (s7) +
           « Tension - Riser 12 » (s8, plein spectre) + « ZAP-High Whining » (s2, sifflement qui monte, passe-haut).
  tir    : grave saturé + « BLAST Fatty » (s5) et « Boom 04 » (s6) en passe-haut (claquement du départ) +
           « ZAP-Warp » (s1) et « Zap Tonal Arrow » (s9) qui grésillent sur les 2 s du rayon + « Grease Sizzle » (s10).

    python3 tools/audio/build_laser_crapaud_presence.py <dossier laser_src (s1..s10.wav)>

Sortie : assets/audio/sfx/<événement>_1.wav (mono 48 kHz 16 bits), mêmes durées (3,0 s et 2,7 s) : rien ne change
dans le jeu, la charge et le tir restent calés sur `bosses.json > mere_crachat > attacks > jet`.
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
BED_REV = "aa6d0b0"  # dernière version « tout en grave » des deux sons


def load(d, n):
    x, sr = sf.read(os.path.join(d, "s%d.wav" % n), dtype="float32")
    assert sr == SR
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
    return np.pad(seg, (0, int(dur * SR) - len(seg)))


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


def rms_norm(x, db):
    return x / (np.sqrt(np.mean(x ** 2)) + 1e-9) * 10 ** (db / 20)


def saturate(x, drive):
    """Saturation douce : les harmoniques du grave font « entendre » le grondement sur de petits haut-parleurs."""
    y = np.tanh(norm(x, 0.0) * drive)
    return filt(y, "bandpass", [180, 5000], 2)


def env(n, points):
    """Enveloppe linéaire par points (t en s, gain)."""
    t = np.arange(n) / SR
    xs, ys = zip(*points)
    return np.interp(t, xs, ys).astype(np.float32)


def place(total, *layers):
    out = np.zeros(int(total * SR), np.float32)
    for at, sig, gain in layers:
        a = int(at * SR)
        seg = sig[: max(len(out) - a, 0)]
        out[a:a + len(seg)] += seg * gain
    return out


def glue(x, drive=2.5):
    """Compression douce de tout le mélange : plus de volume perçu sans dépasser le pic (-1 dBFS)."""
    return np.tanh(norm(x, 0.0) * drive) / np.tanh(drive)


def save(name, x):
    path = os.path.join(OUT, name + "_1.wav")
    sf.write(path, norm(x).astype(np.float32), SR, subtype="PCM_16")
    print(path, "%.2f s" % (len(x) / SR))


def main(d):
    s = {n: load(d, n) for n in (1, 2, 5, 6, 7, 8, 9, 10)}
    # --- Charge : 3 s, monte jusqu'au tir --------------------------------------------------------------------------
    T = 3.0
    n = int(T * SR)
    low = filt(bed("bos_mere_crachat_windup_jet"), "highpass", 30, 2)
    grit = rms_norm(saturate(low, 6.0), -20) * env(n, [(0, 0.3), (T, 1.0)])
    riser = rms_norm(filt(cut(s[7], onset(s[7]) / SR, 3.2), "highpass", 200), -20)
    riser = signal.resample(riser, n).astype(np.float32)  # Riser_Short étiré sur les 3 s
    tension = rms_norm(filt(cut(s[8], 7.6 - 2.2, 2.2), "highpass", 150), -20)  # s8 retombe à 7,6 s
    # s2 = salves de sifflement : la dernière finit pile au tir
    whine = rms_norm(filt(cut(s[2], 4.0, T), "highpass", 1200), -24) * env(n, [(0, 0.0), (T, 1.0)]) ** 1.5
    charge = place(T, (0.0, rms_norm(low, -18), 1.0), (0.0, grit, 1.0), (0.0, riser, 0.9),
                   (T - 2.2, tension, 0.9), (0.0, whine, 1.0))
    save("bos_mere_crachat_windup_jet", fade(glue(charge), 0.25, 0.02))
    # --- Tir : 2,7 s, claque au départ puis le rayon grésille 2 s et s'éteint ------------------------------------------
    D = 2.7
    n = int(D * SR)
    low = filt(bed("bos_mere_crachat_attack_jet"), "highpass", 30, 2)
    grit = rms_norm(saturate(low, 8.0), -18) * env(n, [(0, 1.0), (2.0, 0.8), (D, 0.0)])
    blast = rms_norm(fade(filt(cut(s[5], onset(s[5]) / SR, 1.4), "highpass", 250), 0.002, 0.8), -16)
    boom = rms_norm(fade(filt(cut(s[6], onset(s[6]) / SR, 1.0), "highpass", 300), 0.002, 0.6), -18)
    beam_env = env(n, [(0, 0.0), (0.06, 1.0), (2.0, 0.9), (2.4, 0.0), (D, 0.0)])
    zap = rms_norm(filt(cut(s[1], onset(s[1]) / SR, D), "bandpass", [300, 7000], 2), -20) * beam_env
    arrow = rms_norm(filt(cut(s[9], onset(s[9]) / SR, D), "highpass", 800), -24) * beam_env
    sizzle = rms_norm(filt(cut(s[10], 0.25, D), "highpass", 2500), -28) * beam_env
    fire = place(D, (0.0, rms_norm(low, -16), 1.0), (0.0, grit, 1.0), (0.0, blast, 1.0), (0.0, boom, 0.8),
                 (0.03, zap, 1.0), (0.03, arrow, 1.0), (0.1, sizzle, 1.0))
    save("bos_mere_crachat_attack_jet", fade(glue(fire), 0.002, 0.3))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "/mnt/user-data/uploads/Documents/best-slayer/tools/audio/SFX/.integration/laser_src")

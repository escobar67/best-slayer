"""Sons du laser verrouillé du Crapaud (Mère-Crachat, 2026-12-10, demande de Juan David : « le bruit d'un gros laser
d'un coup, pas ce vieux bruit nul »). Montés à partir de SA banque (tools/audio/SFX sur son PC), jamais synthétisés :

  verrou  bos_mere_crachat_lock        : « Zap Tonal Noise Arrow Fast 01 » (processed_impacts) + attaque de
                                          « Impact Scifi Angry Pc » (Cinematic Metal) : clic métallique, la cible se fige.
  charge  bos_mere_crachat_windup_jet  : « Riser_Short_02 » (99SxFS) + « Tension - Riser 12 » (Inferno Free) +
                                          « ZAP-High Whining In Metal Drone Out » (Cinematic Motion) : montée de 1,6 s.
  tir     bos_mere_crachat_attack_jet  : « Impact Scifi Angry Pc » + « ZAP-Warp » (Cinematic Motion) + « HIT-Boom 04 »
                                          (Cinematic Hits, sub) + « BLAST-Fatty » (Cinematic Darkness) + « Grease Sizzle
                                          Burst » (Fire & Water) : gros tir d'un coup, grave, puis brûlure.

    python3 tools/audio/build_laser_crapaud_sfx.py <dossier des extraits s1..s10.wav>

Extraits attendus (mono 48 kHz, 12 s max, convertis depuis la banque par ffmpeg) : s1 ZAP-Warp, s2 ZAP Whining,
s4 Impact Scifi Angry, s5 BLAST Fatty, s6 Boom 04, s7 Riser_Short_02, s8 Tension Riser 12, s9 Zap Tonal Arrow,
s10 Grease Sizzle. Sortie : assets/audio/sfx/<événement>_1.wav (mono 48 kHz 16 bits).
"""
import os, sys
import numpy as np
import soundfile as sf
from scipy import signal

SR = 48000
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "assets", "audio", "sfx")


def load(d, n):
    x, sr = sf.read(os.path.join(d, "s%d.wav" % n), dtype="float32")
    assert sr == SR
    return x


def onset(x, thr=0.15):
    return int(np.argmax(np.abs(x) > thr * np.abs(x).max()))


def cut(x, start, dur):
    a = int(start * SR)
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


def pitch(x, ratio):
    """Transpose par rééchantillonnage (ratio > 1 = plus aigu, plus court)."""
    return signal.resample(x, int(len(x) / ratio)).astype(np.float32)


def norm(x, peak_db=-1.0):
    return x / (np.abs(x).max() + 1e-9) * 10 ** (peak_db / 20)


def place(total, *layers):
    out = np.zeros(int(total * SR), np.float32)
    for at, sig, gain in layers:
        a = int(at * SR)
        seg = sig[: max(len(out) - a, 0)]
        out[a:a + len(seg)] += seg * gain
    return out


def save(name, x):
    path = os.path.join(OUT, name + "_1.wav")
    sf.write(path, norm(x).astype(np.float32), SR, subtype="PCM_16")
    print(path, "%.2f s" % (len(x) / SR))


def main(d):
    s1, s2, s4, s5, s6, s7, s8, s9, s10 = (load(d, n) for n in (1, 2, 4, 5, 6, 7, 8, 9, 10))
    # Verrou : zap tonal bref et aigu + claquement métallique
    z = cut(s9, onset(s9) / SR, 0.42)
    z = filt(pitch(z, 1.25), "highpass", 500) * np.exp(-np.linspace(0, 6, int(0.42 * SR / 1.25)))
    clack = filt(cut(s4, onset(s4) / SR, 0.18), "highpass", 1200)
    save("bos_mere_crachat_lock", fade(place(0.45, (0.0, clack, 0.8), (0.0, z, 1.0)), 0.002, 0.08))
    # Charge : 1,6 s de montée, coupée net au tir (le tir prend le relais)
    T = 1.6
    riser = cut(s7, len(s7) / SR - T, T)
    low = filt(cut(s8, 9.8 - T, T), "lowpass", 900)
    whine = filt(cut(s2, onset(s2) / SR, T), "highpass", 1500) * np.linspace(0.2, 1.0, int(T * SR))
    save("bos_mere_crachat_windup_jet", fade(place(T, (0.0, riser, 1.0), (0.0, low, 0.8), (0.0, whine, 0.35)), 0.08, 0.02))
    # Tir : attaque sci-fi + zap qui déchire + sub + souffle, puis brûlure
    D = 1.9
    attack = cut(s4, onset(s4) / SR - 0.01, D) * np.exp(-np.linspace(0, 2.2, int(D * SR)))
    zap = filt(cut(s1, onset(s1) / SR, 1.3), "highpass", 250)
    sub = filt(cut(s6, 0.0, D), "lowpass", 180)
    blast = fade(filt(cut(s5, onset(s5) / SR, 1.4), "bandpass", [120, 4000], 2), 0.003, 0.6)
    sizzle = fade(filt(cut(s10, 0.25, 1.6), "highpass", 2500), 0.15, 0.5)
    save("bos_mere_crachat_attack_jet", fade(place(D, (0.0, attack, 1.0), (0.0, zap, 0.55), (0.0, sub, 1.1),
                                                   (0.02, blast, 0.6), (0.2, sizzle, 0.25)), 0.002, 0.3))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "/mnt/user-data/uploads/SFX/.integration/laser_src")

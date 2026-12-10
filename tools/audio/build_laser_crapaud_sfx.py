"""Sons du laser verrouillé du Crapaud (Mère-Crachat, 2026-12-10, demande de Juan David : « le bruit d'un gros laser
d'un coup, pas ce vieux bruit nul »). Montés à partir de SA banque (tools/audio/SFX sur son PC), jamais synthétisés :

  verrou  bos_mere_crachat_lock        : « Zap Tonal Noise Arrow Fast 01 » (processed_impacts) + attaque de
                                          « Impact Scifi Angry Pc » (Cinematic Metal) : clic métallique, la cible se fige.
  charge  bos_mere_crachat_windup_jet  : « Rumble Rise » (Cinematic Horror) + « Riser_Low_End_01 » (99SxFS) +
                                          « Tension - Riser 12 » (Inferno Free) + « ZAP-High Whining In Metal Drone Out »
                                          (Cinematic Motion) : montée grave de 3 s.
  tir     bos_mere_crachat_attack_jet  : « SS_Fast_Braaam_01 » (SS_Braaams) + « Boom - Earth Core Ripper » (Inferno
                                          Free) + « BLAST-Heavy Harsh » (Cinematic Darkness) + « HIT-Deep Bass Drop »
                                          (sub) + « Drone - Stellar Overdrive » (rugissement du rayon, 2 s) + « ZAP-Warp »
                                          + « Grease Sizzle Burst » : 2,7 s.

    python3 tools/audio/build_laser_crapaud_sfx.py <dossier des extraits s1..s10.wav>

Extraits attendus (mono 48 kHz, 12 s max, convertis depuis la banque par ffmpeg) : s1 ZAP-Warp, s2 ZAP Whining,
s4 Impact Scifi Angry, s5 BLAST Fatty, s6 Boom 04, s7 Riser_Short_02, s8 Tension Riser 12, s9 Zap Tonal Arrow,
s10 Grease Sizzle ; dossier voisin `laser_src2` : t1 Riser_Low_End_01, t2 Rumble Rise, t3 Earth Core Ripper,
t4 BLAST-Heavy Harsh, t5 Stellar Overdrive, t6 Deep Bass Drop, t7 SS_Fast_Braaam_01. Sortie : assets/audio/sfx/<événement>_1.wav (mono 48 kHz 16 bits).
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
    # Version « traverse la map » (2026-12-10, 2e retour de Juan David : charge plus longue, tir de 2 s bien plus
    # impressionnant). Extraits t1..t7 du dossier `laser_src2` à côté de `d` (voir l'en-tête).
    d2 = os.path.join(os.path.dirname(d.rstrip("/")), "laser_src2")
    t = {n: sf.read(os.path.join(d2, "t%d.wav" % n), dtype="float32")[0] for n in range(1, 8)}
    # Charge : 3 s de montée grave qui gronde, sifflement qui monte, coupée net au tir
    T = 3.0
    rumble = cut(t[2], 0.07, T)  # le grondement coupe net à 3,1 s dans l'extrait
    low_rise = filt(cut(t[1], 16.95 - T, T), "lowpass", 1400)
    tension = filt(cut(s8, 9.8 - 1.6, 1.6), "lowpass", 900)
    whine = filt(cut(s2, onset(s2) / SR, T), "highpass", 1500) * np.linspace(0.0, 1.0, int(T * SR)) ** 2
    save("bos_mere_crachat_windup_jet", fade(place(T, (0.0, rumble, 1.0), (0.0, low_rise, 0.7), (T - 1.6, tension, 0.6),
                                                   (0.0, whine, 0.4)), 0.3, 0.02))
    # Tir : braaam + explosion lourde + sub, puis le rayon qui rugit 2 s (drone saturé qui vibre) et s'éteint
    D = 2.7
    braam = cut(t[7], onset(t[7]) / SR - 0.02, 2.0)
    ripper = cut(t[3], 0.0, 2.2)
    harsh = fade(cut(t[4], onset(t[4]) / SR, 1.8), 0.002, 0.6)
    sub = filt(cut(t[6], onset(t[6]) / SR - 0.01, D), "lowpass", 160)
    n = int(2.4 * SR)
    buzz = 1.0 + 0.35 * np.sin(2 * np.pi * 31.0 * np.arange(n) / SR)  # vibration du faisceau
    roar = fade(filt(cut(t[5], 14.0, 2.4), "bandpass", [60, 6000], 2) * buzz, 0.15, 0.5)
    zap = filt(cut(s1, onset(s1) / SR, 1.3), "highpass", 250)
    sizzle = fade(filt(cut(s10, 0.25, 1.6), "highpass", 2500), 0.15, 0.5)
    save("bos_mere_crachat_attack_jet", fade(place(D, (0.0, braam, 0.9), (0.0, ripper, 0.8), (0.0, harsh, 0.5),
                                                   (0.0, sub, 1.1), (0.05, roar, 0.9), (0.0, zap, 0.4),
                                                   (0.4, sizzle, 0.25)), 0.002, 0.5))

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "/mnt/user-data/uploads/SFX/.integration/laser_src")

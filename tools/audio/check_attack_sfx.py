"""Contrôle au spectre des sons d'attaque (chantier attaques AAA) — on ne peut pas les écouter depuis le cloud.

Pour chaque fichier : part de l'énergie sous 120 Hz (au plus 50 %), instant où le son atteint la moitié de sa crête
(transitoire : au plus 15 ms pour un impact), durée, niveau RMS et centre de gravité du spectre (Hz).
Observations seulement : le script affiche, il ne juge pas (règle des helpers du projet) ; les seuils sont rappelés.

    python3 tools/audio/check_attack_sfx.py severe_        # tous les sons dont le nom commence par severe_
"""
import os, sys
import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
SFX = os.path.join(os.path.dirname(os.path.dirname(HERE)), "assets", "audio", "sfx")


def stats(path):
    x, sr = sf.read(path, dtype="float32", always_2d=True)
    x = x.mean(axis=1)
    spec = np.abs(np.fft.rfft(x)) ** 2
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    low = spec[f < 120].sum() / (spec.sum() + 1e-12)
    peak = np.abs(x).max()
    half = int(np.argmax(np.abs(x) >= peak * 0.5)) / sr
    rms = 20 * np.log10(np.sqrt((x ** 2).mean()) + 1e-12)
    centroid = (f * spec).sum() / (spec.sum() + 1e-12)
    return low, half, len(x) / sr, rms, centroid


def main():
    prefix = sys.argv[1] if len(sys.argv) > 1 else ""
    print("%-28s %8s %10s %7s %8s %9s" % ("fichier", "<120Hz", "mi-crête", "durée", "RMS dB", "centre Hz"))
    for name in sorted(os.listdir(SFX)):
        if not name.endswith(".wav") or not name.startswith(prefix):
            continue
        low, half, dur, rms, c = stats(os.path.join(SFX, name))
        print("%-28s %7.1f%% %8.1f ms %6.2fs %8.1f %9.0f" % (name, low * 100, half * 1000, dur, rms, c))
    print("Rappel des consignes : <120 Hz au plus 50 % ; impact : mi-crête dans les 15 premières ms.")


if __name__ == "__main__":
    main()

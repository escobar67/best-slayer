"""Monte le SON DE VICTOIRE de l'écran de fin (2026-12-10, retour de Juan David : écran de victoire pas satisfaisant).

Aucun son de victoire n'existait (`audio.json`). Celui-ci est joué une fois, au temps fort de la victoire, quand le boss
final tombe (`src/ui/hud.gd > _on_victory`, événement `victory`, bus Interface, non spatialisé).

Deux prises réelles de la banque locale de Juan David `tools/audio/SFX/` (non publiée) :
  - impact « Boom - Big Reveal » (Flame Sound, Free Cinematic SFX / Inferno Free : libre de droits intégré au jeu) ;
  - cor de guerre « Freyr's Fanfare », 4e prise (BOOM Library, Nordic War Horns gratuit : libre de droits pour les jeux).
L'impact ouvre, le cor entre 0,12 s après et s'éteint en 1,6 s ; 6,2 s au total, crête à -1 dBFS.

    python3 tools/audio/build_victory_sfx.py --bank "<dossier>/tools/audio/SFX"

Sortie : assets/audio/sfx/victory_1.wav (stéréo 48 kHz 16 bits). Déterministe. Dépendances : numpy, ffmpeg.
"""
import argparse, os, subprocess
import numpy as np

SR = 48000
BOOM = "Free Cinematic SFX/Free Cinematic SFX/Inferno Free/Boom - Big Reveal.wav"
HORN = "nordic_war_horns_1654mb/HORNMisc_WAR HORN-Freyrs Fanfare_B00M_NWH.wav"
HORN_TAKE_S = 47.6      # début de la 4e prise du cor (attaque franche)
HORN_LEN_S = 7.5
HORN_DELAY_S = 0.12
HORN_GAIN = 1.3
BOOM_GAIN = 0.9
LENGTH_S = 6.2
FADE_S = 1.6
PEAK = 0.89             # -1 dBFS


def decode(path, start=0.0, length=None):
    cmd = ["ffmpeg", "-v", "error", "-ss", str(start), "-i", path]
    if length:
        cmd += ["-t", str(length)]
    cmd += ["-ac", "2", "-ar", str(SR), "-f", "f32le", "-"]
    raw = subprocess.run(cmd, check=True, capture_output=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, 2).copy()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", required=True)
    ap.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "../../assets/audio/sfx/victory_1.wav"))
    a = ap.parse_args()
    boom = decode(os.path.join(a.bank, BOOM))
    horn = decode(os.path.join(a.bank, HORN), HORN_TAKE_S, HORN_LEN_S)
    env = np.abs(horn).max(1)
    on = int(np.argmax(env > 0.05 * env.max()))
    horn = horn[max(0, on - int(0.02 * SR)):]
    n = int(LENGTH_S * SR)
    out = np.zeros((n, 2), np.float32)
    b = boom[:n]
    out[:len(b)] += b * BOOM_GAIN
    d = int(HORN_DELAY_S * SR)
    h = horn[:n - d]
    fade = np.ones(len(h), np.float32)
    f = int(FADE_S * SR)
    fade[-f:] = np.linspace(1.0, 0.0, f) ** 2
    out[d:d + len(h)] += h * fade[:, None] * HORN_GAIN
    tail = int(0.05 * SR)
    out[-tail:] *= np.linspace(1.0, 0.0, tail)[:, None]
    out *= PEAK / np.abs(out).max()
    pcm = (np.clip(out, -1, 1) * 32767).astype("<i2")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(SR), "-ac", "2", "-i", "-",
        "-c:a", "pcm_s16le", os.path.abspath(a.out)], input=pcm.tobytes(), check=True)
    print("écrit", os.path.abspath(a.out), "%.2f s" % (len(out) / SR))


if __name__ == "__main__":
    main()

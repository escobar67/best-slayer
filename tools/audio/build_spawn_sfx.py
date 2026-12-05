"""Monte le son d'APPARITION D'UN GROUPE D'ENNEMIS (2026-12-05) à partir d'enregistrements réels.

Avis extérieur du 2026-12-05 (`audits/avis-portails-apparitions-2026-12-05.md`, priorité 1) : en vue à la troisième
personne, une apparition hors du champ de la caméra doit s'entendre. Le signal `spawn_announced` existait sans que
personne l'écoute. `spawn_group` est joué une fois par groupe, à sa position, quand ses anneaux d'arrivée s'allument
(`src/gameplay/waves/wave_manager.gd > _announce_group_sound`) : spatialisé, il dit d'où vient le danger.

Court (~0,9 s) et plus discret que la porte : un « zap » de distorsion de l'espace (la déchirure par où sortent les
monstres) suivi d'un souffle organique bref, transposés vers le grave, sans tambour ni métal pour ne pas se confondre
avec `gate_announce` (tambour + pierre) ni `gate_open` (herse de métal).

Même règle que les autres sons (GDD feedback-et-juice R-A9) : aucun son fabriqué, chaque couche est une prise réelle
découpée, transposée, filtrée, superposée, puis placée dans la réverbération de cour de pierre commune.

Sources : banque locale de Juan David `tools/audio/SFX/` (non publiée), BOOM Library « Cinematic Series » (gratuite,
libre de droits pour les jeux) :
  free_sounds_-_cinematic_series_1791mb/Cinematic Motion - Designed/DSGNMisc_ZAP-Warp_B00M_CMDS.wav
  free_sounds_-_cinematic_series_1791mb/Cinematic Motion - Designed/WHSH_CINEMATIC ORGANIC FAST-Blurb_B00M_CMDS.wav

    python3 tools/audio/build_spawn_sfx.py --bank "tools/audio/SFX/free_sounds_-_cinematic_series_1791mb"

Sortie : assets/audio/sfx/spawn_group_N.wav (mono 48 kHz 16 bits). Déterministe. Dépendances : numpy, scipy,
soundfile.
"""
import argparse, os, sys
import numpy as np
import soundfile as sf
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, hp, lp, pitch, mix, court  # noqa: E402
from build_telegraph_sfx import part, level, dose  # noqa: E402
from build_gate_sfx import cap  # noqa: E402

_bank = ""
ZAP = "Cinematic Motion - Designed/DSGNMisc_ZAP-Warp_B00M_CMDS.wav"
BLURB = "Cinematic Motion - Designed/WHSH_CINEMATIC ORGANIC FAST-Blurb_B00M_CMDS.wav"
_cache = {}


def load(rel):
    """Prise de la banque, en mono 48 kHz (les originaux sont en stéréo 96 kHz)."""
    if rel not in _cache:
        x, sr = sf.read(os.path.join(_bank, rel), dtype="float32")
        if x.ndim > 1:
            x = x.mean(axis=1)
        if sr != SR:
            g = np.gcd(SR, sr)
            x = signal.resample_poly(x, SR // g, sr // g).astype("float32")
        _cache[rel] = x
    return _cache[rel]


# Débuts des prises du ZAP (quatre « zaps » séparés par du silence) et du souffle (deux prises)
ZAP_TAKES = (0.18, 2.88, 5.48, 8.28)
BLURB_TAKES = (0.22, 6.28)


def spawn_group(v):
    st = (-3.0, -4.5)[v]
    # Le zap : l'espace qui se déchire, temps fort tout de suite (la direction se lit sur l'attaque)
    zap = level(lp(hp(pitch(part(load(ZAP), ZAP_TAKES[v], 0.9, 0.002, 0.3), st), 120), 7000), -9.0)
    # Le souffle de ce qui en sort, plus bas, qui s'efface
    souffle = level(lp(hp(pitch(part(load(BLURB), BLURB_TAKES[v], 0.7, 0.02, 0.35), st - 2.0), 90), 3500), -17.0)
    dry = mix((zap, 0.0), (souffle, 0.06))
    return dose(cap(court(hp(dry, 40), 0.16, 0.7), 0.95), rms_db=-17.0)


RECIPES = {"spawn_group": (spawn_group, 2)}


def main():
    global _bank
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", required=True, help="dossier free_sounds_-_cinematic_series_1791mb de la banque locale")
    ap.add_argument("--out", default=OUT, help="dossier de sortie (par défaut assets/audio/sfx)")
    args = ap.parse_args()
    _bank = os.path.expanduser(args.bank)
    for event, (fn, count) in RECIPES.items():
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(args.out, name), x, SR, subtype="PCM_16")
            print("%-20s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()

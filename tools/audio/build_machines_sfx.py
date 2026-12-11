"""Sons du Tireur et du Pétard refaits en « petites machines de métal » (2026-12-10, demande de Juan David :
« le tireur [...] est fait de métal, c'est une petite machine, même ses sfx doivent être changés lorsqu'il tire » ;
« les sfx du pétard c'est pas possible »).

Avant : le Tireur gargouillait, giclait du slime et sonnait comme un pot de terre (créature organique) ; le Pétard
couinait (« cute_* ») à CHAQUE bip de sa mèche, et faisait « plop ». Montés depuis SA banque (tools/audio/SFX sur son
PC), jamais synthétisés : chaque couche est une prise de la banque, découpée, transposée, filtrée, superposée.

Tireur (cuve à canon sur six pattes, fer et bronze) :
  enemy_tireur_shot_N    tir (v3) : la boule d'énergie part : « HIT-SciFi 08 » (Cinematic Hits) aigu + bulle de
                         plasma grave (« Bubbling Filter Modulation 01 », processed_impacts).
  telegraph_tireur_N     préparation (v3, 0,55 s) : bobine qui se charge : « Riser_Character_05 » (99SxFS) relu en
                         accélérant, de plus en plus fort.
  enemy_tireur_voc_N     servo qui oriente le canon (« Roll Suitcase Metal Bar Slow », Cinematic Motion CK, aigu).
  enemy_tireur_hit_N     coque de fer frappée (« Impact Small Iron Hammer »).
  enemy_tireur_body_N    tôle épaisse (« Impact Car Hood Outside », Metal CK, aigu : petite carrosserie).
  enemy_tireur_death_N   panne : choc mécanique (« Impact_Mechanical » Firestarter / « Metallic Collision » Inferno)
                         + moteur qui s'éteint (« Downshifter - Slowdown » / « Downshifter - Flutter ») + tôle qui
                         vibre (« Sheet Metal Rattles »).
Pétard (petite bombe ronde en fer-blanc, mèche) :
  telegraph_petard_1     tic de minuterie (« Loop_Clock_03 ») rejoué de plus en plus vite pendant la mèche.
  enemy_petard_voc_N     mèche qui s'allume et grésille, UNE fois (« fire_ignite_01 » VD Sounds + « Grease Sizzle
                         Burst Small Long », Fire & Water CK).
  petard_explosion_N     boule de feu (« FIRE-Impact 2 Medium ») + souffle (« Phasing Explosion ») + éclats de
                         fer-blanc (« Metal Crash Large Boxes ») + grave (« HIT-Boom 04 »).
  enemy_petard_hit_N     fer-blanc mince (« Impact Bicycle », Metal CK, aigu).
  enemy_petard_body_N    choc sourd métallique (« Impact Hammer Rattle »).
  enemy_petard_death_N   tué avant la mèche : « PUNCH-Stubby » + petite coque creuse (« Container Hollow ») + mèche
                         qui s'éteint en grésillant.

    python3 tools/audio/build_machines_sfx.py --banque <dossier tools/audio/SFX de la banque>

Sortie : assets/audio/sfx/ (mêmes noms que les anciens fichiers pour ceux qui sont remplacés ; .ogg 44,1 kHz pour les
sons d'ennemis, .wav 48 kHz pour les préparations et l'explosion, comme leurs voisins). Déterministe (aucun hasard).
Dépendances : numpy, scipy, soundfile.
"""
import argparse
import os

import numpy as np
import soundfile as sf
from scipy import signal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "assets", "audio", "sfx")
SR = 48000
PEAK = 0.88   # crête des anciens sons d'ennemis (mesurée), pour garder la balance de audio.json

CK = "free_sounds_-_cinematic_series_1791mb/"
SRC = {
    "canon1": "processed_impacts_534mb/DSGNMisc_IMPACT-Phasing Cannon 01_B00M_PI.wav",
    "canon2": "processed_impacts_534mb/DSGNMisc_IMPACT-Phasing Cannon 02_B00M_PI.wav",
    "hammer": CK + "Cinematic Metal - Construction Kit/METLImpt_Impact Small Iron Hammer P0_B00M_CMCK.wav",
    "latch": CK + "Cinematic Metal Titan - Construction Kit/OBJCont_CLUNK-Container Box Latch_B00M_CTCK.wav",
    "clock": "99SxFS Cinematic Sounds/99SxFS Cinematic Sounds/SOUNDS/SFX/Loop_Clock_03_100_BPM.wav",
    "servo": CK + "Cinematic Motion - Construction Kit/METLMvmt_ORGANIC-Roll Suitcase Metal Bar Slow_B00M_CMCK.wav",
    "hood": CK + "Cinematic Metal - Construction Kit/VEHMech_Impact Car Hood Outside P0_B00M_CMCK.wav",
    "mech": "Free Cinematic SFX/Free Cinematic SFX/Firestarter Free/Impact_Mechanical.wav",
    "collision": "Free Cinematic SFX/Free Cinematic SFX/Inferno Free/Impact - Metallic Collision.wav",
    "slowdown": "Free Cinematic SFX/Free Cinematic SFX/Inferno Free/Downshifter - Slowdown.wav",
    "flutter": "99SxFS Cinematic Sounds/99SxFS Cinematic Sounds/SOUNDS/SFX/Downshifter - Flutter.wav",
    "rattle": CK + "Cinematic Metal Titan - Construction Kit/"
                   "METLMvmt_VIBRATION-Sheet Metal Rattles Random Groan Rattles_B00M_CTCK.wav",
    "ignite": "VD Sounds/fire_ignite_01.wav",
    "sizzle": CK + "Cinematic Elements - Fire & Water Construction Kit/"
                   "FIRESizz_Grease Sizzle Burst Small Long_B00M_CECK.wav",
    "fireball": CK + "Cinematic Elements - Fire & Water Designed/FIREBrst_FIRE-Impact 2 Medium_B00M_CEDS.wav",
    "blast": "processed_impacts_534mb/DSGNMisc_IMPACT-Phasing Explosion_B00M_PI.wav",
    "shrapnel": CK + "Cinematic Hits - Construction Kit/METLCrsh_HIT-Metal Crash Large Boxes_B00M_CHCK.wav",
    "boom": CK + "Cinematic Hits - Designed/DSGNBoom_HIT-Boom 04_B00M_CHDS.wav",
    "bicycle": CK + "Cinematic Metal - Construction Kit/METLImpt_Impact Bicycle P1_B00M_CMCK.wav",
    "hrattle": CK + "Cinematic Metal - Construction Kit/METLImpt_Impact Hammer Rattle P2_B00M_CMCK.wav",
    "punch": CK + "Cinematic Strikes - Designed/DSGNStngr_PUNCH-Stubby_B00M_CSDS.wav",
    "hollow": CK + "Cinematic Metal - Construction Kit/METLImpt_Impact Container Hollow P2_B00M_CMCK.wav",
    # v3 du Tireur (2026-12-11, choix « B : bobine qui monte » de Juan David) : charge d'énergie puis boule lancée.
    "coil": "99SxFS Cinematic Sounds/99SxFS Cinematic Sounds/SOUNDS/SFX/Riser_Character_05.wav",
    "scifi": CK + "Cinematic Hits - Designed/DSGNTonl_HIT-SciFi 08_B00M_CHDS.wav",
    "plasma": "processed_impacts_534mb/DSGNMisc_IMPACT-Bubbling Filter Modulation 01_B00M_PI.wav",
}
_cache = {}
BANQUE = ""


def src(key):
    """Prise de la banque en mono 48 kHz (rééchantillonnée au besoin)."""
    if key not in _cache:
        x, sr = sf.read(os.path.join(BANQUE, SRC[key]), dtype="float32")
        if x.ndim > 1:
            x = x.mean(axis=1)
        if sr != SR:
            x = signal.resample_poly(x, SR, sr).astype(np.float32)
        _cache[key] = x
    return _cache[key]


def takes(key, thr=0.3, rearm=0.12):
    """Débuts (s) des prises d'un fichier « construction kit » (plusieurs coups séparés par des silences)."""
    x = src(key)
    env = np.sqrt(signal.lfilter([1], [1, -0.995], x ** 2) * 0.005)
    hop = SR // 100
    e = env[::hop]
    mx = e.max()
    out, armed = [], True
    for i, v in enumerate(e):
        if armed and v > thr * mx:
            out.append(max(0.0, i / 100.0 - 0.02))
            armed = False
        elif v < rearm * mx:
            armed = True
    return out


def cut(key, start, dur):
    x = src(key)
    a = int(start * SR)
    seg = x[a:a + int(dur * SR)]
    return np.pad(seg, (0, max(0, int(dur * SR) - len(seg))))


def pitch(x, semis):
    """Transpose par rééchantillonnage (+ = plus aigu et plus court, comme une machine plus petite)."""
    if semis == 0:
        return x
    ratio = 2.0 ** (semis / 12.0)
    n = int(len(x) / ratio)
    return signal.resample(x, n).astype(np.float32)


def band(x, lo=None, hi=None):
    if lo:
        x = signal.sosfilt(signal.butter(4, lo, "highpass", fs=SR, output="sos"), x)
    if hi:
        x = signal.sosfilt(signal.butter(4, hi, "lowpass", fs=SR, output="sos"), x)
    return x.astype(np.float32)


def gain(x, db):
    return x * (10 ** (db / 20.0))


def fade(x, fin=0.003, fout=0.05):
    y = x.copy()
    n_in, n_out = int(fin * SR), min(int(fout * SR), len(y))
    if n_in:
        y[:n_in] *= np.linspace(0, 1, n_in)
    if n_out:
        y[-n_out:] *= np.linspace(1, 0, n_out) ** 2
    return y


def mix(layers, dur):
    out = np.zeros(int(dur * SR), np.float32)
    for x, at in layers:
        a = int(at * SR)
        n = min(len(x), len(out) - a)
        if n > 0:
            out[a:a + n] += x[:n]
    return out


def write(name, layers, dur, fout=0.05, ext="ogg"):
    y = fade(mix(layers, dur), fout=fout)
    y = y / max(np.abs(y).max(), 1e-6) * PEAK
    path = os.path.join(OUT, "%s.%s" % (name, ext))
    if ext == "ogg":
        y = signal.resample_poly(y, 147, 160).astype(np.float32)   # 48 kHz -> 44,1 kHz, comme les voisins
        sf.write(path, y, 44100, format="OGG", subtype="VORBIS")
    else:
        sf.write(path, y, SR, subtype="PCM_16")
    print("écrit", os.path.relpath(path, ROOT), "%.2f s" % (len(y) / (44100 if ext == "ogg" else SR)))


def take(key, i, dur, semis=0, lo=None, hi=None, db=0.0):
    t = takes(key)
    return gain(band(pitch(cut(key, t[i % len(t)], dur * 2.0 ** (semis / 12.0)), semis), lo, hi), db)


def clock_ticks(n_from, t_from, t_to, every, semis=3):
    """Cliquetis : une seule prise de tic de l'horloge (`clock`), rejouée à intervalles qui raccourcissent."""
    tick = band(pitch(cut("clock", 0.59, 0.06 * 2.0 ** (semis / 12.0)), semis), 600)   # le tic le plus net
    tick = fade(tick, fout=0.02)
    layers, t, k = [], t_from, 0
    while t < t_to:
        layers.append((gain(tick, -1.5 * (k % 2)), t))
        t += every[0] + (every[1] - every[0]) * min(1.0, (t - t_from) / max(t_to - t_from, 1e-3))
        k += 1
    return layers


def soft(x, fin=0.008):
    """Attaque adoucie (2026-12-11, retour de Juan David : « un clic stressant ») : pas de transitoire sec en tête."""
    return fade(x, fin=fin, fout=0.0)


def cut_pitch(key, start, dur, semis=0, lo=None, hi=None, db=0.0):
    """Comme `take`, mais à un instant donné de la prise (s) plutôt qu'au n-ième coup détecté."""
    return gain(band(pitch(cut(key, start, dur * 2.0 ** (semis / 12.0)), semis), lo, hi), db)


def glide(key, start, dur, s0, s1, lo=None, hi=None):
    """Varispeed : la prise est relue de plus en plus vite, sa hauteur monte de s0 à s1 demi-tons (une bobine qui
    se charge). Le son reste celui de la banque, seule sa vitesse de lecture change."""
    n = int(dur * SR)
    rate = 2.0 ** ((s0 + (s1 - s0) * np.linspace(0, 1, n) ** 1.5) / 12.0)
    pos = np.cumsum(rate)
    x = cut(key, start, pos[-1] / SR + 0.01)
    return band(np.interp(pos, np.arange(len(x)), x).astype(np.float32), lo, hi)


def swell(x, power=2.0):
    """Volume qui monte avec la charge (15 % -> 100 %)."""
    return x * (np.linspace(0.15, 1.0, len(x)) ** power).astype(np.float32)


def tireur():
    # v3 (2026-12-11, retour de Juan David : « le son de qqch qui charge et qui libère la boule d'énergie qu'il
    # balance » ; variante « B : bobine qui monte » choisie à l'écoute parmi 3) :
    #   préparation = « Riser_Character_05 » (99SxFS) relu en accélérant (-5 -> +7 demi-tons) et qui enfle ;
    #   tir = « HIT-SciFi 08 » (Cinematic Hits) aigu, coupé à 0,45 s + bulle de plasma grave (« Bubbling Filter
    #   Modulation 01 », processed_impacts). Rien au-dessus de 3,5 kHz, attaques adoucies : rond, pas de clic.
    for i in range(3):
        write("enemy_tireur_shot_%d" % (i + 1), [
            (soft(cut_pitch("scifi", 0.0, 0.45, semis=5 + i, lo=80, hi=3000), 0.004), 0.0),
            (soft(cut_pitch("plasma", 3.41, 0.3, semis=2 + i, lo=80, hi=2000, db=-4), 0.006), 0.0)],
            dur=0.45, fout=0.18)
    for i in range(2):
        write("telegraph_tireur_%d" % (i + 1), [
            (soft(swell(glide("coil", 1.0 + i, 0.55, -5, 7, lo=150, hi=3500)), 0.02), 0.0)],
            dur=0.55, fout=0.02, ext="wav")
    for i, at in enumerate([0, 3, 5]):
        write("enemy_tireur_voc_%d" % (i + 1), [(soft(take("servo", at, 0.45, semis=2, lo=120, hi=2500), 0.03), 0.0)],
              dur=0.4, fout=0.15)
    for i in range(3):
        write("enemy_tireur_hit_%d" % (i + 1), [(soft(take("hood", 1 + 2 * i, 0.2, semis=3, lo=120, hi=4500)), 0.0)],
              dur=0.2)
    for i in range(3):
        write("enemy_tireur_body_%d" % (i + 1), [(soft(take("hollow", 2 + i, 0.24, semis=3, lo=70, hi=2500)), 0.0)],
              dur=0.24, fout=0.1)
    write("enemy_tireur_death_1", [
        (soft(take("mech", 0, 0.8, semis=1, lo=60, hi=4000)), 0.0),
        (gain(band(pitch(cut("slowdown", 0.0, 1.2), 1), 50, 2500), -3), 0.05)], dur=1.1, fout=0.3)
    write("enemy_tireur_death_2", [
        (soft(take("collision", 0, 0.8, semis=1, lo=60, hi=4000)), 0.0),
        (gain(band(pitch(cut("flutter", 0.0, 1.2), 1), 50, 2500), -4), 0.05)], dur=1.1, fout=0.3)


def petard():
    # v2 (2026-12-11, « trop autre chose ») : un petit personnage rond à mèche. La mèche grésille tout du long
    # (vocalisation, une fois), ses crépitements accélèrent (préparation répétée) et il finit en « pof » rond et court,
    # plus en grosse explosion de film (ni éclats de tôle, ni souffle de science-fiction).
    sizzle_t = [0.3, 6.6, 14.8]   # débuts des trois rafales de grésillement de la prise (mesurés)
    write("telegraph_petard_1", [(soft(band(cut("sizzle", 0.55, 0.08), 1200, 7000), 0.004), 0.0)], dur=0.08,
          fout=0.03, ext="wav")
    for i in range(3):
        write("enemy_petard_voc_%d" % (i + 1), [
            (soft(gain(band(pitch(cut("ignite", 0.0, 0.4), 2 + i), 150, 6000), -3)), 0.0),
            (gain(band(cut("sizzle", sizzle_t[i], 1.2), 1200, 8000), 4), 0.05)], dur=1.2, fout=0.2)
    for i in range(2):
        write("petard_explosion_%d" % (i + 1), [
            (soft(take("punch", i, 0.5, semis=1, lo=50, hi=4000), 0.004), 0.0),
            (soft(take("fireball", i, 0.8, semis=2, lo=60, hi=5000, db=-3)), 0.0),
            (take("boom", 0, 0.6, semis=2, hi=250, db=-9), 0.0)], dur=0.8, fout=0.3, ext="wav")
    for i in range(3):
        write("enemy_petard_hit_%d" % (i + 1), [(soft(take("hood", 2 + 2 * i, 0.16, semis=6, lo=200, hi=5000)), 0.0)],
              dur=0.16)
    for i in range(3):
        write("enemy_petard_body_%d" % (i + 1), [(soft(take("punch", 2 + i, 0.16, semis=5, lo=80, hi=3000)), 0.0)],
              dur=0.16, fout=0.06)
    for i in range(2):
        write("enemy_petard_death_%d" % (i + 1), [
            (soft(take("punch", i, 0.35, semis=4, lo=80, hi=4000)), 0.0),
            (gain(band(cut("sizzle", sizzle_t[i] + 1.0, 0.4), 1500, 7000), -10), 0.04)], dur=0.45, fout=0.2)


def main():
    global BANQUE
    ap = argparse.ArgumentParser()
    ap.add_argument("--banque", required=True, help="dossier tools/audio/SFX de la banque")
    BANQUE = ap.parse_args().banque
    tireur()
    petard()


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Sons des 4 boss (2026-12-12) : présence continue, pas lourds, préparations, voix et impacts propres à chacun.

Retour de Juan David (2026-12-12) : « le boss ne fait aucun bruit, aucun. Tous les boss ne font aucun bruit alors
qu'il faudrait des bruits de pas lourds, des bruits métalliques, des bruits de chaîne sur le Contremaître, des bruits
métalliques sur le Grand Recycleur, des bruits psychiques ou de failles sur l'Astrarique, et des bruits de crapaud ou
de monstre sur le gros crapaud » ; « l'Astrarique fait le même bruit que tous les monstres » (le « telegraph » commun).

PRISES DE SON RÉELLES uniquement (aucune synthèse, sauf le silence), découpées, transposées, filtrées, superposées :
- OpenGameArt, CC0 (téléchargées par `--oga`, voir assets/audio/CREDITS.md) : « 30 CC0 SFX loops », « 100 CC0 SFX »
  et « 100 CC0 SFX 2 », « 100 CC0 metal and wood SFX », « 80 CC0 RPG SFX », « 80 CC0 creature SFX » 1 et 2,
  « 40 CC0 water/splash/slime SFX », « 25 CC0 mud SFX » (rubberduck) ; « Chain winch sounds » (bart) ; « Metal
  footsteps on concrete » (thimras) ; « Mutant frog » (antumdeluge) ; « Big scary troll sounds » (darsycho) ;
  « 4 space portal sounds » (écrivain) ; « Steamboat engine sound » (spring-spring) ; « Ghost/monster voice »
  (qubodup).
- Banque de Juan David (`--banque`, dossier tools/audio/SFX du PC, jamais versionné) : BOOM Library « Free sounds
  cinematic series » et « Processed impacts », Flame Sound « Free Cinematic SFX » (Inferno, Firestarter), Qvantor.

Usage :
    python3 tools/audio/build_boss_sounds_sfx.py --oga <dossier OGA dézippé> --banque <tools/audio/SFX> [sortie]
Écrit dans assets/audio/sfx (mono 44,1 kHz : boucles en WAV 16 bits, coups en OGG Vorbis q6) ; les événements sont déclarés à la main dans audio.json
(`boss_soundscape`, `boss_telegraphs`, `boss_vocals`, `boss_impacts`).
"""
import glob
import os
import subprocess
import sys
import wave

import numpy as np
from scipy.signal import butter, fftconvolve, resample_poly, sosfilt

SR = 44100
ARGS = sys.argv[1:]


def _arg(name, default=None):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else default


OGA = _arg("--oga", "/tmp/srcs/oga")
BANK = _arg("--banque", "/mnt/user-data/uploads/SFX")
POS = [a for i, a in enumerate(ARGS) if not a.startswith("--") and (i == 0 or not ARGS[i - 1].startswith("--"))]
OUT = POS[0] if POS else "assets/audio/sfx"
rng = np.random.default_rng(20261212)
written = []


# --- Outils ------------------------------------------------------------------------------------------------------

def find(root, pattern):
    hits = [p for p in glob.glob(os.path.join(root, "**", pattern), recursive=True) if "MACOSX" not in p]
    if not hits:
        raise SystemExit("introuvable : %s dans %s" % (pattern, root))
    return sorted(hits)[0]


def load(path):
    r = subprocess.run(["ffmpeg", "-v", "quiet", "-i", path, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"],
                       capture_output=True, check=True)
    return np.frombuffer(r.stdout, dtype=np.float32).astype(np.float64)


def oga(pattern):
    return load(find(OGA, pattern))


def bank(pattern):
    return load(find(BANK, pattern))


def seg(x, t0, dur):
    a = int(t0 * SR)
    return x[a:a + int(dur * SR)].copy()


def fade(x, fin=0.004, fout=0.05):
    x = x.copy()
    a, b = min(int(fin * SR), len(x)), min(int(fout * SR), len(x))
    if a:
        x[:a] *= np.linspace(0, 1, a)
    if b:
        x[-b:] *= np.linspace(1, 0, b) ** 2
    return x


def pitch(x, ratio):
    """Transpose (et allonge) : ratio < 1 = plus grave et plus long."""
    up, down = 1000, int(round(1000 * ratio))
    return resample_poly(x, up, down)


def _filt(x, kind, hz, order=4):
    hz = np.clip(hz, 20, SR / 2 - 100)
    return sosfilt(butter(order, hz, btype=kind, fs=SR, output="sos"), x)


def lp(x, hz):
    return _filt(x, "lowpass", hz)


def hp(x, hz):
    return _filt(x, "highpass", hz)


def bp(x, lo, hi):
    return _filt(x, "bandpass", [lo, hi], 2)


def norm(x, peak=1.0):
    m = np.max(np.abs(x)) if len(x) else 0.0
    return x * (peak / m) if m > 0 else x


def rms_norm(x, db):
    r = np.sqrt(np.mean(x ** 2)) + 1e-12
    return x * (10 ** (db / 20) / r)


def env(x, attack=0.005, decay=0.4):
    t = np.arange(len(x)) / SR
    return x * np.minimum(t / max(attack, 1e-4), 1.0) * np.exp(-t / decay)


def place(buf, x, at, gain=1.0):
    x = fade(x, 0.003, min(0.06, len(x) / SR * 0.3))   # jamais de bord franc (clic)
    a = int(at * SR)
    n = min(len(x), len(buf) - a)
    if n > 0:
        buf[a:a + n] += x[:n] * gain


def hall(x, wet=0.25, length=1.2, seed=1):
    n = int(length * SR)
    ir = np.random.default_rng(seed).standard_normal(n) * np.exp(-np.arange(n) / (SR * length / 5))
    ir = lp(ir, 5000)
    w = fftconvolve(x, ir)[: len(x) + n]
    out = np.zeros(len(w))
    out[: len(x)] += x
    return out + norm(w) * np.max(np.abs(x)) * wet


def loopify(x, xfade=0.4):
    """Boucle sans couture : la fin est fondue dans le début (puissance constante)."""
    n = int(xfade * SR)
    body, tail = x[:-n].copy(), x[-n:]
    t = np.linspace(0, 1, n)
    body[:n] = body[:n] * np.sin(t * np.pi / 2) + tail * np.cos(t * np.pi / 2)
    return body


def write(name, x, peak_db=-1.0, tail=True):
    x = np.asarray(x, dtype=np.float64)
    if tail:
        # coupe le silence final (sous -60 dB du pic)
        m = np.max(np.abs(x))
        idx = np.nonzero(np.abs(x) > m * 0.001)[0]
        if len(idx):
            x = x[: min(len(x), idx[-1] + int(0.02 * SR))]
    x = x - np.mean(x)
    x = norm(x, 10 ** (peak_db / 20))
    data = (np.clip(x, -1, 1) * 32767).astype("<i2")
    path = os.path.join(OUT, name)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(data.tobytes())
    if not name.endswith("_loop.wav"):
        # coups isolés en OGG Vorbis (comme les sons d'ennemis) : 10 fois plus légers ; les boucles restent en WAV
        ogg = path[:-4] + ".ogg"
        subprocess.run(["ffmpeg", "-v", "quiet", "-y", "-i", path, "-c:a", "libvorbis", "-q:a", "6", ogg], check=True)
        os.remove(path)
        name = name[:-4] + ".ogg"
    written.append(name)
    print("%-34s %5.2f s" % (name, len(x) / SR))


def onset(x, after=0.0, thresh=0.25):
    """Premier instant (s) après `after` où l'enveloppe dépasse `thresh` × son max."""
    a = int(after * SR)
    e = np.abs(x[a:])
    k = np.nonzero(e > np.max(e) * thresh)[0]
    return after + (k[0] / SR if len(k) else 0.0)


def hit_at(x, t, dur, pre=0.01):
    """Coup isolé : `dur` s depuis l'attaque la plus proche après `t`."""
    return fade(seg(x, max(onset(x, t) - pre, 0.0), dur), 0.002, dur * 0.4)


# --- Sources -----------------------------------------------------------------------------------------------------

def sources():
    S = {}
    S["stomp"] = bank("*Punch Stomp*")              # coup sourd grave (pas de géant)
    S["damper"] = bank("*Metal Hit Large Damper*")  # grosse plaque de métal frappée
    S["anvil"] = bank("*Massive Anvil*")
    S["metalcoll"] = bank("*Metallic Collision*")
    S["mech"] = bank("*Impact_Mechanical*")
    S["scrape"] = bank("*Brick Trowel Metal Wall Scrape*")
    S["chainsmash"] = bank("*Chain Smash*")
    S["rattle"] = bank("*Sheet Metal Rattles*")
    S["bottle"] = bank("*Gas Bottle Low*")
    S["whine"] = bank("*High Whining In Metal Drone*")
    S["hose"] = bank("*Ventilation Hose Mangled*")
    S["titan"] = bank("*Titans Grip*")
    S["wormhole"] = bank("*Wormhole*")
    S["blackmass"] = bank("*Vocal Black Mass*")
    S["whisper"] = bank("*Choir Male Whisper*")
    S["waterphone"] = bank("*Waterphone Bowing High Screech*")
    S["squeak"] = bank("*Squeaking Tones*")
    S["warp"] = bank("*DSGNMisc_ZAP-Warp*")
    S["hydro"] = bank("*Hydrophone Cracks Slow*")
    S["portalhum"] = bank("*magic-portal-hum*")
    S["lava"] = bank("*Lava Spluttery Long*")
    S["bubble"] = bank("*Lava Bubble Burst Single Large*")
    S["creature_harsh"] = bank("*Speaker Creature Harsh*")
    S["growl"] = bank("*Bowed Growl Fast*")
    S["engine"] = oga("steamboat_engine.wav")
    S["machine1"] = oga("sfx100v2_loop_machine_01.ogg")
    S["machine4"] = oga("sfx100v2_loop_machine_04.ogg")
    S["loop_m8"] = oga("machine_08.ogg")
    S["loop_m9"] = oga("machine_09.ogg")
    S["saw"] = oga("saw.ogg")
    S["steps"] = oga("metal_steps.ogg")
    S["winch"] = [oga("winch - Marker #%d.wav" % i) for i in (5, 6, 7, 8)]
    S["chains"] = [oga("chain_0%d.ogg" % i) for i in (1, 2, 3)]
    S["mhits"] = [oga("metal_hit_0%d.ogg" % i) for i in (1, 2, 3, 4)]
    S["sheets"] = [oga("metal_sheet_0%d.ogg" % i) for i in (1, 3, 6)]
    S["springs"] = [oga("metal_spring_0%d.ogg" % i) for i in (1, 2)]
    S["frog"] = [oga("mutant_frog-1.ogg"), oga("mutant_frog-2.ogg")]
    S["troll_roars"] = oga("troll-roars_0.ogg")
    S["troll_idle"] = oga("troll-idle-noises_0.ogg")
    S["burble"] = [oga("burble_01.ogg"), oga("burble_02.ogg")]
    S["roar"] = [oga("roar_04.ogg"), oga("roar_05.ogg"), oga("monster_07.ogg"), oga("monster_04.ogg")]
    S["slime"] = [oga("creature_slime_0%d.ogg" % i) for i in (1, 2, 3)]
    S["mud"] = [oga("mud_0%d.ogg" % i) for i in (1, 3, 5, 8)]
    S["stomp_c"] = oga("stomp_01.ogg")
    S["ghost"] = [oga("qubodup-GhostMoan0%d.wav" % i) for i in (1, 3, 5)]
    S["portal"] = [oga(os.path.join("tts", "%d.mp3" % i)) for i in (1, 2)]
    S["boiling"] = oga("water_boiling.ogg")
    return S


# --- Grand Recycleur : moteur, scies qui grincent, pas de tonnes de métal ----------------------------------------

def recycleur(S):
    for v in range(3):
        b = np.zeros(int(1.6 * SR))
        place(b, norm(lp(hit_at(S["stomp"], [0.0, 1.5, 3.1][v], 1.2), 400)), 0.0, 0.95)
        place(b, norm(pitch(hit_at(S["damper"], [0.15, 2.85, 5.55][v], 1.3), 0.78)), 0.0, 0.6)
        place(b, norm(hp(pitch(hit_at(S["steps"], 0.3 + 0.35 * v, 0.3), 0.6), 120)), 0.0, 0.35)
        place(b, norm(fade(hp(seg(S["rattle"], 0.5 + 4.0 * v, 0.9), 900), 0.01, 0.6) * np.exp(-np.arange(int(0.9 * SR)) / SR / 0.2)),
              0.04, 0.18)
        write("rec_pas_%d.wav" % (v + 1), hall(b, 0.2, 0.9, v))

    # moteur : ronflement continu (vapeur, pistons, tôles), 6 s en boucle
    n = 6.0
    b = np.zeros(int((n + 0.5) * SR))
    eng = np.tile(pitch(S["engine"], 0.72), 2)[: len(b)]
    place(b, norm(lp(eng, 2200)), 0.0, 0.7)
    m1 = np.tile(S["machine1"], 3)[: len(b)]
    place(b, norm(m1), 0.0, 0.35)
    place(b, norm(bp(seg(S["rattle"], 8.0, n + 0.5), 300, 2500)), 0.0, 0.18)
    write("rec_moteur_loop.wav", loopify(b, 0.5), -3.0, tail=False)

    # scies : sifflement de lame + grincement métal sur métal, 4 s en boucle (la hauteur suit la vitesse en jeu)
    n = 4.0
    b = np.zeros(int((n + 0.4) * SR))
    saw = np.tile(S["saw"], 3)[: len(b)]
    place(b, norm(saw), 0.0, 0.55)
    place(b, norm(bp(np.tile(S["loop_m9"], 3)[: len(b)], 1500, 9000)), 0.0, 0.3)
    place(b, norm(bp(seg(S["scrape"], 11.7, n + 0.4), 1800, 9000)), 0.0, 0.35)
    place(b, norm(bp(seg(S["whine"], 0.3, n + 0.4), 400, 3000)), 0.0, 0.2)
    write("rec_scies_loop.wav", loopify(b, 0.4), -3.0, tail=False)

    # crépitement d'étincelles (grosse gerbe) : grincement court très aigu + ressorts et tôles qui tintent
    for v in range(3):
        b = np.zeros(int(0.8 * SR))
        place(b, norm(env(hp(seg(S["scrape"], [0.35, 5.25, 16.3][v], 0.6), 3000), 0.003, 0.15)), 0.0, 0.8)
        place(b, norm(hp(pitch(S["springs"][v % 2], 1.4), 2500)), 0.01, 0.35)
        place(b, norm(hp(pitch(S["chains"][v], 1.25), 3000)), 0.03, 0.3)
        write("rec_etincelles_%d.wav" % (v + 1), b)

    # préparation : la machine monte en régime (sifflement qui monte, cliquet, coup de piston)
    b = np.zeros(int(1.6 * SR))
    w = seg(S["whine"], onset(S["whine"], 0.25), 1.3)
    place(b, norm(fade(w, 0.05, 0.3)), 0.0, 0.6)
    place(b, norm(hp(np.concatenate([S["winch"][0], S["winch"][1]])[: int(1.2 * SR)], 600)), 0.05, 0.35)
    place(b, norm(seg(S["mech"], onset(S["mech"], 0.1), 1.2)), 0.25, 0.75)
    place(b, norm(fade(seg(S["hose"], onset(S["hose"], 3.8), 1.0), 0.01, 0.4)), 0.15, 0.3)
    write("telegraph_grand_recycleur_1.wav", hall(b, 0.25, 1.0))

    # voix de machine (avec la préparation et de temps en temps) : soupape, gémissement de tôle, cliquetis
    for v in range(3):
        b = np.zeros(int(2.0 * SR))
        place(b, norm(fade(seg(S["hose"], onset(S["hose"], [0.3, 7.6, 11.4][v]), 1.6), 0.01, 0.5)), 0.0, 0.6)
        place(b, norm(fade(lp(seg(S["titan"], [0.25, 7.9, 16.4][v], 1.4), 3000), 0.01, 0.6)), 0.0, 0.45)
        place(b, norm(hp(S["winch"][2 + v % 2][: int(1.2 * SR)], 500)), 0.2, 0.25)
        write("voc_grand_recycleur_%d.wav" % (v + 1), hall(b, 0.25, 1.2, 10 + v))

    # coups encaissés : grosse tôle qui sonne + ferraille
    for v in range(4):
        b = np.zeros(int(0.9 * SR))
        place(b, norm(hit_at(S["metalcoll"], [0.2, 0.65, 1.55, 2.3][v], 0.8)), 0.0, 0.8)
        place(b, norm(pitch(S["mhits"][v], 0.8)), 0.0, 0.5)
        place(b, norm(pitch(S["sheets"][v % 3], 0.85)), 0.005, 0.3)
        write("imp_grand_recycleur_%d.wav" % (v + 1), b)


# --- Contremaître : chaîne qui cliquette, fer et vapeur, pas d'enclume ------------------------------------------

def contremaitre(S):
    for v in range(3):
        b = np.zeros(int(1.5 * SR))
        place(b, norm(lp(hit_at(S["stomp"], [4.7, 6.5, 8.3][v], 1.2), 380)), 0.0, 0.95)
        place(b, norm(pitch(hit_at(S["anvil"], 0.0, 1.0), [0.62, 0.66, 0.7][v])), 0.0, 0.32)
        place(b, norm(hp(pitch(S["chains"][v], 0.8), 700)), 0.03, 0.45)
        place(b, norm(hp(pitch(hit_at(S["steps"], 1.55 + 0.35 * v, 0.3), 0.7), 150)), 0.0, 0.3)
        write("ct_pas_%d.wav" % (v + 1), hall(b, 0.2, 0.9, 20 + v))

    # chaîne qui pend et cliquette, 5 s en boucle (plus forte quand il marche)
    n = 5.0
    b = np.zeros(int((n + 0.4) * SR))
    t = 0.0
    k = 0
    while t < n + 0.4:
        w = S["winch"][k % 4]
        place(b, norm(hp(w, 400)), t, 0.6)
        t += len(w) / SR * 0.6
        k += 1
    for i in range(9):
        place(b, norm(hp(pitch(S["chains"][i % 3], 0.75 + 0.07 * (i % 4)), 500)), 0.3 + i * 0.55, 0.35)
    write("ct_chaine_loop.wav", loopify(b, 0.4), -3.0, tail=False)

    # préparation : la chaîne claque, fer qui sonne, jet de vapeur
    b = np.zeros(int(1.8 * SR))
    place(b, norm(hit_at(S["chainsmash"], 0.1, 1.4)), 0.0, 0.85)
    place(b, norm(pitch(hit_at(S["bottle"], 3.6, 1.6), 0.85)), 0.05, 0.45)
    place(b, norm(fade(hp(seg(S["hose"], onset(S["hose"], 14.8), 1.2), 1500), 0.02, 0.5)), 0.25, 0.4)
    write("telegraph_contremaitre_1.wav", hall(b, 0.25, 1.1, 30))

    # voix : souffle de vapeur et grondement de chaudière
    for v in range(2):
        b = np.zeros(int(1.8 * SR))
        place(b, norm(fade(lp(seg(S["titan"], [24.45, 16.4][v], 1.5), 1800), 0.01, 0.6)), 0.0, 0.6)
        place(b, norm(fade(hp(seg(S["hose"], onset(S["hose"], [18.6, 7.5][v]), 1.2), 1200), 0.02, 0.5)), 0.1, 0.4)
        place(b, norm(hp(pitch(S["chains"][v], 0.7), 500)), 0.05, 0.3)
        write("voc_contremaitre_%d.wav" % (v + 1), hall(b, 0.2, 1.0, 40 + v))

    # coups encaissés : fonte frappée, chaîne qui tremble
    for v in range(4):
        b = np.zeros(int(0.9 * SR))
        place(b, norm(pitch(hit_at(S["damper"], [0.15, 2.85, 5.55, 8.25][v], 0.85), 1.05)), 0.0, 0.8)
        place(b, norm(pitch(S["mhits"][(v + 1) % 4], 0.7)), 0.0, 0.45)
        place(b, norm(hp(S["chains"][v % 3], 800)), 0.02, 0.3)
        write("imp_contremaitre_%d.wav" % (v + 1), b)


# --- Astrarique : bourdon psychique, Faille qui crépite, murmures ------------------------------------------------

def astrarique(S):
    n = 8.0
    b = np.zeros(int((n + 0.8) * SR))
    place(b, norm(seg(S["wormhole"], 4.0, n + 0.8)), 0.0, 0.55)
    place(b, norm(lp(seg(S["blackmass"], 30.0, n + 0.8), 2500)), 0.0, 0.45)
    hum = np.tile(S["portalhum"], 2)[: len(b)]
    place(b, norm(hum), 0.0, 0.35)
    place(b, norm(bp(seg(S["hydro"], 9.0, n + 0.8), 200, 4000)), 0.0, 0.18)
    write("as_bourdon_loop.wav", loopify(b, 0.8), -3.0, tail=False)

    # préparation : aspiration inversée, chœur murmuré, crissement psychique qui monte, déchirure
    b = np.zeros(int(1.8 * SR))
    wh = seg(S["whisper"], onset(S["whisper"], 0.05), 1.3)[::-1]
    place(b, norm(fade(wh, 0.2, 0.05)), 0.0, 0.6)
    wp = seg(S["waterphone"], 18.0, 1.4)
    place(b, norm(fade(wp * np.linspace(0.1, 1, len(wp)) ** 2, 0.1, 0.1)), 0.0, 0.4)
    place(b, norm(hit_at(S["warp"], 0.2, 1.0)), 0.95, 0.75)
    place(b, norm(fade(seg(S["hydro"], onset(S["hydro"], 0.5), 0.9), 0.01, 0.4)), 1.0, 0.35)
    write("telegraph_astrarique_1.wav", hall(b, 0.35, 1.6, 50))

    # voix : plaintes d'outre-Faille transposées vers le haut, doublées à l'envers (psychique)
    for v in range(3):
        g = S["ghost"][v]
        g = seg(g, 0.0, min(len(g) / SR, 1.8))
        b = np.zeros(int(2.4 * SR))
        place(b, norm(fade(hp(pitch(g, 1.35), 250), 0.05, 0.5)), 0.0, 0.5)
        place(b, norm(fade(hp(pitch(g, 1.8)[::-1], 600), 0.3, 0.2)), 0.1, 0.3)
        place(b, norm(fade(seg(S["squeak"], [0.5, 21.45, 29.6][v], 1.6), 0.05, 0.6)), 0.2, 0.35)
        write("voc_astrarique_%d.wav" % (v + 1), hall(b, 0.4, 1.8, 60 + v))

    # coups encaissés : cristal qui se fend, éclat de Faille
    for v in range(4):
        b = np.zeros(int(1.0 * SR))
        place(b, norm(hit_at(S["hydro"], [0.5, 6.6, 12.0, 20.0][v], 0.7)), 0.0, 0.7)
        place(b, norm(hp(pitch(S["springs"][v % 2], 0.9), 800)), 0.0, 0.35)
        place(b, norm(hp(pitch(S["mhits"][v], 1.5), 1500)), 0.0, 0.4)
        place(b, norm(fade(seg(S["whisper"], onset(S["whisper"], 1.85), 0.6), 0.005, 0.3)), 0.03, 0.25)
        write("imp_astrarique_%d.wav" % (v + 1), hall(b, 0.3, 1.0, 70 + v))


# --- Mère-Crachat : croassements de monstre, gargouillis, pas mouillés -------------------------------------------

def crachat(S):
    for v in range(3):
        b = np.zeros(int(1.3 * SR))
        place(b, norm(lp(hit_at(S["stomp"], [0.0, 3.1, 6.5][v], 1.0), 300)), 0.0, 0.9)
        place(b, norm(pitch(S["stomp_c"], 0.8)), 0.0, 0.5)
        place(b, norm(S["mud"][v]), 0.01, 0.55)
        place(b, norm(S["slime"][v]), 0.04, 0.3)
        write("mc_pas_%d.wav" % (v + 1), hall(b, 0.15, 0.7, 80 + v))

    # gargouillis de la poche : bulles de lave, eau qui bout (5 s en boucle)
    n = 5.0
    b = np.zeros(int((n + 0.4) * SR))
    place(b, norm(lp(np.tile(S["boiling"], 4)[: len(b)], 1800)), 0.0, 0.5)
    place(b, norm(lp(seg(S["bubble"], 0.4, n + 0.4), 2500)), 0.0, 0.5)
    write("mc_gargouille_loop.wav", loopify(b, 0.4), -3.0, tail=False)

    # croassements : grenouille mutante transposée très grave, rugissement de troll et râle mouillé dessous
    roars = [S["troll_roars"], S["troll_roars"], S["troll_idle"], S["troll_idle"]]
    starts = [0.05, 3.6, 0.95, 8.75]
    for v in range(4):
        b = np.zeros(int(2.2 * SR))
        fr = S["frog"][v % 2]
        place(b, norm(pitch(fr, [0.42, 0.5, 0.46, 0.38][v])), 0.0, 0.8)
        place(b, norm(lp(fade(seg(roars[v], max(onset(roars[v], starts[v]) - 0.02, 0), 1.6), 0.01, 0.5), 2500)),
              0.02, 0.55)
        place(b, norm(pitch(S["burble"][v % 2], 0.6)), 0.1, 0.3)
        write("voc_mere_crachat_%d.wav" % (v + 1), hall(b, 0.2, 1.0, 90 + v))

    # préparation : gonflement de la gorge, grognement qui monte, crachat
    b = np.zeros(int(1.9 * SR))
    g = seg(S["growl"], onset(S["growl"], 3.4), 1.4)
    place(b, norm(fade(lp(pitch(g, 0.8), 2000), 0.05, 0.3)), 0.0, 0.65)
    place(b, norm(pitch(S["frog"][1], 0.36)), 0.5, 0.7)
    place(b, norm(fade(seg(S["lava"], onset(S["lava"], 0.4), 0.8), 0.01, 0.3)), 0.9, 0.35)
    place(b, norm(pitch(S["roar"][0], 0.7)), 0.8, 0.45)
    write("telegraph_mere_crachat_1.wav", hall(b, 0.2, 1.0, 99))

    # coups encaissés : chair molle et mouillée
    for v in range(4):
        b = np.zeros(int(0.8 * SR))
        place(b, norm(lp(hit_at(S["stomp"], [1.5, 3.1, 4.7, 8.3][v], 0.5), 900)), 0.0, 0.55)
        place(b, norm(S["slime"][v % 3]), 0.0, 0.6)
        place(b, norm(S["mud"][(v + 1) % 4]), 0.01, 0.45)
        place(b, norm(pitch(S["burble"][v % 2], 0.75)), 0.02, 0.2)
        write("imp_mere_crachat_%d.wav" % (v + 1), b)


def main():
    os.makedirs(OUT, exist_ok=True)
    S = sources()
    recycleur(S)
    contremaitre(S)
    astrarique(S)
    crachat(S)
    print("%d fichiers écrits dans %s" % (len(written), OUT))


if __name__ == "__main__":
    main()

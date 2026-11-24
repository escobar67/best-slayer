"""Monte TOUS les sons de Sévère à partir d'ENREGISTREMENTS RÉELS (2026-11-24, 3e version).

Historique : la 1re version (feu de forge en synthèse) « ne correspondait pas au personnage » ; la 2e (« feu
magique » : cloches de verre et flamme accordée, en synthèse) a été refusée par Juan David — « on dirait des sons
pour des jeux en pixels ». Demande : « des sfx de qualité, type réaliste, dark fantasy ».

Règle de cette version : AUCUN son fabriqué. Pas d'oscillateur, pas de bruit généré, pas de note accordée. Chaque
couche est une prise de son réelle, seulement découpée, transposée (comme un échantillonneur), filtrée, superposée
et placée dans la réverbération de cour de pierre du jeu.

Palette de Sévère (prêtresse austère, velours, éclats d'obsidienne, feu de sortilège) :
- le FEU : embrasement de gaz (le « woumf »), poudre-éclair, grand feu qui ronfle, allumette, crépitement d'âtre ;
- l'OBSIDIENNE : verre et miroir brisés transposés vers le grave, lame qui vibre, couteau qui fend l'air ;
- le SACRÉ SOMBRE : cloche d'église et gong transposés très bas, cymbale à l'envers (le sort qui aspire),
  chuchotements, tonnerre pour la Frappe céleste ;
- le VELOURS : tissu, drap et drapeau qui claque quand elle s'élève, glisse ou se pose.

Sources (les fichiers bruts ne vont pas dans le dépôt, seul le résultat monté est versionné) :
- BigSoundBank de Joseph Sardin, CC0 / domaine public (bigsoundbank.com) — prises de son réelles, WAV 48 kHz 24 bits,
  lues depuis le miroir github.com/mydevspace2/free-sfx-download (dossier `sounds/`, SOURCES.md liste chaque
  original) ;
- « Oculus Audio Pack 01 » d'Oculus VR, LLC, CC BY 4.0 (github.com/facebookincubator/meta-open-sound, release
  oculus-audio-pack-v1.0.0, archive WAV) : tissu, drapeau, verre brisé, chuchotements, souffles d'air.

    python3 tools/audio/build_severe_sfx.py --bank ~/banques/oculus-wav.zip --bsb ~/banques/free-sfx-download/sounds
    python3 tools/audio/build_severe_sfx.py --bank … --bsb … --only severe_swing,severe_impact

Sortie : assets/audio/sfx/severe_*.wav (mono 48 kHz 16 bits), mêmes noms qu'avant. Déterministe.
Dépendances : numpy, scipy, soundfile.
"""
import argparse, io, os, sys, zipfile
import numpy as np
import soundfile as sf
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, gain, norm, hp, lp, pitch, rev, mix, court, finish, at_peak  # noqa: E402
import build_attack_sfx as ba  # noqa: E402  (lecture de la banque Oculus)
from build_attack_sfx import bank  # noqa: E402

_bsb_dir = ""
_bsb_cache = {}


def bsb(rel):
    """Une prise de BigSoundBank (chemin sous `sounds/`, sans extension), en mono 48 kHz."""
    if rel not in _bsb_cache:
        data, sr = sf.read(os.path.join(_bsb_dir, rel + ".wav"), dtype="float32", always_2d=True)
        x = data.mean(axis=1)
        if sr != SR:
            x = signal.resample_poly(x, SR, sr).astype("float32")
        _bsb_cache[rel] = x
    return _bsb_cache[rel].copy()


def part(x, start, dur, fin=0.004, fout=0.05):
    """Extrait [start, start + dur] avec fondus (un extrait coupé net claque)."""
    a = int(start * SR)
    return fade(x[a:a + int(dur * SR)], fin, fout)


def level(x, db=-14.0):
    """Ramène une matière tenue (souffle, feu, tissu…) au même niveau ressenti : sa tranche de 100 ms la plus forte
    à `db` dB efficaces. Les dosages des recettes se lisent alors directement, quel que soit le niveau d'origine."""
    n = min(int(0.1 * SR), len(x))
    c = np.cumsum(np.concatenate(([0.0], x.astype("float64") ** 2)))
    top = ((c[n:] - c[:-n]) / n).max()
    return x if top < 1e-12 else (x * (10 ** (db / 20) / np.sqrt(top))).astype("float32")


def plafond(x, haut=0.6):
    """Limiteur doux : rien ne change sous 60 % du plafond, les pointes au-dessus sont arrondies (pas écrêtées).
    Un feu enregistré est plein de petites pointes ; sans cela elles dictent le niveau et le son paraît faible."""
    genou = 0.6 * haut
    a = np.abs(x)
    over = a > genou
    y = x.copy()
    y[over] = np.sign(x[over]) * (genou + (haut - genou) * np.tanh((a[over] - genou) / (haut - genou)))
    return y.astype("float32")


def fini(x, peak=-1.0, fout=0.04, fort=-13.0):
    """Finition : comme finish(), puis le son est remonté jusqu'à `fort` dB sur sa tranche de 100 ms la plus forte
    (10 dB de gain au plus), les pointes passant par le limiteur doux. Même niveau ressenti d'un son à l'autre."""
    y = finish(x, peak, fout)
    n = min(int(0.1 * SR), len(y))
    c = np.cumsum(np.concatenate(([0.0], y.astype("float64") ** 2)))
    now = 10 * np.log10(((c[n:] - c[:-n]) / n).max() + 1e-12)
    g = min(max(fort - now, 0.0), 10.0)
    if os.environ.get("BS_SFX_DEBUG"):
        print("    limiteur : +%.1f dB" % g)
    return y if g < 0.2 else plafond(gain(y, g), 10 ** (peak / 20))


def env(x, rise, power=2.0, fall=1.6):
    """Enveloppe d'un passage : le son enfle pendant `rise` s puis retombe jusqu'à la fin de l'extrait."""
    n = len(x)
    k = min(max(int(rise * SR), 1), n - 1)
    e = np.empty(n, dtype="float32")
    e[:k] = np.linspace(0, 1, k) ** power
    e[k:] = np.linspace(1, 0, n - k) ** fall
    return x * e


# --- Les matières de Sévère (toutes des prises réelles) ---------------------------------------------------------

def woumf(st=0.0, dur=0.42, pre=None):
    """Embrasement : du gaz qui prend feu (le corps du feu de Sévère). `st` transpose, `pre` avance l'attaque."""
    x = hp(pitch(part(bsb("booms-explosions/fire-ignition-whoomp"), 0.0, dur * 2 ** (st / 12), 0.004, 0.12), st), 95)
    return level(x if pre is None else fade(at_peak(x, pre), 0.003, 0.12))


def souffle(start, dur, rise, st=0.0, lo=500.0, hi=9000.0):
    """Passage de flamme : un extrait du grand feu qui ronfle, qui enfle puis retombe."""
    x = pitch(part(bsb("nature-weather/big-fire-burning"), start, dur * 2 ** (st / 12), 0.004, 0.01), st)
    return plafond(level(env(lp(hp(x, lo), hi), rise)))


def poudre(st=0.0, dur=0.34):
    """Bouffée de poudre-éclair : la braise qui éclate contre la cible."""
    x = pitch(part(bsb("booms-explosions/flash-powder-poof"), 0.0, (dur + 0.06) * 2 ** (st / 12), 0.001, 0.14), st)
    return level(fade(at_peak(hp(x, 110), 0.004), 0.001, 0.14))


def claque(st=0.0):
    """Pétard claque-doigt : le transitoire sec de l'impact."""
    return norm(pitch(part(bsb("booms-explosions/bang-snaps-crackle"), 0.0, 0.1, 0.0005, 0.05), st), -3)


def atre(start, dur, lo=900.0):
    """Crépitement d'âtre : les braises qui retombent après un gros sort."""
    return norm(fade(hp(part(bsb("nature-weather/fireplace-crackling"), start, dur, 0.02, 0.2), lo), 0.02, dur * 0.6), -3)


def allumette(start=0.0, dur=0.22, st=0.0):
    """Allumette qu'on craque : l'étincelle d'un petit sort."""
    return level(pitch(part(bsb("nature-weather/match-strike"), start, dur * 2 ** (st / 12), 0.002, 0.08), st))


def obsidienne(v, st=-6.0, dur=0.6):
    """Obsidienne qui se fend : verre ou miroir brisé, transposé vers le grave (plus lourd que du verre)."""
    if v % 3 == 0:
        x = lp(part(bsb("impacts-hits/glass-shatter"), 0.0, dur * 2 ** (st / 12), 0.001, 0.2), 6500, 4)
    elif v % 3 == 1:
        x = at_peak(part(bsb("impacts-hits/mirror-smash"), 0.42, dur * 2 ** (st / 12), 0.001, 0.2), 0.004)
    else:
        x = part(bank("GLASBrk_GlassBottleBreak", 1), 0.0, dur * 2 ** (st / 12), 0.001, 0.2)
    return norm(lp(pitch(x, st), 7000), -3)


def eclat(st=0.0):
    """Un éclat qui part : une lame qui fend l'air."""
    return norm(pitch(part(bsb("guns-weapons/knife-slice"), 0.0, 0.3 * 2 ** (st / 12), 0.002, 0.1), st), -3)


def glas(st=-12.0, dur=1.4, source="gong"):
    """Le sacré sombre : gong ou cloche d'église transposés très bas (un glas, pas une note)."""
    if source == "gong":
        x = part(bsb("impacts-hits/gong-strike"), 0.0, dur * 2 ** (st / 12), 0.002, 0.4)
    elif source == "cloche":
        x = at_peak(part(bsb("horror-suspense/church-bell-ringing"), 0.75, dur * 2 ** (st / 12), 0.002, 0.4), 0.01)
    else:
        x = part(bsb("impacts-hits/bell-impact-heavy"), 0.0, min(1.05, dur * 2 ** (st / 12)), 0.002, 0.3)
    return level(fade(pitch(x, st), 0.002, dur * 0.5))


def aspire(dur, st=0.0):
    """Le sort qui aspire : une cymbale jouée à l'envers (elle enfle jusqu'au coup)."""
    x = pitch(part(bsb("impacts-hits/cymbal-crash-hit"), 0.0, dur * 2 ** (st / 12), 0.0, 0.01), st)
    return level(fade(rev(x), dur * 0.5, 0.004))


def tonnerre(v=0, dur=1.2):
    """Tonnerre : le poids de la Frappe céleste et de la Couronne."""
    x = at_peak(part(bsb("booms-explosions/thunder-crack-boom"), [1.35, 2.35][v % 2], dur + 0.4), 0.02)[: int(dur * SR)]
    return level(fade(hp(x, 70), 0.003, dur * 0.5))


def grave(dur=0.6, cut=140.0):
    """Coup grave bref (elle ne cogne pas, elle consume : le grave reste court)."""
    x = lp(at_peak(part(bsb("booms-explosions/deep-bass-boom"), 0.0, dur + 0.2), 0.02), cut)[: int(dur * SR)]
    return level(fade(x, 0.003, dur * 0.6))


def murmure(start, dur, rise=None):
    """Chuchotements : la prière derrière le sort (toujours très bas dans le mixage)."""
    x = hp(part(bank("VOXWhsp_WhispersCreepy", 1), start, dur, 0.03, dur * 0.4), 500)
    return plafond(level(x if rise is None else env(x, rise)))


def velours(take, start, dur, st=0.0):
    """Velours de la robe : mouvement de tissu, débarrassé de son grave."""
    x = part(bank("CLOTHMvmt_ClothingMovement", take), start, dur * 2 ** (st / 12), 0.01, 0.12)
    return plafond(level(hp(pitch(x, st), 180)))


# --- Recettes ---------------------------------------------------------------------------------------------------
# Dosages en dB sur des matières ramenées au même niveau : level() pour ce qui dure, crête à -3 dB pour ce qui claque.

def severe_swing(v):
    """Lancer d'un croissant de braise : une lame fend l'air, la flamme passe, court « woumf »."""
    air = [bsb("whooshes-transitions/sword-swish-through-air"), bank("SWSH_Swoosh", 2),
           bsb("whooshes-transitions/fast-whoosh-sword"), bank("SWSH_Swoosh", 4)][v]
    air = level(fade(at_peak(hp(pitch(air, [0, -1, 1, -2][v]), 200), 0.06)[: int(0.3 * SR)], 0.004, 0.14))
    feu = souffle([0.6, 1.4, 2.6, 3.5][v], 0.3, 0.07, [2, 0, 3, 1][v], 500, 7500)
    corps = fade(woumf([6, 5, 7, 4][v], 0.4, 0.06)[: int(0.28 * SR)], 0.003, 0.14)
    return fini(mix((gain(air, -5), 0.0), (gain(feu, -4), 0.0), (gain(corps, -10), 0.0)), -2.0)


def severe_impact(v):
    """Croissant qui touche : la braise éclate (claquement sec, bouffée de poudre), un éclat d'obsidienne saute."""
    tic = norm(hp(obsidienne(v, [-4, -6, -3, -5][v], 0.16), 2500), -3)
    chair = norm(lp(part(bsb("impacts-hits/heavy-body-hit"), 0.03, 0.2, 0.001, 0.1), 320), -3)
    return fini(mix((gain(claque([0, -2, 1, -3][v]), -3), 0.0), (gain(hp(poudre([3, 1, 4, 0][v], 0.3), 170), -1), 0.0),
                    (gain(tic, -10), 0.004), (gain(chair, -15), 0.0)), -1.5, 0.1)


def severe_coup(v):
    """Coup léger de secours : une allumette craque contre la cible, petite bouffée."""
    return fini(mix((gain(allumette(0.0, 0.2, [-2, 0, -4][v]), -3), 0.0), (gain(poudre([5, 6, 4][v], 0.22), -5), 0.0),
                      (gain(claque([2, 0, 3][v]), -7), 0.0)), -2.0, 0.09, -16.0)


def severe_finisher(v):
    """Les croissants se séparent : l'obsidienne se fend, le feu prend d'un coup, un glas bref, braises."""
    dry = mix((gain(claque(-4), -6), 0.0),
              (gain(obsidienne(v, [-7, -8, -6][v], 0.7), [-9, -4, -5][v]), 0.0),
              (gain(woumf([-2, -3, -1][v], 0.75, 0.03), -4), 0.0),
              (gain(grave(0.4), -11), 0.0),
              (gain(souffle([0.9, 2.0, 3.1][v], 0.5, 0.1, -2, 400, 6500), -5), 0.03),
              (gain(souffle([4.2, 4.8, 1.7][v], 0.6, 0.16, -4, 400, 5500), -8), 0.09),
              (gain(hp(glas([-12, -14, -10][v], 0.9, "gong"), 70), -18), 0.01),
              (gain(atre([0.2, 2.9, 4.1][v], 0.9), -9), 0.3))
    return fini(court(dry, 0.16, 0.9), -1.0, 0.16)


def severe_thrust(v):
    """Éventail d'éclats (coup chargé) : le sort aspire, puis cinq éclats d'obsidienne partent en gerbe."""
    layers = [(gain(aspire(0.28, -3), -16), 0.0), (gain(rev(souffle(2.9, 0.28, 0.05, 2, 600, 7000)), -7), 0.0), (gain(level(fade(rev(woumf(2, 0.34)), 0.12, 0.004)), -8), 0.0),
              (gain(poudre(1 - v, 0.3), -4), 0.28), (gain(woumf(3 - v, 0.4, 0.03), -8), 0.28)]
    for i in range(5):
        st = [3, 0, 4, -1, 2][(i + v) % 5]
        layers.append((gain(eclat(st), -7 - i * 0.6), 0.28 + i * 0.045))
        layers.append((gain(souffle(0.4 + 0.9 * i, 0.22, 0.05, 4, 900, 8000), -12), 0.28 + i * 0.045))
    layers.append((gain(norm(hp(obsidienne(v + 1, -3, 0.25), 2000), -3), -14), 0.3))
    return fini(court(mix(*layers), 0.1, 0.6), -1.0, 0.1)


def severe_plunge(v, tail=1.0):
    """Frappe céleste (attaque aérienne) : le sort s'abat. Tonnerre, embrasement, glas grave, braises qui retombent."""
    dry = mix((gain(claque(-5), -5), 0.0),
              (gain(poudre(-3, 0.4), -3), 0.0),
              (gain(tonnerre(v, 0.9 * tail + 0.2), -7), 0.0),
              (gain(grave(0.45), -10), 0.0),
              (gain(woumf([-4, -5][v % 2], 0.9, 0.02), -4), 0.0),
              (gain(souffle([2.4, 0.5][v % 2], 0.8 * tail, 0.1, -3, 400, 6000), -5), 0.02),
              (gain(norm(hp(obsidienne(v + 1, -8, 0.5), 600), -3), -10), 0.01),
              (gain(hp(glas([-14, -12][v % 2], 1.2 * tail, "gong"), 60), -14), 0.0),
              (gain(atre([1.0, 3.3][v % 2], 0.9 * tail), -9), 0.25))
    return fini(court(dry, 0.2, 0.9), -1.0, 0.18)


def severe_onde(_v):
    """Onde de l'attaque aérienne (son de secours) : la Frappe céleste, plus courte."""
    return severe_plunge(1, 0.75)


def severe_ult_windup(_v):
    """Couronne ardente, préparation (0,36 s) : le sort aspire. Cymbale et embrasement à l'envers, prière qui monte."""
    feu = level(fade(rev(woumf(-2, 0.4)), 0.2, 0.004)[-int(0.36 * SR):])
    return fini(mix((gain(aspire(0.36, -5), -12), 0.0), (gain(feu, -4), 0.0), (gain(murmure(1.2, 0.36, 0.3), -8), 0.0),
                    (gain(rev(souffle(1.9, 0.36, 0.06, 0, 500, 7000)), -4), 0.0)), -3.0, 0.02)


def severe_ult_release(v):
    """Couronne ardente, déclenchement : la couronne s'ouvre. Embrasement lourd, tonnerre, vague de feu qui
    s'éloigne, un glas de cloche d'église transposé très bas, braises et prière qui s'éteignent."""
    dry = mix((gain(claque(-6), -6), 0.0),
              (gain(poudre(-4, 0.45), -4), 0.0),
              (gain(woumf([-5, -6][v], 1.3, 0.02), -3), 0.0),
              (gain(tonnerre(v + 1, 1.3), -8), 0.0),
              (gain(grave(0.5), -9), 0.0),
              (gain(souffle([0.3, 2.2][v], 1.6, 0.22, -3, 300, 6500), -4), 0.02),
              (gain(souffle([3.0, 0.9][v], 1.2, 0.4, -5, 300, 5000), -8), 0.2),
              (gain(hp(glas([-9, -11][v], 1.7, ["cloche", "lourde"][v]), 70), -13), 0.02),
              (gain(atre([1.6, 3.9][v], 1.3), -9), 0.45),
              (gain(murmure([2.4, 3.6][v], 1.3), -16), 0.35))
    return fini(court(dry, 0.24, 1.2), -1.0, 0.3)


def severe_braise(_v):
    """Sceau de braise (pose et pulsations) : une braise qui prend. Allumette grave, petit embrasement, crépitement."""
    dry = mix((gain(allumette(0.0, 0.7, -5), -3), 0.0), (gain(woumf(1, 0.5, 0.05), -10), 0.02),
              (gain(atre(0.25, 0.7, 1200), -8), 0.2), (gain(murmure(3.1, 0.7), -18), 0.15))
    return fini(court(dry, 0.12, 0.6), -1.5, 0.2)[: int(1.2 * SR)]


def severe_couronne(_v):
    """Couronne (zone qui s'embrase) : le cercle prend feu et ronfle. Embrasement, feu tenu, glas lointain, braises."""
    dry = mix((gain(poudre(-2, 0.4), -6), 0.0),
              (gain(woumf(-3, 0.9, 0.04), -5), 0.0),
              (gain(souffle(1.1, 2.0, 0.45, -2, 300, 7000), -3), 0.03),
              (gain(souffle(3.4, 1.6, 0.7, -5, 250, 4500), -7), 0.2),
              (gain(hp(glas(-9, 1.6, "lourde"), 70), -15), 0.05),
              (gain(atre(2.0, 1.6), -9), 0.5))
    return fini(court(dry, 0.2, 1.1), -1.5, 0.3)


def severe_envol(_v):
    """Elle s'élève : le velours se soulève, la robe claque comme un drapeau, un souffle monte."""
    drap = level(hp(part(_flag(), 0.4, 0.6, 0.05, 0.25), 200))
    monte = level(fade(hp(pitch(bsb("whooshes-transitions/slow-motion-whoosh"), 2), 150)[: int(0.75 * SR)], 0.05, 0.08))
    return fini(mix((gain(velours(1, 0.05, 0.5, -2), -3), 0.0), (gain(drap, -9), 0.05), (gain(monte, -9), 0.0),
                      (gain(souffle(2.0, 0.7, 0.5, 0, 700, 6000), -11), 0.05)), -3.0, 0.15)


def severe_pose(_v):
    """Elle se pose : le velours retombe, un appui feutré, une braise qui craque."""
    appui = norm(part(bsb("impacts-hits/soft-thud-impact"), 0.0, 0.25, 0.001, 0.12), -3)
    return fini(mix((gain(velours(2, 0.05, 0.38, -4), -3), 0.0), (gain(appui, -14), 0.06),
                      (gain(atre(3.45, 0.2, 1500), -12), 0.08)), -4.0, 0.12)


def severe_glisse(_v):
    """Glissement (dash) : la robe file, un drap fend l'air, la flamme suit."""
    drap = level(fade(at_peak(hp(pitch(bsb("whooshes-transitions/soft-sheet-whoosh"), -3), 250), 0.05)[: int(0.3 * SR)], 0.004, 0.14))
    return fini(mix((gain(velours(3, 0.02, 0.28, 3), -5), 0.0), (gain(drap, -4), 0.0),
                      (gain(souffle(4.4, 0.3, 0.07, 3, 600, 7500), -4), 0.0),
                      (gain(fade(woumf(8, 0.36, 0.05)[: int(0.25 * SR)], 0.003, 0.12), -12), 0.0)), -3.0, 0.1)


def severe_outils(_v):
    """Elle lance ses éclats depuis les airs : trois lames fendent l'air coup sur coup, la flamme les suit."""
    layers = [(gain(fade(woumf(7, 0.36, 0.04)[: int(0.24 * SR)], 0.003, 0.12), -4), 0.0)]
    for i, st in enumerate([1, 3, 5]):
        layers.append((gain(lp(eclat(st), 9000), -6 - 1.5 * i), i * 0.05))
        layers.append((gain(souffle(0.8 + 1.3 * i, 0.18, 0.04, 5, 900, 8000), -7 - i), i * 0.05))
    return fini(mix(*layers), -2.0, 0.08)


def severe_charge(_v):
    """Coup chargé prêt : la braise prend au bout de ses doigts — allumette qui s'embrase, lame qui vibre."""
    lame = norm(pitch(part(bsb("horror-suspense/knife-blade-vibrate"), 0.0, 0.32, 0.002, 0.18), -5), -3)
    return fini(mix((gain(allumette(0.0, 0.3, 2), -2), 0.0),
                      (gain(fade(woumf(9, 0.36, 0.05)[: int(0.3 * SR)], 0.003, 0.14), -9), 0.03),
                      (gain(lame, -11), 0.05), (gain(claque(4), -8), 0.06)), -2.0, 0.1)


def _flag():
    """Drapeau qui claque (boucle Oculus, nommée sans numéro de prise)."""
    key = "CLOTHFlp_FlagFlapping_LOOP_01.wav"
    if key not in ba._cache:
        data, sr = sf.read(io.BytesIO(ba._zip.read(ba._names[key])), dtype="float32", always_2d=True)
        x = data.mean(axis=1)
        ba._cache[key] = signal.resample_poly(x, SR, sr).astype("float32") if sr != SR else x
    return ba._cache[key].copy()


RECIPES = {
    "severe_swing": (severe_swing, 4),
    "severe_impact": (severe_impact, 4),
    "severe_coup": (severe_coup, 3),
    "severe_finisher": (severe_finisher, 3),
    "severe_thrust": (severe_thrust, 2),
    "severe_plunge": (severe_plunge, 2),
    "severe_onde": (severe_onde, 1),
    "severe_ult_windup": (severe_ult_windup, 1),
    "severe_ult_release": (severe_ult_release, 2),
    "severe_braise": (severe_braise, 1),
    "severe_couronne": (severe_couronne, 1),
    "severe_envol": (severe_envol, 1),
    "severe_pose": (severe_pose, 1),
    "severe_glisse": (severe_glisse, 1),
    "severe_outils": (severe_outils, 1),
    "severe_charge": (severe_charge, 1),
}


def main():
    global _bsb_dir
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", required=True, help="archive WAV de l'Oculus Audio Pack 01")
    ap.add_argument("--bsb", required=True, help="dossier `sounds/` du miroir BigSoundBank (github.com/mydevspace2/free-sfx-download)")
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=OUT, help="dossier de sortie (par défaut assets/audio/sfx)")
    args = ap.parse_args()
    ba._zip = zipfile.ZipFile(os.path.expanduser(args.bank))
    for n in ba._zip.namelist():
        ba._names[os.path.basename(n)] = n
    _bsb_dir = os.path.expanduser(args.bsb)
    only = [s for s in args.only.split(",") if s]
    for event, (fn, count) in RECIPES.items():
        if only and event not in only:
            continue
        for v in range(count):
            x = fn(v)
            name = "%s_%d.wav" % (event, v + 1)
            sf.write(os.path.join(args.out, name), x, SR, subtype="PCM_16")
            print("%-24s %.2f s  crête %.1f dB" % (name, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-9)))


if __name__ == "__main__":
    main()

"""Monte TOUS les sons d'attaque de Brèche à partir d'ENREGISTREMENTS RÉELS (2026-11-25).

Même règle que Sévère (3e version) — GDD feedback-et-juice R-A9, exigence de Juan David : « des sfx de qualité, type
réaliste, dark fantasy » (deux versions synthétiques ont été refusées : « on dirait des sons pour des jeux en pixels »).
AUCUN son fabriqué : pas d'oscillateur, pas de bruit généré, pas de note accordée. Chaque couche est une prise de son
réelle, seulement découpée, transposée (comme un échantillonneur), filtrée, superposée, retournée, et placée dans la
réverbération de cour de pierre du jeu.

Palette de Brèche (impératrice-rempart massive : deux remparts d'acier et de pierre lancés comme des poings, passif
« Acier résonant », pouvoir de la Faille ; plus grave que Sévère, plus lourd, jamais de cliquetis léger) :
- la PIERRE : dalle de béton qui tombe, pierre tombale qui coulisse et racle, os qui craque transposé en roc qui se
  fend, grêle de petits objets transposés en gravier et éboulis, pétards et détonations transposés en roche qui éclate ;
- l'ACIER LOURD RÉSONANT : barre de fer qui tombe, grille et couvercle métalliques, poêle qui sonne — tous transposés
  vers le grave pour devenir de gros boucliers frappés — gong et cloche d'église très bas en bourdon de fond (jamais
  en premier plan : pas de raie tonale) ;
- le VIDE de la Faille : vent à l'envers, aspiration de tonnerre retourné, chuchotement très bas et lointain, gémissement
  caverneux transposé ;
- la MASSE : chute d'un corps sur le sol, tom grave, battement de cœur lent transposé, tonnerre, grondement de terre.

Sources (les fichiers bruts ne vont pas dans le dépôt, seul le résultat monté est versionné) :
- BigSoundBank de Joseph Sardin, CC0 / domaine public (bigsoundbank.com) — prises de son réelles, WAV 48 kHz 24 bits,
  lues depuis le miroir github.com/mydevspace2/free-sfx-download (dossier `sounds/`, SOURCES.md liste chaque
  original). Seules des prises de Joseph Sardin sont utilisées (les sons synthétiques du pack « Sci-fi Sounds » de
  Kenney, présents dans le miroir, sont écartés volontairement).
- L'« Oculus Audio Pack 01 » (CC BY 4.0) n'est PAS utilisé dans cette version : son archive n'était pas accessible
  lors du montage (2026-11-25). Le montage de Brèche n'en a pas besoin.

    python3 tools/audio/build_breche_sfx.py --bsb ~/banques/free-sfx-download/sounds
    python3 tools/audio/build_breche_sfx.py --bsb … --only breche_swing,breche_impact
    python3 tools/audio/check_attack_sfx.py breche_       # contrôle au spectre (on ne peut pas écouter depuis le cloud)

Sortie : assets/audio/sfx/breche_*.wav (mono 48 kHz 16 bits). `breche_garde_1` et `breche_lance_1` gardent leur nom
(ils remplacent les anciens montages) ; les `breche_coup_*` ne sont pas touchés. Déterministe.
Dépendances : numpy, scipy, soundfile.
"""
import argparse, os, sys
import numpy as np
import soundfile as sf
from scipy import ndimage, signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, gain, norm, hp, lp, pitch, rev, mix, court, finish, at_peak  # noqa: E402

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
    """Ramène une matière tenue (souffle, éboulis, grondement…) au même niveau ressenti : sa tranche de 100 ms la plus
    forte à `db` dB efficaces. Les dosages des recettes se lisent alors directement, quel que soit le niveau d'origine."""
    n = min(int(0.1 * SR), len(x))
    c = np.cumsum(np.concatenate(([0.0], x.astype("float64") ** 2)))
    top = ((c[n:] - c[:-n]) / n).max()
    return x if top < 1e-12 else (x * (10 ** (db / 20) / np.sqrt(top))).astype("float32")


def plafond(x, haut=0.6):
    """Limiteur doux : rien ne change sous 60 % du plafond, les pointes au-dessus sont arrondies (pas écrêtées)."""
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


def detonner(x, seuil=13.0, n=14, q=22.0):
    """Étouffe les raies de résonance trop franches d'une prise métallique (un gong transposé reste un gong, pas une
    note) : tant qu'un pic du spectre dépasse de `seuil` dB son voisinage, un filtre coupe-bande étroit le retire.
    Les autres modes de la prise restent : la résonance d'acier demeure, la note disparaît. Mesure déterministe."""
    for _ in range(n):
        m = min(16384, len(x))
        f, p = signal.welch(x, SR, nperseg=m)
        med = ndimage.median_filter(p, size=max(5, int(81 * m / 16384) | 1))
        pr = 10 * np.log10((p + 1e-20) / (med + 1e-20))
        pr[(f < 100) | (f > 9000) | (p < 0.002 * p.sum())] = -99
        i = int(np.argmax(pr))
        if pr[i] < seuil:
            break
        b, a = signal.iirnotch(f[i], q, SR)
        x = signal.lfilter(b, a, x).astype("float32")
    return x


def glisse(x, demi=-1.5, dur=0.4):
    """Glissando d'échantillonneur : la prise est lue de plus en plus lentement (`demi` demi-tons atteints au bout de
    `dur` s). Une résonance qui glisse s'étale sur plusieurs dizaines de Hz : la raie tonale devient un grondement."""
    n = len(x)
    t = np.arange(n) / SR
    rate = 2 ** ((demi * np.minimum(t / dur, 1.0)) / 12)
    pos = np.cumsum(rate) - rate[0]
    keep = pos < n - 1
    return np.interp(pos[keep], np.arange(n), x).astype("float32")


def ecrase(x, tau=0.08, t0=0.012):
    """Écrase la résonance : le transitoire (les `t0` premières secondes) reste intact, ce qui sonne ensuite décroît
    en exponentielle de constante `tau` (un rempart de pierre étouffe l'acier)."""
    t = np.arange(len(x)) / SR
    return (x * np.exp(-np.maximum(t - t0, 0.0) / tau)).astype("float32")


def tail(x, dur, fout=0.05):
    """Garde les `dur` premières secondes d'une matière (puis fondu)."""
    return fade(x[: int(dur * SR)], 0.002, fout)


# --- Les matières de Brèche (toutes des prises réelles) ----------------------------------------------------------

def dalle(st=-4.0, dur=0.3, v=0):
    """Dalle de béton qui tombe : le transitoire sec de la pierre (marteau lâché sur du béton), transposé vers le grave."""
    x = part(bsb("impacts-hits/hammer-drop-concrete"), 0.0, dur * 2 ** (st / 12), 0.0005, 0.12)
    return norm(pitch(x, st), -3)


def roc(st=-7.0, dur=0.3):
    """Roc qui se fend : un os qui craque, transposé et assourdi, devient un craquement de roche."""
    x = at_peak(bsb("horror-suspense/bone-crack"), 0.002)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.0005, 0.1)
    return norm(lp(pitch(x, st), 3800), -3)


def eclat(st=-7.0, dur=0.4):
    """Éclat de roche : un pétard et sa détonation sèche transposés vers le grave (la pierre qui éclate)."""
    x = at_peak(bsb("booms-explosions/explosion-close"), 0.002)
    return norm(hp(pitch(x, st), 90), -3)[: int(dur * SR)]


def eboulis(src, start, dur, st=-12.0, lo=250.0, hi=5200.0):
    """Éboulis et gravier : de petits objets qui tombent (pièces, dés, maïs qui éclate), transposés très bas."""
    key = {"pieces": "money-coins/coins-falling", "des": "sports-games/dice-roll-on-table",
           "mais": "pops/popcorn-popping", "ardoise": "doors-household/cupboard-open-close"}[src]
    x = part(bsb(key), start, dur * 2 ** (st / 12), 0.003, 0.2)
    return plafond(level(lp(hp(pitch(x, st), lo), hi)))


def coulisse(start, dur, st=-3.0, rise=None):
    """Dalle qui coulisse et racle : une pierre tombale qu'on fait glisser (le mur qui se dresse)."""
    x = part(bsb("horror-suspense/tombstone-slide-open"), start, dur * 2 ** (st / 12), 0.01, dur * 0.3)
    x = hp(pitch(x, st), 70)
    return plafond(level(x if rise is None else env(x, rise, 1.5, 1.2)))


def grince(start, dur, st=-6.0):
    """Pierre qui grince sous tension : un lourd battant qui crie, transposé (la pierre qui travaille)."""
    x = part(bsb("horror-suspense/creepy-door-creak"), start, dur * 2 ** (st / 12), 0.02, dur * 0.3)
    return plafond(level(detonner(glisse(lp(hp(pitch(x, st), 120), 3000), -3.0, 0.4), 12.0, 10)))


def racle(start=0.0, dur=0.4, st=-10.0):
    """Racloir sur la pierre : une lame frottée sur une pierre à aiguiser, transposée en raclement de roc."""
    x = part(bsb("guns-weapons/knife-sharpen-scrape"), start, dur * 2 ** (st / 12), 0.01, dur * 0.4)
    return plafond(level(lp(hp(pitch(x, st), 150), 4200)))


def fer(v, st=-8.0, dur=0.7):
    """Acier lourd frappé : une barre de fer qui tombe, transposée en gros bouclier d'acier."""
    x = at_peak(bsb("impacts-hits/iron-bar-drop-clang"), 0.002)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.0005, 0.25)
    return norm(ecrase(detonner(glisse(lp(pitch(x, st), 6500), -2.5, 0.5), 12.0, 8), 0.09), -3)


def plaque(st=-7.0, dur=0.8):
    """Plaque de métal : un couvercle métallique frappé, transposé (la tôle épaisse qui sonne sourd)."""
    x = at_peak(bsb("doors-household/metal-trash-can-lid"), 0.002)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.0005, 0.3)
    return norm(ecrase(detonner(glisse(lp(hp(pitch(x, st), 90), 6000), -2.0, 0.5), 12.0, 8), 0.14), -3)


def grille(st=-5.0, dur=1.0, start=1.0):
    """Grille de métal qui claque : le rebond lourd d'une porte de fer (les remparts qui s'entrechoquent)."""
    x = part(bsb("impacts-hits/metal-gate-slam"), start, dur * 2 ** (st / 12), 0.0005, 0.3)
    return norm(ecrase(detonner(glisse(lp(hp(pitch(x, st), 80), 6000), -2.0, 0.6), 12.0, 8), 0.2), -3)


def bourdon(st=-9.0, dur=0.9, source="poele"):
    """Bourdon d'acier résonant : une poêle qui sonne, un gong ou une cloche d'église transposés très bas. Toujours
    mixé bas : c'est la résonance du rempart, pas une note."""
    if source == "poele":
        x = part(bsb("cartoon-funny/frying-pan-bonk"), 0.0, dur * 2 ** (st / 12), 0.002, 0.4)
    elif source == "gong":
        x = part(bsb("impacts-hits/gong-strike"), 0.0, dur * 2 ** (st / 12), 0.002, 0.4)
    elif source == "gros":
        x = part(bsb("impacts-hits/big-gong-hit"), 0.0, dur * 2 ** (st / 12), 0.002, 0.4)
    else:
        x = at_peak(part(bsb("horror-suspense/church-bell-ringing"), 0.75, dur * 2 ** (st / 12) + 0.2), 0.01)[: int(dur * 2 ** (st / 12) * SR)]
    return level(fade(detonner(glisse(lp(pitch(x, st), 1800), -3.0, dur), 12.0, 10), 0.002, dur * 0.5))


def corps(st=-5.0, dur=0.4, source="chute"):
    """Corps sourd : la masse qui tombe (corps lâché sur le sol), un tom grave ou un battement de cœur lent."""
    if source == "chute":
        x = at_peak(bsb("impacts-hits/body-drop-on-floor"), 0.004)
    elif source == "tom":
        x = bsb("impacts-hits/deep-tom-drum-hit")
    elif source == "coeur":
        x = at_peak(part(bsb("horror-suspense/heartbeat-slow"), 0.1, 0.5), 0.004)
    else:
        x = at_peak(bsb("impacts-hits/door-slam"), 0.004)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.002, dur * 0.5)
    return norm(lp(hp(pitch(x, st), 75), 450), -3)


def pas(st=-6.0):
    """Pas lourd : un corps lâché sur le sol, transposé (le poids d'une impératrice en armure)."""
    x = at_peak(bsb("cartoon-funny/body-fall-thud"), 0.004)
    return norm(lp(hp(pitch(part(x, 0.0, 0.3 * 2 ** (st / 12), 0.002, 0.12), st), 85), 900), -3)


def tonnerre(v=0, dur=1.2):
    """Tonnerre : le grondement de terre (éboulement, onde de la Faille)."""
    x = at_peak(part(bsb("booms-explosions/thunder-crack-boom"), [1.35, 2.35][v % 2], dur + 0.4), 0.02)[: int(dur * SR)]
    return level(fade(hp(x, 60), 0.003, dur * 0.5))


def grondement(src, start, dur, st=-3.0, rise=None):
    """Grondement de terre : tonnerre roulant ou lointain, transposé vers le grave, qui enfle puis retombe."""
    key = {"roulant": "nature-weather/rolling-thunder", "lointain": "nature-weather/distant-thunder-rumble",
           "sourd": "booms-explosions/thunder-rumble"}[src]
    x = part(bsb(key), start, dur * 2 ** (st / 12), 0.01, dur * 0.3)
    x = hp(pitch(x, st), 55)
    return plafond(level(x if rise is None else env(x, rise, 1.5, 1.2)))


def souffle_lourd(src, st=-4.0, dur=0.4, rise=0.1, start=0.0):
    """Souffle lourd d'une masse qui fend l'air : un tube de métal, une corde, une aile ou une lame qui sifflent,
    transposés vers le grave, enfle puis retombe."""
    key = {"tube": "whooshes-transitions/metal-tube-whoosh-deep", "corde": "whooshes-transitions/rope-whoosh-long",
           "aile": "whooshes-transitions/wings-flap-whoosh", "lame": "whooshes-transitions/sword-swish-through-air",
           "tour": "whooshes-transitions/spinning-fly-by-whoosh", "fouet": "whooshes-transitions/whip-whoosh-snap"}[src]
    x = part(bsb(key), start, dur * 2 ** (st / 12), 0.004, 0.01)
    return plafond(level(env(lp(hp(pitch(x, st), 110), 6500), rise)))


def vent(start, dur, st=-5.0, rise=0.3, lo=120.0, hi=3000.0, retourne=False):
    """Vent caverneux : le vent d'une cheminée ou la bourrasque, transposé ; retourné, c'est l'aspiration du vide."""
    x = part(bsb("horror-suspense/howling-wind-chimney"), start, dur * 2 ** (st / 12), 0.004, 0.01)
    x = lp(hp(pitch(x, st), lo), hi)
    x = rev(x) if retourne else x
    return plafond(level(env(x, rise, 1.4, 1.2)))


def aspire(dur, st=-3.0, start=0.5):
    """Aspiration de la Faille : un grondement de tonnerre lointain joué à l'envers (il enfle jusqu'au coup)."""
    x = part(bsb("nature-weather/distant-thunder-rumble"), start, dur * 2 ** (st / 12), 0.0, 0.01)
    return level(fade(rev(hp(pitch(x, st), 60)), dur * 0.6, 0.004))


def murmure(start, dur, st=-7.0, rise=None):
    """Chuchotement très bas et lointain : la voix du vide, transposée, assourdie, toujours très basse au mixage."""
    x = part(bsb("horror-suspense/creepy-whisper"), start, dur * 2 ** (st / 12), 0.03, dur * 0.4)
    x = lp(hp(pitch(x, st), 160), 2600)
    return plafond(level(x if rise is None else env(x, rise)))


def gemit(start, dur, st=-9.0, rise=None):
    """Gémissement caverneux : une plainte de fantôme transposée très bas, qui se confond avec le vent du vide."""
    x = part(bsb("horror-suspense/ghost-wail"), start, dur * 2 ** (st / 12), 0.03, dur * 0.4)
    x = detonner(glisse(lp(hp(pitch(x, st), 90), 1500), -2.5, 0.6), 12.0, 10)
    return plafond(level(x if rise is None else env(x, rise, 1.5, 1.2)))


# --- Recettes ---------------------------------------------------------------------------------------------------
# Dosages en dB sur des matières ramenées au même niveau : level() pour ce qui dure, crête à -3 dB pour ce qui claque.

def breche_swing(v):
    """Un rempart lancé (coups 1 et 2) : une masse fend l'air (tube, corde, aile), léger bourdon d'acier. ~0,35 s."""
    src = ["tube", "corde", "aile", "tour"][v]
    air = souffle_lourd(src, [-5, -4, -6, -3][v], 0.34, [0.12, 0.1, 0.14, 0.11][v], [0.0, 0.0, 0.1, 0.55][v])
    bas = souffle_lourd("lame", [-9, -8, -10, -7][v], 0.34, 0.12, 0.0)
    bour = tail(bourdon([-12, -13, -11, -14][v], 0.5, ["poele", "gros", "poele", "gong"][v]), 0.34, 0.15)
    return fini(mix((gain(air, -3), 0.0), (gain(bas, -8), 0.0), (gain(bour, -13), 0.05)), -2.0, 0.1)[: int(0.36 * SR)]


def breche_impact(v):
    """Un rempart qui percute un ennemi : transitoire métal + pierre, corps sourd, grave court, queue résonante. ~0,5 s."""
    tic = dalle([-3, -5, -2, -4][v], 0.14)
    fer_ = fer(v, [-9, -11, -8, -10][v], 0.5)
    sec = tail(roc([-6, -7, -5, -8][v], 0.2), 0.16, 0.08)
    mass = corps([-6, -7, -5, -8][v], 0.4, ["chute", "tom", "porte", "chute"][v])
    queue = bourdon([-10, -12, -9, -11][v], 0.55, ["poele", "poele", "gros", "poele"][v])
    dry = mix((gain(tic, -2), 0.0), (gain(sec, -7), 0.0), (gain(fer_, -8), 0.002), (gain(mass, -6), 0.003),
              (gain(queue, -18), 0.01))
    return fini(court(dry, 0.1, 0.5), -1.5, 0.12)[: int(0.52 * SR)]


def breche_finisher(v):
    """Les deux remparts convergent et s'entrechoquent, la pierre jaillit du sol : fracas d'acier résonant, éruption de
    roche, grondement. ~1,0 s."""
    clash = mix((gain(fer(v, [-8, -10, -9][v], 0.9), -2), 0.0), (gain(plaque([-6, -8, -7][v], 0.9), -5), 0.022),
                (gain(grille([-4, -6, -5][v], 0.9, [1.0, 1.85, 1.0][v]), -9), 0.004))
    dry = mix((gain(clash, 0.0), 0.0),
              (gain(dalle([-5, -6, -4][v], 0.3), -4), 0.0),
              (gain(eclat([-7, -9, -8][v], 0.6), -6), 0.01),
              (gain(corps(-7, 0.5, ["chute", "tom", "porte"][v]), -6), 0.0),
              (gain(eboulis(["pieces", "des", "mais"][v], [0.0, 0.0, 0.1][v], 0.6, -13, 220, 5000), -10), 0.06),
              (gain(grondement(["roulant", "lointain", "sourd"][v], [1.2, 0.6, 3.0][v], 0.9, -3, 0.12), -11), 0.02),
              (gain(bourdon([-12, -14, -10][v], 0.9, ["poele", "gong", "gros"][v]), -18), 0.02))
    return fini(court(dry, 0.18, 0.9), -1.0, 0.18)[: int(1.05 * SR)]


def breche_thrust(v):
    """« Poussée des remparts » (coup chargé relâché) : la pierre racle, surgit en éventail, impact lourd. ~0,8 s."""
    ramp = mix((gain(coulisse([0.3, 1.4][v], 0.3, -4, 0.2), -6), 0.0),
               (gain(racle(0.0, 0.3, -9 - v), -12), 0.0),
               (gain(aspire(0.28, -3, [0.5, 1.5][v]), -14), 0.0))
    layers = [(ramp, 0.0),
              (gain(dalle(-5 - v, 0.3), -2), 0.28),
              (gain(fer(v, -10 - v, 0.6), -9), 0.282),
              (gain(corps(-7, 0.45, ["chute", "tom"][v]), -5), 0.285),
              (gain(eclat(-9 + v, 0.5), -7), 0.29),
              (gain(tail(roc(-6 - v, 0.2), 0.16, 0.08), -7), 0.285),
              (gain(grondement(["lointain", "roulant"][v], [2.0, 4.0][v], 0.45, -3), -13), 0.3)]
    for i in range(4):
        layers.append((gain(eboulis(["pieces", "des"][v], 0.0, 0.3, -11 - i, 220, 5000), -9 - i * 0.8), 0.3 + i * 0.045))
    return fini(court(mix(*layers), 0.12, 0.6), -1.0, 0.14)[: int(0.82 * SR)]


def breche_charge(_v):
    """Pleine charge atteinte : la pierre grince sous tension, résonance d'acier qui monte. ~0,6 s."""
    g = grince(0.35, 0.5, -6)
    return fini(mix((gain(env(g, 0.3, 1.5, 1.0), -2), 0.0),
                    (gain(env(coulisse(0.4, 0.5, -5), 0.3, 1.5, 1.0), -9), 0.0),
                    (gain(env(bourdon(-9, 0.5, "poele"), 0.2, 1.5, 1.4), -10), 0.04),
                    (gain(tail(roc(-7, 0.2), 0.16, 0.06), -10), 0.4)), -2.0, 0.12)[: int(0.62 * SR)]


def breche_garde(v):
    """Garde posée : des dalles se dressent devant elle, choc sourd d'un mur. ~0,7 s."""
    dry = mix((gain(env(coulisse([0.5, 2.2][v], 0.35, -4 - v, 0.25), 0.25, 1.4, 1.2), -4), 0.0),
              (gain(dalle(-6 - v, 0.3), -3), 0.22),
              (gain(corps(-8, 0.45, ["porte", "chute"][v]), -3), 0.22),
              (gain(eclat(-10, 0.4), -9), 0.225),
              (gain(plaque(-9 - v, 0.6), -11), 0.225),
              (gain(eboulis("des", 0.0, 0.3, -12, 250, 4500), -13), 0.26),
              (gain(bourdon(-11 - v, 0.6, "gros"), -18), 0.23))
    return fini(court(dry, 0.14, 0.7), -1.5, 0.15)[: int(0.72 * SR)]


def breche_parade(v):
    """Un coup encaissé en garde : choc sur pierre et acier, court et sec. ~0,35 s."""
    dry = mix((gain(dalle([-2, -4][v], 0.12), -2), 0.0),
              (gain(fer(v, [-6, -8][v], 0.3), -7), 0.001),
              (gain(tail(roc(-5 - v, 0.15), 0.12, 0.06), -8), 0.0),
              (gain(corps(-6, 0.25, ["chute", "porte"][v]), -9), 0.002))
    return fini(court(dry, 0.08, 0.4), -1.5, 0.1)[: int(0.36 * SR)]


def breche_lance(v):
    """Compétence, les deux remparts lancés ensemble : double souffle lourd + vide de la Faille. ~0,7 s."""
    a = souffle_lourd(["tube", "corde"][v], [-6, -5][v], 0.4, 0.12, 0.0)
    b = souffle_lourd(["aile", "tour"][v], [-5, -4][v], 0.4, 0.12, [0.1, 0.5][v])
    vide = vent([0.8, 2.5][v], 0.6, -5, 0.35, 120, 2600, retourne=True)
    return fini(mix((gain(a, -3), 0.0), (gain(b, -4), 0.07),
                    (gain(vide, -8), 0.0),
                    (gain(aspire(0.4, -3, [0.5, 1.2][v]), -13), 0.05),
                    (gain(murmure([1.2, 3.1][v], 0.6, -7, 0.3), -18), 0.1),
                    (gain(bourdon(-12, 0.5, "poele"), -20), 0.12)), -2.0, 0.2)[: int(0.72 * SR)]


def breche_dash(v):
    """Le Bélier (dash qui charge à travers les ennemis) : course lourde, gravier, souffle. ~0,45 s."""
    layers = [(gain(souffle_lourd(["tube", "tour"][v], [-6, -5][v], 0.45, 0.2, [0.0, 0.7][v]), -3), 0.0),
              (gain(eboulis(["pieces", "des"][v], 0.0, 0.45, -12 - v, 200, 5200), -9), 0.0)]
    for i, t in enumerate([0.0, 0.17, 0.32]):
        layers.append((gain(pas(-6 - i - v), -4 - i * 1.0), t))
    return fini(mix(*layers), -2.0, 0.12)[: int(0.47 * SR)]


def breche_plunge(v):
    """Chute du rempart (attaque sautée) et onde de l'attaque en dash : impact massif au sol, roche qui éclate et se
    soulève, grondement. ~1,1 s."""
    dry = mix((gain(dalle([-6, -8][v], 0.35), -2), 0.0),
              (gain(eclat([-9, -11][v], 0.7), -4), 0.0),
              (gain(corps(-9, 0.6, ["chute", "porte"][v]), -4), 0.0),
              (gain(fer(v, [-10, -12][v], 0.9), -9), 0.004),
              (gain(tonnerre(v, 1.0), -9), 0.01),
              (gain(eboulis(["pieces", "mais"][v], [0.0, 0.2][v], 0.9, -13, 220, 5000), -9), 0.06),
              (gain(coulisse([1.5, 2.9][v], 0.7, -6, 0.2), -13), 0.12),
              (gain(grondement(["lointain", "roulant"][v], [2.0, 3.5][v], 0.9, -4, 0.15), -11), 0.04),
              (gain(bourdon(-13, 1.0, ["gros", "gong"][v]), -19), 0.02))
    return fini(court(dry, 0.2, 0.9), -1.0, 0.2)[: int(1.12 * SR)]


def breche_ult_windup(_v):
    """Préparation de la Citadelle de Faille (0,5 s) : grondement qui monte, pierres qui se lèvent, aspiration du vide. ~0,9 s."""
    dry = mix((gain(grondement("roulant", 0.5, 0.9, -4, 0.7), -3), 0.0),
              (gain(aspire(0.85, -3, 0.2), -9), 0.0),
              (gain(vent(0.5, 0.8, -6, 0.6, 100, 2400, retourne=True), -7), 0.0),
              (gain(env(coulisse(1.0, 0.8, -5), 0.55, 1.3, 1.0), -9), 0.0),
              (gain(env(racle(0.0, 0.7, -9), 0.5, 1.4, 1.0), -14), 0.05),
              (gain(env(eboulis("des", 0.0, 0.7, -12, 250, 4500), 0.5, 1.5, 1.0), -13), 0.15),
              (gain(murmure(2.0, 0.8, -8, 0.5), -17), 0.05),
              (gain(env(bourdon(-12, 0.8, "poele"), 0.6, 1.5, 1.4), -19), 0.08))
    return fini(court(dry, 0.1, 0.7), -2.0, 0.05)[: int(0.92 * SR)]


def breche_ult_release(_v):
    """Déclenchement de la Citadelle : onde massive, fracas, éboulement, grondement long, queue. ~2,0 s."""
    clash = mix((gain(fer(0, -10, 1.2), -3), 0.0), (gain(plaque(-8, 1.2), -6), 0.02), (gain(grille(-6, 1.2), -9), 0.004))
    dry = mix((gain(dalle(-7, 0.4), -2), 0.0),
              (gain(clash, -3), 0.0),
              (gain(eclat(-10, 0.8), -3), 0.0),
              (gain(corps(-9, 0.7, "chute"), -3), 0.0),
              (gain(tonnerre(1, 1.8), -7), 0.0),
              (gain(eboulis("pieces", 0.0, 1.2, -14, 200, 5000), -8), 0.08),
              (gain(eboulis("mais", 0.2, 1.2, -9, 220, 4500), -11), 0.3),
              (gain(grondement("roulant", 2.5, 1.9, -5, 0.3), -9), 0.03),
              (gain(coulisse(1.8, 1.2, -7, 0.3), -14), 0.2),
              (gain(vent(0.5, 1.4, -6, 0.5, 100, 2400), -13), 0.2),
              (gain(bourdon(-14, 1.8, "gros"), -19), 0.02),
              (gain(gemit(1.5, 1.6, -9, 0.5), -17), 0.3),
              (gain(murmure(3.1, 1.4, -8), -20), 0.4))
    return fini(court(dry, 0.26, 1.3), -1.0, 0.4)[: int(2.05 * SR)]


RECIPES = {
    "breche_swing": (breche_swing, 4),
    "breche_impact": (breche_impact, 4),
    "breche_finisher": (breche_finisher, 3),
    "breche_thrust": (breche_thrust, 2),
    "breche_charge": (breche_charge, 1),
    "breche_garde": (breche_garde, 2),
    "breche_parade": (breche_parade, 2),
    "breche_lance": (breche_lance, 2),
    "breche_dash": (breche_dash, 2),
    "breche_plunge": (breche_plunge, 2),
    "breche_ult_windup": (breche_ult_windup, 1),
    "breche_ult_release": (breche_ult_release, 1),
}


def main():
    global _bsb_dir
    ap = argparse.ArgumentParser()
    ap.add_argument("--bsb", required=True, help="dossier `sounds/` du miroir BigSoundBank (github.com/mydevspace2/free-sfx-download)")
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=OUT, help="dossier de sortie (par défaut assets/audio/sfx)")
    args = ap.parse_args()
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

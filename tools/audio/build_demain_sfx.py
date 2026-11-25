"""Monte TOUS les sons d'attaque de Demain-9 à partir d'ENREGISTREMENTS RÉELS (2026-11-25).

Même règle que Sévère et Brèche — GDD feedback-et-juice R-A9, exigence de Juan David : « des sfx de qualité, type
réaliste, dark fantasy » (des sons de synthèse ont été refusés : « on dirait des sons pour des jeux en pixels »).
AUCUN son fabriqué : pas d'oscillateur, pas de bruit généré, pas de note accordée. Chaque couche est une prise de son
réelle, seulement découpée, transposée (comme un échantillonneur), filtrée, superposée, retournée, répétée en échos, et
placée dans la réverbération de cour du jeu.

Palette de Demain-9 (« Demain », voyageuse du temps, coups de pied vifs, éclats de temps, échos). Refaite le
2026-11-25 au soir sur le retour de Juan David (« des couinements de jouets » ; « l'idée était bien […] un jeu avec le
temps, les dashs, le retour ») : AUCUNE prise « jouet » ni « cartoon ». Le temps est au cœur de chaque son :
- l'IMPACT CORPOREL reste sec et vif (coups de poing transposés vers le grave, corps sourd), jamais de métal lourd ni
  de pierre (c'est ce qui la distingue de Brèche) ;
- les ANCIENS montages de Demain-9 (dash balayé et accroché, retour inversé ponctué d'un tic) servent de couche de
  fond au dash, au départ de la compétence, au retour et au départ de l'ultime (relus depuis l'historique git) ;
- le TEMPS MANIPULÉ sur la prise elle-même : bégaiement (une tranche rejouée), bande qui ralentit ou accélère,
  lecture à l'envers, frappe qui se répète en s'éloignant, tics d'horloge réels détimbrés.

Sources (les fichiers bruts ne vont pas dans le dépôt, seul le résultat monté est versionné) :
- BigSoundBank de Joseph Sardin, CC0 / domaine public (bigsoundbank.com) — prises de son réelles, WAV 48 kHz 24 bits,
  lues depuis le miroir github.com/mydevspace2/free-sfx-download (dossier `sounds/`, SOURCES.md liste chaque
  original). Seules des prises de Joseph Sardin sont utilisées (les sons synthétiques du pack « Sci-fi Sounds » de
  Kenney, présents dans le miroir, sont écartés volontairement).

    python3 tools/audio/build_demain_sfx.py --bsb /tmp/banques/bsb/sounds
    python3 tools/audio/build_demain_sfx.py --bsb … --only demain_swing,demain_impact
    python3 tools/audio/check_attack_sfx.py demain_       # contrôle au spectre (on ne peut pas écouter depuis le cloud)

Sortie : assets/audio/sfx/demain_*.wav (mono 48 kHz 16 bits). `demain_dash_1..3` et `demain_echo_1` gardent leur nom
(les anciens montages restent lisibles dans l'historique git, voir ANCIEN) ; les `demain_coup_*` ne sont pas touchés. Déterministe.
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




# --- Les matières de Demain-9 (toutes des prises réelles) -------------------------------------------------------
# 2026-11-25, retour de Juan David : « des couinements de jouets », « c'était pas mal ce qu'il y avait avant […] on
# ressentait qu'il y avait un jeu avec le temps, les dashs, le retour ». Les prises « jouet » et « cartoon » (jouets
# en caoutchouc, ressort de dessin animé, gifle, chute comique) sont retirées. Le temps redevient le cœur du son :
# - les ANCIENS montages de Demain-9 (avant la revue AAA) servent de couche : le dash (souffle balayé et accroc
#   numérique) et le retour (souffle inversé puis tic d'horloge), relus depuis l'historique git (ANCIEN) ;
# - le temps MANIPULÉ par traitement de la prise elle-même : bégaiement (une tranche rejouée, le temps qui accroche),
#   bande qui ralentit ou accélère (glissando d'échantillonneur), lecture à l'envers (retour), frappe qui se répète.

ANCIEN = "6e789d0"     # dernier commit où les anciens montages demain_dash_1..3 et demain_echo_1 existent
_ancien_cache = {}


def ancien(name):
    """Un ancien montage de Demain-9 (avant le 2026-11-25), relu depuis l'historique git : l'idée que Juan David a
    aimée (dash balayé et accroché, retour inversé ponctué d'un tic) reste la couche de fond des nouveaux sons."""
    if name not in _ancien_cache:
        import io, subprocess
        root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
        raw = subprocess.run(["git", "show", "%s:assets/audio/sfx/%s.wav" % (ANCIEN, name)], cwd=root,
                             check=True, capture_output=True).stdout
        data, sr = sf.read(io.BytesIO(raw), dtype="float32", always_2d=True)
        x = data.mean(axis=1)
        if sr != SR:
            x = signal.resample_poly(x, SR, sr).astype("float32")
        _ancien_cache[name] = x
    return _ancien_cache[name].copy()


def begaie(x, start, tranche=0.028, n=2, pas_db=-5.0, st=0.0):
    """Le temps qui accroche : la tranche [start, start + tranche] est rejouée `n` fois d'affilée (chaque reprise plus
    faible de `pas_db` dB et transposée de `st` demi-tons de plus), puis la prise reprend son cours. Fondus de 1,5 ms
    à chaque raccord (une coupe nette claquerait)."""
    a, b = int(start * SR), int((start + tranche) * SR)
    seg = x[a:b].copy()
    pieces = [fade(x[:b].copy(), 0.0, 0.0015)]
    for i in range(1, n + 1):
        r = pitch(seg, st * i) if st else seg.copy()
        pieces.append(gain(fade(r, 0.0015, 0.0015), pas_db * i))
    pieces.append(fade(x[b:].copy(), 0.0015, 0.0))
    return np.concatenate(pieces).astype("float32")


CLAQUES = ["body-punch", "quick-punch", "punch-impact-dry", "hard-punch-hit", "heavy-punch-impact", "face-punch"]
TICS_HORLOGE = [0.128, 1.163, 2.155, 3.156, 4.13]       # instants des tic de « clock-ticking-tension »
TICS_MINUTEUR = [0.049, 0.287, 0.528, 0.767, 1.008, 1.246, 1.486, 1.725]   # idem pour « bomb-timer-ticking »


def coup(k, st=-3.0, dur=0.3, haut=7000.0):
    """Coup de pied qui claque sur un corps : une frappe sèche (poing, tape) transposée vers le grave pour prendre la
    masse d'une jambe, assombrie ; le transitoire est recalé à 2 ms du début."""
    x = at_peak(bsb("impacts-hits/" + CLAQUES[k % len(CLAQUES)]), 0.002)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.0004, 0.12)
    return norm(lp(hp(pitch(x, st), 90), haut), -3)


def claque(st=-1.0, dur=0.12):
    """Le claquement sec de la semelle sur le corps : le haut du spectre d'un coup de poing rapide (pas de gifle)."""
    x = at_peak(bsb("impacts-hits/quick-punch"), 0.002)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.0004, 0.06)
    return norm(lp(hp(pitch(x, st), 900), 8000), -3)


def masse(src=0, st=-4.0, dur=0.35):
    """Corps sourd, très bas dans le mixage : un corps qui tombe ou un choc mat (la jambe derrière le coup)."""
    key = ["impacts-hits/body-drop-on-floor", "impacts-hits/heavy-body-hit", "impacts-hits/heavy-punch-impact",
           "impacts-hits/body-punch"][src % 4]
    x = at_peak(bsb(key), 0.004)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.002, dur * 0.5)
    return norm(detonner(lp(hp(pitch(x, st), 110), 900), 11.0, 6), -3)


SOUFFLES = {"air": "whooshes-transitions/air-swipe-whoosh", "lame": "whooshes-transitions/fast-whoosh-sword",
            "epee": "whooshes-transitions/sword-swish-through-air", "bambou": "whooshes-transitions/bamboo-swoosh-fast",
            "leger": "whooshes-transitions/bamboo-swoosh-light", "drap": "whooshes-transitions/soft-sheet-whoosh",
            "corde": "whooshes-transitions/rope-whoosh-short", "fouet": "whooshes-transitions/whip-whoosh-snap",
            "lent": "whooshes-transitions/slow-motion-whoosh", "baton": "whooshes-transitions/wooden-stick-whoosh"}


def souffle(src, st=3.0, dur=0.25, rise=0.07, start=0.0, lo=450.0, hi=9000.0):
    """Souffle court d'un pied qui fend l'air : une lame, un bambou ou un bâton qui sifflent, transposés, qui enflent
    vite puis retombent."""
    x = part(bsb(SOUFFLES[src]), start, dur * 2 ** (st / 12), 0.003, 0.01)
    return plafond(level(env(detonner(lp(hp(pitch(x, st), lo), hi), 11.0, 8), rise, 1.6, 1.5)))


def bande(x, demi, dur):
    """La bande qui ralentit (`demi` < 0, le temps se fige) ou qui accélère (`demi` > 0, le temps repart d'un coup) :
    glissando d'échantillonneur sur la prise."""
    return glisse(x, demi, dur)


def tic(i=0, st=-3.0, src="horloge", dur=0.14, haut=5000.0):
    """Un tic d'horloge réel (échappement), transposé et détimbré : un claquement sec, pas une note."""
    if src == "horloge":
        x = part(bsb("horror-suspense/clock-ticking-tension"), TICS_HORLOGE[i % 5] - 0.012, dur * 2 ** (st / 12), 0.001, 0.05)
    else:
        x = part(bsb("horror-suspense/bomb-timer-ticking"), TICS_MINUTEUR[i % 8] - 0.012, dur * 2 ** (st / 12), 0.001, 0.05)
        x = hp(x, 400)
    return norm(detonner(lp(hp(pitch(x, st), 300), haut), 10.0, 12), -3)


def cliquet(src="serrure", start=0.0, dur=0.12, st=-2.0):
    """Cliquet de mécanisme : un déclic de serrure ou d'agrafeuse, transposé."""
    key = {"serrure": "doors-household/door-lock-key", "agrafe": "typing-paper/office-stapler",
           "touche": "typing-paper/typewriter-key"}[src]
    x = part(bsb(key), start, dur * 2 ** (st / 12), 0.0005, 0.04)
    return norm(detonner(lp(hp(pitch(x, st), 250), 6000), 10.0, 10), -3)


def verre(src="eclat", st=-5.0, dur=0.5, start=0.0, retourne=False, haut=9000.0):
    """Verre fin qui éclate (ou qui se fige si on le ralentit) : un ornement ou un miroir qui se brisent, transposés
    vers le grave ; retourné, c'est le verre qui se recompose (retour dans le temps)."""
    key = {"eclat": "impacts-hits/glass-ornament-break", "miroir": "impacts-hits/mirror-smash",
           "brise": "impacts-hits/glass-shatter", "choc": "impacts-hits/glass-hit"}[src]
    x = part(bsb(key), start, dur * 2 ** (st / 12), 0.0005, dur * 0.4)
    x = detonner(lp(hp(pitch(x, st), 700), haut), 11.0, 10)
    x = rev(x) if retourne else x
    return plafond(level(fade(x, 0.0005 if not retourne else dur * 0.7, 0.004 if retourne else dur * 0.5)))


def aspire(dur=0.4, src="lent", st=-2.0, start=0.0):
    """Aspiration à l'envers (retour dans le temps) : un souffle lent ou un whoosh retournés, qui enflent jusqu'au coup."""
    key = {"lent": "whooshes-transitions/slow-motion-whoosh", "air": "whooshes-transitions/air-whoosh",
           "mega": "whooshes-transitions/mega-swoosh-reverse"}[src]
    x = part(bsb(key), start, dur * 2 ** (st / 12), 0.0, 0.01)
    x = rev(x) if src != "mega" else x
    return level(fade(lp(hp(pitch(x, st), 160), 7000), dur * 0.6, 0.004))


def coeur(st=-3.0, dur=0.4):
    """Battement de cœur lent transposé : le pouls du temps qui ralentit (très bas dans le mixage)."""
    x = at_peak(part(bsb("horror-suspense/heartbeat-slow"), 0.1, 0.6), 0.004)
    x = part(x, 0.0, dur * 2 ** (st / 12), 0.002, dur * 0.5)
    return norm(lp(hp(pitch(x, st), 90), 500), -3)


def echos(x, retards, dbs, filtres, st=0.0):
    """L'écho temporel : la MÊME prise répétée à `retards` s, de plus en plus faible (`dbs`), assombrie (`filtres`,
    passe-bas en Hz) et légèrement plus grave à chaque répétition, comme une frappe qui s'éloigne."""
    couches = [(x, 0.0)]
    for r, d, f, i in zip(retards, dbs, filtres, range(1, 9)):
        couches.append((gain(lp(pitch(x, st * i), f), d), r))
    return mix(*couches)


def frappe(k, st, v=0, lourd=False):
    """Un coup de pied complet : frappe sèche, claquement de semelle, corps sourd (plus présent si `lourd`)."""
    return mix((coup(k, st, 0.3 if lourd else 0.22), 0.0), (gain(claque(st + 2, 0.12), -7), 0.0),
               (gain(masse(v, st - 2, 0.4 if lourd else 0.3), -4 if lourd else -9), 0.003))


# --- Recettes ---------------------------------------------------------------------------------------------------
# Dosages en dB sur des matières ramenées au même niveau : level() pour ce qui dure, crête à -3 dB pour ce qui claque.

def demain_swing(v):
    """Un coup de pied qui part : souffle court, un tic au départ, et la fin du souffle qui accroche (bégaiement). ~0,3 s."""
    air = souffle(["lame", "epee", "bambou", "baton"][v], [2, 1, 3, 2][v], 0.2, [0.06, 0.07, 0.05, 0.07][v])
    bas = souffle(["drap", "air", "corde", "leger"][v], [1, 2, 1, 3][v], 0.2, 0.08, 0.0, 300, 6000)
    corps_ = mix((gain(air, -2), 0.0), (gain(bas, -8), 0.0))
    corps_ = begaie(corps_, [0.1, 0.11, 0.09, 0.1][v], 0.026, 2, -5.0, -0.7)
    t = tail(tic(v, -2 - v % 2), 0.08, 0.04)
    return fini(mix((corps_, 0.0), (gain(t, -16), 0.0)), -2.0, 0.06)[: int(0.3 * SR)]


def demain_impact(v):
    """Un coup de pied qui touche : frappe sèche (transitoire dans les premières ms), tic d'horloge collé au contact,
    puis la frappe qui bégaie deux fois, de plus en plus lointaine. ~0,4 s."""
    dry = mix((gain(frappe([0, 1, 3, 2][v], [-2, -3, -2, -4][v], v), -1), 0.0),
              (gain(tic(v, -1), -13), 0.0),
              (gain(tail(verre("choc", -4 - v, 0.2), 0.12, 0.06), -20), 0.008))
    rep = echos(dry, [0.055, 0.11], [-11, -17], [3800, 2400], -1.0)
    return fini(court(rep, 0.1, 0.4), -1.5, 0.1)[: int(0.4 * SR)]


def demain_finisher(v):
    """3e coup du combo : un coup de pied lourd, deux échos qui s'éloignent ponctués de tics, la bande qui
    ralentit sur la fin. ~0,85 s."""
    f = mix((frappe([4, 3, 5][v], [-5, -6, -4][v], v + 1, True), 0.0),
            (gain(tail(verre("eclat", -5 - v, 0.4, v * 0.15), 0.3, 0.15), -17), 0.01))
    dry = echos(f, [0.2, 0.38], [-8.5, -15], [4500, 2600], -1.5)
    dry = mix((dry[: int(0.36 * SR)], 0.0), (bande(dry[int(0.36 * SR):], -3.0, 0.4), 0.36))
    tics = mix((gain(tic(v, -4), -14), 0.215), (gain(tic(v + 1, -6), -18), 0.4))
    return fini(court(mix((dry, 0.0), (tics, 0.0)), 0.2, 0.9), -1.0, 0.2)[: int(0.85 * SR)]


def demain_dash(v):
    """Glissade dans le temps (idée des anciens sons) : l'ancien dash (souffle balayé, accroc numérique) en fond, un
    souffle réel qui accélère comme une bande lancée, et la queue qui accroche. ~0,35 s."""
    vieux = ancien("demain_dash_%d" % (v + 1))
    air = bande(souffle(["air", "lame", "bambou"][v], [-1, 0, 1][v], 0.3, 0.1, 0.0, 350, 7000), 3.0, 0.25)
    corps_ = mix((gain(vieux, -2), 0.0), (gain(air, -6), 0.0))
    corps_ = begaie(corps_, [0.15, 0.16, 0.14][v], 0.022, 2, -6.0, 0.5)
    return fini(corps_, -2.0, 0.08)[: int(0.36 * SR)]


def demain_saut(v):
    """Départ de la compétence (saut dans le temps) : un tic, l'ancien dash, un souffle qui accélère d'un coup comme
    une bande lancée, et l'accroc qui bégaie avant de disparaître. ~0,45 s."""
    vieux = ancien("demain_dash_%d" % (v + 2))
    air = bande(souffle(["lame", "air"][v], -2, 0.35, 0.08, 0.0, 300, 7000), 5.0, 0.3)
    corps_ = mix((gain(tic(v + 2, -2), -6), 0.0), (gain(vieux, -1), 0.01), (gain(air, -5), 0.0),
                 (gain(tail(verre("eclat", -6, 0.3, 0.1 * v), 0.2, 0.1), -18), 0.02))
    corps_ = begaie(corps_, 0.17, 0.024, 3, -4.5, 0.6)
    return fini(court(corps_, 0.12, 0.5), -2.0, 0.1)[: int(0.48 * SR)]


def demain_retour(v):
    """Retour à l'ancre (le temps se replie, idée de l'ancien son) : souffle inversé qui enfle, verre qui se
    recompose, puis un tic et son écho. v=0 reprend l'ancien montage tel quel ; v=1 le refait en prises réelles.
    ~0,8 à 1,2 s."""
    if v == 0:
        return fini(ancien("demain_echo_1"), -2.0, 0.25)[: int(1.25 * SR)]
    asp = mix((gain(aspire(0.45, "lent", -2, 0.0), -3), 0.0),
              (gain(verre("eclat", -4, 0.45, 0.0, True), -10), 0.0),
              (gain(ancien("demain_echo_1")[: int(0.55 * SR)], -9), 0.0))
    tics = mix((gain(tic(1, -2), -2), 0.45), (gain(tic(1, -4), -12), 0.62), (gain(tic(1, -6), -19), 0.79))
    return fini(court(mix((asp, 0.0), (tics, 0.0)), 0.22, 0.8), -1.5, 0.2)[: int(0.95 * SR)]


def demain_thrust(v):
    """Coup chargé relâché : un coup de pied tendu, puissant (le transitoire part tout de suite), deux échos de plus
    en plus graves, puis le souffle de la jambe. ~0,6 s."""
    f = mix((frappe([4, 3][v], [-4, -5][v], v + 1, True), 0.0),
            (gain(tail(verre("eclat", -6, 0.3, 0.1 * v), 0.2, 0.1), -19), 0.01))
    suite = gain(env(souffle(["lame", "bambou"][v], 0, 0.3, 0.05, 0.0, 400, 6500), 0.05, 1.5, 1.5), -11)
    corps_ = mix((f, 0.0), (suite, 0.02), (gain(lp(pitch(f, -1.5), 3500), -10), 0.24),
                 (gain(lp(pitch(f, -3.0), 2300), -16), 0.42), (gain(tic(v, -4), -15), 0.24))
    return fini(court(corps_, 0.14, 0.6), -1.0, 0.14)[: int(0.62 * SR)]


def demain_plunge(v):
    """Piqué : le pied frappe le sol, impact vif, des éclats de verre figés (bande ralentie) qui retombent, deux tics.
    ~0,8 s."""
    sol = frappe([5, 4][v], [-6, -7][v], v, True)
    verres = mix((gain(bande(verre("eclat", [-4, -6][v], 0.7, 0.0), -4.0, 0.6), -9), 0.012),
                 (gain(verre("brise", [-5, -7][v], 0.7, 0.05 + 0.1 * v), -15), 0.03))
    temps = mix((gain(tic(v, -5), -14), 0.3), (gain(tic(v + 2, -7), -18), 0.5))
    elan = gain(env(souffle("fouet", 1, 0.2, 0.04, [0.0, 0.2][v], 400, 8000), 0.04, 1.5, 1.5), -13)
    return fini(court(mix((detonner(sol, 11.0, 6), 0.0), (verres, 0.0), (temps, 0.0), (elan, 0.0)), 0.2, 0.8),
                -1.0, 0.2)[: int(0.85 * SR)]


def demain_charge(_v):
    """Pleine charge atteinte : on remonte le mécanisme, tics de minuteur de plus en plus rapides et de plus en plus
    aigus, souffle qui enfle, déclic final. ~0,5 s."""
    t, ecart, clics = 0.0, 0.11, []
    for i in range(6):
        clics.append((gain(tic(i, -4 + 0.6 * i, "minuteur", 0.08), -9 + i), t))
        t += ecart
        ecart *= 0.78
    final = mix((gain(cliquet("serrure", 0.0, 0.1, -2), -2), 0.0), (gain(tic(2, -3), -6), 0.0))
    monte = gain(env(aspire(0.45, "air", -1, 0.3), 0.4, 1.8, 1.0), -12)
    return fini(mix(*clics, (gain(final, 0.0), t + 0.02), (monte, 0.0)), -2.0, 0.12)[: int(0.58 * SR)]


def demain_echo(v):
    """Écho du coup chargé (la frappe revient du passé) : aspiration à l'envers, puis la frappe qui se répète en
    s'éloignant, un tic sur chaque reprise. ~0,7 s."""
    asp = mix((gain(aspire(0.4, ["lent", "air", "mega"][v], -2, [0.0, 0.5, 0.0][v]), -4), 0.0),
              (gain(verre("eclat", -3 - v, 0.4, 0.0, True), -11), 0.0))
    f = mix((gain(frappe([1, 3, 0][v], -3, v), -2), 0.0), (gain(tic(v, -2), -6), 0.0))
    rep = echos(f, [0.1, 0.19], [-6, -12], [4800, 3000], -1.0)
    return fini(court(mix((detonner(asp, 10.0, 10), 0.0), (rep, 0.4)), 0.2, 0.7), -1.5, 0.2)[: int(0.78 * SR)]


def demain_ult_windup(_v):
    """Préparation de l'ultime : le temps ralentit — tics de plus en plus lents et graves, souffle sur une bande qui
    ralentit, verre qui se recompose, pouls. ~0,9 s."""
    ticks = []
    for i, (t, st, db) in enumerate([(0.0, -1, -5), (0.15, -3, -4), (0.32, -5, -3), (0.55, -7, -2), (0.84, -9, 0)]):
        ticks.append((gain(tic(i, st), db - 2), t))
    asp = mix((gain(env(aspire(0.9, "lent", -3, 0.0), 0.6, 1.5, 1.2), -5), 0.0),
              (gain(bande(souffle("drap", 0, 0.9, 0.3, 0.0, 300, 6000), -6.0, 0.8), -10), 0.0))
    pouls = mix((gain(coeur(-4, 0.4), -9), 0.1), (gain(coeur(-6, 0.5), -8), 0.5))
    return fini(court(mix(*ticks, (asp, 0.0), (pouls, 0.0),
                          (gain(env(verre("eclat", -8, 0.7, 0.0, True), 0.6, 1.5, 1.2), -13), 0.1)), 0.14, 0.7),
                -2.0, 0.06)[: int(0.92 * SR)]


def demain_ult_release(_v):
    """Déclenchement de l'ultime : le temps repart d'un coup (ancien dash, bande qui accélère), une salve de coups de
    pied, ses échos qui s'éloignent, un verre qui éclate, des tics. ~1,6 s."""
    salve = []
    for i, (t, k, st, db) in enumerate([(0.0, 4, -6, 0), (0.07, 1, -3, -2), (0.15, 3, -4, -1), (0.22, 2, -3, -2),
                                        (0.30, 0, -5, -1), (0.39, 5, -6, 0)]):
        salve.append((gain(frappe(k, st, i), db), t))
    rep = echos(mix(*salve), [0.45, 0.85, 1.2], [-7, -12, -17], [4500, 3000, 2000], -1.0)
    verre_ = mix((gain(verre("brise", -5, 1.1, 0.0), -7), 0.3),
                 (gain(verre("miroir", -4, 1.0, 0.0), -9), 0.4))
    tics = mix((gain(tic(0, -4), -13), 0.5), (gain(tic(1, -5), -16), 0.9), (gain(tic(2, -7), -19), 1.25))
    depart = mix((gain(ancien("demain_dash_1"), -4), 0.0),
                 (gain(bande(souffle("lame", -2, 0.35, 0.1, 0.0, 350, 7000), 5.0, 0.3), -7), 0.0))
    return fini(court(mix((rep, 0.0), (verre_, 0.0), (tics, 0.0), (depart, 0.0), (gain(masse(1, -8, 0.8), -3), 0.0)),
                      0.26, 1.3), -1.0, 0.4, -11.0)[: int(1.65 * SR)]


RECIPES = {
    "demain_swing": (demain_swing, 4),
    "demain_impact": (demain_impact, 4),
    "demain_finisher": (demain_finisher, 3),
    "demain_dash": (demain_dash, 3),
    "demain_saut": (demain_saut, 2),
    "demain_retour": (demain_retour, 2),
    "demain_thrust": (demain_thrust, 2),
    "demain_plunge": (demain_plunge, 2),
    "demain_charge": (demain_charge, 1),
    "demain_echo": (demain_echo, 3),
    "demain_ult_windup": (demain_ult_windup, 1),
    "demain_ult_release": (demain_ult_release, 1),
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

"""Monte TOUS les sons de Sévère à partir de PRISES DE SON RÉELLES DE FEU (2026-11-25, 4e version).

Historique : 1re version (feu de forge en synthèse) « ne correspond pas trop au personnage » ; 2e (cloches de verre
et flamme accordée, en synthèse) « on dirait des sons pour des jeux en pixels » ; 3e (prises réelles, mais verre
brisé, gong, tonnerre et tissu y tenaient autant de place que le feu) « ça ne fait pas assez feu, on est à côté de la
plaque ». Cette version : **le feu d'abord**. Chaque son de Sévère est d'abord une boule de feu qui passe, une flamme
qui éclate, une déflagration ou un brasier qui ronfle ; le côté sombre n'est plus qu'un fond grave sur les gros
sorts, et le velours de la robe ne s'entend que sur ses déplacements.

Règle (GDD feedback-et-juice.md R-A9) : aucun son fabriqué. Chaque couche est un enregistrement réel, seulement
découpé, transposé (comme un échantillonneur), filtré, superposé et placé dans la réverbération de cour du jeu.

Sources : tools/audio/severe_sources.json (prises Freesound et BigSoundBank, CC0 sauf « Fireball » de qubodup en
CC BY 4.0), téléchargées par tools/audio/fetch_severe_sources.py ; velours et drapeau : « Oculus Audio Pack 01 »
(CC BY 4.0). Les fichiers bruts ne vont pas dans le dépôt, seul le résultat monté est versionné.

    python3 tools/audio/fetch_severe_sources.py ~/banques/severe
    python3 tools/audio/build_severe_sfx.py --sources ~/banques/severe --bank ~/banques/oculus-wav.zip
    python3 tools/audio/build_severe_sfx.py --sources … --bank … --only severe_swing,severe_impact

Sortie : assets/audio/sfx/severe_*.wav (mono 48 kHz 16 bits), mêmes noms qu'avant. Déterministe.
Dépendances : numpy, scipy, soundfile.
"""
import argparse, glob, io, os, sys, zipfile
import numpy as np
import soundfile as sf
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sfx import SR, OUT, fade, gain, norm, hp, lp, pitch, rev, mix, court, finish, at_peak  # noqa: E402
import build_attack_sfx as ba  # noqa: E402  (lecture de la banque Oculus)
from build_attack_sfx import bank  # noqa: E402

_src_dir = ""
_src_cache = {}


def feu(key):
    """Une prise de severe_sources.json (par sa clé), en mono 48 kHz."""
    if key not in _src_cache:
        path = glob.glob(os.path.join(_src_dir, key + ".*"))
        if not path:
            sys.exit("source manquante : %s (lancer tools/audio/fetch_severe_sources.py)" % key)
        data, sr = sf.read(path[0], dtype="float32", always_2d=True)
        x = data.mean(axis=1)
        if sr != SR:
            x = signal.resample_poly(x, SR, sr).astype("float32")
        _src_cache[key] = x
    return _src_cache[key].copy()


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



# --- Les matières de Sévère : du feu enregistré --------------------------------------------------------------------

def presence(x, hz=1800.0, db=6.0):
    """Remonte le haut du spectre (étagère) : une flamme enregistrée de près est sourde, son grésillement se perd."""
    return (x + (10 ** (db / 20) - 1) * hp(x, hz, 2)).astype("float32")


def suivre(texture, corps, lissage=0.012):
    """Donne à `texture` l'enveloppe de `corps` (suiveur d'enveloppe) : le grésillement épouse le passage de la flamme."""
    n = max(1, int(lissage * SR))
    e = np.sqrt(np.convolve(corps.astype("float64") ** 2, np.ones(n) / n, "same"))
    e = (e / (e.max() + 1e-12)).astype("float32")
    t = np.resize(texture, len(corps))
    return t * e


def gresille(corps, graine, lo=1500.0):
    """Grésillement de flamme (grand feu enregistré, son aigu seulement) calé sur l'enveloppe de `corps`."""
    src = feu("grand_feu")
    start = graine % max(0.01, len(src) / SR - len(corps) / SR)
    a = int(start * SR)
    return level(suivre(hp(src[a:a + len(corps)], lo, 4), corps))


def caler(x, pic, dur):
    """Place le point le plus fort à `pic` s et coupe à `dur` s (un coup doit sonner tout de suite)."""
    return fade(at_peak(x, pic)[: int(dur * SR)], 0.002, min(0.12, dur * 0.4))


# Boules de feu qui passent : (clé, début, durée de l'extrait) autour du moment où la flamme frôle le micro.
PASSES = [("julianmateo_woosh", 1.58, 0.55), ("flame_whoosh", 0.08, 0.5), ("jm_fireball", 0.28, 0.6),
          ("flame_pass", 0.0, 0.5), ("fire_magic", 0.0, 0.45)]


def passe(v, st=0.0, pic=0.07, dur=0.3):
    """Une boule de feu qui passe : la flamme fend l'air en ronflant."""
    key, start, length = PASSES[v % len(PASSES)]
    x = pitch(part(feu(key), start, length * 2 ** (st / 12), 0.01, 0.08), st)
    corps = level(env(presence(caler(hp(x, 210, 4), pic, dur), 1800, 7), pic, 1.5, 1.4))
    return level(mix((corps, 0.0), (gain(gresille(corps, 0.7 + 1.3 * v + 0.2 * st), -5), 0.0)))


# Flammes qui éclatent contre la cible : (clé, début, durée).
ECLATS = [("flame_burst", 0.0, 0.5), ("burst_flash", 0.0, 0.45), ("near_impact", 0.0, 0.55),
          ("fireball", 0.0, 0.55), ("fire_magic", 0.0, 0.5), ("embrasement", 0.12, 0.5)]


def eclate(v, st=0.0, dur=0.32):
    """La flamme éclate : bouffée de feu courte, attaque nette."""
    key, start, length = ECLATS[v % len(ECLATS)]
    x = pitch(part(feu(key), start, length * 2 ** (st / 12), 0.001, 0.1), st)
    x = caler(hp(x, 130, 4), 0.004, dur)
    clair = hp(x, 3000, 2)
    if np.sqrt((clair ** 2).mean()) > 0.25 * np.sqrt((x ** 2).mean()):  # prise déjà brillante : pas de présence
        corps = norm(x, -3)
    else:
        corps = norm(presence(x, 2000, 6), -3)
    return norm(mix((corps, 0.0), (gain(norm(gresille(corps, 2.1 + 0.9 * v), -3), -10), 0.0)), -3)


# Déflagrations : (clé, début, durée).
DEFLAGRATIONS = [("explosion_souffle", 0.0, 2.3), ("explosion_ardente", 0.05, 2.1), ("explosion_feu", 0.0, 2.2),
                 ("flame_burst", 0.0, 2.5)]


def deflagration(v, st=0.0, dur=1.2):
    """Une boule de feu qui explose : souffle, flamme, retombée."""
    key, start, length = DEFLAGRATIONS[v % len(DEFLAGRATIONS)]
    x = pitch(part(feu(key), start, length * 2 ** (st / 12), 0.002, 0.3), st)
    x = at_peak(hp(x, 70, 4), 0.012)[: int(dur * SR)]
    return level(presence(fade(x, 0.002, dur * 0.5), 1800, 4))


def ronfle(key, start, dur, rise=0.08, st=0.0):
    """Un brasier qui ronfle (souffle de lance-flammes, grand feu) : il enfle puis retombe."""
    src = feu(key)
    start = start % max(0.01, len(src) / SR - dur * 2 ** (st / 12))  # comme crepite : `start` sert de graine
    x = pitch(part(src, start, dur * 2 ** (st / 12), 0.01, 0.01), st)
    return plafond(level(env(hp(x, 120, 4), rise)))


def embrase(st=0.0, dur=0.6):
    """Embrasement : du gaz qui prend feu d'un coup (« woumf »)."""
    x = pitch(part(feu("embrasement"), 0.0, (dur + 0.1) * 2 ** (st / 12), 0.003, 0.15), st)
    return level(caler(hp(x, 90, 4), 0.03, dur))


def crepite(start, dur, vif=False, lo=700.0):
    """Braises qui crépitent après le feu."""
    src = feu("crepitement_vif" if vif else "crepitement")
    start = start % max(0.01, len(src) / SR - dur)  # `start` sert de graine : il retombe toujours dans la prise
    x = part(src, start, dur, 0.02, dur * 0.5)
    return norm(hp(x, lo), -3)


def torche(st=0.0, dur=0.6):
    """Une torche qu'on allume : la flamme prend."""
    x = pitch(part(feu("torche"), 0.1, (dur + 0.05) * 2 ** (st / 12), 0.005, 0.15), st)
    corps = level(presence(fade(hp(x[: int(dur * SR)], 150, 4), 0.005, dur * 0.4), 1800, 6))
    return level(mix((corps, 0.0), (gain(gresille(corps, 4.2 + st), -6), 0.0)))


def sourd(dur=0.5, cut=150.0):
    """Le poids du coup : un grave bref (le feu cogne sans écraser)."""
    x = lp(at_peak(part(feu("coup_sourd"), 0.0, dur + 0.2), 0.015), cut)[: int(dur * SR)]
    return level(fade(x, 0.003, dur * 0.6))


def sombre(dur, st=-3.0, rise=None):
    """Le fond sombre de ses gros sorts : une colère démoniaque très grave, sous le feu."""
    x = lp(pitch(part(feu("sort_sombre"), 0.05, dur * 2 ** (st / 12), 0.03, dur * 0.4), st), 900)
    return plafond(level(x if rise is None else env(x, rise)))


def velours(take, start, dur, st=0.0):
    """Velours de la robe : mouvement de tissu, débarrassé de son grave."""
    x = part(bank("CLOTHMvmt_ClothingMovement", take), start, dur * 2 ** (st / 12), 0.01, 0.12)
    return plafond(level(hp(pitch(x, st), 180)))


# --- Recettes ---------------------------------------------------------------------------------------------------
# Dosages en dB sur des matières ramenées au même niveau (level() pour ce qui dure, crête à -3 dB pour ce qui claque).
# Le feu mène toujours ; le grave et le fond sombre restent dessous.

def severe_swing(v):
    """Lancer d'un croissant de braise : une boule de feu part et fend l'air."""
    x = passe([0, 1, 2, 3][v], [0, -1, 1, -2][v], 0.07, 0.3)
    return fini(mix((x, 0.0), (gain(crepite(2.0 + 3.1 * v, 0.25, True), -18), 0.06)), -2.0, 0.1)


def severe_impact(v):
    """Croissant qui touche : la flamme éclate contre la cible, quelques braises sautent."""
    return fini(mix((eclate([0, 1, 2, 3][v], [0, 1, -1, 0][v], 0.3), 0.0),
                    (gain(sourd(0.16), -14), 0.0),
                    (gain(crepite(5.0 + 2.3 * v, 0.22, True), -14), 0.05)), -1.5, 0.1)


def severe_coup(v):
    """Coup léger de secours : une petite flamme claque contre la cible."""
    return fini(mix((eclate([4, 1, 0][v], 3, 0.2), 0.0), (gain(crepite(11.0 + v, 0.15, True), -16), 0.03)),
                -2.0, 0.08, -16.0)


def severe_finisher(v):
    """Les croissants se séparent et explosent : la flamme éclate, la boule de feu se déchire, les braises retombent."""
    dry = mix((gain(eclate([0, 3, 1][v], -2, 0.35), -2), 0.0),
              (gain(deflagration([0, 1, 2][v], [-1, -2, 0][v], 1.2), -1), 0.0),
              (gain(embrase(-3, 0.6), -6), 0.0),
              (gain(sourd(0.4), -9), 0.0),
              (gain(crepite(8.0 + 4.0 * v, 0.9), -10), 0.3),
              (gain(sombre(0.9, -5), -20), 0.05))
    return fini(court(dry, 0.14, 0.9), -1.0, 0.16)


def severe_thrust(v):
    """Éventail d'éclats (coup chargé) : le feu est aspiré, puis cinq traits de feu partent en éventail."""
    inspire = norm(fade(rev(passe(2, -2, 0.2, 0.3)), 0.15, 0.004), -3)
    layers = [(gain(inspire, -6), 0.0), (gain(eclate(5, 0, 0.35), -4), 0.28)]
    for i in range(5):
        layers.append((gain(passe((i + v) % 5, [2, 4, 1, 5, 3][i], 0.04, 0.24), -3 - i * 0.7), 0.28 + i * 0.045))
    layers.append((gain(crepite(15.0 + v, 0.5, True), -14), 0.45))
    return fini(court(mix(*layers), 0.1, 0.6), -1.0, 0.1)


def severe_plunge(v, tail=1.0):
    """Frappe céleste (attaque aérienne) : le feu s'abat. Flamme qui éclate, déflagration, grave, brasier qui retombe."""
    dry = mix((gain(eclate([0, 2][v % 2], -3, 0.4), -2), 0.0),
              (gain(deflagration([2, 1][v % 2], -3, 1.3 * tail), -1), 0.0),
              (gain(sourd(0.5), -6), 0.0),
              (gain(ronfle("grand_feu", [2.0, 5.0][v % 2], 0.9 * tail, 0.05, -2), -7), 0.05),
              (gain(crepite([18.0, 21.0][v % 2], 0.9 * tail), -10), 0.3),
              (gain(sombre(1.0 * tail, -6), -18), 0.0))
    return fini(court(dry, 0.18, 0.9), -1.0, 0.18)


def severe_onde(_v):
    """Onde de l'attaque aérienne (son de secours) : la Frappe céleste, plus courte."""
    return severe_plunge(1, 0.75)


def severe_ult_windup(_v):
    """Couronne ardente, préparation (0,36 s) : le feu est aspiré vers elle, la colère gronde dessous."""
    aspire = norm(fade(rev(embrase(-2, 0.45))[-int(0.36 * SR):], 0.2, 0.004), -3)
    souffle = norm(fade(rev(passe(0, -3, 0.04, 0.4))[-int(0.36 * SR):], 0.15, 0.004), -3)
    return fini(mix((gain(aspire, -3), 0.0), (gain(souffle, -4), 0.0), (gain(sombre(0.36, -4, 0.3), -12), 0.0)),
                -3.0, 0.02)


def severe_ult_release(v):
    """Couronne ardente, déclenchement : la couronne de feu s'ouvre. Embrasement lourd, déflagration, souffle de
    lance-flammes qui s'éloigne, brasier, colère grave dessous, braises qui retombent."""
    dry = mix((gain(eclate([0, 5][v], -4, 0.45), -3), 0.0),
              (gain(embrase([-5, -6][v], 1.0), -1), 0.0),
              (gain(deflagration([3, 0][v], -3, 1.6), -2), 0.0),
              (gain(sourd(0.55), -6), 0.0),
              (gain(ronfle("burning_air", [0.3, 0.9][v], 1.6, 0.18, -2), -3), 0.02),
              (gain(ronfle("grand_feu", [6.0, 1.0][v], 1.4, 0.4, -4), -8), 0.25),
              (gain(crepite([24.0, 26.0][v], 1.3), -10), 0.5),
              (gain(sombre(1.5, [-5, -7][v]), -15), 0.05))
    return fini(court(dry, 0.2, 1.2), -1.0, 0.3)


def severe_braise(_v):
    """Sceau de braise (pose et pulsations) : une flamme prend sur le sol et crépite."""
    dry = mix((gain(torche(-2, 0.6), -2), 0.0), (gain(eclate(4, -3, 0.3), -9), 0.0),
              (gain(crepite(3.0, 0.8, True), -8), 0.2))
    return fini(court(dry, 0.12, 0.6), -1.5, 0.2)[: int(1.2 * SR)]


def severe_couronne(_v):
    """Couronne (zone qui s'embrase) : le cercle prend feu et ronfle comme un brasier."""
    dry = mix((gain(embrase(-3, 0.8), -2), 0.0),
              (gain(eclate(1, -4, 0.35), -8), 0.0),
              (gain(ronfle("burning_air", 0.2, 1.8, 0.3, -1), -3), 0.03),
              (gain(ronfle("grand_feu", 3.4, 1.8, 0.6, -3), -7), 0.2),
              (gain(crepite(12.0, 1.6), -9), 0.5))
    return fini(court(dry, 0.18, 1.1), -1.5, 0.3)


def severe_envol(_v):
    """Elle s'élève : la robe se soulève et claque, une flamme monte sous elle."""
    drap = level(hp(part(_flag(), 0.4, 0.6, 0.05, 0.25), 200))
    monte = level(fade(env(hp(part(feu("flame_pass"), 0.0, 0.7, 0.05, 0.2), 200), 0.45), 0.05, 0.1))
    return fini(mix((gain(velours(1, 0.05, 0.5, -2), -4), 0.0), (gain(drap, -10), 0.05), (gain(monte, -4), 0.0)),
                -3.0, 0.15)


def severe_pose(_v):
    """Elle se pose : la robe retombe, la flamme sous elle s'éteint en crépitant."""
    return fini(mix((gain(velours(2, 0.05, 0.38, -4), -4), 0.0),
                    (gain(norm(fade(eclate(5, -2, 0.3), 0.002, 0.2), -3), -12), 0.04),
                    (gain(crepite(30.0, 0.25, True), -12), 0.08)), -4.0, 0.12)


def severe_glisse(_v):
    """Glissement (dash) : elle file dans un trait de feu, la robe suit."""
    return fini(mix((passe(1, 2, 0.06, 0.3), 0.0), (gain(velours(3, 0.02, 0.28, 3), -9), 0.0)), -3.0, 0.1)


def severe_outils(_v):
    """Elle lance ses éclats depuis les airs : trois traits de feu partent coup sur coup."""
    layers = [(gain(passe(i + 1, st, 0.04, 0.22), -2 - 1.5 * i), i * 0.05) for i, st in enumerate([3, 5, 7])]
    return fini(mix(*layers), -2.0, 0.08)


def severe_charge(_v):
    """Coup chargé prêt : la flamme prend au bout de ses doigts."""
    return fini(mix((gain(torche(3, 0.4), -1), 0.0), (gain(eclate(4, 4, 0.2), -8), 0.02),
                    (gain(crepite(40.0, 0.3, True), -12), 0.08)), -2.0, 0.1)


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
    global _src_dir
    ap = argparse.ArgumentParser()
    ap.add_argument("--sources", required=True, help="dossier rempli par tools/audio/fetch_severe_sources.py")
    ap.add_argument("--bank", required=True, help="archive WAV de l'Oculus Audio Pack 01")
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=OUT, help="dossier de sortie (par défaut assets/audio/sfx)")
    args = ap.parse_args()
    ba._zip = zipfile.ZipFile(os.path.expanduser(args.bank))
    for n in ba._zip.namelist():
        ba._names[os.path.basename(n)] = n
    _src_dir = os.path.expanduser(args.sources)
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

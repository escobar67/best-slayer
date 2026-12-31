#!/usr/bin/env python3
"""Le juge des bruitages, première moitié : il écoute à l'aveugle et range les preuves.

  python juge.py DOSSIER [--cle CLE.json]
  python juge.py DOSSIER --coups MELANGES [--cle CLE.json]     les coups complets de coup.py (arme, impact, matière ensemble), pas les fichiers un par un

Par famille, les sons sont mélangés sous des lettres : ancien jeu, versions de la refonte, et de vrais sons de banque pro que nos recettes
n'utilisent pas (la barre à atteindre). Pour chaque lettre : ce que reconnaît YAMNet (réseau d'écoute de Google, 521 classes de sons),
à quel point elle ressemble aux sons pro, attaque, relief, brillance, mouvement du timbre, variété des prises ; et une planche d'images.
La correspondance lettres → versions part dans CLE.json, hors du dossier donné au relecteur. La grille et les notes : README, « Le juge ».

BS_YAMNET = dossier de yamnet.tflite et classes.csv ; BS_REJETES = dossier des sons refusés (ue_aaa_*, commit 812555ad3), facultatif ; il faut ai-edge-litert, scipy, soundfile, matplotlib.
"""
import csv
import glob
import json
import os
import random
import re
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
YAM = os.environ.get("BS_YAMNET", "/root/juge")

# famille : (événements, ce qu'on doit y reconnaître, vrais sons pro de même usage)
FAMILLES = {
    "coups de lame sur ennemis": (r"^(hit|crit)$|^(fantassin|severe)_impact$|_claque$", "Slap|Smash|Clang|Whack|Thump|Knock|Chop|Breaking|Crack|Splash|Squish|Hammer|Metal|Slam|Bang|Crunch|Boom", r"METLImpt|METLHit|Flesh|Punch|GORE|BLUDG|Impact_(Sheet|Mid)|Smack"),
    "coups lourds": (r"_masse$|^finisher$|_finisher$|_plunge$|^wall_slam", "Thump|Boom|Slam|Smash|Bang|Explosion|Clang|Whack|Hammer|Breaking|Thunk", r"IMPACT-|HIT-|HIT_|Impact_(Low|Massive|Mid)"),
    "impacts de boss": (r"^boss_(impact|slam|corpse)|^bos_.*_(step|hit)$|_strike_", "Thump|Boom|Slam|Smash|Bang|Explosion|Clang|Whack|Hammer|Breaking|Thunk", r"IMPACT-|CINEMATIC_HIT|Impact_(Low|Massive)|HIT-Massive"),
    "attaques de boss": (r"^bos_.*_attack_", "Boom|Explosion|Slam|Whoosh|Roar|Growl|Clang|Creak|Engine|Steam|Thunder|Smash|Hiss|Electric", r"Creature|Monster|MECH|machine|TRANSITION|BLAST"),
    "voix et phases de boss": (r"^bos_.*_(intro|phase|stunned|death)$", "Roar|Growl|Bellow|Boom|Explosion|Thunder|Clang|Creak|Groan|Rumble|Thump|Smash", r"Creature|Monster|Roar|Growl|Beast|BRAAM|Braam"),
    "explosions": (r"explosion$|eruption$|shockwave|projectile_impact|_burst$", "Explosion|Boom|Bang|Gunshot|Artillery|Burst|Eruption|Fireworks", r"[Ee]xplo|BLAST|mortar"),
    "feu de Severe": (r"^severe_(?!impact|dash|swing|finisher|plunge|glisse)|^impact_feu$", "Fire|Crackle|Explosion|Whoosh|Boom|Hiss|Sizzle|Burst", r"FIRE|Fire(?!star)|[Ff]lame"),
    "foudre de Demain-9": (r"^demain_(?!windup|swing|finisher|plunge)|^impact_foudre$", "Electric|Thunder|Zap|Crack|Buzz|Laser|Explosion|Whoosh|Spark|Whip|Static", r"ELEC|Electric|THUN|ZAP|Spark|Zap|LASR"),
    "elans et esquives": (r"_swing$|dash$|_thrust$|_glisse$|_frappe$|blade_throw$|^dash$", "Whoosh|Wind|Whip|Swish|Arrow|Rustle", r"WHSH|[Ww]hoosh|SWSH"),
    "ultimes": (r"_ult_|^ultimate$", "Explosion|Boom|Thunder|Whoosh|Roar|Rumble|Electric|Clang", r"CINEMATIC|Riser|BLAST|BRAAM|Impact_"),
    "pas de geant": (r"^pas_", "Thump|Boom|Footsteps|Slam|Bang|Thunk|Knock|Walk|Smash", r"[Ff]ootstep|Stomp|IMPACT_LOW|Impact_Low|HIT_SOFT"),
    "recompenses et menus": (r"^(card|menu|offer|hero|lock|level|gem|item|rarete|pvp|foyer)", "Ding|Bell|Chime|Click|Clang|Coin|Tubular|Tick|Thump|Boom|Clink|Whoosh|Glockenspiel|Tap", r"UI|Click|click|BELL|Chime|Coin|MAGShim|tonal|Tonal"),
}
CHOC = "Slap|Smash|Clang|Whack|Thump|Knock|Chop|Breaking|Crack|Splash|Squish|Hammer|Metal|Slam|Bang|Crunch|Boom|Thunk|Crush|Shatter"
MELEE = r"SWSH|WEAP|FGHT|GORE|METLImpt|Melee|MELEE|Sword|SWORD|PUNCH|punch"
COUPS = {
    "coup complet sur un monstre de fer": (r"_(faucheur|tank|petard|bourdon|glaneur|arpenteur)_", CHOC, MELEE),
    "coup complet sur un monstre de chair, d'os, de roche ou de verre": (r"_(tireur|volant|fissureur|soigneur)_", CHOC, MELEE),
    "coup complet sur un boss de metal": (r"_(contremaitre|grand_recycleur)_", CHOC, MELEE + "|IMPACT-|Impact_(Mid|Massive|Container)"),
    "coup complet sur un boss de chair ou de verre": (r"_(mere_crachat|astrarique)_", CHOC, MELEE + "|IMPACT-"),
}
_M = {}


def reseau(x48):
    from scipy import signal
    if not _M:
        from ai_edge_litert.interpreter import Interpreter
        m = Interpreter(os.path.join(YAM, "yamnet.tflite"), num_threads=1)
        m.allocate_tensors()
        _M["m"], _M["e"], _M["s"] = m, m.get_input_details()[0], m.get_output_details()[0]
    x = signal.resample_poly(x48, 1, 3)
    x = 0.5 * x / (np.abs(x).max() + 1e-9)
    x = np.pad(x, (800, max(15600 - len(x) - 800, 0)))
    best = np.zeros(521)
    for a in range(0, max(len(x) - 15600, 0) + 1, 7800):
        z = x[a:a + 15600].astype(np.float32)
        _M["m"].set_tensor(_M["e"]["index"], z.reshape(_M["e"]["shape"]))
        _M["m"].invoke()
        best = np.maximum(best, _M["m"].get_tensor(_M["s"]["index"]).reshape(-1))
    return best


def mel(x, n=48):
    """Énergie en dB, n bandes de 40 Hz à 20 kHz, une image toutes les 5 ms."""
    w, h = 1024, 240
    x = np.pad(x, (w // 2, w))
    f = np.lib.stride_tricks.sliding_window_view(x, w)[::h] * np.hanning(w)
    p = np.abs(np.fft.rfft(f)) ** 2
    hz = np.fft.rfftfreq(w, 1 / 48000)
    b = np.geomspace(40, 20000, n + 1)
    out = np.stack([p[:, max(np.searchsorted(hz, a), 0):max(np.searchsorted(hz, c), np.searchsorted(hz, a) + 1)].mean(1) for a, c in zip(b[:-1], b[1:])])
    return 10 * np.log10(out + 1e-12)


def ecoute(job):
    import soundfile as sf
    f, a, d = job
    x, sr = sf.read(f, always_2d=True)
    larg = float(np.sqrt(((x[:, 0] - x[:, -1]) ** 2).mean()) / (np.sqrt((x ** 2).mean()) + 1e-9))
    x = x.mean(1)
    if d:
        x = x[max(int((a - 0.005) * sr), 0):int((a + min(d, 1.5)) * sr)]        # même longueur qu'un son de jeu, pour comparer la matière
        x = x * np.minimum(1, np.arange(len(x))[::-1] / (0.35 * len(x)))
    if sr != 48000:
        from math import gcd
        from scipy import signal
        g = gcd(sr, 48000)
        x = signal.resample_poly(x, 48000 // g, sr // g)
    x = x[:4 * 48000]
    e = np.sqrt(np.convolve(x ** 2, np.ones(144) / 144, "same"))
    pic = int(np.argmax(e))
    avant = np.nonzero(e[:pic + 1] > 0.1 * e.max())[0][0]
    m = mel(x)
    m = np.maximum(m - m.max(), -70)
    p = 10 ** (m / 10)
    c = np.geomspace(45, 19500, len(m))
    fort = p.sum(0) > p.sum(0).max() * 1e-3
    cen = np.exp((p * np.log(c)[:, None]).sum(0) / p.sum(0))[fort]
    tot = p.sum(1) / p.sum()
    z = x[max(pic - 2400, 0):pic + 12000]
    return {"f": f, "s": reseau(x), "duree": len(x) / 48000, "attaque_ms": 1000 * (pic - avant) / 48000,
            "relief_db": float(20 * np.log10(np.abs(z).max() / np.sqrt((z ** 2).mean()))),
            "grave_pc": float(100 * tot[c < 120].sum()), "aigu_pc": float(100 * tot[c > 4000].sum()),
            "etendue_oct": float((tot > tot.max() * 1e-3).sum() * np.log2(20000 / 40) / len(c)),
            "mouvement_oct": float(np.std(np.log2(cen))), "largeur": larg, "mel": m}


def main():
    import construire as C
    import pro
    dossier = sys.argv[1]
    cle = sys.argv[sys.argv.index("--cle") + 1] if "--cle" in sys.argv else os.path.join(os.path.dirname(os.path.abspath(dossier)), "cle.json")
    os.makedirs(dossier, exist_ok=True)
    with open(os.path.join(YAM, "classes.csv"), encoding="utf-8") as h:
        classes = [r[2] for r in list(csv.reader(h))[1:]]
    pris = {f for r in C.RECETTES.values() for c in r["couches"] for k in c.src for f, _ in pro.trouve(k)}
    ev, sfx = C.anciens(), os.path.join(C.UE, "Audio", "sfx")
    lots, rng = {}, random.Random(int.from_bytes(os.urandom(4), "big"))
    melanges = sys.argv[sys.argv.index("--coups") + 1] if "--coups" in sys.argv else None
    familles = COUPS if melanges else {**FAMILLES, "annonces d'attaque de boss": (r"^bos_.*_windup_", FAMILLES["attaques de boss"][1] + "|Mechanisms|Chain|Water|Gong|Metal|Hammer", FAMILLES["attaques de boss"][2])}
    for fam, (motif, _, ref) in familles.items():
        noms = [n for n in C.RECETTES if re.search(motif, n)]
        v = {"ancien": [(C.chemin(f), 0, 0) for n in noms for f in ev[n]["files"]]}
        for tag, pre in (("v1", "ue_aaa_"), ("v2", "ue_pro_")):
            v[tag] = [(f, 0, 0) for n in noms for f in sorted(glob.glob(os.path.join(os.environ.get("BS_REJETES", sfx) if tag == "v1" else sfx, pre + n + "_[0-9].ogg")))]
        if melanges:
            v = {t: [(f, 0, 0) for f in sorted(glob.glob(os.path.join(melanges, t[0] + "_*.wav"))) if re.search(motif, os.path.basename(f)[1:])] for t in ("ancien", "precedent", "neuf")}
        libres = [f for f in pro.index() if f not in pris and re.search(ref, f) and pro.index()[f]]
        libres = random.Random(7).sample(libres, min(len(libres), 40))
        v["pro"] = [(next(q for q in (os.path.join(pro.BANQUE, d, f) for d in ("sn", "pc")) if os.path.exists(q)), *pro.index()[f][0][:2]) for f in libres]
        lots[fam] = {k: w for k, w in v.items() if w}
    jobs = sorted({j for v in lots.values() for w in v.values() for j in w})
    with ProcessPoolExecutor() as pool:
        lu = dict(zip(jobs, pool.map(ecoute, jobs, chunksize=16)))
    secret, preuves = {}, {}
    for i, (fam, v) in enumerate(lots.items()):
        cibles = [k for k, n in enumerate(classes) if re.search(r"\b(" + familles[fam][1] + ")", n)]
        tags = list(v)
        rng.shuffle(tags)
        secret[fam] = {"ABCDE"[k]: t for k, t in enumerate(tags)}
        logs = {t: np.stack([np.log(lu[j]["s"] + 1e-3) for j in v[t]]) for t in tags}
        ref = logs["pro"]
        preuves[fam] = {}
        for k, t in enumerate(tags):
            r = [lu[j] for j in v[t]]
            d = np.sqrt(((logs[t][:, None] - ref[None]) ** 2).mean(-1))
            d.sort(1)
            proche = d[:, 1:4] if t == "pro" else d[:, :3]
            moy = np.mean([x["s"] for x in r], 0)
            # variété : écart de timbre entre prises du même événement (les sons pro n'ont pas de prises sœurs)
            grp = {}
            for x in r:
                grp.setdefault(re.sub(r"_?\d*\.\w+$", "", os.path.basename(x["f"])), []).append(x["mel"][:, :40])
            ec = [np.abs(np.pad(a, ((0, 0), (0, 40 - a.shape[1])), constant_values=-70) - np.pad(b, ((0, 0), (0, 40 - b.shape[1])), constant_values=-70)).mean()
                  for g in grp.values() for n1, a in enumerate(g) for b in g[n1 + 1:]] if t != "pro" else []
            med = {m: round(float(np.median([x[m] for x in r])), 2) for m in ("duree", "attaque_ms", "relief_db", "grave_pc", "aigu_pc", "etendue_oct", "mouvement_oct")}
            preuves[fam]["ABCDE"[k]] = {
                "reconnu_pc": round(100 * float(np.mean([x["s"][cibles].max() for x in r])), 1),
                "reconnu_dans_top5_pc": round(100 * float(np.mean([bool(set(np.argsort(-x["s"])[:5]) & set(cibles)) for x in r]))),
                "ecart_aux_sons_pro": round(float(np.median(proche.mean(1))), 3),
                "entendu": ", ".join("{} {:.0f}".format(classes[q], 100 * moy[q]) for q in np.argsort(-moy)[:6]),
                "bip_ou_jouet_pc": round(100 * float(np.mean([max(x["s"][q] for q, n in enumerate(classes) if re.search("Beep|Sine wave|Synthesizer|Toy|Pulse|Chirp tone|Video game|White noise|Pink noise", n)) for x in r])), 1),
                "variete_des_prises_db": round(float(np.median(ec)), 1) if ec else None, **med}
        planche(fam, i, v, lu, secret[fam], dossier)
    with open(os.path.join(dossier, "preuves.json"), "w", encoding="utf-8") as h:
        json.dump(preuves, h, ensure_ascii=False, indent=1)
    with open(cle, "w", encoding="utf-8") as h:
        json.dump(secret, h, ensure_ascii=False, indent=1)
    print("{} sons écoutés, {} familles : {}".format(len(jobs), len(lots), dossier))


def planche(fam, i, v, lu, cles, dossier):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    fig, ax = plt.subplots(len(cles), 8, figsize=(20, 3 * len(cles)), squeeze=False)
    for li, (lettre, t) in enumerate(cles.items()):
        w = v[t]
        choix = [w[int(q)] for q in np.linspace(0, len(w) - 1, 8)]
        for co, j in enumerate(choix):
            m, a = lu[j]["mel"][:, :300], ax[li][co]
            a.imshow(m, origin="lower", aspect="auto", cmap="magma", vmin=-60, vmax=0, extent=(0, m.shape[1] * 5, 0, 48))
            a.set_yticks([4, 17, 29, 42], ["60", "350", "1,8k", "9k"], fontsize=7)
            a.tick_params(axis="x", labelsize=7)
            e = m.max(0)
            a.plot(np.arange(len(e)) * 5, 48 * np.clip(1 + e / 60, 0, 1), color="#7fe3ff", lw=0.9)
            if co == 0:
                a.set_ylabel(lettre, fontsize=22, rotation=0, labelpad=22)
    fig.suptitle(fam + " (ms ; Hz ; trait clair = force)", fontsize=13)
    fig.tight_layout()
    fig.savefig(os.path.join(dossier, "{:02d}.png".format(i + 1)), dpi=60)
    plt.close(fig)


if __name__ == "__main__":
    main()

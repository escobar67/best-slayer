#!/usr/bin/env python3
"""Le juge des bruitages, troisième avis : un classeur calé sur un verdict humain.

Juan David a refusé une version (« ça fait vraiment très IA ») : ses 864 sons servent d'exemples à ne pas suivre, de vraies prises pro que les
recettes n'utilisent pas servent d'exemples à suivre. Il dit de quel côté tombe chaque son d'aujourd'hui. Il ne note pas le goût.

  BS_REJETES=dossier python oreille.py      (mêmes besoins que juge.py ; sons refusés : ue_aaa_*, commit 812555ad3)
"""
import glob
import os
import random
import re
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import juge  # noqa: E402


def evenement(f):
    return re.sub(r"_\d+\.ogg$", "", re.sub(r"ue_(aaa|pro)_", "", os.path.basename(f)))


def traits(job):
    """Ce que le réseau reconnaît, et la texture : relief de chaque bande dans le temps. Ni durée, ni égalisation."""
    r = juge.ecoute(job)
    w = r["mel"][:, :50]
    w = np.pad(w, ((0, 0), (0, 50 - w.shape[1])), constant_values=-70)
    return np.concatenate([np.log(r["s"] + 1e-3), w.std(1)[::3], np.abs(np.diff(w, axis=0)).mean(1)[::3], np.abs(np.diff(w, axis=1)).mean(1)[::3]])


def regle(a, b):
    z = np.c_[np.concatenate([a, b]), np.ones(len(a) + len(b))]
    y, w = np.r_[np.ones(len(a)), -np.ones(len(b))], np.r_[np.full(len(a), 1 / len(a)), np.full(len(b), 1 / len(b))]
    return np.linalg.solve((z * w[:, None]).T @ z + 0.6 * np.eye(z.shape[1]), (z * w[:, None]).T @ y)


def cote(r, x):
    return 100 * float((np.c_[x, np.ones(len(x))] @ r > 0).mean())


def main():
    import construire as C
    import pro
    import soundfile as sf
    neufs = [(f, 0, 0) for f in sorted(glob.glob(os.path.join(C.UE, "Audio", "sfx", "ue_pro_*.ogg")))]
    refus = [(f, 0, 0) for f in sorted(glob.glob(os.path.join(os.environ["BS_REJETES"], "ue_aaa_*.ogg")))]
    vieux = [(C.chemin(f), 0, 0) for n in C.RECETTES for f in C.anciens()[n]["files"]]
    pris = {f for r in C.RECETTES.values() for c in r["couches"] for k in c.src for f, _ in pro.trouve(k)}
    rng, durees = random.Random(3), [sf.info(j[0]).duration for j in neufs]
    libres = [(next(q for q in (os.path.join(pro.BANQUE, d, f) for d in ("sn", "pc")) if os.path.exists(q)), h[0][0], h[0][1])
              for f, h in pro.index().items() if f not in pris and h]
    libres = [(f, a, min(d, rng.choice(durees))) for f, a, d in libres]          # à la longueur des sons du jeu : la durée ne doit rien trahir
    with ProcessPoolExecutor() as pool:
        p, r, n, v = (np.stack(list(pool.map(traits, z, chunksize=16))) for z in (libres, refus, neufs, vieux))
    mu, sd = np.concatenate([p, r]).mean(0), np.concatenate([p, r]).std(0) + 1e-6
    p, r, n, v = ((x - mu) / sd for x in (p, r, n, v))
    lot, lotp, justes = np.array([zlib.crc32(evenement(j[0]).encode()) % 5 for j in refus]), np.arange(len(p)) % 5, []
    for k in range(5):
        w = regle(p[lotp != k], r[lot != k])
        justes += [cote(w, p[lotp == k]), 100 - cote(w, r[lot == k])]
    w = regle(p, r)
    print("juste sur des sons jamais vus : {:.0f} %".format(np.mean(justes)))
    print("du côté pro : anciens {:.0f} %, version refusée {:.0f} %, version actuelle {:.0f} %".format(cote(w, v), cote(w, r), cote(w, n)))
    for fam, (motif, _, _) in juge.FAMILLES.items():
        k = [i for i, j in enumerate(neufs) if re.search(motif, evenement(j[0]))]
        print("  {:28} {:.0f} %".format(fam, cote(w, n[k])))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Points de la surface d'un modèle, accrochés à ses os : peaux.py <modele.glb> <poses.txt> <sortie>.

Une ligne par point : jusqu'à quatre fois « os poids x y z » (cm, repère de l'os), « - » en fin de ligne. Le contrôle d'amplitude en tire
la silhouette noire (amplitude.h, FBodySkin).
"""
import sys

import numpy as np

from planches import SWAP, Model, fill

COUNT = 14000


def main():
    glb, poses, out = sys.argv[1:4]
    known = {}
    for line in open(poses, encoding="utf-8"):
        a = line.split()
        if a[:1] == ["CLIP"]:
            break
        if len(a) > 3:
            known[a[0]] = len(known)
    model = Model(glb, COUNT, painted=False)
    hung = {n: (up, rel) for n, up, rel in fill(model, known)}
    bones, local = [], []
    for name, inv in zip(model.names, model.rest):
        up, rel = hung.get(name, (name, np.eye(4)))
        bones.append(up if up in known else None)
        local.append(100.0 * (SWAP @ rel @ inv)[:3])
    local = np.array(local)
    ones = np.concatenate([model.P, np.ones((len(model.P), 1))], 1)
    at = [np.einsum("nij,nj->ni", local[model.J[:, k]], ones) for k in range(model.J.shape[1])]
    with open(out, "w", encoding="utf-8") as f:
        for i in range(len(ones)):
            for k in range(model.J.shape[1]):
                w, bone = model.W[i, k], bones[model.J[i, k]]
                if w > 0.02 and bone:
                    f.write("%s %.3f %.2f %.2f %.2f " % (bone, w, *at[k][i]))
            f.write("-\n")


if __name__ == "__main__":
    main()

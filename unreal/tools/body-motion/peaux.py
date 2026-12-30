#!/usr/bin/env python3
"""Points de la surface d'un modèle, accrochés à ses os (amplitude.h, FBodySkin).

    peaux.py <modele.glb> <poses.txt> <sortie.peau>            silhouette ; écrit aussi <sortie.tri>, trois points par triangle (étirement)
    peaux.py <modele.glb> <poses.txt> <sortie> bras            avant-bras et mains seuls, serrés (heros_poses/breche_bras.peau.gz)
    peaux.py <pieces.glb> - <sortie>                           pièces rigides : « numéro x y z », cm, X à droite, Y devant, Z en haut

Une ligne par point : jusqu'à quatre fois « os poids x y z » (cm, repère de l'os), « - » en fin de ligne.
"""
import sys

import numpy as np

from planches import SWAP, Model, fill

COUNT = 14000
ARM_COUNT = 40000
PIECE_COUNT = 24000
TRIS = 5000


def main():
    glb, poses, out = sys.argv[1:4]
    if poses == "-":
        model = Model(glb, PIECE_COUNT, painted=False)
        with open(out, "w", encoding="utf-8") as f:
            for (x, y, z), j in zip(model.P * 100.0, model.J[:, 0]):
                f.write("%d %.2f %.2f %.2f\n" % (j, x, -z, y))
        return
    arms = sys.argv[4:] == ["bras"]
    known = {}
    for line in open(poses, encoding="utf-8"):
        a = line.split()
        if a[:1] == ["CLIP"]:
            break
        if len(a) > 3:
            known[a[0]] = len(known)
    model = Model(glb, ARM_COUNT if arms else COUNT, painted=False)
    hung = {n: (up, rel) for n, up, rel in fill(model, known)}
    bones, local = [], []
    for name, inv in zip(model.names, model.rest):
        up, rel = hung.get(name, (name, np.eye(4)))
        bones.append(up if up in known else None)
        local.append(100.0 * (SWAP @ rel @ inv)[:3])
    local = np.array(local)

    def lines(P, J, W):
        ones = np.concatenate([P, np.ones((len(P), 1))], 1)
        at = [np.einsum("nij,nj->ni", local[J[:, k]], ones) for k in range(J.shape[1])]
        for i in range(len(P)):
            yield "".join("%s %.3f %.2f %.2f %.2f " % (bones[J[i, k]], W[i, k], *at[k][i]) for k in range(J.shape[1]) if W[i, k] > 0.02 and bones[J[i, k]])

    keep = slice(None)
    if arms:
        own = np.array(["ForeArm" in n or "Hand" in n for n in model.names])
        keep = (model.W * own[model.J]).sum(1) > 0.6
    with open(out, "w", encoding="utf-8") as f:
        f.writelines(line + "-\n" for line in lines(model.P[keep], model.J[keep], model.W[keep]))
    if arms:
        return
    # Triangles tirés selon leur surface : chacun pèse la même part du corps au repos
    rng = np.random.default_rng(5)
    total = sum(area.sum() for _, _, area, _, _ in model.tris)
    with open(out.rsplit(".", 1)[0] + ".tri", "w", encoding="utf-8") as f:
        for pos, idx, area, j, w in model.tris:
            pick = idx[rng.choice(len(idx), int(np.ceil(TRIS * area.sum() / total)), p=area / area.sum())].ravel()
            rows = list(lines(pos[pick], j[pick], w[pick]))
            for i in range(0, len(rows), 3):
                if all(rows[i:i + 3]):
                    f.writelines(row + "-\n" for row in rows[i:i + 3])


if __name__ == "__main__":
    main()

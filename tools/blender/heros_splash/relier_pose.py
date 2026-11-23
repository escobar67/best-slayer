"""Pose de liaison d'un héros : écrit dans le GLB assemblé (bras en croix) le corps lié bras baissés.

    python3 relier_pose.py <entrée.glb> <dossier du héros (pieces.json, corps.npz)> <sortie.glb>

`corps_mh.py` construit le corps dans deux poses : bras en croix (celle du dessin, qui sert à texturer et à assembler dans
Blender) et bras baissés, coudes fléchis (pose naturelle, épaules non déformées). Le jeu doit lier le maillage dans la
seconde : ses animations tiennent presque toujours les bras le long du corps, et une épaule liée bras en croix puis
tournée de 80° s'écrase. Ce script, sans Blender (numpy) :
  1. remplace les sommets du corps par ceux de la pose bras baissés (`VB` de corps.npz), normales recalculées ;
  2. déplace les autres pièces portées par les bras (mains, manchettes, plaques) avec leurs os ;
  3. corrige les matrices de liaison inverses des os des bras (`liaison` de pieces.json).
Le squelette, son repos, les animations, les UV et les textures ne changent pas."""
import json, os, sys
import numpy as np
from scipy.spatial import cKDTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from articuler_heros import Glb
from corps_mh import normales


def main(src, hero, dst):
    man = json.load(open(os.path.join(hero, "pieces.json"), encoding="utf-8")); liaison = {b: np.array(m, float) for b, m in man["liaison"].items()}
    c = np.load(os.path.join(hero, "corps.npz")); toG = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1)      # Blender (Z haut) -> glTF (Y haut)
    VT = toG(c["V"].astype(float)); VB = toG(c["VB"].astype(float)); Fq = c["F"]; tris = np.concatenate([Fq[:, [0, 1, 2]], Fq[:, [0, 2, 3]]])
    NB = normales(VB, tris); NT = normales(VT, tris)
    if (NT * (VT - VT.mean(0))).sum() < 0: NB = -NB                                    # même sens que les faces du GLB (vers l'extérieur)
    glb = Glb(src); js = glb.js; skin = js["skins"][0]; bones = [js["nodes"][j]["name"] for j in skin["joints"]]
    ibm = glb.lire(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
    XB = np.array([liaison.get(b, np.eye(4)) for b in bones])
    arbre = cKDTree(VT); n_corps = 0; n_autres = 0; ecart = 0.0
    for node in js["nodes"]:
        if "skin" not in node or "mesh" not in node: continue
        assert not any(k in node for k in ("matrix", "rotation", "scale")) and np.allclose(node.get("translation", [0, 0, 0]), 0), "le maillage doit être sans transformation"
        for pr in js["meshes"][node["mesh"]]["primitives"]:
            at = pr["attributes"]
            if "JOINTS_0" not in at: continue
            V = glb.lire(at["POSITION"]).astype(float); N = glb.lire(at["NORMAL"]).astype(float)
            Jn = glb.lire(at["JOINTS_0"]).astype(int); Wt = glb.lire(at["WEIGHTS_0"]).astype(float); Wt /= np.maximum(Wt.sum(1, keepdims=True), 1e-9)
            M = np.einsum("nk,nkij->nij", Wt, XB[Jn])                                 # déplacement mélangé de chaque sommet
            V2 = np.einsum("nij,nj->ni", M[:, :3, :3], V) + M[:, :3, 3]; N2 = np.einsum("nij,nj->ni", M[:, :3, :3], N)
            d, i = arbre.query(V); hit = d < 2e-5
            if hit.any():                                                             # sommets du corps : la pose bras baissés calculée par corps_mh
                ecart = max(ecart, float(np.abs(V2[hit] - VB[i[hit]]).max())); V2[hit] = VB[i[hit]]; N2[hit] = NB[i[hit]] * np.sign((NT[i[hit]] * N[hit]).sum(1, keepdims=True) + 1e-9)
            N2 /= np.maximum(np.linalg.norm(N2, axis=1, keepdims=True), 1e-9)
            n_corps += int(hit.sum()); n_autres += int((~hit & (np.abs(M - np.eye(4)).max((1, 2)) > 1e-6)).sum())
            glb.ecrire(at["POSITION"], V2); glb.ecrire(at["NORMAL"], N2)
    assert n_corps >= len(VT), "le corps n'a pas été retrouvé dans le GLB (%d sommets sur %d)" % (n_corps, len(VT))
    ibm2 = np.array([ibm[k] @ np.linalg.inv(XB[k]) for k in range(len(bones))])
    glb.ecrire(skin["inverseBindMatrices"], ibm2.transpose(0, 2, 1).reshape(-1, 16))
    glb.sauver(dst)
    print("pose de liaison : %d sommets du corps, %d sommets d'autres pièces déplacés avec les bras | os reliés : %s" % (n_corps, n_autres, ", ".join(liaison)))
    print("  écart maximal entre la pose calculée et un simple mélange d'os : %.1f cm (c'est ce que l'épaule gagne)" % (ecart * 100))


if __name__ == "__main__": main(*sys.argv[1:4])

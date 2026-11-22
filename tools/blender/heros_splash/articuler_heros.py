"""Articulations d'un héros : refait les poids de peau d'un GLB à partir du corps de référence MakeHuman (CC0).

    python3 articuler_heros.py <entrée.glb> <sortie.glb> [--cibles=nom:poids,nom:poids] [--garder=tete,oeil,...]
                               [--rigides=plaques] [--pose-naturelle] [--lissage=6] [--rapport=fichier.json]

Pourquoi : des poids calculés « au plus près de l'os » donnent des épaules et des coudes cassés (manches qui tournent
d'un bloc, plaques qui se tordent). Le corps MakeHuman a des poids peints à la main sur 163 os, clavicule comprise.
Ce que fait le script, sans Blender (numpy + scipy), en ne touchant qu'aux sommets du GLB :
  1. Corps de référence : MakeHuman mis aux mesures du squelette du jeu (longueurs d'os, largeur d'épaules, grosseur
     des membres relevée sur le héros), puis placé dans la pose de liaison du GLB (bras en croix).
  2. Poids : chaque sommet du héros prend les poids du corps de référence le plus proche, du même membre, regroupés
     sur les os du jeu, lissés le long du maillage, 4 os au plus par sommet.
  3. Pièces dures (`--rigides`, matériau « plaques ») : chaque pièce d'un seul tenant suit un seul os, sans se déformer.
  4. Écriture : seuls JOINTS_0 et WEIGHTS_0 sont réécrits, octet pour octet à la même place. Le squelette, son repos,
     les animations, les textures, les matériaux et les nœuds du GLB restent identiques.
  Option `--pose-naturelle` (essai, désactivée) : ramène aussi la forme de repos dans la pose naturelle de MakeHuman
     (épaules relâchées). Écartée le 2026-11-22 : le torse corrigé traverse les plaques et les cols, qui restent rigides.
Les sommets des matériaux `--garder` (tête, cheveux, tissus simulés, chaussures) et ceux qui suivent déjà une main,
un pied ou la tête ne sont pas modifiés. À contrôler ensuite avec `controle_articulations.py`."""
import gzip, json, os, struct, sys
import numpy as np
from scipy import sparse
from scipy.spatial import cKDTree

ICI = os.path.dirname(os.path.abspath(__file__)); MHD = os.path.join(ICI, "..", "makehuman")
GARDER = "tete,oeil,cheveux,coque,meches,cape,toge,tissu,holo,cristal,col,botte,bottine,basket"
DT = {5126: np.float32, 5123: np.uint16, 5121: np.uint8, 5125: np.uint32, 5120: np.int8, 5122: np.int16}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


# ---------------------------------------------------------------------------------------------------------- GLB
class Glb:
    def __init__(self, path):
        d = open(path, "rb").read(); assert d[:4] == b"glTF"
        n, _ = struct.unpack("<II", d[12:20]); self.js = json.loads(d[20:20 + n]); o = 20 + n
        m, _ = struct.unpack("<II", d[o:o + 8]); self.bin = bytearray(d[o + 8:o + 8 + m])

    def _span(self, i):
        a = self.js["accessors"][i]; bv = self.js["bufferViews"][a["bufferView"]]
        assert "byteStride" not in bv or bv["byteStride"] == np.dtype(DT[a["componentType"]]).itemsize * NC[a["type"]], "attributs entrelacés non gérés"
        return a, bv.get("byteOffset", 0) + a.get("byteOffset", 0), a["count"] * NC[a["type"]]

    def lire(self, i):
        a, off, n = self._span(i); dt = DT[a["componentType"]]
        v = np.frombuffer(self.bin, dt, n, off).reshape(a["count"], NC[a["type"]]).copy()
        if a.get("normalized"): v = v.astype(np.float64) / np.iinfo(dt).max
        return v

    def ecrire(self, i, v):
        a, off, n = self._span(i); dt = DT[a["componentType"]]; v = np.asarray(v)
        if a.get("normalized"): v = np.round(v * np.iinfo(dt).max)
        b = v.astype(dt).tobytes(); assert len(b) == n * np.dtype(dt).itemsize; self.bin[off:off + len(b)] = b
        if "min" in a and a["type"] == "VEC3": a["min"] = [float(x) for x in v.min(0)]; a["max"] = [float(x) for x in v.max(0)]

    def sauver(self, path):
        j = json.dumps(self.js, separators=(",", ":")).encode(); j += b" " * (-len(j) % 4); b = bytes(self.bin) + b"\0" * (-len(self.bin) % 4)
        open(path, "wb").write(b"glTF" + struct.pack("<II", 2, 28 + len(j) + len(b)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(b), 0x004E4942) + b)


# --------------------------------------------------------------------------------------------------- MakeHuman
def charger_mh(cibles):
    V = []; body = []; g = None
    for line in open(os.path.join(MHD, "3dobjs", "base.obj"), encoding="utf-8"):
        if line.startswith("v "): V.append([float(x) for x in line.split()[1:4]])
        elif line.startswith("g "): g = line.split()[1]
        elif line.startswith("f ") and g == "body": body.append([int(c.split("/")[0]) - 1 for c in line.split()[1:]])
    V = np.array(V)
    for name, w in cibles.items():
        hit = False
        for root, _, files in os.walk(os.path.join(MHD, "targets")):
            if name + ".target.gz" in files:
                hit = True
                for line in gzip.open(os.path.join(root, name + ".target.gz"), "rt"):
                    p = line.split()
                    if len(p) == 4 and not line.startswith("#"): V[int(p[0])] += np.array([float(t) for t in p[1:]]) * w
        assert hit, "cible MakeHuman absente de tools/blender/makehuman/targets : " + name
    V *= 0.1                                                    # décimètres -> mètres
    sk = json.load(open(os.path.join(MHD, "rigs", "default.mhskel"))); bones = sk["bones"]
    jp = {n: V[idx].mean(0) for n, idx in sk["joints"].items()}
    names = list(bones); par = {n: bones[n]["parent"] for n in names}
    head = {n: jp[bones[n]["head"]] for n in names}; tail = {n: jp[bones[n]["tail"]] for n in names}
    wj = json.load(gzip.open(os.path.join(MHD, "rigs", "default_weights.mhw.gz"), "rt"))["weights"]
    nb = sorted({i for f in body for i in f}); nv = max(nb) + 1
    r, c, d = [], [], []
    for b, lst in wj.items():
        a = np.array(lst); m = a[:, 0] < nv; r += a[m, 0].astype(int).tolist(); c += [names.index(b)] * int(m.sum()); d += a[m, 1].tolist()
    W = sparse.csr_matrix((d, (r, c)), shape=(nv, len(names))); s = np.asarray(W.sum(1)).ravel()
    W = sparse.diags(1.0 / np.maximum(s, 1e-9)) @ W
    return dict(V=V[:nv], faces=body, names=names, par=par, head=head, tail=tail, W=W, ok=s > 0.5)


def rot_min(a, b):
    """Plus petite rotation qui amène la direction a sur la direction b."""
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b); v = np.cross(a, b); c = float(a @ b)
    if c < -0.9999: ax = np.cross(a, [1, 0, 0]); ax /= np.linalg.norm(ax); return 2 * np.outer(ax, ax) - np.eye(3)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]]); return np.eye(3) + K + K @ K / (1 + c)


def aff(L, t): m = np.eye(4); m[:3, :3] = L; m[:3, 3] = t; return m


def segments(mh, J, grosseur):
    """Pour chaque os MakeHuman : F (mise aux mesures, pose naturelle gardée) et P (rigide : pose naturelle -> pose du GLB)."""
    H, T = mh["head"], mh["tail"]; has = lambda b: b in J
    up = np.array([0, 1.0, 0])
    # colonne : les articulations MakeHuman sont réparties le long de la colonne du jeu à la même fraction de longueur
    sp = ["spine05", "spine04", "spine03", "spine02", "spine01"]; pts = [H[b] for b in sp] + [H["neck01"]]
    cum = np.concatenate([[0], np.cumsum([np.linalg.norm(pts[i + 1] - pts[i]) for i in range(5)])]); frac = cum / cum[-1]
    poly = [J[b] for b in ("Hips", "Spine", "Spine2", "Neck") if has(b)]; pc = np.concatenate([[0], np.cumsum([np.linalg.norm(poly[i + 1] - poly[i]) for i in range(len(poly) - 1)])]); pf = pc / pc[-1]
    sur = lambda f: np.array([np.interp(f, pf, [p[k] for p in poly]) for k in range(3)])
    tgt = {"sp5": sur(frac[1]), "sp4": sur(frac[2]), "sp3": sur(frac[3]), "sp2": sur(frac[4]), "sp1": J["Neck"]}
    nk = [H["neck01"], H["neck02"], H["neck03"], H["head"]]; nc = np.concatenate([[0], np.cumsum([np.linalg.norm(nk[i + 1] - nk[i]) for i in range(3)])]); nf = nc / nc[-1]
    for i, s in enumerate(("nk1", "nk2", "nk3")): tgt[s] = J["Neck"] + (J["Head"] - J["Neck"]) * nf[i + 1]
    tgt["head"] = J["Head"] + up * np.linalg.norm(T["head"] - H["head"]) * (np.linalg.norm(J["Head"] - J["Neck"]) / nc[-1])
    S = [("sp5", ["root", "spine05"], H["spine05"], H["spine04"], None, True), ("sp4", ["spine04"], H["spine04"], H["spine03"], "sp5", True),
         ("sp3", ["spine03"], H["spine03"], H["spine02"], "sp4", True), ("sp2", ["spine02", "breast.L", "breast.R"], H["spine02"], H["spine01"], "sp3", True),
         ("sp1", ["spine01"], H["spine01"], H["neck01"], "sp2", True), ("nk1", ["neck01"], H["neck01"], H["neck02"], "sp1", True),
         ("nk2", ["neck02"], H["neck02"], H["neck03"], "nk1", True), ("nk3", ["neck03"], H["neck03"], H["head"], "nk2", True), ("head", ["head"], H["head"], T["head"], "nk3", True)]
    for s_, G in (("L", "Left"), ("R", "Right")):
        if has(G + "Arm"):
            tgt["cl" + s_] = J[G + "Arm"]; tgt["ua" + s_] = J[G + "ForeArm"]; tgt["la" + s_] = J[G + "Hand"]
            S += [("cl" + s_, ["clavicle." + s_, "shoulder01." + s_], H["clavicle." + s_], H["upperarm01." + s_], "sp1", False),
                  ("ua" + s_, ["upperarm01." + s_, "upperarm02." + s_], H["upperarm01." + s_], H["lowerarm01." + s_], "cl" + s_, True),
                  ("la" + s_, ["lowerarm01." + s_, "lowerarm02." + s_], H["lowerarm01." + s_], H["wrist." + s_], "ua" + s_, True)]
        if has(G + "UpLeg"):
            tgt["pe" + s_] = J[G + "UpLeg"]; tgt["ul" + s_] = J[G + "Leg"]; tgt["ll" + s_] = J[G + "Foot"]
            S += [("pe" + s_, ["pelvis." + s_], H["pelvis." + s_], H["upperleg01." + s_], "sp5", False),
                  ("ul" + s_, ["upperleg01." + s_, "upperleg02." + s_], H["upperleg01." + s_], H["lowerleg01." + s_], "pe" + s_, True),
                  ("ll" + s_, ["lowerleg01." + s_, "lowerleg02." + s_], H["lowerleg01." + s_], H["foot." + s_], "ul" + s_, True)]
    seg = {}
    for name, bones, Jh, Jt, parent, chaine in S:
        if parent is None: Nh = J["Hips"].copy(); Th = J["Hips"].copy(); Rp = np.eye(3)
        else:
            p = seg[parent]; Rp = p["R"]
            if chaine: Nh = p["Nt"]; Th = p["Tt"]
            else: Nh = (p["F"] @ np.append(Jh, 1))[:3]; Th = (p["P"] @ np.append(Nh, 1))[:3]
        Tt = tgt[name]; a = (Jt - Jh); l0 = np.linalg.norm(a); a /= l0; lam = np.linalg.norm(Tt - Th) / l0; Nt = Nh + a * l0 * lam
        g = grosseur.get(name, 1.0) if isinstance(grosseur, dict) else 1.0
        D = g * np.eye(3) + (lam - g) * np.outer(a, a); F = aff(D, Nh - D @ Jh)
        R = rot_min(Rp @ (Nt - Nh), Tt - Th) @ Rp; P = aff(R, Th - R @ Nh)
        seg[name] = dict(bones=bones, F=F, P=P, R=R, Nh=Nh, Nt=Nt, Th=Th, Tt=Tt, lam=lam, axe=(Tt - Th) / np.linalg.norm(Tt - Th))
    own = {}
    for name in seg:
        for b in seg[name]["bones"]: own[b] = name
    def owner(b):
        while b is not None and b not in own: b = mh["par"][b]
        return own.get(b, "sp5")
    return seg, {b: owner(b) for b in mh["names"]}


def table_os(mh, J, seg, bones):
    """Répartition des poids des os MakeHuman sur les os du jeu (matrice os MH x os du jeu)."""
    M = np.zeros((len(mh["names"]), len(bones))); has = lambda b: b in bones; ix = bones.index
    poly = [b for b in ("Hips", "Spine", "Spine2") if has(b)]; cum = np.concatenate([[0], np.cumsum([np.linalg.norm(J[b2] - J[b1]) for b1, b2 in zip(poly, poly[1:] + ["Neck"])])])
    def colonne(lo, hi):                                         # part de l'intervalle [lo, hi] de la colonne dans chaque os du jeu
        out = {}
        for i, b in enumerate(poly):
            ov = max(0.0, min(hi, cum[i + 1]) - max(lo, cum[i])); out[b] = ov
        s = sum(out.values()) or 1.0; return {b: v / s for b, v in out.items()}
    pos = {"sp5": 0.0}
    for a, b in zip(("sp5", "sp4", "sp3", "sp2", "sp1"), ("sp4", "sp3", "sp2", "sp1", None)):
        pos[a + "e"] = pos[a] + np.linalg.norm(seg[a]["Tt"] - seg[a]["Th"])
        if b: pos[b] = pos[a + "e"]
    for i, n in enumerate(mh["names"]):
        side = "Left" if n.endswith(".L") else "Right" if n.endswith(".R") else ""
        base = n.split(".")[0]
        if n in ("root",) or base == "pelvis": d = {"Hips": 1}
        elif base.startswith("spine"): s = "sp" + base[-1]; d = colonne(pos[s], pos[s + "e"])
        elif base == "breast": d = colonne(pos["sp2"], pos["sp2e"])
        elif base.startswith("neck"): d = {"Neck": 1}
        elif base in ("clavicle", "shoulder01"): d = {side + "Shoulder": 1} if has(side + "Shoulder") else {"Spine2": 1}
        elif base.startswith("upperarm"): d = {side + "Arm": 1}
        elif base.startswith("lowerarm"): d = {side + "ForeArm": 1}
        elif base == "wrist" or base.startswith("metacarpal") or base.startswith("finger"): d = {side + "Hand": 1}
        elif base.startswith("upperleg"): d = {side + "UpLeg": 1} if has(side + "UpLeg") else {"Hips": 1}
        elif base.startswith("lowerleg"): d = {side + "Leg": 1} if has(side + "Leg") else {"Hips": 1}
        elif base == "foot" or base.startswith("toe"): d = {side + "Foot": 1} if has(side + "Foot") else {"Hips": 1}
        else: d = {"Head": 1}                                    # os du visage
        for b, v in d.items(): M[i, ix(b)] += v
    return M


CLE = {"Hips": "sp5", "Spine": "sp3", "Spine2": "sp1", "Neck": "nk2", "Head": "head"}
for s_, G in (("L", "Left"), ("R", "Right")):
    CLE.update({G + "Shoulder": "cl" + s_, G + "Arm": "ua" + s_, G + "ForeArm": "la" + s_, G + "Hand": "la" + s_, G + "UpLeg": "ul" + s_, G + "Leg": "ll" + s_, G + "Foot": "ll" + s_})


def famille(b):
    if b.startswith("Left") and any(k in b for k in ("Arm", "Hand", "Shoulder")): return "brasL"
    if b.startswith("Right") and any(k in b for k in ("Arm", "Hand", "Shoulder")): return "brasR"
    if b.startswith("Left"): return "jambeL"
    if b.startswith("Right"): return "jambeR"
    return "tronc"


def melange(W, mats):
    """Somme pondérée de matrices 4x4 par sommet : W (n x k, creuse), mats (k x 4 x 4) -> n x 4 x 4."""
    return np.asarray(W @ mats.reshape(len(mats), 16)).reshape(-1, 4, 4)


# ------------------------------------------------------------------------------------------------------- outil
def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]; opts = {a.split("=")[0]: (a.split("=", 1)[1] if "=" in a else True) for a in sys.argv[1:] if a.startswith("--")}
    src, dst = args[:2]
    cibles = {c.split(":")[0]: float(c.split(":")[1]) for c in str(opts["--cibles"]).split(",")} if "--cibles" in opts else {}
    garder = [g for g in str(opts.get("--garder", GARDER)).split(",") if g]; rigides = [g for g in str(opts.get("--rigides", "plaques")).split(",") if g]
    glb = Glb(src); js = glb.js; skin = js["skins"][0]; bones = [js["nodes"][j]["name"] for j in skin["joints"]]
    ibm = glb.lire(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
    J = {b: np.linalg.inv(ibm[i])[:3, 3] for i, b in enumerate(bones)}
    # --- sommets de toutes les primitives à peau
    prims = []
    for node in js["nodes"]:
        if "skin" not in node or "mesh" not in node: continue
        for pr in js["meshes"][node["mesh"]]["primitives"]:
            at = pr["attributes"]
            if "JOINTS_0" not in at: continue
            prims.append(dict(at=at, mat=js["materials"][pr["material"]]["name"] if "material" in pr else "", idx=glb.lire(pr["indices"]).ravel().astype(np.int64).reshape(-1, 3)))
    off = 0
    for p in prims:
        p["V"] = glb.lire(p["at"]["POSITION"]).astype(float); p["N"] = glb.lire(p["at"]["NORMAL"]).astype(float)
        p["Jn"] = glb.lire(p["at"]["JOINTS_0"]).astype(int); p["Wt"] = glb.lire(p["at"]["WEIGHTS_0"]).astype(float); p["off"] = off; off += len(p["V"])
    V = np.concatenate([p["V"] for p in prims]); Nrm = np.concatenate([p["N"] for p in prims]); n = len(V); nb = len(bones)
    W0 = np.zeros((n, nb))
    for p in prims:
        for k in range(4): np.add.at(W0, (p["off"] + np.arange(len(p["V"])), p["Jn"][:, k]), p["Wt"][:, k])
    W0 /= np.maximum(W0.sum(1, keepdims=True), 1e-9)
    mat = np.concatenate([[p["mat"]] * len(p["V"]) for p in prims]); dom = np.array(bones)[W0.argmax(1)]
    tri = np.concatenate([p["idx"] + p["off"] for p in prims])
    # --- soudure des doublons (coutures d'UV) pour raisonner sur la vraie surface
    _, wid = np.unique(np.round(V / 2e-5).astype(np.int64), axis=0, return_inverse=True); wid = wid.ravel(); nw = wid.max() + 1
    e = np.concatenate([wid[tri[:, [0, 1]]], wid[tri[:, [1, 2]]], wid[tri[:, [2, 0]]]]); e = e[e[:, 0] != e[:, 1]]
    A = sparse.coo_matrix((np.ones(len(e) * 2), (np.concatenate([e[:, 0], e[:, 1]]), np.concatenate([e[:, 1], e[:, 0]]))), shape=(nw, nw)).tocsr(); A.data[:] = 1
    ncomp, comp_w = sparse.csgraph.connected_components(A, directed=False); comp = comp_w[wid]
    est = lambda v, lst: any(k in v for k in lst)
    keep = np.array([est(m, garder) for m in mat]) | np.isin(dom, [b for b in bones if b == "Head" or b.endswith("Hand") or b.endswith("Foot")])
    hard = np.array([est(m, rigides) for m in mat]) & ~keep
    # une pièce (un seul tenant) est traitée d'un bloc : gardée si la majorité de ses sommets l'est
    kc = np.bincount(comp, keep, ncomp) / np.maximum(np.bincount(comp, minlength=ncomp), 1); keep = kc[comp] > 0.5; hard &= ~keep
    todo = ~keep; print("sommets : %d, refaits : %d (dont pièces dures : %d), gardés : %d" % (n, todo.sum(), hard.sum(), keep.sum()))
    # --- corps de référence, grosseur des membres relevée sur le héros
    mh = charger_mh(cibles); gros = {}
    for tour in range(2):
        seg, own = segments(mh, J, gros); names = mh["names"]
        Fm = np.array([seg[own[b]]["F"] for b in names]); Pm = np.array([seg[own[b]]["P"] for b in names]); Am = Pm @ Fm
        Bf = melange(mh["W"], Am); PT = np.einsum("nij,nj->ni", Bf[:, :3, :3], mh["V"]) + Bf[:, :3, 3]            # corps de référence, pose du GLB
        Mg = table_os(mh, J, seg, bones); Wg_mh = np.asarray(mh["W"] @ Mg); dmh = np.array(bones)[Wg_mh.argmax(1)]
        if tour: break
        for g_, s in CLE.items():
            if g_ not in bones or s in ("head", "nk2") or g_.endswith("Hand") or g_.endswith("Foot") or g_.endswith("Shoulder"): continue
            a = seg[s]["axe"]; h = seg[s]["Th"]; L = np.linalg.norm(seg[s]["Tt"] - h)
            def rayon(X, m):
                X = X[m] - h; t = X @ a; mid = (t > 0.25 * L) & (t < 0.75 * L)
                if mid.sum() < 12: return None
                return float(np.percentile(np.linalg.norm(X[mid] - np.outer(t[mid], a), axis=1), 85))
            body = todo & ~hard
            rh = rayon(V, (dom == g_) & body); rm = rayon(PT, (dmh == g_) & mh["ok"])
            if rh and rm: gros[s] = float(np.clip(rh / rm, 0.6, 3.0))
        for a_, b_ in (("sp4", "sp5"), ("sp2", "sp3"), ("clL", "sp1"), ("clR", "sp1")): gros.setdefault(a_, gros.get(b_, 1.0))
        print("grosseur des membres (héros / MakeHuman) :", {k: round(v, 2) for k, v in gros.items()})
    # --- poids MakeHuman (163 os) du point de référence le plus proche, par membre
    fam_mh = np.array([famille(b) for b in dmh]); Wfull = sparse.lil_matrix((n, len(names))); fam_h = np.array([famille(b) for b in dom])
    compat = {"brasL": ("brasL", "tronc"), "brasR": ("brasR", "tronc"), "jambeL": ("jambeL", "tronc"), "jambeR": ("jambeR", "tronc"), "tronc": ("tronc", "brasL", "brasR", "jambeL", "jambeR")}
    hand_mh = np.isin(dmh, [b for b in bones if b.endswith("Hand")])
    rows = []; cols = []; vals = []
    for f, ok_f in compat.items():
        hv = np.where(todo & (fam_h == f))[0]
        if not len(hv): continue
        cand = np.where(mh["ok"] & np.isin(fam_mh, ok_f) & ~(hand_mh & (f == "tronc")))[0]; tree = cKDTree(PT[cand]); k = 6
        dist, ii = tree.query(V[hv], k=k); wgt = 1.0 / (dist ** 2 + 1e-6); wgt /= wgt.sum(1, keepdims=True)
        rows.append(np.repeat(hv, k)); cols.append(cand[ii].ravel()); vals.append(wgt.ravel())
    Tm = sparse.csr_matrix((np.concatenate(vals), (np.concatenate(rows), np.concatenate(cols))), shape=(n, len(PT)))
    Wfull = (Tm @ mh["W"]).tocsr()
    # --- lissage le long du maillage (surface soudée), pour effacer les sauts du plus proche voisin
    it = int(opts.get("--lissage", 6))
    if it:
        Sw = sparse.csr_matrix((np.ones(n), (wid, np.arange(n))), shape=(nw, n)); cnt = np.asarray(Sw.sum(1)).ravel()
        Ww = sparse.diags(1.0 / np.maximum(cnt, 1)) @ (Sw @ Wfull); deg = np.asarray(A.sum(1)).ravel(); An = sparse.diags(1.0 / np.maximum(deg, 1)) @ A
        for _ in range(it): Ww = 0.5 * Ww + 0.5 * (An @ Ww)
        Wfull = sparse.diags(todo.astype(float)) @ (Sw.T @ Ww).tocsr()
    s = np.asarray(Wfull.sum(1)).ravel(); Wfull = sparse.diags(1.0 / np.maximum(s, 1e-9)) @ Wfull
    Wg = np.asarray(Wfull @ Mg); Wg[keep] = W0[keep]
    # --- pièces dures : un seul os par pièce d'un seul tenant
    piece_os = {}
    for c in np.unique(comp[hard]):
        m = comp == c; b = int(Wg[m].sum(0).argmax()); Wg[m] = 0; Wg[m, b] = 1; piece_os[int(c)] = b
    # --- 4 os au plus
    order = np.argsort(-Wg, axis=1)[:, :4]; top = np.take_along_axis(Wg, order, 1); top[top < 0.01] = 0; top /= np.maximum(top.sum(1, keepdims=True), 1e-9)
    Wg4 = np.zeros_like(Wg); np.put_along_axis(Wg4, order, top, 1)
    # --- pose de liaison naturelle
    Vr = V.copy(); Nr = Nrm.copy()
    if "--pose-naturelle" in opts:
        Pfull = np.array([seg[own[b]]["P"] for b in names]); Pg_inv = np.array([np.linalg.inv(seg[CLE[b]]["P"]) for b in bones])
        idx = np.where(todo)[0]
        Bn = melange(Wfull[idx], Pfull)                                              # naturelle -> GLB, squelette complet
        SN = np.einsum("nij,nj->ni", np.linalg.inv(Bn)[:, :3, :], np.c_[V[idx], np.ones(len(idx))])   # forme en pose naturelle
        Xi = np.linalg.inv(Bn)
        for c, b in piece_os.items():                                               # pièce dure : déplacement rigide moyen (Kabsch)
            m = np.where(comp[idx] == c)[0]; a0 = V[idx[m]]; a1 = SN[m]; c0 = a0.mean(0); c1 = a1.mean(0)
            U, _, Vt = np.linalg.svd((a0 - c0).T @ (a1 - c1)); d = np.sign(np.linalg.det(Vt.T @ U.T)); R = Vt.T @ np.diag([1, 1, d]) @ U.T
            Tr = aff(R, c1 - R @ c0); SN[m] = a0 @ R.T + (c1 - R @ c0); Xi[m] = Tr
        Bg = melange(sparse.csr_matrix(Wg4[idx]), Pg_inv)                           # GLB -> naturelle, os du jeu
        X = np.linalg.inv(Bg) @ Xi                                                   # correction de la forme de repos
        Vr[idx] = np.einsum("nij,nj->ni", np.linalg.inv(Bg)[:, :3, :], np.c_[SN, np.ones(len(idx))])
        Lin = np.linalg.inv(X[:, :3, :3]).transpose(0, 2, 1); nn = np.einsum("nij,nj->ni", Lin, Nrm[idx]); Nr[idx] = nn / np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)
        d = np.linalg.norm(Vr - V, axis=1); print("forme de repos corrigée : déplacement médian %.1f mm, maximal %.1f mm" % (np.median(d[todo]) * 1000, d.max() * 1000))
        # les doublons d'une couture doivent rester confondus
        Sw = sparse.csr_matrix((np.ones(n), (wid, np.arange(n))), shape=(nw, n)); cnt = np.asarray(Sw.sum(1)).ravel(); Vr = (Sw.T @ (sparse.diags(1.0 / cnt) @ (Sw @ Vr)))
    # --- écriture au même endroit
    for p in prims:
        sl = slice(p["off"], p["off"] + len(p["V"])); w = Wg4[sl]; o = np.argsort(-w, axis=1)[:, :4]; ww = np.take_along_axis(w, o, 1); o = np.where(ww > 0, o, 0)
        glb.ecrire(p["at"]["POSITION"], Vr[sl]); glb.ecrire(p["at"]["NORMAL"], Nr[sl]); glb.ecrire(p["at"]["JOINTS_0"], o); glb.ecrire(p["at"]["WEIGHTS_0"], ww)
    glb.sauver(dst); print("écrit :", dst)
    if "--rapport" in opts:
        json.dump(dict(source=os.path.basename(src), sommets=int(n), refaits=int(todo.sum()), pieces_dures={str(k): bones[v] for k, v in piece_os.items()}, grosseur=gros,
                       influences_max=int((Wg4 > 0).sum(1).max())), open(opts["--rapport"], "w"), indent=1, ensure_ascii=False)
    if "--ref" in opts:                                                              # corps de référence en OBJ (pose du GLB), pour le regarder
        with open(opts["--ref"], "w") as f:
            for v in PT: f.write("v %.5f %.5f %.5f\n" % tuple(v))
            for fc in mh["faces"]: f.write("f " + " ".join(str(i + 1) for i in fc) + "\n")


if __name__ == "__main__": main()

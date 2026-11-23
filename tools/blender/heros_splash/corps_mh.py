"""Corps d'un héros : le corps MakeHuman (CC0) habillé aux silhouettes du dessin. Remplace les tubes (`Hero.build_body`).

Pourquoi : un corps fait de tubes collés n'a ni épaule, ni aisselle, ni hanche ; aucun réglage de poids ne rend alors
une articulation correcte. Le corps MakeHuman a la bonne topologie (deltoïde, aisselle, pli de l'aine) et des poids
peints à la main : on le met aux mesures du héros au lieu de fabriquer une forme.

Ce que fait `build(h, opts)` (numpy + scipy, sans Blender), dans le repère interne (X gauche du héros, Y haut, Z avant) :
  1. Corps de référence mis aux longueurs du squelette du jeu et posé bras en croix, comme le dessin (`segments`).
  2. Habillage : le corps est ramené à la silhouette du dessin, lue sur les anneaux déjà tracés par le script du héros
     (`loft_x`, `loft_y`, qui ne servent plus que de gabarit). Tronc et jambes : largeur et épaisseur par rangée ;
     bras : hauteur et épaisseur par colonne. Une seule courbe par membre : pas de marche au coude ni au genou.
  3. Pose de liaison : le même corps bras baissés et coudes fléchis (pose naturelle de MakeHuman, proche du repos du
     jeu), épaules non déformées. C'est dans cette pose que le maillage est lié au squelette : en jeu les bras tournent
     de 20 à 40° autour d'elle, au lieu de 80° autour des bras en croix. `relier_pose.py` l'écrit dans le GLB.
  4. Poids : ceux de MakeHuman, regroupés sur les os du jeu (aucune recherche du plus proche voisin).
  5. Texture : projection face (référence HD) et dos (planche) sur les UV de MakeHuman, cuite corps bras en croix.
  6. Subdivision (Catmull-Clark) des positions, des poids et des UV : silhouette lisse, même répartition des poids.
La tête, les mains et les pieds de MakeHuman sont retirés : le héros a déjà sa tête, ses mains et ses chaussures."""
import os
import numpy as np
from scipy import ndimage as ndi, sparse
from scipy.spatial import cKDTree
import articuler_heros as ah
from build_hero import save, glow_map


def sstep(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)


def samp(img, px, py): return np.stack([ndi.map_coordinates(img[..., c], [py, px], order=1, mode="nearest") for c in range(img.shape[2])], -1)


def uv_mh():
    """UV du corps MakeHuman : (vt, indices par coin de face), dans l'ordre des faces de `charger_mh`."""
    VT = []; FT = []; g = None
    for line in open(os.path.join(ah.MHD, "3dobjs", "base.obj"), encoding="utf-8"):
        if line.startswith("vt "): VT.append([float(x) for x in line.split()[1:3]])
        elif line.startswith("g "): g = line.split()[1]
        elif line.startswith("f ") and g == "body": FT.append([int(c.split("/")[1]) - 1 for c in line.split()[1:]])
    return np.array(VT), np.array(FT)


def joints_internes(h):
    """Articulations du squelette du jeu dans le repère interne."""
    return {b: np.array([v["head"][0], v["head"][2], -v["head"][1]], float) for b, v in h.rig["bones"].items()}


def etendue(t, r, grille, bande):
    """Étendue [lo, hi] de r le long de t, sur la grille (bandes glissantes). NaN là où il n'y a rien."""
    lo = np.full(len(grille), np.nan); hi = np.full(len(grille), np.nan)
    o = np.argsort(t); t = t[o]; r = r[o]; a = np.searchsorted(t, grille - bande); b = np.searchsorted(t, grille + bande)
    for i in range(len(grille)):
        if b[i] - a[i] >= 3: lo[i] = r[a[i]:b[i]].min(); hi[i] = r[a[i]:b[i]].max()
    return lo, hi


class Carte:
    """r' = A(t) r + B(t) : envoie l'étendue du corps sur celle du dessin le long de t, sur la zone `valide` ; au-delà,
    la valeur du bord se prolonge (le corps garde ses proportions, à l'échelle du bord)."""
    def __init__(self, t_m, r_m, t_c, r_c, valide, pas=0.004, bande=0.010, bornes=(0.6, 3.2), lissage=3.0, nom="", relief=0.0, plafond=None):
        g = np.arange(valide[0], valide[1] + pas, pas); ml, mh = etendue(t_m, r_m, g, bande * 1.4); cl, ch = etendue(t_c, r_c, g, bande)
        ok = ~np.isnan(ml) & ~np.isnan(cl)
        assert ok.sum() >= 3, "habillage %s : le corps et le dessin ne se recouvrent pas sur la zone %s" % (nom, valide)
        f = lambda v: ndi.gaussian_filter1d(np.interp(g, g[ok], v[ok]), lissage, mode="nearest")
        ml, mh, cl, ch = f(ml), f(mh), f(cl), f(ch)
        self.g = g; self.A = np.clip((ch - cl) / np.maximum(mh - ml, 1e-4), *bornes); self.B = (cl + ch) / 2 - self.A * (ml + mh) / 2

        self.centre = (ml + mh) / 2; self.etendue_corps = mh - ml
        # relief (m) : la forme ne suit le gabarit que dans ses grandes lignes (rapport lissé sur cette longueur) ; les
        # muscles, le coude, le genou restent ceux du corps. Sans cela un membre prend le profil du gabarit : un tube.
        self.Ag = np.clip(ndi.gaussian_filter1d(self.A, relief / pas, mode="nearest"), *bornes) if relief else self.A
        if plafond: self.Ag = np.minimum(self.Ag, plafond / np.maximum(self.etendue_corps, 1e-4))      # une manche qui pend bras en croix n'est pas l'épaisseur du bras

    def __call__(self, t, r): return np.interp(t, self.g, self.A) * r + np.interp(t, self.g, self.B)

    def geo(self, t, r):
        """Même largeur que le dessin, mais centrée sur le corps (donc sur les os) : le dessin n'est jamais symétrique."""
        c = np.interp(t, self.g, self.centre); return c + np.interp(t, self.g, self.Ag) * (r - c)

    def profondeur(self, t_m, z_m, k=1.0, bande=0.014, rond=False):
        """Carte d'épaisseur déduite de celle-ci : même facteur (pondéré par k) autour du milieu du corps. L'épaisseur
        du gabarit n'est pas une mesure (le dessin n'a pas de vue de profil exploitable) : on garde celle du corps."""
        c = object.__new__(Carte); lo, hi = etendue(t_m, z_m, self.g, bande); ok = ~np.isnan(lo)
        mid = ndi.gaussian_filter1d(np.interp(self.g, self.g[ok], ((lo + hi) / 2)[ok]), 3.0, mode="nearest")
        c.g = self.g; c.A = 1 + k * (self.Ag - 1)
        if rond:      # section ronde : l'épaisseur prend la hauteur habillée. Un avant-bras, bras en croix, montre son petit côté de face ;
            ep = ndi.gaussian_filter1d(np.interp(self.g, self.g[ok], (hi - lo)[ok]), 3.0, mode="nearest")      # lui donner le même facteur dans l'épaisseur l'élargissait de moitié
            c.A = np.clip(self.Ag * self.etendue_corps / np.maximum(ep, 1e-4), np.minimum(0.85, self.Ag), np.maximum(self.Ag, 1.0))
        c.Ag = c.A; c.B = (1 - c.A) * mid; c.centre = mid; return c

    def pour(self, tex): return self.__call__ if tex else self.geo

    def res(self): return "x%.2f..%.2f" % (self.Ag.min(), self.Ag.max())


def catmull_clark(F, nv):
    """Opérateur de subdivision de Catmull-Clark d'un maillage de quads : matrice creuse (nouveaux sommets x anciens)
    et nouvelles faces. Chaque coin (face, k) donne le quad [sommet, arête k, centre, arête k-1]."""
    nf = len(F); E = np.concatenate([np.stack([F[:, k], F[:, (k + 1) % 4]], 1) for k in range(4)]); Es = np.sort(E, 1)
    ue, inv, cnt = np.unique(Es, axis=0, return_inverse=True, return_counts=True); inv = inv.ravel(); ne = len(ue)
    fe = inv.reshape(4, nf).T                                                          # arête k de chaque face
    Mf = sparse.csr_matrix((np.full(nf * 4, 0.25), (np.repeat(np.arange(nf), 4), F.ravel())), shape=(nf, nv))
    Ef = sparse.csr_matrix((np.ones(nf * 4), (fe.ravel(), np.repeat(np.arange(nf), 4))), shape=(ne, nf))      # arête -> faces voisines
    Ev = sparse.csr_matrix((np.ones(ne * 2), (np.repeat(np.arange(ne), 2), ue.ravel())), shape=(ne, nv))
    bord = cnt == 1
    Me = sparse.diags(np.where(bord, 0.5, 0.25)) @ Ev + sparse.diags(np.where(bord, 0.0, 0.25)) @ (Ef @ Mf)
    # sommets : intérieur (F + 2R + (n-3)P)/n ; bord : 3/4 P + 1/8 des deux voisins du bord
    val = np.asarray(Ev.sum(0)).ravel(); vb = np.zeros(nv, bool); vb[ue[bord].ravel()] = True
    Vf = sparse.csr_matrix((np.ones(nf * 4), (F.ravel(), np.repeat(np.arange(nf), 4))), shape=(nv, nf)); nfv = np.maximum(np.asarray(Vf.sum(1)).ravel(), 1)
    Favg = sparse.diags(1.0 / nfv) @ (Vf @ Mf); Ravg = sparse.diags(1.0 / np.maximum(val, 1)) @ (Ev.T @ (sparse.diags(np.full(ne, 0.5)) @ Ev))
    n_ = np.maximum(val, 3).astype(float)
    Mi = sparse.diags(1.0 / n_) @ Favg + sparse.diags(2.0 / n_) @ Ravg + sparse.diags((n_ - 3) / n_)
    Evb = sparse.diags(bord.astype(float)) @ Ev; Nb = Evb.T @ Evb; Nb = Nb - sparse.diags(Nb.diagonal())                 # voisins le long du bord
    Mb = sparse.diags(np.full(nv, 0.75)) + sparse.diags(np.full(nv, 0.125)) @ Nb
    Mv = sparse.diags((~vb).astype(float)) @ Mi + sparse.diags(vb.astype(float)) @ Mb
    S = sparse.vstack([Mv, Me, Mf]).tocsr()
    S = sparse.diags(1.0 / np.asarray(S.sum(1)).ravel()) @ S
    F2 = np.concatenate([np.stack([F[:, k], nv + fe[:, k], np.full(nf, nv + ne) + np.arange(nf), nv + fe[:, (k - 1) % 4]], 1) for k in range(4)])
    return S, F2


def subdiv_uv(UVc):
    """UV par coin après subdivision (même ordre de faces que `catmull_clark`) : interpolation linéaire dans la face."""
    c = UVc.mean(1); out = []
    for k in range(4):
        a = UVc[:, k]; e1 = (UVc[:, k] + UVc[:, (k + 1) % 4]) / 2; e0 = (UVc[:, k] + UVc[:, (k - 1) % 4]) / 2
        out.append(np.stack([a, e1, c, e0], 1))
    return np.concatenate(out)


def segments_corps(mh, J):
    """Comme `articuler_heros.segments`, mais le tronc reste d'un bloc : la colonne MakeHuman garde ses courbures (bassin,
    creux des reins, ventre plat) au lieu d'être redressée os par os sur la colonne du jeu, qui est une ligne droite.
    Tronc : mise à l'échelle en hauteur entre le bassin et la base du cou. Cou : idem entre la base du cou et la tête."""
    H, T = mh["head"], mh["tail"]; seg = {}; aff = ah.aff
    k = (J["Neck"][1] - J["Hips"][1]) / (H["neck01"][1] - H["spine05"][1])
    Dt = np.diag([1.0, k, 1.0]); tt = np.array([J["Hips"][0], J["Hips"][1] - k * H["spine05"][1], (J["Hips"][2] + J["Neck"][2]) / 2 - (H["spine05"][2] + H["neck01"][2]) / 2])
    Ft = aff(Dt, tt); ft = lambda p: Dt @ p + tt
    kn = (J["Head"][1] - J["Neck"][1]) / (H["head"][1] - H["neck01"][1]); nb = ft(H["neck01"])
    cz = ((J["Head"][2] - nb[2]) - (H["head"][2] - H["neck01"][2])) / (J["Head"][1] - J["Neck"][1])      # la tête du jeu est plus en avant : le cou s'incline
    Dn = np.array([[1.0, 0, 0], [0, kn, 0], [0, cz * kn, 1.0]]); tn = nb - Dn @ H["neck01"]; Fn = aff(Dn, tn); fn = lambda p: Dn @ p + tn
    blocs = [("sp5", ["root", "spine05"], "spine05", "spine04"), ("sp4", ["spine04"], "spine04", "spine03"), ("sp3", ["spine03"], "spine03", "spine02"),
             ("sp2", ["spine02", "breast.L", "breast.R"], "spine02", "spine01"), ("sp1", ["spine01"], "spine01", "neck01"),
             ("nk1", ["neck01"], "neck01", "neck02"), ("nk2", ["neck02"], "neck02", "neck03"), ("nk3", ["neck03"], "neck03", "head"), ("head", ["head"], "head", None)]
    for name, bones, a, b in blocs:
        F, f = (Fn, fn) if name[:2] in ("nk", "he") else (Ft, ft); ph = f(H[a]); pt = f(H[b]) if b else f(T["head"])
        seg[name] = dict(bones=bones, F=F, P=np.eye(4), R=np.eye(3), Nh=ph, Nt=pt, Th=ph, Tt=pt, lam=1.0, axe=(pt - ph) / np.linalg.norm(pt - ph))
    tgt = {}; S = []
    for s_, G in (("L", "Left"), ("R", "Right")):
        if G + "Arm" in J:
            tgt["cl" + s_] = J[G + "Arm"]; tgt["ua" + s_] = J[G + "ForeArm"]; tgt["la" + s_] = J[G + "Hand"]
            S += [("cl" + s_, ["clavicle." + s_, "shoulder01." + s_], H["clavicle." + s_], H["upperarm01." + s_], "sp1", False),
                  ("ua" + s_, ["upperarm01." + s_, "upperarm02." + s_], H["upperarm01." + s_], H["lowerarm01." + s_], "cl" + s_, True),
                  ("la" + s_, ["lowerarm01." + s_, "lowerarm02." + s_], H["lowerarm01." + s_], H["wrist." + s_], "ua" + s_, True)]
        if G + "UpLeg" in J:
            tgt["pe" + s_] = J[G + "UpLeg"]; tgt["ul" + s_] = J[G + "Leg"]; tgt["ll" + s_] = J[G + "Foot"]
            S += [("pe" + s_, ["pelvis." + s_], H["pelvis." + s_], H["upperleg01." + s_], "sp5", False),
                  ("ul" + s_, ["upperleg01." + s_, "upperleg02." + s_], H["upperleg01." + s_], H["lowerleg01." + s_], "pe" + s_, True),
                  ("ll" + s_, ["lowerleg01." + s_, "lowerleg02." + s_], H["lowerleg01." + s_], H["foot." + s_], "ul" + s_, True)]
    for name, bones, Jh, Jt, parent, chaine in S:
        p = seg[parent]; Rp = p["R"]
        if chaine: Nh = p["Nt"]; Th = p["Tt"]
        else: Nh = (p["F"] @ np.append(Jh, 1))[:3]; Th = (p["P"] @ np.append(Nh, 1))[:3]
        Tt = tgt[name]; a = (Jt - Jh); l0 = np.linalg.norm(a); a /= l0; lam = np.linalg.norm(Tt - Th) / l0; Nt = Nh + a * l0 * lam
        D = np.eye(3) + (lam - 1.0) * np.outer(a, a); F = aff(D, Nh - D @ Jh)
        R = ah.rot_min(Rp @ (Nt - Nh), Tt - Th) @ Rp; P = aff(R, Th - R @ Nh)
        seg[name] = dict(bones=bones, F=F, P=P, R=R, Nh=Nh, Nt=Nt, Th=Th, Tt=Tt, lam=lam, axe=(Tt - Th) / np.linalg.norm(Tt - Th))
    own = {}
    for name in seg:
        for b in seg[name]["bones"]: own[b] = name
    def owner(b):
        while b is not None and b not in own: b = mh["par"][b]
        return own.get(b, "sp5")
    print("  corps de référence : tronc x%.2f en hauteur, cou x%.2f | bras x%.2f / x%.2f, jambes %s" % (k, kn, seg["uaL"]["lam"], seg["laL"]["lam"], ("x%.2f / x%.2f" % (seg["ulL"]["lam"], seg["llL"]["lam"])) if "ulL" in seg else "sans os"))
    return seg, {b: owner(b) for b in mh["names"]}


def build(h, opts=None):
    o = dict(cibles=None, cou=0.5, cou_retrait=0.92, poignet=0.5, cheville=0.5, bras_depuis=None, articulations={}, taille=4096, subdiv=1,
             fn_poids=None, depart_bras=0.012, bornes_tronc=(0.75, 1.6), bornes_membres=(0.6, 3.2), entrejambe=0.07, epaule_max=1.6, bas_tronc=None,
             aisselle=0.11, torsion=0.0, liaison=os.environ.get("BS_LIAISON", "naturelle"), bornes_jambes=None, jambes_sur=None, deroule=0.7, k_tronc=0.6, k_bras=1.0, k_jambes=1.0, reperes={},
             relief_bras=0.0, relief_jambes=0.0, bras_dessin=False, jambes_dessin=False, jambes_miroir=None, fondu_main=None, ligne_epaule=False, teinte_jambes=None, bras_max=0.17, bras_rond=False, bras_plafond=None, gants=None)
    o.update(opts or {})
    cibles = o["cibles"] or {k: v for k, v in h.c["head"]["targets"].items() if not k.startswith("head-")}
    mh = ah.charger_mh(cibles); names = mh["names"]; n = len(mh["V"])
    VT, FT = uv_mh(); faces = np.array(mh["faces"])
    J = joints_internes(h); J.update({k: np.asarray(v, float) for k, v in o["articulations"].items()})
    seg, own = segments_corps(mh, J)
    S = list(seg); si = {s: i for i, s in enumerate(S)}
    Mseg = np.zeros((len(names), len(S)))
    for i, b in enumerate(names): Mseg[i, si[own[b]]] = 1
    Ws = np.asarray(mh["W"] @ Mseg)                                                    # poids par segment (n x segments)
    Vh = np.c_[mh["V"], np.ones(n)]
    Q = {s: (Vh @ (seg[s]["P"] @ seg[s]["F"]).T)[:, :3] for s in S}                    # point « possédé par le segment s », bras en croix
    PT0 = sum(Ws[:, [si[s]]] * Q[s] for s in S)                                        # corps nu, bras en croix
    w_de = lambda pre: Ws[:, [si[s] for s in S if s[:2] in pre]].sum(1) if any(s[:2] in pre for s in S) else np.zeros(n)
    part = {p["name"]: p for p in h.parts}
    # ------------------------------------------------------------------ hauteurs : le dessin n'a pas les proportions du squelette
    # (jambes plus longues, entrejambe plus haut). Le corps garde celles du squelette, seul lien avec les animations ; on
    # fait correspondre les repères (cheville, genou, entrejambe) pour lire au bon endroit les largeurs et la texture.
    w_bras = w_de(("ua", "la")); w_jamb = w_de(("ul", "ll")); jambes = any(s[:2] == "ul" for s in S)
    milieu = (np.abs(PT0[:, 0]) < 0.02) & (w_bras < 0.1) & (PT0[:, 1] < J["Spine"][1]) & mh["ok"] & ((w_jamb < 0.6) if jambes else (PT0[:, 1] > J["Hips"][1] - 0.2))
    y_ej = float(PT0[milieu, 1].min())                                                # entrejambe du corps
    yb = [0.0]; yd = [0.0]; rp = o["reperes"]
    if jambes:
        for b, cle in (("LeftFoot", "cheville"), ("LeftLeg", "genou")):
            if cle in rp: yb.append(J[b][1]); yd.append(h.Y(rp[cle]))
    if "entrejambe" in rp: yb.append(y_ej); yd.append(h.Y(rp["entrejambe"]))
    if "taille" in rp: yb.append(rp["taille"][0]); yd.append(h.Y(rp["taille"][1]))
    y_ep = min(J[b][1] for b in ("LeftArm", "RightArm")) - 0.16; yb += [y_ep, y_ep + 3.0]; yd += [y_ep, y_ep + 3.0]
    yb = np.array(yb); yd = np.array(yd); assert (np.diff(yb) > 0).all() and (np.diff(yd) > 0).all(), ("repères de hauteur dans le désordre", yb, yd)
    gy = np.arange(0.0, y_ep + 0.5, 0.005); gphi = ndi.gaussian_filter1d(np.interp(gy, yb, yd), 4.0, mode="nearest"); gphi[0] = 0.0
    phi = lambda y: np.interp(y, gy, gphi); phi_inv = lambda y: np.interp(y, gphi, gy)
    print("  hauteurs corps -> dessin (m) :", " ".join("%.2f->%.2f" % (a, b) for a, b in zip(yb[1:-1], yd[1:-1])), "| entrejambe du corps %.2f" % y_ej)
    def nuage(noms, brut=False):
        c = np.concatenate([part[k]["P"][:, :-1].reshape(-1, 3) for k in noms if k in part])
        if not brut: c[:, 1] = phi_inv(c[:, 1])
        return c
    # ------------------------------------------------------------------ tronc : par rangée
    verticaux = [k for k in ("torse", "jambe_d", "jambe_g") if k in part]
    Cv = nuage(verticaux); Ct = nuage(["torse"]); Cb = nuage(["bras_d", "bras_g"])
    y_bas = y_ej + 0.01 if jambes else Ct[:, 1].min()
    if o["bas_tronc"] is not None: y_bas = h.Y(o["bas_tronc"])
    y_haut = min(Cb[:, 1].min() - 0.02, min(J[b][1] for b in ("LeftArm", "RightArm")) - o["aisselle"])      # sous les bras du dessin et sous l'aisselle
    mt = (w_bras + w_de(("cl",))) < 0.5
    Tx = Carte(PT0[mt, 1], PT0[mt, 0], Cv[:, 1], Cv[:, 0], (y_bas, y_haut), bornes=o["bornes_tronc"], nom="tronc (largeur)")
    Tz = Tx.profondeur(PT0[mt, 1], PT0[mt, 2], o["k_tronc"])
    print("  tronc : lu sur le dessin de Y=%.2f à %.2f m | largeur %s, épaisseur %s" % (y_bas, y_haut, Tx.res(), Tz.res()))
    def f_tronc(q, tex):
        out = q.copy(); out[:, 0] = Tx.pour(tex)(q[:, 1], q[:, 0]); out[:, 2] = Tz(q[:, 1], q[:, 2]); return out
    F = {s: f_tronc for s in S if s[:2] in ("sp", "pe", "nk", "he")}
    # ------------------------------------------------------------------ bras : par colonne ; jambes : par rangée
    bd = dict(o["bras_depuis"] or {}); haut = Ct[:, 1] > y_haut
    for cote, nom, sg in (("L", "bras_g", 1.0), ("R", "bras_d", -1.0)):
        if "ua" + cote not in seg or nom not in part: continue
        Cm = nuage([nom]); m = (w_de(("ua", "la")) > 0.5) & (sg * PT0[:, 0] > 0)
        if o["bras_dessin"]:                                                          # épaisseur lue sur le dessin lui-même, le gabarit ne sert qu'à le trouver
            Cd = contour_dessin(h, nuage([nom], brut=True), maxi=o["bras_max"])
            if Cd is not None: Cm = Cd; Cm[:, 1] = phi_inv(Cm[:, 1])
        # le long du bras aussi le dessin a ses proportions (un bras dessiné plus long que l'autre) : épaule, coude, poignet
        G = "Left" if cote == "L" else "Right"; gk = [abs(J[G + b][0]) for b in ("Arm", "ForeArm", "Hand")]
        dk = [abs(h.X(p)) for p in rp["bras"][cote]] if rp.get("bras") else gk
        gk = np.array([0.0] + gk + [gk[2] + 1.0]); dk = np.array([0.0] + dk + [dk[2] + 1.0]); assert (np.diff(dk) > 0).all(), ("repères du bras dans le désordre", dk)
        psi = lambda x, gk=gk, dk=dk: np.interp(x, gk, dk); psi_inv = lambda x, gk=gk, dk=dk: np.interp(x, dk, gk)
        Cm[:, 0] = sg * psi_inv(sg * Cm[:, 0])
        x0 = sg * h.X(bd[cote]) if cote in bd else np.abs(Ct[haut, 0]).max() + o["depart_bras"]; x1 = sg * seg["la" + cote]["Tt"][0]
        x0 = min(x0, x1 - 0.10)
        Ay = Carte(sg * PT0[m, 0], PT0[m, 1], sg * Cm[:, 0], Cm[:, 1], (x0, x1), bornes=o["bornes_membres"], nom=nom, relief=o["relief_bras"], plafond=o["bras_plafond"])
        Az = Ay.profondeur(sg * PT0[m, 0], PT0[m, 2], o["k_bras"], rond=o["bras_rond"])
        print("  %s : lu de X=%.2f à %.2f m | hauteur %s | épaisseur %s" % (nom, x0, x1, Ay.res(), Az.res()))
        def f(q, tex, sg=sg, Ay=Ay, Az=Az, psi=psi):
            out = q.copy(); out[:, 1] = Ay.pour(tex)(sg * q[:, 0], q[:, 1]); out[:, 2] = Az(sg * q[:, 0], q[:, 2])
            if tex: out[:, 0] = sg * psi(sg * q[:, 0])
            return out
        F["ua" + cote] = F["la" + cote] = f
    for cote, nom, sg in (("L", "jambe_g", 1.0), ("R", "jambe_d", -1.0)):
        if "ul" + cote not in seg or nom not in part: continue
        Cm = nuage([nom]); m = (w_de(("ul", "ll")) > 0.5) & (sg * PT0[:, 0] > 0)
        if o["jambes_dessin"]:                                                        # largeur lue sur le dessin ; jambes_miroir="L" : la jambe droite (cachée) reprend la gauche
            src = {"L": "jambe_g", "R": "jambe_d"}.get(o["jambes_miroir"], nom)
            Cd = contour_dessin(h, nuage([src], brut=True), axe=1, garde=(0.8, 1.4))
            if Cd is not None:
                if src != nom: Cd[:, 0] = -Cd[:, 0]
                Cm = Cd; Cm[:, 1] = phi_inv(Cm[:, 1])
        y1 = y_ej - 0.03; y0 = max(seg["ll" + cote]["Tt"][1], Cm[:, 1].min() + 0.01)
        Lx = Carte(PT0[m, 1], PT0[m, 0], Cm[:, 1], Cm[:, 0], (y0, y1), bornes=o["bornes_jambes"] or o["bornes_membres"], nom=nom, relief=o["relief_jambes"])
        Lz = Lx.profondeur(PT0[m, 1], PT0[m, 2], o["k_jambes"])
        print("  %s : lu de Y=%.2f à %.2f m | largeur %s" % (nom, y0, y1, Lx.res()))
        def f(q, tex, Lx=Lx, Lz=Lz):
            out = q.copy(); out[:, 0] = Lx.pour(tex)(q[:, 1], q[:, 0]); out[:, 2] = Lz(q[:, 1], q[:, 2]); return out
        F["ul" + cote] = F["ll" + cote] = f
    # ------------------------------------------------------------------ épaule (clavicule) : dessus lu sur le dessin, aisselle laissée humaine
    for s in [s for s in S if s[:2] == "cl"]:
        Th = seg[s]["Th"]; Tt = seg[s]["Tt"]; sg = 1.0 if s[2] == "L" else -1.0
        xs = np.linspace(abs(Th[0]) + 0.02, abs(Tt[0]) * 1.15, 20); tc = np.full(len(xs), np.nan); tm = np.full(len(xs), np.nan)
        m = Ws[:, si[s]] > 0.35
        for i, x in enumerate(xs):
            a = np.abs(sg * Cv[:, 0] - x) < 0.012; b = m & (np.abs(sg * Q[s][:, 0] - x) < 0.02)
            if a.sum() >= 3: tc[i] = Cv[a, 1].max()
            if b.sum() >= 2: tm[i] = Q[s][b, 1].max()
        axe_y = lambda x, Th=Th, Tt=Tt: np.interp(np.abs(x), [abs(Th[0]), abs(Tt[0])], [Th[1], Tt[1]])
        ok = ~np.isnan(tc) & ~np.isnan(tm)
        if ok.sum() >= 3 and o["epaule_max"] > 1.0:
            A = ndi.gaussian_filter1d(np.clip((tc[ok] - axe_y(xs[ok])) / np.maximum(tm[ok] - axe_y(xs[ok]), 0.01), 0.8, o["epaule_max"]), 2.0, mode="nearest"); xa = xs[ok]
        else: A = np.ones(2); xa = np.array([0.0, 1.0])
        print("  épaule %s : dessus x%.2f..%.2f" % (s[2], A.min(), A.max()))
        def f(q, tex, axe_y=axe_y, A=A, xa=xa):
            out = q.copy(); ay = axe_y(q[:, 0]); k = np.interp(np.abs(q[:, 0]), xa, A)
            out[:, 1] = ay + np.where(q[:, 1] > ay, k, 1.0) * (q[:, 1] - ay); out[:, 2] = Tz(q[:, 1], q[:, 2]); return out
        F[s] = f
    # ------------------------------------------------------------------ corps habillé, bras en croix puis pose de liaison
    D = {s: (F[s](Q[s], False) if s in F else Q[s]) for s in S}
    VT_ = sum(Ws[:, [si[s]]] * D[s] for s in S)
    VX_ = sum(Ws[:, [si[s]]] * (F[s](Q[s], True) if s in F else Q[s]) for s in S)      # même corps calé sur le dessin : sert à lire la texture
    VX_[:, 1] = phi(VX_[:, 1])
    leve = np.zeros(n)
    if o["ligne_epaule"]:                                                             # trapèze : entre le cou et l'épaule, le dessus du corps monte jusqu'à la ligne du gabarit
        for sg, G in ((1.0, "Left"), (-1.0, "Right")):                                # (le corps de base a les épaules tombantes : le cou paraît long)
            xj = abs(J[G + "Arm"][0]); xs = np.arange(0.03, xj + 0.003, 0.006); tb = np.full(len(xs), np.nan); tc = np.full(len(xs), np.nan); mt_ = (w_bras < 0.5) & mh["ok"] & (w_de(("nk", "he")) < 0.3)
            for i, x in enumerate(xs):
                a = mt_ & (np.abs(sg * VT_[:, 0] - x) < 0.008) & (VT_[:, 1] < J["Head"][1]); b = (np.abs(sg * Cv[:, 0] - x) < 0.008)
                if a.sum() >= 3: tb[i] = VT_[a, 1].max()
                if b.sum() >= 3: tc[i] = Cv[b, 1].max()
            ok = ~np.isnan(tb) & ~np.isnan(tc)
            if os.environ.get("BS_DEBUG"): print("   x", xs.round(3), "\n   corps", tb.round(3), "\n   dessin", tc.round(3))
            if ok.sum() < 4: continue
            dy = ndi.gaussian_filter1d(np.clip(np.interp(xs, xs[ok], (tc - tb)[ok]), -0.01, 0.045), 1.5, mode="nearest") * (1 - sstep((xs - (xj - 0.035)) / 0.035))
            top = np.interp(sg * VT_[:, 0], xs, np.interp(xs, xs[ok], tb[ok])); cote = (sg * VT_[:, 0] > 0.03) & (sg * VT_[:, 0] < xj)
            leve += np.where(cote, np.interp(sg * VT_[:, 0], xs, dy) * sstep((VT_[:, 1] - (top - 0.08)) / 0.08) * (1 - np.clip(w_bras * 2, 0, 1)) * (1 - np.clip(w_de(("nk", "he")) * 1.5, 0, 1)) * sstep((sg * VT_[:, 0] - 0.03) / 0.02), 0.0)
            print("  ligne d'épaule %s : dessus relevé de %.1f à %.1f cm" % (G[0], 100 * dy.min(), 100 * dy.max()))
        for A_ in (VT_, VX_): A_[:, 1] += leve
    XB = {s: np.eye(4) for s in S}; liaison = {}                                       # bras en croix -> pose de liaison, par segment
    for cote, G in (("L", "Left"), ("R", "Right")):
        if "cl" + cote not in seg: continue
        A_ = seg["cl" + cote]["P"] if o["liaison"] == "clavicule" else ah.aff(np.eye(3), seg["ua" + cote]["Th"] - seg["ua" + cote]["Nh"])
        for s in ("ua" + cote, "la" + cote): XB[s] = A_ @ np.linalg.inv(seg[s]["P"])
        for b, s in ((G + "Arm", "ua" + cote), (G + "ForeArm", "la" + cote), (G + "Hand", "la" + cote)):
            if b in h.B: liaison[b] = XB[s].tolist()
    VB_ = sum(Ws[:, [si[s]]] * (np.c_[D[s], np.ones(n)] @ XB[s].T)[:, :3] for s in S); VB_[:, 1] += leve
    # ------------------------------------------------------------------ découpe : tête, mains, pieds
    base = lambda b: b.split(".")[0]
    est_main = np.array([base(b) == "wrist" or base(b).startswith("metacarpal") or base(b).startswith("finger") for b in names], float)
    est_pied = np.array([base(b) == "foot" or base(b).startswith("toe") for b in names], float)
    est_cou = np.array([own[b] == "head" for b in names], float)                      # le cou reste : seule la tête est retirée
    w_main = np.asarray(mh["W"] @ est_main).ravel(); w_pied = np.asarray(mh["W"] @ est_pied).ravel(); w_cou = np.asarray(mh["W"] @ est_cou).ravel()
    ote = (w_main > o["poignet"]) | (w_pied > o["cheville"]) | (w_cou > o["cou"]) | ~mh["ok"]
    gardees = ~ote[faces].any(1)
    if o["cou_retrait"] != 1.0:                                                       # haut du cou gardé : resserré, la tête du héros passe par-dessus
        k = 1 - (1 - o["cou_retrait"]) * sstep(w_cou / max(o["cou"], 1e-3)); cxz = np.array([J["Neck"][0], J["Neck"][2]])
        for A_ in (VT_, VB_, VX_): A_[:, [0, 2]] = cxz + (A_[:, [0, 2]] - cxz) * k[:, None]
    Fk = faces[gardees]; FTk = FT[gardees]
    used = np.unique(Fk); remap = -np.ones(n, int); remap[used] = np.arange(len(used))
    V = VT_[used]; VBv = VB_[used]; VX = VX_[used]; Fq = remap[Fk]
    # ------------------------------------------------------------------ poids sur les os du jeu
    bones = list(h.B)
    Mg = ah.table_os(mh, J, seg, bones); Wg = np.asarray(mh["W"] @ Mg); tous = used; used = slice(None)      # d'abord sur tout le corps : la main reprend ces poids
    if o["jambes_sur"]:                                                               # héros sans os de jambe (robe) : cuisse et tibia suivent deux os donnés
        haut = np.array([base(b).startswith("upperleg") for b in names], float); bas_ = np.array([base(b).startswith("lowerleg") or base(b) == "foot" or base(b).startswith("toe") for b in names], float)
        wu = np.asarray(mh["W"] @ haut).ravel()[used]; wl = np.asarray(mh["W"] @ bas_).ravel()[used]; ih = bones.index("Hips")
        Wg[:, ih] = np.maximum(Wg[:, ih] - wu - wl, 0); Wg[:, bones.index(o["jambes_sur"][0])] += wu; Wg[:, bones.index(o["jambes_sur"][1])] += wl
    if o["torsion"]:                                                                  # pas d'os de torsion dans le squelette du jeu : la moitié basse de l'avant-bras
        for G, c in (("Left", "L"), ("Right", "R")):                                   # suit en partie la main, pour que la rotation du poignet se répartisse au lieu de vriller la peau
            if G + "Hand" not in bones or "lowerarm02." + c not in names: continue
            w2 = np.asarray(mh["W"][:, names.index("lowerarm02." + c)].todense()).ravel()[used] * o["torsion"]
            w2 = np.minimum(w2, Wg[:, bones.index(G + "ForeArm")]); Wg[:, bones.index(G + "ForeArm")] -= w2; Wg[:, bones.index(G + "Hand")] += w2
    used = tous; Wa = Wg / np.maximum(Wg.sum(1, keepdims=True), 1e-9); Wg = Wg[used]
    if o["fn_poids"]: Wg = o["fn_poids"](h, V, Wg)
    Wg /= np.maximum(Wg.sum(1, keepdims=True), 1e-9)
    # ------------------------------------------------------------------ UV et atlas (cuit sur le corps bras en croix)
    T = int(o["taille"]); marge = 8; bas = 96
    uvk = VT[FTk]; lo = uvk.reshape(-1, 2).min(0); hi = uvk.reshape(-1, 2).max(0); k = min((T - 2 * marge) / (hi[0] - lo[0]), (T - bas - 2 * marge) / (hi[1] - lo[1]))
    px = np.stack([marge + (uvk[..., 0] - lo[0]) * k, marge + (hi[1] - uvk[..., 1]) * k], -1)      # pixels d'atlas (y vers le bas)
    UVc = np.stack([px[..., 0] / T, 1 - px[..., 1] / T], -1).astype(np.float32)
    tl = {}; x = marge
    for nm in h.tiles: tl[nm] = (x, T - bas + 16); x += 72
    h.tile_uv = {nm: ((tx + 32) / T, 1 - (ty + 32) / T) for nm, (tx, ty) in tl.items()}
    wm = w_main[used].copy(); wj = w_jamb[used].copy(); wb_ = w_bras[used].copy()
    for _ in range(int(o["subdiv"])):
        Sd, F2 = catmull_clark(Fq, len(V)); V = Sd @ V; VBv = Sd @ VBv; VX = Sd @ VX; Wg = Sd @ Wg; wm = Sd @ wm; wj = Sd @ wj; wb_ = Sd @ wb_; UVc = subdiv_uv(UVc); Fq = F2
    tris = np.concatenate([Fq[:, [0, 1, 2]], Fq[:, [0, 2, 3]]]); tuv = np.concatenate([UVc[:, [0, 1, 2]], UVc[:, [0, 2, 3]]])
    N = normales(V, tris)
    Lk = deroule(h, VX, np.asarray(Wg), o["deroule"])
    pos, nrm, fait, lk = raster(VX, N, tris, tuv, T, np.c_[Lk, wm, wj, wb_])
    fxp, fyp = h.front_px(lk[..., 0], lk[..., 1]); bxp, byp = h.back_px(lk[..., 2], lk[..., 3])
    wf = np.maximum(nrm[..., 2], 0) ** 1.5 + 0.03; wb = np.maximum(-nrm[..., 2], 0) ** 1.5 + 0.03
    atlas = (wf[..., None] * h.front_tex(fxp, fyp) + wb[..., None] * samp(h.Ac, bxp, byp)) / (wf + wb)[..., None]
    if h.c.get("no_skin"): atlas = sans_peau(h, atlas, pos)
    if o["fondu_main"]:                                                               # la main est d'une seule teinte : l'avant-bras y arrive en fondu, sans marche de couleur au poignet
        teinte = h.tiles[o["fondu_main"]].reshape(-1, 3).mean(0); kf = sstep((lk[..., 4] - 0.15) / 0.55)[..., None]; atlas = atlas * (1 - kf) + teinte * kf
    if o["teinte_jambes"]:      # jambes cachées sur le dessin (robe, cape) : la projection y peignait le tissu. Teinte unie : haut au-dessus du genou, bas en dessous
        tj = o["teinte_jambes"]; col = lambda c: (h.tiles[c].reshape(-1, 3).mean(0) if isinstance(c, str) else np.array(c, np.float32))
        kg = sstep((pos[..., 1] - (tj["genou"] - 0.03)) / 0.06)[..., None]; teinte = col(tj["bas"]) * (1 - kg) + col(tj["haut"]) * kg
        kj = sstep((lk[..., 5] - 0.35) / 0.3)[..., None]; atlas = atlas * (1 - kj) + teinte * kj
    for cote, (px0, teinte) in (o["gants"] or {}).items():      # gant long : de px0 (px de planche) jusqu'à la main, l'avant-bras prend la teinte du gant
        sg = 1.0 if cote == "L" else -1.0; col = h.tiles[teinte].reshape(-1, 3).mean(0) if isinstance(teinte, str) else np.array(teinte, np.float32)
        kg = (sstep((sg * pos[..., 0] - abs(h.X(px0))) / 0.012) * sstep((lk[..., 6] - 0.4) / 0.2))[..., None]; atlas = atlas * (1 - kg) + col * kg
    atlas = atlas * h.c.get("body_gain", 1.0)
    for nm, (tx, ty) in tl.items(): atlas[ty:ty + 64, tx:tx + 64] = h.tiles[nm]
    save(atlas, h.out + "/atlas.png"); save(glow_map(atlas) * h.c.get("glow", 1.0), h.out + "/atlas_emission.png")
    lum = atlas.mean(2); hp = ndi.gaussian_filter(lum, 1.0) - ndi.gaussian_filter(lum, 10)      # plis et coutures lus sur le dessin
    gy_, gx_ = np.gradient(hp * 6.0); nm_ = np.stack([-gx_, gy_, np.ones_like(hp)], -1); nm_ /= np.linalg.norm(nm_, axis=-1, keepdims=True)
    save(nm_ * 0.5 + 0.5, h.out + "/atlas_n.png")
    Wg = np.asarray(Wg); Wg /= np.maximum(Wg.sum(1, keepdims=True), 1e-9)
    h.corps = dict(V=V, VB=VBv, VX=VX, F=Fq, W=Wg, N=N, tris=tris, J=J, arbre=cKDTree(V), arbre_dessin=cKDTree(VX), XB=XB, seg=seg,
                   mh_VX=VX_, mh_ote=ote, mh_W=Wa)                                    # corps entier avant découpe (indices MakeHuman) : la main s'y raccorde
    d = np.linalg.norm(V - VX, axis=1); print("  écart dessin / os : médian %.1f cm, maximal %.1f cm" % (np.median(d) * 100, d.max() * 100))
    h.liaison = liaison
    h.add_piece("corps", V, Fq, UVc, Wg, "atlas", smooth=True, arrays=dict(VB=h.toB(VBv).astype(np.float32)))
    print("corps MakeHuman : %d sommets, %d faces | atlas %d" % (len(V), len(Fq), T))
    return h.corps


def contour_dessin(h, Cm, axe=0, pas=0.004, fin=0.0015, retrait=0.0025, garde=None, maxi=None):
    """Contour d'un membre relevé sur le dessin de face. axe=0 : membre horizontal (bras en croix), une bande par colonne ;
    axe=1 : membre vertical (jambe), une bande par rangée. Pour chaque tranche, la bande de personnage qui contient le
    gabarit. garde=(mini, maxi) : hors de ces rapports de largeur avec le gabarit (lame, pan de tissu collé au membre), la
    tranche garde le gabarit ; sans garde, elle est ignorée. Renvoie un nuage (x, y, 0) ou None si rien de net.
    Un gabarit tracé à la main est approximatif : trop large il donne des membres épais et fait lire le fond du dessin,
    trop étroit des membres grêles."""
    r_ = 1 - axe; ts = np.arange(Cm[:, axe].min(), Cm[:, axe].max() + pas, pas); lo_g, hi_g = etendue(Cm[:, axe], Cm[:, r_], ts, pas * 2)
    pts = []; lus = 0; ep = []
    for t, a, b in zip(ts, lo_g, hi_g):
        if np.isnan(a): continue
        hh = (b - a) / 2; rc = (a + b) / 2; rs = np.arange(a - hh - 0.02, b + hh + 0.02, fin); tt = np.full(len(rs), t)
        fx, fy = h.front_px(tt, rs) if axe == 0 else h.front_px(rs, tt); fg = h.front_fg(fx, fy)
        i0 = int(np.argmin(np.abs(rs - rc))); bande = None
        if not fg[i0]:                                                                # centre du gabarit hors du dessin : bande la plus proche
            k = np.where(fg)[0]
            if len(k) and abs(rs[k[np.argmin(np.abs(k - i0))]] - rc) <= hh: i0 = int(k[np.argmin(np.abs(k - i0))])
            else: i0 = -1
        if i0 >= 0:
            i = i0; j = i0
            while i > 0 and fg[i - 1]: i -= 1
            while j < len(fg) - 1 and fg[j + 1]: j += 1
            if i > 0 and j < len(fg) - 1 and rs[j] - rs[i] > 2 * retrait + 0.01: bande = (rs[i] + retrait, rs[j] - retrait)      # sinon elle sort de la fenêtre : le membre touche autre chose
        if bande is not None and maxi is not None and bande[1] - bande[0] > maxi: bande = None      # plus large qu'un membre : il touche le torse ou une sangle
        if bande is not None and garde is not None and not (garde[0] <= (bande[1] - bande[0]) / (b - a) <= garde[1]): bande = None
        if bande is None and garde is None: continue
        if bande is None: bande = (a, b)
        else: lus += 1; ep.append(bande[1] - bande[0])
        pts += [[t, bande[0], 0.0], [t, bande[1], 0.0]] if axe == 0 else [[bande[0], t, 0.0], [bande[1], t, 0.0]]
    if lus < 12: print("  contour du dessin : trop peu de tranches nettes, gabarit conservé"); return None
    print("  contour du dessin : %d tranches lues sur %d, largeur %.1f à %.1f cm (gabarit %.1f à %.1f)" % (lus, int((~np.isnan(lo_g)).sum()), 100 * min(ep), 100 * max(ep), 100 * np.nanmin(hi_g - lo_g), 100 * np.nanmax(hi_g - lo_g)))
    return np.array(pts)


def vers_os(h, P):
    """Point placé d'après le dessin -> même point sur le corps centré sur les os (déplacement du corps le plus proche)."""
    c = h.corps; P = np.asarray(P, float); _, i = c["arbre_dessin"].query(P.reshape(-1, 3), k=4)
    return P + (c["V"][i] - c["VX"][i]).mean(1).reshape(P.shape)


def appui(h, P, N, marge=0.0, lissage=2.0):
    """Recul (m, le long de N) à donner à une surface P posée sur le gabarit pour qu'elle ne passe pas sous le corps.
    P, N : grilles (..., 3). Renvoie une grille de décalages >= 0, lissée."""
    c = h.corps; d, i = c["arbre"].query(P.reshape(-1, 3))
    s = ((c["V"][i] - P.reshape(-1, 3)) * N.reshape(-1, 3)).sum(1).reshape(P.shape[:-1]) + marge
    s = np.where(d.reshape(P.shape[:-1]) < 0.08, np.maximum(s, 0.0), 0.0)
    return ndi.maximum_filter(ndi.gaussian_filter(s, lissage), 3) if s.ndim == 2 else s


def os_du_corps(h, P, noms=None):
    """Poids moyens du corps sous un nuage de points (pour qu'une pièce dure suive l'os de la zone qu'elle couvre)."""
    c = h.corps; _, i = c["arbre"].query(np.asarray(P).reshape(-1, 3)); w = c["W"][i].mean(0)
    return {h.B[k]: float(v) for k, v in enumerate(w) if v > 0.02 and (noms is None or h.B[k] in noms)}


def normales(V, tris):
    N = np.zeros_like(V); fn = np.cross(V[tris[:, 1]] - V[tris[:, 0]], V[tris[:, 2]] - V[tris[:, 0]])
    for k in range(3): np.add.at(N, tris[:, k], fn)
    return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)


def deroule(h, VX, W, m):
    """Où lire le dessin pour chaque sommet : (x, y) vue de face puis (x, y) vue de dos, en mètres.
    Une projection droite étire la texture sur le dessus et le dessous des bras et sur les côtés des jambes (ce que la
    caméra du jeu, en plongée, regarde le plus). Autour de chaque membre on déroule donc le demi-tour vu par le dessin :
    part m en angle régulier, le reste en projection droite."""
    out = np.stack([VX[:, 0], VX[:, 1], VX[:, 0], VX[:, 1]], 1); reste = np.ones(len(VX)); acc = np.zeros_like(out)
    g_ = lambda phi: (1 - m) * np.sin(phi) + m * (2 * phi / np.pi)
    for noms, axe in ((("LeftArm", "LeftForeArm", "LeftHand"), 0), (("RightArm", "RightForeArm", "RightHand"), 0), (("LeftUpLeg", "LeftLeg", "LeftFoot"), 1), (("RightUpLeg", "RightLeg", "RightFoot"), 1)):
        cols = [h.B.index(b) for b in noms if b in h.B]
        if not cols: continue
        w = W[:, cols].sum(1); sel = w > 0.5
        if sel.sum() < 50: continue
        r = 1 - axe; t = VX[:, axe]; g = np.arange(t[sel].min(), t[sel].max() + 0.006, 0.006)
        def milieu(k):
            lo, hi = etendue(t[sel], VX[sel, k], g, 0.012); ok = ~np.isnan(lo); f = lambda v: ndi.gaussian_filter1d(np.interp(g, g[ok], v[ok]), 2.0, mode="nearest")
            lo, hi = f(lo), f(hi); return np.interp(t, g, (lo + hi) / 2), np.maximum(np.interp(t, g, (hi - lo) / 2), 1e-3)
        rc, rr = milieu(r); zc, zr = milieu(2)
        a = (VX[:, r] - rc) / rr; b = (VX[:, 2] - zc) / zr
        pf = np.clip(np.arctan2(a, np.maximum(b, 0)), -np.pi / 2, np.pi / 2); pb = np.clip(np.arctan2(a, np.maximum(-b, 0)), -np.pi / 2, np.pi / 2)
        L = out.copy(); L[:, r] = rc + rr * 0.97 * g_(pf); L[:, 2 + r] = rc + rr * 0.97 * g_(pb)      # 0.97 : on ne lit pas le liseré du contour
        acc += w[:, None] * L; reste -= w
    return acc + np.maximum(reste, 0)[:, None] * out


def raster(V, N, tris, tuv, T, A=None):
    """Position et normale du corps à chaque pixel de l'atlas (triangles rastérisés dans l'espace UV), bords dilatés."""
    pos = np.zeros((T, T, 3), np.float32); nrm = np.zeros((T, T, 3), np.float32); done = np.zeros((T, T), bool)
    att = None if A is None else np.zeros((T, T, A.shape[1]), np.float32)
    Q = tuv * [T, -T] + [0, T]
    for i, tr in enumerate(tris):
        q = Q[i]; x0, y0 = np.floor(q.min(0)).astype(int); x1, y1 = np.ceil(q.max(0)).astype(int)
        x0 = max(x0, 0); y0 = max(y0, 0); x1 = min(x1, T - 1); y1 = min(y1, T - 1)
        if x1 < x0 or y1 < y0: continue
        a, b, c = q; d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-12: continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        l1 = ((b[1] - c[1]) * (xs - c[0]) + (c[0] - b[0]) * (ys - c[1])) / d; l2 = ((c[1] - a[1]) * (xs - c[0]) + (a[0] - c[0]) * (ys - c[1])) / d; l3 = 1 - l1 - l2
        m = (l1 >= -0.02) & (l2 >= -0.02) & (l3 >= -0.02)
        if not m.any(): continue
        L = np.stack([l1[m], l2[m], l3[m]], 1); xi = np.floor(xs[m]).astype(int); yi = np.floor(ys[m]).astype(int)
        pos[yi, xi] = L @ V[tr]; nrm[yi, xi] = L @ N[tr]; done[yi, xi] = True
        if att is not None: att[yi, xi] = L @ A[tr]
    idx = ndi.distance_transform_edt(~done, return_distances=False, return_indices=True)
    nrm = nrm[idx[0], idx[1]]; nrm /= np.maximum(np.linalg.norm(nrm, axis=2, keepdims=True), 1e-9)
    if att is not None: return pos[idx[0], idx[1]], nrm, done, att[idx[0], idx[1]]
    return pos[idx[0], idx[1]], nrm, done


def sans_peau(h, tile_, pos):
    """Le cou ou le visage vus « par-dessus » l'épaule ne doivent pas teinter le vêtement (repris de build_body)."""
    r_, g_, b_ = tile_[..., 0], tile_[..., 1], tile_[..., 2]; mx_ = tile_.max(2); sat_ = (mx_ - tile_.min(2)) / np.maximum(mx_, 1e-4)
    sk = (r_ > g_ * 1.15) & (g_ > b_ * 1.05) & (sat_ > h.c.get("skin_sat", 0.42)) & (r_ > 0.25)
    neckY = h.rig["bones"]["Neck"]["head"][2]; sk &= pos[..., 1] > neckY - h.c.get("no_skin_dy", 0.05)
    sk &= np.abs(pos[..., 0]) < h.c.get("no_skin_dx", 0.16)
    if not sk.any(): return tile_
    sk = ndi.binary_dilation(sk, iterations=3); keep_ = (~sk).astype(np.float32)
    for _ in range(4):
        num = np.stack([ndi.gaussian_filter(tile_[..., c] * keep_, 12) for c in range(3)], -1); den = ndi.gaussian_filter(keep_, 12)[..., None]
        tile_ = np.where(sk[..., None], num / np.maximum(den, 1e-4), tile_)
    print("  peau retirée près du cou sur %.2f %% de l'atlas" % (100 * float(sk.mean())))
    return tile_

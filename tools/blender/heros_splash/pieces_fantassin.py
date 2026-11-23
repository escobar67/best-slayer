"""Habits et pièces du Fantassin, modélisés en relief d'après le splash art `design/art/f4-le-deserteur-v3-corruption.png` :
épaulière de pierre, cape en lambeaux, bottes à semelle crantée, sangles, ceintures, boucles, plaques de cuir, bandages.

    python3 pieces_fantassin.py <dossier du héros>      # après run9_fantassin.py (qui l'appelle lui-même)

Tout est dessiné sur le corps en pose de liaison (bras baissés) avec `habits_fb.Atelier`. Repère interne : X vers la gauche
du héros, Y vers le haut, Z vers l'avant, en mètres."""
import math, os, sys, numpy as np
from scipy import ndimage as ndi
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import habits_fb as hb
from habits_fb import sstep, unit, sauver, bruit, carte_normale
RAD = math.radians
TRONC = ["Hips", "Spine", "Spine1", "Spine2", "LeftShoulder", "RightShoulder"]
BAS = TRONC + ["LeftUpLeg", "RightUpLeg"]
CYAN = np.array([0.20, 0.95, 0.92])


def fissures(rng, T, n, long_=0.5, jit=0.35, ep=3):
    """Lignes brisées (fissures) : masque flottant T x T."""
    import cv2
    m = np.zeros((T, T), np.uint8)
    for _ in range(n):
        p = rng.uniform(0.1, 0.9, 2) * T; a = rng.uniform(0, 6.28); pts = [p.copy()]
        for _k in range(int(long_ * 14)):
            a += rng.uniform(-jit, jit) * 2.2; p = p + np.array([math.cos(a), math.sin(a)]) * T * 0.045; pts.append(p.copy())
            if rng.uniform() < 0.25:
                b = a + rng.choice([-1, 1]) * rng.uniform(0.6, 1.2); q = p + np.array([math.cos(b), math.sin(b)]) * T * rng.uniform(0.04, 0.10)
                cv2.line(m, tuple(int(v) for v in p), tuple(int(v) for v in q), 255, max(1, ep - 1), cv2.LINE_AA)
        cv2.polylines(m, [np.array(pts, np.int32)], False, 255, ep, cv2.LINE_AA)
    return m.astype(np.float32) / 255


# ------------------------------------------------------------------------------------------------ textures
def tex_pierre(out, T=1024):
    """Pierre taillée : grain, éclats sombres, taches de rouille, fines fissures noires. Teinte mi-sombre : le rendu du jeu
    (contour, lumière de bord) l'éclaircit beaucoup, une pierre claire y sort blanche."""
    rng = np.random.default_rng(11); g = 0.035 * bruit(rng, (T, T), 2) + 0.05 * bruit(rng, (T, T), 8) + 0.08 * bruit(rng, (T, T), 40)
    img = np.array([0.43, 0.42, 0.405]) * (1 + g[..., None]); piq = ndi.gaussian_filter((rng.uniform(size=(T, T)) > 0.9992).astype(np.float32), 1.8) * 26
    img = img * (1 - np.clip(piq, 0, 0.75)[..., None]); ta = np.clip(bruit(rng, (T, T), 26) - 1.1, 0, 1); img = img * (1 - 0.7 * ta[..., None]) + np.array([0.36, 0.20, 0.12]) * 0.7 * ta[..., None]
    noir = ndi.gaussian_filter(fissures(rng, T, 16, 0.45, ep=2), 0.8); img = img * (1 - 0.8 * np.clip(noir * 1.5, 0, 1)[..., None])
    h = g * 6 - piq * 0.5 - noir * 2.0; sauver(img, out + "/pierre.png"); sauver(carte_normale(ndi.gaussian_filter(h, 0.8), 2.0), out + "/pierre_n.png")
    return dict(albedo="pierre.png", normal="pierre_n.png", normal_strength=1.0, rough=0.88, spec=0.2)
def tex_cape(out, T=1024):
    """Toile bleu-vert usée : trame, plis verticaux, usure violacée vers le bas, veines turquoise lumineuses."""
    rng = np.random.default_rng(4); g = 0.05 * bruit(rng, (T, T), 1.5, False) + 0.06 * bruit(rng, (T, T), 6, False) + 0.10 * bruit(rng, (T, T), 30, False)
    plis = 0.16 * bruit(rng, (1, T), 9)[0][None, :] * np.ones((T, 1)); fil = 0.03 * np.sin(np.arange(T) * 0.9)[None, :] + 0.03 * np.sin(np.arange(T) * 0.9)[:, None]
    haut = np.linspace(1, 0, T)[:, None]                                                # v = 1 en haut de la cape
    img = np.array([0.036, 0.098, 0.112]) * (1 + g + fil + plis)[..., None] * (0.72 + 0.38 * haut[..., None])      # bleu-vert sombre et terne : dans l'arène (lumière bleue) une toile plus claire vire au bleu vif
    use_ = np.clip(bruit(rng, (T, T), 14, False) * 0.9 - 0.2, 0, 1) * (1 - haut); img = img * (1 - 0.55 * use_[..., None]) + np.array([0.20, 0.09, 0.17]) * 0.55 * use_[..., None]
    cy = fissures(rng, T, 3, 0.8, jit=0.22, ep=1); halo = ndi.gaussian_filter(cy, 4) * 1.0; trait = ndi.gaussian_filter(cy, 0.7)
    img = img + CYAN * np.clip(halo * 0.25 + trait, 0, 1)[..., None] * 0.7
    sauver(img, out + "/cape.png"); sauver(np.clip((trait + halo * 0.2)[..., None] * CYAN, 0, 1), out + "/cape_emission.png")
    sauver(carte_normale(ndi.gaussian_filter((plis + g) * 5, 1.0), 1.5), out + "/cape_n.png")
    return dict(albedo="cape.png", emission="cape_emission.png", emit=1.0, normal="cape_n.png", normal_strength=0.8, rough=0.95, spec=0.1)


# ------------------------------------------------------------------------------------------------ corps sous les habits
def affiner_corps(out):
    """Le corps est calé sur la silhouette de la planche, bandages, gantelet et bottes compris. Poser de vrais volumes par-dessus
    doublait l'épaisseur : avant-bras en boudin, gantelet en bouée, bottes énormes (retour de Juan David, 2026-11-23). Ici le
    corps retrouve sa taille nue là où une pièce modelée le recouvre : avant-bras effilés vers le poignet, bras un peu plus
    secs, bas des jambes rentré dans les bottes, mollet gauche serré sous le bandage. Écrit corps.npz (l'original reste dans
    corps_brut.npz, relu à chaque passage : la retouche ne se cumule pas)."""
    import shutil
    brut = os.path.join(out, "corps_brut.npz"); p = os.path.join(out, "corps.npz"); c = dict(np.load(p))
    if "affine" in c: c = dict(np.load(brut))
    else: shutil.copy(p, brut)
    at = hb.Atelier(out); B = at.B; W = c["W"].astype(float); toI = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1).astype(float); toB = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1)
    V0 = toI(c["V"]); V = V0.copy(); w_de = lambda *os_: W[:, [B.index(b) for b in os_]].sum(1); JT = at.JT
    def effile(A, Bq, w, ts, fs):
        a = unit(Bq - A); L = np.linalg.norm(Bq - A); t = ((V - A) @ a) / L; axe = A + np.outer(t * L, a); k = 1 + w * (np.interp(t, ts, fs) - 1); return axe + (V - axe) * k[:, None]
    for c_, av in (("Left", [0.94, 0.90, 0.84, 0.80, 0.80]), ("Right", [0.92, 0.76, 0.62, 0.56, 0.56])):      # à droite la planche dessinait le gantelet
        V = effile(JT[c_ + "Arm"], JT[c_ + "ForeArm"], w_de(c_ + "Arm"), [0.15, 0.45, 1.0], [1.0, 0.92, 0.94])
        V = effile(JT[c_ + "ForeArm"], JT[c_ + "Hand"], w_de(c_ + "ForeArm", c_ + "Hand"), [0.0, 0.3, 0.6, 0.9, 1.2], av)
    # Poignets : le corps (et la base des mains, raccordée au corps) gardait la largeur du gantelet et des bandages dessinés,
    # 10 x 16 cm à droite : mains en moufle. Section ramenée à celle d'un poignet (ovale, paume vers le bas bras en croix).
    def poignet(P, c_, w=None, pli=1.0):      # pli : où tombe le pli du poignet de la main, en fraction de l'avant-bras (le squelette n'est pas symétrique, les mains si)
        A, Bq = JT[c_ + "ForeArm"], JT[c_ + "Hand"]; L = np.linalg.norm(Bq - A); a = (Bq - A) / L; t = ((P - A) @ a) / L; axe = A + np.outer(t * L, a); rad = P - axe
        up = unit(np.array([0, 1.0, 0]) - a[1] * a); av = np.cross(a, up); ts = [0.35, 0.60, 0.85 + (pli - 1), pli, pli + 0.06, pli + 0.16, pli + 0.26]
        ay = np.interp(t, ts, [0.060, 0.040, 0.028, 0.0235, 0.0245, 0.034, 0.2]); az = np.interp(t, ts, [0.060, 0.044, 0.035, 0.031, 0.033, 0.046, 0.2])
        e = np.sqrt(((rad @ up) / ay) ** 2 + ((rad @ av) / az) ** 2); k = np.where((e > 1) & (t > 0.35) & (t < pli + 0.26), 1 / np.maximum(e, 1e-9), 1.0)
        return axe + rad * (1 + (1.0 if w is None else w) * (k - 1))[:, None]
    for c_ in ("Left", "Right"):
        pm = os.path.join(out, "main_%s.npz" % c_[0].lower()); m = dict(np.load(pm)); Pm = toI(m["V"]); A, Bq = JT[c_ + "ForeArm"], JT[c_ + "Hand"]; L = np.linalg.norm(Bq - A)
        pli = float((((Pm - A) @ (Bq - A)) / L).min() + 0.048) / L                      # la pièce de la main commence 4,8 cm avant son pli de poignet
        V = poignet(V, c_, w_de(c_ + "ForeArm", c_ + "Hand"), pli); m["V"] = toB(poignet(Pm, c_, None, pli)).astype(m["V"].dtype); np.savez_compressed(pm, **m)
    for c_, serre in (("Left", 0.066), ("Right", None)):
        A, Bq = JT[c_ + "Leg"], JT[c_ + "Foot"]; a = unit(Bq - A); w = w_de(c_ + "Leg", c_ + "Foot"); t = (V - A) @ a; axe = A + np.outer(t, a); rad = V - axe; r = np.linalg.norm(rad, axis=1); y = V[:, 1]
        cap = np.full(len(V), 9.0)
        if serre: cap = np.where(y < 0.50, serre + (9.0 - serre) * sstep((y - 0.47) / 0.05), cap)          # mollet serré par le bandage
        cap = np.minimum(cap, 0.050 + (9.0 - 0.050) * sstep((y - 0.335) / 0.05))                              # bas de jambe dans la botte
        k = np.where(r > cap, cap / np.maximum(r, 1e-9), 1.0); V = axe + rad * (1 + w * (k - 1))[:, None]
    M = np.einsum("nb,bij->nij", W / np.maximum(W.sum(1, keepdims=True), 1e-9), at.XB)[:, :3, :3]
    c["VB"] = (c["VB"] + toB(np.einsum("nij,nj->ni", M, V - V0))).astype(c["VB"].dtype); c["V"] = toB(V).astype(c["V"].dtype); c["affine"] = np.array(1)
    np.savez_compressed(p, **c); print("corps affiné : %d sommets déplacés, jusqu'à %.1f cm" % (int((np.linalg.norm(V - V0, axis=1) > 1e-4).sum()), 100 * np.linalg.norm(V - V0, axis=1).max()))


# ------------------------------------------------------------------------------------------------ mains
def ombrer_mains(out, peau=(0.57, 0.41, 0.35)):
    """Les mains sortaient d'une seule couleur, sans rien qui sépare les doigts : une masse rose sans forme. Chaque sommet
    reçoit une teinte d'après le relief (creux entre les doigts, plis, paume refermée plus sombres ; phalanges et bouts
    des doigts plus chauds), lue dans une petite texture en dégradé : matériau `mains`."""
    from scipy.spatial import cKDTree
    import json
    T = 64; u = np.linspace(0, 1, T)[None, :, None]; v = np.linspace(0, 1, T)[:, None, None]; base = np.array(peau); sombre = base * np.array([0.42, 0.36, 0.36]); chaud = base * np.array([1.10, 0.86, 0.82])
    img = (sombre + (base * 1.05 - sombre) * u ** 0.9) * (1 - 0.6 * v) + chaud * (0.55 + 0.5 * u) * 0.6 * v; sauver(img[::-1], os.path.join(out, "mains.png"))      # v = 0 en bas de l'image
    for n in ("main_l", "main_r"):
        p = os.path.join(out, n + ".npz"); m = dict(np.load(p)); V = m["V"].astype(float); F = m["F"]; nv = len(V)
        tris = np.concatenate([F[:, [0, 1, 2]], F[F[:, 3] >= 0][:, [0, 2, 3]]]); fn = np.cross(V[tris[:, 1]] - V[tris[:, 0]], V[tris[:, 2]] - V[tris[:, 0]]); N = np.zeros((nv, 3))
        for k in range(3): np.add.at(N, tris[:, k], fn)
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
        if ((V - V.mean(0)) * N).sum() < 0: N = -N
        tr = cKDTree(V); occ = np.zeros(nv)
        for r, poids in ((0.012, 0.5), (0.028, 0.5)):                                   # part du voisinage qui passe devant le sommet : creux et plis
            for i, vo in enumerate(tr.query_ball_point(V, r)):
                d = V[vo] - V[i]; h_ = d @ N[i]; occ[i] += poids * float((h_ > 0.0015).mean())
        A = np.zeros((nv, nv), bool); e = np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]]); A[e[:, 0], e[:, 1]] = A[e[:, 1], e[:, 0]] = True; deg = np.maximum(A.sum(1), 1)
        lis = lambda x: (A @ x) / deg[:, None] if x.ndim > 1 else (A @ x) / deg
        Vs = V.copy()
        for _ in range(4): Vs = 0.5 * Vs + 0.5 * lis(Vs)
        bosse = ((V - Vs) * N).sum(1)                                                   # > 0 : phalange, bout de doigt ; < 0 : pli
        occ = lis(lis(occ)); ton = np.clip(1.02 - 1.55 * np.clip(occ - 0.12, 0, 1) + 60 * np.clip(bosse, -0.004, 0.002), 0.03, 0.97); rouge = np.clip(lis(np.clip(bosse / 0.0025, 0, 1)), 0.03, 0.97)
        uv = np.stack([ton, rouge], 1).astype(np.float32); m["UVc"] = uv[np.where(F >= 0, F, 0)]; np.savez_compressed(p, **m)
    pj = os.path.join(out, "pieces.json"); man = json.load(open(pj, encoding="utf-8"))
    for q in man["pieces"]:
        if q["name"] in ("main_l", "main_r"): q["mat"] = "mains"
    man["materials"]["mains"] = dict(albedo="mains.png", rough=0.62, spec=0.3, sss=0.10); json.dump(man, open(pj, "w", encoding="utf-8"), indent=1)


# ------------------------------------------------------------------------------------------------ épaulière
def dalle(at, poly, dedans, ep, retrait, biseau, mat, W, rng, uv0, eclat=0.006):
    """Dalle de pierre : face du dessus `poly` (n, 3), rétrécie de `retrait` (joint entre dalles), épaisse de `ep` vers
    l'intérieur, arêtes chanfreinées, sommets ébréchés."""
    P = np.asarray(poly, float); n = len(P); c = P.mean(0); nrm = np.zeros(3)
    for i in range(n): a, b = P[i] - c, P[(i + 1) % n] - c; nrm += np.cross(a, b)
    nrm = unit(nrm); nrm = nrm if nrm @ (c - dedans) > 0 else -nrm
    d = np.linalg.norm(P - c, axis=1, keepdims=True); P0 = c + (P - c) * (1 - retrait / d) + rng.uniform(-eclat, eclat, (n, 3))
    haut = c + (P0 - c) * (1 - biseau / d); ar = P0 - nrm * biseau; bas = P0 - nrm * ep + (c - P0) * 0.06
    V = np.concatenate([haut, ar, bas, [c + nrm * 0.004], [c - nrm * ep]]); ct, cb = 3 * n, 3 * n + 1
    F = [[k, (k + 1) % n, ct, -1] for k in range(n)] + [[k, n + k, n + (k + 1) % n, (k + 1) % n] for k in range(n)] + [[n + k, 2 * n + k, 2 * n + (k + 1) % n, n + (k + 1) % n] for k in range(n)] + [[2 * n + (k + 1) % n, 2 * n + k, cb, -1] for k in range(n)]
    t = unit(P[1] - P[0]); t = unit(t - (t @ nrm) * nrm); b_ = np.cross(nrm, t); D = V - c; UV = np.stack([uv0[0] + (D @ t) / 0.55 + (D @ nrm) * 0.8, uv0[1] + (D @ b_) / 0.55 + (D @ nrm) * 0.8], 1)
    at.ajoute(mat, V, F, UV, np.broadcast_to(W, (len(V), len(W))), lisse=False)
def epauliere(at):
    """Épaulière en dalles de pierre : un toit à pans sur l'épaule gauche, loin du cou et du visage. Le bord intérieur repose
    sur la clavicule (à 6 cm du cou), le faîte reste sous le menton, le grand pan avant penche à 50° vers la poitrine, le
    pan extérieur déborde largement au-dessus du bras. Joints lumineux entre les dalles."""
    rng = np.random.default_rng(11); S = at.J["LeftArm"]; W = at.poids(S[None], "LeftShoulder")[0]; q = lambda *p: S + np.array(p)
    A, B = q(-0.030, 0.030, 0.120), q(-0.030, 0.045, -0.110); P, Q = q(0.065, 0.112, 0.045), q(0.065, 0.118, -0.085); R, S2 = q(0.215, 0.098, 0.060), q(0.215, 0.104, -0.092)
    T, U = q(0.325, 0.028, 0.075), q(0.325, 0.034, -0.082); F1, F2, F3 = q(-0.018, -0.070, 0.190), q(0.140, -0.100, 0.220), q(0.290, -0.050, 0.170)
    G1, G2, G3 = q(-0.018, -0.060, -0.160), q(0.140, -0.090, -0.178), q(0.290, -0.045, -0.145); dedans = q(0.13, -0.04, 0.0)
    pans = [[A, P, Q, B], [P, R, S2, Q], [R, T, U, S2], [A, F1, F2, P], [P, F2, F3, R], [R, F3, T], [B, Q, G2, G1], [Q, S2, G3, G2], [S2, U, G3]]
    for i, p in enumerate(pans): dalle(at, p, dedans, 0.050, 0.006, 0.013, "pierre", W, rng, (0.31 * (i % 3) + 0.05, 0.33 * (i // 3) + 0.05))
    for p in pans:                                                                      # cœur lumineux : il se voit dans les joints
        p = np.array(p); c = p.mean(0); nrm = unit(np.cross(p[1] - p[0], p[2] - p[0])); nrm = nrm if nrm @ (c - dedans) > 0 else -nrm; V = np.concatenate([p - nrm * 0.018, [c - nrm * 0.018]]); n = len(p)
        at.ajoute("lueur", V, [[i, (i + 1) % n, n, -1] for i in range(n)], np.zeros((n + 1, 2)) + 0.5, np.broadcast_to(W, (n + 1, len(W))), lisse=False)


# ------------------------------------------------------------------------------------------------ cape
def cape(at):
    """Cape en lambeaux : un poncho qui sort de sous l'épaulière, tombe sur le bras gauche et s'évase vers le côté et le dos.
    Elle est drapée sur le corps bras baissés (jamais collée : 2 cm et plus), avec de vrais plis, un ourlet déchiré et des trous."""
    rng = np.random.default_rng(4); S = at.J["LeftArm"]; C0 = S + np.array([-0.025, 0.0, 0.0]); K, R = 132, 34
    kk = np.linspace(0, 1, K); tt = np.linspace(0, 1, R); th_a = RAD(-48) + RAD(50) * sstep(tt / 0.75); th_b = RAD(238)      # bord avant qui s'écarte en descendant
    # longueur par secteur : courte devant le bras (la main sort), longue sur le côté et le dos ; dents de scie = lambeaux
    ang = np.degrees(RAD(-10) + kk * RAD(248)); long_ = np.interp(ang, [-10, 15, 45, 75, 100, 130, 170, 215, 238], [0.40, 0.33, 0.31, 0.40, 0.66, 0.82, 0.80, 0.68, 0.52])
    dents = np.abs(((kk * 19.0 + 0.35 * np.sin(kk * 70)) % 1.0) - 0.5) * 2; fray = np.abs(((kk * 53.0 + 0.3 * np.sin(kk * 31)) % 1.0) - 0.5) * 2; long_ = long_ * (0.70 + 0.30 * dents ** 1.3 + 0.10 * fray) + ndi.gaussian_filter1d(rng.uniform(-0.05, 0.05, K), 1.5)
    plis1, plis2, plis3 = rng.uniform(0, 6.28, 3); P = np.zeros((R, K, 3))
    for r, t in enumerate(tt):
        th = th_a[r] + kk * (th_b - th_a[r]); cote = np.clip(np.sin(th), 0, 1); dos = np.clip(-np.cos(th), 0, 1)
        rho0 = 0.125 + 0.03 * cote; evase = 0.07 + 0.15 * cote + 0.10 * dos
        pli = (0.042 * np.sin(th * 8.0 + plis1) + 0.026 * np.sin(th * 15 + plis2 + 2.0 * t) + 0.012 * np.sin(th * 27 + plis3)) * sstep(t / 0.45) * (0.6 + 0.6 * t)
        rho = rho0 + evase * t ** 0.85 + pli
        y = S[1] + 0.085 - 0.06 * (1 - cote) * (1 - dos * 0.5) - long_ * t - 0.02 * np.sin(th * 8.0 + plis1) * t
        P[r] = np.stack([C0[0] + rho * np.sin(th), y, C0[2] + rho * np.cos(th) * 0.95], 1)
    corps_g = TRONC + ["Neck", "LeftArm", "LeftForeArm", "LeftUpLeg", "RightUpLeg"]
    marge = (0.024 + 0.020 * tt)[:, None, None] * np.ones((R, K, 1)); P = np.stack([at.hors_corps(P[r], float(marge[r, 0, 0]), corps_g, tours=3) for r in range(R)])
    for c in range(3): P[..., c] = ndi.gaussian_filter(P[..., c], (0.8, 0.8))          # le drapé garde des plis doux après l'appui sur le corps
    P = np.stack([at.hors_corps(P[r], 0.020, corps_g, tours=1) for r in range(R)])
    # poids : le haut suit l'épaule et le buste, ce qui touche le bras suit le bras, le bas suit le bassin
    d, i = at.arbre.query(P.reshape(-1, 3)); Wn = at.Pw[i].reshape(R, K, -1).copy(); B = at.B
    for b in B:
        if b not in ("Spine", "Spine1", "Spine2", "Hips", "LeftShoulder", "LeftArm", "LeftForeArm"): Wn[..., B.index(b)] = 0
    Wn[..., B.index("LeftForeArm")] *= 0.8; Wn /= np.maximum(Wn.sum(-1, keepdims=True), 1e-9)
    Ws = np.zeros_like(Wn); yy = P[..., 1]
    for b, y0 in (("Spine2", 1.36), ("Spine1", 1.20), ("Spine", 1.08), ("Hips", 0.94)): Ws[..., B.index(b)] = np.clip(1 - np.abs(yy - y0) / 0.16, 0, 1) + (1.0 if b == "Hips" else 0) * (yy < 0.94) + (1.0 if b == "Spine2" else 0) * (yy > 1.36)
    Ws /= np.maximum(Ws.sum(-1, keepdims=True), 1e-9); alpha = (0.96 * np.clip(1 - (d.reshape(R, K) - 0.045) / 0.10, 0.15, 1))[..., None]      # ce qui touche le bras le suit presque entièrement : à 0,70 le bras traversait la toile dans la pose d'attente
    W = alpha * Wn + (1 - alpha) * Ws
    for b in range(W.shape[-1]): W[..., b] = ndi.gaussian_filter(W[..., b], (1.5, 2.0))
    # trous et lambeaux : carreaux retirés par un bruit, surtout vers le bas
    trou = np.zeros((R - 1, K - 1), bool)                                              # pas de trous carrés : les lambeaux viennent de l'ourlet en dents de scie
    uv = np.stack([np.broadcast_to(kk, (R, K)), 1 - (tt[:, None] * long_[None, :]) / 0.95], -1)
    at.nappe("cape", P, W, uv=uv, garde=~trou)


# ------------------------------------------------------------------------------------------------ bottes
def botte(at, cote):
    """Botte de combat à la taille de la planche : 29 cm de long, 11,5 cm de large, tige ajustée jusqu'à mi-mollet (le bas de
    jambe du corps est rentré dedans par `affiner_corps`), semelle crantée, bout renforcé, deux sangles à boucle."""
    sg = 1.0 if cote == "Left" else -1.0; A = at.J[cote + "Foot"]; B = at.B
    cx, cz = A[0] + sg * 0.004, A[2]; z0, z1 = cz - 0.090, cz + 0.200; N, M = 26, 22; us = np.linspace(0, 1, N); zs = z0 + (z1 - z0) * us
    demi = 0.5 * 0.112 * np.interp(us, [0, 0.06, 0.25, 0.6, 0.8, 0.94, 1.0], [0.55, 0.84, 0.86, 1.0, 1.0, 0.86, 0.50])
    haut = np.interp(us, [0, 0.10, 0.30, 0.45, 0.62, 0.80, 0.93, 1.0], [0.135, 0.150, 0.150, 0.122, 0.096, 0.088, 0.080, 0.054]); sem = 0.036
    def poids(V):
        W = np.zeros((len(V), len(B))); wj = sstep((V[:, 1] - 0.11) / 0.10); wt = sstep((V[:, 2] - (cz + 0.105)) / 0.05) * (1 - wj)
        W[:, B.index(cote + "Leg")] = wj; W[:, B.index(cote + "ToeBase")] = wt; W[:, B.index(cote + "Foot")] = 1 - wj - wt; return W
    # empeigne : sections arrondies du talon à la pointe
    t = np.linspace(0, 2 * np.pi, M, endpoint=False); se = lambda c, n: np.sign(c) * np.abs(c) ** (2.0 / n); V = []
    for i in range(N):
        x = cx + demi[i] * se(np.cos(t), 3.2); y = sem - 0.004 + (haut[i] - sem + 0.004) * (0.5 + 0.5 * se(np.sin(t), 2.6)); V += list(np.stack([x, y, np.full(M, zs[i])], 1))
    V = np.array(V); F = [[i * M + k, i * M + (k + 1) % M, (i + 1) * M + (k + 1) % M, (i + 1) * M + k] for i in range(N - 1) for k in range(M)]
    for i_ in (0, N - 1):
        c_ = len(V); V = np.vstack([V, V[i_ * M:(i_ + 1) * M].mean(0)]); F += [[i_ * M + k, i_ * M + (k + 1) % M, c_, -1] for k in range(M)]
    UV = np.stack([V[:, 2] / 0.25, (V[:, 1] + V[:, 0] * 0.6) / 0.25], 1); at.ajoute("cuir", V, F, UV, poids(V), lisse=True)
    # bout renforcé : coque de cuir épais sur la pointe
    i0 = int(N * 0.74); Vb = []; nb = N - i0
    for i in range(i0, N):
        x = cx + demi[i] * 1.04 * se(np.cos(t), 3.2); y = sem - 0.004 + (haut[i] * 1.035 - sem + 0.004) * (0.5 + 0.5 * se(np.sin(t), 2.6)); Vb += list(np.stack([x, y, np.full(M, zs[i] + 0.003)], 1))
    Vb = np.array(Vb); Fb = [[i * M + k, i * M + (k + 1) % M, (i + 1) * M + (k + 1) % M, (i + 1) * M + k] for i in range(nb - 1) for k in range(M)]; c_ = len(Vb); Vb = np.vstack([Vb, Vb[(nb - 1) * M:].mean(0)]); Fb += [[(nb - 1) * M + k, (nb - 1) * M + (k + 1) % M, c_, -1] for k in range(M)]
    at.ajoute("cuir_noir", Vb, Fb, np.stack([Vb[:, 0] / 0.2, Vb[:, 2] / 0.2], 1), poids(Vb), lisse=True)
    # semelle : contour débordant, crans carrés sur la moitié basse, voûte dégagée sous le milieu du pied
    n2 = 64; u2 = np.linspace(0, 1, n2 // 2); zc = z0 - 0.004 + (z1 - z0 + 0.010) * u2; dc = np.interp(u2, us, demi) + 0.006
    contour = np.concatenate([np.stack([cx + dc, zc], 1), np.stack([cx - dc[::-1], zc[::-1]], 1)]); m = len(contour); ctr = contour.mean(0)
    cran = ((np.arange(m) // 2) % 2 == 0); ucont = np.concatenate([u2, u2[::-1]]); voute = (ucont > 0.30) & (ucont < 0.46)
    ext = ctr + (contour - ctr) * (1 + 0.035 * cran[:, None]); ybas = np.where(voute, 0.016, np.where(cran, 0.0, 0.008))
    ann = [(contour, sem), (contour, 0.019), (ext, 0.017), (ext, ybas)]; Vs = np.concatenate([np.stack([c[:, 0], np.broadcast_to(y, (m,)), c[:, 1]], 1) for c, y in ann] + [[[ctr[0], sem, ctr[1]]], [[ctr[0], 0.005, ctr[1]]]])
    Fs = [[r * m + k, r * m + (k + 1) % m, (r + 1) * m + (k + 1) % m, (r + 1) * m + k] for r in range(3) for k in range(m)] + [[k, (k + 1) % m, 4 * m, -1] for k in range(m)] + [[3 * m + k, 3 * m + (k + 1) % m, 4 * m + 1, -1] for k in range(m)]
    at.ajoute("cuir_noir", Vs, Fs, np.stack([Vs[:, 0] / 0.2 + Vs[:, 1], Vs[:, 2] / 0.2 + Vs[:, 1]], 1), poids(Vs), lisse=False)
    # tige ajustée autour du bas de la jambe, petit revers en haut
    cq, L = at.membre(cote + "Leg", cote + "Foot", [cote + "Leg"], f0=0.2, f1=1.1); s_haut = L - (0.335 - A[1]); s_bas = L - (0.105 - A[1]); KK = 28; T = np.linspace(0, 2 * np.pi, KK, endpoint=False)
    rows = [(s_haut + 0.008, -0.004), (s_haut, 0.016), (s_haut + 0.022, 0.017), (s_haut + 0.026, 0.010), (s_haut + 0.09, 0.009), (s_haut + 0.16, 0.008), (s_bas, 0.006), (s_bas + 0.030, -0.004)]
    rmin = lambda s, l: np.maximum(cq.r(T, s) + l, 0.050 + l); Pt = np.stack([cq.O + s * cq.a + rmin(s, l)[:, None] * cq.dir(T) for s, l in rows]); nr = len(rows)
    UVt = np.stack([np.broadcast_to(T * 0.4, (nr, KK)), np.broadcast_to(np.array([s for s, _ in rows])[:, None] / 0.25, (nr, KK))], -1); at.ajoute("cuir", Pt, at.grille(nr, KK, True), UVt, poids(Pt.reshape(-1, 3)), lisse=True)
    # sangles à boucle sur la tige et sur le cou-de-pied
    dehors = cq.angle((sg, 0, 0.9)); cq2 = hb.Coque(cq.O, cq.a, cq.e1, cq.e2, cq.s0, cq.pas, np.maximum(cq.R + 0.009, 0.059))
    for k_, s in enumerate((s_haut + 0.075, s_haut + 0.150)): at.bande(cq2, s, 0.028, "cuir_noir", ep=0.005, jeu=0.0, os_=cote + "Leg", tuile=0.2); at.boucle(cq2, dehors + 0.25 * k_, s, l=0.036, h=0.032, ep=0.005, jeu=0.005, os_=cote + "Leg")
    i1 = int(N * 0.50); x = cx + demi[i1] * 1.05 * se(np.cos(t[:M // 2 + 1]), 3.2); y = sem + (haut[i1] * 1.04 - sem) * (0.5 + 0.5 * se(np.sin(t[:M // 2 + 1]), 2.6)); rub = []
    for dz, dy in ((-0.016, -0.005), (-0.011, 0.003), (0.011, 0.003), (0.016, -0.005)): rub.append(np.stack([x, y + dy, np.full(len(x), zs[i1] + dz)], 1))
    rub = np.stack(rub); at.ajoute("cuir_noir", rub, at.grille(4, len(x)), np.stack(np.meshgrid(np.linspace(0, 1, len(x)), np.linspace(0, 0.2, 4)), -1), poids(rub.reshape(-1, 3)), lisse=True)
    Rb = np.stack([[0, 0, 1.0], [sg * 0.75, -0.66, 0], [sg * 0.66, 0.75, 0]], 1); pb = np.array([cx + sg * demi[i1] * 0.86, sem + (haut[i1] - sem) * 0.80, zs[i1]])
    Wf = at.poids(pb[None], cote + "Foot")[0]
    for cx_, cy_, dx, dy in ((-0.016, 0, 0.003, 0.018), (0.016, 0, 0.003, 0.018), (0, -0.016, 0.016, 0.003), (0, 0.016, 0.016, 0.003)): at.boite("laiton", pb + Rb @ np.array([cx_, cy_, 0.005]), Rb, (dx, dy, 0.004), W=np.broadcast_to(Wf, (8, len(B))))


# ------------------------------------------------------------------------------------------------ habits
def habits(at):
    J = at.J; ax = np.array([J["Hips"][0], 0.0, 0.0]); cqT = at.coque(ax, (0, 1, 0), 0.50, 1.50, BAS)      # angle 0 = devant, +90° = côté gauche du héros
    rect = lambda w, h: [(-w / 2, h / 2), (w / 2, h / 2), (w / 2, -h / 2), (-w / 2, -h / 2)]
    # ---- ceinture large à grosse boucle carrée, seconde ceinture fine en biais
    at.bande(cqT, 1.050, 0.078, "cuir", ep=0.011, jeu=0.006); at.boucle(cqT, RAD(-14), 1.050, l=0.092, h=0.086, ep=0.012, jeu=0.018, os_="Spine")
    at.bande(cqT, 0.985, 0.036, "cuir_brun", ep=0.008, jeu=0.012, pente=0.028, phase=RAD(60)); at.boucle(cqT, RAD(38), 0.985 + 0.028 * math.sin(RAD(38 - 60)), l=0.05, h=0.05, jeu=0.02, os_="Hips", tourne=RAD(-12))
    # ---- deux sangles croisées sur le buste (baudriers), une boucle sur chacune
    for sg, th_b in ((1, RAD(-26)), (-1, RAD(30))):
        cqb = at.coque(np.array([J["Hips"][0], 1.315, -0.005]), (sg * math.sin(RAD(50)), math.cos(RAD(50)), 0), -0.06, 0.06, TRONC, lisse=(1.0, 3.5))
        at.bande(cqb, 0.0, 0.052, "cuir_brun", ep=0.007, jeu=0.013 + 0.004 * (sg < 0)); at.boucle(cqb, th_b, 0.0, l=0.060, h=0.052, ep=0.007, jeu=0.020 + 0.004 * (sg < 0), os_="Spine2")
    # ---- gilet de cuir sans manches : il couvre le buste dessiné, les plaques et les sangles se posent dessus
    at.manchon(cqT, 1.075, lambda t: 1.305 + 0.105 * abs(math.cos(t)) ** 0.8, "cuir_noir", lift=0.002, nk=84, nr=14, tuile=0.3)
    # ---- plaques de cuir taillées sur le buste et le ventre (le plastron à pans du dessin)
    for th, s, c, ep in ((RAD(-32), 1.335, [(-0.085, 0.060), (0.070, 0.070), (0.090, -0.030), (0.0, -0.085), (-0.095, -0.040)], 0.010), (RAD(30), 1.335, [(-0.070, 0.070), (0.085, 0.060), (0.095, -0.040), (0.0, -0.085), (-0.090, -0.030)], 0.010),
                         (RAD(0), 1.225, [(-0.095, 0.050), (0.095, 0.050), (0.080, -0.045), (0.0, -0.075), (-0.080, -0.045)], 0.011), (RAD(-38), 1.165, [(-0.075, 0.050), (0.070, 0.045), (0.060, -0.050), (-0.070, -0.045)], 0.009),
                         (RAD(38), 1.165, [(-0.070, 0.045), (0.075, 0.050), (0.070, -0.045), (-0.060, -0.050)], 0.009), (RAD(0), 1.125, [(-0.065, 0.030), (0.065, 0.030), (0.050, -0.030), (-0.050, -0.030)], 0.009),
                         (RAD(160), 1.325, [(-0.09, 0.07), (0.08, 0.08), (0.10, -0.03), (0.0, -0.10), (-0.10, -0.04)], 0.010), (RAD(202), 1.325, [(-0.08, 0.08), (0.09, 0.07), (0.10, -0.04), (0.0, -0.10), (-0.10, -0.03)], 0.010),
                         (RAD(180), 1.185, [(-0.10, 0.05), (0.10, 0.05), (0.08, -0.06), (-0.08, -0.06)], 0.010)):
        at.plaque(cqT, th, s, c, "cuir", ep=ep * 0.8, jeu=0.004, biseau=0.016, sub=4)
    # ---- col : deux tours d'étoffe sombre autour de la base du cou (le cou ne paraît plus long)
    cqN = at.coque(np.array([J["Neck"][0], 0.0, J["Neck"][2] + 0.012]), (0, 1, 0), 1.36, 1.52, ["Neck", "Spine2", "LeftShoulder", "RightShoulder"], lisse=(1.5, 4.0), rmax=0.13)
    Kc, Mc = 56, 12; T = np.linspace(0, 2 * np.pi, Kc, endpoint=False); ph = np.linspace(0, 2 * np.pi, Mc, endpoint=False); Wc = at.poids(J["Neck"][None], {"Spine2": 0.55, "Neck": 0.45})[0]
    for s0, tube, baisse, dec in ((1.438, 0.030, 0.030, 0.0), (1.476, 0.021, 0.022, 1.3)):
        sc = s0 - baisse * np.cos(T) + 0.006 * np.sin(T * 3 + dec); rc = np.minimum(cqN.r(T, sc), 0.105) + tube * 0.45; rho = tube * (1 + 0.16 * np.sin(T * 5 + dec) + 0.08 * np.sin(T * 11))
        P = np.stack([cqN.O + (sc + rho * 0.85 * math.sin(p))[:, None] * cqN.a + (rc + rho * math.cos(p))[:, None] * cqN.dir(T) for p in ph])
        at.ajoute("cuir", P, [[r * Kc + k, r * Kc + (k + 1) % Kc, ((r + 1) % Mc) * Kc + (k + 1) % Kc, ((r + 1) % Mc) * Kc + k] for r in range(Mc) for k in range(Kc)], np.stack([np.broadcast_to(T * 0.5, (Mc, Kc)), np.broadcast_to(ph[:, None] * 0.1, (Mc, Kc))], -1), np.broadcast_to(Wc, (Mc * Kc, len(Wc))), lisse=True)
    # ---- tassettes : plaques de cuir qui pendent de la ceinture sur les hanches, sangle verticale à boucles devant
    hd = {"Hips": 0.65, "RightUpLeg": 0.35}; hg = {"Hips": 0.65, "LeftUpLeg": 0.35}; penta = lambda w, h: [(-w / 2, h * 0.5), (w / 2, h * 0.5), (w * 0.55, -h * 0.15), (0, -h * 0.5), (-w * 0.55, -h * 0.15)]
    for th, s, c, os_, ep, jeu in ((RAD(-62), 0.925, penta(0.15, 0.20), hd, 0.016, 0.008), (RAD(-100), 0.905, penta(0.14, 0.19), hd, 0.015, 0.006), (RAD(-76), 0.80, penta(0.13, 0.16), hd, 0.014, 0.004),
                                   (RAD(52), 0.925, penta(0.14, 0.19), hg, 0.016, 0.022), (RAD(150), 0.915, penta(0.15, 0.19), hg, 0.015, 0.006), (RAD(-150), 0.915, penta(0.15, 0.19), hd, 0.015, 0.006)):
        at.plaque(cqT, th, s, c, "cuir", ep=ep, jeu=jeu, biseau=0.016, os_=os_, sub=4)
    at.plaque(cqT, RAD(-16), 0.83, rect(0.058, 0.36), "cuir_brun", ep=0.009, jeu=0.012, biseau=0.006, os_=hd, sub=8, anneaux=(0.5,))
    for s in (0.90, 0.735): at.boucle(cqT, RAD(-16), s, l=0.064, h=0.05, jeu=0.024, os_=hd)
    # ---- pan de toile bleu-vert déchiré, sous les tassettes, de l'avant au flanc gauche (le pagne du dessin)
    rng = np.random.default_rng(31); Kp, Rp = 44, 14; th = np.linspace(RAD(-6), RAD(128), Kp); tt = np.linspace(0, 1, Rp)
    lg = 0.34 + 0.07 * np.sin(np.linspace(0, 3, Kp)) + 0.09 * (np.abs(((np.arange(Kp) * 0.31) % 1.0) - 0.5) * 2) ** 1.5; s_ = 0.995 - tt[:, None] * lg[None, :]
    lift = 0.014 + 0.035 * tt[:, None] + 0.012 * np.sin(th * 14 + 1.0)[None, :] * tt[:, None]; Pp = cqT.pt(np.broadcast_to(th, (Rp, Kp)), s_, lift)
    Wp = at.poids(cqT.pt(np.broadcast_to(th, (Rp, Kp)), s_)).reshape(Rp, Kp, -1).copy(); hips = np.zeros(len(at.B)); hips[at.B.index("Hips")] = 1; Wp = 0.5 * Wp + 0.5 * hips
    for b in range(Wp.shape[-1]): Wp[..., b] = ndi.gaussian_filter(Wp[..., b], 1.2)
    at.nappe("cape", Pp, Wp, uv=np.stack([np.broadcast_to(np.linspace(0.1, 0.6, Kp), (Rp, Kp)), 0.55 - 0.5 * tt[:, None] * np.ones((1, Kp))], -1), )
    # ---- bras droit, du coude à la main comme sur le splash art : avant-bras nu, bandage, gantelet de cuir à blocs.
    # La main (pièce à part) commence à 81 % de l'avant-bras à droite, 92 % à gauche : rien ne se pose au-delà, sauf pour coiffer son moignon.
    cq, L = at.membre("RightArm", "RightForeArm", ["RightArm"]); at.bande(cq, 0.52 * L, 0.046, "cuir", ep=0.006, jeu=0.002, os_="RightArm"); at.boucle(cq, cq.angle((-0.4, 0, 1)), 0.52 * L, l=0.040, h=0.036, ep=0.006, jeu=0.007, os_="RightArm")
    cq, L = at.membre("RightForeArm", "RightHand", ["RightForeArm", "RightHand"], lisse=(1.2, 3.0)); cqm = cq.avec_min(0.037, 0.74 * L)
    for i, f in enumerate((0.30, 0.38, 0.46)): at.bande(cq, f * L, 0.032, "bandage", ep=0.003, jeu=0.001, pente=0.007, phase=1.7 * i, gonfle=0.25, os_="RightForeArm", tuile=0.18)
    at.manchon(cqm, 0.52 * L, 0.875 * L, "cuir_noir", lift=0.005, nk=28, nr=7, os_="RightForeArm", tuile=0.2); dehors = cq.angle((-1, 0.4, 0))
    for f, w in ((0.585, 0.050), (0.695, 0.054), (0.805, 0.050)): at.plaque(cqm, dehors, f * L, rect(w, 0.024), "cuir", ep=0.011, jeu=0.006, biseau=0.006, os_="RightForeArm", sub=2, anneaux=(0.5,))
    for f in (0.535, 0.86): at.bande(cqm, f * L, 0.016, "cuir_brun", ep=0.004, jeu=0.007, os_="RightForeArm")
    # ---- bras gauche : bandage au poignet (il coiffe le moignon de la main), brassard en haut du bras
    cq, L = at.membre("LeftForeArm", "LeftHand", ["LeftForeArm", "LeftHand"], lisse=(1.2, 3.0)); cqm = cq.avec_min(0.0355, 0.86 * L)
    for i, f in enumerate((0.72, 0.80, 0.88, 0.96, 1.04)): at.bande(cqm, f * L, 0.032, "bandage", ep=0.003, jeu=0.001, pente=0.006, phase=2.1 * i, gonfle=0.25, os_="LeftForeArm", tuile=0.18)
    cq, L = at.membre("LeftArm", "LeftForeArm", ["LeftArm"]); at.bande(cq, 0.62 * L, 0.042, "cuir", ep=0.006, jeu=0.002, os_="LeftArm")
    # ---- jambe droite : garde de cuisse à pans, sangles à boucle ; jambe gauche : sangle à boucle, bandage sous le genou
    cq, L = at.membre("RightUpLeg", "RightLeg", ["RightUpLeg"]); dv = cq.angle((-0.35, 0, 1))
    at.plaque(cq, dv, 0.50 * L, [(-0.065, 0.085), (0.065, 0.085), (0.075, -0.03), (0.0, -0.10), (-0.075, -0.03)], "cuir", ep=0.018, jeu=0.010, biseau=0.018, os_="RightUpLeg", sub=4)
    for f in (0.36, 0.66): at.bande(cq, f * L, 0.034, "cuir_brun", ep=0.007, jeu=0.006, os_="RightUpLeg")
    at.boucle(cq, cq.angle((0.5, 0, 1)), 0.66 * L, l=0.048, h=0.044, jeu=0.014, os_="RightUpLeg")
    cq, L = at.membre("LeftUpLeg", "LeftLeg", ["LeftUpLeg"]); at.bande(cq, 0.70 * L, 0.036, "cuir_brun", ep=0.007, jeu=0.006, os_="LeftUpLeg"); at.boucle(cq, cq.angle((0.2, 0, 1)), 0.70 * L, l=0.05, h=0.046, jeu=0.014, os_="LeftUpLeg")
    at.plaque(cq, cq.angle((0.9, 0, 0.5)), 0.42 * L, [(-0.06, 0.07), (0.06, 0.07), (0.065, -0.03), (0.0, -0.08), (-0.065, -0.03)], "cuir", ep=0.015, jeu=0.008, biseau=0.016, os_="LeftUpLeg", sub=4)
    cq, L = at.membre("LeftLeg", "LeftFoot", ["LeftLeg"])
    for i, f in enumerate((0.10, 0.19, 0.28, 0.37)): at.bande(cq, f * L, 0.040, "bandage", ep=0.004, jeu=0.002, pente=0.010, phase=1.9 * i, gonfle=0.3, os_="LeftLeg", tuile=0.18)
    cq, L = at.membre("RightLeg", "RightFoot", ["RightLeg"]); at.bande(cq, 0.22 * L, 0.036, "cuir_brun", ep=0.007, jeu=0.006, os_="RightLeg"); at.boucle(cq, cq.angle((-0.3, 0, 1)), 0.22 * L, l=0.048, h=0.044, jeu=0.014, os_="RightLeg")


def habiller(out):
    affiner_corps(out); ombrer_mains(out); at = hb.Atelier(out)
    M = dict(cuir=hb.tex_cuir(out, "cuir", base=(0.105, 0.085, 0.080)), cuir_brun=hb.tex_cuir(out, "cuir_brun", base=(0.20, 0.135, 0.095), graine=6, clous=26),
             cuir_noir=hb.tex_cuir(out, "cuir_noir", base=(0.055, 0.050, 0.052), graine=7, clous=6), laiton=hb.tex_laiton(out), bandage=hb.tex_bandage(out),
             pierre=tex_pierre(out), cape=tex_cape(out), lueur=dict(color=[0.02, 0.25, 0.25], emit_color=[0.20, 0.95, 0.92], emit=1.5, rough=0.6))
    habits(at); epauliere(at); cape(at)
    for c in ("Left", "Right"): botte(at, c)
    at.ecrire(M)


if __name__ == "__main__": habiller(sys.argv[1])

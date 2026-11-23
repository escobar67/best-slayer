"""Pièces propres au Fantassin, modélisées d'après le splash art `design/art/f4-le-deserteur-v3-corruption.png` :
épaulière en dalles de pierre fissurées (épaule gauche) et cape déchirée bleu-vert. Repère interne de heroes_fb :
X vers la gauche du héros, Y vers le haut, Z vers l'avant. Tout est en mètres, placé par rapport aux os du jeu."""
import math, numpy as np
from scipy import ndimage as ndi
from build_hero import save
def sstep(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
def joints(h): return {b: np.array([v["head"][0], v["head"][2], -v["head"][1]], float) for b, v in h.rig["bones"].items()}
def rot(rx, ry, rz):
    cx, sx, cy, sy, cz, sz = math.cos(rx), math.sin(rx), math.cos(ry), math.sin(ry), math.cos(rz), math.sin(rz)
    return np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
def fbm(rng, shape, sigmas, amps): return sum(a * ndi.gaussian_filter(rng.standard_normal(shape), s) / max(1e-6, 1.0 / (2 * math.sqrt(math.pi) * s)) for s, a in zip(sigmas, amps))
def fissures(rng, T, n, long_=0.5, jit=0.35):
    """Lignes brisées (fissures) : masque flottant T x T."""
    import cv2
    m = np.zeros((T, T), np.uint8)
    for _ in range(n):
        p = rng.uniform(0.1, 0.9, 2) * T; a = rng.uniform(0, 6.28); pts = [p.copy()]
        for _k in range(int(long_ * 14)):
            a += rng.uniform(-jit, jit) * 2.2; p = p + np.array([math.cos(a), math.sin(a)]) * T * 0.045; pts.append(p.copy())
            if rng.uniform() < 0.25:      # embranchement court
                b = a + rng.choice([-1, 1]) * rng.uniform(0.6, 1.2); q = p + np.array([math.cos(b), math.sin(b)]) * T * rng.uniform(0.04, 0.10)
                cv2.line(m, tuple(int(v) for v in p), tuple(int(v) for v in q), 255, 2, cv2.LINE_AA)
        cv2.polylines(m, [np.array(pts, np.int32)], False, 255, 3, cv2.LINE_AA)
    return m.astype(np.float32) / 255
# --------------------------------------------------------------------------------------------- épaulière
def dalle(contour, ep, biseau):
    """Dalle taillée : contour 2D (x, z) extrudé de `ep` en Y, arêtes chanfreinées. Renvoie sommets locaux, faces, UV par coin."""
    c = np.array(contour, float); n = len(c); ctr = c.mean(0); petit = ctr + (c - ctr) * (1 - biseau / max(1e-6, np.linalg.norm(c - ctr, axis=1).mean()))
    anneaux = [(petit, ep / 2), (c, ep / 2 - biseau), (c, -ep / 2 + biseau), (petit, -ep / 2)]
    V = [(x, y, z) for ring, y in anneaux for x, z in ring] + [(ctr[0], ep / 2, ctr[1]), (ctr[0], -ep / 2, ctr[1])]
    F = [[r * n + k, r * n + (k + 1) % n, (r + 1) * n + (k + 1) % n, (r + 1) * n + k] for r in range(3) for k in range(n)]
    F += [[4 * n, (k + 1) % n, k, -1] for k in range(n)] + [[4 * n + 1, 3 * n + k, 3 * n + (k + 1) % n, -1] for k in range(n)]
    return np.array(V), F
def epauliere(h, J, MATS, nom="epauliere"):
    rng = np.random.default_rng(11); ep = J["LeftArm"]
    # (centre depuis l'épaule, largeur X, profondeur Z, épaisseur, rotations X/Y/Z en degrés, coin ébréché)
    plan = [((0.045, 0.058, 0.010), 0.33, 0.27, 0.042, (5, 0, -22), 2),      # grande dalle du dessus
            ((0.135, 0.012, 0.000), 0.21, 0.29, 0.036, (4, 6, -40), 0),      # dalle du dessous, qui déborde sur le bras
            ((-0.010, -0.010, 0.135), 0.24, 0.15, 0.034, (66, 0, -10), 1),   # pan avant, sur la poitrine
            ((0.010, -0.005, -0.135), 0.26, 0.15, 0.034, (-64, 0, -10), 3),  # pan arrière, sur l'omoplate
            ((0.215, -0.060, 0.020), 0.12, 0.21, 0.030, (0, -8, -62), 2)]    # éclat extérieur
    V = []; F = []; UV = []
    for i, (ctr, w, d, t, r, coin) in enumerate(plan):
        base = [(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)]; c = []
        for k, (x, z) in enumerate(base):
            x += rng.uniform(-0.012, 0.012); z += rng.uniform(-0.012, 0.012)
            if k == coin:      # coin cassé : deux points en retrait
                nx, nz = base[(k + 1) % 4]; px_, pz = base[(k - 1) % 4]; c += [(x + (px_ - x) * 0.28, z + (pz - z) * 0.28), (x + (nx - x) * 0.30, z + (nz - z) * 0.30)]
            else: c.append((x, z))
        v, f = dalle(c, t * 1.25, 0.012); R = rot(*[math.radians(a) for a in r]); P = v @ R.T + np.array(ctr) + ep
        u0, v0 = (i % 3) / 3.0, (i // 3) / 2.0; uv = np.stack([u0 + (v[:, 0] / w + 0.5) * 0.30 + 0.015, v0 + (v[:, 2] / d + 0.5) * 0.44 + 0.03], 1)
        o = len(V); V += P.tolist(); F += [[a + o if a >= 0 else -1 for a in q] for q in f]; UV += uv.tolist()
    V = np.array(V); F = np.array(F); UV = np.array(UV, np.float32); UVc = UV[np.where(F >= 0, F, 0)]
    h.add_piece(nom, V, F, UVc, h.wone(len(V), "LeftShoulder"), "pierre", smooth=False, recale=False)
    # texture : pierre claire tachée, éclats sombres, fissures turquoise lumineuses
    T = 1024; g = fbm(rng, (T, T), (2, 8, 40), (0.035, 0.05, 0.07)); base = np.array([0.66, 0.63, 0.59])
    img = base * (1 + g[..., None]); taches = ndi.gaussian_filter((rng.uniform(size=(T, T)) > 0.9985).astype(np.float32), 2.2) * 30
    img = img * (1 - np.clip(taches, 0, 0.7)[..., None] * np.array([0.5, 0.62, 0.72]))      # éclats de rouille brun-roux
    noir = ndi.gaussian_filter(fissures(rng, T, 14, 0.5), 0.9); img = img * (1 - 0.85 * np.clip(noir * 1.4, 0, 1)[..., None])
    cy = fissures(rng, T, 4, 0.75); halo = ndi.gaussian_filter(cy, 5) * 1.6; trait = ndi.gaussian_filter(cy, 1.0)
    cyan = np.array([0.20, 0.95, 0.95]); img = img * (1 - np.clip(halo, 0, 0.5)[..., None]) + cyan * np.clip(halo * 0.5 + trait, 0, 1)[..., None] * 0.9
    save(np.clip(img, 0, 1), h.out + "/pierre.png"); save(np.clip((trait * 1.0 + halo * 0.25)[..., None] * cyan, 0, 1), h.out + "/pierre_emission.png")
    MATS["pierre"] = dict(albedo="pierre.png", emission="pierre_emission.png", emit=2.2, rough=0.9, spec=0.2)
# --------------------------------------------------------------------------------------------- cape
def cape(h, J, MATS, nom="cape"):
    """Cape déchirée du côté gauche : part de sous l'épaulière, couvre la poitrine gauche, le flanc et le dos jusqu'à mi-cuisse.
    Nappe fixe autour du buste (suit la colonne), bord du bas en lambeaux, fentes. Double face."""
    rng = np.random.default_rng(4); K = 56; R = 30; sp2 = J["Spine2"]; hips = J["Hips"]; y_ep = J["LeftArm"][1]
    th = np.radians(np.linspace(-6, 196, K)); B = h.B; V = []; UV = []; W = np.zeros((K * R, len(B)), np.float32); ok = np.ones((R, K), bool)
    dents = np.abs(((np.arange(K) * 0.37 + 0.3 * np.sin(np.arange(K) * 0.9)) % 1.0) - 0.5) * 2      # dents de scie irrégulières
    long_ = 0.47 + 0.10 * sstep((np.degrees(th) - 60) / 90) + ndi.gaussian_filter1d(rng.uniform(-0.05, 0.05, K), 2.0) + 0.14 * dents ** 1.5      # lambeaux
    for r in range(R):
        t = r / (R - 1)
        for k in range(K):
            a = th[k]; cote = sstep(math.sin(a)) if math.sin(a) > 0 else 0.0      # 1 sur le flanc gauche
            y0 = y_ep + 0.035 - 0.05 * (1 - cote); y = y0 - long_[k] * t
            rx = 0.175 + 0.085 * cote * (1 - 0.55 * sstep((t - 0.25) / 0.5)) + 0.035 * t; rz = 0.125 + 0.030 * t + 0.01 * cote
            pli = 0.010 * math.sin(k * 1.35 + 1.0) * sstep(t * 2) + 0.006 * math.sin(k * 3.1) * t
            x = (rx + pli) * math.sin(a); z = -0.012 + (rz + pli) * math.cos(a)
            V.append((x, y, z)); UV.append((k / (K - 1), 1 - t * long_[k] / 0.72))
            i = r * K + k; ws = {"Spine2": max(0.0, 1 - t * 2.2), "Spine1": max(0.0, 1 - abs(t - 0.35) * 2.6), "Spine": max(0.0, 1 - abs(t - 0.62) * 2.8), "Hips": max(0.0, (t - 0.55) * 2.2)}
            s_ = sum(ws.values())
            for b_, w_ in ws.items(): W[i, B.index(b_)] = w_ / s_
    V = np.array(V); UV = np.array(UV, np.float32)
    F = [[r * K + k, r * K + k + 1, (r + 1) * K + k + 1, (r + 1) * K + k] for r in range(R - 1) for k in range(K - 1) if ok[r, k] and ok[r + 1, k]]
    F = np.array(F); h.add_piece(nom, V, F, UV[F], W, "cape", smooth=True, recale=False)
    T = 1024; g = fbm(rng, (T, T), (1.5, 6, 30), (0.05, 0.06, 0.10)); fil = 0.03 * np.sin(np.arange(T) * 0.9)[None, :] + 0.03 * np.sin(np.arange(T) * 0.9)[:, None]
    haut = np.linspace(1, 0, T)[:, None]      # v = 1 en haut de la cape
    img = np.array([0.07, 0.25, 0.29]) * (1 + g[..., None] + fil[..., None]) * (0.75 + 0.35 * haut[..., None])
    use_ = np.clip(ndi.gaussian_filter(rng.uniform(size=(T, T)), 14) * 6 - 2.6, 0, 1) * (1 - haut); img = img * (1 - 0.5 * use_[..., None]) + np.array([0.17, 0.10, 0.17]) * 0.5 * use_[..., None]      # usure violacée vers le bas
    cy = fissures(rng, T, 3, 1.0, jit=0.22); halo = ndi.gaussian_filter(cy, 6) * 1.5; trait = ndi.gaussian_filter(cy, 1.1); cyan = np.array([0.25, 0.98, 0.95])
    img = img + cyan * np.clip(halo * 0.35 + trait, 0, 1)[..., None] * 0.9
    save(np.clip(img, 0, 1), h.out + "/cape.png"); save(np.clip((trait + halo * 0.2)[..., None] * cyan, 0, 1), h.out + "/cape_emission.png")
    MATS["cape"] = dict(albedo="cape.png", emission="cape_emission.png", emit=2.0, rough=0.95, spec=0.1)

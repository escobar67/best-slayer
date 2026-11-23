"""Habits en relief posés sur le corps d'un héros : sangles, ceintures, bandages, plaques taillées, boucles, pans de tissu.

Le corps MakeHuman porte déjà le dessin en texture, mais une image collée sur un corps lisse ne fait pas un vêtement : ici
chaque sangle, plaque ou boucle est un vrai volume, posé sur l'enveloppe du corps. Tout se dessine dans la **pose de
liaison** (bras baissés, celle que le jeu montre), sur le corps écrit par `run9_*.py` (corps.npz, pieces.json), sans Blender.
Les sommets sont ensuite ramenés bras en croix (inverse du mélange d'os de `relier_pose.py`) : l'assemblage les remet
exactement où ils ont été dessinés.

Repère interne des héros (= glTF) : X vers la gauche du héros, Y vers le haut, Z vers l'avant. Mètres.

    at = Atelier(dossier)                      # lit corps.npz et pieces.json
    cq = at.coque(O, axe, s0, s1, os)          # enveloppe du corps autour d'un axe (tronc, bras, jambe)
    at.bande(cq, s, largeur, "cuir")           # sangle ou bandage autour du membre
    at.plaque(cq, angle, s, contour, "cuir")   # plaque taillée, à facettes
    at.boucle(cq, angle, s)                    # boucle carrée en laiton
    at.ecrire(materiaux)                       # ajoute les pièces à pieces.json
"""
import json, os, math
import numpy as np
from scipy import ndimage as ndi
from scipy.spatial import cKDTree
from PIL import Image

ICI = os.path.dirname(os.path.abspath(__file__))
def sstep(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
def unit(v): v = np.asarray(v, float); return v / max(1e-12, np.linalg.norm(v))
def rot_axe(axe, ang):
    a = unit(axe); K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]]); return np.eye(3) + math.sin(ang) * K + (1 - math.cos(ang)) * (K @ K)
def bruit(rng, shape, sig, wrap=True): g = ndi.gaussian_filter(rng.standard_normal(shape), sig, mode="wrap" if wrap else "nearest"); return g / max(1e-9, g.std())
def sauver(img, path): Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(path)
def carte_normale(h, force=2.0):
    gy, gx = np.gradient(h); n = np.stack([-gx * force, gy * force, np.ones_like(h)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); return n * 0.5 + 0.5


class Coque:
    """Enveloppe radiale du corps autour d'un axe : rayon r(angle, s). angle 0 = direction `e1`, + vers `e2`."""
    def __init__(self, O, a, e1, e2, s0, pas, R):
        self.O, self.a, self.e1, self.e2, self.s0, self.pas, self.R = O, a, e1, e2, s0, pas, R; self.ns, self.K = R.shape
    def r(self, th, s):
        th = np.asarray(th, float); s = np.asarray(s, float); th, s = np.broadcast_arrays(th, s)
        k = (th / (2 * np.pi) * self.K) % self.K; i = np.clip((s - self.s0) / self.pas, 0, self.ns - 1)
        Rw = np.concatenate([self.R, self.R[:, :2]], 1); return ndi.map_coordinates(Rw, [i.ravel(), k.ravel()], order=1, mode="nearest").reshape(th.shape)
    def dir(self, th): th = np.asarray(th, float); return np.cos(th)[..., None] * self.e1 + np.sin(th)[..., None] * self.e2
    def pt(self, th, s, lift=0.0):
        th = np.asarray(th, float); s = np.asarray(s, float); th, s = np.broadcast_arrays(th, s)
        return self.O + s[..., None] * self.a + (self.r(th, s) + lift)[..., None] * self.dir(th)
    def angle(self, v): v = np.asarray(v, float); return math.atan2(float(v @ self.e2), float(v @ self.e1))
    def avec_min(self, rmin, s_depuis=None, fondu=0.02):
        """Copie dont le rayon vaut au moins `rmin` au-delà de `s_depuis` (une bande qui doit coiffer une autre pièce : le moignon d'une main)."""
        s = self.s0 + np.arange(self.ns) * self.pas; k = np.ones(self.ns) if s_depuis is None else sstep((s - s_depuis) / fondu + 0.5)
        return Coque(self.O, self.a, self.e1, self.e2, self.s0, self.pas, np.maximum(self.R, (rmin * k)[:, None]))


class Atelier:
    def __init__(self, out, pas_nuage=0.004, graine=3):
        self.out = out; man = json.load(open(os.path.join(out, "pieces.json"), encoding="utf-8")); pre = man.get("prefixe_os", "")
        self.B = [b[len(pre):] for b in man["bones"]]; self.pre = pre
        c = np.load(os.path.join(out, "corps.npz")); toI = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1).astype(float)
        self.VT = toI(c["V"]); self.VB = toI(c["VB"]); self.Wc = c["W"].astype(float); F = c["F"]
        self.tris = np.concatenate([F[:, [0, 1, 2]], F[F[:, 3] >= 0][:, [0, 2, 3]]])
        self.XB = np.array([np.array(man.get("liaison", {}).get(pre + b, np.eye(4)), float) for b in self.B])
        rig = next(r for r in json.load(open(os.path.join(ICI, "reperes", "rigs.json"), encoding="utf-8")).values() if r["rig_name"] == man["rig"])
        jt = lambda p: np.array([p[0], p[2], -p[1]], float); mv = lambda b, p: (self.XB[self.B.index(b)] @ np.append(p, 1.0))[:3]
        self.JT = {b: jt(v["head"]) for b, v in rig["bones"].items()}
        self.J = {b: mv(b, jt(v["head"])) for b, v in rig["bones"].items() if b in self.B}            # articulations en pose de liaison
        self.Jf = {b: mv(b, jt(v["tail"])) for b, v in rig["bones"].items() if b in self.B}           # bout de chaque os
        # nuage dense du corps en pose de liaison (un point tous les `pas_nuage`), avec le sommet du corps le plus proche
        rng = np.random.default_rng(graine); T = self.VB[self.tris]; n_ = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); aire = np.linalg.norm(n_, axis=1) / 2
        nb = np.maximum(1, np.ceil(aire / pas_nuage ** 2).astype(int)); ti = np.repeat(np.arange(len(T)), nb)
        u = rng.uniform(size=(len(ti), 2)); sw = u.sum(1) > 1; u[sw] = 1 - u[sw]; b = np.stack([1 - u.sum(1), u[:, 0], u[:, 1]], 1)
        self.P = (T[ti] * b[..., None]).sum(1); self.Pv = self.tris[ti, b.argmax(1)]; self.Pw = self.Wc[self.Pv]
        N = n_ / np.maximum(np.linalg.norm(n_, axis=1, keepdims=True), 1e-12)
        if (N * (T.mean(1) - self.VB.mean(0))).sum() < 0: N = -N
        self.Pn = N[ti]; self.arbre = cKDTree(self.P); self.rng = np.random.default_rng(graine + 1)
        self.lots = {}; self.man = man
    # ------------------------------------------------------------------ mesures du corps
    def zone(self, os_): return self.Pw[:, [self.B.index(b) for b in os_ if b in self.B]].sum(1) > 0.5
    def coque(self, O, axe, s0, s1, os_, pas=0.01, K=96, lisse=(1.2, 2.5), rmax=0.6, avant=None, rmin=0.0):
        """Rayon maximal du corps (os `os_`) autour de l'axe, par tranche de `pas` et par secteur. `avant` : direction de l'angle 0."""
        O = np.asarray(O, float); a = unit(axe); ref = np.asarray(avant if avant is not None else (0, 0, 1), float)
        if abs(ref @ a) > 0.9: ref = np.array([1.0, 0, 0])
        e1 = unit(ref - (ref @ a) * a); e2 = np.cross(a, e1)
        m = self.zone(os_); D = self.P[m] - O; s = D @ a; ok = (s > s0 - pas) & (s < s1 + pas); D = D[ok]; s = s[ok]
        x = D @ e1; y = D @ e2; r = np.hypot(x, y); ok = r < rmax; x, y, r, s = x[ok], y[ok], r[ok], s[ok]
        ns = int(math.ceil((s1 - s0) / pas)) + 1; R = np.zeros((ns, K)); i = np.clip(np.round((s - s0) / pas).astype(int), 0, ns - 1); k = np.floor((np.arctan2(y, x) / (2 * np.pi) % 1.0) * K).astype(int) % K
        np.maximum.at(R, (i, k), r); vide = R <= 0
        if vide.all(): raise ValueError("coque vide : aucun point du corps dans la zone %s" % (os_,))
        R[vide] = np.nan
        for _ in range(K):                                                             # secteurs vides : voisins (angle puis tranche)
            if not np.isnan(R).any(): break
            nb_ = np.nanmean(np.stack([np.roll(R, 1, 1), np.roll(R, -1, 1), np.roll(R, 1, 0), np.roll(R, -1, 0)]), 0); R = np.where(np.isnan(R), nb_, R)
        R = np.nan_to_num(R, nan=float(np.nanmedian(R))); R = np.maximum(R, rmin)
        R = ndi.maximum_filter(R, size=(1, 3), mode=("nearest", "wrap")); R = ndi.gaussian_filter(R, lisse, mode=("nearest", "wrap"))
        return Coque(O, a, e1, e2, s0, pas, R)
    def membre(self, os0, os1, os_, f0=-0.05, f1=1.05, avant=None, **kw):
        """Coque d'un membre entre deux articulations : s = distance (m) depuis `os0`. Renvoie (coque, longueur)."""
        A = self.J[os0]; Bq = self.J[os1] if os1 in self.J else self.Jf[os0]; L = float(np.linalg.norm(Bq - A)); return self.coque(A, Bq - A, f0 * L, f1 * L, os_, avant=avant, **kw), L
    def poids(self, P, os_=None, lisse=None):
        """Poids du corps sous des points. `os_` : nom ou {os: part} -> pièce dure qui suit ces os d'un seul bloc."""
        P = np.asarray(P, float).reshape(-1, 3)
        if os_ is None: return self.Pw[self.arbre.query(P)[1]]
        if os_ == "auto": w = self.Pw[self.arbre.query(P)[1]].mean(0); os_ = self.B[int(w.argmax())]
        os_ = {os_: 1.0} if isinstance(os_, str) else os_; W = np.zeros((len(P), len(self.B))); t = sum(os_.values())
        for b, v in os_.items(): W[:, self.B.index(b)] = v / t
        return W
    def hors_corps(self, P, marge=0.012, os_=None, tours=2):
        """Repousse des points hors du corps (le long de la normale du corps) : rien ne traverse la peau ni le tissu."""
        P = np.array(P, float); sh = P.shape; P = P.reshape(-1, 3); m = self.zone(os_) if os_ is not None else np.ones(len(self.P), bool); tr = cKDTree(self.P[m]) if os_ is not None else self.arbre; Q = self.P[m]; Nq = self.Pn[m]
        for _ in range(tours):
            d, i = tr.query(P); h = ((P - Q[i]) * Nq[i]).sum(1); pousse = (d < 0.10) & (h < marge); P[pousse] += Nq[i[pousse]] * (marge - h[pousse])[:, None]
        return P.reshape(sh)
    # ------------------------------------------------------------------ pièces
    def ajoute(self, mat, V, F, UV, W, lisse=True):
        """V en pose de liaison ; F quads (indice -1 pour un triangle) ; UV par sommet."""
        L = self.lots.setdefault((mat, bool(lisse)), dict(V=[], F=[], UV=[], W=[], n=0)); V = np.asarray(V, float).reshape(-1, 3); F = np.asarray(F, int).reshape(-1, 4)
        L["F"].append(np.where(F >= 0, F + L["n"], -1)); L["V"].append(V); L["UV"].append(np.asarray(UV, float).reshape(-1, 2)); L["W"].append(np.asarray(W, float).reshape(len(V), -1)); L["n"] += len(V)
    @staticmethod
    def grille(nr, nk, ferme=False, o=0):
        idx = lambda r, k: o + r * nk + (k % nk); return [[idx(r, k), idx(r, k + 1), idx(r + 1, k + 1), idx(r + 1, k)] for r in range(nr - 1) for k in range(nk if ferme else nk - 1)]
    def bande(self, cq, s, larg, mat, ep=0.008, jeu=0.004, th=None, biseau=0.006, os_=None, pente=0.0, phase=0.0, tuile=0.25, gonfle=0.0, pas=0.012, lisse=True, ends=True):
        """Sangle autour du membre à la hauteur `s`, large de `larg`. th=(a0, a1) : arc ouvert ; sinon anneau fermé.
        pente : la bande monte et descend de ±pente (m) sur un tour (bandage en biais, ceinture penchée)."""
        ferme = th is None; a0, a1 = (0.0, 2 * np.pi) if ferme else th; rm = float(cq.r((a0 + a1) / 2, s)); nk = max(8, int(abs(a1 - a0) * rm / pas)); T = np.linspace(a0, a1, nk, endpoint=not ferme)
        sc = s + pente * np.sin(T - phase); b = min(biseau, larg * 0.3); off = np.array([-larg / 2, -larg / 2 + b, 0.0, larg / 2 - b, larg / 2]); lift = np.array([-0.004, jeu + ep, jeu + ep * (1 + gonfle), jeu + ep, -0.004])
        ond = 1 + 0.25 * gonfle * np.sin(T * 7 + phase * 3)
        P = np.stack([cq.pt(T, sc + o, l * (ond if l > 0 else 1.0)) for o, l in zip(off, lift)]); nr = len(off)
        if not ferme and ends:                                                          # bouts rentrés sous la surface
            P[:, 0] = np.stack([cq.pt(T[0], sc[0] + o, -0.004) for o in off]); P[:, -1] = np.stack([cq.pt(T[-1], sc[-1] + o, -0.004) for o in off])
        arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P[2], axis=0), axis=1))]); u0, v0 = self.rng.uniform(0, 1, 2)
        UV = np.stack([np.broadcast_to(u0 + arc / tuile, (nr, nk)), np.broadcast_to(v0 + (off / tuile)[:, None], (nr, nk))], -1)
        W = np.broadcast_to(self.poids(cq.pt(T, sc), os_)[None], (nr, nk, len(self.B)))
        self.ajoute(mat, P, self.grille(nr, nk, ferme), UV, W, lisse); return cq.pt(T, sc, jeu + ep)
    def manchon(self, cq, s0, s1, mat, lift=0.004, nk=72, nr=12, os_=None, tuile=0.25):
        """Vêtement ajusté (gilet, manche, jambière) : nappe fermée autour du membre entre s0 et s1 (nombres, ou fonctions de
        l'angle pour une emmanchure ou un bord en biais). Les deux bords rentrent sous la surface."""
        T = np.linspace(0, 2 * np.pi, nk, endpoint=False); a0 = np.array([s0(t) for t in T]) if callable(s0) else np.full(nk, float(s0)); a1 = np.array([s1(t) for t in T]) if callable(s1) else np.full(nk, float(s1))
        tt = np.linspace(0, 1, nr)[:, None]; S = a0[None] + tt * (a1 - a0)[None]; L = np.full((nr, nk), lift); L[0] = L[-1] = -0.004; TT = np.broadcast_to(T, (nr, nk)); P = cq.pt(TT, S, L)
        rm = float(np.mean(cq.r(T, (a0 + a1) / 2))); UV = np.stack([TT * rm / tuile, S / tuile], -1)
        self.ajoute(mat, P, self.grille(nr, nk, True), UV, self.poids(cq.pt(TT, S), os_), True)
    def plaque(self, cq, th, s, contour, mat, ep=0.014, jeu=0.004, biseau=0.012, os_="auto", sub=3, tourne=0.0, bombe=0.0, tuile=0.25, lisse=False, anneaux=(0.62, 0.3)):
        """Plaque taillée : `contour` = [(u, v)] en mètres autour du point (angle th, hauteur s), u le long de la surface
        (angles croissants), v le long de l'axe. Bord rentré dans le corps, chant vertical, dessus plat à facettes."""
        c = np.array(contour, float); cs, sn = math.cos(tourne), math.sin(tourne); c = c @ np.array([[cs, sn], [-sn, cs]]); n = len(c)
        bord = np.concatenate([c[i] + (c[(i + 1) % n] - c[i]) * np.linspace(0, 1, sub, endpoint=False)[:, None] for i in range(n)]); ctr = c.mean(0); m = len(bord)
        r0 = float(cq.r(th, s)); d = np.linalg.norm(bord - ctr, axis=1); rent = ctr + (bord - ctr) * np.maximum(0.2, 1 - biseau / np.maximum(d, 1e-6))[:, None]
        rings = [(bord, -0.004), (bord, jeu + ep * 0.5), (rent, jeu + ep)] + [(ctr + (bord - ctr) * f, jeu + ep + bombe * (1 - f)) for f in anneaux]
        pt = lambda q, l: cq.pt(th + q[..., 0] / r0, s + q[..., 1], l)
        V = np.concatenate([pt(q, l) for q, l in rings] + [pt(ctr, jeu + ep + bombe)[None]]); nrg = len(rings)
        F = self.grille(nrg, m, True) + [[(nrg - 1) * m + k, (nrg - 1) * m + (k + 1) % m, nrg * m, -1] for k in range(m)]
        u0, v0 = self.rng.uniform(0, 1, 2); q2 = np.concatenate([q for q, _ in rings] + [ctr[None]]); UV = np.stack([u0 + q2[:, 0] / tuile, v0 + q2[:, 1] / tuile], 1)
        self.ajoute(mat, V, F, UV, self.poids(V, os_) if os_ is not None else self.poids(V), lisse); return pt(ctr, jeu + ep)
    def boite(self, mat, c, R, demi, W=None, os_="auto", uv=(0.0, 0.0), tuile=0.25, lisse=False, biseau=0.0):
        """Boîte : centre c, axes R (colonnes), demi-côtés. biseau : arêtes du dessus (axe 3) chanfreinées."""
        c = np.asarray(c, float); R = np.asarray(R, float); d = np.asarray(demi, float); sg = np.array([[-1, -1], [1, -1], [1, 1], [-1, 1]], float)
        bas = np.concatenate([sg * d[:2], -np.ones((4, 1)) * d[2]], 1); haut = np.concatenate([sg * (d[:2] - biseau), np.ones((4, 1)) * d[2]], 1)
        if biseau > 0:
            mil = np.concatenate([sg * d[:2], np.ones((4, 1)) * (d[2] - biseau)], 1); L = np.concatenate([bas, mil, haut]); F = [[0, 3, 2, 1]] + [[k, (k + 1) % 4, 4 + (k + 1) % 4, 4 + k] for k in range(4)] + [[4 + k, 4 + (k + 1) % 4, 8 + (k + 1) % 4, 8 + k] for k in range(4)] + [[8, 9, 10, 11]]
        else: L = np.concatenate([bas, haut]); F = [[0, 3, 2, 1]] + [[k, (k + 1) % 4, 4 + (k + 1) % 4, 4 + k] for k in range(4)] + [[4, 5, 6, 7]]
        V = c + L @ R.T; UV = np.stack([uv[0] + (L[:, 0] + L[:, 2] * 0.5) / tuile, uv[1] + (L[:, 1] + L[:, 2] * 0.5) / tuile], 1)
        self.ajoute(mat, V, F, UV, W if W is not None else self.poids(V, os_), lisse); return V
    def repere(self, cq, th, s, lift=0.0, tourne=0.0):
        """Point posé sur la coque et repère local (tangente le long des angles, axe, normale sortante)."""
        P = cq.pt(th, s, lift); t = unit(cq.pt(th + 0.02, s, lift) - cq.pt(th - 0.02, s, lift)); n = unit(np.cross(t, cq.a)); n = n if n @ cq.dir(th) > 0 else -n; a = np.cross(n, t)
        R = np.stack([t, a, n], 1)
        if tourne: R = rot_axe(n, tourne) @ R
        return P, R
    def boucle(self, cq, th, s, l=0.05, h=0.045, mat="laiton", ep=0.007, jeu=0.010, tourne=0.0, os_="auto", ardillon=True):
        """Boucle carrée : cadre de quatre barres et ardillon, posée sur la coque."""
        P, R = self.repere(cq, th, s, jeu, tourne); W = self.poids(P[None], os_)[0]; w8 = lambda n_: np.broadcast_to(W, (n_, len(self.B)))
        for cx, cy, dx, dy in ((-l / 2, 0, ep / 2, h / 2 + ep / 2), (l / 2, 0, ep / 2, h / 2 + ep / 2), (0, -h / 2, l / 2, ep / 2), (0, h / 2, l / 2, ep / 2)):
            self.boite(mat, P + R @ np.array([cx, cy, ep * 0.5]), R, (dx, dy, ep * 0.75), W=w8(12), biseau=ep * 0.3, uv=tuple(self.rng.uniform(0, 1, 2)))
        if ardillon: self.boite(mat, P + R @ np.array([0, 0, ep * 0.9]), R, (l / 2 + ep * 0.3, ep * 0.32, ep * 0.4), W=w8(8), uv=tuple(self.rng.uniform(0, 1, 2)))
        return P
    def nappe(self, mat, P, W, uv=None, lisse=True, garde=None, tuile=None):
        """Pan de tissu libre : grille de points (rangées, colonnes, 3). garde : masque des carreaux conservés (trous, lambeaux)."""
        nr, nk = P.shape[:2]; F = np.array(self.grille(nr, nk)).reshape(nr - 1, nk - 1, 4)
        if garde is not None: F = F[garde]
        if uv is None: uv = np.stack(np.meshgrid(np.linspace(0, 1, nk), np.linspace(1, 0, nr)), -1)
        self.ajoute(mat, P, F.reshape(-1, 4), uv, W, lisse)
    # ------------------------------------------------------------------ écriture
    def ecrire(self, materiaux, prefixe="hab"):
        toB = lambda P: np.stack([P[:, 0], -P[:, 2], P[:, 1]], 1); noms = []
        for (mat, lisse), L in self.lots.items():
            V = np.concatenate(L["V"]); F = np.concatenate(L["F"]); UV = np.concatenate(L["UV"]); W = np.concatenate(L["W"]); W = W / np.maximum(W.sum(1, keepdims=True), 1e-9)
            M = np.einsum("nb,bij->nij", W, self.XB); Mi = np.linalg.inv(M); VT = np.einsum("nij,nj->ni", Mi[:, :3, :3], V) + Mi[:, :3, 3]      # pose de liaison -> bras en croix
            nom = "%s_%s%s" % (prefixe, mat, "" if lisse else "_f"); UVc = UV[np.where(F >= 0, F, 0)].astype(np.float32)
            np.savez_compressed(os.path.join(self.out, nom + ".npz"), V=toB(VT).astype(np.float32), F=F.astype(np.int32), UVc=UVc, W=W.astype(np.float32), smooth=np.array(lisse))
            noms.append(dict(name=nom, mat=mat)); print("habit", nom, len(V), "sommets", int((F[:, 3] >= 0).sum()) * 2 + int((F[:, 3] < 0).sum()), "triangles")
        p = os.path.join(self.out, "pieces.json"); man = json.load(open(p, encoding="utf-8")); deja = {q["name"] for q in noms}
        man["pieces"] = [q for q in man["pieces"] if q["name"] not in deja and not q["name"].startswith(prefixe + "_")] + noms; man["materials"].update(materiaux)
        json.dump(man, open(p, "w", encoding="utf-8"), indent=1)


# ---------------------------------------------------------------------------------------------- textures répétables
def tex_cuir(out, nom="cuir", base=(0.105, 0.085, 0.08), T=512, graine=5, rouille=(0.30, 0.15, 0.08), clous=18):
    """Cuir sombre patiné : grain, éraflures claires, taches de rouille, clous. Avec sa carte de relief."""
    rng = np.random.default_rng(graine); g = 0.5 * bruit(rng, (T, T), 1.2) + 0.35 * bruit(rng, (T, T), 6) + 0.3 * bruit(rng, (T, T), 28)
    img = np.array(base) * (1 + 0.16 * g)[..., None]; h = 0.25 * bruit(rng, (T, T), 1.0) + 0.5 * bruit(rng, (T, T), 5)
    er = np.zeros((T, T)); n = 60
    for _ in range(n):                                                                  # éraflures : traits fins plus clairs
        x, y = rng.uniform(0, T, 2); a = rng.uniform(0, np.pi); L = rng.uniform(15, 70); t = np.linspace(0, L, int(L)); xi = ((x + np.cos(a) * t) % T).astype(int); yi = ((y + np.sin(a) * t) % T).astype(int); er[yi, xi] = rng.uniform(0.4, 1.0)
    er = ndi.gaussian_filter(er, 0.7, mode="wrap"); img = img + er[..., None] * np.array([0.16, 0.14, 0.12]); h -= er * 1.2
    ta = np.clip(bruit(rng, (T, T), 22) * 0.9 - 0.9, 0, 1); img = img * (1 - 0.6 * ta[..., None]) + np.array(rouille) * 0.6 * ta[..., None]
    yy, xx = np.mgrid[0:T, 0:T]
    for _ in range(clous):                                                              # clous : pastille de métal mat
        x, y = rng.uniform(0, T, 2); d = np.hypot((xx - x + T / 2) % T - T / 2, (yy - y + T / 2) % T - T / 2); m = np.clip(1.5 - d / 4.0, 0, 1)
        img = img * (1 - m[..., None]) + np.array([0.36, 0.30, 0.24]) * m[..., None] * (1 - 0.4 * np.clip(d / 6, 0, 1))[..., None]; h += m * 2.5
    sauver(img, os.path.join(out, nom + ".png")); sauver(carte_normale(ndi.gaussian_filter(h, 0.6, mode="wrap"), 1.6), os.path.join(out, nom + "_n.png"))
    return dict(albedo=nom + ".png", normal=nom + "_n.png", normal_strength=1.0, rough=0.72, spec=0.3)
def tex_laiton(out, nom="laiton", T=256, graine=8):
    rng = np.random.default_rng(graine); g = 0.5 * bruit(rng, (T, T), 1.5) + 0.5 * bruit(rng, (T, T), 12); ta = np.clip(bruit(rng, (T, T), 9) - 0.8, 0, 1)
    img = np.array([0.36, 0.255, 0.105]) * (1 + 0.14 * g)[..., None]; img = img * (1 - 0.7 * ta[..., None]) + np.array([0.16, 0.12, 0.08]) * 0.7 * ta[..., None]
    sauver(img, os.path.join(out, nom + ".png")); sauver(carte_normale(g, 1.2), os.path.join(out, nom + "_n.png"))
    return dict(albedo=nom + ".png", normal=nom + "_n.png", normal_strength=0.7, rough=0.45, spec=0.6, metal=0.55)
def tex_bandage(out, nom="bandage", T=512, graine=9, base=(0.50, 0.44, 0.37)):
    """Bandes de toile enroulées : rayures en biais (une par tour), trame, salissures."""
    rng = np.random.default_rng(graine); yy, xx = np.mgrid[0:T, 0:T] / T; ph = (yy * 8 + 0.6 * np.sin(xx * 2 * np.pi)) % 1.0; bord = np.exp(-((ph - 0.5) / 0.06) ** 2) + np.exp(-(np.minimum(ph, 1 - ph) / 0.05) ** 2)
    trame = 0.5 * np.sin(xx * T * 1.6) * np.sin(yy * T * 1.6); g = bruit(rng, (T, T), 14); sale = np.clip(bruit(rng, (T, T), 30) - 0.3, 0, 1)
    img = np.array(base) * (1 + 0.05 * trame + 0.10 * g - 0.45 * bord)[..., None]; img = img * (1 - 0.45 * sale[..., None]) + np.array([0.20, 0.15, 0.12]) * 0.45 * sale[..., None]
    h = -1.6 * bord + 0.25 * trame + 0.4 * g; sauver(img, os.path.join(out, nom + ".png")); sauver(carte_normale(ndi.gaussian_filter(h, 1.0, mode="wrap"), 2.2), os.path.join(out, nom + "_n.png"))
    return dict(albedo=nom + ".png", normal=nom + "_n.png", normal_strength=1.0, rough=0.9, spec=0.15)

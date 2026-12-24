"""Braises du hub (foyer de forge, vasques) : charbons, lit et bûches écrits directement dans le GLB, chacun avec sa carte.

Contrôle AAA R78 : la lueur découpée face par face donnait des carrés, le lit un aplat, les charbons des cailloux. Ici la
chaleur est peinte texel par texel sur la forme elle-même : elle naît dessous et au fond des gerçures, puis s'éteint en
montant ; la cendre se pose dessus. Trois cartes de 2048 px (couleur, relief, chaleur) :
  haut gauche = 16 charbons (dépliage octaédrique), du plus froid au plus chaud ; haut droit = 3 bûches ; bas = lit.

Appelé par hub_props.py > make_static. Repère de construction : Blender (Z en haut), rendu en glTF à l'écriture.
"""
import io
import math

import numpy as np
from PIL import Image

SIZE, TILE, PAD = 2048, 256, 4
# Couleur linéaire selon la chaleur : rouge sombre, orangé, cœur jaune. Presque pas de bleu, sinon l'image vire au saumon
RAMP = ((0.0, (0.0, 0.0, 0.0)), (0.22, (0.055, 0.003, 0.0)), (0.45, (0.42, 0.045, 0.001)), (0.68, (0.95, 0.190, 0.004)), (1.0, (1.0, 0.52, 0.035)))


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(p, scale, seed, octaves=3):
    """Bruit de valeur en 3D, somme d'octaves, dans [-1, 1]."""
    out, amp, total = 0.0, 1.0, 0.0
    lattice = np.random.default_rng(seed).uniform(-1, 1, (32, 32, 32))
    for o in range(octaves):
        q = p * scale * 2 ** o + 7.3 * o
        i = np.floor(q).astype(int)
        f = q - i
        f = f * f * (3 - 2 * f)
        acc = 0.0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    w = (f[..., 0] if dx else 1 - f[..., 0]) * (f[..., 1] if dy else 1 - f[..., 1]) * (f[..., 2] if dz else 1 - f[..., 2])
                    acc = acc + w * lattice[(i[..., 0] + dx) % 32, (i[..., 1] + dy) % 32, (i[..., 2] + dz) % 32]
        out, total, amp = out + acc * amp, total + amp, amp * 0.5
    return out / total


def cells(p, seeds):
    """Distances aux deux graines les plus proches : l'écart est nul sur une gerçure."""
    d1, d2 = np.full(p.shape[:-1], 1e9), np.full(p.shape[:-1], 1e9)
    for s in seeds:
        d = np.sqrt(((p - s) ** 2).sum(-1))
        d2 = np.where(d < d1, d1, np.minimum(d2, d))
        d1 = np.minimum(d1, d)
    return d1, d2


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def octa(n, inset=0.0):
    """n × n directions du dépliage octaédrique ; le centre du carré est le dessus."""
    a = np.linspace(-1 + inset, 1 - inset, n)
    x, y = np.meshgrid(a, a, indexing="xy")
    z = 1 - np.abs(x) - np.abs(y)
    fx, fy = (1 - np.abs(y)) * np.where(x >= 0, 1, -1), (1 - np.abs(x)) * np.where(y >= 0, 1, -1)
    return unit(np.stack([np.where(z < 0, fx, x), np.where(z < 0, fy, y), z], -1))


def grid_normals(p):
    du, dv = np.gradient(p, axis=1), np.gradient(p, axis=0)
    return unit(np.cross(du, dv)), du, dv


def upsample(v, h, w):
    """Agrandit une grille de vecteurs (sommets) à h × w texels, en linéaire comme le rendu."""
    y, x = np.linspace(0, v.shape[0] - 1, h), np.linspace(0, v.shape[1] - 1, w)
    i, j = np.minimum(y.astype(int), v.shape[0] - 2), np.minimum(x.astype(int), v.shape[1] - 2)
    fy, fx = (y - i)[:, None, None], (x - j)[None, :, None]
    row = lambda k: v[k][:, j] * (1 - fx) + v[k][:, j + 1] * fx
    return row(i) * (1 - fy) + row(i + 1) * fy


def relief(fine, coarse, coarse_n, flip):
    """Normale tangente (vert vers le haut, glTF) de la forme fine posée sur le maillage léger."""
    h, w = fine.shape[:2]
    n_hi = grid_normals(fine)[0] * flip
    low = upsample(coarse, h, w)
    n_lo = unit(upsample(coarse_n, h, w))
    du, dv = np.gradient(low, axis=1), np.gradient(low, axis=0)
    t = unit(du - n_lo * (du * n_lo).sum(-1, keepdims=True))
    b = np.cross(n_lo, t)
    b = b * np.where((b * dv).sum(-1, keepdims=True) > 0, -1, 1)
    out = np.stack([(n_hi * t).sum(-1), (n_hi * b).sum(-1), np.maximum((n_hi * n_lo).sum(-1), 0.15)], -1)
    return unit(out)


def faces(rows, cols, start, flip):
    i, j = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    a = (start + i * cols + j).ravel()
    quads = np.stack([a, a + 1, a + cols + 1, a, a + cols + 1, a + cols], -1)
    return (quads if flip > 0 else quads[:, ::-1]).ravel()


class Embers:
    def __init__(self, seed):
        self.seed = seed
        self.base = np.zeros((SIZE, SIZE, 3)) + 0.02
        self.heat = np.zeros((SIZE, SIZE))
        self.norm = np.zeros((SIZE, SIZE, 3)) + (0, 0, 1)
        self.pos, self.nor, self.uv, self.tri, self.count = [], [], [], [], 0
        self.shapes = [self._coal(i) for i in range(16)]

    def _paint(self, x, y, base, heat, norm):
        h, w = heat.shape
        self.base[y:y + h, x:x + w], self.heat[y:y + h, x:x + w], self.norm[y:y + h, x:x + w] = base, heat, norm

    def _emit(self, p, n, uv, flip):
        rows, cols = p.shape[:2]
        self.tri.append(faces(rows, cols, self.count, flip))
        self.pos.append(p.reshape(-1, 3)), self.nor.append(n.reshape(-1, 3)), self.uv.append(uv.reshape(-1, 2))
        self.count += rows * cols

    @staticmethod
    def _charcoal(p, up, seed, scale):
        """Couleur du charbon : noir mat à reflets, veiné, cendre grise posée sur ce qui regarde le ciel."""
        grain = noise(p, scale, seed, 4)
        ash = smooth(0.30, 0.85, noise(p, scale * 0.45, seed + 1, 4) * 0.9 + 0.45 * up - 0.12)
        dark = 0.0085 + 0.0060 * grain[..., None] * np.array([1.0, 0.97, 0.95])
        return dark + ash[..., None] * (np.array([0.058, 0.053, 0.049]) * (0.62 + 0.38 * grain[..., None]) - dark) * 0.75, ash

    def _coal(self, k):
        """Morceau cassé : intersection de plans, arêtes vives, éclats en gradins, gerçures ; plus chaud quand k monte."""
        rng = np.random.default_rng(self.seed * 100 + k)
        planes = unit(rng.normal(size=(rng.integers(9, 14), 3)))
        far = rng.uniform(0.62, 1.0, len(planes))
        stretch = np.array([rng.uniform(1.05, 1.45), rng.uniform(0.8, 1.0), rng.uniform(0.62, 0.85)])
        seeds = unit(rng.normal(size=(11, 3))) * rng.uniform(0.6, 0.95, (11, 1))

        def shape(d):
            lean = np.maximum(d @ planes.T, 0.05)
            r = far / lean
            r = np.minimum(-np.log(np.exp(-22 * np.minimum(r, 3)).sum(-1)) / 22, 1.15)
            step = noise(d * r[..., None], 1.7, k + 3, 2)
            r = r * (1 + 0.055 * np.round(step * 3) / 3 + 0.020 * noise(d, 7.0, k + 9, 3))
            d1, d2 = cells(d * r[..., None], seeds)
            crack = 1 - smooth(0.0, 0.085, d2 - d1 + 0.035 * noise(d, 9.0, k + 5, 2))
            return d * (r * (1 - 0.11 * crack))[..., None] * stretch, crack

        fine, crack = shape(octa(TILE - 2 * PAD))
        n_hi = grid_normals(fine)[0]
        flip = 1.0 if (n_hi * fine).sum(-1).mean() > 0 else -1.0
        up = n_hi[..., 2] * flip
        base, ash = self._charcoal(fine, up, 40 + k, 3.1)
        power = 0.42 + 0.58 * (k / 15.0)
        # Dessous incandescent, bord irrégulier ; les gerçures portent la chaleur plus haut
        low = smooth(0.62, -0.42, fine[..., 2] / stretch[2] + 0.34 * noise(fine, 2.6, k + 60, 4) - 0.42 * (power - 0.6))
        heat = power * (1.02 * low * (0.72 + 0.28 * noise(fine, 5.0, k + 80, 3)) + crack * (0.30 + 0.66 * smooth(1.0, -0.2, fine[..., 2] / stretch[2])))
        heat = np.clip(heat * (1 - 0.55 * ash * (1 - crack)), 0, 1)
        out = {}
        x, y = (k % 4) * TILE, (k // 4) * TILE
        for n in (13, 8):
            p = shape(octa(n))[0]
            # Bords du carré : mêmes points deux à deux, la normale doit l'être aussi
            nrm = unit(grid_normals(p)[0] * flip + 0.35 * unit(p))
            for edge in (nrm[0], nrm[-1], nrm[:, 0], nrm[:, -1]):
                edge[:] = unit(edge + edge[::-1])
            nrm[0, 0] = nrm[0, -1] = nrm[-1, 0] = nrm[-1, -1] = (0, 0, -1)
            if n == 13:
                tangent = relief(fine, p, nrm, flip)
            a = (PAD + 0.5 + np.linspace(0, 1, n) * (TILE - 2 * PAD - 1)) / SIZE
            u, v = np.meshgrid(a + x / SIZE, a + y / SIZE, indexing="xy")
            out[n] = (p, nrm, np.stack([u, v], -1), flip)
        pad = lambda m: np.pad(m, ((PAD, PAD), (PAD, PAD)) + ((0, 0),) * (m.ndim - 2), mode="edge")
        self._paint(x, y, pad(base), pad(heat), pad(tangent))
        return out

    def coal(self, at, size, warmth, rng):
        """Pose un morceau : warmth 0 à 1 choisit la planche ; léger basculement, la chaleur reste dessous."""
        k = int(np.clip(round(warmth * 15 + rng.uniform(-3, 3)), 0, 15))
        p, n, uv, flip = self.shapes[k][13 if size > 0.026 else 8]
        yaw, pitch, roll = rng.uniform(0, 6.283), rng.uniform(-0.45, 0.45), rng.uniform(-0.45, 0.45)
        cz, sz, cx, sx, cy, sy = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch), math.cos(roll), math.sin(roll)
        m = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]) @ np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
        self._emit(p @ m.T * size + np.asarray(at), n @ m.T, uv, flip)

    def bed(self, half, profile, seed):
        """Lit : menus morceaux serrés, la chaleur monte entre eux. half = demi-axes (m) ; profile(q) = hauteur, q de 0 à 1."""
        w, h = SIZE, SIZE // 2
        x, y = np.meshgrid(np.linspace(-1, 1, w) * half[0], np.linspace(1, -1, h) * half[1], indexing="xy")
        q = np.sqrt((x / half[0]) ** 2 + (y / half[1]) ** 2)
        flat = np.stack([x, y, np.zeros_like(x)], -1)
        # Graines en grille brouillée : on ne mesure que les neuf voisines
        rng, cell = np.random.default_rng(seed), 0.021
        jit = rng.uniform(0.08, 0.92, (128, 128, 2))
        warp = flat + 0.004 * np.stack([noise(flat, 70, seed + i, 2) for i in range(3)], -1)
        gx, gy = np.floor(warp[..., 0] / cell).astype(int), np.floor(warp[..., 1] / cell).astype(int)
        d1, d2, who = np.full(x.shape, 9.0), np.full(x.shape, 9.0), np.zeros(x.shape)
        tone = rng.uniform(0, 1, (128, 128))
        for ix in (-1, 0, 1):
            for iy in (-1, 0, 1):
                j = jit[(gx + ix) % 128, (gy + iy) % 128]
                d = np.hypot(warp[..., 0] - (gx + ix + j[..., 0]) * cell, warp[..., 1] - (gy + iy + j[..., 1]) * cell)
                near = d < d1
                d2 = np.where(near, d1, np.minimum(d2, d))
                who = np.where(near, tone[(gx + ix) % 128, (gy + iy) % 128], who)
                d1 = np.minimum(d1, d)
        gap = 1 - smooth(0.0, 0.0075, d2 - d1)
        rough = noise(flat, 90, seed + 7, 4)
        height = 0.009 * np.sqrt(np.clip(1 - gap, 0, 1)) * (0.45 + 0.55 * who) + 0.0014 * rough
        fine = np.stack([x, y, profile(q) + height], -1)
        base, ash = self._charcoal(flat, np.full(x.shape, 0.55), seed + 20, 26.0)
        live = smooth(1.02, 0.35, q + 0.20 * noise(flat, 6.0, seed + 11, 3))
        heat = live * np.clip(0.66 * gap + 0.46 * smooth(0.45, 1.0, who) * (0.7 + 0.3 * rough) + 0.27 + 0.24 * noise(flat, 11.0, seed + 13, 3), 0, 1)
        r, c = 24, 48
        gx, gy = np.meshgrid(np.linspace(-1, 1, c), np.linspace(1, -1, r), indexing="xy")
        # Carré ramené au disque : le bord du maillage suit l'ellipse
        dx, dy = gx * np.sqrt(1 - gy ** 2 / 2), gy * np.sqrt(1 - gx ** 2 / 2)
        px, py = dx * half[0], dy * half[1]
        low = np.stack([px, py, profile(np.hypot(dx, dy))], -1)
        nrm = grid_normals(low)[0]
        flip = 1.0 if nrm[..., 2].mean() > 0 else -1.0
        flat_low = np.stack([x, y, profile(q)], -1)
        up = grid_normals(flat_low)[0]
        up *= np.sign(up[..., 2:])
        n_hi = grid_normals(fine)[0]
        n_hi *= np.sign(n_hi[..., 2:])
        tilt = n_hi - up
        self._paint(0, SIZE // 2, base, heat, unit(np.stack([tilt[..., 0], tilt[..., 1], np.ones(x.shape)], -1)))
        uv = np.stack([0.5 + dx * 0.498, 0.75 - dy * 0.249], -1)
        self._emit(low, nrm * flip, uv, flip)

    def log(self, slot, a, b, r, seed):
        """Bûche à demi consumée : section fendue, peau en écailles allongées dans le fil, gerçures rouges à bord doux."""
        rng = np.random.default_rng(seed)
        a, b = np.array(a, float), np.array(b, float)
        length = np.linalg.norm(b - a)
        axis = (b - a) / length
        side = unit(np.cross(axis, (0, 0, 1.0)))
        top = np.cross(side, axis)
        split, bite, turn = rng.uniform(0, 6.28), rng.uniform(0.5, 0.8), 2 * math.pi
        seeds = np.stack([rng.uniform(0, length, int(length * r * turn / 0.0012)), rng.uniform(0, turn * r, int(length * r * turn / 0.0012))], 1)
        wrap = lambda w: (w + math.pi) % turn - math.pi

        def shape(n, m):
            w, s = np.meshgrid(np.linspace(0, turn, m), np.linspace(0, 1, n), indexing="xy")
            ring = np.stack([s * length, np.cos(w) * r, np.sin(w) * r], -1)
            base = np.minimum(1.0, 0.70 / np.maximum(0.30, np.cos(wrap(w - split))))
            base = np.minimum(base, 0.62 / np.maximum(0.30, np.cos(wrap(w - split - 1.75))))
            eaten = 1 - 0.24 * np.exp(-((s - bite) / 0.16) ** 2) + 0.05 * np.sin(9 * s + seed)
            taper = np.clip(np.minimum(s, 1 - s) / 0.05, 0.0, 1.0) ** 0.35
            wob = 0.004 * noise(ring, 60, seed, 2)
            d1, d2 = np.full(w.shape, 9.0), np.full(w.shape, 9.0)
            for x, y in seeds:
                d = np.hypot((s * length - x + wob) * 0.62, wrap(w - y / r) * r + wob)
                d2 = np.where(d < d1, d1, np.minimum(d2, d))
                d1 = np.minimum(d1, d)
            gap = 1 - smooth(0.0, 0.0095, d2 - d1)
            rad = r * base * eaten * taper * (1 - 0.17 * gap ** 1.5) + 0.0011 * noise(ring, 170, seed + 1, 3)
            bow = 0.010 * np.sin(3.1 * s + seed)
            p = a + axis * (s * length)[..., None] + side * (np.cos(w) * rad + bow)[..., None] + top * (np.sin(w) * rad)[..., None]
            return p, gap, s, w, eaten, ring

        wide, tall = 1024, 336
        # Une ligne de la carte = un tour ; la longueur suit u
        fine, gap, s, w, eaten, ring = (np.swapaxes(m, 0, 1) for m in shape(wide, tall))
        coarse = np.swapaxes(shape(96, 34)[0], 0, 1)
        core = a + axis * np.linspace(0, 1, 96)[None, :, None] * length
        nrm = grid_normals(coarse)[0]
        flip = 1.0 if (nrm * (coarse - core)).sum(-1).mean() > 0 else -1.0
        nrm = nrm * flip
        nrm[0] = nrm[-1] = unit(nrm[0] + nrm[-1])
        up = grid_normals(fine)[0][..., 2] * flip
        base, ash = self._charcoal(ring, up, seed + 30, 24.0)
        base = base * (1 - 0.5 * gap[..., None])
        reach = smooth(0.35, -0.55, np.sin(w) + 0.45 * noise(ring, 16, seed + 4, 3)) + smooth(0.90, 0.78, eaten + 0.05 * noise(ring, 20, seed + 6, 3))
        ends = smooth(0.02, 0.14, s) * smooth(0.98, 0.86, s)
        heat = np.clip(ends * np.clip(reach, 0, 1) * (0.95 * gap ** 0.8 * smooth(-0.55, 0.45, noise(ring, 22, seed + 9, 3)) + 0.30 * smooth(-0.1, 0.7, noise(ring, 30, seed + 8, 3))), 0, 1)
        self._paint(SIZE // 2, slot * 340, base, heat, relief(fine, coarse, nrm, flip))
        u, v = np.meshgrid(np.linspace(0.5, wide - 0.5, 96) / SIZE + 0.5, (slot * 340 + np.linspace(0.5, tall - 0.5, 34)) / SIZE, indexing="xy")
        self._emit(coarse, nrm, np.stack([u, v], -1), flip)

    def images(self):
        to_srgb = lambda c: np.where(c <= 0.0031308, c * 12.92, 1.055 * np.clip(c, 1e-6, 1) ** (1 / 2.4) - 0.055)
        glow = np.stack([np.interp(self.heat, [t for t, _ in RAMP], [c[i] for _, c in RAMP]) for i in range(3)], -1)

        def webp(a, quality):
            out = io.BytesIO()
            Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(out, "WEBP", quality=quality, method=6)
            return out.getvalue()
        return {"charbon": webp(to_srgb(np.clip(self.base, 0, 1)), 88), "braise": webp(to_srgb(glow), 92), "braise_normal": webp(self.norm * 0.5 + 0.5, 92)}

    def mesh(self):
        """(positions, normales, uv, indices) en glTF : (x, y, z) de Blender devient (x, z, −y)."""
        turn = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], -1)
        assert self.count < 65535, "trop de sommets pour des indices 16 bits"
        return turn(np.concatenate(self.pos)), turn(np.concatenate(self.nor)), np.concatenate(self.uv), np.concatenate(self.tri)


def foyer():
    """Lit du feu de forge (grille de 1,5 × 0,9 m, feu à 0,11 m) : dôme, 150 charbons, 130 éclats, trois bûches."""
    E, rng = Embers(6), np.random.default_rng(31)
    dome = lambda q: 0.112 - 0.075 * np.minimum(q, 1.05) ** 2.0
    E.bed((0.66, 0.37), dome, 6)
    for i in range(280):
        big = i < 150
        q, a = rng.random() ** (0.5 if big else 0.62), rng.uniform(0, 6.283)
        size = rng.uniform(0.032, 0.060) if big else rng.uniform(0.010, 0.022)
        E.coal((math.cos(a) * 0.66 * q, math.sin(a) * 0.37 * q, float(dome(q)) + (0.010 if big else 0.012) + rng.uniform(0, 0.012)), size, 1.05 - q * 0.95, rng)
    E.log(0, (-0.47, -0.19, 0.150), (0.30, 0.09, 0.215), 0.062, 3)
    E.log(1, (0.50, -0.15, 0.150), (-0.16, 0.13, 0.268), 0.055, 8)
    E.log(2, (-0.34, 0.24, 0.150), (0.40, 0.21, 0.190), 0.052, 13)
    return E


def vasque():
    """Coupe de l'allée : braises bombées à 1,05 m, feu à 1,11 m."""
    E, rng = Embers(9), np.random.default_rng(9)
    dome = lambda q: 1.076 - 0.062 * np.minimum(q, 1.05) ** 2.0
    E.bed((0.415, 0.415), dome, 9)
    for i in range(270):
        big = i < 110
        q, a = rng.random() ** (0.5 if big else 0.62), rng.uniform(0, 6.283)
        size = rng.uniform(0.026, 0.050) if big else rng.uniform(0.009, 0.020)
        E.coal((math.cos(a) * 0.385 * q, math.sin(a) * 0.385 * q, float(dome(q)) + 0.008 + rng.uniform(0, 0.010)), size, 1.05 - q * 0.90, rng)
    return E


BEDS = {"foyer": foyer, "vasque": vasque}

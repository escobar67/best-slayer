"""Coiffure en grosses mèches peignées, d'après un splash art (2026-11-15, retour de Juan David sur la coiffure du
Fantassin : « n'es-tu pas capable de reproduire la même coiffure que le splash art ? »).

L'essai précédent plantait ~280 petites mèches au hasard, à la perpendiculaire du crâne : de près, un hérisson ; de dos,
des écailles. Une coupe dessinée (splash art, League of Legends) se lit autrement : une quarantaine de grosses mèches
qui partent d'un épi au sommet, se couchent sur le crâne en suivant un peignage (frange balayée sur le front, côtés
sur les oreilles, nuque vers le bas) et ne se décollent qu'au bout, en pointe. C'est ce que construit ce module :

  1. un support lisse : un ellipsoïde ajusté sur le crâne (le cuir chevelu de la tête), sans oreilles ni bosses ;
  2. un champ de peignage : s'éloigner de l'épi, balayage de la frange, gravité qui grandit vers le bas ;
  3. des groupes de mèches réglés à la main (`hair.groups` du JSON du héros : frange, couronne, côtés, nuque, épis),
     chacun avec ses racines (azimut, élévation), sa longueur, sa largeur, sa hauteur au-dessus du crâne, l'endroit où la
     mèche quitte la tête, la gravité et le décollement de la pointe ;
  4. pour chaque mèche, un ruban épais à section en croissant (bombé vers l'extérieur), plus large au premier tiers,
     effilé en pointe, légèrement vrillé ; ses normales mêlent celles du ruban et celles du volume (la chevelure se lit
     comme une masse, les mèches comme des reliefs) ;
  5. une texture de mèches : racine sombre, reflet en bande, pointe plus claire, bords assombris (chaque mèche se
     détache de sa voisine), stries fines.

Repère : celui du héros (glTF) : X vers sa gauche, Y vers le haut, Z vers l'avant. Azimut 0 = face, +90 = sa gauche,
±180 = nuque ; élévation 0 = hauteur du centre du crâne.
Aperçu sans le jeu : tools/blender/preview_hair.py (rendu gl_preview.py). Construction : build_hero_head.py (`hair.style` = "locks").
"""
import cv2
import numpy as np
from scipy.spatial import cKDTree

UP = np.array([0.0, 1.0, 0.0])
## Variantes de mèche côte à côte dans la texture (stries différentes) ; une mèche couvre une variante en largeur.
VARIANTS = 4


def smoothstep(lo, hi, x):
    t = np.clip((np.asarray(x, float) - lo) / (hi - lo + 1e-12), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _unit(v):
    return v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-12)


def direction(azim_deg, elev_deg):
    a, e = np.radians(azim_deg), np.radians(elev_deg)
    return np.stack([np.sin(a) * np.cos(e), np.sin(e), np.cos(a) * np.cos(e)], -1)


class Skull:
    """Support lisse de la coiffure : ellipsoïde (axes du héros) ajusté sur le cuir chevelu."""

    def __init__(self, pos, nrm, center, hairline_elev):
        d = pos - center
        u = _unit(d)
        azim = np.degrees(np.arctan2(u[:, 0], u[:, 2]))
        elev = np.degrees(np.arcsin(np.clip(u[:, 1], -1, 1)))
        hairline = np.interp(np.abs(azim), [0, 40, 75, 110, 180], hairline_elev)
        # cuir chevelu : au-dessus de la naissance des cheveux ; pas les oreilles (flancs bas)
        scalp = (elev > hairline) & ~((np.abs(np.abs(azim) - 90) < 35) & (elev < 15))
        p = pos[scalp]
        a = np.stack([p[:, 0] ** 2, p[:, 1] ** 2, p[:, 2] ** 2, p[:, 0], p[:, 1], p[:, 2]], 1)
        coef, *_ = np.linalg.lstsq(a, np.ones(len(p)), rcond=None)
        A, B, C, D, E, F = coef
        self.center = np.array([-D / (2 * A), -E / (2 * B), -F / (2 * C)])
        k = 1 + D * D / (4 * A) + E * E / (4 * B) + F * F / (4 * C)
        self.radii = np.sqrt(k / np.array([A, B, C]))
        # écart du crâne réel à l'ellipsoïde (bosses) : la coiffure passe toujours au-dessus
        self.tree = cKDTree(pos)
        self.pos, self.nrm = pos, nrm
        rel = pos[scalp] - self.center
        self.bump = float(np.percentile(np.linalg.norm(rel, axis=1) - self.radius(_unit(rel)), 97))

    def set_volume(self, table):
        """Épaisseur de la chevelure selon l'élévation : [[élévation, épaisseur (m)], …] (croissant)."""
        table = np.array(table, float)
        self._vol_e, self._vol_h = table[:, 0], table[:, 1]

    def volume(self, p):
        """Épaisseur de la chevelure au-dessus du crâne, à l'endroit de p : un seul volume continu pour toutes les mèches
        (sinon chaque groupe flotte à sa hauteur et la couche du dessus se lit comme un chignon)."""
        u = _unit(p - self.center)
        elev = np.degrees(np.arcsin(np.clip(u[..., 1], -1, 1)))
        return np.interp(elev, self._vol_e, self._vol_h)

    def radius(self, u):
        """Rayon de l'ellipsoïde dans la direction unitaire u (N, 3)."""
        return 1.0 / np.sqrt(((u / self.radii) ** 2).sum(-1))

    def normal(self, p):
        return _unit((p - self.center) / self.radii ** 2)

    def at(self, azim_deg, elev_deg, height=0.0):
        u = direction(azim_deg, elev_deg)
        return self.center + u * (self.radius(u) + height)[..., None]

    def height(self, p):
        """Hauteur d'un point au-dessus de l'ellipsoïde (le long du rayon)."""
        rel = p - self.center
        r = np.linalg.norm(rel, axis=-1)
        return r - self.radius(rel / r[..., None])

    def lift_to(self, p, height):
        rel = p - self.center
        u = rel / np.linalg.norm(rel)
        return self.center + u * (self.radius(u) + height)

    def clear(self, p, clearance):
        """Repousse p hors de la tête réelle (oreilles, front) d'au moins `clearance`."""
        d, i = self.tree.query(p)
        depth = (p - self.pos[i]) @ self.nrm[i]
        if depth < clearance:
            p = p + self.nrm[i] * (clearance - depth)
        return p


class Comb:
    """Peignage : s'éloigner de l'épi du sommet, balayage de la frange vers un côté, gravité plus forte vers le bas."""

    def __init__(self, skull, hc):
        self.skull = skull
        self.whorl = skull.at(*hc.get("whorl", [180.0, 70.0]))
        self.sweep = np.array(hc.get("sweep", [-1.0, 0.0, 0.0]), float)     # −X : vers la droite du héros
        self.sweep_front = hc.get("sweep_front", 0.6)

    def at(self, p, gravity, flow=None, comb=1.0):
        """Direction de peignage en p (dans le plan du crâne) et normale du crâne. `flow` : direction propre au groupe
        (repère du héros ; x retourné du côté droit si le groupe s'écarte du milieu), mêlée au peignage par `comb`."""
        n = self.skull.normal(p)
        away = p - self.whorl
        rel = _unit(p - self.skull.center)
        front = smoothstep(0.1, 0.8, rel[2]) * smoothstep(-0.5, 0.2, rel[1])
        want = (_unit(away) + self.sweep * self.sweep_front * front) * comb - UP * gravity
        if flow is not None:
            want = want + flow
        want = want - n * (want @ n)
        return _unit(want), n


def _rot(v, axis, angle):
    axis = _unit(axis)
    return v * np.cos(angle) + np.cross(axis, v) * np.sin(angle) + axis * (axis @ v) * (1 - np.cos(angle))


def grow(skull, comb, root_azim, root_elev, g, rng):
    """Une mèche : (points (K, 3), normales du volume (K, 3), axes de section (K, 3), largeurs (K,), épaisseurs (K,))."""
    steps = g.get("segments", 14)
    length = rng.uniform(*g["length"])
    width = rng.uniform(*g["width"])
    offset = g.get("height", 0.0) + g.get("_stack", 0.0)   # au-dessus du volume commun
    leave = g.get("leave", [0.55, 0.95])          # la mèche quitte la tête entre ces fractions de sa longueur
    gravity = g.get("gravity", 0.0)
    lift = g.get("lift", 0.3) * rng.uniform(0.7, 1.3)
    curl_up = g.get("curl_up", 0.0)
    turn = np.radians(rng.normal(0, g.get("messiness_deg", 10)) + g.get("turn_deg", 0.0))
    rise = g.get("rise", 0.0)                     # départ décollé (volume, épis)
    embed = g.get("embed", 0.35)                  # la racine sort de sous la masse (pas de bord franc)
    p0 = skull.at(root_azim, root_elev)
    p = skull.lift_to(p0, (skull.volume(p0) + offset) * embed + skull.bump * 0.5)
    flow = None
    if "flow" in g:
        flow = np.array(g["flow"], float)
        if g.get("spread", 0.0):                  # s'écarte du milieu du crâne, des deux côtés
            flow = flow + np.array([np.sign(p[0] - skull.center[0]) * g["spread"], 0.0, 0.0])
    weight = g.get("comb", 1.0)
    t_dir, n = comb.at(p, gravity * 0.3, flow, weight)
    t_dir = _rot(t_dir, n, turn)
    t_dir = _unit(t_dir + n * rise)
    pts, nrms, wid, thick = [p.copy()], [n.copy()], [], []
    step = length / steps
    for k in range(1, steps + 1):
        t = k / steps
        stick = 1.0 - smoothstep(leave[0], leave[1], t)
        c, n = comb.at(p, gravity * (0.3 + 0.7 * t), flow, weight)
        c = _rot(c, n, turn * (1 - t))
        free = _unit(t_dir - UP * gravity * t)
        target = _unit(c * stick + free * (1 - stick) + n * lift * smoothstep(leave[0], 1.0, t) + UP * curl_up * smoothstep(0.5, 1.0, t))
        t_dir = _unit(t_dir + (target - t_dir) * g.get("follow", 0.6))
        p = p + t_dir * step
        # collée au volume tant qu'elle n'a pas quitté la tête, jamais dedans
        h = skull.height(p)
        height = skull.volume(p) + offset
        h_t = height * (embed + (1 - embed) * smoothstep(0.0, g.get("emerge", 0.2), t))
        floor_h = h_t * (0.6 + 0.4 * stick) + skull.bump * 0.5
        if h < floor_h:
            p = skull.lift_to(p, floor_h)
        elif stick > 0:
            p = skull.lift_to(p, h + (h_t + skull.bump * 0.5 - h) * stick * 0.8)
        p = skull.clear(p, g.get("clearance", 0.006))
        pts.append(p.copy())
        nrms.append(skull.normal(p))
    pts = np.array(pts)
    nrms = np.array(nrms)
    t = np.linspace(0, 1, len(pts))
    root_w = g.get("root_width", 0.85)
    wid = width * (root_w + (1 - root_w) * smoothstep(0, g.get("widest", 0.12), t)) * (1 - t) ** g.get("taper", 1.1) + 0.0004
    thick = g.get("thickness", 0.006) * (1 - t) ** 0.8 + 0.0006
    # axe de la largeur : perpendiculaire à la mèche, dans le plan du volume ; vrille vers la pointe
    tan = _unit(np.gradient(pts, axis=0))
    side = _unit(np.cross(tan, nrms))
    twist = np.radians(rng.normal(0, g.get("twist_deg", 15))) * t ** 1.5
    side = np.array([_rot(s, tt, a) for s, tt, a in zip(side, tan, twist)])
    return pts, nrms, side, wid, thick


def lock_mesh(locks, across=6, bulge=0.22, shell_normal=0.55, rng=None):
    """Rubans épais à section en croissant (dessus bombé, dessous creux). UV : u en travers (décalé par mèche pour varier
    les stries), v le long (0 racine, 1 pointe)."""
    pos, nrm, uv, tris = [], [], [], []
    a = np.linspace(-1, 1, across)
    for li, (pts, ns, side, wid, thick) in enumerate(locks):
        k = len(pts)
        variant = int(rng.integers(0, VARIANTS)) if rng is not None else 0
        u0, su = variant / VARIANTS, 1.0 / VARIANTS
        base = len(pos)
        ring = 2 * across
        for i in range(k):
            out_arc = side[i] * (a * wid[i] * 0.5)[:, None] + ns[i] * (bulge * (1 - a * a) * wid[i])[:, None]
            outer = pts[i] + out_arc
            inner = pts[i] + out_arc - ns[i] * (thick[i] * (1 - 0.6 * a * a))[:, None]
            for j in range(across):
                pos.append(outer[j])
                cross = _unit(side[i] * a[j] * 0.9 + ns[i] * (1 - 0.5 * abs(a[j])))
                nrm.append(_unit(cross * (1 - shell_normal) + ns[i] * shell_normal))
                uv.append((u0 + (a[j] + 1) * 0.5 * su, i / (k - 1)))
            for j in range(across - 1, -1, -1):
                pos.append(inner[j])
                nrm.append(_unit(-ns[i] * 0.7 + side[i] * a[j] * 0.3))
                uv.append((u0 + (a[j] + 1) * 0.5 * su, i / (k - 1)))
        for i in range(k - 1):
            for j in range(ring):
                a0 = base + i * ring + j
                a1 = base + i * ring + (j + 1) % ring
                b0, b1 = a0 + ring, a1 + ring
                tris.append((a0, b0, a1))
                tris.append((a1, b0, b1))
    return np.array(pos), np.array(nrm), np.array(uv), np.array(tris, np.int64)


def build(hc, head_pos, head_nrm, head_tris, rng):
    """Coiffure complète : (positions, normales, UV, triangles) et la liste des mèches."""
    center = np.array(hc["center"], float)
    skull = Skull(head_pos, head_nrm, center, hc["hairline_elev"])
    skull.set_volume(hc["volume"])
    comb = Comb(skull, hc)
    locks = []
    for g in hc["groups"]:
        count = g["count"]
        a0, a1 = g["azimuth"]
        e0, e1 = g["elevation"]
        order = rng.permutation(count)            # rang d'empilement : chaque mèche un peu au-dessus de la précédente
        for i in range(count):
            g["_stack"] = float(order[i]) * hc.get("stack_step", 0.0012)
            f = (i + 0.5) / count
            azim = a0 + (a1 - a0) * f + rng.uniform(-1, 1) * g.get("azimuth_jitter", 0.35) * (a1 - a0) / count
            elev = rng.uniform(e0, e1)
            locks.append(grow(skull, comb, azim, elev, g, rng))
    mesh = lock_mesh(locks, across=hc.get("across", 6), bulge=hc.get("bulge", 0.22),
                     shell_normal=hc.get("shell_normal", 0.55), rng=rng)
    cap = scalp_cap(hc, skull, head_pos, head_nrm, head_tris)
    return merge(mesh, cap), locks, skull


def scalp_cap(hc, skull, pos, nrm, tris):
    """Sous-couche sombre : le cuir chevelu décollé (rien de la peau ne se voit entre les mèches). UV dans la bande
    sombre de la texture (v proche de la racine)."""
    d = pos - skull.center
    u = _unit(d)
    azim = np.degrees(np.arctan2(u[:, 0], u[:, 2]))
    elev = np.degrees(np.arcsin(np.clip(u[:, 1], -1, 1)))
    hairline = np.interp(np.abs(azim), [0, 40, 75, 110, 180], hc["hairline_elev"]) + hc.get("cap_inset_deg", 3)
    inside = elev > hairline
    sel = inside[tris].all(1)
    used = np.unique(tris[sel])
    remap = np.full(len(pos), -1, np.int64)
    remap[used] = np.arange(len(used))
    edge = smoothstep(0, hc.get("cap_edge_deg", 8), elev[used] - hairline[used])
    # la sous-couche suit le volume (les creux entre les mèches restent peu profonds)
    depth = np.maximum(hc.get("cap_offset", 0.006), skull.volume(pos[used]) * hc.get("cap_ratio", 0.6))
    cap_pos = pos[used] + nrm[used] * (depth * edge)[:, None]
    cap_uv = np.stack([(azim[used] / 360.0 + 0.5) * 6, np.full(len(used), 0.04)], 1)
    return cap_pos, nrm[used], cap_uv, remap[tris[sel]]


def merge(a, b):
    return (np.vstack([a[0], b[0]]), np.vstack([a[1], b[1]]), np.vstack([a[2], b[2]]),
            np.vstack([a[3], b[3] + len(a[0])]))


def texture(hc, size=(512, 1024)):
    """Texture BGR des mèches : VARIANTS bandes verticales, une par variante de mèche. En travers (u) : bords assombris
    et quelques sillons sombres et droits (les mèches dans la mèche) ; le long (v) : racine sombre, reflet en bande,
    pointe un peu plus claire. Ligne 0 de l'image = pointe (v = 1), dernière ligne = racine (v = 0) : convention des
    UV du GLB (v retourné à l'écriture)."""
    w, h = size
    v = np.linspace(1, 0, h)[:, None, None]
    pal = {k: np.array(hc[k], float)[::-1] for k in ["color_root", "color_mid", "color_light", "color_tip"]}
    col = np.where(v < 0.35, pal["color_root"] + (pal["color_mid"] - pal["color_root"]) * (v / 0.35),
                   pal["color_mid"] + (pal["color_tip"] - pal["color_mid"]) * ((v - 0.35) / 0.65))
    col = np.broadcast_to(col, (h, w, 3)).copy()
    rng = np.random.default_rng(11)
    vw = w // VARIANTS
    for k in range(VARIANTS):
        x = np.linspace(-1, 1, vw)[None, :, None]
        grooves = np.zeros((h, vw, 1))
        for _ in range(rng.integers(4, 7)):
            x0 = rng.uniform(-0.75, 0.75)
            wiggle = 0.03 * np.sin(v * rng.uniform(2, 5) + rng.uniform(0, 6))
            grooves += rng.uniform(0.5, 1.0) * np.exp(-((x - x0 - wiggle) / rng.uniform(0.025, 0.05)) ** 2)
        grooves = np.clip(grooves, 0, 1)
        fine = cv2.GaussianBlur(rng.normal(0, 1, (h, vw)).astype(np.float32), (0, 0), sigmaX=1.2, sigmaY=220)
        fine = (fine / (fine.std() + 1e-6))[..., None] * hc.get("streaks", 0.04)
        at = hc.get("shine_at", 0.42) + (k - (VARIANTS - 1) / 2) * 0.03
        band = np.exp(-((v - at) / hc.get("shine_width", 0.12)) ** 2) * np.exp(-(x / 0.8) ** 2)
        part = col[:, k * vw:(k + 1) * vw]
        part = part + (pal["color_light"] - part) * band * (1 - 0.7 * grooves) * hc.get("shine", 0.7)
        edge = 1 - hc.get("edge_dark", 0.3) * smoothstep(0.6, 1.0, np.abs(x))
        col[:, k * vw:(k + 1) * vw] = part * (1 + fine) * edge * (1 - hc.get("groove_dark", 0.35) * grooves)
    return np.clip(col, 0, 255).astype(np.uint8)

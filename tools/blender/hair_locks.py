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
    if not pos:
        return np.zeros((0, 3)), np.zeros((0, 3)), np.zeros((0, 2)), np.zeros((0, 3), np.int64)
    return np.array(pos), np.array(nrm), np.array(uv), np.array(tris, np.int64)


def build(hc, head_pos, head_nrm, head_tris, rng, with_cap=True):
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
    if not with_cap:
        return mesh, locks, skull
    cap = scalp_cap(hc, skull, head_pos, head_nrm, head_tris)
    return merge(mesh, cap), locks, skull


def scalp_cap(hc, skull, pos, nrm, tris, uv=None):
    """Sous-couche sombre : le cuir chevelu décollé (rien de la peau ne se voit entre les mèches). UV dans la bande
    sombre de la texture (v proche de la racine). Naissance des cheveux mesurée depuis le centre de l'ellipsoïde, ou
    depuis `center` du JSON si `cap_from_center` (comme la peinture du cuir chevelu : bords confondus)."""
    origin = np.array(hc["center"], float) if hc.get("cap_from_center") else skull.center
    d = pos - origin
    u = _unit(d)
    azim = np.degrees(np.arctan2(u[:, 0], u[:, 2]))
    elev = np.degrees(np.arcsin(np.clip(u[:, 1], -1, 1)))
    hairline = np.interp(np.abs(azim), [0, 40, 75, 110, 180], hc["hairline_elev"]) + hc.get("cap_inset_deg", 3)
    inside = (elev > hairline) & (skull.height(pos) < hc.get("cap_max_height", 1.0))   # pas les oreilles
    sel = inside[tris].any(1) if hc.get("cap_edge_any", False) else inside[tris].all(1)
    used = np.unique(tris[sel])
    remap = np.full(len(pos), -1, np.int64)
    remap[used] = np.arange(len(used))
    pos, nrm, tris = pos[used], nrm[used], remap[tris[sel]]
    uv = uv[used] if uv is not None else np.zeros((len(pos), 2))
    for _ in range(hc.get("cap_subdiv", 0)):      # silhouette lisse (le maillage de la tête est grossier là-haut)
        pos, nrm, uv, tris = _subdivide(pos, nrm, uv, tris)
    u = _unit(pos - origin)
    azim = np.degrees(np.arctan2(u[:, 0], u[:, 2]))
    elev = np.degrees(np.arcsin(np.clip(u[:, 1], -1, 1)))
    hairline = np.interp(np.abs(azim), [0, 40, 75, 110, 180], hc["hairline_elev"]) + hc.get("cap_inset_deg", 3)
    edge = smoothstep(0, hc.get("cap_edge_deg", 8), elev - hairline)
    # la sous-couche suit le volume (les creux entre les mèches restent peu profonds)
    depth = np.maximum(hc.get("cap_offset", 0.006), skull.volume(pos) * hc.get("cap_ratio", 0.6))
    if hc.get("cap_bumps", 0.0):                   # touffes : la silhouette ondule un peu (pas une coque lisse)
        depth = depth * (1 + hc["cap_bumps"] * np.tanh(streaks(azim, elev, *hc.get("cap_bump_cells", [9.0, 14.0]), seed=8)))
    cap_pos = pos + nrm * (depth * edge)[:, None]
    if hc.get("cap_uv") == "head":
        # coupe courte peinte : la calotte reprend les UV de la tête et sa texture (touffes peintes par paint_tufts)
        return cap_pos, nrm, uv, tris
    used = np.arange(len(pos))
    if hc.get("cap_uv") == "combed_back":
        # coupe courte peignée en arrière : les stries de la texture suivent les méridiens qui vont du front à la
        # nuque en passant par le sommet (pôles devant et derrière) ; v reste au milieu de la mèche (teinte égale)
        rel = _unit(cap_pos - skull.center)
        axis = _unit(np.array(hc.get("cap_axis", [0.0, 0.7, 1.0]), float))   # pôle avant (front, vers le haut)
        side = _unit(np.cross([0.0, 1.0, 0.0], axis))
        up = np.cross(axis, side)
        around = np.arctan2(rel @ side, rel @ up)
        along = np.arccos(np.clip(rel @ axis, -1, 1)) / np.pi
        lo, hi = hc.get("cap_v", [0.48, 0.56])
        cap_uv = np.stack([around / (2 * np.pi) * hc.get("cap_repeat", 10), lo + (hi - lo) * along], 1)
        # couture de u (around = ±π) sous le crâne, pôle arrière sous la nuque : hors de la calotte
    else:
        cap_uv = np.stack([(azim / 360.0 + 0.5) * 6, np.full(len(pos), 0.04)], 1)
    return cap_pos, nrm, cap_uv, tris


def _subdivide(pos, nrm, uv, tris):
    """Découpe chaque triangle en quatre (milieux des arêtes ; normales et UV interpolées)."""
    edges = np.sort(np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]]), 1)
    uniq, inv = np.unique(edges, axis=0, return_inverse=True)
    inv = inv.reshape(-1)
    mid = len(pos) + inv.reshape(3, -1).T                  # milieux des arêtes 01, 12, 20 de chaque triangle
    pos = np.vstack([pos, (pos[uniq[:, 0]] + pos[uniq[:, 1]]) / 2])
    nrm = np.vstack([nrm, _unit(nrm[uniq[:, 0]] + nrm[uniq[:, 1]])])
    uv = np.vstack([uv, (uv[uniq[:, 0]] + uv[uniq[:, 1]]) / 2])
    a, b, c = tris.T
    m01, m12, m20 = mid.T
    tris = np.concatenate([np.stack([a, m01, m20], 1), np.stack([m01, b, m12], 1),
                           np.stack([m20, m12, c], 1), np.stack([m01, m12, m20], 1)])
    return pos, nrm, uv, tris


def merge(a, b):
    return (np.vstack([a[0], b[0]]), np.vstack([a[1], b[1]]), np.vstack([a[2], b[2]]),
            np.vstack([a[3], b[3] + len(a[0])]))


def streaks(azim_deg, elev_deg, across=2.5, along=18.0, seed=3):
    """Bruit étiré le long des méridiens (cheveux courts peints sur le cuir chevelu, peignés vers l'arrière) : une
    cellule fait `across` degrés d'azimut sur `along` degrés d'élévation. Deux octaves, valeurs centrées réduites."""
    rng = np.random.default_rng(seed)
    out = np.zeros(len(azim_deg))
    for octave, amp in [(1.0, 1.0), (0.45, 0.6)]:
        ca, ce = across * octave, along * octave
        na, ne = int(np.ceil(360 / ca)), int(np.ceil(200 / ce)) + 1
        grid = rng.normal(0, 1, (na + 1, ne + 1))
        grid[-1] = grid[0]
        a = (np.asarray(azim_deg) + 180.0) / ca
        e = np.clip((np.asarray(elev_deg) + 100.0) / ce, 0, ne - 1e-6)
        i, j = np.floor(a).astype(int) % na, np.floor(e).astype(int)
        fa, fe = a - np.floor(a), e - j
        fa, fe = fa * fa * (3 - 2 * fa), fe * fe * (3 - 2 * fe)
        top = grid[i, j] * (1 - fa) + grid[i + 1, j] * fa
        bot = grid[i, j + 1] * (1 - fa) + grid[i + 1, j + 1] * fa
        out += amp * (top * (1 - fe) + bot * fe)
    return out / (out.std() + 1e-6)


def layers(hc, head_pos, head_nrm, head_tris, rng, head_uv=None):
    """Maillages de la coiffure avec leur texture : [(nom du matériau, (pos, nrm, uv, tris), image BGR ou None)].
    Une seule couche (mèches + calotte) d'ordinaire ; coupe courte peinte (`cap_uv` = "head") : la calotte est une
    couche à part qui prend la texture de la tête (image None)."""
    painted = hc.get("cap_uv") == "head"
    mesh, locks, skull = build(hc, head_pos, head_nrm, head_tris, rng, with_cap=not painted)
    out = [("Cheveux", mesh, texture(hc))] if len(mesh[3]) else []
    if painted:
        out.append(("Tete", scalp_cap(hc, skull, head_pos, head_nrm, head_tris, head_uv), None))
    return out, locks, skull


def paint_tufts(hc, skull, p, n, seed=5):
    """Couleurs BGR de cheveux courts en touffes peintes sur le cuir chevelu, aux points p (normales n) : des touffes
    effilées semées sur le crâne (une tous les `spacing` m), chacune couchée dans le sens du peignage (s'éloigner de
    l'épi, gravité plus forte vers le bas), racine sombre, milieu clair, stries fines ; les touffes proches de l'épi
    recouvrent les suivantes (comme des cheveux peignés)."""
    tc = hc["tufts"]
    rng = np.random.default_rng(seed)
    pal = {k: np.array(hc[k], np.float32)[::-1] for k in ["color_root", "color_mid", "color_light", "color_tip"]}
    whorl = skull.at(*hc.get("whorl", [180.0, 70.0]))
    # semis : un point au hasard par case d'une grille de pas `spacing` (bruit bleu grossier)
    order = rng.permutation(len(p))
    cell = np.floor(p[order] / tc.get("spacing", 0.011)).astype(np.int64)
    _, first = np.unique(cell, axis=0, return_index=True)
    pick = order[first]
    c, cn = p[pick], _unit(n[pick])
    rel = _unit(c - skull.center)
    elev = np.degrees(np.arcsin(np.clip(rel[:, 1], -1, 1)))
    g = np.interp(elev, *np.array(tc.get("gravity", [[-40, 0.9], [10, 0.6], [40, 0.2], [70, 0.0]]), float).T)
    want = _unit(c - whorl) - UP * g[:, None]
    f = _unit(want - cn * (want * cn).sum(1, keepdims=True))
    tilt = np.radians(rng.normal(0, tc.get("tilt_deg", 10), len(c)))
    f = _unit(f * np.cos(tilt)[:, None] + np.cross(cn, f) * np.sin(tilt)[:, None])
    side = np.cross(cn, f)
    m = len(c)
    L = rng.uniform(*tc.get("length", [0.026, 0.034]), m).astype(np.float32)
    W = rng.uniform(*tc.get("width", [0.014, 0.019]), m).astype(np.float32)
    bright = rng.uniform(0.9, 1.08, m).astype(np.float32)
    phase, freq = rng.uniform(0, 6.3, m), rng.uniform(7, 11, m)
    key = np.linalg.norm(c - whorl, axis=1)             # loin de l'épi d'abord : les touffes d'amont recouvrent
    k = tc.get("neighbours", 24)
    dist, idx = cKDTree(c).query(p, k=k, distance_upper_bound=float(L.max() + W.max()))
    valid = np.isfinite(dist)
    idx = np.where(valid, idx, 0)
    srt = np.argsort(-np.where(valid, key[idx], -1.0), axis=1)          # absents (clé −1) en dernier, alpha nul
    idx, valid = np.take_along_axis(idx, srt, 1), np.take_along_axis(valid, srt, 1)
    base = pal["color_root"] + (pal["color_mid"] - pal["color_root"]) * tc.get("gap", 0.35)
    col = np.broadcast_to(base, p.shape).astype(np.float32).copy()
    soft = tc.get("soft", 0.0006)
    for j in range(k):
        t_i = idx[:, j]
        d = p - c[t_i]
        a = (d * f[t_i]).sum(1) / L[t_i]
        half = 0.5 * W[t_i] * (0.75 + 0.25 * smoothstep(0.0, 0.3, a)) * np.clip(1 - a, 0, 1) ** 0.6 + 1e-5
        sx = (d * side[t_i]).sum(1) / half
        alpha = np.clip((1 - np.abs(sx)) * half / soft, 0, 1) * (a > 0) * (a < 1) * smoothstep(0.0, 0.06, a) * valid[:, j]
        t = np.clip(a, 0, 1)[:, None]
        tone = pal["color_mid"] + (pal["color_light"] - pal["color_mid"]) * smoothstep(0.25, 0.7, t) * 0.8
        tone = tone + (pal["color_tip"] - tone) * smoothstep(0.8, 1.0, t)
        tone = tone * (0.72 + 0.28 * smoothstep(0.0, 0.35, t))          # racine dans l'ombre de la touffe d'amont
        strands = 0.5 + 0.5 * np.sin(sx * freq[t_i] + phase[t_i] + 2 * t[:, 0])
        tone = tone * (1 - tc.get("strands", 0.12) * strands[:, None])
        tone = tone * (1 - tc.get("edge_dark", 0.3) * smoothstep(0.55, 1.0, np.abs(sx))[:, None]) * bright[t_i, None]
        col += (tone - col) * alpha[:, None]
    return col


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

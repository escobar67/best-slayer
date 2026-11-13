"""Croix de lames du dos du Fantassin, reconstruite d'après la vue de dos de la planche de référence.

Chaque pièce (lame, manche, boucle) est un contour relevé en pixels de la planche, épaissi en prisme biseauté.
Les UV sont les coordonnées de la planche : la texture est la peinture d'origine.
"""
import cv2
import numpy as np
from mathutils import Vector
from mathutils.geometry import tessellate_polygon
from scipy.interpolate import splev, splprep


def spline(points, step=2.5):
    """Courbe lisse passant par les points (pixels), échantillonnée tous les `step` pixels environ."""
    pts = np.asarray(points, dtype=np.float64)
    if len(pts) < 3:
        length = np.linalg.norm(pts[-1] - pts[0])
        t = np.linspace(0, 1, max(int(length / step), 2))
        return pts[0] + (pts[-1] - pts[0]) * t[:, None]
    tck, _ = splprep([pts[:, 0], pts[:, 1]], s=0, k=min(3, len(pts) - 1))
    length = np.linalg.norm(np.diff(pts, axis=0), axis=1).sum()
    x, y = splev(np.linspace(0, 1, max(int(length / step), 4)), tck)
    return np.stack([x, y], axis=1)


def blade_outline(spec):
    """Contour fermé d'une lame : bord extérieur, talon, puis tranchant jusqu'à la pointe."""
    outer, heel, edge = spline(spec["outer"]), spline(spec["heel"]), spline(spec["edge"])
    return np.concatenate([outer, heel[1:], edge[:-1]])


def mirror_outline(outline, axis_x, shift):
    out = outline.copy()
    out[:, 0] = 2 * axis_x - out[:, 0] + shift[0]
    out[:, 1] += shift[1]
    return out[::-1]


def bar(a, b, half_width):
    """Rectangle (manche) de a à b."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    direction = (b - a) / np.linalg.norm(b - a)
    normal = np.array([-direction[1], direction[0]]) * half_width
    return densify(np.array([a + normal, b + normal, b - normal, a - normal]))


def densify(polygon, step=4.0):
    out = []
    for i in range(len(polygon)):
        a, b = polygon[i], polygon[(i + 1) % len(polygon)]
        count = max(int(np.linalg.norm(b - a) / step), 1)
        out.extend(a + (b - a) * t for t in np.linspace(0, 1, count, endpoint=False))
    return np.array(out)


def union_outline(polygons, scale=8):
    """Contour de l'union de plusieurs polygones (par rastérisation fine)."""
    all_points = np.concatenate(polygons)
    lo = all_points.min(0) - 4
    size = np.ceil((all_points.max(0) + 4 - lo) * scale).astype(int)
    mask = np.zeros((size[1], size[0]), np.uint8)
    for polygon in polygons:
        cv2.fillPoly(mask, [np.round((polygon - lo) * scale).astype(np.int32)], 255)
    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    contour = max(contours, key=cv2.contourArea)
    contour = cv2.approxPolyDP(contour, 0.6, True)[:, 0, :].astype(np.float64)
    return densify(contour / scale + lo, 3.0)


def inset(outline, bevel, scale=6):
    """Contour intérieur : chaque sommet rentre le long de sa bissectrice, de `bevel` pixels au plus et moins là
    où la pièce est étroite (pointe d'une lame)."""
    lo = outline.min(0) - 3
    size = np.ceil((outline.max(0) + 3 - lo) * scale).astype(int)
    mask = np.zeros((size[1], size[0]), np.uint8)
    cv2.fillPoly(mask, [np.round((outline - lo) * scale).astype(np.int32)], 255)
    distance = cv2.distanceTransform(mask, cv2.DIST_L2, 5) / scale
    n = len(outline)
    prev_edge = outline - np.roll(outline, 1, axis=0)
    next_edge = np.roll(outline, -1, axis=0) - outline
    area = 0.5 * np.sum(outline[:, 0] * np.roll(outline[:, 1], -1) - np.roll(outline[:, 0], -1) * outline[:, 1])
    sign = 1.0 if area > 0 else -1.0

    def inward(edge):
        normal = np.stack([-edge[:, 1], edge[:, 0]], axis=1) * sign
        return normal / (np.linalg.norm(normal, axis=1, keepdims=True) + 1e-9)

    bisector = inward(prev_edge) + inward(next_edge)
    bisector /= np.linalg.norm(bisector, axis=1, keepdims=True) + 1e-9
    depth = np.zeros(n)
    for k in range(n):
        reach = 0.4
        for t in np.arange(0.5, bevel + 0.01, 0.25):
            q = np.round((outline[k] + bisector[k] * t - lo) * scale).astype(int)
            if not (0 <= q[0] < size[0] and 0 <= q[1] < size[1]) or distance[q[1], q[0]] < 0.8 * t:
                break
            reach = t
        depth[k] = min(bevel, 0.75 * reach)
    kernel = np.ones(5) / 5
    depth = np.minimum(depth, np.convolve(np.concatenate([depth[-2:], depth, depth[:2]]), kernel, "valid"))
    return outline + bisector * depth[:, None]


def prism(outline, bevel, uv_points=None):
    """Triangles (pixels de la planche + profondeur relative −1..1) d'un prisme biseauté : (T, 3, 3) et UV (T, 3, 2).
    `uv_points` : coordonnées de planche à utiliser pour les UV (même forme que `outline`), sinon le contour."""
    inner = inset(outline, bevel)
    uv_outer = outline if uv_points is None else uv_points
    uv_inner = uv_outer + (inner - outline) if uv_points is None else _transfer(outline, uv_points, inner)
    cap = tessellate_polygon([[Vector((p[0], p[1], 0.0)) for p in inner]])
    tris, uvs = [], []
    n = len(outline)
    for side in (1.0, -1.0):
        for a, b, c in cap:
            tris.append([[*inner[a], side], [*inner[b], side], [*inner[c], side]])
            uvs.append([uv_inner[a], uv_inner[b], uv_inner[c]])
        for k in range(n):
            j = (k + 1) % n
            tris.append([[*outline[k], 0.0], [*outline[j], 0.0], [*inner[j], side]])
            uvs.append([uv_outer[k], uv_outer[j], uv_inner[j]])
            tris.append([[*outline[k], 0.0], [*inner[j], side], [*inner[k], side]])
            uvs.append([uv_outer[k], uv_inner[j], uv_inner[k]])
    return np.array(tris, dtype=np.float64), np.array(uvs, dtype=np.float64)


def _transfer(outline, uv_points, inner):
    """UV des sommets intérieurs quand les UV viennent d'une autre zone de la planche : même similitude locale."""
    # similitude (avec ou sans miroir) aux moindres carrés entre le contour et ses UV
    src = np.hstack([outline, np.ones((len(outline), 1))])
    solution, *_ = np.linalg.lstsq(src, uv_points, rcond=None)
    return np.hstack([inner, np.ones((len(inner), 1))]) @ solution


def build(spec, px_to_world, plane_y):
    """Construit la croix. `px_to_world(points)` : pixels de planche (N, 2) -> (x, z) monde. Renvoie positions
    (T, 3, 3) en repère Blender, normales (T, 3, 3), UV planche (T, 3, 2) et le nom de pièce de chaque triangle."""
    center = np.array(spec["center"])
    blades = {name: blade_outline(b) for name, b in spec["blades"].items()}
    m = spec["mirror"]
    blades[m["to"]] = mirror_outline(blades[m["from"]], m["axis_x"], m["shift"])
    mirrored_uv = blades[m["from"]][::-1]

    def collar(name):
        b = spec["blades"][name]
        return (np.array(b["heel"][-1]) + np.array(b["edge"][0])) / 2

    collars = {name: collar(name) for name in spec["blades"]}
    src_collar = collars[m["from"]]
    collars[m["to"]] = np.array([2 * m["axis_x"] - src_collar[0] + m["shift"][0], src_collar[1] + m["shift"][1]])
    half = spec["shaft_half_width"]
    thickness, bevel, layers = spec["thickness"], spec["bevel_px"], spec["layers"]
    scale_m = np.linalg.norm(px_to_world(np.array([[0.0, 0.0], [100.0, 0.0]]))[1] - px_to_world(np.array([[0.0, 0.0]]))[0]) / 100
    pieces = []      # (nom, contour, uv, épaisseur m, biseau px, couche m)
    for name, layer in (("haut_gauche", "barre_a"), ("bas_droit", "barre_a"), ("haut_droit", "barre_b")):
        pieces.append((name, blades[name], None, thickness["blade"], bevel["blade"], layers[layer]))
    pieces.append((m["to"], blades[m["to"]], mirrored_uv, thickness["blade"], bevel["blade"], layers["barre_b"]))
    overlap = 3.0   # le manche entre un peu dans le talon de la lame
    for name, a, b, layer in (("manche_haut_gauche", collars["haut_gauche"], center, "barre_a"),
                              ("manche_bas_droit", center, collars["bas_droit"], "barre_a"),
                              ("manche_haut_droit", collars["haut_droit"], center, "barre_b")):
        direction = (b - a) / np.linalg.norm(b - a)
        pieces.append((name, bar(a - direction * overlap, b + direction * overlap, half), None, thickness["shaft"],
                       bevel["shaft"], layers[layer]))
    # manche caché sous la cape : même peinture que le manche bas visible
    a, b = center, collars[m["to"]]
    direction = (b - a) / np.linalg.norm(b - a)
    hidden = bar(a - direction * overlap, b + direction * overlap, half)
    src_a, src_b = center, collars[m["from"]]
    src_dir = (src_b - src_a) / np.linalg.norm(src_b - src_a)
    along = (hidden - a) @ direction / np.linalg.norm(b - a) * np.linalg.norm(src_b - src_a)
    across = (hidden - a) @ np.array([-direction[1], direction[0]])
    hidden_uv = src_a + along[:, None] * src_dir - across[:, None] * np.array([-src_dir[1], src_dir[0]])
    pieces.append(("manche_bas_gauche", hidden, hidden_uv, thickness["shaft"], bevel["shaft"], layers["barre_b"]))
    k = spec["buckle"]
    diamond = np.array([[0, -1], [1, 0], [0, 1], [-1, 0]], float) * k["half_diagonal"] + center
    arms = [bar(center, center + (collars[name] - center) / np.linalg.norm(collars[name] - center) * k["arm_length"],
                k["arm_half_width"]) for name in ("haut_gauche", "haut_droit", "bas_droit")]
    pieces.append(("boucle", union_outline([densify(diamond)] + arms), None, thickness["buckle"], bevel["buckle"], layers["buckle"]))
    positions, uvs, names = [], [], []
    for name, outline, uv_points, thick, bevel_px, layer in pieces:
        tris, tri_uv = prism(outline, bevel_px, uv_points)
        xz = px_to_world(tris[..., :2].reshape(-1, 2)).reshape(-1, 3, 2)
        y = plane_y + layer + tris[..., 2] * thick / 2
        positions.append(np.stack([xz[..., 0], y, xz[..., 1]], axis=-1))
        uvs.append(tri_uv)
        names.extend([name] * len(tris))
    positions, uvs = np.concatenate(positions), np.concatenate(uvs)
    normal = np.cross(positions[:, 1] - positions[:, 0], positions[:, 2] - positions[:, 0])
    length = np.linalg.norm(normal, axis=1, keepdims=True)
    keep = length[:, 0] > 1e-12
    positions, uvs, normal = positions[keep], uvs[keep], normal[keep] / length[keep]
    names = [n for n, ok in zip(names, keep) if ok]
    # orientation : chaque face regarde du côté où elle se trouve par rapport au plan médian de sa pièce
    mid_y = {name: plane_y + layer for name, _, _, _, _, layer in pieces}
    side = np.sign(positions[..., 1].mean(1) - np.array([mid_y[n] for n in names]))
    flip = np.sign(normal[:, 1] + 1e-12) != np.where(side == 0, 1.0, side)
    positions[flip] = positions[flip][:, [0, 2, 1]]
    uvs[flip] = uvs[flip][:, [0, 2, 1]]
    normal[flip] *= -1
    return positions, np.repeat(normal[:, None, :], 3, axis=1), uvs, names, scale_m


def texture(image_bgr, figure, spec):
    """Texture de la croix : découpe de la planche agrandie ; le gris du fond est remplacé par la couleur voisine."""
    x0, y0, x1, y1 = spec["texture"]["crop"]
    scale, size = spec["texture"]["scale"], spec["texture"]["size"]
    crop = image_bgr[y0:y1, x0:x1]
    mask = cv2.erode(figure[y0:y1, x0:x1].astype(np.uint8), np.ones((3, 3), np.uint8))
    from scipy import ndimage
    _, nearest = ndimage.distance_transform_edt(mask == 0, return_indices=True)
    crop = crop[nearest[0], nearest[1]]
    big = cv2.resize(crop, None, fx=scale, fy=scale, interpolation=cv2.INTER_LANCZOS4)
    blurred = cv2.GaussianBlur(big, (0, 0), 2.0)
    big = cv2.addWeighted(big, 1.5, blurred, -0.5, 0)
    canvas = np.zeros((size, size, 3), np.uint8)
    canvas[:] = big[:1, :1].mean(axis=(0, 1))
    h, w = min(big.shape[0], size), min(big.shape[1], size)
    canvas[:h, :w] = big[:h, :w]
    canvas[h:, :w] = big[h - 1:h, :w]
    canvas[:, w:] = canvas[:, w - 1:w]
    return canvas


def to_uv(points_px, spec):
    """Pixels de planche -> UV glTF (origine en haut à gauche)."""
    x0, y0, _, _ = spec["texture"]["crop"]
    scale, size = spec["texture"]["scale"], spec["texture"]["size"]
    return (points_px - np.array([x0, y0])) * scale / size

"""Squelettes des 3 boss Tripo (2026-12-09, fil « Ajouter des squelettes aux 3 boss »).

Bruts envoyés par Juan David (non versionnés, gardés dans les fichiers du projet) : « Boss Arcanique.glb »,
« Boss Crapaud.glb », « Boss Rouages.glb ». Un seul maillage chacun, sans os ni animation, normalisé à 1 m de haut,
face avant vers -Y (Blender) = +Z (glTF/Godot), pivot au sol.

Rôles en jeu (bosses.json) : arcanique = l'Astrarique, crapaud = la Mère-Crachat, rouages = le Grand Recycleur.
Chaque squelette suit les attaques du boss (GDD boss-scriptes.md) : voir `BOSSES[...]["bones"]`, une ligne par os
avec l'attaque qui s'en sert.

Ce que fait le script :
  1. Taille : le brut (1 m) passe à la hauteur du GLB actuel du boss (`height`), pour garder `bosses.json > scale`.
  2. Squelette : os déclarés en coordonnées du brut (×height), parent par parent.
  3. Poids : distance de chaque sommet au segment de chaque os, divisée par le rayon de l'os, puissance 6, 3 os au
     plus, poids < 5 % supprimés. Puis par île (pièce détachée du maillage) : une île à >= 60 % sur un os devient
     rigide sur cet os (métal, plaques, lunes). Règles spéciales par boss (`special`) : mâchoire du Crapaud.
  4. Matériau : transmission/volume Tripo coupés (le jeu est opaque) ; textures ramenées à 2048 px en JPEG (brut :
     4K, carte rugosité/métal en PNG de 13 à 22 Mo).
  5. Export GLB (os + peau, aucun clip : les clips se font ensuite).

Usage (bpy 5.3 en pip) :
  python3 tools/blender/rig_boss_tripo.py -- <boss> <brut.glb> <sortie.glb>
  <boss> = arcanique | crapaud | rouages
"""
import math
import sys

import bpy
import mathutils
import numpy as np

V = mathutils.Vector

# Os : (nom, parent, tête, queue, rayon). Coordonnées du brut (1 m de haut, Z vers le haut, -Y = avant du boss).
# Suffixe _L = côté +X (miroir _R généré).
def _mirror(bones):
    out = []
    for name, parent, h, t, r in bones:
        out.append((name, parent, h, t, r))
        if name.endswith("_L"):
            p = parent[:-2] + "_R" if parent and parent.endswith("_L") else parent
            out.append((name[:-2] + "_R", p, (-h[0], h[1], h[2]), (-t[0], t[1], t[2]), r))
    return out


BOSSES = {
    # L'Astrarique : coupole de pétales, 4 bras à plaques, pendule, lunes et anneau. Elle flotte.
    "arcanique": {
        "height": 2.78,
        "bones": _mirror([
            ("root", None, (0, 0, 0), (0, 0, 0.08), 0.02),
            ("hover", "root", (0, 0, 0.44), (0, 0, 0.52), 0.05),          # lévitation, toutes les attaques
            ("core", "hover", (0, 0, 0.52), (0, 0, 0.78), 0.05),          # tige + cristal : Alignement (rayon)
            ("crown", "core", (0, 0, 0.80), (0, 0, 0.97), 0.04),          # pointe et sphères du sommet
            ("ring", "core", (0, 0, 0.76), (0, -0.1, 0.76), 0.03),        # anneau horizontal : Orbites
            ("moon_F", "ring", (0, -0.29, 0.84), (0, -0.29, 0.88), 0.05),  # 4 lunes : Orbites
            ("moon_B", "ring", (0, 0.29, 0.84), (0, 0.29, 0.88), 0.05),
            ("moon_L", "ring", (0.28, 0, 0.84), (0.28, 0, 0.88), 0.05),
            ("arm_up_L", "hover", (0.07, 0, 0.52), (0.22, 0, 0.53), 0.03),  # bras hauts : Cadran (plaques)
            ("plate_up_L", "arm_up_L", (0.23, 0, 0.54), (0.33, 0, 0.60), 0.06),
            ("arm_low_L", "hover", (0.05, 0, 0.48), (0.14, 0, 0.42), 0.03),  # bras bas : Cadran
            ("plate_low_L", "arm_low_L", (0.15, 0, 0.40), (0.23, 0, 0.33), 0.06),
            ("chain_1", "hover", (0, 0, 0.46), (0, 0, 0.37), 0.025),      # pendule : Pendule
            ("chain_2", "chain_1", (0, 0, 0.37), (0, 0, 0.27), 0.025),
            ("weight", "chain_2", (0, 0, 0.27), (0, 0, 0.02), 0.07),
        ]),
        # Pétales : un os par île de pétale, trouvés sur le maillage (10 : 5 bas, 5 hauts) : ouverture = phase vulnérable.
        "special": "arcanique_ring",
        "petals": {"z": (0.52, 0.88), "r_max": 0.25, "r_min": 0.08, "min_verts": 150, "min_size": 0.1, "parent": "core"},
    },
    # La Mère-Crachat : crapaud à 4 pattes, gueule ouverte avec canon, carapace à cheminées.
    "crapaud": {
        "height": 2.74,
        "bones": _mirror([
            ("root", None, (0, 0, 0), (0, -0.08, 0), 0.02),
            ("pelvis", "root", (0, 0.22, 0.36), (0, 0.02, 0.40), 0.16),   # bondir (phase 2), marche
            ("spine", "pelvis", (0, 0.02, 0.40), (0, -0.14, 0.45), 0.16),
            ("shell", "spine", (0, 0.10, 0.58), (0, 0.10, 0.70), 0.14),   # carapace : Couvée (elle se soulève)
            ("stack_1", "shell", (0, 0.08, 0.74), (0, 0.08, 0.89), 0.08),  # cheminées : Mortier (recul)
            ("stack_2", "shell", (0.11, 0.15, 0.70), (0.11, 0.15, 0.83), 0.08),
            ("stack_3", "shell", (-0.03, 0.21, 0.70), (-0.03, 0.21, 0.84), 0.08),
            ("head", "spine", (0, -0.14, 0.50), (0, -0.40, 0.66), 0.12),  # tête : Jet (balayage)
            ("jaw", "head", (0, -0.19, 0.51), (0, -0.48, 0.42), 0.10),    # mâchoire : Gorgée (fermer), Jet (ouvrir)
            ("canon", "head", (0, -0.12, 0.555), (0, -0.46, 0.555), 0.03),  # canon : rentre quand la gueule ferme
            ("throat", "spine", (0, -0.20, 0.40), (0, -0.30, 0.36), 0.10),  # gorge : Gorgée (gonfle)
            ("leg_F_L", "spine", (0.20, -0.14, 0.36), (0.29, -0.27, 0.22), 0.07),  # pattes : marche, bond
            ("shin_F_L", "leg_F_L", (0.29, -0.27, 0.22), (0.30, -0.31, 0.06), 0.06),
            ("foot_F_L", "shin_F_L", (0.30, -0.31, 0.06), (0.30, -0.44, 0.01), 0.06),
            ("leg_B_L", "pelvis", (0.22, 0.22, 0.38), (0.34, 0.38, 0.26), 0.08),
            ("shin_B_L", "leg_B_L", (0.34, 0.38, 0.26), (0.36, 0.37, 0.07), 0.07),
            ("foot_B_L", "shin_B_L", (0.36, 0.37, 0.07), (0.38, 0.46, 0.01), 0.06),
        ]),
        "special": "crapaud_jaw",
    },
    # Le Grand Recycleur : mécha bipède à pinces, scies d'épaule, presse au torse, grue au dos, aimant au ventre.
    "rouages": {
        "height": 3.32,
        "bones": _mirror([
            ("root", None, (0, 0, 0), (0, -0.08, 0), 0.02),
            ("hips", "root", (0, 0.02, 0.28), (0, 0.02, 0.42), 0.14),
            ("chest", "hips", (0, 0.02, 0.42), (0, 0.02, 0.80), 0.20),    # torse : Fonte (il se cabre)
            ("press", "chest", (0, -0.12, 0.82), (0, -0.12, 0.48), 0.05),  # façade du fourneau : Presse, Compactage
            ("magnet", "hips", (0, -0.10, 0.34), (0, -0.10, 0.24), 0.07),  # aimant en fer à cheval : Aimant
            ("crane", "chest", (-0.05, 0.10, 0.84), (-0.05, 0.16, 1.0), 0.09),  # grue du dos : Aimant, Fonte
            ("saw_L", "chest", (0.29, 0.0, 0.72), (0.29, -0.10, 0.72), 0.09),  # scies : Scies (tourner, lancer)
            ("shoulder_L", "chest", (0.18, 0.0, 0.64), (0.27, 0.0, 0.60), 0.07),  # bras : Griffes
            ("arm_L", "shoulder_L", (0.27, 0.0, 0.60), (0.42, -0.01, 0.52), 0.07),
            ("fore_L", "arm_L", (0.42, -0.01, 0.52), (0.38, -0.10, 0.42), 0.07),
            ("claw_up_L", "fore_L", (0.37, -0.10, 0.45), (0.24, -0.16, 0.37), 0.06),  # pince haute : Griffes
            ("claw_low_L", "fore_L", (0.39, -0.10, 0.38), (0.28, -0.20, 0.24), 0.06),  # pince basse
            ("thigh_L", "hips", (0.17, 0.0, 0.32), (0.20, -0.02, 0.17), 0.08),  # jambes : marche, Griffes (onde)
            ("shin_L", "thigh_L", (0.20, -0.02, 0.17), (0.20, 0.0, 0.06), 0.08),
            ("foot_L", "shin_L", (0.20, 0.0, 0.06), (0.20, -0.12, 0.02), 0.07),
        ]),
        "special": "rouages_press",
    },
}


def islands(co, tris):
    """Îles du maillage : sommets reliés par une arête ou à la même position (coutures d'UV)."""
    n = len(co)
    par = np.arange(n)

    def f(x):
        r = x
        while par[r] != r:
            r = par[r]
        while par[x] != r:
            par[x], x = r, par[x]
        return r

    key = {}
    for i, t in enumerate(map(tuple, np.round(co, 5).tolist())):
        if t in key:
            a, b = f(i), f(key[t])
            if a != b:
                par[a] = b
        else:
            key[t] = i
    for a, b in np.r_[tris[:, [0, 1]], tris[:, [1, 2]]]:
        ra, rb = f(a), f(b)
        if ra != rb:
            par[ra] = rb
    r = np.array([f(i) for i in range(n)])
    return np.unique(r, return_inverse=True)[1]


def seg_dist(p, a, b):
    ab = b - a
    t = np.clip(((p - a) @ ab) / max(ab @ ab, 1e-12), 0, 1)
    return np.linalg.norm(p - (a + t[:, None] * ab), axis=1)


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def find_petals(co, isl, cfg):
    """Un os par pétale : île de taille moyenne dans la couronne, hors axe (base vers le centre, queue au barycentre)."""
    out = []
    z0, z1 = cfg["z"]
    for i in range(isl.max() + 1):
        m = isl == i
        n = int(m.sum())
        if n < cfg["min_verts"]:
            continue
        p = co[m]
        if p[:, 2].min() < z0 or p[:, 2].max() > z1:
            continue
        c = p.mean(axis=0)
        r = math.hypot(c[0], c[1])
        if r < cfg["r_min"] or r > cfg["r_max"] or np.ptp(p[:, 0]) > 0.3 or np.ptp(p, axis=0).max() < cfg["min_size"]:
            continue
        ax = np.hypot(p[:, 0], p[:, 1])
        low = p[ax < np.percentile(ax, 10)].mean(axis=0)   # base du pétale : sa partie la plus proche de l'axe
        out.append((math.atan2(c[1], c[0]), tuple(low), tuple(c)))
    out.sort()
    return [(f"petal_{k + 1}", cfg["parent"], h, t, 0.05) for k, (_, h, t) in enumerate(out)]


def crapaud_jaw(co, W, names, isl):
    """Mâchoire du Crapaud : tout ce qui est devant la charnière et sous la ligne de la bouche (lèvre basse, langue,
    menton, bave basse) suit `jaw` ; fondu de 7 cm à la charnière. Le canon (île rigide) n'est pas touché."""
    j, h = names.index("jaw"), names.index("head")
    # Le canon est une île à part (717 sommets) mais trop épaisse pour le rayon de l'os : sans ça, il restait mêlé à la
    # tête et à la mâchoire et « s'étirait vers le haut » quand la gueule fermait (retour de Juan David, 2026-12-10).
    c = names.index("canon")
    near = seg_dist(co, np.array((0, -0.12, 0.555)), np.array((0, -0.46, 0.555))) < 0.05
    ids, counts = np.unique(isl[near], return_counts=True)
    for i, n in zip(ids, counts):
        size = int((isl == i).sum())
        inside = n == size and size < 300   # petites pièces (rivets) posées sur le canon
        if (size < 5000 and n > 100) or inside:
            W[isl == i] = 0
            W[isl == i, c] = 1
            print(f"[crapaud] canon : île {i} ({size} sommets) rigide")
    y, z, x = co[:, 1], co[:, 2], np.abs(co[:, 0])
    split = 0.515 + (-0.19 - y) * 0.15            # ligne de la bouche : 0,515 à la charnière, 0,56 au bout du museau
    w = smooth(-0.17, -0.24, y) * smooth(0.0, 0.025, split - z) * smooth(0.30, 0.24, x) * smooth(0.33, 0.38, z)
    w = np.clip(w, 0, 1)
    keep = W[:, names.index("canon")] < 0.5
    w = w * keep
    W[:] = W * (1 - w)[:, None]
    W[:, j] += w
    # Ce que la mâchoire a pris à la tête et au cou revient d'abord à la mâchoire : rien à faire de plus.
    return W


def rouages_press(co, W, names, isl):
    """Presse du Recycleur : la façade du fourneau (avant du torse, entre les montants) est soudée au torse ; elle
    passe sur `press` pour s'ouvrir et s'abattre. Boîte mesurée sur le brut, fondu de 2 cm sur les bords."""
    p, c = names.index("press"), names.index("chest")
    x, y, z = np.abs(co[:, 0]), co[:, 1], co[:, 2]
    w = smooth(0.13, 0.11, x) * smooth(-0.07, -0.09, y) * smooth(0.44, 0.46, z) * smooth(0.84, 0.82, z)
    w = w * (W[:, c] > 0.3)                                     # seulement ce qui était au torse
    W[:] = W * (1 - w)[:, None]
    W[:, p] += w
    return W


def arcanique_ring(co, W, names, isl):
    """Anneau de l'Astrarique : tige fine en cercle (rayon 0,28 m, z 0,76) et ses perles. Le plus proche d'elles
    est souvent une lune ou un pétale : sans cette règle, l'anneau se tordait en tournant. Toute île plate et large
    à cette hauteur, ou petite et posée sur le cercle, devient rigide sur `ring`."""
    r_i = names.index("ring")
    n = 0
    for i in range(isl.max() + 1):
        m = isl == i
        p = co[m]
        ext = np.ptp(p, axis=0)
        c = p.mean(axis=0)
        rad = np.hypot(p[:, 0], p[:, 1])
        flat_wide = ext[2] < 0.04 and max(ext[0], ext[1]) > 0.3 and 0.72 < c[2] < 0.80
        bead = max(ext) < 0.05 and 0.73 < c[2] < 0.79 and 0.12 < rad.mean() < 0.32
        if flat_wide or bead:
            W[m] = 0
            W[m, r_i] = 1
            n += 1
    print(f"[arcanique] îles de l'anneau : {n}")
    return W


SPECIAL = {"crapaud_jaw": crapaud_jaw, "rouages_press": rouages_press, "arcanique_ring": arcanique_ring}


def main():
    boss, src, dst = sys.argv[-3], sys.argv[-2], sys.argv[-1]
    cfg = BOSSES[boss]
    k = cfg["height"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=src)
    me = [o for o in bpy.data.objects if o.type == "MESH"][0]
    for o in list(bpy.data.objects):
        if o is not me:
            bpy.data.objects.remove(o, do_unlink=True)
    me.name = f"bos_{boss}"
    mw = me.matrix_world.copy()
    me.parent = None
    me.matrix_world = mw
    bpy.context.view_layer.objects.active = me
    me.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    m = me.data
    co1 = np.array([v.co[:] for v in m.vertices])   # brut, 1 m
    zmin, zmax = co1[:, 2].min(), co1[:, 2].max()
    print(f"[{boss}] brut : {len(co1)} sommets, hauteur {zmax - zmin:.4f}, z min {zmin:.4f}")
    m.calc_loop_triangles()
    tr = np.array([t.vertices[:] for t in m.loop_triangles])
    isl = islands(co1, tr)
    print(f"[{boss}] îles : {isl.max() + 1}")
    bones = list(cfg["bones"])
    if "petals" in cfg:
        pet = find_petals(co1, isl, cfg["petals"])
        print(f"[{boss}] pétales trouvés : {len(pet)}")
        bones += pet

    # Mise à l'échelle du maillage
    for v in m.vertices:
        v.co = v.co * (k / (zmax - zmin))
    s = k / (zmax - zmin)
    co = co1 * s

    # Squelette
    arm_data = bpy.data.armatures.new("Armature")
    arm = bpy.data.objects.new("Armature", arm_data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm_data.edit_bones
    for name, parent, h, t, _r in bones:
        b = eb.new(name)
        b.head = V(h) * s
        b.tail = V(t) * s
        if (b.tail - b.head).length < 1e-4:
            b.tail = b.head + V((0, 0, 0.02))
        if parent:
            b.parent = eb[parent]
    bpy.ops.object.mode_set(mode="OBJECT")

    # Poids par distance aux segments
    names = [b[0] for b in bones]
    D = np.stack([seg_dist(co, np.array(h) * s, np.array(t) * s) / (r * s) for _, _, h, t, r in bones], axis=1)
    W = 1.0 / (D ** 6 + 1e-9)
    if "root" in names:
        W[:, names.index("root")] = 0       # la racine ne porte rien : elle sert au déplacement
    top = np.argsort(-W, axis=1)[:, :3]
    Wk = np.zeros_like(W)
    rows = np.arange(len(co))[:, None]
    Wk[rows, top] = W[rows, top]
    Wk /= Wk.sum(axis=1, keepdims=True)
    Wk[Wk < 0.05] = 0
    Wk /= Wk.sum(axis=1, keepdims=True)
    # Îles rigides
    rigid = 0
    for i in range(isl.max() + 1):
        msk = isl == i
        mean = Wk[msk].mean(axis=0)
        b = int(mean.argmax())
        if mean[b] >= 0.6:
            Wk[msk] = 0
            Wk[msk, b] = 1
            rigid += 1
    print(f"[{boss}] îles rendues rigides : {rigid} / {isl.max() + 1}")
    if cfg.get("special"):
        Wk = SPECIAL[cfg["special"]](co1, Wk, names, isl)
    # Écriture des groupes
    for n_ in names:
        me.vertex_groups.new(name=n_)
    for bi, n_ in enumerate(names):
        g = me.vertex_groups[n_]
        idx = np.nonzero(Wk[:, bi] > 0)[0]
        for vi in idx:
            g.add([int(vi)], float(Wk[vi, bi]), "REPLACE")
    used = {n_: int((Wk[:, bi] > 0).sum()) for bi, n_ in enumerate(names)}
    print(f"[{boss}] sommets par os : {used}")
    me.parent = arm
    mod = me.modifiers.new("Armature", "ARMATURE")
    mod.object = arm

    # Matériau : opaque, textures 2K
    for mat in me.data.materials:
        if mat and mat.node_tree:
            for nd in mat.node_tree.nodes:
                if nd.type == "BSDF_PRINCIPLED":
                    for inp in ("Transmission Weight", "Transmission"):
                        if inp in nd.inputs:
                            nd.inputs[inp].default_value = 0.0
        for img in bpy.data.images:
            if img.size[0] > 2048:
                img.scale(2048, 2048)
    bpy.ops.export_scene.gltf(
        filepath=dst, export_format="GLB", use_selection=False, export_animations=False,
        export_image_format="JPEG", export_jpeg_quality=90, export_skins=True, export_yup=True,
    )
    name_images(dst)
    print(f"[{boss}] écrit : {dst} ({len(names)} os)")


def name_images(path):
    """Noms d'images stables (couleur, rm, normal) d'après leur rôle dans le matériau : Godot les extrait sous
    `<glb>_<nom>` à l'import ; l'export Blender donne sinon des noms tirés des fichiers Tripo (uuid, « .001 »)."""
    import json
    import struct
    with open(path, "rb") as f:
        data = f.read()
    jl = struct.unpack_from("<I", data, 12)[0]
    j = json.loads(data[20:20 + jl])
    rest = data[20 + jl:]
    roles = {}
    for mat in j.get("materials", []):
        pbr = mat.get("pbrMetallicRoughness", {})
        for key, role in (("baseColorTexture", "couleur"), ("metallicRoughnessTexture", "rm")):
            if key in pbr:
                roles[j["textures"][pbr[key]["index"]]["source"]] = role
        if "normalTexture" in mat:
            roles[j["textures"][mat["normalTexture"]["index"]]["source"]] = "normal"
    for i, img in enumerate(j.get("images", [])):
        img["name"] = roles.get(i, f"image_{i}")
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    out = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + len(rest)) + struct.pack("<II", len(js), 0x4E4F534A) + js + rest
    with open(path, "wb") as f:
        f.write(out)


if __name__ == "__main__":
    main()

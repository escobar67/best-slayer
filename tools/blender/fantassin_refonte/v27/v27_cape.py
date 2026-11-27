"""Fantassin v27 : VRAIE cape (2026-11-27, retour de Juan David : « la cape n'est pas du tout une cape mais une texture
collée au personnage »). Remplace `Cape20` (drap plaqué sur le dos, 1 598 tris) par une cape en volume :

- tissu de 7 mm d'épaisseur (deux faces + tranche), endroit turquoise / envers bordeaux (doublure visible dessous) ;
- pend du col et des épaules, SOUS les lames dorsales (glissée entre le dos et les lames, 3 mm de jeu mini), puis tombe
  librement derrière les jambes jusqu'aux genoux en s'évasant ;
- plis verticaux MODÉLISÉS (géométrie) + froissés fins du haut-poly cuits en carte normale ;
- bord bas déchiré en dents de scie, deux lambeaux arrachés, trois trous aux bords effilochés (géométrie) ;
- 3 chaînes de 4 os (`cape_g_*`, `cape_m_*`, `cape_d_*`, parent `mixamorig:Hips`) pour la simulation à ressort de Godot
  (`SpringBoneSimulator3D`, `src/gameplay/player/cape_vivante.gd`) ; partie haute pesée comme le corps (transfert
  des poids de `Fantassin21`), partie libre pesée sur les chaînes.

Utilisation (Blender 4.5, fichier `.scratch/fantassin-v22/22_modele.blend` ouvert) :
    import sys; sys.path.insert(0, r'<dossier de ce fichier>'); import v27_cape as C
    C.sauver(); C.construire(); C.cuire_normale(); C.os_et_poids(); C.exporter()
Sorties dans `.scratch/fantassin-cape-27/` : `27_cape.blend`, `cape27.glb` (armature + cape, sans animation),
`cape27_normal.png` (carte normale 1024 des plis fins, repère tangent, convention OpenGL).
Le GLB de jeu est ensuite fabriqué dans le cloud par `tools/art/cape_fantassin_glb.py`.
"""
import math
import os
import random

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

OUT = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-cape-27"
RIG = "Fantassin_Rig18"
BODY = ["Fantassin21", "Gilet20", "Equipement22", "Vetements20"]
LAMES = "Lames20"
OLD = "Cape20"
NAME = "Cape27"
HI = "Cape27_HP"
MAT = "M27F_CAPE"

NU, NV = 17, 27                 # sommets en largeur / en hauteur (16 x 26 quads)
TOP_HALF, HEM_HALF = 0.165, 0.30
Z_TOP_C, Z_TOP_S = 1.47, 1.40   # haut de la cape : derrière la base du cou / sur les épaules
Z_HEM = 0.50                    # ourlet au centre (genou à 0,49)
ROOT_Z = 0.92                   # racine des chaînes : juste sous les pommeaux des lames (0,944)
GAP = 0.010                     # décollement de la face extérieure au-dessus du corps (partie collée au dos)
THICK = 0.007
FLARE = 0.085                   # évasement de l'ourlet vers l'arrière
COLS = {"d": 0.17, "m": 0.5, "g": 0.83}   # u des chaînes (u = 0 : côté droit du héros, x < 0)
NSEG = 4
SEED = 27


def _ss(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


def _bvh(names):
    dg = bpy.context.evaluated_depsgraph_get()
    verts, polys = [], []
    for n in names:
        o = bpy.data.objects[n]
        e = o.evaluated_get(dg)
        m = e.to_mesh()
        base = len(verts)
        verts += [o.matrix_world @ v.co for v in m.vertices]
        polys += [[base + i for i in p.vertices] for p in m.polygons]
        e.to_mesh_clear()
    return BVHTree.FromPolygons(verts, polys), verts


def sauver():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "27_cape.blend"))
    return bpy.data.filepath


# --- Forme ------------------------------------------------------------------------------------------------------------

class Forme:
    """Surface paramétrée (u, v) de la cape : u en largeur (0 = côté droit du héros), v de haut (0) en bas (1)."""

    def __init__(self):
        self.body, _ = _bvh(BODY)
        self.env = {}

    def hit(self, x, z):
        loc, _n, _i, _d = self.body.ray_cast(Vector((x, 0.8, z)), Vector((0, -1, 0)), 2.0)
        return loc.y if loc is not None else None

    def envelope(self, z):
        """Dos le plus saillant à la hauteur z (fesses, mollets) : la cape tombe dessus sans rentrer entre les jambes."""
        k = round(z, 3)
        if k not in self.env:
            ys = [self.hit(-0.26 + 0.52 * i / 20.0, z) for i in range(21)]
            ys = [y for y in ys if y is not None]
            self.env[k] = max(ys) if ys else 0.12
        return self.env[k]

    def drop(self, z):
        """Plus grand dos rencontré entre la racine et z : profil de chute libre (la cape ne suit pas le creux du genou)."""
        best = self.envelope(ROOT_Z + 0.06)
        zz = ROOT_Z + 0.06
        while zz > z:
            best = max(best, self.envelope(zz))
            zz -= 0.02
        return max(best, self.envelope(z))

    def z_top(self, u):
        return Z_TOP_C - (Z_TOP_C - Z_TOP_S) * (2 * u - 1) ** 2

    def z_hem(self, u):
        return Z_HEM + 0.05 * (2 * u - 1) ** 2

    def point(self, u, v):
        ev = _ss(0.0, 1.0, v) * 0.6 + v * 0.4
        x = (2 * u - 1) * (TOP_HALF + (HEM_HALF - TOP_HALF) * ev)
        z = self.z_top(u) + (self.z_hem(u) - self.z_top(u)) * v
        # Le tissu ne suit pas les creux (taille, flancs) : arc tendu d'une épaule à l'autre, appuyé sur le dos
        y_arc = self.envelope(z) - 0.10 * (x / HEM_HALF) ** 2
        y_hit = self.hit(x, z)
        y_hit = y_arc if y_hit is None else max(y_hit, y_arc)
        y_free = self.drop(z) + FLARE * _ss(ROOT_Z, self.z_hem(u), z) ** 1.3
        w = _ss(ROOT_Z + 0.16, ROOT_Z + 0.02, z)          # 0 sur le dos, 1 sous la racine
        y = (1 - w) * y_hit + w * max(y_hit, y_free) + GAP
        # Plis verticaux modélisés : toujours vers l'extérieur (jamais dans le corps), nuls en haut
        a = 0.042 * _ss(0.30, 1.0, v)
        y += a * (0.5 + 0.5 * math.sin(2 * math.pi * 3.0 * u + 0.9)) + 0.4 * a * (0.5 + 0.5 * math.sin(2 * math.pi * 5.0 * u + 2.1))
        x += 0.006 * _ss(0.3, 1.0, v) * math.cos(2 * math.pi * 3.0 * u + 0.9)
        return Vector((x, y, z))

    def v_at(self, u, z):
        lo, hi = 0.0, 1.0
        for _ in range(30):
            mid = 0.5 * (lo + hi)
            if self.point_z(u, mid) > z:
                lo = mid
            else:
                hi = mid
        return 0.5 * (lo + hi)

    def point_z(self, u, v):
        return self.z_top(u) + (self.z_hem(u) - self.z_top(u)) * v


# --- Bas-poly ---------------------------------------------------------------------------------------------------------

# Trous et lambeaux (colonne, rangée) des quads retirés ; dents de l'ourlet tirées au hasard (graine fixe)
HOLES = [(3, 14), (3, 15), (9, 17), (10, 17), (13, 11), (13, 12)]
SLITS = [(5, 19), (11, 21)]     # (colonne, première rangée) : bande arrachée jusqu'en bas


def _grid(f, nu, nv, rnd):
    """Grille (nu x nv sommets) sur la surface, ourlet déchiré ; renvoie bmesh + (u, v) par sommet."""
    bm = bmesh.new()
    uvp = {}
    hem = []
    for i in range(nu):
        tip = (i % 2 == 0)
        hem.append(rnd.uniform(0.0, 0.055) if tip else -rnd.uniform(0.03, 0.085))
    rows = []
    for j in range(nv):
        v = j / (nv - 1)
        row = []
        for i in range(nu):
            u = i / (nu - 1)
            # dent de l'ourlet : interpolée entre les dents de la grille basse (nu peut être plus fin)
            fu = u * (NU - 1)
            i0 = min(int(fu), NU - 2)
            t = fu - i0
            d = hem[i0] * (1 - t) + hem[i0 + 1] * t
            k = (1.0 - v) * (nv - 1) / (nv - 1) * (NV - 1)       # rangées de la grille basse depuis l'ourlet
            v2 = v + (d / (f.z_top(u) - f.z_hem(u))) * max(0.0, 1.0 - k / 4.0)
            p = f.point(u, v2)
            vert = bm.verts.new(p)
            uvp[vert] = (u, v)
            row.append(vert)
        rows.append(row)
    bm.verts.ensure_lookup_table()
    faces = {}
    for j in range(nv - 1):
        for i in range(nu - 1):
            faces[(i, j)] = bm.faces.new((rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i]))
    return bm, uvp, faces


def _tear(bm, faces, scale, rnd):
    """Retire trous et lambeaux (en unités de la grille basse) puis effiloche les bords libres."""
    kill = set()
    for (c, r) in HOLES:
        for a in range(scale):
            for b in range(scale):
                kill.add((c * scale + a, r * scale + b))
    for (c, r0) in SLITS:
        for r in range(r0 * scale, (NV - 1) * scale):
            for a in range(scale):
                kill.add((c * scale + a, r))
    bmesh.ops.delete(bm, geom=[faces[k] for k in kill if k in faces], context="FACES")
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    top = max(v.co.z for v in bm.verts) - 0.09
    for v in bm.verts:
        if v.is_boundary and v.co.z < top:
            v.co.x += rnd.uniform(-0.007, 0.007)
            v.co.z += rnd.uniform(-0.009, 0.006)


def _uv(bm, uvp):
    lay = bm.loops.layers.uv.verify()
    for fa in bm.faces:
        for lo in fa.loops:
            u, v = uvp.get(lo.vert, (0.0, 0.0))
            lo[lay].uv = (0.01 + 0.48 * u, 0.99 - 0.98 * v)


def _solidify(obj):
    mod = obj.modifiers.new("epaisseur", "SOLIDIFY")
    mod.thickness = THICK
    mod.offset = -1.0                 # l'épaisseur va vers le corps : la face extérieure reste où elle est
    mod.use_rim = True
    mod.use_even_offset = False    # pas de décalage « égal » : les pointes de l'ourlet exploseraient
    mod.material_offset = 1
    mod.material_offset_rim = 1
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=mod.name)
    # Envers et tranche : moitié droite de la texture (doublure bordeaux), puis une seule matière
    me = obj.data
    uvl = me.uv_layers.active.data
    for p in me.polygons:
        if p.material_index == 1:
            for li in p.loop_indices:
                uvl[li].uv.x += 0.5
            p.material_index = 0


def _new_obj(name, bm, mat):
    old = bpy.data.objects.get(name)
    if old is not None:
        bpy.data.objects.remove(old, do_unlink=True)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new(name, me)
    bpy.data.objects[OLD].users_collection[0].objects.link(obj)
    me.materials.append(mat)
    me.materials.append(mat)
    for p in me.polygons:
        p.use_smooth = True
    return obj


def _material():
    m = bpy.data.materials.get(MAT) or bpy.data.materials.new(MAT)
    m.use_nodes = True
    return m


def construire():
    """Bas-poly `Cape27` (jeu) et haut-poly `Cape27_HP` (cuisson seulement). Le haut-poly est le bas-poly lissé
    (Catmull-Clark, 3 niveaux) + froissés fins : la carte normale ne garde que les froissés, pas l'écart de facettes."""
    f = Forme()
    mat = _material()
    bm, uvp, faces = _grid(f, NU, NV, random.Random(SEED))
    _tear(bm, faces, 1, random.Random(SEED + 1))
    _uv(bm, uvp)
    low = _new_obj(NAME, bm, mat)
    old = bpy.data.objects.get(HI)
    if old is not None:
        bpy.data.objects.remove(old, do_unlink=True)
    hi = low.copy()
    hi.data = low.data.copy()
    hi.name = HI
    low.users_collection[0].objects.link(hi)
    sub = hi.modifiers.new("lisse", "SUBSURF")
    sub.levels = 3
    sub.boundary_smooth = "PRESERVE_CORNERS"
    bpy.context.view_layer.objects.active = hi
    bpy.ops.object.modifier_apply(modifier=sub.name)
    rnd = random.Random(SEED + 2)
    phase = [rnd.uniform(0, 6.28) for _ in range(8)]
    me = hi.data
    uvl = me.uv_layers.active.data
    uv_of = {}
    for lo in me.loops:
        uv_of[lo.vertex_index] = uvl[lo.index].uv
    for vtx in me.vertices:
        uv = uv_of.get(vtx.index)
        if uv is None:
            continue
        u = (uv.x - 0.01) / 0.48
        v = (0.99 - uv.y) / 0.98
        k = 0.0022 + 0.0035 * _ss(0.2, 1.0, v)
        d = k * math.sin(2 * math.pi * 21.0 * u + 2.5 * math.sin(7.0 * v + phase[0]))
        d += 0.0014 * math.sin(2 * math.pi * (9.0 * u + 13.0 * v) + phase[1]) * math.sin(2 * math.pi * 17.0 * v + phase[2])
        d += 0.0008 * math.sin(2 * math.pi * 37.0 * v + phase[3])          # trame horizontale (usure)
        vtx.co += vtx.normal * d
    _solidify(low)
    _solidify(hi)
    bpy.data.objects[OLD].hide_set(True)
    bpy.data.objects[OLD].hide_render = True
    hi.hide_set(True)
    return _stats(low, hi)


def _stats(low, hi):
    """Triangles et contrôles de pénétration au repos : un sommet de la cape est DANS le corps si un rayon vers
    l'extérieur (+Y) rencontre le corps à moins de 3 cm ; il est PAR-DESSUS les lames si un rayon vers le dos (-Y)
    les rencontre à moins de 6 cm (la cape doit passer dessous)."""
    tris = sum(len(p.vertices) - 2 for p in low.data.polygons)
    lam, _ = _bvh([LAMES])
    body, _ = _bvh(BODY)
    inside, over, near_l = 0, 0, 1.0
    for v in low.data.vertices:
        p = low.matrix_world @ v.co
        if body.ray_cast(p, Vector((0, 1, 0)), 0.03)[0] is not None:
            inside += 1
        if lam.ray_cast(p, Vector((0, -1, 0)), 0.06)[0] is not None:
            over += 1
        hit = lam.ray_cast(p, Vector((0, 1, 0)), 0.2)
        if hit[0] is not None:
            near_l = min(near_l, hit[3])
    return {"tris_bas": tris, "tris_haut": sum(len(p.vertices) - 2 for p in hi.data.polygons),
            "sommets_dans_le_corps": inside, "sommets_sur_les_lames": over, "jeu_sous_lames_min_m": round(near_l, 4)}


# --- Cuisson de la carte normale --------------------------------------------------------------------------------------

def cuire_normale(taille=1024):
    low, hi = bpy.data.objects[NAME], bpy.data.objects[HI]
    img = bpy.data.images.get("cape27_normal") or bpy.data.images.new("cape27_normal", taille, taille, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    mat = low.data.materials[0]
    nt = mat.node_tree
    node = nt.nodes.get("cuisson") or nt.nodes.new("ShaderNodeTexImage")
    node.name = "cuisson"
    node.image = img
    nt.nodes.active = node
    scn = bpy.context.scene
    scn.render.engine = "CYCLES"
    scn.cycles.samples = 1
    scn.render.bake.use_selected_to_active = True
    scn.render.bake.cage_extrusion = 0.012
    scn.render.bake.max_ray_distance = 0.03
    scn.render.bake.margin = 8
    scn.render.bake.normal_space = "TANGENT"
    for o in bpy.context.selected_objects:
        o.select_set(False)
    hi.hide_set(False)
    hi.select_set(True)
    low.select_set(True)
    bpy.context.view_layer.objects.active = low
    bpy.ops.object.bake(type="NORMAL")
    path = os.path.join(OUT, "cape27_normal.png")
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    hi.hide_set(True)
    nt.nodes.remove(node)
    return path


# --- Os et poids ------------------------------------------------------------------------------------------------------

def _bone_names():
    return {c: ["cape_%s_%d" % (c, k + 1) for k in range(NSEG)] for c in COLS}


def os_et_poids():
    f = Forme()
    rig = bpy.data.objects[RIG]
    low = bpy.data.objects[NAME]
    inv = rig.matrix_world.inverted()
    # Articulations des chaînes : sur la face intérieure, de la racine à l'ourlet (avant déchirures)
    joints = {}
    for c, u in COLS.items():
        pts = []
        for k in range(NSEG + 1):
            z = ROOT_Z + (f.z_hem(u) - ROOT_Z) * k / NSEG
            p = f.point(u, f.v_at(u, z))
            pts.append(p - Vector((0, THICK * 0.5, 0)))
        joints[c] = pts
    bpy.context.view_layer.objects.active = rig
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    hidden = rig.hide_get()
    rig.hide_set(False)
    bpy.ops.object.mode_set(mode="EDIT")
    eb = rig.data.edit_bones
    names = _bone_names()
    for c, pts in joints.items():
        parent = eb["mixamorig:Hips"]
        for k in range(NSEG):
            n = names[c][k]
            b = eb.get(n) or eb.new(n)
            b.head = inv @ pts[k]
            b.tail = inv @ pts[k + 1]
            b.align_roll(inv.to_3x3() @ Vector((0, 1, 0)))
            b.parent = parent
            b.use_connect = k > 0
            b.use_deform = True
            parent = b
    bpy.ops.object.mode_set(mode="OBJECT")
    rig.hide_set(hidden)
    # Poids du corps sur toute la cape (plus proche face, interpolé), puis chaînes sous la racine
    for g in list(low.vertex_groups):
        low.vertex_groups.remove(g)
    src = bpy.data.objects["Fantassin21"]
    for g in src.vertex_groups:
        low.vertex_groups.new(name=g.name)
    dt = low.modifiers.new("poids", "DATA_TRANSFER")
    dt.object = src
    dt.use_vert_data = True
    dt.data_types_verts = {"VGROUP_WEIGHTS"}
    dt.vert_mapping = "POLYINTERP_NEAREST"
    dt.layers_vgroup_select_src = "ALL"
    dt.layers_vgroup_select_dst = "NAME"
    bpy.context.view_layer.objects.active = low
    bpy.ops.object.modifier_apply(modifier=dt.name)
    # Pas de poids de bras ni de doigts dans la cape (les coins d'épaule suivent le buste)
    for g in list(low.vertex_groups):
        if any(s in g.name for s in ("Arm", "Hand", "Leg", "Foot", "Toe", "Head", "epauliere", "cape_front", "cape_back")):
            low.vertex_groups.remove(g)
    groups = {n: (low.vertex_groups.get(n) or low.vertex_groups.new(name=n)) for c in names for n in names[c]}
    us = sorted(COLS.items(), key=lambda kv: kv[1])
    for vtx in low.data.vertices:
        p = low.matrix_world @ vtx.co
        cw = _ss(ROOT_Z + 0.03, ROOT_Z - 0.05, p.z)      # 0 au-dessus de la racine, 1 dessous
        if cw <= 0.0:
            continue
        # u approché par x relatif à la largeur à cette hauteur
        u = _u_of(f, p)
        col_w = {}
        for (c0, u0), (c1, u1) in zip(us, us[1:]):
            if u0 <= u <= u1:
                t = (u - u0) / (u1 - u0)
                col_w = {c0: 1 - t, c1: t}
        if not col_w:
            col_w = {us[0][0]: 1.0} if u < us[0][1] else {us[-1][0]: 1.0}
        for g in vtx.groups:
            g.weight *= (1.0 - cw)
        for c, wc in col_w.items():
            zh = f.z_hem(COLS[c])
            s = max(0.0, min(0.9999, (ROOT_Z - p.z) / (ROOT_Z - zh))) * NSEG
            k = min(int(s), NSEG - 1)
            fr = s - k
            nxt = _ss(0.5, 1.0, fr) * 0.5 if k + 1 < NSEG else 0.0
            groups[names[c][k]].add([vtx.index], cw * wc * (1.0 - nxt), "ADD")
            if nxt > 0.0:
                groups[names[c][k + 1]].add([vtx.index], cw * wc * nxt, "ADD")
    # Normalisation : les poids retirés (jambes, bras) laissent des sommets incomplets ; un sommet sans poids suit le
    # buste (Spine2 en haut, Hips en bas)
    for vtx in low.data.vertices:
        tot = sum(g.weight for g in vtx.groups)
        if tot < 1e-4:
            z = (low.matrix_world @ vtx.co).z
            low.vertex_groups["mixamorig:Spine2" if z > 1.15 else "mixamorig:Hips"].add([vtx.index], 1.0, "REPLACE")
        else:
            for g in vtx.groups:
                g.weight /= tot
    mod = low.modifiers.get("Armature") or low.modifiers.new("Armature", "ARMATURE")
    mod.object = rig
    low.parent = rig
    low.matrix_parent_inverse = rig.matrix_world.inverted()
    return {c: [tuple(round(x, 3) for x in p) for p in pts] for c, pts in joints.items()}


def _u_of(f, p):
    lo, hi = 0.0, 1.0
    v = f.v_at(0.5, p.z)
    for _ in range(25):
        mid = 0.5 * (lo + hi)
        if f.point(mid, v).x < p.x:
            lo = mid
        else:
            hi = mid
    return 0.5 * (lo + hi)


# --- Export -----------------------------------------------------------------------------------------------------------

def exporter():
    rig = bpy.data.objects[RIG]
    low = bpy.data.objects[NAME]
    for o in bpy.context.selected_objects:
        o.select_set(False)
    hidden = rig.hide_get()
    rig.hide_set(False)
    rig.select_set(True)
    low.select_set(True)
    bpy.context.view_layer.objects.active = rig
    path = os.path.join(OUT, "cape27.glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_animations=False,
                              export_skins=True, export_def_bones=False, export_materials="PLACEHOLDER",
                              export_yup=True, export_apply=False, export_morph=False, export_tangents=True)
    rig.hide_set(hidden)
    bpy.ops.wm.save_mainfile()
    return path

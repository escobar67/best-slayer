"""Le studio des images de cartes : mêmes matières, même lumière, même objectif pour tous les objets (Blender, module bpy).

Repère : l'objet tient dans un cadre de -1 à 1 en X (droite) et Z (haut) ; -Y regarde l'objectif.
Chaque forme rend un objet Blender. `ancre()` note un point que peinture.py retrouve dans l'image pour y poser l'énergie.
"""
import math
import os
import random

import bpy  # avant bmesh : c'est lui qui l'apporte
import bmesh
from mathutils import Euler, Matrix, Vector

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
CADRE = 2.24  # largeur vue, en unités : l'objet garde de l'air pour son énergie

# Couleurs réservées du jeu (linéaires) : elles disent d'où vient le coup
TEINTES = {
    "melee": (1.0, 0.045, 0.02), "tir": (0.42, 1.0, 0.03), "feu": (1.0, 0.20, 0.015), "foudre": (0.05, 0.32, 1.0),
    "faille": (0.36, 0.06, 1.0), "or": (1.0, 0.50, 0.07), "seve": (0.02, 0.72, 0.28), "lame": (0.02, 0.62, 0.85),
    "canal": (0.03, 0.85, 0.66), "acier": (0.62, 0.74, 0.92), "ivoire": (1.0, 0.80, 0.52), "froid": (0.30, 0.62, 1.0),
}

ancres = {}
R = random.Random(0)
_mats = {}


def vider(graine):
    """Studio neuf pour une carte ; la graine fixe éclats, usure et fissures."""
    global R
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _mats.clear()
    ancres.clear()
    R = random.Random(graine)


def ancre(nom, p, objet=None):
    p = Vector(p)
    ancres.setdefault(nom, []).append((objet, p))


# --- Matières --------------------------------------------------------------------------------------------------------

def _noeuds(nom):
    m = bpy.data.materials.new(nom)
    m.use_nodes = True
    t = m.node_tree
    return m, t, t.nodes["Principled BSDF"]


def _bruit(t, echelle, detail=3, rugueux=0.6, sorte="ShaderNodeTexNoise"):
    c = t.nodes.new("ShaderNodeTexCoord")
    n = t.nodes.new(sorte)
    n.inputs["Scale"].default_value = echelle
    if "Detail" in n.inputs:
        n.inputs["Detail"].default_value = detail
        n.inputs["Roughness"].default_value = rugueux
    t.links.new(c.outputs["Object"], n.inputs["Vector"])
    return n


def _rampe(t, entree, points, dur=False):
    r = t.nodes.new("ShaderNodeValToRGB")
    r.color_ramp.interpolation = "CONSTANT" if dur else "LINEAR"
    e = r.color_ramp.elements
    while len(e) < len(points):
        e.new(0.5)
    for k, (p, c) in enumerate(points):
        e[k].position = p
        e[k].color = (*c, 1) if len(c) == 3 else c
    t.links.new(entree, r.inputs["Fac"])
    return r


def _melange(t, a, b, fac, mode="MIX"):
    m = t.nodes.new("ShaderNodeMix")
    m.data_type = "RGBA"
    m.blend_type = mode
    for entree, v in ((6, a), (7, b)):
        if isinstance(v, tuple):
            m.inputs[entree].default_value = (*v, 1)
        else:
            t.links.new(v, m.inputs[entree])
    if isinstance(fac, (int, float)):
        m.inputs[0].default_value = fac
    else:
        t.links.new(fac, m.inputs[0])
    return m.outputs[2]


def _arete(t, rayon):
    """1 sur les arêtes vives : là où la main a poli le fer."""
    g = t.nodes.new("ShaderNodeNewGeometry")
    b = t.nodes.new("ShaderNodeBevel")
    b.samples = 3
    b.inputs["Radius"].default_value = rayon
    d = t.nodes.new("ShaderNodeVectorMath")
    d.operation = "DOT_PRODUCT"
    t.links.new(g.outputs["Normal"], d.inputs[0])
    t.links.new(b.outputs["Normal"], d.inputs[1])
    return _rampe(t, d.outputs["Value"], [(0.88, (1, 1, 1)), (0.992, (0, 0, 0))]).outputs["Color"], b


def _creux(t, distance):
    a = t.nodes.new("ShaderNodeAmbientOcclusion")
    a.samples = 2
    a.inputs["Distance"].default_value = distance
    return _rampe(t, a.outputs["AO"], [(0.25, (0, 0, 0)), (0.85, (1, 1, 1))]).outputs["Color"]


def matiere(nom):
    """Matières de la famille : fer, acier, sombre, rouille, laiton, cuir, bois, pierre, obsidienne, drap, os, verre, givre."""
    if nom in _mats:
        return _mats[nom]
    ton = {  # sombre, moyen, clair, arête, métal, rugosité
        "fer": ((0.040, 0.038, 0.038), (0.098, 0.094, 0.092), (0.175, 0.167, 0.160), (0.86, 0.81, 0.74), 0.55, 0.42),
        "acier": ((0.14, 0.148, 0.160), (0.25, 0.265, 0.29), (0.44, 0.46, 0.49), (1.0, 1.0, 1.0), 0.72, 0.32),
        "sombre": ((0.010, 0.010, 0.012), (0.028, 0.028, 0.032), (0.062, 0.062, 0.066), (0.50, 0.47, 0.44), 0.5, 0.5),
        "rouille": ((0.030, 0.012, 0.008), (0.135, 0.050, 0.022), (0.27, 0.125, 0.062), (0.78, 0.56, 0.42), 0.3, 0.62),
        "laiton": ((0.055, 0.028, 0.008), (0.19, 0.105, 0.030), (0.38, 0.235, 0.075), (0.98, 0.80, 0.45), 0.7, 0.36),
        "cuir": ((0.030, 0.016, 0.010), (0.10, 0.052, 0.030), (0.18, 0.10, 0.06), (0.36, 0.24, 0.16), 0.0, 0.68),
        "bois": ((0.045, 0.024, 0.013), (0.16, 0.088, 0.046), (0.28, 0.17, 0.09), (0.52, 0.37, 0.23), 0.0, 0.7),
        "pierre": ((0.075, 0.052, 0.037), (0.235, 0.172, 0.122), (0.41, 0.32, 0.235), (0.90, 0.79, 0.64), 0.0, 0.75),
        "obsidienne": ((0.012, 0.010, 0.011), (0.034, 0.028, 0.028), (0.085, 0.068, 0.064), (0.50, 0.40, 0.36), 0.1, 0.28),
        "drap": ((0.030, 0.022, 0.032), (0.085, 0.060, 0.085), (0.15, 0.11, 0.15), (0.30, 0.25, 0.30), 0.0, 0.9),
        "verre": ((0.012, 0.020, 0.022), (0.035, 0.060, 0.064), (0.10, 0.16, 0.165), (0.95, 1.0, 1.0), 0.0, 0.05),
        "givre": ((0.15, 0.23, 0.33), (0.36, 0.52, 0.66), (0.64, 0.80, 0.90), (1.0, 1.0, 1.0), 0.0, 0.22),
        "cendre": ((0.055, 0.050, 0.050), (0.165, 0.155, 0.150), (0.30, 0.285, 0.275), (0.62, 0.58, 0.54), 0.0, 0.9),
        "os": ((0.12, 0.085, 0.055), (0.34, 0.27, 0.19), (0.54, 0.46, 0.34), (0.95, 0.90, 0.78), 0.0, 0.55),
    }[nom]
    m, t, p = _noeuds(nom)
    n1 = _bruit(t, 2.4 if nom != "bois" else 3.0, 4, 0.62)
    if nom == "bois":
        etire = t.nodes.new("ShaderNodeMapping")
        etire.inputs["Scale"].default_value = (7, 7, 0.8)
        c = t.nodes.new("ShaderNodeTexCoord")
        t.links.new(c.outputs["Object"], etire.inputs[0])
        t.links.new(etire.outputs[0], n1.inputs["Vector"])
    base = _rampe(t, n1.outputs[0], [(0.32, ton[0]), (0.50, ton[1]), (0.68, ton[2])]).outputs["Color"]
    n2 = _bruit(t, 9, 2)
    tache = _rampe(t, n2.outputs[0], [(0.56, (0, 0, 0)), (0.66, (1, 1, 1))]).outputs["Color"]
    if nom in ("fer", "sombre", "rouille"):  # patine brune par plaques, comme les six images de famille
        n3 = _bruit(t, 3.6, 3)
        v = 0.75 if nom == "rouille" else 0.26  # la rouille se mérite : le fer entretenu reste gris
        plaque = _rampe(t, n3.outputs[0], [(0.54, (0, 0, 0)), (0.66, (v, v, v))]).outputs["Color"]
        base = _melange(t, base, (0.115, 0.062, 0.036) if nom != "rouille" else (0.12, 0.11, 0.105), plaque)
    base = _melange(t, base, tuple(min(v * 1.35, 1) for v in ton[2]), _melange(t, (0, 0, 0), tache, 0.35))
    creux = _creux(t, 0.22)
    base = _melange(t, tuple(v * 0.28 for v in ton[0]), base, creux)
    arete, chanfrein = _arete(t, 0.036)
    n4 = _bruit(t, 13, 2)
    casse = _rampe(t, n4.outputs[0], [(0.36, (0.15, 0.15, 0.15)), (0.55, (1, 1, 1))]).outputs["Color"]
    # L'usure se concentre où l'on frotte et où l'on frappe : arêtes nues par endroits, écaillées ailleurs, rayures en biais
    zone = _rampe(t, _bruit(t, 1.5, 2).outputs[0], [(0.40, (0.30, 0.30, 0.30)), (0.58, (1, 1, 1))]).outputs["Color"]
    if nom not in ("drap", "verre", "givre", "cuir"):
        large, _ = _arete(t, 0.10)
        ecaille = _rampe(t, _bruit(t, 7, 4, 0.7).outputs[0], [(0.54, (0, 0, 0)), (0.57, (0.62, 0.62, 0.62))]).outputs["Color"]
        ecaille = _melange(t, _melange(t, large, ecaille, 1.0, "MULTIPLY"), zone, 1.0, "MULTIPLY")
        base = _melange(t, base, tuple(0.55 * a + 0.45 * b for a, b in zip(ton[2], ton[3])), ecaille)
    if nom in ("fer", "acier", "sombre", "laiton", "obsidienne"):
        biais = t.nodes.new("ShaderNodeMapping")
        biais.inputs["Rotation"].default_value = (0, math.radians(34), 0)
        biais.inputs["Scale"].default_value = (22, 3, 1.1)
        t.links.new(t.nodes.new("ShaderNodeTexCoord").outputs["Object"], biais.inputs[0])
        raie = _bruit(t, 1.6, 2)
        t.links.new(biais.outputs[0], raie.inputs["Vector"])
        raie = _rampe(t, raie.outputs[0], [(0.655, (0, 0, 0)), (0.685, (0.5, 0.5, 0.5))]).outputs["Color"]
        base = _melange(t, base, tuple(0.5 * a + 0.5 * b for a, b in zip(ton[2], ton[3])), _melange(t, raie, zone, 1.0, "MULTIPLY"))
    base = _melange(t, base, ton[3], _melange(t, _melange(t, arete, casse, 1.0, "MULTIPLY"), zone, 1.0, "MULTIPLY"))
    t.links.new(base, p.inputs["Base Color"])
    p.inputs["Metallic"].default_value = ton[4]
    p.inputs["Roughness"].default_value = ton[5]
    relief = t.nodes.new("ShaderNodeBump")
    relief.inputs["Strength"].default_value = 0.30 if nom not in ("obsidienne", "acier", "verre", "givre") else 0.12
    relief.inputs["Distance"].default_value = 0.05
    t.links.new(n1.outputs[0], relief.inputs["Height"])
    t.links.new(chanfrein.outputs["Normal"], relief.inputs["Normal"])
    t.links.new(relief.outputs["Normal"], p.inputs["Normal"])
    _mats[nom] = m
    return m


def charge(teinte, force=5.0, veines=False):
    """Matière qui porte l'énergie : cristal, braise, sève. Cœur clair, bords à la couleur."""
    cle = f"charge_{teinte}_{force}_{veines}"
    if cle in _mats:
        return _mats[cle]
    m, t, p = _noeuds(cle)
    c = TEINTES[teinte]
    clair = tuple(0.45 * v + 0.55 for v in c)
    f = t.nodes.new("ShaderNodeLayerWeight")
    f.inputs["Blend"].default_value = 0.42
    n = _bruit(t, 2.8, 2)
    face = _rampe(t, f.outputs["Facing"], [(0.0, clair), (0.35, tuple(0.8 * v + 0.12 for v in c)), (0.85, tuple(v * 0.45 for v in c))]).outputs["Color"]
    nuance = _rampe(t, n.outputs[0], [(0.38, (0.35, 0.35, 0.35)), (0.62, (1.15, 1.15, 1.15))]).outputs["Color"]
    col = _melange(t, face, nuance, 1.0, "MULTIPLY")
    clef = 0.45 if force >= 8 else 0.0  # le point clair de l'image : même à l'ombre il brûle
    bas = (0.20 + clef,) * 3
    # Chaque facette a sa valeur : sans cela un cristal devient un aplat
    g = t.nodes.new("ShaderNodeNewGeometry")
    s = t.nodes.new("ShaderNodeVectorMath")
    s.operation = "DOT_PRODUCT"
    s.inputs[1].default_value = (-0.62, -0.35, 0.70)
    t.links.new(g.outputs["Normal"], s.inputs[0])
    pan = _rampe(t, s.outputs["Value"], [(0.0, bas), (0.30, (0.42 + clef, 0.42 + clef, 0.42 + clef)), (0.62, (0.85 + clef, 0.85 + clef, 0.85 + clef)), (0.92, (1.7, 1.7, 1.7))]).outputs["Color"]
    col = _melange(t, col, pan, 1.0, "MULTIPLY")
    t.links.new(col, p.inputs["Emission Color"])
    p.inputs["Emission Strength"].default_value = force * (0.80 if clef else 0.42)
    p.inputs["Base Color"].default_value = (*tuple(v * 0.04 for v in c), 1)
    p.inputs["Roughness"].default_value = 0.12
    m["charge"] = 1
    _mats[cle] = m
    return m


def fissuree(nom, teinte, force=7.0, echelle=2.2, large=0.045):
    """Matière de la famille, fendue : la charge passe par les fissures."""
    cle = f"fissure_{nom}_{teinte}_{echelle}_{large}"
    if cle in _mats:
        return _mats[cle]
    m = matiere(nom).copy()
    m.name = cle
    t = m.node_tree
    p = t.nodes["Principled BSDF"]
    v = _bruit(t, echelle, sorte="ShaderNodeTexVoronoi")
    v.feature = "DISTANCE_TO_EDGE"
    tord = _bruit(t, 3.0, 3)
    ajout = t.nodes.new("ShaderNodeVectorMath")
    ajout.operation = "MULTIPLY_ADD"
    ajout.inputs[1].default_value = (0.35, 0.35, 0.35)
    c = t.nodes.new("ShaderNodeTexCoord")
    t.links.new(tord.outputs["Color"], ajout.inputs[0])
    t.links.new(c.outputs["Object"], ajout.inputs[2])
    t.links.new(ajout.outputs[0], v.inputs["Vector"])
    coul = TEINTES[teinte]
    r = _rampe(t, v.outputs["Distance"], [(0.0, tuple(0.6 * x + 0.4 for x in coul)), (large * 0.4, coul), (large * 0.8, tuple(x * 0.03 for x in coul)), (large, (0, 0, 0))])
    ou = _rampe(t, _bruit(t, 1.3, 1).outputs[0], [(0.42, (0, 0, 0)), (0.56, (1, 1, 1))]).outputs["Color"]
    t.links.new(_melange(t, r.outputs["Color"], ou, 1.0, "MULTIPLY"), p.inputs["Emission Color"])
    p.inputs["Emission Strength"].default_value = force
    _mats[cle] = m
    return m


# --- Formes ----------------------------------------------------------------------------------------------------------

def _objet(maillage, mat, nom="piece", lisse=None):
    o = bpy.data.objects.new(nom, maillage)
    bpy.context.scene.collection.objects.link(o)
    if mat:
        o.data.materials.append(matiere(mat) if isinstance(mat, str) else mat)
    if lisse:
        for f in maillage.polygons:
            f.use_smooth = True
        maillage.set_sharp_from_angle(angle=math.radians(lisse))
    return o


def chanfrein(o, large=0.02, seg=2):
    b = o.modifiers.new("chanfrein", "BEVEL")
    b.width = large
    b.segments = seg
    b.limit_method = "ANGLE"
    b.angle_limit = math.radians(32)
    return o


def pose(o, at=(0, 0, 0), tourne=(0, 0, 0), taille=1.0):
    """Place un objet ou une liste ; tourne en degrés (X penche, Y roule dans l'image, Z pivote)."""
    objets = o if isinstance(o, (list, tuple)) else [o]
    s = Matrix.Scale(taille, 4) if isinstance(taille, (int, float)) else Matrix.Diagonal((*taille, 1))
    m = Matrix.Translation(at) @ Euler([math.radians(a) for a in tourne], "YXZ").to_matrix().to_4x4() @ s
    for x in objets:
        x.matrix_world = m @ x.matrix_world
    return o


def ebreche(contour, n=3, creux=0.035, tremble=0.006):
    """Le contour d'une pièce qui a servi : tremblé, avec quelques entailles."""
    pts = []
    k = len(contour)
    longs = [(Vector(contour[(i + 1) % k]) - Vector(contour[i])).length for i in range(k)]
    choix = set(R.choices(range(k), weights=longs, k=n)) if n else set()
    for i, a in enumerate(contour):
        a, b = Vector(a), Vector(contour[(i + 1) % k])
        pts.append(a + Vector((R.uniform(-1, 1), R.uniform(-1, 1))) * tremble)
        if i in choix and longs[i] > creux * 4:
            d = (b - a).normalized()
            dedans = Vector((d.y, -d.x))
            aire = sum(contour[j][0] * contour[(j + 1) % k][1] - contour[(j + 1) % k][0] * contour[j][1] for j in range(k))
            if aire > 0:
                dedans = -dedans
            q = a.lerp(b, R.uniform(0.25, 0.75))
            c = creux * R.uniform(0.6, 1.2)
            pts += [q - d * c * R.uniform(0.6, 1.3), q + dedans * c, q + d * c * R.uniform(0.6, 1.3)]
    return pts


def arrondi(contour, seuil=138, tours=2):
    """Les angles très ouverts d'un contour sont une courbe dessinée à gros traits : on la lisse ; les coins francs restent."""
    pts = [Vector(p) for p in contour]
    for _ in range(tours):
        neuf, k = [], len(pts)
        for i, b in enumerate(pts):
            a, c = pts[i - 1], pts[(i + 1) % k]
            u, v = a - b, c - b
            if min(u.length, v.length) > 0.03 and math.degrees(u.angle(v)) > seuil and math.degrees(u.angle(v)) < 176:
                neuf += [b + u * 0.25, b + v * 0.25]
            else:
                neuf.append(b)
        pts = neuf
    return pts


def graver(o, epais, retrait, large=0.028, creux=0.020):
    """Filet gravé en V qui suit le bord, sur la face tournée vers nous ; il se pose après le chanfrein."""
    from shapely.geometry import Polygon
    m = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bm = bmesh.new()
    bm.from_mesh(m)
    face = [f for f in bm.faces if f.normal.y < -0.99 and f.calc_center_median().y < -epais * 0.4]
    if len(face) == 1 and not (contour := Polygon([(v.co.x, v.co.z) for v in face[0].verts])).buffer(-retrait - large).is_empty:
        y = sum(v.co.y for v in face[0].verts) / len(face[0].verts)
        bords = [list(face[0].edges)]
        for r, prof in ((retrait, 0), (retrait + large / 2, creux), (retrait + large, 0)):
            rangs = []
            forme = contour.buffer(-r, join_style="mitre", mitre_limit=2).simplify(0.004)
            for g in getattr(forme, "geoms", [forme]):
                if g.area > 0.002:
                    v = [bm.verts.new((a, y + prof, b)) for a, b in list(g.exterior.coords)[:-1]]
                    rangs += [bm.edges.new((v[k - 1], v[k])) for k in range(len(v))]
            bords.append(rangs)
        bmesh.ops.delete(bm, geom=face, context="FACES_ONLY")
        for k, b in enumerate(bords):
            bmesh.ops.triangle_fill(bm, edges=b + (bords[k + 1] if k < 3 else []), use_beauty=True, normal=(0, -1, 0))
        bmesh.ops.dissolve_limit(bm, angle_limit=0.01, verts=bm.verts, edges=bm.edges)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(m)
    bm.free()
    o.modifiers.clear()
    o.data = m
    return o


def plaque(contour, epais=0.14, mat="fer", bord=0.022, use=2, trous=(), grave=None):
    """Pièce découpée : contour (x, z), épaisseur en Y, bords abattus. Grande et de matière forgée, elle porte un filet gravé."""
    c = arrondi(ebreche(contour, use) if use else contour)
    courbe = bpy.data.curves.new("c", "CURVE")
    courbe.dimensions = "2D"
    courbe.fill_mode = "BOTH"
    courbe.extrude = epais / 2
    for pts in (c, *trous):
        s = courbe.splines.new("POLY")
        s.points.add(len(pts) - 1)
        for p, q in zip(s.points, pts):
            p.co = (q[0], q[1], 0, 1)
        s.use_cyclic_u = True
    tmp = bpy.data.objects.new("c", courbe)
    bpy.context.scene.collection.objects.link(tmp)
    m = bpy.data.meshes.new_from_object(tmp.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(tmp)
    bm = bmesh.new()
    bm.from_mesh(m)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.dissolve_limit(bm, angle_limit=0.01, verts=bm.verts, edges=bm.edges)
    bmesh.ops.rotate(bm, verts=bm.verts, matrix=Matrix.Rotation(math.pi / 2, 3, "X"))
    bm.to_mesh(m)
    bm.free()
    m.materials.clear()
    o = chanfrein(_objet(m, mat), bord)
    k = len(contour)
    aire = abs(sum(contour[j][0] * contour[(j + 1) % k][1] - contour[(j + 1) % k][0] * contour[j][1] for j in range(k))) / 2
    demi = 2 * aire / max(sum((Vector(contour[(j + 1) % k]) - Vector(contour[j])).length for j in range(k)), 1e-3)
    if grave is None:
        grave = not trous and demi > 0.13 and mat in ("fer", "acier", "sombre", "rouille", "laiton", "obsidienne")
    if grave:
        graver(o, epais, min(0.055, demi * 0.26))
    o.data.shade_smooth()
    o.data.set_sharp_from_angle(angle=math.radians(24))
    return o


def lame(longueur=1.6, large=0.22, epais=0.07, mat="acier", courbe=0.0, pointe=0.35, dents=0, gorge=True):
    """Lame à deux plans, de l'origine vers +Z ; courbe > 0 : le fil avance vers +X en montant."""
    bm = bmesh.new()
    n = 22
    rangs = []
    entailles = {R.randint(4, n - 5) for _ in range(2)}
    for i in range(n + 1):
        t = i / n
        demi = large / 2 * min(1, max(0.0, (1 - t) / pointe) ** 0.72) if t > 1 - pointe else large / 2
        z = t * longueur
        x = courbe * t * t * longueur
        droite = demi * (0.80 if i in entailles else 1) + (0.10 * large if dents and i % 2 and t < 1 - pointe else 0)
        gauche = demi * (0.86 if (i + 2) in entailles else 1)
        e = epais / 2 * min(1, demi / (large / 2) + 0.12)
        g = e * (0.62 if gorge and t < 1 - pointe * 0.9 else 1.0)
        rangs.append([bm.verts.new(v) for v in ((x - gauche, 0, z), (x - gauche * 0.34, -e, z), (x, -g, z), (x + droite * 0.34, -e, z), (x + droite, 0, z), (x + droite * 0.34, e, z), (x - gauche * 0.34, e, z))])
    for a, b in zip(rangs, rangs[1:]):
        for k in range(7):
            bm.faces.new((a[k], a[(k + 1) % 7], b[(k + 1) % 7], b[k]))
    bm.faces.new(rangs[0])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    m = bpy.data.meshes.new("lame")
    bm.to_mesh(m)
    bm.free()
    return _objet(m, mat)


def tour(profil, mat="fer", cotes=40, lisse=35, bord=0.0):
    """Pièce tournée autour de Z : profil (rayon, z) de bas en haut."""
    if lisse is None and cotes >= 10:  # tournée au tour, pas taillée : ronde ; moins de dix pans, c'est voulu
        cotes, lisse = 48, 35
    bm = bmesh.new()
    rangs = []
    for r, z in profil:
        rangs.append([bm.verts.new((r * math.cos(2 * math.pi * k / cotes), r * math.sin(2 * math.pi * k / cotes), z)) for k in range(cotes)] if r > 1e-4 else [bm.verts.new((0, 0, z))])
    for a, b in zip(rangs, rangs[1:]):
        for k in range(cotes):
            if len(a) == 1 and len(b) == 1:
                continue
            if len(a) == 1:
                bm.faces.new((a[0], b[(k + 1) % cotes], b[k]))
            elif len(b) == 1:
                bm.faces.new((a[k], a[(k + 1) % cotes], b[0]))
            else:
                bm.faces.new((a[k], a[(k + 1) % cotes], b[(k + 1) % cotes], b[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    m = bpy.data.meshes.new("tour")
    bm.to_mesh(m)
    bm.free()
    o = _objet(m, mat, lisse=lisse)
    if bord:
        chanfrein(o, bord)
    return o


def anneau(rayon=0.7, coupe=((-0.1, -0.08), (0.1, -0.08), (0.1, 0.08), (-0.1, 0.08)), mat="fer", de=0, a=360, bord=0.02, use=0.0):
    """Cercle dans le plan de l'image ; coupe (rayon, y) de la section ; de..a en degrés, 0 = droite, sens inverse des aiguilles."""
    plein = abs(a - de) >= 359.9
    n = max(int(abs(a - de) / 5), 4)
    bm = bmesh.new()
    rangs = []
    for i in range(n if plein else n + 1):
        t = math.radians(de + (a - de) * i / n)
        u = 1 + R.uniform(-use, use)
        rangs.append([bm.verts.new(((rayon + r * u) * math.cos(t), y, (rayon + r * u) * math.sin(t))) for r, y in coupe])
    k = len(coupe)
    for i in range(n):
        p, q = rangs[i], rangs[(i + 1) % len(rangs)]
        for j in range(k):
            bm.faces.new((p[j], p[(j + 1) % k], q[(j + 1) % k], q[j]))
    if not plein:
        bm.faces.new(rangs[0])
        bm.faces.new(rangs[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    m = bpy.data.meshes.new("anneau")
    bm.to_mesh(m)
    bm.free()
    return chanfrein(_objet(m, mat, lisse=30), bord)


def tube(points, rayon=0.05, mat="fer", cotes=10, effile=None, lisse=True):
    """Barre le long d'un chemin ; effile : rayon relatif à chaque point."""
    c = bpy.data.curves.new("t", "CURVE")
    c.dimensions = "3D"
    c.bevel_depth = rayon
    c.bevel_resolution = max(cotes // 4, 1)
    c.use_fill_caps = True
    s = c.splines.new("BEZIER" if lisse else "POLY")
    if lisse:
        s.bezier_points.add(len(points) - 1)
        for k, (b, p) in enumerate(zip(s.bezier_points, points)):
            b.co = p
            b.handle_left_type = b.handle_right_type = "AUTO"
            b.radius = effile[k] if effile else 1
    else:
        s.points.add(len(points) - 1)
        for k, (b, p) in enumerate(zip(s.points, points)):
            b.co = (*p, 1)
            b.radius = effile[k] if effile else 1
    tmp = bpy.data.objects.new("t", c)
    bpy.context.scene.collection.objects.link(tmp)
    m = bpy.data.meshes.new_from_object(tmp.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(tmp)
    m.materials.clear()
    return _objet(m, mat, lisse=40)


def bloc(x, y, z, mat="fer", bord=0.03):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        v.co = Vector((v.co.x * x, v.co.y * y, v.co.z * z)) + Vector((R.uniform(-1, 1), R.uniform(-1, 1), R.uniform(-1, 1))) * min(x, y, z) * 0.02
    m = bpy.data.meshes.new("bloc")
    bm.to_mesh(m)
    bm.free()
    return chanfrein(_objet(m, mat), bord)


def boule(r=0.3, mat="fer", ecrase=(1, 1, 1), facettes=False, sub=4):
    bm = bmesh.new()
    if facettes:
        bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=r)
        for v in bm.verts:
            v.co *= R.uniform(0.84, 1.12)
    else:
        bmesh.ops.create_uvsphere(bm, u_segments=40, v_segments=24, radius=r)
    for v in bm.verts:
        v.co = Vector((v.co.x * ecrase[0], v.co.y * ecrase[1], v.co.z * ecrase[2]))
    m = bpy.data.meshes.new("boule")
    bm.to_mesh(m)
    bm.free()
    return _objet(m, mat, lisse=None if facettes else 40)


def cristal(long=0.7, large=0.24, mat="canal", pans=6, bas=0.28):
    """Cristal taillé, de l'origine vers +Z ; pointe en haut, talon court."""
    mat = charge(mat) if isinstance(mat, str) and mat in TEINTES else mat
    bm = bmesh.new()
    r = large / 2
    haut = [bm.verts.new((r * 0.92 * R.uniform(0.85, 1.1) * math.cos(2 * math.pi * k / pans), r * 0.92 * R.uniform(0.85, 1.1) * math.sin(2 * math.pi * k / pans), long * R.uniform(0.60, 0.72))) for k in range(pans)]
    mil = [bm.verts.new((r * 1.12 * math.cos(2 * math.pi * k / pans), r * 1.12 * math.sin(2 * math.pi * k / pans), long * bas * R.uniform(0.85, 1.15))) for k in range(pans)]
    p, q = bm.verts.new((0, 0, long)), bm.verts.new((0, 0, 0))
    for k in range(pans):
        j = (k + 1) % pans
        bm.faces.new((haut[k], haut[j], p))
        bm.faces.new((mil[k], mil[j], haut[j], haut[k]))
        bm.faces.new((q, mil[j], mil[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    m = bpy.data.meshes.new("cristal")
    bm.to_mesh(m)
    bm.free()
    return _objet(m, mat)


def rivet(at, r=0.045, mat="fer", vers=(0, -1, 0)):
    o = tour([(r * 1.25, 0), (r * 1.2, r * 0.3), (r * 0.85, r * 0.75), (r * 0.4, r * 1.0), (0, r * 1.05)], mat, 14)
    o.matrix_world = Matrix.Translation(at) @ Vector(vers).to_track_quat("Z", "Y").to_matrix().to_4x4()
    return o


def rivets(rayon, n, y=-0.1, r=0.04, mat="fer", de=0):
    return [rivet((rayon * math.cos(math.radians(de + 360 * k / n)), y, rayon * math.sin(math.radians(de + 360 * k / n))), r, mat) for k in range(n)]


def roue(rayon=0.8, dents=12, haut=0.16, epais=0.22, trou=0.5, mat="fer", penche=0.25):
    """Roue dentée à dents trapues ; trou : part vide au centre."""
    c = []
    for k in range(dents):
        a0 = 360 * k / dents
        pas = 360 / dents
        for da, r in ((0.05, rayon - haut), (0.05 + 0.13 * penche * 4, rayon), (0.47 - 0.13 * penche, rayon), (0.52, rayon - haut)):
            t = math.radians(a0 + da * pas)
            c.append((r * math.cos(t), r * math.sin(t)))
    vide = [[(trou * rayon * math.cos(2 * math.pi * k / 40), -trou * rayon * math.sin(2 * math.pi * k / 40)) for k in range(40)]] if trou else []
    return plaque(c, epais, mat, 0.022, 3, vide)


def runes(rayon, n, mat, y=-0.12, h=0.09, de=0, a=360, trait=0.013):
    """Signes du Banc gravés en cercle : trois barres au plus, jamais deux fois les mêmes de suite."""
    out = []
    formes = [[(0, 0, 0, 1), (0, 1, .6, .6)], [(0, 0, 0, 1), (0, .5, .6, 0)], [(0, 0, .5, 1), (.5, 1, .9, 0)], [(0, 1, .7, 1), (.35, 1, .35, 0)], [(0, 0, 0, 1), (.7, 0, .7, 1), (0, .5, .7, .8)], [(0, .5, .5, 1), (.5, 1, .9, .5), (.9, .5, .5, 0)]]
    for k in range(n):
        t = math.radians(de + (a - de) * (k + 0.5) / n)
        f = formes[R.randrange(len(formes))]
        for x0, z0, x1, z1 in f:
            o = tube([((x0 - 0.35) * h, 0, (z0 - 0.5) * h), ((x1 - 0.35) * h, 0, (z1 - 0.5) * h)], trait, mat, 4, lisse=False)
            o.matrix_world = Matrix.Translation((rayon * math.cos(t), y, rayon * math.sin(t))) @ Matrix.Rotation(-(t - math.pi / 2), 4, "Y")
            out.append(o)
    return out


def chaine(points, r=0.07, fil=0.024, mat="fer"):
    """Maillons alternés le long d'un chemin."""
    out = []
    chemin = [Vector(p) for p in points]
    longs = [(b - a).length for a, b in zip(chemin, chemin[1:])]
    pas = r * 1.75
    d, k = 0.0, 0
    total = sum(longs)
    while d < total:
        reste, i = d, 0
        while i < len(longs) - 1 and reste > longs[i]:
            reste -= longs[i]
            i += 1
        u = (chemin[i + 1] - chemin[i]).normalized()
        p = chemin[i] + u * reste
        pts = [(r * 1.25 * math.cos(t), 0, r * 0.72 * math.sin(t)) for t in (2 * math.pi * j / 10 for j in range(11))]
        o = tube(pts, fil, mat, 6)
        o.matrix_world = Matrix.Translation(p) @ u.to_track_quat("X", "Z").to_matrix().to_4x4() @ Matrix.Rotation(math.pi / 2 * (k % 2) + 0.35, 4, "X")
        out.append(o)
        d += pas
        k += 1
    return out


def poignee(long=0.42, garde=0.5, mat_garde="laiton", r=0.045):
    """Poignée d'épée sous l'origine : garde, cuir, pommeau."""
    g = [bloc(garde, 0.13, 0.085, mat_garde, 0.02), tube([(0, 0, 0), (0, 0, -long)], r, "cuir", 12), boule(r * 1.75, mat_garde)]
    g[2].location = (0, 0, -long - r)
    for k in range(5):
        a = anneau(r * 1.02, ((-0.012, -0.012), (0.014, -0.012), (0.014, 0.012), (-0.012, 0.012)), "cuir", bord=0.004)
        a.matrix_world = Matrix.Translation((0, 0, -0.07 - k * (long - 0.1) / 5)) @ Matrix.Rotation(math.radians(80), 4, "X")
        g.append(a)
    for s in (-1, 1):
        b = boule(0.055, mat_garde)
        b.location = (s * garde / 2, 0, 0)
        g.append(b)
    bpy.context.view_layer.update()
    return g


def modele(chemin, garder=None, taille=2.0, eclaircir=1.0):
    """Vrai modèle du jeu, recentré et mis à l'échelle ; garder : noms des objets utiles."""
    avant = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(REPO, chemin))
    bpy.context.view_layer.update()
    neufs = [o for o in bpy.data.objects if o not in avant]
    mailles = [o for o in neufs if o.type == "MESH" and not o.name.startswith("Icosphere") and (garder is None or any(o.name.startswith(g) for g in garder))]
    for o in mailles:
        w = o.matrix_world.copy()
        o.parent = None
        for md in list(o.modifiers):
            o.modifiers.remove(md)
        o.matrix_world = w
    for o in neufs:
        if o not in mailles:
            bpy.data.objects.remove(o)
    pts = [o.matrix_world @ v.co for o in mailles for v in o.data.vertices]
    lo = Vector([min(p[i] for p in pts) for i in range(3)])
    hi = Vector([max(p[i] for p in pts) for i in range(3)])
    s = taille / max(hi - lo)
    m = Matrix.Scale(s, 4) @ Matrix.Translation(-(lo + hi) / 2)
    for o in mailles:
        o.matrix_world = m @ o.matrix_world
        for ms in o.material_slots:
            for n in (ms.material.node_tree.nodes if ms.material and ms.material.node_tree else ()):
                if n.type == "BSDF_PRINCIPLED" and eclaircir != 1.0:
                    e = n.inputs["Base Color"]
                    if e.is_linked:
                        s0 = e.links[0].from_socket
                        t = ms.material.node_tree
                        g = t.nodes.new("ShaderNodeMix")
                        g.data_type = "RGBA"
                        g.blend_type = "MULTIPLY"
                        g.inputs[0].default_value = 1
                        g.inputs[7].default_value = (eclaircir, eclaircir, eclaircir, 1)
                        g.clamp_result = False
                        t.links.new(s0, g.inputs[6])
                        t.links.new(g.outputs[2], e)
    return mailles


def copie(objets):
    out = []
    for o in objets:
        c = o.copy()
        bpy.context.scene.collection.objects.link(c)
        out.append(c)
    return out


def teindre(objets, mat):
    mat = matiere(mat) if isinstance(mat, str) else mat
    for o in objets:
        if o.data.users > 1:
            o.data = o.data.copy()
        o.data.materials.clear()
        o.data.materials.append(mat)
    return objets


# --- Lumière et prise de vue --------------------------------------------------------------------------------------------

def lampe(at, force, couleur, taille=1.0, vise=(0, 0, 0)):
    l = bpy.data.lights.new("l", "AREA")
    l.energy = force
    l.color = couleur
    l.size = taille
    o = bpy.data.objects.new("l", l)
    bpy.context.scene.collection.objects.link(o)
    o.location = at
    o.rotation_euler = (Vector(vise) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    return o


def lueur(at, teinte, force=14, taille=0.25):
    """L'énergie éclaire le fer : une lampe à sa couleur, là où elle sort."""
    l = bpy.data.lights.new("e", "POINT")
    l.energy = force
    l.color = TEINTES[teinte]
    l.shadow_soft_size = taille
    o = bpy.data.objects.new("e", l)
    bpy.context.scene.collection.objects.link(o)
    o.location = at
    return o


def _peau(o, dep):
    m = o.evaluated_get(dep).data
    pas = max(len(m.vertices) // 600, 1)
    return [m.vertices[k].co.copy() for k in range(0, len(m.vertices), pas)]


def photographier(sortie, px=512, passes=16, remplit=0.82, focale=110):
    """La même mise en lumière pour toutes : forge en haut à gauche, nuit froide derrière à droite."""
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.samples = passes
    s.cycles.use_denoising = True
    s.cycles.max_bounces = 4
    s.cycles.seed = 7
    s.render.film_transparent = True
    s.render.resolution_x = s.render.resolution_y = px
    s.view_settings.view_transform = "Raw"
    w = bpy.data.worlds.new("w")
    s.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.42, 0.46, 0.58, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.20
    lampe((-2.4, -2.2, 3.8), 330, (1.0, 0.93, 0.82), 0.9)
    lampe((3.2, 1.6, 1.4), 420, (0.55, 0.70, 1.0), 0.8)
    lampe((-3.0, 2.0, -0.6), 150, (0.75, 0.80, 1.0), 1.0)
    lampe((1.5, -4.0, -2.0), 22, (0.95, 0.85, 0.75), 2.5)
    cam = bpy.data.cameras.new("cam")
    c = bpy.data.objects.new("cam", cam)
    s.collection.objects.link(c)
    s.camera = c
    cam.lens = focale  # courte : l'objet vient vers nous
    cam.sensor_width = 36
    d = CADRE * cam.lens / cam.sensor_width
    haut = math.radians(9)
    c.location = (0, -d * math.cos(haut), d * math.sin(haut))
    c.rotation_euler = (-c.location).to_track_quat("-Z", "Y").to_euler()
    v = bpy.context.view_layer
    v.use_pass_z = v.use_pass_normal = v.use_pass_object_index = v.use_pass_emit = True
    v.update()
    from bpy_extras.object_utils import world_to_camera_view
    # Cadrage : tous les objets occupent la même part de l'image, au milieu
    dep = bpy.context.evaluated_depsgraph_get()
    for _ in range(3):
        vus = [world_to_camera_view(s, c, o.matrix_world @ Vector(q)) for o in s.collection.all_objects if o.type == "MESH" and not o.get("hors_cadre") for q in _peau(o, dep)]
        x0, x1, y0, y1 = min(q.x for q in vus), max(q.x for q in vus), min(q.y for q in vus), max(q.y for q in vus)
        f = max(x1 - x0, y1 - y0) / remplit
        cam.shift_x += ((x0 + x1) / 2 - 0.5)
        cam.shift_y += ((y0 + y1) / 2 - 0.5)
        cam.lens /= f
        cam.shift_x /= f
        cam.shift_y /= f
        v.update()
    k = 1
    for o in s.collection.all_objects:
        if o.type == "MESH":
            o.pass_index = k
            k += 1
    v.update()
    points = {}
    for nom, liste in ancres.items():
        for o, p in liste:
            q = world_to_camera_view(s, c, o.matrix_world @ p if o else p)
            points.setdefault(nom, []).append([q.x, 1 - q.y])
    f = s.render.image_settings
    if hasattr(f, "media_type"):
        f.media_type = "MULTI_LAYER_IMAGE"
    f.file_format = "OPEN_EXR_MULTILAYER"
    f.color_depth = "16"
    f.exr_codec = "ZIP"
    s.render.filepath = sortie
    bpy.ops.render.render(write_still=True)
    return points

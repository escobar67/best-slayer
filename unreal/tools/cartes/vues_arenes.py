#!/usr/bin/env python3
"""Sources des vues d'arènes : les vrais décors du jeu, sans personnage, caméra basse, un seul point fort, un premier plan habité.

    python3 unreal/tools/cartes/vues_arenes.py SORTIE [fonderie|duel|radome …] [--taille 1600x667] [--ech 96]

Fonderie et grande cour du duel : modules, poses, matières et lumières de arena/fonderie/preview.py.
Radôme : géométrie écrite par le code du jeu (arena/radome/placements.cpp), modules GLB et textures d'assets, soleil et ciel de arena_radome.json.
La Cour des Astres garde ses rendus de chantier (voir SOURCES dans arenes.py).
"""
import json
import math
import os
import subprocess
import sys
import tempfile

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.normpath(os.path.join(ICI, "..", "..", ".."))
# vue : œil et cible (x est, z sud, hauteur ; mètres), champ en largeur
VUES = {
    "fonderie": ((-2.6, -5.2, 1.0), (.4, -26, 4.8), 84),
    "duel": ((2.4, -21.6, 2.35), (.0, 11, 3.9), 78),
    "radome": ((-14.5, 14.5, 1.0), (4, -64, 19.5), 95),
}


def poser(sc, oeil, cible, champ, taille):
    import bpy
    from mathutils import Vector
    e, c = (Vector((-p[1], -p[0], p[2])) for p in (oeil, cible))
    cam = bpy.data.cameras.new("vue")
    cam.sensor_width, cam.angle, cam.clip_end = 36, math.radians(champ), 6000
    o = bpy.data.objects.new("vue", cam)
    sc.collection.objects.link(o)
    sc.camera = o
    d = (c - e).normalized()
    o.location, o.rotation_mode, o.rotation_quaternion = e, "QUATERNION", d.to_track_quat("-Z", "Y")
    sc.render.resolution_x, sc.render.resolution_y = taille
    return e, d, d.cross(Vector((0, 0, 1))).normalized()


def cycles(sc, ech):
    sc.render.engine = "CYCLES"
    c = sc.cycles
    c.samples, c.use_denoising, c.denoiser = ech, True, "OPENIMAGEDENOISE"
    c.max_bounces, c.diffuse_bounces, c.glossy_bounces, c.transparent_max_bounces = 4, 3, 2, 12
    c.caustics_reflective = c.caustics_refractive = False
    c.sample_clamp_indirect = 3.0


def fosse(preview, sc):
    """Le cercle central du duel, ses deux herses, ses quatre braseros et le mur bas : mêmes cotes que FBSDebordementLayout (BSDebordementLayout.cpp)."""
    import random

    import bmesh
    import bpy
    from mathutils import Matrix, Vector
    k = preview.court["layout"]
    pieces, lampes = {}, []

    def boite(mat, taille, centre, repere, tours=0):
        """Boîte (long, haut, profond en mètres) dans le repère (x, z, degrés) ; tours : prisme à autant de pans."""
        lx, h, lz = taille
        gx, gz, deg = repere
        deg += .4  # une face pile dans l'axe n'a pas de tangente : sa pierre sortirait noire
        c, s_ = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        if tours:
            bas, haut = lx, lz
            pts = [(q * math.cos(2 * math.pi * (i + .5) / tours), y, q * math.sin(2 * math.pi * (i + .5) / tours)) for y, q in ((-h / 2, bas), (h / 2, haut)) for i in range(tours)]
            faces = [(i, (i + 1) % tours, tours + (i + 1) % tours, tours + i) for i in range(tours)] + [tuple(range(tours))[::-1], tuple(range(tours, 2 * tours))]
        else:
            b = min(.035, lx * .2, h * .2, lz * .2)  # arêtes abattues : la pierre accroche la lune
            pts, faces = [], []
            for y, d in ((-h / 2, 0), (h / 2 - b, 0), (h / 2, b)):
                pts += [(sx * (lx / 2 - d), y, sz * (lz / 2 - d)) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            faces = [(4 * j + i, 4 * j + (i + 1) % 4, 4 * j + 4 + (i + 1) % 4, 4 * j + 4 + i) for j in (0, 1) for i in range(4)] + [(3, 2, 1, 0), (8, 9, 10, 11)]
        v, f, uv = pieces.setdefault(mat, ([], [], []))
        n0, saut = len(v), random.Random(len(f)).random() * 9
        monde = []
        for x, y, z in pts:
            x, y, z = x + centre[0], y + centre[1], z + centre[2]
            wx, wz = gx + x * c + z * s_, gz - x * s_ + z * c
            monde.append((-wz, -wx, y))
        v += monde
        for q in faces:
            f.append([n0 + i for i in q])
            a, b_, d = (Vector(monde[i]) for i in q[:3])
            n = (b_ - a).cross(d - b_).normalized()
            u = Vector((0, 0, 1)).cross(n)
            u = u.normalized() if u.length > .1 else Vector((1, 0, 0))
            w = n.cross(u)
            uv += [(Vector(monde[i]).dot(u) + saut, Vector(monde[i]).dot(w) + saut) for i in q]

    def mur(a, b, lourd):
        long = math.dist(a, b)
        o = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, math.degrees(math.atan2(-(b[1] - a[1]), b[0] - a[0])))
        e = k["wall_thickness"]
        if lourd:
            boite("PierreTaille", (long + .12, .85, e * 1.6), (0, .425, 0), o)
            boite("Acier", (long + .2, .14, e * 1.9), (0, .92, 0), o)
            boite("PierreSale", (long + .14, .2, e * 2), (0, .1, 0), o)
            return
        vis = k["visible_height"]
        boite("Acier", (long, .45, e), (0, .225, 0), o)
        for y in (vis * .62, vis):
            boite("Rouille", (long, .09, .12), (0, y, 0), o)
        n = max(1, int(long / 1.1))
        for i in range(n + 1):
            boite("Rouille", (.07, vis - .45, .07), (-long / 2 + long * i / n, .45 + (vis - .45) / 2, 0), o)

    def herse(x, z, large):
        o, vis = (x, z, 90), k["visible_height"]
        h, poteau = vis + 1.1, vis + 1.6
        n = max(3, int(large / .34))
        for i in range(n + 1):
            u = -large / 2 + .12 + (large - .24) * i / n
            boite("Rouille", (.12, h, .12), (u, h / 2, 0), o)
            boite("Rouille", (.1, .3, .01), (u, h + .15, 0), o, 4)
        for y in (.3, .78):
            boite("Rouille", (large - .1, .16, .18), (0, h * y, 0), o)
        for s in (-1, 1):
            u = s * (large / 2 + .28)
            boite("Acier", (.75, .4, .95), (u, .2, 0), o)
            boite("PierreTaille", (.48, poteau, .7), (u, poteau / 2, 0), o)
            boite("Acier", (.66, .26, .86), (u, poteau + .13, 0), o)
        boite("Rouille", (large + 1.1, .3, .55), (0, poteau + .1, 0), o)
        lampes.append((x, z, poteau - .2, k["breach_color"], 60))

    ray, n = k["pit_radius"], k["ring_segments"]
    ouvert, envergure = math.asin(k["pit_gap_width"] / 2 / ray), 0
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        m = (a0 + a1) / 2
        d = min(abs(math.remainder(m, 2 * math.pi)), abs(math.remainder(m - math.pi, 2 * math.pi)))
        if d <= ouvert:
            envergure = max(envergure, d + math.pi / n)
            continue
        p0, p1 = ((math.cos(a) * ray, math.sin(a) * ray) for a in (a0, a1))
        mur(p0, p1, True)
        if i % k["pit_pier_every"] == 0:
            l, h, p = k["pit_pier"]
            o = (*p0, -math.degrees(a0))
            boite("PierreTaille", (p, h, l), (0, h / 2, 0), o)
            boite("Acier", (p + .14, .12, l + .14), (0, h + .06, 0), o)
            boite("Acier", (l * .62, .3, .02), (0, h + .27, 0), o, 4)
    for s in (-1, 1):
        herse(ray * math.cos(envergure) * s, 0, 2 * ray * math.sin(envergure) + .3)
    for s in (-1, 1):
        z = abs(k["gaps_z"][0]) * s
        g = k["gap_width"] / 2
        mur((0, s * ray), (0, z - s * g), False)
        mur((0, z + s * g), (0, s * 40), False)
        herse(0, z, k["gap_width"])
    flamme = next(o for o in bpy.data.objects if o.name.split(".")[0] == "flamme")
    for j in range(4):
        a = math.pi * (j + .5) / 2
        x, z = math.cos(a) * (ray + 1.4), math.sin(a) * (ray + 1.4)
        o = (x, z, 45)
        boite("PierreTaille", (1.15, .22, 1.15), (0, .11, 0), o)
        for mat, bas, h, haut, y, t in (("PierreTaille", .36, .5, .28, .47, 8), ("Rouille", .34, .36, .68, .88, 10), ("Acier", .74, .08, .74, 1.10, 10), ("Braise", .6, .1, .42, 1.16, 7)):
            boite(mat, (bas, h, haut), (0, y, 0), o, t)
        for tour in (20, 110):
            f = bpy.data.objects.new("FeuDuel", flamme.data)
            f.matrix_world = Matrix.Translation((-z, -x, 1.12)) @ Matrix.Rotation(math.radians(tour), 4, "Z") @ Matrix.Diagonal((1.0, 1.0, 1.15, 1))
            f.visible_shadow = False
            sc.collection.objects.link(f)
        lampes.append((x, z, 1.9, "#FF8A3C", 300))
    lampes.append((5, -33, 7, "#9DB2C6", 16000))  # le parapet qui nous fait face ne reçoit ni lune ni feu
    for mat, (v, f, uv) in pieces.items():
        me = bpy.data.meshes.new("Duel" + mat)
        me.from_pydata(v, [], f)
        for nom, val in (("UVMap", None), ("UVMap.001", (.95, .25)), ("UVMap.002", (.85, .55))):
            c = me.uv_layers.new(name=nom)
            c.data.foreach_set("uv", [q for p in uv for q in p] if val is None else val * len(me.loops))
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(me)
        bm.free()
        me.materials.append(preview.material(mat))
        o = bpy.data.objects.new("Duel" + mat, me)
        sc.collection.objects.link(o)
    for x, z, y, teinte, w in lampes:
        li = bpy.data.lights.new("l", "POINT")
        li.energy, li.color, li.shadow_soft_size = w, preview.rgb(teinte), .25
        o = bpy.data.objects.new("l", li)
        o.location = (-z, -x, y)
        o.visible_camera = False
        sc.collection.objects.link(o)


def vitraux(sc):
    """Verrières éclairées du dedans et sans carreau manquant : la baie se lit d'un coup d'œil."""
    import bpy
    m = bpy.data.materials.new("VitrailAllume")
    m.use_nodes = True
    t = m.node_tree
    g, b, r, e = (t.nodes.new("ShaderNode" + n) for n in ("NewGeometry", "TexVoronoi", "ValToRGB", "Emission"))
    b.inputs["Scale"].default_value = 1.6
    t.links.new(g.outputs["Position"], b.inputs["Vector"])
    t.links.new(b.outputs["Color"], r.inputs["Fac"])
    r.color_ramp.elements[0].position, r.color_ramp.elements[1].position = .25, .85
    r.color_ramp.elements[0].color, r.color_ramp.elements[1].color = (.42, .13, .025, 1), (1.0, .50, .14, 1)
    t.links.new(r.outputs[0], e.inputs[0])
    e.inputs[1].default_value = VITRAIL
    t.links.new(e.outputs[0], t.nodes["Material Output"].inputs[0])
    for o in list(sc.collection.objects):
        if o.name.startswith("P_verriere"):
            for s in o.material_slots:
                if s.material and s.material.name in ("F_Vitre", "F_VitreMi", "F_VitreSale", "F_Vide"):
                    s.link, s.material = "OBJECT", m


VITRAIL = 1.7


def fonderie(sortie, nom, vue, taille, ech):
    import bpy
    sys.path.insert(0, os.path.join(ICI, "..", "arena", "fonderie"))
    sys.argv = [sys.argv[0]] + ["--debordement"] * (nom == "duel")
    import preview
    preview.CHAMP = vue[2]
    sc, grains, _ = preview.build_scene()
    if nom == "duel":
        fosse(preview, sc)
        vitraux(sc)
    cycles(sc, ech)
    if hasattr(sc.render.image_settings, "media_type"):
        sc.render.image_settings.media_type = "MULTI_LAYER_IMAGE"
    sc.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
    sc.view_layers[0].use_pass_z = True
    e, d, r = poser(sc, *vue, taille)
    preview.place_grains(sc, grains, e, d, r)
    exr = os.path.join(tempfile.mkdtemp(), "v.exr")
    sc.render.filepath = exr
    bpy.ops.render.render(write_still=True)
    print(preview.develop(exr, os.path.join(sortie, nom + ".png"), e, d, r))


def lin(h):
    if isinstance(h, str):
        h = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4 for c in h]


# matière du décor : texture d'assets/textures/radome, taille en mètres, teinte, rugosité, métal
MATIERES = {
    "Piste": ("asphalt", 5, "#B0A294", .80, 0), "Caniveau": (None, 1, "#1B1A1B", .7, .3), "Toundra": ("tundra", 9, "#A79A86", .95, 0), "Lac": (None, 1, "#33405A", .08, 0),
    "Beton": ("concrete", 4, "#C0B6A8", .85, 0), "Panneau": ("panel", 3, "#E9DCC2", .55, .1), "Rouille": ("rust", 2.5, "#A0604A", .75, .4), "Acier": ("rust", 3, "#5E5E64", .5, .7),
    "Metal": ("panel", 2, "#8E9298", .5, .6), "GardeCorps": (None, 1, "#C98A2E", .55, .2), "Sombre": (None, 1, "#141416", .8, .2), "Danger": (None, 1, "#D49A28", .6, 0),
    "Bache": (None, 1, "#4C5648", .9, 0), "Fut": ("rust", 1.5, "#7A3A2C", .6, .3), "Parabole": ("panel", 2, "#D8D2C6", .5, .2), "Roche": ("rock", 3, "#8D8378", .9, 0),
    "Neige": (None, 1, "#DFE3EC", .7, 0), "Herbe": (None, 1, "#6E6238", .95, 0), "Montagne": ("rock", 90, "#6C6474", .95, 0), "Peinture": (None, 1, "#D8D0C0", .8, 0),
    "Dalle": ("concrete", 2, "#77716A", .85, 0), "Bronze": ("rust", 1, "#A8743A", .45, .8),
}


def ebrecher(sc, oeil, vise):
    """Casse l'arête haute du muret du premier plan : éclats arrachés, gravats au pied. Seule la pièce la plus proche est touchée."""
    import random

    import bmesh
    import bpy
    from mathutils import Vector
    al, e = random.Random(12), Vector((-oeil[1], -oeil[0], oeil[2]))
    d = (Vector((-vise[1], -vise[0], vise[2])) - e).normalized()
    proche = []
    for o in sc.collection.objects:
        if o.type != "MESH" or len(o.data.vertices) > 60000:
            continue
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.transform(o.matrix_world)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=.002)
        vus = set()
        for v in bm.verts:
            if v in vus:
                continue
            ile, pile = [], [v]
            vus.add(v)
            while pile:
                x = pile.pop()
                ile.append(x)
                for a in x.link_edges:
                    y = a.other_vert(x)
                    if y not in vus:
                        vus.add(y)
                        pile.append(y)
            m = sum((x.co for x in ile), Vector()) / len(ile)
            haut = max(x.co.z for x in ile) - min(x.co.z for x in ile)
            if .4 < haut < 2 and (m - e).dot(d) > .5 and (m - e).length < 9 and len(ile) >= 8:
                proche.append(((m - e).length, o, [x.co.copy() for x in ile]))
        bm.free()
    for _, o, pts in sorted(proche, key=lambda q: q[0])[:3]:
        print("muret", o.name, len(pts), [round(max(p[i] for p in pts) - min(p[i] for p in pts), 2) for i in range(3)], flush=True)
        # la pièce devient un volume fermé à part : ses éclats montrent du béton, pas du vide
        bm, cle = bmesh.new(), {tuple(round(c, 2) for c in p) for p in pts}
        bm.from_mesh(o.data)
        dedans = [f for f in bm.faces if all(tuple(round(c, 2) for c in v.co) in cle for v in f.verts)]
        neuf = bmesh.new()
        for f in dedans:
            neuf.faces.new([neuf.verts.new(v.co) for v in f.verts])
        bmesh.ops.delete(bm, geom=dedans, context="FACES")
        bm.to_mesh(o.data)
        bm.free()
        bmesh.ops.remove_doubles(neuf, verts=neuf.verts, dist=.006)
        bmesh.ops.holes_fill(neuf, edges=[a for a in neuf.edges if a.is_boundary])
        bmesh.ops.recalc_face_normals(neuf, faces=neuf.faces)
        me = bpy.data.meshes.new("muret")
        neuf.to_mesh(me)
        neuf.free()
        me.materials.append(o.data.materials[0])
        me.attributes.new("nuance", "FLOAT", "POINT").data.foreach_set("value", [.6] * len(me.vertices))
        o = bpy.data.objects.new("muret", me)
        sc.collection.objects.link(o)
        sommet = max(p.z for p in pts)
        crete = [p for p in pts if p.z > sommet - .06]
        a, b = max(((p, q) for p in crete for q in crete), key=lambda pq: (pq[0] - pq[1]).length)
        for k in range(16):
            c = a.lerp(b, al.uniform(.02, .98))
            bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=al.uniform(.07, .24), location=c + Vector((al.uniform(-.10, .10), al.uniform(-.10, .10), al.uniform(.0, .06))))
            t = bpy.context.object
            for v in t.data.vertices:
                v.co *= al.uniform(.65, 1.2)
            t.scale = (1.5, 1.0, .75)
            t.rotation_euler = (al.uniform(0, 3), al.uniform(0, 3), al.uniform(0, 3))
            t.hide_render = True
            t.display_type = "WIRE"
            n = o.modifiers.new("eclat", "BOOLEAN")
            n.object, n.operation, n.solver = t, "DIFFERENCE", "EXACT"
            if k % 2 == 0:  # le morceau tombé
                g = bpy.data.objects.new("gravat", t.data.copy())
                g.data.materials.clear()
                g.data.materials.append(o.data.materials[0])
                sc.collection.objects.link(g)
                bas = min(p.z for p in pts)
                vers = (e - c)
                vers.z = 0
                g.location = Vector((c.x, c.y, bas + .04)) + vers.normalized() * al.uniform(.35, .9)
                g.scale = [al.uniform(.3, .6)] * 3


def radome(sortie, nom, vue, taille, ech):
    import bpy
    import numpy as np
    from mathutils import Matrix, Vector
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    js = os.path.join(tempfile.mkdtemp(), "r.json")
    subprocess.run(["bash", os.path.join(ICI, "..", "arena", "radome", "placements.sh"), js], check=True)
    plan = json.load(open(js))
    arene = json.load(open(os.path.join(RACINE, "assets/data/arena_radome.json"), encoding="utf-8"))
    heure = arene["look_dusk"]
    mats = {}

    def matiere(n):
        if n in mats:
            return mats[n]
        m = mats[n] = bpy.data.materials.new(n)
        m.use_nodes = True
        t = m.node_tree
        p = t.nodes["Principled BSDF"]
        if n == "Lampe":
            p.inputs["Emission Color"].default_value = (*lin(heure["accent_color"]), 1)
            p.inputs["Emission Strength"].default_value = 14
            return m
        tex, pas, teinte, rug, metal = MATIERES[n]
        p.inputs["Roughness"].default_value, p.inputs["Metallic"].default_value = rug, metal
        couleur = t.nodes.new("ShaderNodeRGB")
        couleur.outputs[0].default_value = (*lin(teinte), 1)
        sortie_c = couleur.outputs[0]
        if n == "Danger":   # rayures de chantier
            geo, onde = t.nodes.new("ShaderNodeNewGeometry"), t.nodes.new("ShaderNodeTexWave")
            onde.bands_direction = "DIAGONAL"
            onde.inputs["Scale"].default_value = 1.1
            t.links.new(geo.outputs["Position"], onde.inputs["Vector"])
            pas_ = t.nodes.new("ShaderNodeMath")
            pas_.operation = "GREATER_THAN"
            t.links.new(onde.outputs["Fac"], pas_.inputs[0])
            mel = t.nodes.new("ShaderNodeMixRGB")
            mel.inputs[1].default_value = (.02, .02, .02, 1)
            t.links.new(pas_.outputs[0], mel.inputs[0])
            t.links.new(sortie_c, mel.inputs[2])
            sortie_c = mel.outputs[0]
        if tex:
            geo, ech_ = t.nodes.new("ShaderNodeNewGeometry"), t.nodes.new("ShaderNodeVectorMath")
            ech_.operation = "SCALE"
            ech_.inputs["Scale"].default_value = 1 / pas
            t.links.new(geo.outputs["Position"], ech_.inputs[0])
            for canal, nc in (("albedo", False), ("rough", True), ("normal", True)):
                im = t.nodes.new("ShaderNodeTexImage")
                im.image = bpy.data.images.load(os.path.join(RACINE, f"assets/textures/radome/{tex}_{canal}.png"), check_existing=True)
                im.image.colorspace_settings.name = "Non-Color" if nc else "sRGB"
                im.projection, im.projection_blend = "BOX", .25
                t.links.new(ech_.outputs[0], im.inputs[0])
                if canal == "albedo":
                    mul = t.nodes.new("ShaderNodeMixRGB")
                    mul.blend_type = "MULTIPLY"
                    mul.inputs[0].default_value = 1
                    gain = t.nodes.new("ShaderNodeVectorMath")
                    gain.operation = "SCALE"
                    gain.inputs["Scale"].default_value = 2.0
                    t.links.new(im.outputs[0], gain.inputs[0])
                    t.links.new(gain.outputs[0], mul.inputs[1])
                    t.links.new(sortie_c, mul.inputs[2])
                    sortie_c = mul.outputs[0]
                elif canal == "normal":
                    b = t.nodes.new("ShaderNodeBump")
                    b.inputs["Strength"].default_value, b.inputs["Distance"].default_value = .45, .04 * pas
                    t.links.new(im.outputs[0], b.inputs["Height"])
                    t.links.new(b.outputs[0], p.inputs["Normal"])
        # nuance propre à chaque pièce
        at = t.nodes.new("ShaderNodeAttribute")
        at.attribute_name = "nuance"
        nu = t.nodes.new("ShaderNodeMath")
        nu.operation = "MULTIPLY_ADD"
        nu.inputs[1].default_value, nu.inputs[2].default_value = .45, .72
        t.links.new(at.outputs["Fac"], nu.inputs[0])
        fin = t.nodes.new("ShaderNodeVectorMath")
        fin.operation = "SCALE"
        t.links.new(sortie_c, fin.inputs[0])
        t.links.new(nu.outputs[0], fin.inputs["Scale"])
        t.links.new(fin.outputs[0], p.inputs["Base Color"])
        return m

    for n, s in plan["sections"].items():
        if n == "Ciel" or not s["t"]:
            continue
        v = np.array(s["v"], np.float32).reshape(-1, 3) * (.01, -.01, .01)
        me = bpy.data.meshes.new(n)
        me.from_pydata(v.tolist(), [], np.array(s["t"]).reshape(-1, 3)[:, ::-1].tolist())
        a = me.attributes.new("nuance", "FLOAT", "POINT")
        a.data.foreach_set("value", (s["s"] + [.6] * len(v))[:len(v)])
        me.materials.append(matiere(n))
        sc.collection.objects.link(bpy.data.objects.new(n, me))
    pieces = {(m, k): x for m, k, x in plan["pieces"]}
    noeuds = {}
    for f in ("socle_a", "socle_b", "annexe_gauche", "annexe_droite", "breche", "montagnes", "nature"):
        avant = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=os.path.join(RACINE, f"assets/models/environment/radome/env_radome_{f}.glb"))
        for o in set(bpy.data.objects) - avant:
            if o.type == "MESH":
                cle = o.name.split(".")[0]
                noeuds[(cle if f == "nature" else f, cle)] = (o.data, o.matrix_world.copy())
            sc.collection.objects.unlink(o) if o.name in sc.collection.objects else None
    F = Matrix.Diagonal((1, -1, 1, 1))
    for p in plan["placements"]:
        x, y, z, o = (Vector(p[i:i + 3]) for i in (1, 4, 7, 10))
        M = Matrix(((x[0], y[0], z[0], o[0] / 100), (x[1], y[1], z[1], o[1] / 100), (x[2], y[2], z[2], o[2] / 100), (0, 0, 0, 1)))
        for (mod, k), (data, monde) in noeuds.items():
            if mod != p[0] or (mod, k) not in pieces:
                continue
            ob = bpy.data.objects.new(k, data)
            data.materials.clear()
            data.materials.append(matiere(pieces[(mod, k)]))
            ob.matrix_world = F @ M @ F @ monde
            sc.collection.objects.link(ob)
    ebrecher(sc, *vue[:2])
    # le soleil rasant de l'arène, et le ciel peint
    a, b = (math.radians(v) for v in heure["sun_rotation_deg"][:2])
    g = Vector((-math.cos(a) * math.sin(b), math.sin(a), -math.cos(a) * math.cos(b)))
    sens = Vector((-g.z, -g.x, g.y))
    so = bpy.data.lights.new("soleil", "SUN")
    so.energy, so.color, so.angle = 7.5, lin(heure["sun_color"]), math.radians(1.2)
    o = bpy.data.objects.new("soleil", so)
    o.rotation_mode, o.rotation_quaternion = "QUATERNION", sens.to_track_quat("-Z", "Y")
    sc.collection.objects.link(o)
    for k, x, y, z, e in plan["lights"]:
        li = bpy.data.lights.new("l", "POINT")
        li.energy, li.color, li.shadow_soft_size = (55 if k == 0 else 700 if k == 1 else 40) * e / 4, lin(heure["accent_color"]), .3
        ob = bpy.data.objects.new("l", li)
        ob.location = (x / 100, -y / 100, z / 100)
        sc.collection.objects.link(ob)
    # le ciel rend un peu de jour au pied du dôme : une ombre portée reste une ombre, pas un trou noir
    li = bpy.data.lights.new("rebond", "AREA")
    li.energy, li.color, li.size, li.size_y, li.shape = 19000, lin("#C99AA8"), 60, 14, "RECTANGLE"
    ob = bpy.data.objects.new("rebond", li)
    ob.location = (6, 8, 16)
    ob.rotation_euler = (Vector((40, 2, 2)) - ob.location).to_track_quat("-Z", "Y").to_euler()
    ob.visible_camera = ob.visible_glossy = False
    sc.collection.objects.link(ob)
    w = sc.world = bpy.data.worlds.new("ciel")
    w.use_nodes = True
    from PIL import Image
    chemin = os.path.join(tempfile.mkdtemp(), "ciel.png")
    ciel(heure["sky"], Vector((-sens.x, -sens.y, -sens.z))).save(chemin)
    env = w.node_tree.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(chemin)
    w.node_tree.links.new(env.outputs[0], w.node_tree.nodes["Background"].inputs[0])
    w.node_tree.nodes["Background"].inputs[1].default_value = 1.0
    cycles(sc, ech)
    sc.view_settings.view_transform, sc.view_settings.look = "AgX", "AgX - Medium High Contrast"
    sc.view_settings.exposure = .45
    e, d, r = poser(sc, *vue, taille)
    sc.render.image_settings.file_format = "PNG"
    sc.render.filepath = os.path.join(sortie, nom + ".png")
    bpy.ops.render.render(write_still=True)


def ciel(s, soleil, w=3072, h=1536):
    """Ciel du crépuscule en panorama : dégradé de l'arène, nuages éclairés par-dessous, bancs bas."""
    import numpy as np
    from PIL import Image
    sys.path.insert(0, ICI)
    import peinture as P
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    el = (0.5 - (y + .5) / h) * math.pi
    haut = np.clip(np.sin(el), 0, 1)[..., None]
    z, hz = np.array(lin(s["zenith"])), np.array(lin(s["horizon"]))
    c = hz * (1 - haut ** .42) + z * haut ** .42
    # nuages : bruit étiré à plat, replié pour rester continu au raccord
    n = P.flou(P.bruit((h, w), 260, 5, 4), 5)
    n = nd_etire(n)
    k = np.abs(2 * x / w - 1)
    n = (n * (1 - k) + np.roll(n, w // 2, 1) * k - .5) / np.sqrt(k * k + (1 - k) ** 2) + .5
    seuil = .50 - .06 * np.clip(1 - haut[..., 0] * 2.2, 0, 1)
    m = P.lisse(n, seuil, seuil + .20) * P.lisse(haut[..., 0], .015, .10)
    relief = np.clip((n - np.roll(n, 14, 0)) * 11 + .55, 0, 1)[..., None]
    clair, ombre = np.array(lin(s["cloud_lit"])) * s["cloud_gain"], np.array(lin(s["cloud_shade"]))
    nu = ombre + (clair - ombre) * relief
    c = c + (nu - c) * (m * .95)[..., None]
    c = np.where(el[..., None] < 0, np.array(lin(s["ground"])) * 1.0, c)
    az = (x + .5) / w * 2 * math.pi   # panorama de Blender : le bord gauche regarde -X
    ds = np.stack([-np.cos(az) * np.cos(el), np.sin(az) * np.cos(el), np.sin(el)], -1) @ np.array(soleil, np.float32)
    c = c + np.array(lin(s["light_tint"])) * (np.clip(ds, 0, 1)[..., None] ** 6 * .8)
    # à l'opposé du soleil, l'horizon rougit
    c = c + np.array(lin("#E0683A")) * (np.clip(1 - haut * 2.6, 0, 1) ** 2 * np.clip(-ds, 0, 1)[..., None] * .35)
    c = np.clip(c * .9, 0, 1)
    return Image.fromarray((np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - .055) * 255).astype(np.uint8))


def nd_etire(n):
    """Nuages en longues barres : le bruit s'écrase vers l'horizon."""
    import numpy as np
    h = n.shape[0]
    y = np.arange(h)
    t = np.abs(.5 - y / h) * 2
    src = np.clip((h * (.5 - np.sign(.5 - y / h) * t ** .55 * .5)), 0, h - 1).astype(int)
    return n[src]


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    args = sys.argv[1:]
    opt = lambda k, d: args[args.index(k) + 1] if k in args else d
    taille, ech = tuple(int(v) for v in opt("--taille", "1600x667").split("x")), int(opt("--ech", "96"))
    noms = [a for a in args[1:] if a in VUES] or list(VUES)
    os.makedirs(args[0], exist_ok=True)
    if len(noms) > 1:   # un Blender neuf par vue
        for n in noms:
            subprocess.run([sys.executable, os.path.abspath(__file__), args[0], n, "--taille", f"{taille[0]}x{taille[1]}", "--ech", str(ech)], check=True)
    else:
        {"radome": radome}.get(noms[0], fonderie)(args[0], noms[0], VUES[noms[0]], taille, ech)
        print("vue", noms[0], flush=True)

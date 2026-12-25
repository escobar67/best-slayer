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
    "duel": ((-19.3, 4.6, 1.0), (-3.0, 40, 7.0), 70),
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


def fonderie(sortie, nom, vue, taille, ech):
    import bpy
    sys.path.insert(0, os.path.join(ICI, "..", "arena", "fonderie"))
    sys.argv = [sys.argv[0]] + ["--debordement"] * (nom == "duel")
    import preview
    preview.CHAMP = vue[2]
    sc, grains, _ = preview.build_scene()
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

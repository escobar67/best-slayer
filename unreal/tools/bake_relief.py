"""Cuisson du relief des ennemis Tripo qui n'ont qu'une texture de couleur (Tank, Pétard, Tireur) : carte de
normales (espace tangent MikkTSpace, convention glTF/OpenGL) et carte rugosité/métal (vert = rugosité, bleu = métal).

Lancé UNE FOIS (cloud ou PC) par Blender 5.x ou le module bpy :
    python3 unreal/tools/bake_relief.py            (tous les modèles de models.json marqués "relief")
    python3 unreal/tools/bake_relief.py tank       (un seul)
Sortie : unreal/tools/relief/<id>_normal.png et <id>_rm.png (commités, 1024 px = norme ennemi de l'art-bible).
glb_add_relief.py les ajoute ensuite au GLB préparé (prepare-models.ps1) : les GLB du jeu Godot ne changent pas.

Pourquoi une cuisson et pas un filtre sur l'image : l'atlas Tripo est fait de milliers de petits îlots. Un filtre de
relief sur l'image dessinerait une couture à chaque bord d'îlot. Ici le relief est calculé sur la SURFACE du modèle
(nœud Bump de Cycles, dérivées le long de la surface), puis cuit dans les UV d'origine : aucune couture.
Relief = luminance de la peinture (plaques, rivets, bords peints) + grain de métal coulé en 3D (bruit en
coordonnées objet). Rugosité : peinture satinée, arêtes saillantes usées plus lisses (usure cassée par un bruit), creux plus mats.
Métal (bleu) à edge_metal sur l'usure : 0 par défaut, car en glTF un métal prend la peinture brune comme reflet.
Les facettes du maillage Tripo restent (normales du maillage, non modifiées : même silhouette que le jeu Godot).
Les réglages sont dans models.json > relief.
"""
import json
import os
import sys

import bpy
import numpy as np

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(TOOLS, "..", ".."))
OUT = os.path.join(TOOLS, "relief")
MARGIN_PX = 16  # remplit l'espace entre îlots : le filtrage et les mipmaps ne mélangent pas un vide aux bords


def principled_and_image(obj):
    mat = obj.active_material
    nodes = mat.node_tree.nodes
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    link = bsdf.inputs["Base Color"].links[0]
    image_node = link.from_node
    while image_node.type != "TEX_IMAGE":  # Godot/Tripo peuvent intercaler un nœud de multiplication
        image_node = next(i.links[0].from_node for i in image_node.inputs if i.is_linked)
    return mat, bsdf, image_node


def build(mat, bsdf, image_node, cfg):
    """Branche le relief sur la normale du BSDF et prépare un nœud d'émission = rugosité pour la 2e cuisson."""
    t = mat.node_tree
    n, ln = t.nodes, t.links
    lum = n.new("ShaderNodeRGBToBW")
    ln.new(image_node.outputs["Color"], lum.inputs["Color"])
    # Grandes formes (bords de plaques, cerclages, rivets) : clarté d'une copie adoucie de la peinture (réduite puis
    # agrandie), lisible à 4 m ; détail fin de la peinture plus faible par-dessus.
    soft_img = image_node.image.copy()
    soft_img.scale(cfg["soft_px"], cfg["soft_px"])
    soft_img.scale(image_node.image.size[0], image_node.image.size[1])
    soft = n.new("ShaderNodeTexImage")
    soft.image = soft_img
    soft.interpolation = "Cubic"
    uv = image_node.inputs["Vector"].links[0].from_socket if image_node.inputs["Vector"].is_linked else None
    if uv is not None:
        ln.new(uv, soft.inputs["Vector"])
    soft_lum = n.new("ShaderNodeRGBToBW")
    ln.new(soft.outputs["Color"], soft_lum.inputs["Color"])
    # Passe-bande : on retire la clarté très adoucie (dégradés d'éclairage déjà peints par Tripo) pour ne garder que
    # les formes locales ; sinon un reflet peint deviendrait une bosse.
    base_img = image_node.image.copy()
    base_img.scale(cfg["base_px"], cfg["base_px"])
    base_img.scale(image_node.image.size[0], image_node.image.size[1])
    base = n.new("ShaderNodeTexImage")
    base.image = base_img
    base.interpolation = "Cubic"
    if uv is not None:
        ln.new(uv, base.inputs["Vector"])
    base_lum = n.new("ShaderNodeRGBToBW")
    ln.new(base.outputs["Color"], base_lum.inputs["Color"])
    band = n.new("ShaderNodeMath")
    band.operation = "SUBTRACT"
    ln.new(soft_lum.outputs["Val"], band.inputs[0])
    ln.new(base_lum.outputs["Val"], band.inputs[1])
    forms = n.new("ShaderNodeBump")
    forms.inputs["Strength"].default_value = cfg["forms_strength"]
    forms.inputs["Distance"].default_value = cfg["forms_distance_m"]
    ln.new(band.outputs["Value"], forms.inputs["Height"])
    paint = n.new("ShaderNodeBump")
    paint.inputs["Strength"].default_value = cfg["paint_strength"]
    paint.inputs["Distance"].default_value = cfg["paint_distance_m"]
    ln.new(lum.outputs["Val"], paint.inputs["Height"])
    ln.new(forms.outputs["Normal"], paint.inputs["Normal"])
    coords = n.new("ShaderNodeTexCoord")
    noise = n.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = cfg["grain_scale"]
    noise.inputs["Detail"].default_value = 8.0
    ln.new(coords.outputs["Object"], noise.inputs["Vector"])
    grain = n.new("ShaderNodeBump")
    grain.inputs["Strength"].default_value = cfg["grain_strength"]
    grain.inputs["Distance"].default_value = cfg["grain_distance_m"]
    ln.new(noise.outputs["Fac"], grain.inputs["Height"])
    ln.new(paint.outputs["Normal"], grain.inputs["Normal"])
    ln.new(grain.outputs["Normal"], bsdf.inputs["Normal"])

    # Usure sur les ARÊTES saillantes (nœud Bevel moins normale géométrique), pas sur la clarté de la peinture :
    # métal nu (bleu = 1) et plus lisse sur les arêtes, peinture mate ailleurs, creux (occlusion) un peu plus mats.
    geo = n.new("ShaderNodeNewGeometry")
    bevel = n.new("ShaderNodeBevel")
    bevel.samples = 16
    bevel.inputs["Radius"].default_value = cfg["edge_radius_m"]
    dot = n.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    ln.new(bevel.outputs["Normal"], dot.inputs[0])
    ln.new(geo.outputs["Normal"], dot.inputs[1])
    edge = n.new("ShaderNodeMapRange")  # 1 - dot : 0 sur un plat, plus fort sur une arête arrondie par le Bevel
    edge.inputs["From Min"].default_value, edge.inputs["From Max"].default_value = 1.0 - cfg["edge_from"], 1.0 - cfg["edge_to"]
    ln.new(dot.outputs["Value"], edge.inputs["Value"])
    breakup = n.new("ShaderNodeTexNoise")  # casse l'uniformité de l'usure le long des arêtes
    breakup.inputs["Scale"].default_value = cfg["edge_breakup_scale"]
    ln.new(coords.outputs["Object"], breakup.inputs["Vector"])
    breakup_r = n.new("ShaderNodeMapRange")
    breakup_r.inputs["From Min"].default_value, breakup_r.inputs["From Max"].default_value = 0.4, 0.6
    ln.new(breakup.outputs["Fac"], breakup_r.inputs["Value"])
    worn = n.new("ShaderNodeMath")
    worn.operation = "MULTIPLY"
    ln.new(edge.outputs["Result"], worn.inputs[0])
    ln.new(breakup_r.outputs["Result"], worn.inputs[1])
    ao = n.new("ShaderNodeAmbientOcclusion")
    ao.inputs["Distance"].default_value = cfg["ao_distance_m"]
    cav = n.new("ShaderNodeMapRange")
    cav.inputs["From Min"].default_value, cav.inputs["From Max"].default_value = 1.0, 0.0
    cav.inputs["To Min"].default_value, cav.inputs["To Max"].default_value = 0.0, cfg["cavity_amount"]
    ln.new(ao.outputs["AO"], cav.inputs["Value"])
    paint_rough = n.new("ShaderNodeMath")
    paint_rough.operation = "ADD"
    paint_rough.inputs[0].default_value = cfg["roughness"]
    ln.new(cav.outputs["Result"], paint_rough.inputs[1])
    rough = n.new("ShaderNodeMix")  # peinture → métal nu selon l'arête
    rough.data_type = "FLOAT"
    ln.new(worn.outputs["Value"], rough.inputs["Factor"])
    ln.new(paint_rough.outputs["Value"], rough.inputs["A"])
    rough.inputs["B"].default_value = cfg["edge_roughness"]
    cap = n.new("ShaderNodeMath")
    cap.operation = "MINIMUM"
    cap.inputs[1].default_value = cfg["roughness_max"]
    ln.new(rough.outputs["Result"], cap.inputs[0])
    metal = n.new("ShaderNodeMath")
    metal.operation = "MULTIPLY"
    metal.inputs[1].default_value = cfg["edge_metal"]
    ln.new(worn.outputs["Value"], metal.inputs[0])
    rm = n.new("ShaderNodeCombineColor")  # glTF : R inutilisé (1), G = rugosité, B = métal
    rm.inputs["Red"].default_value = 1.0
    ln.new(cap.outputs["Value"], rm.inputs["Green"])
    ln.new(metal.outputs["Value"], rm.inputs["Blue"])
    emit = n.new("ShaderNodeEmission")
    ln.new(rm.outputs["Color"], emit.inputs["Color"])
    return emit


def bake(obj, mat, kind, size, name):
    img = bpy.data.images.new(name, size, size, alpha=False, float_buffer=False, is_data=True)
    target = mat.node_tree.nodes.new("ShaderNodeTexImage")
    target.image = img
    for node in mat.node_tree.nodes:
        node.select = False
    target.select = True
    mat.node_tree.nodes.active = target
    scene = bpy.context.scene
    scene.render.bake.margin = MARGIN_PX
    scene.render.bake.margin_type = "EXTEND"
    scene.render.bake.normal_space = "TANGENT"
    bpy.ops.object.bake(type=kind)
    return img, target


def bake_model(model, size):
    cfg = model["relief"]
    src = os.path.join(ROOT, "assets", "models", model["path"] + ".glb")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=src)
    for arm in [o for o in bpy.data.objects if o.type == "ARMATURE"]:
        arm.data.pose_position = "REST"
    # Les GLB Tripo riggés contiennent une « Icosphere » parasite sans matériau (repère du rig) : ignorée.
    meshes = [o for o in bpy.data.objects if o.type == "MESH" and o.material_slots]
    if len(meshes) != 1 or len(meshes[0].material_slots) != 1:
        raise SystemExit("{} : un seul maillage à un seul matériau attendu (glb_add_relief.py pose les cartes sur tous"
                         " les matériaux)".format(model["id"]))
    obj = meshes[0]
    bpy.context.view_layer.objects.active = obj
    for o in bpy.data.objects:
        o.select_set(o == obj)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    mat, bsdf, image_node = principled_and_image(obj)
    emit = build(mat, bsdf, image_node, cfg)

    scene.cycles.samples = cfg.get("normal_samples", 16)  # anticrénelage sur les petits îlots
    normal, _ = bake(obj, mat, "NORMAL", size, model["id"] + "_normal")
    os.makedirs(OUT, exist_ok=True)
    # Normales tournées vers l'arrière (faces retournées du maillage Tripo, z < 0) et vides : ramenées à plat.
    px = np.empty(len(normal.pixels), dtype=np.float32)
    normal.pixels.foreach_get(px)
    px = px.reshape(-1, 4)
    flipped = px[:, 2] < 0.5
    print("{} : {:.2%} des texels à normale retournée (faces inversées du maillage Tripo), mis à plat".format(
        model["id"], flipped.mean()))
    px[flipped, :3] = (0.5, 0.5, 1.0)
    normal.pixels.foreach_set(px.ravel())
    normal.filepath_raw = os.path.join(OUT, model["id"] + "_normal.png")
    normal.file_format = "PNG"
    normal.save()

    out = mat.node_tree.nodes.new("ShaderNodeOutputMaterial")
    mat.node_tree.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    mat.node_tree.nodes.active = out
    out.is_active_output = True
    scene.cycles.samples = cfg.get("ao_samples", 32)
    rough, _ = bake(obj, mat, "EMIT", size, model["id"] + "_rough")
    # Vide restant (rouge = 0, jamais cuit) : peinture de base, sans métal.
    px = np.empty(len(rough.pixels), dtype=np.float32)
    rough.pixels.foreach_get(px)
    px = px.reshape(-1, 4)
    px[px[:, 0] < 0.5, :3] = (1.0, cfg["roughness"], 0.0)
    rough.pixels.foreach_set(px.ravel())
    rough.filepath_raw = os.path.join(OUT, model["id"] + "_rm.png")
    rough.file_format = "PNG"
    rough.save()
    print("relief cuit : {} ({} px)".format(model["id"], size))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    config = json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))
    for model in config["models"]:
        if "relief" in model and (not args or model["id"] in args):
            bake_model(model, model["relief"].get("size", 1024))


main()

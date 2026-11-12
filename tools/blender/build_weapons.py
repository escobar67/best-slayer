"""Sépare et prépare les armes des héros à partir du GLB brut (un seul maillage, une seule texture 4096).

Usage :  python3 tools/blender/build_weapons.py <armes_raw.glb> <dossier de sortie>
         (module `bpy` de Blender, ou `blender -b -P tools/blender/build_weapons.py -- <in> <out>`)

Le brut contient, côte à côte sur l'axe X : l'épée du Fantassin, les deux remparts de Brèche, le croissant de Sévère.

Étapes :
  1. soudure, séparation en morceaux non reliés, regroupement par position (les miettes de génération sont jetées) ;
  2. retouche de la texture, limitée à la zone UV de chaque arme :
       - croissant : le cyan ajouté par le générateur devient une flamme rouge-orangé ;
       - remparts : les gemmes bleues deviennent violettes ;
       - épée : inchangée (énergie bleue) ;
     et calcul d'une carte d'émission (ce qui doit luire : veines de la lame, gemmes, braises) ;
  3. décimation, nouveaux UV propres à chaque arme, recuisson des deux textures (Cycles, émission pure) ;
  4. orientation, échelle et pivot attendus par le jeu, export d'un GLB par héros :
       wpn_epee_fantassin.glb     maillage « Epee »      (+Y vers la pointe, poignée à l'origine : attache de main droite)
       wpn_remparts_breche.glb    « RempartL », « RempartR » (arcs centrés sur leur pivot, comme le prototype)
       wpn_croissant_severe.glb   « Croissant » > « Fragment », « Fragment2 » (dupliqués par severe_crescents.gd)
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector
from PIL import Image, ImageDraw, ImageFilter

ARGS = [a for a in sys.argv[1:] if not a.startswith("-") and not a.endswith(".py")]
SRC, OUT = ARGS[-2], ARGS[-1]
PREVIEW = "--preview" in sys.argv

# nom -> (x min, x max) dans le brut, triangles visés, taille de texture
PARTS = {
    "sword": {"x": (-0.52, -0.40), "tris": 7000, "tex": 1024},
    "rempart_l": {"x": (-0.36, -0.15), "tris": 8000, "tex": 1024},
    "rempart_r": {"x": (-0.10, 0.10), "tris": 8000, "tex": 1024},
    "crescent": {"x": (0.12, 0.52), "tris": 3200, "tex": 1024},
}

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
scene = bpy.context.scene
raw = [o for o in scene.objects if o.type == "MESH"][0]
bpy.context.view_layer.objects.active = raw
raw.select_set(True)
bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
for o in list(scene.objects):
    if o is not raw:
        bpy.data.objects.remove(o, do_unlink=True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

# --- 1. séparation --------------------------------------------------------------------
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.mesh.remove_doubles(threshold=0.00001)
bpy.ops.mesh.separate(type="LOOSE")
bpy.ops.object.mode_set(mode="OBJECT")
groups = {name: [] for name in PARTS}
for o in list(scene.objects):
    if len(o.data.vertices) < 100:
        bpy.data.objects.remove(o, do_unlink=True)
        continue
    cx = sum((o.matrix_world @ Vector(c)).x for c in o.bound_box) / 8.0
    name = next(n for n, p in PARTS.items() if p["x"][0] <= cx <= p["x"][1])
    groups[name].append(o)
objects = {}
for name, parts in groups.items():
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts) > 1:
        bpy.ops.object.join()
    objects[name] = bpy.context.view_layer.objects.active
    objects[name].name = name
    print("PART", name, "morceaux", len(parts), "triangles", sum(len(p.vertices) - 2 for p in objects[name].data.polygons))

# --- 2. texture : masques UV par arme, recoloration, émission -------------------------
mat = raw.data.materials[0] if raw.name in bpy.data.objects else objects["sword"].data.materials[0]
nodes = mat.node_tree.nodes
bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
source_image = bsdf.inputs["Base Color"].links[0].from_node.image
SIZE = source_image.size[0]
pixels = np.empty(SIZE * SIZE * 4, dtype=np.float32)
source_image.pixels.foreach_get(pixels)
rgb = pixels.reshape(SIZE, SIZE, 4)[::-1, :, :3].copy()  # ligne 0 = haut de l'image


def uv_mask(obj):
    """Zone de la texture utilisée par l'objet (dilatée de quelques pixels pour couvrir les marges)."""
    mask = Image.new("L", (SIZE, SIZE), 0)
    draw = ImageDraw.Draw(mask)
    uv = obj.data.uv_layers[0].data
    for poly in obj.data.polygons:
        pts = [(uv[i].uv.x * SIZE, (1.0 - uv[i].uv.y) * SIZE) for i in poly.loop_indices]
        draw.polygon(pts, fill=255)
    return np.asarray(mask.filter(ImageFilter.MaxFilter(9))) > 0


def hsv(arr):
    mx, mn = arr.max(-1), arr.min(-1)
    delta = mx - mn
    hue = np.zeros_like(mx)
    r, g, b = arr[..., 0], arr[..., 1], arr[..., 2]
    nz = delta > 1e-6
    idx = nz & (mx == r)
    hue[idx] = ((g - b)[idx] / delta[idx]) % 6.0
    idx = nz & (mx == g) & (mx != r)
    hue[idx] = (b - r)[idx] / delta[idx] + 2.0
    idx = nz & (mx == b) & (mx != r) & (mx != g)
    hue[idx] = (r - g)[idx] / delta[idx] + 4.0
    return hue * 60.0, np.where(mx > 1e-6, delta / np.maximum(mx, 1e-6), 0.0), mx


def rgb_from_hsv(h, s, v):
    h = (h % 360.0) / 60.0
    i = np.floor(h).astype(int) % 6
    f = h - np.floor(h)
    p, q, t = v * (1 - s), v * (1 - s * f), v * (1 - s * (1 - f))
    out = np.zeros(h.shape + (3,), dtype=np.float32)
    for k, (a, b, c) in enumerate([(v, t, p), (q, v, p), (p, v, t), (p, q, v), (t, p, v), (v, p, q)]):
        sel = i == k
        out[sel] = np.stack([a[sel], b[sel], c[sel]], -1)
    return out


def smooth(x, lo, hi):
    t = np.clip((x - lo) / (hi - lo), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


emission = np.zeros_like(rgb)
masks = {name: uv_mask(obj) for name, obj in objects.items()}
H, S, V = hsv(rgb)

# Croissant : cyan -> flamme. Plus le pixel était lumineux, plus la teinte tire vers l'orange-jaune (cœur chaud).
m = masks["crescent"]
cool = m & (H > 140.0) & (H < 265.0) & (S > 0.18)
weight = smooth(S, 0.18, 0.4)
flame_hue = 6.0 + 30.0 * smooth(V, 0.35, 0.95)
flame = rgb_from_hsv(flame_hue, np.clip(S * 1.25 + 0.15, 0.0, 1.0), np.clip(V * 1.08, 0.0, 1.0))
rgb[cool] = (rgb * (1.0 - weight[..., None]) + flame * weight[..., None])[cool]
H, S, V = hsv(rgb)
warm = m & ((H < 48.0) | (H > 335.0))
glow = smooth(S, 0.45, 0.75) * smooth(V, 0.32, 0.7)
emission[warm] = (rgb * glow[..., None])[warm]

# Remparts : gemmes bleues -> violet. La pierre bleutée du bas (peu saturée) n'est pas touchée.
for name in ("rempart_l", "rempart_r"):
    m = masks[name]
    gem = m & (H > 205.0) & (H < 275.0) & (S > 0.5)
    weight = smooth(S, 0.5, 0.7)
    violet = rgb_from_hsv(np.full_like(H, 278.0) + (H - 240.0) * 0.25, np.clip(S * 1.05, 0.0, 1.0), np.clip(V * 1.1 + 0.03, 0.0, 1.0))
    rgb[gem] = (rgb * (1.0 - weight[..., None]) + violet * weight[..., None])[gem]
    emission[gem] = (rgb * (0.35 + 0.65 * smooth(V, 0.2, 0.8))[..., None] * weight[..., None])[gem]

# Épée : la lame garde son bleu ; ses veines claires luisent.
H, S, V = hsv(rgb)
m = masks["sword"]
vein = m & (H > 160.0) & (H < 215.0)
glow = smooth(S, 0.3, 0.6) * (0.25 + 0.75 * smooth(V, 0.55, 0.9))
emission[vein] = (rgb * glow[..., None])[vein]


def to_image(name, arr):
    image = bpy.data.images.new(name, SIZE, SIZE, alpha=False)
    out = np.ones((SIZE, SIZE, 4), dtype=np.float32)
    out[..., :3] = arr[::-1]
    image.pixels.foreach_set(out.ravel())
    image.pack()  # sans cela une image créée en mémoire n'est ni lue par Cycles ni exportée
    return image


albedo_src = to_image("src_albedo", rgb)
emission_src = to_image("src_emission", emission)

# --- 3. décimation, UV, recuisson -----------------------------------------------------
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 1
scene.render.bake.margin = 6
scene.render.bake.use_clear = True


def bake(obj, source, name, size):
    """Recuit `source` (lue avec les UV d'origine) vers une image neuve (UV « bake »)."""
    bake_mat = bpy.data.materials.new("bake")
    bake_mat.use_nodes = True
    nt = bake_mat.node_tree
    nt.nodes.clear()
    uv = nt.nodes.new("ShaderNodeUVMap")
    uv.uv_map = obj.data.uv_layers[0].name
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = source
    emit = nt.nodes.new("ShaderNodeEmission")
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(uv.outputs[0], tex.inputs[0])
    nt.links.new(tex.outputs[0], emit.inputs[0])
    nt.links.new(emit.outputs[0], out.inputs[0])
    target = nt.nodes.new("ShaderNodeTexImage")
    target.image = bpy.data.images.new(name, size, size, alpha=False)
    nt.nodes.active = target
    obj.data.materials.clear()
    obj.data.materials.append(bake_mat)
    obj.data.uv_layers.active = obj.data.uv_layers["bake"]
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.bake(type="EMIT")
    image = target.image
    image.pack()
    bpy.data.materials.remove(bake_mat)
    return image


for name, obj in objects.items():
    cfg = PARTS[name]
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    mod = obj.modifiers.new("decimate", "DECIMATE")
    mod.ratio = min(1.0, cfg["tris"] / tris)
    mod.delimit = {"UV"}
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.ops.object.shade_smooth()
    obj.data.uv_layers.new(name="bake")
    obj.data.uv_layers.active = obj.data.uv_layers["bake"]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.004)
    bpy.ops.object.mode_set(mode="OBJECT")
    albedo = bake(obj, albedo_src, f"{name}_albedo", cfg["tex"])
    glow_map = bake(obj, emission_src, f"{name}_emission", cfg["tex"])
    obj.data.uv_layers.remove(obj.data.uv_layers[0])  # ne garde que les nouveaux UV
    final = bpy.data.materials.new(name)
    final.use_nodes = True
    nt = final.node_tree
    shader = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Metallic"].default_value = 0.0
    shader.inputs["Roughness"].default_value = 0.62
    a = nt.nodes.new("ShaderNodeTexImage")
    a.image = albedo
    e = nt.nodes.new("ShaderNodeTexImage")
    e.image = glow_map
    nt.links.new(a.outputs[0], shader.inputs["Base Color"])
    nt.links.new(e.outputs[0], shader.inputs["Emission Color"])
    shader.inputs["Emission Strength"].default_value = 1.0
    obj.data.materials.clear()  # l'emplacement laissé vide par le matériau de cuisson
    obj.data.materials.append(final)
    print("BUILT", name, tris, "->", sum(len(p.vertices) - 2 for p in obj.data.polygons))

# --- 4. orientation, échelle, pivots --------------------------------------------------
def place(obj, matrix):
    """Applique `matrix` aux sommets (repère Blender : Z haut, -Y avant ; Godot : Y = Z Blender, Z = -Y Blender)."""
    obj.data.transform(matrix)
    obj.data.update()
    obj.matrix_world = Matrix.Identity(4)


def bounds(obj):
    pts = np.array([v.co for v in obj.data.vertices])
    return pts.min(0), pts.max(0)


# Épée : dans le brut la pointe est vers -Z, la lame est large en X. Le jeu attend +Y Godot (= +Z Blender) vers la
# pointe, la poignée à l'origine (main droite), la pointe vers 1,17 comme l'ancienne lame.
sword = objects["sword"]
lo, hi = bounds(sword)
length = hi[2] - lo[2]
grip_z = hi[2] - 0.15 * length          # milieu de la poignée, mesuré sur le brut
SWORD_SCALE = (1.17 + 0.08) / (grip_z - lo[2])
centre = Vector(((lo[0] + hi[0]) / 2.0, (lo[1] + hi[1]) / 2.0, grip_z))
place(sword, Matrix.Translation(Vector((0.0, 0.0, -0.08))) @ Matrix.Scale(SWORD_SCALE, 4)
      @ Matrix.Rotation(math.pi, 4, "X") @ Matrix.Translation(-centre))
sword.name = "Epee"

# Remparts : arcs en « ( ) » de part et d'autre du héros, 1,05 m de haut, pivot au centre de l'arc.
REMPART_HEIGHT = 0.96
for name, final_name in (("rempart_l", "RempartL"), ("rempart_r", "RempartR")):
    obj = objects[name]
    lo, hi = bounds(obj)
    centre = Vector(((lo[0] + hi[0]) / 2.0, (lo[1] + hi[1]) / 2.0, (lo[2] + hi[2]) / 2.0))
    place(obj, Matrix.Scale(REMPART_HEIGHT / (hi[2] - lo[2]), 4) @ Matrix.Translation(-centre))
    obj.name = final_name

# Croissant : à plat dans le plan XZ Blender (XY Godot), cornes vers le haut, centré.
crescent = objects["crescent"]
lo, hi = bounds(crescent)
centre = Vector(((lo[0] + hi[0]) / 2.0, (lo[1] + hi[1]) / 2.0, (lo[2] + hi[2]) / 2.0))
place(crescent, Matrix.Scale(0.36 / (hi[0] - lo[0]), 4) @ Matrix.Translation(-centre))
crescent.name = "Fragment"
twin = crescent.copy()            # même maillage : severe_crescents.gd duplique « Fragment » et « Fragment2 »
twin.name = "Fragment2"
scene.collection.objects.link(twin)


def empty(name, location=(0.0, 0.0, 0.0)):
    node = bpy.data.objects.new(name, None)
    node.location = location
    scene.collection.objects.link(node)
    return node


def export(filename, roots):
    bpy.ops.object.select_all(action="DESELECT")
    for root in roots:
        root.select_set(True)
        for child in root.children_recursive:
            child.select_set(True)
    path = os.path.join(OUT, filename)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_apply=True,
                              export_image_format="WEBP", export_image_quality=90, export_yup=True,
                              export_animations=False)
    print("OK", path, f"{os.path.getsize(path) / 1024:.0f} ko")


export("wpn_epee_fantassin.glb", [sword])
equipment = empty("Equipment")
objects["rempart_l"].parent = equipment
objects["rempart_l"].location = (-0.69, 0.0, 0.63)
objects["rempart_r"].parent = equipment
objects["rempart_r"].location = (0.69, 0.0, 0.63)
export("wpn_remparts_breche.glb", [equipment])
tools = empty("Equipment")
holder = empty("Croissant", (0.0, 0.0, 0.35))
holder.parent = tools
crescent.parent = holder
crescent.location = (0.27, 0.0, 0.0)
twin.parent = holder
twin.location = (-0.27, 0.0, 0.0)
export("wpn_croissant_severe.glb", [tools])

if PREVIEW:
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "weapons_preview.blend"))

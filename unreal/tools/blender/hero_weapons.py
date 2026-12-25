"""Armes portées en jeu par Sévère et Brèche, à la qualité de la vitrine de la forge (contrôle AAA R80, HF-35).

La vitrine (render_forge_weapons.py, forge_weapon_breche.py) montre des armes plus fines que celles du jeu : l'éclat de
Sévère y est un croissant d'obsidienne taillé en coquilles, le Rempart de Brèche l'image du concept v2 validé. Ce script
en tire des versions allégées pour le combat, GLB propres à Unreal (source « unreal_props » de models.json) :
- wpn_severe_eclats : l'éclat de la vitrine (même code, graines 11 et 12). Sa lame lisse en 64 × 20 quads (2 556
  triangles, tranchant ébréché compris, sans pli), ses coquilles et ses fissures de lave cuites depuis la fine en cartes
  1024. Couché à plat, corde le long de −Z glTF, ventre vers +X, longueur crescent_shape > length (0,56 m) : la place,
  l'axe et la longueur de l'éclat du jeu (obsidian_shard.gd). Plus large et plus épais que lui, comme la vitrine.
- wpn_remparts_breche : le Rempart v2 en blocs de grès sculptés (hero_weapons_breche.py), sur le contour de la vitrine
  creusé côté héros (rempart_profile.py) : voussoirs biseautés, bloc de gemme, bandeau, deux arcades percées dans l'axe
  de la caméra du jeu, doublure de fer foncé à traverses. Nœuds RempartL et RempartR sous « Equipment », à (±0,69 ; 0,63) m,
  comme le modèle Tripo du jeu.

Usage :  python3 unreal/tools/blender/hero_weapons.py [severe|breche ...]
Sortie : unreal/tools/props/wpn_severe_eclats.glb, unreal/tools/props/wpn_remparts_breche.glb
Rien n'est lu ni écrit côté Godot : le jeu Godot garde ses armes.
"""
import math
import os
import sys

import bpy
import bmesh  # noqa: E402  (après bpy)
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
REPO = os.path.abspath(os.path.join(TOOLS, "..", ".."))
OUT = os.path.join(TOOLS, "props")
sys.path.insert(0, TOOLS)
import render_forge_weapons as vitrine  # noqa: E402  (l'éclat de la vitrine, même code)

TEX = 1024


# --- Atelier de cuisson ------------------------------------------------------------------------------------------------

def reset():
	bpy.ops.wm.read_factory_settings(use_empty=True)
	scene = bpy.context.scene
	scene.render.engine = "CYCLES"
	scene.cycles.device = "CPU"
	scene.cycles.samples = 16
	scene.render.bake.margin = 6
	return scene


def link(ob):
	if ob.name not in bpy.context.scene.collection.objects:
		bpy.context.scene.collection.objects.link(ob)
	return ob


def select_only(*obs):
	bpy.ops.object.select_all(action="DESELECT")
	for ob in obs:
		ob.select_set(True)
	bpy.context.view_layer.objects.active = obs[-1]


def unwrap(ob, angle=60.0, margin=0.004):
	select_only(ob)
	bpy.ops.object.mode_set(mode="EDIT")
	bpy.ops.mesh.select_all(action="SELECT")
	bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=margin, area_weight=1.0)
	bpy.ops.object.mode_set(mode="OBJECT")


def bake(low, high, kind, size=TEX, extrusion=0.0, deviation=0.0):
	"""Une carte de `low` (UV) : propre matière (high = None) ou depuis `high` (sélectionné vers actif). Pixels
	linéaires (h, w, 4), haut de l'image en premier."""
	img = bpy.data.images.new(f"bake_{kind}", size, size, alpha=False, float_buffer=True)
	img.colorspace_settings.name = "Non-Color"
	for mat in low.data.materials:
		node = mat.node_tree.nodes.new("ShaderNodeTexImage")
		node.image = img
		mat.node_tree.nodes.active = node
	scene = bpy.context.scene
	scene.render.bake.use_selected_to_active = high is not None
	scene.render.bake.cage_extrusion = extrusion
	scene.render.bake.max_ray_distance = deviation
	if kind == "DIFFUSE":
		scene.render.bake.use_pass_direct = scene.render.bake.use_pass_indirect = False
		scene.render.bake.use_pass_color = True
	select_only(*([high] if high else []), low)
	# Marge large : les fonds de l'atlas prennent la couleur des îlots voisins, sans couture sombre dans les mips
	bpy.ops.object.bake(type=kind, normal_space="TANGENT", margin=max(size // 16, 6), margin_type="EXTEND")
	px = np.empty(size * size * 4, dtype=np.float32)
	img.pixels.foreach_get(px)
	for mat in low.data.materials:
		mat.node_tree.nodes.remove(mat.node_tree.nodes.active)
	bpy.data.images.remove(img)
	return px.reshape(size, size, 4)[::-1].copy()


def to_srgb(lin):
	lin = np.clip(lin, 0.0, 1.0)
	return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * np.power(lin, 1 / 2.4) - 0.055)


def save_png(pixels, path):
	"""(h, w, 3 ou 4) dans [0, 1] → PNG 8 bits (haut de l'image en premier)."""
	h, w, c = pixels.shape
	img = bpy.data.images.new(os.path.basename(path), w, h, alpha=c == 4)
	img.colorspace_settings.name = "Non-Color"
	flat = np.ones((h, w, 4), dtype=np.float32)
	flat[..., :c] = pixels
	img.pixels.foreach_set(flat[::-1].ravel())
	img.filepath_raw, img.file_format = path, "PNG"
	img.save()
	return img


def game_material(name, maps, emissive_strength=0.0):
	"""Matière glTF : couleur (sRGB), métal/rugosité (B/G), normale (OpenGL), lueur (sRGB) et sa force."""
	mat = bpy.data.materials.new(name)
	mat.use_nodes = True
	mat.use_backface_culling = True   # volumes fermés : glTF doubleSided = false
	nodes, link_ = mat.node_tree.nodes, mat.node_tree.links.new
	bsdf = nodes["Principled BSDF"]

	def tex(key, color):
		node = nodes.new("ShaderNodeTexImage")
		node.image = maps[key]
		node.image.colorspace_settings.name = "sRGB" if color else "Non-Color"
		return node

	link_(tex("color", True).outputs[0], bsdf.inputs["Base Color"])
	split = nodes.new("ShaderNodeSeparateColor")
	link_(tex("orm", False).outputs[0], split.inputs[0])
	link_(split.outputs[1], bsdf.inputs["Roughness"])
	link_(split.outputs[2], bsdf.inputs["Metallic"])
	normal = nodes.new("ShaderNodeNormalMap")
	link_(tex("normal", False).outputs[0], normal.inputs["Color"])
	link_(normal.outputs[0], bsdf.inputs["Normal"])
	if emissive_strength > 0:
		link_(tex("emit", True).outputs[0], bsdf.inputs["Emission Color"])
		bsdf.inputs["Emission Strength"].default_value = emissive_strength
	return mat


def tame_normals(rgb, min_z=0.45):
	"""Carte de normales (0..1) : aux tranchants, le rayon de cuisson frôle la fine et rend des pentes folles (z ≤ 0) ;
	on les ramène à au plus ~63° de la normale du maillage, que le volume allégé porte déjà (ébréchures comprises)."""
	n = rgb * 2.0 - 1.0
	xy = n[..., :2]
	z = np.maximum(n[..., 2], min_z)
	room = np.sqrt(np.maximum(1.0 - z * z, 0.0))
	length = np.linalg.norm(xy, axis=-1)
	xy = xy * np.minimum(1.0, room / np.maximum(length, 1e-6))[..., None]
	out = np.concatenate([xy, z[..., None]], -1)
	out /= np.linalg.norm(out, axis=-1, keepdims=True)
	return np.clip(out * 0.5 + 0.5, 0.0, 1.0)


def widen_glow(emit, reach=2, halo=10, halo_gain=0.22):
	"""Fissures de lave lisibles à la caméra du jeu (3,9 m) : le filet cuit fait 1 à 2 texels et disparaît au
	mipmap. On l'épaissit (maximum sur `reach` texels, à 60 %) et on ajoute un halo doux de basse fréquence."""
	def shift_max(a, r):
		out = a.copy()
		for dy in range(-r, r + 1):
			for dx in range(-r, r + 1):
				if dx * dx + dy * dy <= r * r:
					out = np.maximum(out, np.roll(np.roll(a, dy, 0), dx, 1))
		return out

	def blur(a, r):
		for axis in (0, 1):
			c = np.cumsum(np.pad(a, [(r + 1, r) if k == axis else (0, 0) for k in range(3)], mode="edge"), axis=axis)
			a = (np.take(c, range(2 * r + 1, c.shape[axis]), axis) - np.take(c, range(0, c.shape[axis] - 2 * r - 1), axis)) / (2 * r + 1)
		return a

	thick = np.maximum(emit, 0.6 * shift_max(emit, reach))
	return thick + halo_gain * blur(thick, halo)


def bake_set(low, high, prefix, folder, extrusion=0.0, deviation=0.0, emissive=True, metal=None, glow=False):
	"""Cuit couleur, rugosité, normale (et lueur) de `low` et rend les images prêtes pour game_material."""
	color = bake(low, high, "DIFFUSE", extrusion=extrusion, deviation=deviation)
	rough = bake(low, high, "ROUGHNESS", extrusion=extrusion, deviation=deviation)
	normal = bake(low, high, "NORMAL", extrusion=extrusion, deviation=deviation)
	maps = {"color": save_png(to_srgb(color[..., :3]), os.path.join(folder, prefix + "_color.png"))}
	orm = np.zeros(rough.shape[:2] + (3,), dtype=np.float32)
	orm[..., 0] = 1.0
	orm[..., 1] = np.clip(rough[..., 0], 0.0, 1.0)
	orm[..., 2] = 0.0 if metal is None else metal(low)
	maps["orm"] = save_png(orm, os.path.join(folder, prefix + "_orm.png"))
	maps["normal"] = save_png(tame_normals(normal[..., :3]), os.path.join(folder, prefix + "_normal.png"))
	strength = 0.0
	if emissive:
		emit = bake(low, high, "EMIT", extrusion=extrusion, deviation=deviation)[..., :3]
		if glow:
			emit = widen_glow(emit)
		strength = float(max(emit.max(), 1e-3))
		maps["emit"] = save_png(to_srgb(emit / strength), os.path.join(folder, prefix + "_emit.png"))
	return maps, strength


def export(path, roots):
	select_only(*[o for r in roots for o in [r] + list(r.children_recursive)])
	bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_apply=True,
	                          export_image_format="AUTO", export_yup=True, export_extras=False, export_animations=False)


# --- Sévère : éclats d'obsidienne -------------------------------------------------------------------------------------

SHARD_LENGTH = 0.56   # heroes/severe.json > crescent_shape > length (échelle 1 ; orbit.size_first est posée par le code)
SHARD_GRID = (64, 20)   # sections le long de l'arc × points par section : 2 556 triangles avec les bouts


def severe_piece(seed, name, folder):
	# La lame lisse de la vitrine en peu de quads (sans pli au tranchant), les enlèvements cuits depuis la fine
	high, low = vitrine.obsidian_shard(seed, low=SHARD_GRID)
	high.name = f"high_{name}"
	high.matrix_world = Matrix.Identity(4)
	low.name = name
	low.data.polygons.foreach_set("use_smooth", [True] * len(low.data.polygons))
	low.data.set_sharp_from_angle(angle=math.radians(40))
	unwrap(low, 66.0)
	bake_mat = bpy.data.materials.new("bake")
	bake_mat.use_nodes = True
	low.data.materials.append(bake_mat)
	maps, strength = bake_set(low, high, f"eclat_{seed}", folder, extrusion=0.02, deviation=0.045, glow=True)
	low.data.materials.clear()
	low.data.materials.append(game_material(f"obsidienne_{seed - 11}", maps, strength))
	bpy.data.objects.remove(high)
	# Repère du jeu (Blender) : corde le long de Y (pointe de l'arc, s = 1, vers +Y = −Z glTF), ventre vers +X, à plat
	turn = Matrix(((0, 0, 1, 0), (-1, 0, 0, 0), (0, -1, 0, 0), (0, 0, 0, 1)))
	low.matrix_world = turn
	select_only(low)
	bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
	pts = np.array([v.co[:] for v in low.data.vertices])
	lo, hi = pts.min(0), pts.max(0)
	k = SHARD_LENGTH / (hi[1] - lo[1])
	mid = (lo + hi) / 2
	for v in low.data.vertices:
		v.co = (Vector(v.co) - Vector((mid[0] - 0.03 / k, mid[1], mid[2]))) * k
	return low


def build_severe(folder):
	reset()
	root = link(bpy.data.objects.new("Eclats", None))
	for seed, name in ((11, "Fragment"), (12, "Fragment2")):
		piece = severe_piece(seed, name, folder)
		piece.data.name = f"eclat_{seed - 11}"
		piece.parent = root
	export(os.path.join(OUT, "wpn_severe_eclats.glb"), [root])


if __name__ == "__main__":
	import tempfile
	which = [a for a in sys.argv[1:] if not a.startswith("-")] or ["severe", "breche"]
	os.makedirs(OUT, exist_ok=True)
	with tempfile.TemporaryDirectory() as tmp:
		if "severe" in which:
			build_severe(tmp)
		if "breche" in which:
			import hero_weapons_breche
			hero_weapons_breche.build(tmp)

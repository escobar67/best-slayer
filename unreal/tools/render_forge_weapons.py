#!/usr/bin/env python3
"""Planches animées des armes de la vitrine de la forge, rendues dans Blender (Cycles), sans PC ni Unreal.

	python3 -m venv /tmp/v && /tmp/v/bin/pip install bpy
	/tmp/v/bin/python unreal/tools/render_forge_weapons.py [héros…]

Chaque planche (Data/forge/weapon_<héros>.png) montre l'arme du jeu qui pivote doucement : COLS × ROWS images, de −SWAY à
+SWAY degrés. BSForgeScreen.cpp les joue en aller-retour en fondant deux images voisines. Demain-9 garde son image peinte
(assets/ui/v3/weapon_demain_9.png) : ses talons ne sont pas une pièce à part. À relancer si une arme change.

Vue en grand, l'arme demande plus que le modèle tenu en main (contrôle AAA U48) :
- Fantassin : l'épée réellement portée en jeu, dans sa source non réduite (9 662 triangles) et ses textures 2048.
- Sévère : l'éclat du jeu compte 126 triangles. Même arc, mêmes braises, mais taillé comme une vraie lame d'obsidienne :
  des centaines d'enlèvements en coquille, arêtes nettes entre eux, tranchant dentelé, lave dans les fissures.
- Brèche : forge_weapon_breche.py, d'après l'image du concept validé.
"""
import math
import os
import pathlib
import sys
import tempfile

import bpy
import mathutils
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS = ROOT / "assets/models/weapons"
OUT = ROOT / "unreal/BestSlayer/Data/forge"
COLS, ROWS, W, H = 6, 4, 510, 720
OVER = 2   # rendu deux fois plus grand puis réduit : contour lisse en 1440p
SWAY = {"fantassin": 20.0, "severe": 9.0}   # l'éclat, large et bosselé, se dédouble entre deux poses trop écartées
PREVIEW = os.environ.get("BS_WEAPON_PREVIEW", "")   # « 0,12,23 » : ces images seules, dans /tmp, sans écrire la planche
# héros : fichier, pièce gardée (vide : toutes), angle de départ, inclinaison, demi-hauteur cadrée, gain des lumières
WEAPONS = {
	"fantassin": ("source/wpn_epee_fantassin_tripo_raw.glb", "", 200.0, 10.0, 1.09, 0.8),
	"severe": ("", "", 0.0, 14.0, 1.2, 1.0),
}


def light(scene, loc, color, energy, size):
	data = bpy.data.lights.new("l", "AREA")
	data.color, data.energy, data.size = color, energy, size
	ob = bpy.data.objects.new("l", data)
	ob.location = loc
	ob.rotation_euler = (-mathutils.Vector(loc)).to_track_quat("-Z", "Y").to_euler()
	scene.collection.objects.link(ob)


def sword_look(ob):
	"""Textures de l'épée en jeu (tools/art/epee_fantassin_tripo.py) : la source Tripo ne porte que la couleur de base."""
	mat = bpy.data.materials.new("epee")
	mat.use_nodes = True
	n, link = mat.node_tree.nodes, mat.node_tree.links.new
	bsdf = n["Principled BSDF"]

	def image(kind, data):
		t = n.new("ShaderNodeTexImage")
		t.image = bpy.data.images.load(str(MODELS / f"wpn_epee_fantassin_tripo_{kind}.webp"))
		t.interpolation = "Cubic"
		if data:
			t.image.colorspace_settings.name = "Non-Color"
		return t.outputs[0]

	albedo = image("albedo", False)
	link(albedo, bsdf.inputs["Base Color"])
	link(image("emission", False), bsdf.inputs["Emission Color"])
	bsdf.inputs["Emission Strength"].default_value = 1.6
	split = n.new("ShaderNodeSeparateColor")
	link(image("orm", True), split.inputs[0])
	link(split.outputs[1], bsdf.inputs["Roughness"])
	link(split.outputs[2], bsdf.inputs["Metallic"])
	# Grain du métal et du cuir tiré de la couleur, arêtes adoucies
	soft = n.new("ShaderNodeBevel")
	soft.inputs["Radius"].default_value = 0.0025
	bump = n.new("ShaderNodeBump")
	bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.35, 0.002
	link(soft.outputs[0], bump.inputs["Normal"])
	link(albedo, bump.inputs["Height"])
	link(bump.outputs[0], bsdf.inputs["Normal"])
	ob.data.materials.clear()
	ob.data.materials.append(mat)
	ob.data.polygons.foreach_set("use_smooth", [True] * len(ob.data.polygons))


def obsidian_shard(seed=11, low=None):
	"""Éclat de Sévère : l'arc de croissants_severe.py, débité en enlèvements conchoïdaux (Voronoï en coquilles).
	Aussi la source fine des éclats portés en jeu (blender/hero_weapons.py, seed 11 et 12) : avec low = (n, m), rend
	aussi la même lame avant les enlèvements, en n × m quads (tranchant ébréché compris), à cuire depuis la fine."""
	rng = np.random.default_rng(seed)
	n, m = 900, 260
	# Section : tranchant à l'extérieur, joues bombées, dos épais à l'intérieur
	key = np.array([(0.0, 0.0), (0.10, 0.30), (0.32, 0.78), (0.72, 1.0), (0.94, 0.72), (1.0, 0.0), (0.94, -0.72), (0.72, -1.0), (0.32, -0.78), (0.10, -0.30), (0.0, 0.0)])
	step = np.concatenate([[0], np.cumsum(np.hypot(*(np.diff(key, axis=0) * (1, 0.35)).T))])

	def blade(n, m):
		"""Lame lisse : n sections le long de l'arc, m points par section."""
		s = np.linspace(0.0, 1.0, n)[:, None]
		angle = np.radians(15 + 150 * s)
		swell = np.sin(np.pi * s ** 0.72)
		wide = 0.40 * np.clip(swell, 0, 1) ** 0.8 + 0.006
		thick = 0.13 * np.clip(swell, 0, 1) ** 0.6 + 0.004
		outer = 1.0 - 0.16 * np.abs(2 * s - 1) ** 2.2
		t = np.linspace(0, step[-1], m, endpoint=False)
		across, face = np.interp(t, step, key[:, 0])[None], np.interp(t, step, key[:, 1])[None]
		radius = outer - across * wide
		return s, angle, thick, across, np.stack([radius * np.cos(angle), face * thick, radius * np.sin(angle)], -1)

	s, angle, thick, across, p = blade(n, m)

	def normals(q):
		du = np.gradient(q, axis=0)
		dv = np.roll(q, -1, 1) - np.roll(q, 1, 1)
		k = np.cross(dv, du)
		return k / (np.linalg.norm(k, axis=-1, keepdims=True) + 1e-12)

	def scoops(q, count, size, depth, stretch):
		"""Coquilles : le fond de chaque cellule est creusé, l'arête entre deux voisines reste vive."""
		seeds = p.reshape(-1, 3)[rng.integers(0, n * m, count)] + rng.normal(0, 0.01, (count, 3))
		r = np.linalg.norm(q[..., [0, 2]], axis=-1)
		sr = np.linalg.norm(seeds[:, [0, 2]], axis=-1)
		a, sa = np.arctan2(q[..., 2], q[..., 0]), np.arctan2(seeds[:, 2], seeds[:, 0])
		best = np.full(q.shape[:2], 9.0)
		for i in range(count):   # l'éclat part du tranchant et file vers le dos : cellules allongées en travers de l'arc
			d = ((a - sa[i]) * r / size) ** 2 + ((r - sr[i]) / (size * stretch)) ** 2 + ((q[..., 1] - seeds[i, 1]) / size) ** 2
			best = np.minimum(best, d)
		return depth * (np.clip(best, 0, 1.4) - 0.7)

	envelope = np.clip(thick / 0.10, 0.05, 1.0)
	p = p + normals(p) * (scoops(p, 190, 0.105, 0.020, 1.9) * envelope)[..., None]
	p = p + normals(p) * (scoops(p, 700, 0.052, 0.0036, 1.6) * envelope)[..., None]
	# Tranchant ébréché : petites morsures irrégulières
	bite = np.zeros((n, 1))
	for at, w, d in zip(rng.uniform(0.05, 0.95, 26), rng.uniform(0.010, 0.030, 26), rng.uniform(0.004, 0.015, 26)):
		bite = np.maximum(bite, d * np.clip(1 - ((s - at) / w) ** 2, 0, 1))
	def chip(p, s, angle, across):
		pull = np.interp(s[:, 0], np.linspace(0.0, 1.0, n), bite[:, 0])[:, None] * np.clip(1 - across / 0.12, 0, 1)
		p[..., 0] -= pull * np.cos(angle)
		p[..., 2] -= pull * np.sin(angle)
		return p

	def grid_mesh(name, p):
		rows, cols = p.shape[:2]
		index = np.arange(rows * cols).reshape(rows, cols)
		quads = np.stack([index[:-1], np.roll(index, -1, 1)[:-1], np.roll(index, -1, 1)[1:], index[1:]], -1).reshape(-1, 4)
		mesh = bpy.data.meshes.new(name)
		mesh.from_pydata(p.reshape(-1, 3).tolist(), [], quads.tolist() + [index[0][::-1].tolist(), index[-1].tolist()])
		return mesh

	p = chip(p, s, angle, across)
	mesh = grid_mesh("eclat", p)
	mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
	mesh.set_sharp_from_angle(angle=math.radians(24))
	ob = bpy.data.objects.new("Eclat", mesh)
	bpy.context.scene.collection.objects.link(ob)

	mat = bpy.data.materials.new("obsidienne")
	mat.use_nodes = True
	nodes, link = mat.node_tree.nodes, mat.node_tree.links.new
	bsdf = nodes["Principled BSDF"]
	where = nodes.new("ShaderNodeTexCoord").outputs["Object"]

	def node(kind, **values):
		x = nodes.new("ShaderNode" + kind)
		for k, v in values.items():
			if k in x.bl_rna.properties:
				setattr(x, k, v)
			else:
				x.inputs[k].default_value = v
		return x

	def ramp(value, lo, hi, out_lo=0.0, out_hi=1.0):
		x = node("MapRange", interpolation_type="SMOOTHSTEP")
		link(value, x.inputs[0])
		for i, v in enumerate((lo, hi, out_lo, out_hi)):
			x.inputs[i + 1].default_value = v
		return x.outputs[0]

	def times(a, b, op="MULTIPLY"):
		x = node("Math", operation=op)
		for i, v in enumerate((a, b)):
			if hasattr(v, "is_output"):
				link(v, x.inputs[i])
			else:
				x.inputs[i].default_value = v
		return x.outputs[0]

	# Fissures : bords de cellules tordus par un bruit, une grande maille et une fine ; la lave n'affleure que par zones
	warp = node("TexNoise", Scale=5.0, Detail=5.0)
	link(where, warp.inputs["Vector"])
	bend = node("VectorMath", operation="MULTIPLY_ADD")
	link(warp.outputs["Color"], bend.inputs[0])
	bend.inputs[1].default_value = (0.22, 0.22, 0.22)
	link(where, bend.inputs[2])

	def crack(scale, width):
		v = node("TexVoronoi", feature="DISTANCE_TO_EDGE", Scale=scale)
		link(bend.outputs[0], v.inputs["Vector"])
		return v.outputs["Distance"], width

	big, w1 = crack(3.1, 0.021)
	fine, w2 = crack(8.5, 0.020)
	zone = node("TexNoise", Scale=2.3, Detail=2.0)
	link(where, zone.inputs["Vector"])
	alive = ramp(zone.outputs[0], 0.40, 0.62)
	hot = times(ramp(big, 0.0, w1, 1.0, 0.0), times(alive, 1.0, "MULTIPLY"))
	thin = times(ramp(fine, 0.0, w2, 0.38, 0.0), times(alive, alive))
	core = times(hot, thin, "MAXIMUM")
	halo = times(times(ramp(big, 0.0, 0.14, 1.0, 0.0), alive), 0.07)
	heat = times(times(times(core, core), 4.2), halo, "ADD")
	color = node("ValToRGB")
	color.color_ramp.elements[0].color, color.color_ramp.elements[0].position = (0.75, 0.035, 0.004, 1), 0.0
	color.color_ramp.elements[1].color, color.color_ramp.elements[1].position = (1.0, 0.46, 0.12, 1), 1.0
	mid = color.color_ramp.elements.new(0.45)
	mid.color = (1.0, 0.13, 0.015, 1)
	link(core, color.inputs[0])
	link(color.outputs[0], bsdf.inputs["Emission Color"])
	link(heat, bsdf.inputs["Emission Strength"])
	bsdf.inputs["Base Color"].default_value = (0.020, 0.018, 0.021, 1)
	bsdf.inputs["IOR"].default_value = 1.5
	bsdf.inputs["Coat Weight"].default_value = 0.22
	bsdf.inputs["Coat Roughness"].default_value = 0.22
	grain = node("TexNoise", Scale=26.0, Detail=6.0)
	link(where, grain.inputs["Vector"])
	link(ramp(grain.outputs[0], 0.35, 0.7, 0.26, 0.50), bsdf.inputs["Roughness"])
	# Ondes de choc concentriques de la cassure, et la fissure en creux
	wave = node("TexNoise", Scale=60.0, Detail=2.0)
	link(where, wave.inputs["Vector"])
	depth = times(times(wave.outputs[0], 0.12), times(ramp(big, 0.0, 0.05, 1.0, 0.0), -1.0), "ADD")
	bump = node("Bump", Strength=0.5, Distance=0.010)
	link(depth, bump.inputs["Height"])
	link(bump.outputs[0], bsdf.inputs["Normal"])
	mesh.materials.append(mat)
	# Même pose que l'éclat du jeu dans l'ancienne planche : ouverture à droite, pointes en haut et en bas
	ob.matrix_world = mathutils.Matrix.Rotation(math.radians(-90), 4, "Y")
	if low is None:
		return ob
	ls, langle, _, lacross, lp = blade(*low)
	lean = bpy.data.objects.new("EclatJeu", grid_mesh("eclat_jeu", chip(lp, ls, langle, lacross)))
	bpy.context.scene.collection.objects.link(lean)
	return ob, lean


def render(hero, tmp):
	name, keep, start, roll, half, gain = WEAPONS[hero]
	bpy.ops.wm.read_factory_settings(use_empty=True)
	if hero == "severe":
		obsidian_shard()
	else:
		bpy.ops.import_scene.gltf(filepath=str(MODELS / name))
	scene = bpy.context.scene
	bpy.context.view_layer.update()
	meshes = [o for o in scene.objects if o.type == "MESH"]
	print(hero, [o.name for o in meshes])
	kept = [meshes[int(keep)]] if keep.isdigit() else [o for o in meshes if keep in o.name]
	for o in meshes:
		o.hide_render = o not in kept
	if hero == "fantassin":
		sword_look(kept[0])
	pts = [o.matrix_world @ v.co for o in kept for v in o.data.vertices]
	lo = mathutils.Vector([min(p[i] for p in pts) for i in range(3)])
	hi = mathutils.Vector([max(p[i] for p in pts) for i in range(3)])
	size, center = hi - lo, (lo + hi) / 2
	axis = max(range(3), key=lambda i: size[i])
	up = [mathutils.Matrix.Rotation(-math.pi / 2, 4, "Y"), mathutils.Matrix.Rotation(math.pi / 2, 4, "X"), mathutils.Matrix.Identity(4)][axis]
	if hero == "fantassin":   # la source Tripo a la pointe en bas
		up = mathutils.Matrix.Rotation(math.pi, 4, "Y") @ up
	fit = up @ mathutils.Matrix.Scale(2 / size[axis], 4) @ mathutils.Matrix.Translation(-center)
	roots = [(o, o.matrix_world.copy()) for o in scene.objects if o.parent is None]
	light(scene, (2.2, -2.6, 2.4), (1, .84, .64), 230 * gain, 1.2)
	light(scene, (-2.4, 1.2, 1.6), (.55, .75, 1), (110 if hero == "severe" else 300) * gain, 1.6 if hero == "severe" else .8)
	light(scene, (-2.0, -2.4, .6), (.75, .82, 1), 45 * gain, 2)
	light(scene, (.3, -.9, -2.2), (1, .42, .14), 120 * gain, 1)
	world = bpy.data.worlds.new("w")
	scene.world = world
	world.use_nodes = True
	world.node_tree.nodes["Background"].inputs[0].default_value = (.05, .05, .055, 1)
	cam = bpy.data.cameras.new("c")
	cam.type, cam.ortho_scale = "ORTHO", 2 * half
	view = bpy.data.objects.new("c", cam)
	view.location, view.rotation_euler = (0, -8, 0), (math.pi / 2, 0, 0)
	scene.collection.objects.link(view)
	scene.camera = view
	r = scene.render
	r.resolution_x, r.resolution_y, r.film_transparent, r.engine = W * OVER, H * OVER, True, "CYCLES"
	r.image_settings.file_format, r.image_settings.color_mode = "PNG", "RGBA"
	scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.seed = 24, True, 7
	r.use_persistent_data = True
	scene.view_settings.view_transform = "AgX"
	scene.view_settings.look = "AgX - Medium High Contrast"
	n = COLS * ROWS
	for i in ([int(k) for k in PREVIEW.split(",")] if PREVIEW else range(n)):
		yaw = start - SWAY[hero] + 2 * SWAY[hero] * i / (n - 1)
		pose = mathutils.Matrix.Rotation(math.radians(roll), 4, "Y") @ mathutils.Matrix.Rotation(math.radians(yaw), 4, "Z") @ fit
		for o, base in roots:
			o.matrix_world = pose @ base
		r.filepath = f"{tmp}/{hero}_{i}.png"
		bpy.ops.render.render(write_still=True)
	if PREVIEW:
		sys.exit(0)
	return [f"{tmp}/{hero}_{i}.png" for i in range(n)]


def sheet(frames, path):
	"""Assemble les images en une planche avec les pixels de Blender (aucune dépendance de plus)."""
	big = np.zeros((ROWS * H, COLS * W, 4), dtype=np.float32)
	for i, f in enumerate(frames):
		im = bpy.data.images.load(f)
		im.colorspace_settings.name = "Non-Color"
		im.alpha_mode = "CHANNEL_PACKED"
		px = np.empty(W * H * OVER * OVER * 4, dtype=np.float32)
		im.pixels.foreach_get(px)
		# Réduction en alpha prémultiplié : aucun liseré clair ou sombre au bord
		px = px.reshape(H, OVER, W, OVER, 4)
		px[..., :3] *= px[..., 3:]
		px = px.mean(axis=(1, 3))
		px[..., :3] /= np.maximum(px[..., 3:], 1e-4)
		row, col = ROWS - 1 - i // COLS, i % COLS  # Blender range les lignes de bas en haut
		big[row * H:(row + 1) * H, col * W:(col + 1) * W] = px
	out = bpy.data.images.new("sheet", COLS * W, ROWS * H, alpha=True)
	out.colorspace_settings.name = "Non-Color"
	out.alpha_mode = "CHANNEL_PACKED"
	out.pixels.foreach_set(big.ravel())
	out.filepath_raw, out.file_format = str(path), "PNG"
	out.save()


if __name__ == "__main__":
	OUT.mkdir(parents=True, exist_ok=True)
	for hero_id in sys.argv[1:] or WEAPONS:
		with tempfile.TemporaryDirectory(delete=not PREVIEW) as folder:
			sheet(render(hero_id, folder), OUT / f"weapon_{hero_id}.png")

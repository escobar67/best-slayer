#!/usr/bin/env python3
"""Planches animées des armes de la vitrine de la forge, rendues dans Blender (Cycles), sans PC ni Unreal.

	python3 -m venv /tmp/v && /tmp/v/bin/pip install bpy
	/tmp/v/bin/python unreal/tools/render_forge_weapons.py [héros…]

Chaque planche (Data/forge/weapon_<héros>.png) montre l'arme du jeu qui pivote doucement : COLS × ROWS images, de −SWAY à
+SWAY degrés. BSForgeScreen.cpp les joue en aller-retour en fondant deux images voisines. Demain-9 garde son image peinte
(assets/ui/v3/weapon_demain_9.png) : ses talons ne sont pas une pièce à part. À relancer si une arme change.
"""
import math
import pathlib
import sys
import tempfile

import bpy
import mathutils

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS = ROOT / "assets/models/weapons"
OUT = ROOT / "unreal/BestSlayer/Data/forge"
COLS, ROWS, W, H = 6, 4, 510, 720
SWAY = 20.0
# héros : fichier, pièce gardée (vide : toutes), angle de départ, inclinaison, demi-hauteur cadrée, gain des lumières
WEAPONS = {
	"fantassin": ("wpn_epee_fantassin.glb", "", 200.0, 10.0, 1.09, 1.0),
	"severe": ("wpn_croissant_severe.glb", "0", 25.0, 14.0, 1.2, 1.25),
	"breche": ("wpn_remparts_breche.glb", "RempartL", 45.0, 4.0, 1.42, 0.5),
}


def light(scene, loc, color, energy, size):
	data = bpy.data.lights.new("l", "AREA")
	data.color, data.energy, data.size = color, energy, size
	ob = bpy.data.objects.new("l", data)
	ob.location = loc
	ob.rotation_euler = (-mathutils.Vector(loc)).to_track_quat("-Z", "Y").to_euler()
	scene.collection.objects.link(ob)


def render(hero, tmp):
	name, keep, start, roll, half, gain = WEAPONS[hero]
	bpy.ops.wm.read_factory_settings(use_empty=True)
	bpy.ops.import_scene.gltf(filepath=str(MODELS / name))
	scene = bpy.context.scene
	bpy.context.view_layer.update()
	meshes = [o for o in scene.objects if o.type == "MESH"]
	print(hero, [o.name for o in meshes])
	kept = [meshes[int(keep)]] if keep.isdigit() else [o for o in meshes if keep in o.name]
	for o in meshes:
		o.hide_render = o not in kept
	pts = [o.matrix_world @ v.co for o in kept for v in o.data.vertices]
	lo = mathutils.Vector([min(p[i] for p in pts) for i in range(3)])
	hi = mathutils.Vector([max(p[i] for p in pts) for i in range(3)])
	size, center = hi - lo, (lo + hi) / 2
	axis = max(range(3), key=lambda i: size[i])
	up = [mathutils.Matrix.Rotation(-math.pi / 2, 4, "Y"), mathutils.Matrix.Rotation(math.pi / 2, 4, "X"), mathutils.Matrix.Identity(4)][axis]
	fit = up @ mathutils.Matrix.Scale(2 / size[axis], 4) @ mathutils.Matrix.Translation(-center)
	roots = [(o, o.matrix_world.copy()) for o in scene.objects if o.parent is None]
	light(scene, (2.2, -2.6, 2.4), (1, .84, .64), 230 * gain, 1.2)
	light(scene, (-2.4, 1.2, 1.6), (.55, .75, 1), 300 * gain, .8)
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
	r.resolution_x, r.resolution_y, r.film_transparent, r.engine = W, H, True, "CYCLES"
	r.image_settings.file_format, r.image_settings.color_mode = "PNG", "RGBA"
	scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.seed = 32, True, 7
	scene.view_settings.view_transform = "AgX"
	scene.view_settings.look = "AgX - Medium High Contrast"
	n = COLS * ROWS
	for i in range(n):
		yaw = start - SWAY + 2 * SWAY * i / (n - 1)
		pose = mathutils.Matrix.Rotation(math.radians(roll), 4, "Y") @ mathutils.Matrix.Rotation(math.radians(yaw), 4, "Z") @ fit
		for o, base in roots:
			o.matrix_world = pose @ base
		r.filepath = f"{tmp}/{hero}_{i}.png"
		bpy.ops.render.render(write_still=True)
	return [f"{tmp}/{hero}_{i}.png" for i in range(n)]


def sheet(frames, path):
	"""Assemble les images en une planche avec les pixels de Blender (aucune dépendance de plus)."""
	import numpy as np
	big = np.zeros((ROWS * H, COLS * W, 4), dtype=np.float32)
	for i, f in enumerate(frames):
		im = bpy.data.images.load(f)
		im.colorspace_settings.name = "Non-Color"
		im.alpha_mode = "CHANNEL_PACKED"
		px = np.empty(W * H * 4, dtype=np.float32)
		im.pixels.foreach_get(px)
		row, col = ROWS - 1 - i // COLS, i % COLS  # Blender range les lignes de bas en haut
		big[row * H:(row + 1) * H, col * W:(col + 1) * W] = px.reshape(H, W, 4)
	out = bpy.data.images.new("sheet", COLS * W, ROWS * H, alpha=True)
	out.colorspace_settings.name = "Non-Color"
	out.alpha_mode = "CHANNEL_PACKED"
	out.pixels.foreach_set(big.ravel())
	out.filepath_raw, out.file_format = str(path), "PNG"
	out.save()


OUT.mkdir(parents=True, exist_ok=True)
for hero_id in sys.argv[1:] or WEAPONS:
	with tempfile.TemporaryDirectory() as folder:
		sheet(render(hero_id, folder), OUT / f"weapon_{hero_id}.png")

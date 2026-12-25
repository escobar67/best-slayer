"""Planche avant/après des armes portées par Sévère et Brèche, vues de la caméra du jeu (contrôle AAA R80).

	python3 unreal/tools/blender/hero_weapons_preview.py <éclats_avant.glb> <sortie.png>

<éclats_avant.glb> : les éclats du jeu Godot (godot --headless -s unreal/tools/export_severe_shards.gd -- <fichier>).
Caméra de hero_controller.json > camera : pivot à 1,6 m, bras de 3,9 m, épaule à 1,1 m, tangage −10°, champ 70°.
Rangée du haut : à la distance de jeu ; rangée du bas : de près, à côté de la vitrine de la forge. Rendu Blender
approché (pas une capture Unreal) : sol et lumières de nuit simples, héros dans sa pose de repos.
"""
import math
import os
import sys
import tempfile

import bpy
from mathutils import Euler, Matrix, Vector
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
CHAR = os.path.join(REPO, "assets", "models", "characters")
PROPS = os.path.join(REPO, "unreal", "tools", "props")
FORGE = os.path.join(REPO, "unreal", "BestSlayer", "Data", "forge")
W, H = 960, 640


def scene_base():
	bpy.ops.wm.read_factory_settings(use_empty=True)
	sc = bpy.context.scene
	sc.render.engine = "CYCLES"
	sc.cycles.samples, sc.cycles.use_denoising = 48, True
	sc.render.resolution_x, sc.render.resolution_y = W, H
	sc.view_settings.view_transform = "AgX"
	world = bpy.data.worlds.new("w")
	sc.world = world
	world.use_nodes = True
	world.node_tree.nodes["Background"].inputs[0].default_value = (0.012, 0.013, 0.02, 1)
	bpy.ops.mesh.primitive_plane_add(size=40)
	floor = bpy.context.object
	mat = bpy.data.materials.new("sol")
	mat.use_nodes = True
	mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.03, 0.03, 0.035, 1)
	mat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.9
	floor.data.materials.append(mat)
	for loc, energy, color, size in (((-4, 3, 7), 2600, (0.62, 0.72, 1.0), 4), ((4, -5, 3), 900, (1.0, 0.7, 0.45), 3), ((2, 6, 2.5), 700, (0.7, 0.75, 1.0), 3)):
		light = bpy.data.objects.new("l", bpy.data.lights.new("l", "AREA"))
		light.data.energy, light.data.color, light.data.size = energy, color, size
		light.location = loc
		light.rotation_euler = (Vector((0, 0, 1)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
		sc.collection.objects.link(light)
	return sc


def load(path, scale=1.0, where=Matrix.Identity(4)):
	before = set(bpy.data.objects)
	bpy.ops.import_scene.gltf(filepath=path)
	new = [o for o in bpy.data.objects if o not in before]
	root = bpy.data.objects.new("root", None)
	bpy.context.scene.collection.objects.link(root)
	for o in new:
		if o.parent is None:
			o.parent = root
	root.matrix_world = where @ Matrix.Scale(scale, 4)
	for o in new:
		if o.animation_data and o.animation_data.action is None and bpy.data.actions:
			idle = [a for a in bpy.data.actions if "idle" in a.name.lower()] or list(bpy.data.actions)
			o.animation_data.action = idle[0]
			if idle[0].slots:
				o.animation_data.action_slot = idle[0].slots[0]
	bpy.context.scene.frame_set(1)
	return root, new


def camera(sc, eye, target, lens_fov=70.0):
	cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
	cam.data.sensor_fit = "VERTICAL"
	cam.data.angle_y = math.radians(lens_fov)
	cam.location = eye
	cam.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
	sc.collection.objects.link(cam)
	sc.camera = cam


def game_camera(sc):
	"""Derrière le héros (qui regarde −Y Blender), épaule à droite, tangage −10°."""
	pitch = math.radians(10.0)
	pivot = Vector((-1.1, 0.0, 1.6))   # la droite d'un héros tourné vers −Y est −X
	back = Vector((0.0, math.cos(pitch), math.sin(pitch))) * 3.9
	camera(sc, pivot + back, pivot + Vector((0, -6, -6 * math.tan(pitch))))


def severe_shards(path, size=1.25):
	"""Trois éclats sur l'orbite « épaules » (orbit > patterns > epaules : rayons 0,95 × 0,85 m à 1,45 m, inclinés 20°)."""
	for k, angle in enumerate((40.0, 160.0, 280.0)):
		a = math.radians(angle)
		at = Vector((0.95 * math.cos(a), -0.85 * math.sin(a), 1.45 + 0.12 * math.sin(2 * a)))
		heading = Vector((-math.sin(a) * 0.95, -math.cos(a) * 0.85, 0)).normalized()
		yaw = math.atan2(heading.x, heading.y)   # pointe de l'éclat (+Y Blender) dans le sens de la course
		where = Matrix.Translation(at) @ Euler((math.radians(20.0) * math.cos(a), 0, -yaw)).to_matrix().to_4x4()
		root, objs = load(path, size, where)
		names = [o for o in objs if o.type == "MESH"]
		for o in names:
			o.hide_render = (k % 2 == 0) != (o.name.startswith("Fragment") and not o.name.startswith("Fragment2"))


def shot(path):
	bpy.context.scene.render.filepath = path
	bpy.ops.render.render(write_still=True)
	return Image.open(path).convert("RGB")


def bounds(objs):
	pts = [o.matrix_world @ Vector(c) for o in objs if o.type == "MESH" for c in o.bound_box]
	lo = Vector([min(p[i] for p in pts) for i in range(3)])
	hi = Vector([max(p[i] for p in pts) for i in range(3)])
	return lo, hi


def hero_scene(hero, weapon):
	"""Héros à sa taille de jeu (heroes/<id>.json > stature > height_m), arme placée comme dans Unreal."""
	sc = scene_base()
	height = {"breche": 2.06, "severe": 1.98}[hero]
	root, objs = load(os.path.join(CHAR, f"chr_{hero}_tripo.glb"))
	# Le GLB porte aussi une icosphère d'essai plus haute que le corps : elle fausserait la taille, on l'écarte
	for o in objs:
		if o.type == "MESH" and o.name.startswith("Icosphere"):
			o.hide_render = True
	lo, hi = bounds([o for o in objs if o.type == "MESH" and not o.name.startswith("Icosphere")])
	root.matrix_world = Matrix.Scale(height / (hi.z - lo.z), 4) @ Matrix.Translation((0, 0, -lo.z))
	bpy.context.view_layer.update()
	if hero == "breche":
		# BSBrecheKit > TickHeldWalls au repos : (±0,69 ; 0,18 en arrière ; 1,31) m × stature 1,075 ; le milieu de la
		# pièce va à ce point (BSRosterPresenter > PlaceProp), dans l'orientation du GLB
		root, objs = load(weapon, 1.075)
		bpy.context.view_layer.update()
		for o in objs:
			if o.type != "MESH":
				continue
			lo, hi = bounds([o])
			side = 1.0 if (lo.x + hi.x) > 0 else -1.0
			o.matrix_world = Matrix.Translation(Vector((side * 0.69, 0.18, 1.31)) * 1.075 - (lo + hi) / 2) @ o.matrix_world
	else:
		severe_shards(weapon)
	return sc


def main(old_shards, out):
	tmp = tempfile.mkdtemp()
	cases = {
		"breche": (os.path.join(REPO, "assets", "models", "weapons", "wpn_remparts_breche.glb"), os.path.join(PROPS, "wpn_remparts_breche.glb")),
		"severe": (old_shards, os.path.join(PROPS, "wpn_severe_eclats.glb")),
	}
	tiles = {}
	for hero, (before, after) in cases.items():
		for label, path in (("avant", before), ("apres", after)):
			sc = hero_scene(hero, path)
			game_camera(sc)
			tiles[hero, label, "jeu"] = shot(os.path.join(tmp, f"{hero}_{label}_jeu.png"))
			eye = Vector((2.6, -3.4, 2.1)) if hero == "breche" else Vector((2.2, -3.0, 2.6))
			camera(sc, eye, Vector((0, 0, 1.3 if hero == "breche" else 1.45)), 40.0)
			tiles[hero, label, "pres"] = shot(os.path.join(tmp, f"{hero}_{label}_pres.png"))
	font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 26)
	board = Image.new("RGB", (W * 3 + 40, (H + 50) * 4), (18, 18, 22))
	draw = ImageDraw.Draw(board)
	for r, hero in enumerate(("breche", "severe")):
		for row, kind in enumerate(("jeu", "pres")):
			y = (r * 2 + row) * (H + 50)
			for c, label in enumerate(("avant", "apres")):
				board.paste(tiles[hero, label, kind], (c * (W + 20), y + 44))
				title = "{} — {} — {}".format({"breche": "Brèche", "severe": "Sévère"}[hero], "avant" if label == "avant" else "après",
				                              "caméra du jeu (3,9 m)" if kind == "jeu" else "de près")
				draw.text((c * (W + 20) + 10, y + 8), title, fill=(230, 225, 215), font=font)
			if kind == "pres":
				sheet = Image.open(os.path.join(FORGE, f"weapon_{hero}.png")).convert("RGBA").crop((0, 0, 510, 720))
				tile = Image.new("RGB", (W, H), (18, 18, 22))
				small = sheet.resize((int(510 * H / 720), H))
				tile.paste(small, ((W - small.width) // 2, 0), small)
				board.paste(tile, (2 * (W + 20), y + 44))
				draw.text((2 * (W + 20) + 10, y + 8), "vitrine de la forge", fill=(230, 225, 215), font=font)
	board.save(out)
	print("planche :", out)


if __name__ == "__main__":
	args = [a for a in sys.argv[1:]]
	main(args[-2], args[-1])

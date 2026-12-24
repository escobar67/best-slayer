"""Planche de silhouettes noires du Rempart de Brèche (contrôle AAA R83) : la vitrine, le nouveau et l'ancien Rempart
au même angle (de flanc, orthographique), puis Brèche de dos à la caméra du jeu (3,9 m), ancien et nouveau.

	python3 unreal/tools/blender/rempart_silhouettes.py <nouveau.glb> <sortie.png>
	BS_SHEET_FINAL=1 … : ajoute les rendus finaux (de dos à 3,9 m et de près, ancien à côté)

Le contour de la vitrine est le masque de forge_weapon_breche.cutout (vue 3 du concept), relevé dans rempart_profile.json ; le recouvrement (IoU) entre
ce masque et le flanc du nouveau Rempart est écrit sur la planche.
"""
import math
import os
import sys
import tempfile

import bpy
import numpy as np
from mathutils import Matrix, Vector
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hero_weapons_preview as pv  # noqa: E402

REPO = pv.REPO
OLD = os.path.join(REPO, "assets", "models", "weapons", "wpn_remparts_breche.glb")
PROFILE = os.path.join(HERE, "rempart_profile.json")
T = 520


def flat(sc, objs, grey):
	"""Silhouettes : chaque maille en aplat (émission), fond blanc."""
	mat = bpy.data.materials.new(f"aplat_{grey}")
	mat.use_nodes = True
	nt = mat.node_tree
	nt.nodes.clear()
	out = nt.nodes.new("ShaderNodeOutputMaterial")
	em = nt.nodes.new("ShaderNodeEmission")
	em.inputs[0].default_value = (grey, grey, grey, 1)
	nt.links.new(em.outputs[0], out.inputs[0])
	for o in objs:
		if o.type == "MESH":
			o.data.materials.clear()
			o.data.materials.append(mat)


def blank(size):
	bpy.ops.wm.read_factory_settings(use_empty=True)
	sc = bpy.context.scene
	sc.render.engine = "CYCLES"
	sc.cycles.samples, sc.cycles.device = 4, "CPU"
	sc.render.resolution_x, sc.render.resolution_y = size
	sc.view_settings.view_transform = "Standard"
	w = bpy.data.worlds.new("w")
	sc.world = w
	w.use_nodes = True
	w.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
	return sc


def side_view(path, pick):
	"""Pièce `pick` (RempartR ou la plus à +X), vue de flanc depuis +Y (derrière le héros), orthographique, cadrée."""
	sc = blank((T, T))
	_, objs = pv.load(path)
	meshes = [o for o in objs if o.type == "MESH"]
	bpy.context.view_layer.update()
	target = max(meshes, key=lambda o: sum((o.matrix_world @ Vector(c)).x for c in o.bound_box))
	for o in meshes:
		o.hide_render = o is not target
	flat(sc, meshes, 0.0)
	lo, hi = pv.bounds([target])
	c = (lo + hi) / 2
	cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
	cam.data.type = "ORTHO"
	cam.data.ortho_scale = max(hi.x - lo.x, hi.z - lo.z) * 1.12
	cam.location = c + Vector((0, 5, 0))
	cam.rotation_euler = (Vector((0, -1, 0))).to_track_quat("-Z", "Y").to_euler()
	sc.collection.objects.link(cam)
	sc.camera = cam
	return pv.shot(os.path.join(tempfile.mkdtemp(), "s.png"))


def back_view(path):
	"""Brèche de dos à la caméra du jeu : héros en gris, Remparts en noir."""
	sc = pv.hero_scene("breche", path)
	sc.render.resolution_x, sc.render.resolution_y = pv.W, pv.H
	w = sc.world.node_tree.nodes["Background"]
	w.inputs[0].default_value = (1, 1, 1, 1)
	sc.view_settings.view_transform = "Standard"
	sc.cycles.samples = 4
	weapon = [o for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("Rempart")]
	if not weapon:   # Tripo : les mailles de l'arme sont celles importées en dernier
		weapon = [o for o in bpy.data.objects if o.type == "MESH" and "rempart" in (o.data.name + o.name).lower()]
	others = [o for o in bpy.data.objects if o.type == "MESH" and o not in weapon]
	floor = [o for o in others if o.name.startswith(("Plane", "Icosphere"))]
	for o in floor:
		o.hide_render = True
	flat(sc, [o for o in others if o not in floor], 0.62)
	flat(sc, weapon, 0.0)
	for o in bpy.data.objects:
		if o.type == "LIGHT":
			o.hide_render = True
	pv.game_camera(sc)
	return pv.shot(os.path.join(tempfile.mkdtemp(), "b.png")), len(weapon)


def textured(path, close):
	"""Rendu final (cartes du GLB) : Brèche de dos à la caméra du jeu, ou de près à côté du Rempart droit."""
	sc = pv.hero_scene("breche", path)
	if close:
		pv.camera(sc, Vector((2.3, 1.9, 1.75)), Vector((0.74, 0.1, 1.38)), 34.0)
	else:
		pv.game_camera(sc)
	return pv.shot(os.path.join(tempfile.mkdtemp(), "t.png"))


def mask_tile():
	"""Contour de la vitrine relevé par rempart_profile.py (masque de forge_weapon_breche.cutout)."""
	import json
	outline = json.load(open(PROFILE, encoding="utf-8"))["vitrine_outline"]
	img = Image.new("RGB", (420 * 4, 655 * 4), (255, 255, 255))
	ImageDraw.Draw(img).polygon([(x * 4, y * 4) for x, y in outline], fill=(0, 0, 0))
	return fit(img)


def fit(img):
	"""Recadre sur la silhouette et la pose au centre d'une tuile T × T (même hauteur pour toutes)."""
	a = np.array(img.convert("L")) < 128
	ys, xs = np.nonzero(a)
	img = img.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
	s = (T * 0.9) / img.height
	img = img.resize((max(1, int(img.width * s)), int(T * 0.9)))
	tile = Image.new("RGB", (T, T), (255, 255, 255))
	tile.paste(img, ((T - img.width) // 2, (T - img.height) // 2))
	return tile


def iou(a, b):
	a = np.array(a.convert("L")) < 128
	b = np.array(b.convert("L")) < 128
	return (a & b).sum() / max((a | b).sum(), 1)


def main(new, out):
	vit = mask_tile()
	nv = fit(side_view(new, "RempartR"))
	old = fit(side_view(OLD, None))
	score = iou(vit, nv)
	back_old, n_old = back_view(OLD)
	back_new, n_new = back_view(new)
	font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 24)
	small = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 18)
	board = Image.new("RGB", (max(3 * T + 40, 2 * pv.W + 20), T + 50 + pv.H + 50), (24, 24, 28))
	d = ImageDraw.Draw(board)
	for k, (img, title) in enumerate(((vit, "vitrine de la forge (vue 3 du concept)"), (nv, f"nouveau, de flanc — IoU {score:.2f}"), (old, "ancien Tripo, de flanc"))):
		board.paste(img, (k * (T + 20), 44))
		d.text((k * (T + 20) + 8, 10), title, fill=(235, 230, 220), font=font)
	y = T + 50
	for k, (img, title) in enumerate(((back_old, "ancien — de dos, caméra du jeu (3,9 m)"), (back_new, "nouveau — de dos, caméra du jeu (3,9 m)"))):
		board.paste(img, (k * (pv.W + 20), y + 44))
		d.text((k * (pv.W + 20) + 8, y + 10), title, fill=(235, 230, 220), font=font)
	if os.environ.get("BS_SHEET_FINAL"):
		rows = [(textured(OLD, False), "ancien — rendu, de dos (3,9 m)"), (textured(new, False), "nouveau — rendu, de dos (3,9 m)"),
		        (textured(OLD, True), "ancien — rendu, de près"), (textured(new, True), "nouveau — rendu, de près")]
		full = Image.new("RGB", (board.width, board.height + 2 * (pv.H + 50)), (24, 24, 28))
		full.paste(board, (0, 0))
		d = ImageDraw.Draw(full)
		for k, (img, title) in enumerate(rows):
			x, y = (k % 2) * (pv.W + 20), board.height + (k // 2) * (pv.H + 50)
			full.paste(img, (x, y + 44))
			d.text((x + 8, y + 10), title, fill=(235, 230, 220), font=font)
		board = full
	d.text((8, board.height - 26), "Silhouettes en aplat : Remparts en noir, héros en gris. Rendu Blender, pas une capture Unreal.", fill=(170, 170, 170), font=small)
	board.save(out)
	print("planche :", out, "IoU", round(score, 3), "mailles d'arme", n_old, n_new)


if __name__ == "__main__":
	main(sys.argv[-2], sys.argv[-1])

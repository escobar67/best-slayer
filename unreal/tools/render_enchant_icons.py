#!/usr/bin/env python3
"""Deux icônes d'enchantement modelées pour ce qu'elles disent, au lieu d'images d'objets reteintées.

	/tmp/v/bin/python unreal/tools/render_enchant_icons.py      (Python avec bpy), puis  python3 unreal/tools/enchant_icons.py

- fil_astre, « Plus de dégâts » : une lame dont le fil accroche la lumière d'une étoile. Pas de rouge (corps à corps).
- vif_argent, « Déplacement plus rapide » : une grève d'armure ailée, pour tous les héros (la basket est à Demain-9).
Sortie : unreal/tools/icons/<id>.png, 768 × 768, fond transparent ; enchant_icons.py ajoute lueur, étoile et traînées.
"""
import math
import pathlib
import sys

import bpy
import mathutils
import numpy as np

OUT = pathlib.Path(__file__).resolve().parent / "icons"
V = mathutils.Vector


def metal(name, dark, light, rough, metallic=1.0, scale=7.0):
	"""Acier usé : deux tons et une rugosité commandés par le même bruit, arêtes polies."""
	mat = bpy.data.materials.new(name)
	mat.use_nodes = True
	n, link = mat.node_tree.nodes, mat.node_tree.links.new
	b = n["Principled BSDF"]
	noise = n.new("ShaderNodeTexNoise")
	noise.inputs["Scale"].default_value, noise.inputs["Detail"].default_value = scale, 8.0
	link(n.new("ShaderNodeTexCoord").outputs["Object"], noise.inputs["Vector"])
	ramp = n.new("ShaderNodeValToRGB")
	ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[0].color = 0.36, (*dark, 1)
	ramp.color_ramp.elements[1].position, ramp.color_ramp.elements[1].color = 0.62, (*light, 1)
	link(noise.outputs[0], ramp.inputs[0])
	link(ramp.outputs[0], b.inputs["Base Color"])
	b.inputs["Metallic"].default_value, b.inputs["Roughness"].default_value = metallic, rough
	bump = n.new("ShaderNodeBump")
	bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.35, 0.02
	link(noise.outputs[0], bump.inputs["Height"])
	link(bump.outputs[0], b.inputs["Normal"])
	return mat


def solid(verts, faces, mat, bevel=0.0, smooth=30.0, thick=0.0):
	mesh = bpy.data.meshes.new("m")
	mesh.from_pydata([tuple(v) for v in verts], [], faces)
	mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
	mesh.set_sharp_from_angle(angle=math.radians(smooth))
	mesh.materials.append(mat)
	ob = bpy.data.objects.new("m", mesh)
	bpy.context.scene.collection.objects.link(ob)
	if thick:
		m = ob.modifiers.new("s", "SOLIDIFY")
		m.thickness, m.offset = thick, 0
	if bevel:
		m = ob.modifiers.new("b", "BEVEL")
		m.width, m.segments, m.limit_method, m.angle_limit = bevel, 3, "ANGLE", math.radians(35)
	return ob


def tube(rows, mat, closed=True, **k):
	"""Peau tendue entre des anneaux de même nombre de points."""
	n = len(rows[0])
	verts = [p for r in rows for p in r]
	span = n if closed else n - 1
	faces = [[i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j] for i in range(len(rows) - 1) for j in range(span)]
	if closed:
		faces += [list(range(n))[::-1], [(len(rows) - 1) * n + j for j in range(n)]]
	return solid(verts, faces, mat, **k)


def oval(center, x_axis, y_axis, rx, ry, n=40, power=2.0):
	out = []
	for i in range(n):
		a = 2 * math.pi * i / n
		c, s = math.cos(a), math.sin(a)
		out.append(center + x_axis * (rx * math.copysign(abs(c) ** (2 / power), c)) + y_axis * (ry * math.copysign(abs(s) ** (2 / power), s)))
	return out


def blade():
	"""Lame courte et large, gouttière, fil poli ; ébréchée d'un côté, brillante de l'autre. Pointe en +Z."""
	steel = metal("acier", (0.10, 0.11, 0.13), (0.30, 0.32, 0.36), 0.34)
	edge = metal("fil", (0.55, 0.60, 0.68), (0.85, 0.90, 0.98), 0.22, 0.6, 3.0)
	b = edge.node_tree.nodes["Principled BSDF"]
	b.inputs["Emission Color"].default_value, b.inputs["Emission Strength"].default_value = (0.70, 0.84, 1.0, 1), 0.22
	brass = metal("laiton", (0.16, 0.10, 0.05), (0.42, 0.30, 0.15), 0.40)
	leather = metal("cuir", (0.035, 0.022, 0.016), (0.09, 0.055, 0.04), 0.7, 0.0, 18.0)
	zs = np.linspace(0, 1.95, 60)
	wide = np.interp(zs, [0, 0.2, 1.1, 1.45, 1.72, 1.95], [0.225, 0.205, 0.255, 0.235, 0.145, 0.0])
	notch = lambda z, s: 0.05 * max(0, 1 - ((z - 0.62) / 0.05) ** 2) + 0.035 * max(0, 1 - ((z - 1.02) / 0.035) ** 2) if s < 0 else 0.0
	for s in (-1, 1):
		body, fil = [], []
		for z, w in zip(zs, wide):
			t = 0.055 * min(1, w / 0.12)
			inner = max(w - 0.085, w * 0.4)
			body.append([V((0, -t * 0.55, z)), V((s * w * 0.18, -t * 0.55, z)), V((s * w * 0.24, -t, z)), V((s * inner, -t * 0.8, z)),
				V((s * inner, t * 0.8, z)), V((s * w * 0.24, t, z)), V((s * w * 0.18, t * 0.55, z)), V((0, t * 0.55, z))])
			tip = max(w - notch(z, s), 0.0)
			fil.append([V((s * inner, -t * 0.8, z)), V((s * tip, 0, z)), V((s * inner, t * 0.8, z))])
		tube(body, steel, smooth=22)
		tube(fil, edge, smooth=20)
	# Garde en ailes tombantes, fusée filetée, pommeau
	xs = np.linspace(-0.52, 0.52, 41)
	tube([oval(V((x, 0, -0.03 - 0.30 * abs(x) ** 1.8)), V((0, 1, 0)), V((0, 0, 1)), 0.075 - 0.05 * abs(x), 0.085 - 0.06 * abs(x), 20, 3) for x in xs], brass)
	tube([oval(V((0, 0, z)), V((1, 0, 0)), V((0, 1, 0)), 0.066 + 0.010 * math.sin(z * 95) ** 2, 0.056 + 0.010 * math.sin(z * 95) ** 2, 24) for z in np.linspace(-0.09, -0.60, 70)], leather)
	bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=20, radius=0.105, location=(0, 0, -0.67))
	bpy.context.object.scale.y = 0.7
	bpy.context.object.data.materials.append(brass)
	bpy.ops.object.shade_smooth()
	return 38.0, V((0, 0, 0.60)), 1.30


def greave():
	"""Soleret et grève d'acier en lames articulées, talon levé en pleine course, aile de cinq plumes au talon. Pointe en -X."""
	steel = metal("acier", (0.13, 0.14, 0.16), (0.42, 0.45, 0.50), 0.30)
	dark = metal("lame", (0.06, 0.065, 0.075), (0.17, 0.18, 0.21), 0.42)
	silver = [metal(f"argent{k}", (0.50 - 0.05 * k, 0.55 - 0.05 * k, 0.63 - 0.05 * k), (0.92, 0.95, 1.0), 0.36, 0.55, 2.5) for k in range(5)]
	brass = metal("laiton", (0.16, 0.10, 0.05), (0.42, 0.30, 0.15), 0.40)
	X, Y, Z = V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))
	# Pied : six lames qui se recouvrent, de la cheville à la poulaine
	def foot(u):
		"""u : 0 à la cheville, 1 à la pointe ; centre, demi-largeur, demi-hauteur."""
		x = -0.02 - 1.02 * u
		top = 0.46 - 0.30 * u ** 0.75 - 0.05 * u
		return V((x, 0, top / 2 - 0.02 + 0.05 * u ** 3)), 0.165 + 0.035 * math.sin(math.pi * u ** 0.8) - 0.125 * u ** 3, max(0.02, top / 2 + 0.02)
	cuts = np.linspace(0.0, 1.0, 8)
	for k in range(7):
		rows = []
		for v in np.linspace(0, 1, 8):
			u = cuts[k] - 0.03 + (cuts[k + 1] - cuts[k] + 0.045) * v
			c, w, h = foot(min(max(u, 0), 1))
			swell = 1 + 0.05 * v + 0.025 * math.exp(-((v - 1) / 0.12) ** 2)
			rows.append(oval(c, Y, Z, w * swell, h * swell, 48, 2.5))
		if k == 6:   # poulaine : la pointe se referme et se relève
			c, w, h = foot(1)
			rows += [oval(c + V((-0.10 * q, 0, 0.03 * q * q)), Y, Z, w * 1.07 * m, h * 1.07 * m, 48, 2.5) for q, m in ((0.4, 0.86), (0.8, 0.58), (1.05, 0.30), (1.2, 0.05))]
		tube(rows, steel if k % 2 == 0 else dark, bevel=0.006)
	# Talon et semelle
	tube([oval(V((x, 0, 0.17)), Y, Z, 0.15 * math.sqrt(max(0, 1 - ((x - 0.02) / 0.24) ** 2)) + 0.01, 0.20 * math.sqrt(max(0, 1 - ((x - 0.02) / 0.24) ** 2)) + 0.01, 40, 2.4) for x in np.linspace(-0.05, 0.25, 14)], steel)
	tube([oval(V((x, 0, -0.032 + 0.05 * max(0, -x) ** 3)), Y, Z, 0.17 * math.sin(math.pi * min(1, max(0.02, (0.27 - x) / 1.34)) ** 0.6) + 0.01, 0.022, 32, 4) for x in np.linspace(0.20, -1.02, 30)], dark)
	# Jambière : galbe du mollet, arête devant, ourlets
	shin = [(0.30, 0.155, 0.02), (0.42, 0.150, 0.03), (0.60, 0.185, 0.06), (0.85, 0.225, 0.10), (1.08, 0.215, 0.12), (1.22, 0.235, 0.12)]
	zs = np.linspace(0.30, 1.22, 40)
	rows = []
	for z in zs:
		w = float(np.interp(z, [s[0] for s in shin], [s[1] for s in shin]))
		c = V((float(np.interp(z, [s[0] for s in shin], [s[2] for s in shin])), 0, z))
		ring = oval(c, X, Y, w, w * 0.86, 56)
		for p in ring:   # arête du tibia
			d = max(0, -(p.x - c.x) / w)
			p.x -= 0.05 * d ** 14
		rows.append(ring)
	tube(rows, steel)
	for z, r, mat in ((1.215, 0.022, brass), (0.33, 0.020, brass), (0.40, 0.014, dark)):
		w = float(np.interp(z, [s[0] for s in shin], [s[1] for s in shin])) + 0.008
		c = V((float(np.interp(z, [s[0] for s in shin], [s[2] for s in shin])), 0, z))
		ring = []
		for i in range(64):
			a = 2 * math.pi * i / 64
			out = V((math.cos(a), 0.86 * math.sin(a), 0))
			ring.append(oval(c + out * w, out.normalized(), Z, r, r, 12))
		tube(ring + [ring[0]], mat)
	# Aile de vif-argent : plumes arquées, de la plus longue en haut à la plus courte en bas
	root = V((0.17, -0.20, 0.42))
	for k, (length, rise, wide) in enumerate(((1.22, 50, 0.135), (1.10, 37, 0.130), (0.92, 24, 0.120), (0.72, 10, 0.105), (0.50, -5, 0.085))):
		a = math.radians(rise)
		along, across = V((math.cos(a), 0, math.sin(a))), V((-math.sin(a), 0, math.cos(a)))
		rows = []
		for v in np.linspace(0, 1, 26):
			mid = root + along * (length * v) + across * (0.20 * length * v * v) + V((0, -0.012 * (5 - k) - 0.05 * v, -0.035 * k))
			w = wide * (0.42 + 0.58 * math.sin(math.pi * min(1, v * 1.15 + 0.08) ** 0.9)) * (1 - v ** 7) + 0.003
			rows.append([mid - across * w, mid - across * w * 0.4 + V((0, -0.020, 0)), mid + V((0, -0.036, 0)), mid + across * w * 0.35 + V((0, -0.018, 0)), mid + across * w * 0.8])
		tube(rows, silver[k], closed=False, smooth=60, thick=0.010)
	bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=18, radius=0.085, location=(0.17, -0.20, 0.38))
	bpy.context.object.scale.y = 0.5
	bpy.context.object.data.materials.append(brass)
	bpy.ops.object.shade_smooth()
	return -14.0, V((0.04, 0, 0.66)), 1.13


def lamp(at, color, energy, size):
	data = bpy.data.lights.new("l", "AREA")
	data.color, data.energy, data.size = color, energy, size
	ob = bpy.data.objects.new("l", data)
	ob.location, ob.rotation_euler = at, (-V(at)).to_track_quat("-Z", "Y").to_euler()
	bpy.context.scene.collection.objects.link(ob)


def main():
	OUT.mkdir(parents=True, exist_ok=True)
	for name, build in (("fil_astre", blade), ("vif_argent", greave)):
		if sys.argv[1:] and name not in sys.argv[1:]:
			continue
		bpy.ops.wm.read_factory_settings(use_empty=True)
		scene = bpy.context.scene
		roll, center, half = build()
		pose = mathutils.Matrix.Rotation(math.radians(roll), 4, "Y") @ mathutils.Matrix.Rotation(math.radians(-16 if build is blade else 14), 4, "Z") @ mathutils.Matrix.Translation(-center)
		for o in scene.objects:
			o.matrix_world = pose @ o.matrix_world
		lamp((-2.6, -2.4, 3.0), (1.0, 0.93, 0.84), 420, 1.4)
		lamp((3.0, 0.8, 1.6), (0.62, 0.78, 1.0), 520, 0.9)
		lamp((0.4, -3.2, -2.4), (0.70, 0.78, 0.95), 120, 2.4)
		world = bpy.data.worlds.new("w")
		scene.world, world.use_nodes = world, True
		world.node_tree.nodes["Background"].inputs[0].default_value = (0.10, 0.11, 0.13, 1)
		cam = bpy.data.cameras.new("c")
		cam.type, cam.ortho_scale = "ORTHO", 2 * half
		view = bpy.data.objects.new("c", cam)
		view.location, view.rotation_euler = (0, -8, 0), (math.pi / 2, 0, 0)
		scene.collection.objects.link(view)
		scene.camera = view
		r = scene.render
		r.engine, r.film_transparent, r.resolution_x, r.resolution_y = "CYCLES", True, 768, 768
		r.image_settings.file_format, r.image_settings.color_mode = "PNG", "RGBA"
		scene.cycles.samples, scene.cycles.use_denoising, scene.cycles.seed = 48, True, 3
		scene.view_settings.view_transform, scene.view_settings.look = "AgX", "AgX - Medium High Contrast"
		r.filepath = str(OUT / f"{name}.png")
		bpy.ops.render.render(write_still=True)


main()

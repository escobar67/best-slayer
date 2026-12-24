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
- Brèche : le modèle du jeu, vu de près, a l'air d'un masque triste. Même objet que le concept validé
  (design/art/concepts/wpn_breche_remparts_v2.png), rebâti pierre par pierre : arcade, corniches, gemme sertie, doublure de fer.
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
SWAY = 20.0
PREVIEW = os.environ.get("BS_WEAPON_PREVIEW", "")   # « 0,12,23 » : ces images seules, dans /tmp, sans écrire la planche
# héros : fichier, pièce gardée (vide : toutes), angle de départ, inclinaison, demi-hauteur cadrée, gain des lumières
WEAPONS = {
	"fantassin": ("source/wpn_epee_fantassin_tripo_raw.glb", "", 200.0, 10.0, 1.09, 0.8),
	"severe": ("", "", 0.0, 14.0, 1.2, 1.0),
	"breche": ("", "", -72.0, 5.0, 1.13, 0.85),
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


def obsidian_shard():
	"""Éclat de Sévère : l'arc de croissants_severe.py, débité en enlèvements conchoïdaux (Voronoï en coquilles)."""
	rng = np.random.default_rng(11)
	n, m = 900, 260
	s = np.linspace(0.0, 1.0, n)[:, None]
	angle = np.radians(15 + 150 * s)
	swell = np.sin(np.pi * s ** 0.72)
	wide = 0.40 * np.clip(swell, 0, 1) ** 0.8 + 0.006
	thick = 0.13 * np.clip(swell, 0, 1) ** 0.6 + 0.004
	outer = 1.0 - 0.16 * np.abs(2 * s - 1) ** 2.2
	# Section : tranchant à l'extérieur, joues bombées, dos épais à l'intérieur
	key = np.array([(0.0, 0.0), (0.10, 0.30), (0.32, 0.78), (0.72, 1.0), (0.94, 0.72), (1.0, 0.0), (0.94, -0.72), (0.72, -1.0), (0.32, -0.78), (0.10, -0.30), (0.0, 0.0)])
	step = np.concatenate([[0], np.cumsum(np.hypot(*(np.diff(key, axis=0) * (1, 0.35)).T))])
	t = np.linspace(0, step[-1], m, endpoint=False)
	across, face = np.interp(t, step, key[:, 0])[None], np.interp(t, step, key[:, 1])[None]
	radius = outer - across * wide
	p = np.stack([radius * np.cos(angle), face * thick, radius * np.sin(angle)], -1)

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
	pull = bite * np.clip(1 - across / 0.12, 0, 1)
	p[..., 0] -= pull * np.cos(angle)
	p[..., 2] -= pull * np.sin(angle)
	index = np.arange(n * m).reshape(n, m)
	quads = np.stack([index[:-1], np.roll(index, -1, 1)[:-1], np.roll(index, -1, 1)[1:], index[1:]], -1).reshape(-1, 4)
	mesh = bpy.data.meshes.new("eclat")
	mesh.from_pydata(p.reshape(-1, 3).tolist(), [], quads.tolist() + [index[0][::-1].tolist(), index[-1].tolist()])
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
	return ob


def rampart():
	"""Rempart de Brèche d'après le concept v2 : coque d'œuf appareillée en vraies pierres, arcade, gemme, doublure rivetée."""
	rng = np.random.default_rng(4)
	egg_z = np.array([-1.06, -1.0, -0.8, -0.5, -0.15, 0.15, 0.42, 0.66, 0.86, 0.98, 1.05])
	egg_r = np.array([0.20, 0.235, 0.36, 0.565, 0.72, 0.755, 0.70, 0.57, 0.39, 0.23, 0.12])
	fine = np.linspace(-1.06, 1.05, 400)
	smooth = np.interp(fine, egg_z, egg_r)
	for _ in range(60):
		smooth[1:-1] = (smooth[:-2] + 2 * smooth[1:-1] + smooth[2:]) / 4

	def at(theta, z, off):
		"""Point de la coque : theta en degrés (0 = dos, face à -Y), hauteur, décalage le long de la normale."""
		r = np.interp(z, fine, smooth)
		slope = (np.interp(z + 0.01, fine, smooth) - np.interp(z - 0.01, fine, smooth)) / 0.02
		k = 1 / math.sqrt(1 + slope * slope)
		a = math.radians(theta)
		rr = r + off * k
		return (rr * math.sin(a), -rr * math.cos(a), z - off * k * slope)

	# Demi-ouverture de la coque : le bas se referme en crochet, l'arcade et la capuche avancent
	ext_z, ext_a = [-1.06, -0.75, -0.40, 0.00, 0.10, 0.60, 0.80, 1.05], [62, 56, 54, 62, 94, 94, 86, 74]
	ext = lambda z: float(np.interp(z, ext_z, ext_a))
	stone, joint, iron, gold, gem = (bpy.data.materials.new(k) for k in ("pierre", "joint", "fer", "or", "gemme"))
	parts = []

	def add(verts, faces, mat, bevel=0.0, seg=2, tint=0.5, flat=False):
		mesh = bpy.data.meshes.new("p")
		mesh.from_pydata([tuple(v) for v in verts], [], faces)
		mesh.polygons.foreach_set("use_smooth", [not flat] * len(mesh.polygons))
		if not flat:
			mesh.set_sharp_from_angle(angle=math.radians(32))
		ob = bpy.data.objects.new("Rempart", mesh)
		bpy.context.scene.collection.objects.link(ob)
		ob.color = (tint, tint, tint, 1)
		mesh.materials.append(mat)
		if bevel:
			b = ob.modifiers.new("b", "BEVEL")
			b.width, b.segments, b.limit_method, b.angle_limit, b.harden_normals = bevel, seg, "ANGLE", math.radians(40), True
		parts.append(ob)
		return ob

	def slab(outline, off0, off1, mat, bevel=0.006, jitter=0.0, steps=3):
		"""Pierre : contour (theta, z) subdivisé, posé sur la coque entre deux décalages."""
		pts = []
		for i, p in enumerate(outline):
			q = outline[(i + 1) % len(outline)]
			pts += [(p[0] + (q[0] - p[0]) * k / steps, p[1] + (q[1] - p[1]) * k / steps) for k in range(steps)]
		tilt = rng.normal(0, 1, 3) * jitter
		mid = np.mean(pts, axis=0)
		outer = [at(t, z, off1 + tilt[0] + tilt[1] * (t - mid[0]) * 0.03 + tilt[2] * (z - mid[1]) * 3) for t, z in pts]
		inner = [at(t, z, off0) for t, z in pts]
		n = len(pts)
		faces = [list(range(n - 1, -1, -1)), list(range(n, 2 * n))] + [[i, (i + 1) % n, n + (i + 1) % n, n + i] for i in range(n)]
		return add(outer + inner, [f[::-1] for f in faces], mat, bevel, tint=float(rng.uniform(0, 1)))

	def quad(t0, t1, z0, z1, off0, off1, mat=stone, gap=0.0035, **k):
		r = max(0.12, float(np.interp((z0 + z1) / 2, fine, smooth)))
		g = math.degrees(gap / r)
		return block(t0 + g, t1 - g, z0 + gap, z1 - gap, off0, off1, mat, **k)

	def block(t0, t1, z0, z1, off0, off1, mat, bevel=0.006, jitter=0.0, steps=None):
		"""Pierre de taille : la face vue épouse la courbure de la coque."""
		nt, nz = max(2, math.ceil(abs(t1 - t0) / 4)), max(1, math.ceil((z1 - z0) / 0.05))
		tilt = rng.normal(0, 1, 3) * jitter
		verts, index = [], {}
		for side_, off in ((0, off0), (1, off1)):
			for i in range(nz + 1):
				for j in range(nt + 1):
					if side_ or i in (0, nz) or j in (0, nt):
						u, v = j / nt, i / nz
						lift = (tilt[0] + tilt[1] * (u - 0.5) + tilt[2] * (v - 0.5)) if side_ else 0.0
						index[side_, i, j] = len(verts)
						verts.append(at(t0 + (t1 - t0) * u, z0 + (z1 - z0) * v, off + lift))
		q = lambda *keys: [index[key] for key in keys]
		faces = [q((1, i, j), (1, i, j + 1), (1, i + 1, j + 1), (1, i + 1, j)) for i in range(nz) for j in range(nt)]
		for i, flip in ((0, 1), (nz, -1)):
			faces += [q((0, i, j), (0, i, j + 1), (1, i, j + 1), (1, i, j))[::flip] for j in range(nt)]
		for j, flip in ((0, -1), (nt, 1)):
			faces += [q((0, i, j), (0, i + 1, j), (1, i + 1, j), (1, i, j))[::flip] for i in range(nz)]
		rim = [index[0, 0, j] for j in range(nt)] + [index[0, i, nt] for i in range(nz)] + [index[0, nz, j] for j in range(nt, 0, -1)] + [index[0, i, 0] for i in range(nz, 0, -1)]
		return add(verts, faces + [rim[::-1]], mat, bevel, tint=float(rng.uniform(0, 1)))

	def courses(levels, size, off0, off1, jitter):
		for row, (z0, z1) in enumerate(zip(levels[:-1], levels[1:])):
			lim = min(ext(z0 + 0.01), ext(z1 - 0.01)) - 1.5
			r = float(np.interp((z0 + z1) / 2, fine, smooth))
			count = max(3, round(2 * lim / math.degrees(size / r)))
			cuts = np.linspace(-lim, lim, count + 1)
			if row % 2:
				cuts = np.concatenate([[-lim], (cuts[:-1] + cuts[1:]) / 2, [lim]])
			cuts[1:-1] += rng.uniform(-0.16, 0.16, len(cuts) - 2) * (cuts[2] - cuts[1])
			for t0, t1 in zip(cuts[:-1], cuts[1:]):
				quad(t0, t1, z0, z1, off0, off1, jitter=jitter)

	def band(z0, z1, off, count):
		lim = min(ext(z0), ext(z1))
		cuts = np.linspace(-lim, lim, count + 1)
		for t0, t1 in zip(cuts[:-1], cuts[1:]):
			quad(t0, t1, z0, z1, -0.07, off, gap=0.002, bevel=0.009, jitter=0.002, steps=4)

	def backing(z0, z1, off, mat, shrink=2.0):
		"""Peau continue derrière les pierres : mortier dehors, doublure dedans."""
		zs, n = np.linspace(z0, z1, 40), 60
		verts = [at(-(ext(z) - shrink) + 2 * (ext(z) - shrink) * k / n, z, off) for z in zs for k in range(n + 1)]
		faces = [[i * (n + 1) + k, i * (n + 1) + k + 1, (i + 1) * (n + 1) + k + 1, (i + 1) * (n + 1) + k] for i in range(len(zs) - 1) for k in range(n)]
		return add(verts, faces, mat)

	courses([-1.0, -0.86, -0.71, -0.55, -0.39, -0.23, -0.07, 0.09], 0.20, -0.07, 0.0, 0.0035)
	courses([0.64, 0.75, 0.85, 0.94, 1.03], 0.17, -0.06, 0.0, 0.0035)
	backing(-1.0, 0.10, -0.030, joint)
	backing(0.62, 1.03, -0.030, joint)
	backing(-1.0, 0.10, -0.075, joint)
	backing(0.62, 1.03, -0.075, joint)
	band(-1.05, -0.99, 0.025, 7)
	band(0.09, 0.125, 0.030, 13)
	band(0.125, 0.165, 0.055, 13)
	band(0.545, 0.585, 0.028, 13)
	band(0.585, 0.635, 0.060, 13)

	# Arcade : piles, impostes, claveaux en plein cintre, écoinçons
	sill, spring, crown = 0.165, 0.375, 0.545
	bays = [-94 + 188 * k / 8 for k in range(9)]
	half = 6.6
	for c in bays:
		lo, hi = max(-94, c - (23.5 / 2 - half)), min(94, c + (23.5 / 2 - half))
		for z0, z1 in ((sill, 0.268), (0.268, spring - 0.022)):
			quad(lo, hi, z0, z1, -0.085, 0.0, jitter=0.003)
		quad(lo - 0.8, hi + 0.8, spring - 0.022, spring, -0.09, 0.016, bevel=0.004)
	for c in [(a + b) / 2 for a, b in zip(bays[:-1], bays[1:])]:
		r = float(np.interp(0.42, fine, smooth))
		rise = math.radians(half) * r
		n = 7
		for k in range(n):
			a0, a1 = math.pi * k / n + 0.03, math.pi * (k + 1) / n - 0.03
			ring = [(c - half * math.cos(a) * m, spring + rise * math.sin(a) * m) for m, order in ((1.0, (a0, (a0 + a1) / 2, a1)), (1.42, (a1, (a0 + a1) / 2, a0))) for a in order]
			slab(ring, -0.085, 0.014 if k != n // 2 else 0.026, stone, bevel=0.004, jitter=0.0015, steps=1)
		for s in (-1, 1):   # écoinçon : de l'extrados au coin de la travée
			arc = [(c + s * half * 1.44 * math.sin(a), spring + rise * 1.44 * math.cos(a)) for a in np.linspace(0.02, math.pi / 2 - 0.02, 6)]
			edge = [(c + s * 11.6, spring + 0.004), (c + s * 11.6, crown - 0.004), (c + s * 0.15, crown - 0.004)]
			shape = arc + edge
			slab(shape if s < 0 else shape[::-1], -0.085, 0.0, stone, bevel=0.003, jitter=0.0015, steps=1)

	# Nervure qui borde la coupe, d'une pointe à l'autre
	for s in (-1, 1):
		zs = np.concatenate([np.linspace(-1.05, 0.0, 9), np.linspace(0.17, 0.54, 3), np.linspace(0.64, 1.05, 5)])
		for z0, z1 in zip(zs[:-1], zs[1:]):
			if z0 < 0.08 < z1 or 0.53 < z0 < 0.60 or (0.16 < z0 < 0.55):
				continue
			e0, e1 = ext(z0) * s, ext(z1) * s
			w = 5.5 if z0 < 0 else 7.0
			line = [(e0 - s * w, z0 + 0.003), (e0 + s * 1.5, z0 + 0.003), (e1 + s * 1.5, z1 - 0.003), (e1 - s * w, z1 - 0.003)]
			slab(line if s > 0 else line[::-1], -0.10, 0.034, stone, bevel=0.010, jitter=0.002, steps=3)

	# Doublure : tôles bleuies en écailles, rivets
	for row, (z0, z1) in enumerate(zip(np.linspace(-1.02, 0.06, 7)[:-1], np.linspace(-1.02, 0.06, 7)[1:])):
		lim = min(ext(z0), ext(z1)) - 1
		cuts = np.linspace(-lim, lim, 5 + row % 2)
		for t0, t1 in zip(cuts[:-1], cuts[1:]):
			quad(t0, t1, z0 - 0.012, z1 + 0.012, -0.112 - 0.010 * (row % 2), -0.090, iron, gap=0.004, bevel=0.004, jitter=0.001)
			for t, z in ((t0 + 3, z0 + 0.03), (t1 - 3, z0 + 0.03), (t0 + 3, z1 - 0.03), (t1 - 3, z1 - 0.03)):
				bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=0.0105, location=at(t, z, -0.120))
				bpy.context.object.data.materials.append(iron)
				bpy.context.object.name = "Rempart"
				parts.append(bpy.context.object)
	for z in (0.62, 0.80):
		quad(-ext(z) + 3, ext(z) - 3, z, z + 0.05, -0.10, -0.076, iron, bevel=0.005, steps=16)

	# Gemme : hexagone allongé taillé, serti d'or, dans une niche de pierre à fronton
	def hexa(w, h, point):
		return [(-w, -h), (0, -h - point), (w, -h), (w, h), (0, h + point), (-w, h)]

	mid_z, r = 0.20, float(np.interp(0.20, fine, smooth))
	def ring(shape0, shape1, off0, off1, mat, bevel, steps=2):
		for i in range(6):
			a, b, c, d = shape0[i], shape0[(i + 1) % 6], shape1[(i + 1) % 6], shape1[i]
			line = [(math.degrees(x / r), mid_z + z) for x, z in (d, c, b, a)]
			slab(line[::-1], off0, off1, mat, bevel=bevel, steps=steps)

	ring(hexa(0.150, 0.175, 0.105), hexa(0.205, 0.205, 0.135), -0.06, 0.105, stone, 0.010)
	ring(hexa(0.125, 0.160, 0.090), hexa(0.156, 0.180, 0.110), -0.06, 0.128, gold, 0.007)
	base = -(r + 0.085)
	rings = [(1.0, 0.0), (0.985, 0.022), (0.62, 0.064), (0.56, 0.067)]
	outline = hexa(0.127, 0.162, 0.092)
	verts = [(x * k, base - y, mid_z + z * k) for k, y in rings for x, z in outline] + [(0, base - 0.067, mid_z)]
	faces = [[a * 6 + i, a * 6 + (i + 1) % 6, a * 6 + 6 + (i + 1) % 6, a * 6 + 6 + i] for a in range(3) for i in range(6)] + [[18 + i, 18 + (i + 1) % 6, 24] for i in range(6)]
	add(verts, faces, gem, flat=True)
	floor = [(math.degrees(x / r), mid_z + z) for x, z in hexa(0.15, 0.17, 0.10)]
	slab(floor, -0.06, 0.03, joint, bevel=0.0, steps=2)

	# --- Matières
	def tree(mat):
		mat.use_nodes = True
		n, link = mat.node_tree.nodes, mat.node_tree.links.new
		return n, link, n["Principled BSDF"], n.new("ShaderNodeTexCoord").outputs["Object"]

	def ramp(n, link, value, stops):
		x = n.new("ShaderNodeValToRGB")
		link(value, x.inputs[0])
		e = x.color_ramp.elements
		while len(e) < len(stops):
			e.new(0.5)
		for i, (p, c) in enumerate(stops):
			e[i].position, e[i].color = p, (*c, 1)
		return x.outputs[0]

	n, link, bsdf, where = tree(stone)
	info = n.new("ShaderNodeObjectInfo")
	blotch, grit = n.new("ShaderNodeTexNoise"), n.new("ShaderNodeTexNoise")
	blotch.inputs["Scale"].default_value, blotch.inputs["Detail"].default_value = 5.0, 6.0
	grit.inputs["Scale"].default_value, grit.inputs["Detail"].default_value = 55.0, 8.0
	for t in (blotch, grit):
		link(where, t.inputs["Vector"])
	shade = ramp(n, link, info.outputs["Color"], [(0.0, (0.34, 0.235, 0.165)), (0.5, (0.44, 0.315, 0.225)), (1.0, (0.56, 0.42, 0.31))])
	mottle = n.new("ShaderNodeMix")
	mottle.data_type, mottle.blend_type = "RGBA", "MULTIPLY"
	mottle.inputs[0].default_value = 0.75
	link(shade, mottle.inputs[6])
	link(ramp(n, link, blotch.outputs[0], [(0.32, (0.62, 0.50, 0.44)), (0.62, (1.05, 1.0, 0.98))]), mottle.inputs[7])
	bend = n.new("ShaderNodeVectorMath")
	bend.operation = "MULTIPLY_ADD"
	link(blotch.outputs["Color"], bend.inputs[0])
	bend.inputs[1].default_value = (0.16, 0.16, 0.16)
	link(where, bend.inputs[2])
	vein = n.new("ShaderNodeTexVoronoi")
	vein.feature = "DISTANCE_TO_EDGE"
	vein.inputs["Scale"].default_value = 5.5
	link(bend.outputs[0], vein.inputs["Vector"])
	rust = n.new("ShaderNodeMix")
	rust.data_type = "RGBA"
	line = n.new("ShaderNodeMath")
	line.operation = "MULTIPLY"
	link(ramp(n, link, vein.outputs[0], [(0.0, (1, 1, 1)), (0.016, (0, 0, 0))]), line.inputs[0])
	link(ramp(n, link, blotch.outputs[0], [(0.40, (0, 0, 0)), (0.60, (0.9, 0.9, 0.9))]), line.inputs[1])
	link(line.outputs[0], rust.inputs[0])
	link(mottle.outputs[2], rust.inputs[6])
	rust.inputs[7].default_value = (0.20, 0.085, 0.030, 1)
	# Crasse dans les creux, arêtes claires
	dirt = n.new("ShaderNodeAmbientOcclusion")
	dirt.inputs["Distance"].default_value = 0.07
	grime = n.new("ShaderNodeMix")
	grime.data_type, grime.blend_type = "RGBA", "MULTIPLY"
	grime.inputs[0].default_value = 1.0
	link(rust.outputs[2], grime.inputs[6])
	link(ramp(n, link, dirt.outputs["AO"], [(0.25, (0.30, 0.23, 0.19)), (0.80, (1, 1, 1))]), grime.inputs[7])
	link(grime.outputs[2], bsdf.inputs["Base Color"])
	bsdf.inputs["Roughness"].default_value = 0.72
	height = n.new("ShaderNodeMath")
	height.operation = "MULTIPLY_ADD"
	link(grit.outputs[0], height.inputs[0])
	height.inputs[1].default_value = 0.55
	link(blotch.outputs[0], height.inputs[2])
	bump = n.new("ShaderNodeBump")
	bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.55, 0.014
	link(height.outputs[0], bump.inputs["Height"])
	link(bump.outputs[0], bsdf.inputs["Normal"])

	n, link, bsdf, where = tree(joint)
	bsdf.inputs["Base Color"].default_value, bsdf.inputs["Roughness"].default_value = (0.085, 0.052, 0.036, 1), 0.95
	n, link, bsdf, where = tree(iron)
	wear = n.new("ShaderNodeTexNoise")
	wear.inputs["Scale"].default_value, wear.inputs["Detail"].default_value = 9.0, 8.0
	link(where, wear.inputs["Vector"])
	link(ramp(n, link, wear.outputs[0], [(0.35, (0.10, 0.065, 0.045)), (0.50, (0.10, 0.15, 0.19)), (0.70, (0.19, 0.27, 0.33))]), bsdf.inputs["Base Color"])
	bsdf.inputs["Metallic"].default_value = 0.75
	link(ramp(n, link, wear.outputs[0], [(0.35, (0.75, 0.75, 0.75)), (0.70, (0.36, 0.36, 0.36))]), bsdf.inputs["Roughness"])
	n, link, bsdf, where = tree(gold)
	wear = n.new("ShaderNodeTexNoise")
	wear.inputs["Scale"].default_value, wear.inputs["Detail"].default_value = 14.0, 6.0
	link(where, wear.inputs["Vector"])
	link(ramp(n, link, wear.outputs[0], [(0.38, (0.16, 0.085, 0.030)), (0.58, (0.50, 0.32, 0.13))]), bsdf.inputs["Base Color"])
	bsdf.inputs["Metallic"].default_value, bsdf.inputs["Roughness"].default_value = 1.0, 0.36
	n, link, bsdf, where = tree(gem)
	bsdf.inputs["Base Color"].default_value = (0.09, 0.012, 0.22, 1)
	bsdf.inputs["Roughness"].default_value, bsdf.inputs["Coat Weight"].default_value, bsdf.inputs["Coat Roughness"].default_value = 0.10, 1.0, 0.02
	# Cœur qui luit au tiers bas de la pierre, et facettes qui ne renvoient pas toutes la même lumière
	away = n.new("ShaderNodeVectorMath")
	away.operation = "DISTANCE"
	link(where, away.inputs[0])
	away.inputs[1].default_value = (0.0, base - 0.05, mid_z - 0.045)
	normal = n.new("ShaderNodeNewGeometry").outputs["True Normal"]
	facet = n.new("ShaderNodeVectorMath")
	facet.operation = "DOT_PRODUCT"
	link(normal, facet.inputs[0])
	facet.inputs[1].default_value = (0.55, -0.35, 0.75)
	link(ramp(n, link, away.outputs["Value"], [(0.0, (1.0, 0.86, 1.0)), (0.035, (0.74, 0.30, 1.0)), (0.12, (0.27, 0.05, 0.62)), (0.26, (0.045, 0.006, 0.16))]), bsdf.inputs["Emission Color"])
	gain = n.new("ShaderNodeMapRange")
	link(facet.outputs["Value"], gain.inputs[0])
	for i, v in enumerate((-0.9, 0.9, 0.12, 0.85)):
		gain.inputs[i + 1].default_value = v
	link(gain.outputs[0], bsdf.inputs["Emission Strength"])

	# Un seul objet à tourner : parent vide, posé trois quarts, crochet ouvert vers la droite
	pivot = bpy.data.objects.new("Rempart", None)
	bpy.context.scene.collection.objects.link(pivot)
	for p in parts:
		p.parent = pivot
	return pivot


def render(hero, tmp):
	name, keep, start, roll, half, gain = WEAPONS[hero]
	bpy.ops.wm.read_factory_settings(use_empty=True)
	if hero == "severe":
		obsidian_shard()
	elif hero == "breche":
		rampart()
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
	light(scene, (.3, -.9, -2.2), (1, .42, .14), (45 if hero == "breche" else 120) * gain, 1)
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
		yaw = start - SWAY + 2 * SWAY * i / (n - 1)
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


OUT.mkdir(parents=True, exist_ok=True)
for hero_id in sys.argv[1:] or WEAPONS:
	with tempfile.TemporaryDirectory(delete=not PREVIEW) as folder:
		sheet(render(hero_id, folder), OUT / f"weapon_{hero_id}.png")

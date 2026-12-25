"""Rempart v2 de Brèche en volume, pour le combat (hero_weapons.py breche ; contrôle AAA R80, R83 à R85).

Silhouette : le profil de la vue 3 du concept (design/art/concepts/wpn_breche_remparts_v2.png), celle de la vitrine de la
forge (forge_weapon_breche.py), relevé par rempart_profile.py dans rempart_profile.json. Ce profil est le flanc du
Rempart, tourné vers l'avant et l'arrière du héros (±Y Blender) ; le côté creux (doublure de fer) regarde le héros, le dos
bombé l'extérieur.
Volume : une douzaine de voussoirs de grès taillés en biseau autour du centre de l'arc (joints en V par leurs chanfreins,
pas de joints peints), un gros bloc plat pour la gemme, un bandeau saillant sous les arcades, trois arcades percées de
part en part, la doublure de fer en retrait avec trois traverses et des rivets. Épaisseur qui s'affine vers la queue.
Place : pièce droite autour de son nœud (0,69 ; 0 ; 0,63) m Blender, la gauche en miroir, dans la hauteur du Rempart Tripo
(0,96 m) ; largeur du profil gardée (0,57 m au lieu de 0,49 : la silhouette de la vitrine prime, aucune collision).
"""
import json
import math
import os

import bpy
import bmesh  # noqa: E402  (après bpy)
import numpy as np
from mathutils import Matrix, Vector
from mathutils.geometry import tessellate_polygon

import hero_weapons as hw  # noqa: E402
import glb_lighten  # noqa: E402  (dans unreal/tools/, ajouté au chemin par hero_weapons)

TEX = int(os.environ.get("BS_WEAPON_TEX", "2048"))
NODE = Vector((0.69, 0.0, 0.63))     # place du nœud RempartR dans le GLB du jeu (Blender, mètres)
PROFILE = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "rempart_profile.json")))
PX0, PY0, PY1 = 29.0, 28.0, 623.0    # bords gauche, haut et bas du profil (pixels)
SCALE = 0.96 / (PY1 - PY0)           # mètres par pixel : la hauteur du Rempart Tripo
HALF_W = 0.5 * (383.0 - PX0) * SCALE
STONE, METAL, GOLD, GEM = range(4)
# Retrait (−) ou saillie (+) de chaque sorte de pièce par rapport au flanc de pierre (m), et sa matière
LAYER = {"core": (-0.018, STONE), "stone": (0.0, STONE), "gemblock": (0.022, STONE), "ledge": (0.030, STONE), "lining": (-0.045, METAL)}
BEVEL = {"core": 0.004, "stone": 0.018, "gemblock": 0.012, "ledge": 0.008, "lining": 0.006}


def to_local(px, py):
	"""Pixel du profil → (x, z) local du nœud : la droite de l'image (le crochet, le creux) va vers le héros (−X)."""
	return HALF_W - (px - PX0) * SCALE, 0.48 - (py - PY0) * SCALE


def half_depth(z, x=None):
	"""Demi-épaisseur du Rempart (le long de Y) au point local (x, z) : 0,10 m à la queue (la moitié basse s'amincit : de dos, le C reste ouvert), 0,31 m au corps, et un biseau
	vers le côté du héros (−x), où elle tombe à WEDGE : vu de dos, en biais depuis l'épaule, le creux du croissant reste
	ouvert au lieu d'être bouché par l'épaisseur."""
	t = min(max((z + 0.48) / 0.50, 0.0), 1.0)
	d = 0.10 + 0.21 * (t * t * (3 - 2 * t))
	if x is None:
		return d
	u = min(max((x + HALF_W) / (2 * HALF_W), 0.0), 1.0)
	return d * (WEDGE + (1 - WEDGE) * (u * u * (3 - 2 * u)) ** 0.6)


WEDGE = 0.42


def prism(bm, poly, layer, mat, rng, span=(-1.0, 1.0), flat=False):
	"""Pièce fermée : le polygone du profil, épaissi le long de Y selon half_depth (+ saillie de sa couche), entre les
	fractions `span` de l'épaisseur (−1 : flanc arrière, +1 : flanc avant)."""
	pts = [to_local(*p) for p in poly]
	if len(pts) < 3:
		return []
	jitter = rng.uniform(-0.005, 0.005) if mat == STONE else 0.0   # blocs un peu inégaux
	if flat:   # face plane (bloc de la gemme) : l'épaisseur prise en son milieu
		x_mid = sum(x for x, _ in pts) / len(pts)
		z_mid = sum(z for _, z in pts) / len(pts)

	def y(t, x, z):
		edge = (half_depth(z_mid, x_mid) if flat else half_depth(z, x)) + layer + (jitter if abs(t) == 1.0 else 0.0)
		return t * edge
	rings = [[bm.verts.new((x, y(t, x, z), z)) for x, z in pts] for t in (span[1], span[0])]
	faces = []
	tris = tessellate_polygon([[Vector((x, z, 0.0)) for x, z in pts]])
	for a, b, c in tris:
		faces.append(bm.faces.new((rings[0][a], rings[0][b], rings[0][c])))
		faces.append(bm.faces.new((rings[1][c], rings[1][b], rings[1][a])))
	n = len(pts)
	for k in range(n):
		q = (k + 1) % n
		faces.append(bm.faces.new((rings[0][k], rings[1][k], rings[1][q], rings[0][q])))
	for f in faces:
		f.material_index = mat
	return faces


def piece_object(name, kind, polys, rng, span=(-1.0, 1.0)):
	bm = bmesh.new()
	for poly in polys:
		prism(bm, poly, LAYER[kind][0], LAYER[kind][1], rng, span, flat=(kind == "gemblock"))
	bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	mesh = bpy.data.meshes.new(name)
	bm.to_mesh(mesh)
	bm.free()
	ob = hw.link(bpy.data.objects.new(name, mesh))
	bev = ob.modifiers.new("chanfrein", "BEVEL")
	bev.width, bev.segments, bev.limit_method, bev.angle_limit = BEVEL[kind], 3, "ANGLE", math.radians(35)
	bev.harden_normals = False
	hw.select_only(ob)
	bpy.ops.object.modifier_apply(modifier="chanfrein")
	return ob


def arch_poly(c, w, h, tilt, steps=16):
	"""Arcade en plein cintre (pixels), penchée de `tilt` degrés comme dans la vue 3."""
	r = w / 2
	pts = [(-r, h / 2), (r, h / 2)]
	for k in range(steps + 1):
		a = math.pi * k / steps
		pts.append((r * math.cos(a), -h / 2 + r - r * math.sin(a)))
	ca, sa = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
	return [(c[0] + x * ca - y * sa, c[1] + x * sa + y * ca) for x, y in pts]


def hexagon(rx, ry):
	return [(rx * math.cos(a), ry * math.sin(a)) for a in (math.pi * (k / 3 + 1 / 6) for k in range(6))]


def jewel(bm, at, side, rx, ry):
	"""Gemme dans son cadre, sur la face du bloc (side = ±1 : flanc avant ou arrière) : bordure de pierre, cadre d'or,
	pierre taillée (couronne de 12 facettes, table et pointe), tout en volume fermé."""
	x0, z0 = at
	block = [to_local(*q) for p in PROFILE["pieces"] if p["kind"] == "gemblock" for q in p["poly"]]
	face = half_depth(sum(z for _, z in block) / len(block), sum(x for x, _ in block) / len(block))
	y0 = side * (face + LAYER["gemblock"][0])

	def ring(poly, dy, grow=1.0):
		return [bm.verts.new((x0 + x * grow, y0 + side * dy, z0 + z * grow)) for x, z in poly]

	def band(outer, inner, d0, d1, mat, bevel=0.0):
		ob, ib, ot, it = ring(outer, d0), ring(inner, d0), ring(outer, d1, 1 - bevel), ring(inner, d1, 1 + bevel)
		n = len(outer)
		for k in range(n):
			q = (k + 1) % n
			for vs in ((ob[k], ob[q], ot[q], ot[k]), (ot[k], ot[q], it[q], it[k]), (it[k], it[q], ib[q], ib[k]), (ib[k], ib[q], ob[q], ob[k])):
				f = bm.faces.new(vs if side > 0 else vs[::-1])
				f.material_index = mat
	band(hexagon(rx * 1.55, ry * 1.40), hexagon(rx * 1.30, ry * 1.22), -0.01, 0.024, STONE, 0.04)
	band(hexagon(rx * 1.34, ry * 1.25), hexagon(rx * 1.02, ry * 1.01), -0.01, 0.048, GOLD, 0.06)
	base = ring(hexagon(rx, ry), 0.0)
	girdle = ring(hexagon(rx * 0.98, ry * 0.98), 0.024)
	mids = [bm.verts.new((x0 + 0.5 * (a[0] + b[0]) * 0.80, y0 + side * 0.040, z0 + 0.5 * (a[1] + b[1]) * 0.80))
		for a, b in zip(hexagon(rx, ry), hexagon(rx, ry)[1:] + hexagon(rx, ry)[:1])]
	table = ring(hexagon(rx * 0.42, ry * 0.46), 0.050)
	gem_faces = []
	for k in range(6):
		q = (k + 1) % 6
		gem_faces += [(base[k], base[q], girdle[q], girdle[k]), (girdle[k], girdle[q], mids[k]), (girdle[k], mids[k], table[k]),
			(mids[k], girdle[q], table[q]), (mids[k], table[q], table[k])]
	gem_faces += [tuple(table), tuple(base[::-1])]
	for vs in gem_faces:
		f = bm.faces.new(vs if side > 0 else vs[::-1])
		f.material_index = GEM


def lining_details(bm, rng):
	"""Trois traverses de fer en relief en travers de la doublure, et des rivets le long de son milieu."""
	c = Vector(PROFILE["center"])
	edge = sorted((Vector(p) for p in PROFILE["inner_edge"]), key=lambda p: math.atan2(p.y - c.y, p.x - c.x))
	n = len(edge)

	def across(p):
		return (p - c).normalized()   # le creux est du côté du centre : on s'en éloigne
	for t in (0.12, 0.33, 0.55, 0.77, 0.94):
		p = edge[int(t * (n - 1))]
		d = across(p)
		tang = Vector((-d.y, d.x)) * 7.0
		poly = [p - d * 1.0 - tang, p - d * 1.0 + tang, p + d * 25.0 + tang, p + d * 25.0 - tang]
		prism(bm, [tuple(q) for q in poly], LAYER["lining"][0] + 0.016, METAL, rng)
		for f in (4.0, 19.0):   # deux rivets par traverse
			rivet(bm, p + d * f, LAYER["lining"][0] + 0.016, 0.011)
	for k in range(2, n - 2, max(1, n // 14)):
		rivet(bm, edge[k] + across(edge[k]) * 12.0, LAYER["lining"][0], 0.009)


def rivet(bm, p, layer, r):
	"""Rivet en dôme bas sur les deux flancs, au point de profil p (pixels), posé sur la couche `layer`."""
	x, z = to_local(p.x, p.y)
	for side in (1.0, -1.0):
		y = side * (half_depth(z, x) + layer)
		ring0 = [bm.verts.new((x + r * math.cos(a), y, z + r * math.sin(a))) for a in np.linspace(0, 2 * math.pi, 8, endpoint=False)]
		mid = [bm.verts.new((x + 0.7 * r * math.cos(a), y + side * 0.7 * r, z + 0.7 * r * math.sin(a))) for a in np.linspace(0, 2 * math.pi, 8, endpoint=False)]
		top = bm.verts.new((x, y + side * r, z))
		for j in range(8):
			q = (j + 1) % 8
			for vs in ((ring0[j], ring0[q], mid[q], mid[j]), (mid[j], mid[q], top)):
				f = bm.faces.new(vs if side > 0 else vs[::-1])
				f.material_index = METAL
		base = bm.faces.new(ring0[::-1] if side > 0 else ring0)
		base.material_index = METAL


def chip_cutter(px, py, side):
	"""Arête cassée : un cube tourné de 45° posé sur l'arête entre le dos et un flanc."""
	c = Vector(PROFILE["center"])
	d = (Vector((px, py)) - c).normalized()
	x, z = to_local(px, py)
	y = side * half_depth(z, x)
	tx, tz = d.y, -d.x           # tangente de l'arc, en (x, z) local (x et y de l'image inversés)
	bm = bmesh.new()
	bmesh.ops.create_cube(bm, size=0.052)
	rot = Matrix.Rotation(math.radians(45), 4, Vector((tx, 0.0, tz)).normalized())
	bmesh.ops.transform(bm, matrix=Matrix.Translation((x, y, z)) @ rot, verts=bm.verts)
	mesh = bpy.data.meshes.new("chip")
	bm.to_mesh(mesh)
	bm.free()
	return hw.link(bpy.data.objects.new("chip", mesh))


def view_cutter(poly, view, reach=0.8):
	"""Arcade percée le long de `view` (direction de la caméra du jeu vers la pièce, repère local) : de dos, on voit le
	jour à travers, malgré l'épaisseur et le biais de l'épaule."""
	d = Vector(view) / abs(view[1])
	bm = bmesh.new()
	pts = [to_local(*p) for p in poly]
	front = [bm.verts.new((x + d.x * reach, reach, z + d.z * reach)) for x, z in pts]
	back = [bm.verts.new((x - d.x * reach, -reach, z - d.z * reach)) for x, z in pts]
	bm.faces.new(front)
	bm.faces.new(back[::-1])
	for k in range(len(pts)):
		q = (k + 1) % len(pts)
		bm.faces.new((front[k], back[k], back[q], front[q]))
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	if bm.calc_volume(signed=True) < 0:   # prisme cisaillé : s'assurer que les normales sortent
		bmesh.ops.reverse_faces(bm, faces=bm.faces)
	mesh = bpy.data.meshes.new("cut")
	bm.to_mesh(mesh)
	bm.free()
	return hw.link(bpy.data.objects.new("cut", mesh))


def subtract(ob, cutter):
	"""Booléen de différence vérifié : une différence ne peut pas agrandir la pièce. Si le solveur exact se trompe
	(il arrive qu'il rende l'union sur ces prismes biseautés), on reprend avec le solveur flottant, puis sans la coupe."""
	before = bbox(ob)
	keep = ob.data.copy()
	for solver in ("EXACT", "FLOAT"):
		mod = ob.modifiers.new("b", "BOOLEAN")
		mod.operation, mod.solver, mod.object = "DIFFERENCE", solver, cutter
		hw.select_only(ob)
		bpy.ops.object.modifier_apply(modifier="b")
		after = bbox(ob)
		if all(after[0][i] >= before[0][i] - 1e-4 and after[1][i] <= before[1][i] + 1e-4 for i in range(3)):
			bpy.data.meshes.remove(keep)
			return
		print("booléen", solver, "refusé sur", ob.name)
		ob.data = keep.copy()
	ob.data = keep


def bbox(ob):
	pts = [ob.matrix_world @ Vector(c) for c in ob.bound_box]
	return [min(p[i] for p in pts) for i in range(3)], [max(p[i] for p in pts) for i in range(3)]


# Direction de la caméra du jeu vers chaque pièce au repos (droite : −1,84 en x, ramené à −1,5) (hero_weapons_preview.game_camera ; pièce à (±0,69 ; 0,18 ;
# 1,31) × 1,075), dans le repère de la pièce DROITE avant miroir : la gauche est bâtie à droite puis retournée en x.
VIEW = {"R": (-1.5, 3.65, 0.87), "L": (0.36, 3.65, 0.87)}   # droite : biais réduit, sinon la percée ressort au dos


def geometry(which="R"):
	"""Une pièce (bâtie comme la droite ; which choisit l'axe des arcades), une seule maille, avant matières."""
	rng = np.random.default_rng(5)
	obs = []
	by_kind = {}
	for k, p in enumerate(PROFILE["pieces"]):
		by_kind.setdefault(p["kind"], []).append(p["poly"])
		if p["kind"] == "stone":
			# Appareil à joints croisés : chaque voussoir est coupé en deux dans l'épaisseur, à un endroit différent
			cut = (0.28 if k % 2 else -0.22) + rng.uniform(-0.06, 0.06)
			for span in ((-1.0, cut - 0.006), (cut + 0.006, 1.0)):
				obs.append(piece_object(f"voussoir_{k}", "stone", [p["poly"]], rng, span))
	for kind in ("gemblock", "ledge", "lining"):
		obs.append(piece_object(kind, kind, by_kind.get(kind, []), rng))
	# Noyau plein derrière les joints : ils restent des creux, jamais des fentes à jour
	obs.append(piece_object("noyau", "core", PROFILE["core"], rng))
	bm = bmesh.new()
	g = PROFILE["gem"]
	at = to_local(*g["c"])
	for side in (1.0, -1.0):
		jewel(bm, at, side, 0.5 * g["w"] * SCALE, 0.5 * g["h"] * SCALE)
	lining_details(bm, rng)
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	mesh = bpy.data.meshes.new("details")
	bm.to_mesh(mesh)
	bm.free()
	obs.append(hw.link(bpy.data.objects.new("details", mesh)))
	for m in (stone_mat(), metal_mat(), gold_mat(), gem_mat()):
		for ob in obs:
			ob.data.materials.append(m)
	# Percées et arêtes cassées pièce par pièce, avant de joindre : les volumes se chevauchent (noyau), un booléen
	# sur l'ensemble les confondrait
	cuts = [view_cutter(arch_poly(a["c"], a["w"], a["h"], a["tilt"]), VIEW[which]) for a in PROFILE["arches"]]
	cuts += [chip_cutter(px, py, 1.0 if k % 2 == 0 else -1.0) for k, (px, py) in enumerate(PROFILE["chips"])]
	for ob in obs:
		for c in cuts:
			lo, hi = bbox(ob), bbox(c)
			if any(lo[1][i] < hi[0][i] or hi[1][i] < lo[0][i] for i in range(3)):
				continue
			subtract(ob, c)
	for c in cuts:
		bpy.data.objects.remove(c)
	hw.select_only(*obs)
	bpy.context.view_layer.objects.active = obs[0]
	bpy.ops.object.join()
	piece = obs[0]
	for f in piece.data.polygons:
		if f.material_index >= 4:
			f.material_index = STONE
	while len(piece.data.materials) > 4:
		piece.data.materials.pop(index=len(piece.data.materials) - 1)
	return piece


# --- Matières de cuisson -----------------------------------------------------------------------------------------------

class Nodes:
	def __init__(self, mat):
		self.nt = mat.node_tree
		self.n, self.l = self.nt.nodes, self.nt.links.new
		self.param = self.node("UVMap", uv_map="param").outputs[0]
		self.obj = self.node("TexCoord").outputs["Object"]   # 3D : le grain ne file pas sur les faces de bout

	def node(self, kind, **values):
		x = self.n.new("ShaderNode" + kind)
		for k, v in values.items():
			if k in x.bl_rna.properties:
				setattr(x, k, v)
			else:
				x.inputs[k].default_value = v
		return x

	def math(self, op, a, b=0.0, c=None):
		x = self.node("Math", operation=op)
		for i, v in enumerate((a, b) if c is None else (a, b, c)):
			if hasattr(v, "is_output"):
				self.l(v, x.inputs[i])
			else:
				x.inputs[i].default_value = v
		return x.outputs[0]

	def ramp(self, v, lo, hi, a=0.0, b=1.0):
		x = self.node("MapRange", interpolation_type="SMOOTHSTEP")
		self.l(v, x.inputs[0])
		for i, w in enumerate((lo, hi, a, b)):
			x.inputs[i + 1].default_value = w
		return x.outputs[0]

	def mix(self, f, a, b):
		x = self.node("Mix", data_type="RGBA", blend_type="MIX")
		self.l(f, x.inputs[0])
		for i, v in ((6, a), (7, b)):
			if hasattr(v, "is_output"):
				self.l(v, x.inputs[i])
			else:
				x.inputs[i].default_value = v
		return x.outputs[2]

	def noise(self, scale, detail=4.0, vec=None):
		x = self.node("TexNoise", Scale=scale, Detail=detail)
		self.l(vec or self.param, x.inputs["Vector"])
		return x

	def xy(self):
		sep = self.node("SeparateXYZ")
		self.l(self.param, sep.inputs[0])
		return sep.outputs[0], sep.outputs[1]


def srgb(r, g, b):
	f = lambda c: c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
	return (f(r), f(g), f(b), 1.0)


def stone_mat():
	"""Grès clair accordé à la tenue crème de Brèche (R83) : les joints sont dans la géométrie (blocs biseautés, noyau en
	retrait), la matière ne porte que le grain, des taches douces, de fines fissures et des arêtes un peu plus claires."""
	mat = bpy.data.materials.new("gres")
	mat.use_nodes = True
	N = Nodes(mat)
	bsdf = N.n["Principled BSDF"]
	o = N.obj
	warp = N.noise(9.0, 6.0, o)
	cracks = N.node("TexVoronoi", feature="DISTANCE_TO_EDGE", Scale=9.0)
	bend = N.node("VectorMath", operation="MULTIPLY_ADD")
	N.l(warp.outputs["Color"], bend.inputs[0])
	bend.inputs[1].default_value = (0.05, 0.05, 0.05)
	N.l(o, bend.inputs[2])
	N.l(bend.outputs[0], cracks.inputs["Vector"])
	crack = N.math("MULTIPLY", N.ramp(cracks.outputs["Distance"], 0.0, 0.012, 1.0, 0.0), N.ramp(N.noise(4.0, 2.0, o).outputs[0], 0.52, 0.64))
	stain = N.ramp(N.noise(2.6, 3.0, o).outputs[0], 0.40, 0.68)
	grain = N.noise(48.0, 10.0, o).outputs[0]
	tone = N.ramp(N.noise(5.5, 1.0, o).outputs[0], 0.35, 0.65)   # d'un bloc à l'autre, des tons voisins
	base = N.mix(tone, srgb(0.60, 0.53, 0.43), srgb(0.72, 0.65, 0.53))
	base = N.mix(N.math("MULTIPLY", N.ramp(grain, 0.3, 0.75), 0.40), base, srgb(0.78, 0.72, 0.61))
	low = N.node("SeparateXYZ")
	N.l(o, low.inputs[0])
	base = N.mix(N.ramp(low.outputs[2], 0.05, -0.45, 0.0, 0.45), base, srgb(0.42, 0.36, 0.29))   # plus sombre vers le bas : l'arme se détache du dos clair
	col = N.mix(N.math("MULTIPLY", stain, 0.55), base, srgb(0.56, 0.50, 0.41))
	col = N.mix(N.math("MULTIPLY", crack, 0.85), col, srgb(0.30, 0.26, 0.21))
	N.l(col, bsdf.inputs["Base Color"])
	N.l(N.ramp(grain, 0.2, 0.8, 0.74, 0.92), bsdf.inputs["Roughness"])
	height = N.math("MULTIPLY", N.math("ADD", grain, N.math("MULTIPLY", crack, -2.0)), 0.12)
	bump = N.node("Bump", Strength=1.3, Distance=0.006)
	N.l(height, bump.inputs["Height"])
	N.l(bump.outputs[0], bsdf.inputs["Normal"])
	return mat


def metal_mat():
	"""Fer foncé presque neutre (R84 : le bleu est réservé à la foudre) : gris acier sombre, rayures, rouille rare."""
	mat = bpy.data.materials.new("fer")
	mat.use_nodes = True
	N = Nodes(mat)
	bsdf = N.n["Principled BSDF"]
	o = N.obj
	scratch = N.noise(90.0, 10.0, o).outputs[0]
	rust = N.ramp(N.noise(7.0, 5.0, o).outputs[0], 0.60, 0.72)
	col = N.mix(N.ramp(scratch, 0.3, 0.7), srgb(0.30, 0.31, 0.32), srgb(0.44, 0.45, 0.46))
	col = N.mix(N.math("MULTIPLY", rust, 0.3), col, srgb(0.30, 0.24, 0.19))
	N.l(col, bsdf.inputs["Base Color"])
	N.l(N.math("ADD", N.ramp(scratch, 0.2, 0.8, 0.40, 0.55), N.math("MULTIPLY", rust, 0.3)), bsdf.inputs["Roughness"])
	# Métal : carte METALLIC (bake_metal) ; la matière de cuisson reste à 0 pour que la couleur se cuise
	bump = N.node("Bump", Strength=0.12, Distance=0.001)
	N.l(scratch, bump.inputs["Height"])
	N.l(bump.outputs[0], bsdf.inputs["Normal"])
	return mat


def gold_mat():
	mat = bpy.data.materials.new("or")
	mat.use_nodes = True
	N = Nodes(mat)
	bsdf = N.n["Principled BSDF"]
	wear = N.noise(25.0, 6.0).outputs[0]
	N.l(N.mix(N.ramp(wear, 0.35, 0.7), srgb(0.78, 0.58, 0.24), srgb(0.95, 0.78, 0.40)), bsdf.inputs["Base Color"])
	# Métal : carte METALLIC (bake_metal), voir fer
	N.l(N.ramp(wear, 0.2, 0.8, 0.32, 0.48), bsdf.inputs["Roughness"])
	return mat


def gem_mat():
	mat = bpy.data.materials.new("amethyste")
	mat.use_nodes = True
	N = Nodes(mat)
	bsdf = N.n["Principled BSDF"]
	bsdf.inputs["Base Color"].default_value = srgb(0.30, 0.08, 0.46)
	bsdf.inputs["Roughness"].default_value = 0.08
	# Cristal du concept : bord sombre, cœur violet vif, étoile de lumière au centre (UV locales −1..1, voir gem)
	u, v = N.xy()
	r = N.math("SQRT", N.math("ADD", N.math("POWER", u, 2.0), N.math("POWER", v, 2.0)))
	ray = N.math("MINIMUM", N.math("ABSOLUTE", u), N.math("ABSOLUTE", v))
	star = N.math("MULTIPLY", N.ramp(ray, 0.10, 0.0), N.ramp(r, 0.75, 0.0))
	core = N.ramp(r, 0.95, 0.05)
	veins = N.ramp(N.noise(9.0, 3.0).outputs[0], 0.45, 0.65, 0.85, 1.0)
	# Teinte du concept (~283°) : tout le corps luit, plus fort au cœur
	col = N.mix(N.math("MULTIPLY", N.math("POWER", core, 1.8), veins), srgb(0.07, 0.0, 0.18), srgb(0.66, 0.22, 1.0))
	col = N.mix(N.math("MAXIMUM", star, N.ramp(r, 0.30, 0.0)), col, srgb(1.0, 0.90, 1.0))
	N.l(col, bsdf.inputs["Emission Color"])
	bsdf.inputs["Emission Strength"].default_value = 2.6   # bord presque éteint (les facettes y prennent le reflet), cœur et étoile vifs
	return mat


METALLIC = {"gres": 0.0, "fer": 0.8, "or": 1.0, "amethyste": 0.0}   # fer : métal terni ; or : métal


def bake_metal(low):
	"""Métal par matière, cuit en lueur (le cuiseur de Blender n'a pas de passe métal)."""
	saved = []
	for mat in low.data.materials:
		bsdf = mat.node_tree.nodes["Principled BSDF"]
		col, st = bsdf.inputs["Emission Color"], bsdf.inputs["Emission Strength"]
		saved.append((col, st, [l.from_socket for l in col.links], col.default_value[:], st.default_value))
		for l in list(col.links):
			mat.node_tree.links.remove(l)
		v = METALLIC[mat.name.split(".")[0]]
		col.default_value, st.default_value = (v, v, v, 1.0), 1.0
	px = hw.bake(low, None, "EMIT", size=TEX)[..., 0]
	for col, st, sources, value, strength in saved:
		col.default_value, st.default_value = value, strength
		for s in sources:
			col.id_data.links.new(s, col)
	return px


def param_uv(piece):
	"""Carte « param » des matières : x, z en mètres partout, et sur la gemme ses coordonnées locales −1..1 (cœur, étoile)."""
	g = PROFILE["gem"]
	x0, z0 = to_local(*g["c"])
	rx, ry = 0.5 * g["w"] * SCALE, 0.5 * g["h"] * SCALE
	uv = piece.data.uv_layers.new(name="param")
	verts = piece.data.vertices
	for f in piece.data.polygons:
		for li, vi in zip(f.loop_indices, f.vertices):
			x, _, z = verts[vi].co
			uv.data[li].uv = ((x - x0) / rx, (z - z0) / ry) if f.material_index == GEM else (x, z)


def bake_piece(piece, folder, tag):
	"""Cartes de jeu d'une pièce (couleur × occlusion, ORM, normales, lueur), puis sa matière de jeu."""
	scene = bpy.context.scene
	piece.data.polygons.foreach_set("use_smooth", [True] * len(piece.data.polygons))
	piece.data.set_sharp_from_angle(angle=math.radians(38))
	for f in piece.data.polygons:   # gemme taillée : facettes vives
		if f.material_index == GEM:
			f.use_smooth = False
	param_uv(piece)
	uvs = piece.data.uv_layers
	bake_uv = uvs.new(name="UVMap")
	uvs.active = bake_uv
	bake_uv.active_render = True
	hw.unwrap(piece, 62.0, 0.003)
	print("rempart", tag, ":", len(piece.data.polygons), "faces,", sum(len(p.vertices) - 2 for p in piece.data.polygons), "triangles")
	scene.cycles.samples = 24
	color = hw.bake(piece, None, "DIFFUSE", size=TEX)[..., :3]
	scene.cycles.samples = 64
	ao = hw.bake(piece, None, "AO", size=TEX)[..., :1]
	scene.cycles.samples = 16
	rough = hw.bake(piece, None, "ROUGHNESS", size=TEX)[..., 0]
	normal = hw.bake(piece, None, "NORMAL", size=TEX)[..., :3]
	emit = hw.bake(piece, None, "EMIT", size=TEX)[..., :3]
	metal = bake_metal(piece)
	name = f"rempart_{tag}"
	maps = {"color": hw.save_png(hw.to_srgb(color * (0.40 + 0.60 * ao ** 1.4)), os.path.join(folder, f"{name}_color.png"))}
	orm = np.stack([np.ones_like(rough), np.clip(rough, 0, 1), np.clip(metal, 0, 1)], -1)
	maps["orm"] = hw.save_png(orm, os.path.join(folder, f"{name}_orm.png"))
	maps["normal"] = hw.save_png(np.clip(normal, 0, 1), os.path.join(folder, f"{name}_normal.png"))
	strength = float(max(emit.max(), 1e-3))
	maps["emit"] = hw.save_png(hw.to_srgb(emit / strength), os.path.join(folder, f"{name}_emit.png"))
	uvs.remove(uvs["param"])
	piece.data.materials.clear()
	piece.data.materials.append(hw.game_material(name, maps, strength))
	piece.data.name = name


def build(folder):
	"""Les deux pièces : bâties à droite, chacune percée dans l'axe de la caméra du jeu vers elle ; la gauche est ensuite
	retournée en x. Deux jeux de cartes (les arcades diffèrent)."""
	hw.reset()
	pieces = {}
	for tag, which in (("r", "R"), ("l", "L")):
		piece = geometry(which)
		bake_piece(piece, folder, tag)
		piece.name = "Rempart" + which
		pieces[which] = piece
		hw.select_only(piece)
		piece.hide_render = True   # la pièce suivante cuit seule
	left = pieces["L"]
	left.data.transform(Matrix.Scale(-1, 4, (1, 0, 0)))
	left.data.flip_normals()
	root = hw.link(bpy.data.objects.new("Equipment", None))
	for ob, x in ((pieces["R"], NODE.x), (left, -NODE.x)):
		ob.hide_render = False
		ob.parent = root
		ob.location = (x, NODE.y, NODE.z)
	out = os.path.join(hw.OUT, "wpn_remparts_breche.glb")
	hw.export(out, [root])
	glb_lighten.lighten(out)   # 21 Mo de PNG → moins de 8 Mo (R86)

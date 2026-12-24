"""Rempart v2 de Brèche en volume, pour le combat (hero_weapons.py breche ; contrôle AAA R80).

D'après design/art/concepts/wpn_breche_remparts_v2.png, la référence de la vitrine (forge_weapon_breche.py) :
- de profil (vues 1 à 3), un croissant : bloc épais au sommet, queue fine qui se recourbe vers le corps ;
- de l'extérieur (vue 4), un œuf en ogive : nervure en S au milieu, une gemme d'améthyste de chaque côté dans un cadre
  hexagonal d'or, une couronne d'arcades sous le sommet ;
- grès clair taillé en assises (joints, fêlures, taches de rouille), doublure de fer bleu-gris rivetée au creux.
Volume : une coque en demi-œuf ouverte vers le héros, dans la boîte du rempart Tripo du jeu (0,49 × 0,71 × 0,96 m),
pièce droite autour de son nœud (0,69 ; 0 ; 0,63) m Blender, la gauche en miroir. Cartes 2048 partagées par les deux.
"""
import math
import os

import bpy
import bmesh  # noqa: E402  (après bpy)
import numpy as np
from mathutils import Matrix, Vector

import hero_weapons as hw  # noqa: E402

TEX = int(os.environ.get("BS_WEAPON_TEX", "2048"))
NODE = Vector((0.69, 0.0, 0.63))     # place du nœud RempartR dans le GLB du jeu (Blender, mètres)
XC, A, B = -0.205, 0.448, 0.375      # axe de l'œuf (bord du héros), rayon vers l'extérieur, demi-profondeur
Z0, ZH = -0.48, 0.96                 # bas et hauteur
# Ouverture du côté du héros, par hauteur : la coque couvre ±φm autour de l'extérieur. Pied et ventre étroits, sommet
# plein (90°) : de profil, le bord intérieur dessine le croissant du concept (bloc au sommet, queue fine en bas).
OPEN = ((0.0, 34.0), (0.2, 44.0), (0.45, 54.0), (0.68, 72.0), (0.84, 90.0), (1.0, 90.0))
NH, NP = 42, 36                      # assises et méridiens de la coque

STONE, METAL, GOLD, GEM = range(4)


def width(h):
	"""Demi-largeur relative de l'œuf à la hauteur h ∈ [0, 1] : pied plat, ventre aux 45 %, sommet en ogive."""
	if h < 0.45:
		return 0.26 + 0.74 * math.sin(0.5 * math.pi * h / 0.45) ** 0.75
	return max(1.0 - ((h - 0.45) / 0.55) ** 2, 0.0) ** 0.62


def opening(h):
	"""Demi-ouverture φm (rad) de la coque à la hauteur h."""
	return math.radians(float(np.interp(h, [k for k, _ in OPEN], [v for _, v in OPEN])))


def smooth(a, b, x):
	t = min(max((x - a) / (b - a), 0.0), 1.0)
	return t * t * (3 - 2 * t)


def thickness(h):
	"""Épaisseur de la coque (m) : tranche large et plate (le bloc du concept, vues 1 à 3), plus épaisse au ventre,
	creuse sous les arcades (on voit le jour au travers), sommet plein au-dessus."""
	return 0.060 + 0.050 * smooth(0.15, 0.55, h) + 0.5 * smooth(0.86, 0.98, h)


def shell_point(h, phi, inner=False):
	w = width(h)
	t = thickness(h) if inner else 0.0
	a, b = max(A * w - t, 0.004), max(B * w - t, 0.004)
	return Vector((XC + a * math.cos(phi), b * math.sin(phi), Z0 + ZH * h))


def shell_normal(h, phi):
	e = 1e-3
	p = shell_point(h, phi)
	du = shell_point(min(h + e, 1), phi) - shell_point(max(h - e, 0), phi)
	dv = shell_point(h, phi + e) - shell_point(h, phi - e)
	return dv.cross(du).normalized(), du.normalized()   # normale sortante, tangente vers le sommet


_MERIDIAN = None


def meridian(h):
	"""Longueur (m) du méridien extérieur du pied à la hauteur h : les assises gardent leur hauteur sur le dôme."""
	global _MERIDIAN
	if _MERIDIAN is None:
		hs = np.linspace(0.0, 1.0, 401)
		pts = np.array([shell_point(x, 0.0)[:] for x in hs])
		_MERIDIAN = (hs, np.concatenate([[0.0], np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]))
	return float(np.interp(h, *_MERIDIAN))


def course(h, phi, inner=False):
	"""Coordonnées des matières (mètres) : le long de l'assise, et le long du méridien (pas la hauteur : au sommet,
	presque à plat, la hauteur écraserait les assises en grands arcs)."""
	w = width(h)
	return (phi * (0.5 * (A + B)) * w, Z0 + meridian(h))


def build_shell():
	bm = bmesh.new()
	uv = bm.loops.layers.uv.new("param")
	hs = [0.5 - 0.5 * math.cos(math.pi * i / NH) for i in range(NH + 1)]   # assises serrées au pied et au sommet
	phis = {(i, j): opening(h) * (2.0 * j / NP - 1.0) for i, h in enumerate(hs) for j in range(NP + 1)}
	grid = {}
	for side in (0, 1):
		for i, h in enumerate(hs):
			for j in range(NP + 1):
				grid[side, i, j] = bm.verts.new(shell_point(h, phis[i, j], inner=side == 1))

	def face(vs, mat, params):
		f = bm.faces.new(vs)
		f.material_index = mat
		for loop, p in zip(f.loops, params):
			loop[uv].uv = p
		return f

	for side in (0, 1):
		for i in range(NH):
			for j in range(NP):
				vs = [grid[side, i, j], grid[side, i, j + 1], grid[side, i + 1, j + 1], grid[side, i + 1, j]]
				ps = [course(hs[i], phis[i, j]), course(hs[i], phis[i, j + 1]), course(hs[i + 1], phis[i + 1, j + 1]), course(hs[i + 1], phis[i + 1, j])]
				if side == 1:
					vs, ps = vs[::-1], ps[::-1]
				z_in = vs[0].co.z
				face(vs, METAL if side == 1 and z_in < 0.08 else STONE, ps)
	# Tranche du côté du héros (plan x = XC) et pied : bandes entre la coque et le creux
	for j in (0, NP):
		for i in range(NH):
			vs = [grid[0, i, j], grid[0, i + 1, j], grid[1, i + 1, j], grid[1, i, j]]
			if j == NP:
				vs = vs[::-1]
			ps = [((v.co.x - XC) * 1.3, v.co.z) for v in vs]
			face(vs, STONE, ps)
	for j in range(NP):
		vs = [grid[0, 0, j + 1], grid[0, 0, j], grid[1, 0, j], grid[1, 0, j + 1]]
		ps = [(v.co.y, v.co.x) for v in vs]
		face(vs, STONE, ps)
	bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
	bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	mesh = bpy.data.meshes.new("rempart")
	bm.to_mesh(mesh)
	bm.free()
	return hw.link(bpy.data.objects.new("RempartR", mesh))


def frame(at_h, at_phi, size, depth):
	"""Repère local posé sur la coque : x tangent horizontal, y vers le haut de la coque, z sortant."""
	n, up = shell_normal(at_h, at_phi)
	up = (up - n * up.dot(n)).normalized()
	side = up.cross(n)
	m = Matrix((side, up, n)).transposed().to_4x4()
	m.translation = shell_point(at_h, at_phi)
	return m


def arch_cutter(m, w, h, depth):
	"""Prisme en arc plein cintre (fenêtre d'arcade), le long de −z local."""
	pts = [(-w / 2, -h / 2), (w / 2, -h / 2)]
	r = w / 2
	for k in range(17):
		a = math.pi * k / 16
		pts.append((r * math.cos(a), h / 2 - r + r * math.sin(a)))
	bm = bmesh.new()
	front = [bm.verts.new((x, y, 0.06)) for x, y in pts]
	back = [bm.verts.new((x, y, -depth)) for x, y in pts]
	bm.faces.new(front)
	bm.faces.new(back[::-1])
	for k in range(len(pts)):
		bm.faces.new([front[k], back[k], back[(k + 1) % len(pts)], front[(k + 1) % len(pts)]][::-1])
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	uv = bm.loops.layers.uv.new("param")   # repris par la percée : l'ébrasement garde ses assises
	for f in bm.faces:
		for loop in f.loops:
			w = m @ loop.vert.co
			loop[uv].uv = (w.y + 0.6 * w.x, w.z)
	mesh = bpy.data.meshes.new("cut")
	bm.to_mesh(mesh)
	bm.free()
	ob = hw.link(bpy.data.objects.new("cut", mesh))
	ob.matrix_world = m
	return ob


def hexagon(rx, ry):
	return [(rx * math.cos(a), ry * math.sin(a)) for a in (math.pi * (k / 3 + 1 / 6) for k in range(6))]


def prism_ring(bm, uv, m, outer, inner, z0, z1, mat, bevel=0.0):
	"""Anneau plein entre deux contours (cadres), de z0 à z1 en z local, chanfrein du dessus."""
	def ring(poly, z, grow=0.0):
		return [bm.verts.new(m @ Vector((x * (1 + grow), y * (1 + grow), z))) for x, y in poly]
	ob, oi = ring(outer, z0), ring(inner, z0)
	tb, ti = ring(outer, z1, -bevel), ring(inner, z1, bevel)
	n = len(outer)
	for k in range(n):
		q = (k + 1) % n
		for vs in ((ob[k], ob[q], tb[q], tb[k]), (tb[k], tb[q], ti[q], ti[k]), (ti[k], ti[q], oi[q], oi[k]), (oi[k], oi[q], ob[q], ob[k])):
			f = bm.faces.new(vs)
			f.material_index = mat
			for loop in f.loops:
				loop[uv].uv = (loop.vert.co.y * 3.1, loop.vert.co.z * 3.1)


def gem(bm, uv, m, rx, ry, z0, z1):
	"""Gemme taillée : table hexagonale, couronne à facettes, pavillon caché dans le cadre."""
	base = [bm.verts.new(m @ Vector((x, y, z0))) for x, y in hexagon(rx, ry)]
	girdle = [bm.verts.new(m @ Vector((x * 0.96, y * 0.96, z0 + 0.55 * (z1 - z0)))) for x, y in hexagon(rx, ry)]
	table = [bm.verts.new(m @ Vector((x * 0.5, y * 0.56, z1))) for x, y in hexagon(rx, ry)]
	for k in range(6):
		q = (k + 1) % 6
		for vs in ((base[k], base[q], girdle[q], girdle[k]), (girdle[k], girdle[q], table[q], table[k])):
			f = bm.faces.new(vs)
			f.material_index = GEM
	for ring in (table, base[::-1]):
		f = bm.faces.new(ring)
		f.material_index = GEM
	back = m.inverted()
	for ring in (base, girdle, table):
		for v in ring:
			v.tag = True
	for f in bm.faces:
		if f.material_index == GEM and all(v.tag for v in f.verts):
			for loop in f.loops:
				x, y, _ = back @ loop.vert.co
				loop[uv].uv = (x / rx, y / ry)   # −1..1 dans la gemme : cœur et étoile de lumière (gem_mat)


def tube(bm, uv, path, radius, mat, sides=6, flat=1.0):
	"""Nervure le long d'un chemin posé sur la coque : demi-section aplatie (flat) côté coque."""
	rings = []
	for idx, (p, n, t) in enumerate(path):
		side = t.cross(n).normalized()
		ring = []
		for k in range(2 * sides):   # section fermée : la moitié basse plonge dans la coque, aucun bord ouvert
			a = math.pi * k / sides
			ring.append(bm.verts.new(p + side * (radius * math.cos(a)) + n * (radius * flat * math.sin(a)) - n * radius * 0.25))
		rings.append(ring)
	count = 2 * sides
	faces = []
	for i in range(len(rings) - 1):
		for k in range(count):
			q = (k + 1) % count
			faces.append(bm.faces.new((rings[i][k], rings[i + 1][k], rings[i + 1][q], rings[i][q])))
	faces += [bm.faces.new(rings[0][::-1]), bm.faces.new(rings[-1])]   # bouchons
	for f in faces:
		f.material_index = mat
		for loop in f.loops:
			loop[uv].uv = (loop.vert.co.y * 2.7, loop.vert.co.z * 2.7)


def s_rib(h):
	"""Nervure en S (vue 4) : φ par hauteur, nulle au pied, au ventre et entre les deux arcades du milieu."""
	return 0.24 * math.sin(math.pi * (h - 0.05) / 0.37) * min(1.0, max(h - 0.03, 0.0) / 0.1)


def build_details(name):
	bm = bmesh.new()
	uv = bm.loops.layers.uv.new("param")
	# Nervure en S du milieu de la coque, du pied au sommet
	path = []
	for i in range(41):
		h = 0.03 + 0.83 * i / 40   # s'arrête sous la fente du sommet
		phi = s_rib(h)
		n, _ = shell_normal(h, phi)
		p = shell_point(h, phi)
		q = shell_point(min(h + 0.01, 1.0), s_rib(min(h + 0.01, 1.0)))
		path.append((p, n, (q - p).normalized()))
	tube(bm, uv, path, 0.024, STONE, flat=0.9)
	# Corniche sous les arcades et cordon du pied
	for h, r in ((0.66, 0.02), (0.05, 0.022)):
		path = []
		for j in range(33):
			phi = opening(h) * (j / 16 - 1.0) * 0.985
			n, _ = shell_normal(h, phi)
			p = shell_point(h, phi)
			t = (shell_point(h, phi + 0.01) - p).normalized()
			path.append((p, n, t))
		tube(bm, uv, path, r, STONE, sides=4, flat=0.8)
	# Bordure moulurée le long du bord intérieur du croissant (vues 1 à 3), des deux côtés
	for sign in (-1.0, 1.0):
		path = []
		for i in range(37):
			h = 0.02 + 0.84 * i / 36
			phi = sign * opening(h) * 0.975
			n, up = shell_normal(h, phi)
			path.append((shell_point(h, phi), n, up))
		tube(bm, uv, path, 0.019, STONE, sides=5, flat=0.85)
	# Gemmes dans leur cadre d'or et leur bordure de pierre (vue 4 : une de chaque côté de la nervure)
	for phi in (-0.66, 0.66):
		m = frame(0.53, phi, 0, 0)
		prism_ring(bm, uv, m, hexagon(0.088, 0.122), hexagon(0.068, 0.098), -0.03, 0.020, STONE, bevel=0.03)
		prism_ring(bm, uv, m, hexagon(0.070, 0.100), hexagon(0.058, 0.086), -0.02, 0.032, GOLD, bevel=0.02)
		gem(bm, uv, m, 0.060, 0.088, -0.01, 0.048)
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	mesh = bpy.data.meshes.new(name)
	bm.to_mesh(mesh)
	bm.free()
	return hw.link(bpy.data.objects.new(name, mesh))


def notch_cutter():
	"""Cran droit du sommet, de part en part d'avant en arrière : de profil, deux cornes épaisses (vues 1 à 3)."""
	bm = bmesh.new()
	uv = bm.loops.layers.uv.new("param")
	top, half, depth = Z0 + ZH * 1.02, 0.042, 0.115
	xc = XC + 0.075                 # entre le bord du héros (sommet) et l'extérieur du dôme
	pts = [(-half, top + 0.05), (half, top + 0.05), (half, top - depth), (-half, top - depth)]
	front = [bm.verts.new((xc + x, -0.3, z)) for x, z in pts]
	back = [bm.verts.new((xc + x, 0.3, z)) for x, z in pts]
	bm.faces.new(front)
	bm.faces.new(back[::-1])
	for k in range(len(pts)):
		q = (k + 1) % len(pts)
		bm.faces.new([front[k], front[q], back[q], back[k]])
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	for f in bm.faces:
		for loop in f.loops:
			loop[uv].uv = (loop.vert.co.y + 0.6 * loop.vert.co.x, loop.vert.co.z)
	mesh = bpy.data.meshes.new("notch")
	bm.to_mesh(mesh)
	bm.free()
	return hw.link(bpy.data.objects.new("notch", mesh))


def cut_windows(shell):
	cutters = []
	for phi in (-1.05, -0.66, -0.27, 0.27, 0.66, 1.05):
		m = frame(0.79, phi, 0, 0)
		cutters.append(arch_cutter(m, 0.070, 0.115, 0.22))   # percées de part en part
	cutters.append(notch_cutter())
	for c in cutters:
		mod = shell.modifiers.new("b", "BOOLEAN")
		mod.operation, mod.solver, mod.object = "DIFFERENCE", "EXACT", c
		hw.select_only(shell)
		bpy.ops.object.modifier_apply(modifier="b")
		bpy.data.objects.remove(c)
	# Éclats de quelques millimètres laissés par les percées : soudés, puis bouchés
	bm = bmesh.new()
	bm.from_mesh(shell.data)
	bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-4)
	bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-5)
	bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=12)
	bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
	bm.to_mesh(shell.data)
	bm.free()
	# Faces neuves de la percée : pierre
	for f in shell.data.polygons:
		if f.material_index > GEM:
			f.material_index = STONE


# --- Matières de cuisson -----------------------------------------------------------------------------------------------

class Nodes:
	def __init__(self, mat):
		self.nt = mat.node_tree
		self.n, self.l = self.nt.nodes, self.nt.links.new
		self.param = self.node("UVMap", uv_map="param").outputs[0]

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
	mat = bpy.data.materials.new("gres")
	mat.use_nodes = True
	N = Nodes(mat)
	bsdf = N.n["Principled BSDF"]
	brick = N.node("TexBrick", offset=0.5, offset_frequency=2, squash=1.0, squash_frequency=1)
	jitter = N.node("VectorMath", operation="MULTIPLY_ADD")
	N.l(N.noise(14.0, 2.0).outputs["Color"], jitter.inputs[0])
	jitter.inputs[1].default_value = (0.012, 0.006, 0.0)
	N.l(N.param, jitter.inputs[2])
	N.l(jitter.outputs[0], brick.inputs["Vector"])
	brick.inputs["Scale"].default_value = 1.0
	brick.inputs["Brick Width"].default_value = 0.150
	brick.inputs["Row Height"].default_value = 0.072
	brick.inputs["Mortar Size"].default_value = 0.0045
	brick.inputs["Mortar Smooth"].default_value = 0.35
	brick.inputs["Bias"].default_value = 0.0
	brick.inputs["Color1"].default_value = (1, 1, 1, 1)
	brick.inputs["Color2"].default_value = (0.84, 0.84, 0.84, 1)
	joint = brick.outputs["Fac"]
	block = brick.outputs["Color"]
	warp = N.noise(9.0, 6.0)
	cracks = N.node("TexVoronoi", feature="DISTANCE_TO_EDGE", Scale=11.0)
	bend = N.node("VectorMath", operation="MULTIPLY_ADD")
	N.l(warp.outputs["Color"], bend.inputs[0])
	bend.inputs[1].default_value = (0.05, 0.05, 0.05)
	N.l(N.param, bend.inputs[2])
	N.l(bend.outputs[0], cracks.inputs["Vector"])
	crack = N.math("MULTIPLY", N.ramp(cracks.outputs["Distance"], 0.0, 0.016, 1.0, 0.0), N.ramp(N.noise(4.0).outputs[0], 0.45, 0.6))
	rust = N.ramp(N.noise(38.0, 2.0).outputs[0], 0.62, 0.70)
	stain = N.ramp(N.noise(3.0, 3.0).outputs[0], 0.40, 0.68)
	grain = N.noise(60.0, 8.0).outputs[0]
	base = N.mix(N.ramp(grain, 0.3, 0.7), srgb(0.80, 0.63, 0.48), srgb(0.90, 0.75, 0.60))
	tone = N.node("MixRGB", blend_type="MULTIPLY")
	tone.inputs[0].default_value = 0.5
	N.l(base, tone.inputs[1])
	N.l(block, tone.inputs[2])
	col = N.mix(N.math("MULTIPLY", stain, 0.5), tone.outputs[0], srgb(0.70, 0.52, 0.38))
	col = N.mix(N.math("MULTIPLY", rust, 0.85), col, srgb(0.45, 0.22, 0.10))
	col = N.mix(N.math("MULTIPLY", crack, 0.8), col, srgb(0.33, 0.22, 0.15))
	col = N.mix(joint, col, srgb(0.40, 0.29, 0.22))   # Fac de la brique = 1 dans le joint
	N.l(col, bsdf.inputs["Base Color"])
	N.l(N.ramp(grain, 0.2, 0.8, 0.72, 0.92), bsdf.inputs["Roughness"])
	height = N.math("ADD", N.math("MULTIPLY", joint, -1.0), N.math("MULTIPLY", N.math("ADD", grain, N.math("MULTIPLY", crack, -2.5)), 0.12))
	bump = N.node("Bump", Strength=0.9, Distance=0.004)
	N.l(height, bump.inputs["Height"])
	N.l(bump.outputs[0], bsdf.inputs["Normal"])
	return mat


def metal_mat():
	mat = bpy.data.materials.new("fer")
	mat.use_nodes = True
	N = Nodes(mat)
	bsdf = N.n["Principled BSDF"]
	x, y = N.xy()
	u, v = N.math("DIVIDE", x, 0.13), N.math("DIVIDE", y, 0.085)
	fu, fv = N.math("FRACT", u), N.math("FRACT", v)
	edge = N.math("MINIMUM", N.math("MINIMUM", fu, N.math("SUBTRACT", 1.0, fu)), N.math("MINIMUM", fv, N.math("SUBTRACT", 1.0, fv)))
	seam = N.ramp(edge, 0.0, 0.05, 0.0, 1.0)
	du = N.math("MINIMUM", N.math("ABSOLUTE", N.math("SUBTRACT", fu, 0.11)), N.math("ABSOLUTE", N.math("SUBTRACT", fu, 0.89)))
	dv = N.math("MINIMUM", N.math("ABSOLUTE", N.math("SUBTRACT", fv, 0.17)), N.math("ABSOLUTE", N.math("SUBTRACT", fv, 0.83)))
	dist = N.math("SQRT", N.math("ADD", N.math("POWER", N.math("MULTIPLY", du, 0.13), 2.0), N.math("POWER", N.math("MULTIPLY", dv, 0.085), 2.0)))
	rivet = N.ramp(dist, 0.0065, 0.0040, 0.0, 1.0)
	scratch = N.noise(80.0, 10.0).outputs[0]
	rust = N.math("MULTIPLY", N.ramp(N.noise(7.0, 5.0).outputs[0], 0.52, 0.66), N.ramp(edge, 0.10, 0.0, 0.4, 1.0))
	col = N.mix(N.ramp(scratch, 0.3, 0.7), srgb(0.30, 0.36, 0.41), srgb(0.43, 0.49, 0.54))
	col = N.mix(N.math("MULTIPLY", N.math("SUBTRACT", 1.0, seam), 0.8), col, srgb(0.08, 0.09, 0.10))
	col = N.mix(N.math("MULTIPLY", rust, 0.9), col, srgb(0.42, 0.24, 0.12))
	col = N.mix(rivet, col, srgb(0.48, 0.52, 0.55))
	N.l(col, bsdf.inputs["Base Color"])
	N.l(N.math("ADD", N.ramp(scratch, 0.2, 0.8, 0.38, 0.56), N.math("MULTIPLY", rust, 0.35)), bsdf.inputs["Roughness"])
	# Métal : carte METALLIC (bake_metal) ; la matière de cuisson reste à 0 pour que la couleur se cuise
	height = N.math("ADD", N.math("MULTIPLY", seam, 0.6), N.math("ADD", N.math("MULTIPLY", rivet, 1.2), N.math("MULTIPLY", scratch, 0.05)))
	bump = N.node("Bump", Strength=1.0, Distance=0.003)
	N.l(height, bump.inputs["Height"])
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
	bsdf.inputs["Emission Strength"].default_value = 4.0   # bord presque éteint (les facettes y prennent le reflet), cœur et étoile vifs
	return mat


METALLIC = {"gres": 0.0, "fer": 0.0, "or": 1.0, "amethyste": 0.0}   # fer bleui et terni : diélectrique ; or : métal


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


def build(folder):
	hw.reset()
	scene = bpy.context.scene
	shell = build_shell()
	for m in (stone_mat(), metal_mat(), gold_mat(), gem_mat()):
		shell.data.materials.append(m)
	cut_windows(shell)
	details = build_details("details")
	for m in shell.data.materials:
		details.data.materials.append(m)
	hw.select_only(details, shell)
	bpy.ops.object.join()
	piece = shell
	# Emplacements vides laissés par les percées : leurs faces repassent en pierre
	for f in piece.data.polygons:
		if f.material_index >= 4:
			f.material_index = STONE
	while len(piece.data.materials) > 4:
		piece.data.materials.pop(index=len(piece.data.materials) - 1)
	piece.data.polygons.foreach_set("use_smooth", [True] * len(piece.data.polygons))
	piece.data.set_sharp_from_angle(angle=math.radians(38))
	for f in piece.data.polygons:   # gemme taillée : facettes vives
		if f.material_index == GEM:
			f.use_smooth = False
	# UV de cuisson (la carte « param » ne sert qu'aux matières, retirée avant l'export)
	uvs = piece.data.uv_layers
	bake_uv = uvs.new(name="UVMap")
	uvs.active = bake_uv
	bake_uv.active_render = True
	hw.unwrap(piece, 62.0, 0.003)
	print("rempart :", len(piece.data.polygons), "faces,", sum(len(p.vertices) - 2 for p in piece.data.polygons), "triangles")
	scene.cycles.samples = 24
	color = hw.bake(piece, None, "DIFFUSE", size=TEX)[..., :3]
	scene.cycles.samples = 64
	ao = hw.bake(piece, None, "AO", size=TEX)[..., :1]
	scene.cycles.samples = 16
	rough = hw.bake(piece, None, "ROUGHNESS", size=TEX)[..., 0]
	normal = hw.bake(piece, None, "NORMAL", size=TEX)[..., :3]
	emit = hw.bake(piece, None, "EMIT", size=TEX)[..., :3]
	metal = bake_metal(piece)
	maps = {"color": hw.save_png(hw.to_srgb(color * (0.62 + 0.38 * ao)), os.path.join(folder, "rempart_color.png"))}
	orm = np.stack([np.ones_like(rough), np.clip(rough, 0, 1), np.clip(metal, 0, 1)], -1)
	maps["orm"] = hw.save_png(orm, os.path.join(folder, "rempart_orm.png"))
	maps["normal"] = hw.save_png(np.clip(normal, 0, 1), os.path.join(folder, "rempart_normal.png"))
	strength = float(max(emit.max(), 1e-3))
	maps["emit"] = hw.save_png(hw.to_srgb(emit / strength), os.path.join(folder, "rempart_emit.png"))
	uvs.remove(uvs["param"])
	piece.data.materials.clear()
	piece.data.materials.append(hw.game_material("rempart", maps, strength))
	piece.data.name = "rempart_r"
	# Gauche : miroir de la droite (mêmes UV, mêmes cartes)
	left = piece.copy()
	left.data = piece.data.copy()
	left.data.name = "rempart_l"
	left.name = "RempartL"
	hw.link(left)
	left.data.transform(Matrix.Scale(-1, 4, (1, 0, 0)))
	left.data.flip_normals()
	root = hw.link(bpy.data.objects.new("Equipment", None))
	for ob, x in ((piece, NODE.x), (left, -NODE.x)):
		ob.parent = root
		ob.location = (x, NODE.y, NODE.z)
	hw.export(os.path.join(hw.OUT, "wpn_remparts_breche.glb"), [root])

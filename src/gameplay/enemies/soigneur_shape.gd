extends RefCounted
## Corps du Soigneur (2026-12-31) : un orgue à vapeur ambulant. Il appartient à la famille des « machines de la Fonderie »
## (direction-artistique.md § 7) : robe de tôles de fer plissées comme une cloche, soufflet de cuivre à la place du
## thorax, heaume étroit à fente en ogive, et dans le dos sept tuyaux d'orgue de hauteurs inégales qui crachent la
## vapeur quand il soigne. Bâton en crosse, lanterne nacrée pendue au crochet. Silhouette : la seule toute en verticales.
##
## Maillages tournés au lancement et partagés par tous les Soigneurs (`_meshes`) ; fer et cuivre sont deux matières à
## couleurs de sommet (creux sombres, arêtes usées). Présentation seulement : aucune collision.
## Pièces de la dépouille (parts_corpse.gd) : "" (tronc), tete, bras_g, bras_d, baton.
## Nœuds animés par soigneur.gd : « Soufflet » (respire), « Lantern » (pend au crochet), « Tuyaux » (méta TOPS).

const PaintedLook := preload("res://src/core/painted_look.gd")
const PartsCorpse := preload("res://src/gameplay/enemies/parts_corpse.gd")

const IRON := Color(0.42, 0.43, 0.465)
const IRON_DARK := Color(0.045, 0.045, 0.055)
const IRON_WORN := Color(0.7, 0.7, 0.71)
const COPPER := Color(0.66, 0.36, 0.2)
const COPPER_DARK := Color(0.12, 0.06, 0.04)
const COPPER_WORN := Color(0.93, 0.62, 0.4)
const LEATHER := Color(0.36, 0.17, 0.11)
const LEATHER_WORN := Color(0.62, 0.38, 0.23)
## Bord du verre et lueur des fentes : la nacre refroidie, pour que le cœur reste seul blanc.
const GLOW_EDGE := Color(0.6, 0.72, 0.74)
## Usure du métal (PaintedLook.apply_wear) : sans elle, le fer tourné paraît en plastique.
const WEAR := {"size": 256, "seed": 71, "roughness_frequency": 0.05, "roughness_min": 0.5, "grime": 0.55, "grime_frequency": 0.03, "grime_scale": 1.7}
## Tuyaux : [x (m), rayon, hauteur du sommet]. Le grand à gauche, la lanterne à droite : la silhouette s'équilibre.
const PIPES := [[-0.36, 0.05, 2.16], [-0.24, 0.064, 2.56], [-0.115, 0.056, 2.38], [0.0, 0.05, 2.14],
		[0.105, 0.046, 2.26], [0.205, 0.041, 2.0], [0.295, 0.036, 1.84]]
## Éventail : les tuyaux s'écartent vers le haut (rad par mètre de décalage), du jour passe entre eux.
const FAN := 0.62
## Taille de la lanterne : elle doit se lire à 12 m.
const LAMP_SCALE := 1.4
## Méta du nœud « Tuyaux » : bouches (repère du nœud) d'où sort la vapeur.
const TOPS := &"pipe_tops"
## Point du crochet d'où pend la lanterne (repère du corps).
const HOOK := Vector3(0.5, 2.5, -0.5)

static var _meshes := {}
static var _glass_ramp: GradientTexture2D


## Construit le corps sous `body`. `glow` = couleur du soin. Renvoie les matières qui portent flash, liseré et préparation.
static func build(body: Node3D, opts: Dictionary, glow: Color) -> Array:
	var iron := _metal(0.3, 0.55, opts)
	var copper := _metal(0.35, 0.42, opts)
	var slit := StandardMaterial3D.new()
	slit.albedo_color = Color.BLACK
	slit.emission_enabled = true
	slit.emission = GLOW_EDGE.lerp(glow, 0.45)
	slit.emission_energy_multiplier = 1.1
	slit.set_meta(PartsCorpse.LIGHT, true)
	var mats := {"iron": iron, "copper": copper, "glow": slit}
	for id: String in ["Robe", "Soufflet", "Epaules", "Tuyaux", "Tete", "BrasG", "BrasD", "Crosse"]:
		var mi := MeshInstance3D.new()
		mi.name = id
		mi.mesh = _mesh(id)
		for i in mi.mesh.get_surface_count():
			mi.set_surface_override_material(i, mats[(mi.mesh as ArrayMesh).surface_get_name(i)])
		body.add_child(mi)
		mi.position = _pivot(id)
	for tag: Array in [["Tete", "tete"], ["BrasG", "bras_g"], ["BrasD", "bras_d"], ["Crosse", "baton"]]:
		body.get_node(tag[0]).set_meta(PartsCorpse.TAG, tag[1])
	var tops := PackedVector3Array()
	for p: Array in PIPES:
		tops.append(_pipe_at(p) * Vector3(0, p[2], 0))
	body.get_node("Tuyaux").set_meta(TOPS, tops)
	# Lanterne : verre nacré en amande dans une cage de fer, pendue au crochet ; le nœud pivote sur son anneau
	var lamp := MeshInstance3D.new()
	lamp.name = "Lantern"
	lamp.mesh = _mesh("Verre")
	lamp.position = HOOK
	lamp.scale = Vector3.ONE * LAMP_SCALE
	lamp.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	lamp.set_meta(PartsCorpse.TAG, "baton")
	body.add_child(lamp)
	var cage := MeshInstance3D.new()
	cage.name = "Cage"
	cage.mesh = _mesh("Cage")
	for i in cage.mesh.get_surface_count():
		cage.set_surface_override_material(i, mats[(cage.mesh as ArrayMesh).surface_get_name(i)])
	lamp.add_child(cage)
	return [iron, copper]


## Centre du soufflet : il gonfle autour de sa base.
static func _pivot(id: String) -> Vector3:
	return Vector3(0.0, 1.0, 0.0) if id == "Soufflet" else Vector3.ZERO


static func _metal(metallic: float, roughness: float, opts: Dictionary) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.vertex_color_use_as_albedo = true
	m.vertex_color_is_srgb = true
	var o := {"rim": 0.55, "rim_tint": 0.3, "pbr": {"metallic": metallic, "roughness": roughness, "specular": 0.5, "wear": WEAR}}
	o.merge(opts)
	PaintedLook.stylize_material(m, o)
	m.uv1_triplanar = true
	m.uv1_scale = Vector3.ONE * 1.3
	return m


## Verre de la lanterne : cœur blanc, nacre qui refroidit vers les bouts. L'intensité est tenue par soigneur.gd.
static func glass(glow: Color) -> StandardMaterial3D:
	if _glass_ramp == null:
		var g := Gradient.new()
		g.offsets = PackedFloat32Array([0.0, 0.28, 0.5, 0.75, 1.0])
		g.colors = PackedColorArray([GLOW_EDGE.darkened(0.6), GLOW_EDGE, Color.WHITE, GLOW_EDGE, GLOW_EDGE.darkened(0.7)])
		_glass_ramp = GradientTexture2D.new()
		_glass_ramp.gradient = g
		_glass_ramp.width = 4
		_glass_ramp.height = 64
		_glass_ramp.fill_to = Vector2(0, 1)
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.05, 0.12, 0.11)
	m.roughness = 0.25
	m.emission_enabled = true
	m.emission = glow
	m.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
	m.emission_texture = _glass_ramp
	m.set_meta(PartsCorpse.LIGHT, true)   # s'éteint avec la dépouille
	return m


static func _pipe_z(x: float) -> float:
	return 0.3 - x * x * 1.3   # en arc derrière les épaules


## Repère du tuyau `p` : écarté en éventail autour de son pied (y = 1,1 m).
static func _pipe_at(p: Array) -> Transform3D:
	var x := float(p[0])
	var foot := Vector3(x * 0.72, 1.1, _pipe_z(x))
	return Transform3D(Basis(Vector3.BACK, -x * FAN), foot) * Transform3D(Basis.IDENTITY, Vector3(0, -1.1, 0))


## Maillage partagé de la pièce `id` (construit une fois).
static func _mesh(id: String) -> ArrayMesh:
	if not _meshes.has(id):
		var b := Builder.new()
		match id:
			"Robe": _robe(b)
			"Soufflet": _bellows(b)
			"Epaules": _shoulders(b)
			"Tuyaux": _pipes(b)
			"Tete": _head(b)
			"BrasG": _arm_left(b)
			"BrasD": _arm_right(b)
			"Crosse": _crosier(b)
			"Verre": b.lathe("glow", [[0.0, -0.31], [0.055, -0.27], [0.095, -0.19], [0.085, -0.11], [0.04, -0.05], [0.0, -0.03]], 10, Color.WHITE, Color.WHITE)
			"Cage": _cage(b)
		_meshes[id] = b.done()
	return _meshes[id]


## Robe : trois étages de tôles plissées qui se recouvrent, ourlet usé, tablier à grille allumée devant.
static func _robe(b: Builder) -> void:
	b.lathe("iron", [[0.0, 0.16], [0.34, 0.12], [0.41, 0.03], [0.415, 0.07], [0.375, 0.3], [0.335, 0.47], [0.3, 0.5]], 40, IRON, IRON_WORN, 10, 0.075)
	b.lathe("iron", [[0.31, 0.42], [0.35, 0.4], [0.35, 0.44], [0.29, 0.64], [0.245, 0.79], [0.2, 0.81]], 40, IRON, IRON_WORN, 10, 0.07, 0.5)
	b.lathe("iron", [[0.22, 0.74], [0.265, 0.72], [0.265, 0.75], [0.205, 0.91], [0.165, 1.0], [0.1, 1.02]], 40, IRON, IRON_WORN, 10, 0.06)
	b.lathe("copper", [[0.422, 0.055], [0.43, 0.06], [0.42, 0.12], [0.412, 0.125]], 40, COPPER, COPPER_WORN, 10, 0.075)   # ourlet
	b.lathe("copper", [[0.357, 0.415], [0.362, 0.42], [0.352, 0.455], [0.346, 0.46]], 40, COPPER, COPPER_WORN, 10, 0.07, 0.5)
	for i in 10:   # rivets de cuivre sur la crête de chaque pli
		var a := TAU * (i + 0.5) / 10.0
		b.ball("copper", Vector3(cos(a) * 0.455, 0.09, sin(a) * 0.455), 0.019, COPPER, COPPER_WORN, 3, 6)
	b.ring("copper", Vector3(0, 0.99, 0), 0.17, 0.026, COPPER, COPPER_WORN)
	# Tablier : plaque en ogive devant, trois fentes où passe la lueur
	b.ogive("iron", Vector3(0, 0.3, -0.385), 0.17, 0.52, 0.035, IRON.darkened(0.2), IRON_WORN, 11.0)
	for x: float in [-0.055, 0.0, 0.055]:
		var h := 0.2 if x == 0.0 else 0.14
		b.box("glow", Vector3(0.02, h, 0.02), Transform3D(Basis(Vector3.RIGHT, deg_to_rad(11.0)), Vector3(x, 0.54, -0.362)), Color.WHITE)


## Soufflet : cinq plis de cuir et de cuivre (repère : base à y = 0).
static func _bellows(b: Builder) -> void:
	var out := []
	for i in 6:
		out.append([0.13, i * 0.062])
		out.append([0.195 + 0.012 * i, i * 0.062 + 0.031])
	b.lathe("copper", out, 20, LEATHER, LEATHER_WORN, 0, 0.0, 0.0, true)


## Épaules : mantelet de fer évasé, haut col en ogive ouvert devant, épaulières.
static func _shoulders(b: Builder) -> void:
	b.lathe("iron", [[0.2, 1.33], [0.345, 1.31], [0.35, 1.34], [0.27, 1.45], [0.15, 1.53], [0.09, 1.54]], 40, IRON, IRON_WORN, 10, 0.06, 0.5)
	b.ring("copper", Vector3(0, 1.52, 0), 0.135, 0.022, COPPER, COPPER_WORN)
	for i in 9:   # col : lames dressées, plus hautes derrière
		var a := lerpf(-2.2, 2.2, i / 8.0)
		var back := cos(a) * 0.5 + 0.5
		var h := 0.14 + 0.2 * back
		var at := Vector3(sin(a) * 0.2, 1.47, cos(a) * 0.19)
		b.blade("iron", Transform3D(Basis(Vector3.UP, a) * Basis(Vector3.RIGHT, 0.22), at), 0.105, h, 0.022, IRON, IRON_WORN)
	for side: float in [-1.0, 1.0]:
		b.lathe("iron", [[0.0, 0.12], [0.07, 0.1], [0.115, 0.03], [0.125, -0.03], [0.1, -0.035]], 14, IRON, IRON_WORN, 0, 0.0, 0.0, false,
				Transform3D(Basis(Vector3.FORWARD, 0.35 * side), Vector3(0.31 * side, 1.38, 0.0)))


## Tuyaux d'orgue : corps de cuivre, bouche en biseau, lèvre évasée, deux traverses de fer qui les tiennent.
static func _pipes(b: Builder) -> void:
	for p: Array in PIPES:
		var x := float(p[0])
		var r := float(p[1])
		var top := float(p[2])
		var foot := 1.02 + absf(x) * 0.5
		var at := _pipe_at(p)
		b.lathe("copper", [[0.012, foot], [r, foot + 0.16], [r, top - 0.05], [r * 1.22, top - 0.02], [r * 1.28, top], [r * 0.95, top], [r * 0.9, top - 0.14], [0.0, top - 0.14]],
				12, COPPER, COPPER_WORN, 0, 0.0, 0.0, false, at)
		b.ring("copper", at * Vector3(0, top - 0.01, 0), r * 1.24, 0.014, COPPER_WORN, Color(1.0, 0.86, 0.66))   # lèvre polie
		b.box("copper", Vector3(r * 1.1, 0.07, 0.03), at * Transform3D(Basis(Vector3.RIGHT, 0.4), Vector3(0.0, foot + 0.24, r * 0.9)), COPPER_DARK)
	for y: float in [1.44, 1.72]:
		for i in PIPES.size() - 1:
			var a := _pipe_at(PIPES[i]) * Vector3(0, y - i * 0.018, 0.03)
			var c := _pipe_at(PIPES[i + 1]) * Vector3(0, y - (i + 1) * 0.018, 0.03)
			b.tube("iron", [a, c], [0.024, 0.024], 6, IRON, IRON_WORN)
	b.tube("iron", [Vector3(-0.1, 1.42, 0.12), Vector3(-0.1, 1.44, 0.32)], [0.03, 0.03], 6, IRON, IRON_WORN)
	b.tube("iron", [Vector3(0.1, 1.42, 0.12), Vector3(0.1, 1.4, 0.32)], [0.03, 0.03], 6, IRON, IRON_WORN)
	# Durite : du plus grand tuyau au soufflet
	b.tube("copper", [Vector3(-0.18, 1.14, 0.27), Vector3(-0.3, 1.02, 0.18), Vector3(-0.29, 0.98, 0.02), Vector3(-0.17, 1.06, -0.02)],
			[0.022, 0.024, 0.024, 0.022], 8, COPPER, COPPER_WORN)


## Tête : heaume étroit penché vers l'avant, arête centrale, fente en ogive d'où sort la lueur.
static func _head(b: Builder) -> void:
	var at := Transform3D(Basis(Vector3.RIGHT, -0.16), Vector3(0, 1.58, -0.03))
	b.lathe("iron", [[0.075, -0.06], [0.1, 0.0], [0.118, 0.1], [0.112, 0.21], [0.08, 0.32], [0.035, 0.41], [0.0, 0.46]], 16, IRON, IRON_WORN, 0, 0.0, 0.0, false,
			at.scaled_local(Vector3(0.92, 1.0, 1.16)))
	b.ring("copper", at * Vector3(0, 0.02, 0), 0.115, 0.016, COPPER, COPPER_WORN)
	b.blade("iron", at * Transform3D(Basis(Vector3.UP, PI * 0.5), Vector3(0, 0.12, -0.06)), 0.2, 0.42, 0.018, IRON, IRON_WORN)   # crête
	b.ogive("iron", at * Vector3(0, 0.03, -0.128), 0.085, 0.24, 0.022, IRON_DARK, IRON_WORN, -9.0)
	b.box("glow", Vector3(0.014, 0.15, 0.02), at * Transform3D(Basis(Vector3.RIGHT, 0.05), Vector3(-0.024, 0.14, -0.15)), Color.WHITE)
	b.box("glow", Vector3(0.014, 0.15, 0.02), at * Transform3D(Basis(Vector3.RIGHT, 0.05), Vector3(0.024, 0.14, -0.15)), Color.WHITE)


## Bras gauche : pend, paume ouverte vers l'avant.
static func _arm_left(b: Builder) -> void:
	_limb(b, Vector3(-0.32, 1.37, 0.0), Vector3(-0.42, 1.08, 0.04), Vector3(-0.36, 0.86, -0.2))
	for i in 4:
		var k := i - 1.5
		b.tube("iron", [Vector3(-0.36 + k * 0.025, 0.85, -0.21), Vector3(-0.36 + k * 0.04, 0.8, -0.29), Vector3(-0.355 + k * 0.045, 0.74, -0.31)],
				[0.014, 0.012, 0.004], 5, IRON, IRON_WORN)


## Bras droit : plié, la main serre la crosse.
static func _arm_right(b: Builder) -> void:
	_limb(b, Vector3(0.32, 1.37, 0.0), Vector3(0.47, 1.12, 0.02), Vector3(0.47, 1.26, -0.24))
	for i in 4:
		b.ring("iron", Vector3(0.5, 1.21 + i * 0.03, -0.27), 0.043, 0.014, IRON, IRON_WORN)


static func _limb(b: Builder, shoulder: Vector3, elbow: Vector3, wrist: Vector3) -> void:
	b.tube("iron", [shoulder, shoulder.lerp(elbow, 0.5), elbow], [0.045, 0.05, 0.036], 8, IRON, IRON_WORN)
	b.tube("iron", [elbow, elbow.lerp(wrist, 0.35), wrist], [0.036, 0.055, 0.032], 8, IRON, IRON_WORN)
	b.ball("copper", elbow, 0.052, COPPER, COPPER_WORN)
	b.ball("iron", wrist, 0.045, IRON, IRON_WORN)


## Crosse : hampe à nœuds de cuivre, volute gothique refermée vers l'avant, crochet.
static func _crosier(b: Builder) -> void:
	b.tube("iron", [Vector3(0.5, 0.06, -0.27), Vector3(0.5, 1.2, -0.27), Vector3(0.5, 2.3, -0.27)], [0.018, 0.026, 0.024], 8, IRON, IRON_WORN)
	var hook: Array = []
	var radii: Array = []
	for i in 13:
		var a := lerpf(0.0, PI * 1.28, i / 12.0)
		var r := lerpf(0.16, 0.115, i / 12.0)
		hook.append(Vector3(0.5, 2.56 + sin(a) * r * 1.5, -0.415 + cos(a) * r))
		radii.append(lerpf(0.026, 0.011, i / 12.0))
	hook.push_front(Vector3(0.5, 2.28, -0.27))
	radii.push_front(0.025)
	b.tube("iron", hook, radii, 8, IRON, IRON_WORN)
	for y: float in [0.62, 1.55, 2.3]:
		b.ball("copper", Vector3(0.5, y, -0.27), 0.047, COPPER, COPPER_WORN)
		b.ring("copper", Vector3(0.5, y + 0.05, -0.27), 0.034, 0.012, COPPER, COPPER_WORN)
	b.lathe("iron", [[0.0, -0.14], [0.03, 0.0], [0.0, 0.03]], 6, IRON, IRON_WORN, 0, 0.0, 0.0, false, Transform3D(Basis.IDENTITY, Vector3(0.5, 0.14, -0.27)))
	for i in 4:   # crochets de feuillage gothique sur le dos de la volute
		var a := 0.35 + i * 0.55
		var dir := Vector3(0, sin(a), cos(a))
		b.tube("iron", [Vector3(0.5, 2.56, -0.415) + dir * Vector3(1, 0.23, 0.155), Vector3(0.5, 2.56, -0.415) + dir * Vector3(1, 0.31, 0.225)], [0.018, 0.003], 5, IRON, IRON_WORN)


## Cage de la lanterne (repère : anneau à l'origine, elle pend dessous).
static func _cage(b: Builder) -> void:
	b.tube("iron", [Vector3(0, 0.02, 0), Vector3(0, -0.03, 0)], [0.01, 0.01], 5, IRON, IRON_WORN)
	b.lathe("copper", [[0.0, 0.0], [0.03, -0.02], [0.06, -0.05], [0.115, -0.085], [0.115, -0.1], [0.05, -0.09]], 12, COPPER, COPPER_WORN)
	b.lathe("copper", [[0.03, -0.29], [0.085, -0.28], [0.085, -0.3], [0.03, -0.34], [0.0, -0.4]], 12, COPPER, COPPER_WORN)
	for i in 6:
		var a := TAU * i / 6.0
		var d := Vector3(cos(a), 0, sin(a))
		b.tube("iron", [d * 0.1 + Vector3(0, -0.09, 0), d * 0.128 + Vector3(0, -0.19, 0), d * 0.08 + Vector3(0, -0.29, 0)], [0.008, 0.009, 0.008], 5, IRON, IRON_WORN)


## Assembleur de maillage : une surface par matière, couleurs de sommet (creux → arête), normales lissées par forme.
class Builder:
	var _st := {}
	var _smooth := 0

	func _tool(mat: String) -> SurfaceTool:
		if not _st.has(mat):
			var st := SurfaceTool.new()
			st.begin(Mesh.PRIMITIVE_TRIANGLES)
			_st[mat] = st
		return _st[mat]

	func _grid(mat: String, rows: Array, tones: Array, flat: bool) -> void:
		var st := _tool(mat)
		_smooth += 1
		st.set_smooth_group(-1 if flat else _smooth)
		for i in rows.size() - 1:
			var n: int = (rows[i] as Array).size()
			for j in n:
				var k := (j + 1) % n
				for v: Array in [[i, j], [i + 1, k], [i + 1, j], [i, j], [i, k], [i + 1, k]]:
					st.set_color(tones[v[0]][v[1]])
					st.set_uv(Vector2(0.0, float(v[0]) / (rows.size() - 1)))
					st.add_vertex(rows[v[0]][v[1]])

	## Profil [[rayon, hauteur]…] de bas en haut, tourné autour de Y. `folds` plis de profondeur `depth` ; les arêtes
	## (grands rayons) prennent `worn`, les creux s'assombrissent.
	func lathe(mat: String, profile: Array, segs: int, base: Color, worn: Color, folds := 0, depth := 0.0, phase := 0.0,
			flat := false, at := Transform3D.IDENTITY) -> void:
		var widest := 0.001
		var low := INF
		var high := -INF
		for p: Array in profile:
			widest = maxf(widest, p[0])
			low = minf(low, p[1])
			high = maxf(high, p[1])
		if profile[0][1] > profile[-1][1]:
			profile = profile.duplicate()
			profile.reverse()
		var rows: Array = []
		var tones: Array = []
		for p: Array in profile:
			var row: Array = []
			var tone: Array = []
			for j in segs:
				var a := TAU * j / segs
				var fold := 0.0
				if folds > 0:
					fold = absf(sin((a * folds + phase * TAU) * 0.5)) * 2.0 - 1.0   # crêtes arrondies, creux vifs
				var r := float(p[0]) * (1.0 + fold * depth)
				row.append(at * Vector3(cos(a) * r, p[1], sin(a) * r))
				var edge := smoothstep(0.86, 1.0, float(p[0]) / widest) * (0.55 if folds == 0 else 0.35 + 0.3 * fold)
				var c := base.lerp(worn, clampf(edge, 0.0, 1.0))
				if folds > 0:
					c = c.darkened(clampf(-fold, 0.0, 1.0) * 0.7)
				tone.append(c.darkened(0.25 * (1.0 - (float(p[1]) - low) / maxf(high - low, 0.001))))
			rows.append(row)
			tones.append(tone)
		_grid(mat, rows, tones, flat)

	## Tube le long de `pts`, rayons `radii`, bouts fermés.
	func tube(mat: String, pts: Array, radii: Array, segs: int, base: Color, worn: Color) -> void:
		var rows: Array = []
		var tones: Array = []
		var side := Vector3.ZERO
		for i in pts.size():
			var dir := ((pts[mini(i + 1, pts.size() - 1)] as Vector3) - (pts[maxi(i - 1, 0)] as Vector3)).normalized()
			if side == Vector3.ZERO:
				side = dir.cross(Vector3.RIGHT if absf(dir.x) < 0.9 else Vector3.UP).normalized()
			side = (side - dir * side.dot(dir)).normalized()
			var up := side.cross(dir)
			var row: Array = []
			var tone: Array = []
			for j in segs:
				var a := TAU * j / segs
				row.append((pts[i] as Vector3) + (side * cos(a) + up * sin(a)) * float(radii[i]))
				tone.append(base.lerp(worn, 0.35 if j % 3 == 0 else 0.0))
			rows.append(row)
			tones.append(tone)
		for cap in 2:
			var c: Array = []
			c.resize(segs)
			c.fill(pts[0] if cap == 0 else pts[-1])
			if cap == 0:
				rows.push_front(c)
				tones.push_front(tones[0])
			else:
				rows.push_back(c)
				tones.push_back(tones[-1])
		_grid(mat, rows, tones, false)

	func ball(mat: String, at: Vector3, r: float, base: Color, worn: Color, rows := 6, segs := 10) -> void:
		var profile: Array = []
		for i in rows + 1:
			var a := lerpf(-PI * 0.5, PI * 0.5, float(i) / rows)
			profile.append([cos(a) * r, sin(a) * r])
		lathe(mat, profile, segs, base, worn, 0, 0.0, 0.0, false, Transform3D(Basis.IDENTITY, at))

	## Anneau couché (jonc) de rayon `r`.
	func ring(mat: String, at: Vector3, r: float, thick: float, base: Color, worn: Color) -> void:
		var profile: Array = []
		for i in 6:
			var a := TAU * i / 5.0 + PI
			profile.append([r + cos(a) * thick, sin(a) * thick])
		var rows: Array = []
		var tones: Array = []
		for p: Array in profile:
			var row: Array = []
			var tone: Array = []
			for j in 12:
				var t := TAU * j / 12.0
				row.append(at + Vector3(cos(t) * p[0], p[1], sin(t) * p[0]))
				tone.append(base.lerp(worn, clampf((float(p[0]) - r) / thick, 0.0, 1.0)))
			rows.append(row)
			tones.append(tone)
		_grid(mat, rows, tones, false)

	func box(mat: String, size: Vector3, at: Transform3D, tone: Color) -> void:
		prism(mat, [Vector2(-size.x, -size.y) * 0.5, Vector2(size.x, -size.y) * 0.5, Vector2(size.x, size.y) * 0.5, Vector2(-size.x, size.y) * 0.5],
				size.z, at, tone, tone)

	## Lame dressée, pointe en haut, large de `w`, haute de `h` (base à l'origine).
	func blade(mat: String, at: Transform3D, w: float, h: float, thick: float, base: Color, worn: Color) -> void:
		prism(mat, [Vector2(-w * 0.42, 0), Vector2(w * 0.42, 0), Vector2(w * 0.5, h * 0.5), Vector2(0, h), Vector2(-w * 0.5, h * 0.5)], thick, at, base, worn)

	## Plaque en arc brisé (gothique) tournée vers −Z, penchée de `tilt_deg`.
	func ogive(mat: String, at: Vector3, w: float, h: float, thick: float, base: Color, worn: Color, tilt_deg: float) -> void:
		var pts: Array = [Vector2(-w * 0.5, 0), Vector2(w * 0.5, 0), Vector2(w * 0.5, h * 0.55), Vector2(w * 0.4, h * 0.75), Vector2(w * 0.2, h * 0.92),
				Vector2(0, h), Vector2(-w * 0.2, h * 0.92), Vector2(-w * 0.4, h * 0.75), Vector2(-w * 0.5, h * 0.55)]
		prism(mat, pts, thick, Transform3D(Basis(Vector3.RIGHT, deg_to_rad(tilt_deg)), at), base, worn)

	## Contour convexe `pts` (sens direct, plan XY) épaissi en Z ; chants usés.
	func prism(mat: String, pts: Array, thick: float, at: Transform3D, base: Color, worn: Color) -> void:
		var st := _tool(mat)
		st.set_smooth_group(-1)
		var z := thick * 0.5
		for i in pts.size():
			var a: Vector2 = pts[i]
			var c: Vector2 = pts[(i + 1) % pts.size()]
			_tri(st, at, [Vector3(a.x, a.y, -z), Vector3(c.x, c.y, -z), Vector3(c.x, c.y, z)], worn)
			_tri(st, at, [Vector3(a.x, a.y, -z), Vector3(c.x, c.y, z), Vector3(a.x, a.y, z)], worn)
			if i > 0 and i < pts.size() - 1:
				var o: Vector2 = pts[0]
				_tri(st, at, [Vector3(o.x, o.y, -z), Vector3(c.x, c.y, -z), Vector3(a.x, a.y, -z)], base)
				_tri(st, at, [Vector3(o.x, o.y, z), Vector3(a.x, a.y, z), Vector3(c.x, c.y, z)], base)

	func _tri(st: SurfaceTool, at: Transform3D, v: Array, tone: Color) -> void:
		for p: Vector3 in [v[0], v[2], v[1]]:   # Godot : face avant en sens horaire
			st.set_color(tone)
			st.add_vertex(at * p)

	func done() -> ArrayMesh:
		var mesh := ArrayMesh.new()
		for mat: String in _st:
			var st: SurfaceTool = _st[mat]
			st.generate_normals()
			st.index()
			st.commit(mesh)
			mesh.surface_set_name(mesh.get_surface_count() - 1, mat)
		return mesh

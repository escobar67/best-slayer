extends Node3D
## Signe de la malédiction « Chair lourde » (Débordement, GDD multijoueur-pvp.md D5) sur un héros visé : la Fonderie
## le leste de sa propre fonte. Un joug de fer barre ses épaules, deux contrepoids y pendent, et deux vraies chaînes
## (maillons soudés, un sur deux tourné d'un quart) partent de sa ceinture et traînent derrière lui un lingot de fonte
## chacune (la forme des lingots de la cour). Fer en textures CC0 (`PvpFurniture.material`), jamais un aplat.
## La couleur de l'équipe qui maudit ne vit que dans la rainure des lingots. Aucune tache ni cercle au sol.
## Présentation seulement : la règle (saut et dash ×0,8) est posée par `DebordementDirector._set_heavy`.
## Réglages : `pvp.json > modes.debordement.curses.curse_heavy.look`.

const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")
const GameData := preload("res://src/core/game_data.gd")

## Couleur relative de l'équipe qui maudit (posée avant l'ajout à l'arbre).
var tint := Color("#E8A25A")
## Réglages (`look`), posés avant l'ajout à l'arbre ({} : valeurs par défaut).
var cfg: Dictionary = {}
## Maillons de chaîne posés (pour les tests).
var links: Array[MeshInstance3D] = []
## Lingots traînés (pour les tests).
var ingots: Array[MeshInstance3D] = []

var _swing: Array[Node3D] = []
var _t := 0.0


func _ready() -> void:
	var mats: Dictionary = {}
	if GameData.get_state() != GameData.State.NOT_LOADED:
		mats = (GameData.get_domain("arena_debordement").get("layout", {}) as Dictionary).get("materials", {})
	var iron := PvpFurniture.material("fer", mats)
	iron.set_shader_parameter("uv_scale", 2.2)
	var cast := PvpFurniture.material("plaque", mats)
	cast.set_shader_parameter("uv_scale", 1.6)
	# Rainure : la couleur de l'équipe qui maudit couve dans le fer (ombrée, énergie basse : ni aplat ni blanc)
	var groove := StandardMaterial3D.new()
	groove.albedo_color = tint.darkened(0.75)
	groove.roughness = 0.7
	groove.emission_enabled = true
	groove.emission = tint
	groove.emission_energy_multiplier = float(cfg.get("groove_glow", 1.2))
	var link_len := float(cfg.get("link_m", 0.2))
	var link_mesh := link_mesh_of(link_len, link_len * 0.34, link_len * 0.11)
	var ingot_size: Array = cfg.get("ingot_m", [0.5, 0.19, 0.26])
	var drag := float(cfg.get("drag_m", 1.25))
	var hip := float(cfg.get("hip_m", 0.95))
	var yoke_y := float(cfg.get("yoke_m", 1.42))
	var n := maxi(4, int(cfg.get("links", 9)))
	# Joug : barre sur les épaules, deux colliers, contrepoids pendus à trois maillons
	var yoke := _box(Vector3(float(cfg.get("yoke_wide_m", 0.92)), 0.09, 0.15), Vector3(0.0, yoke_y, 0.06), iron)
	yoke.name = "Joug"
	for side: float in [-1.0, 1.0]:
		var x := side * float(cfg.get("yoke_wide_m", 0.92)) * 0.5
		_box(Vector3(0.07, 0.17, 0.2), Vector3(x, yoke_y, 0.06), cast)
		var hang := Node3D.new()
		hang.position = Vector3(x, yoke_y - 0.06, 0.06)
		add_child(hang)
		_swing.append(hang)
		for i in 3:
			var l := _link(hang, link_mesh, iron, Vector3(0.0, -link_len * 0.75 * (float(i) + 0.5), 0.0), Vector3.DOWN, i)
			l.scale = Vector3.ONE * 0.8
		var w := _ingot(hang, Vector3(0.3, 0.14, 0.16), cast, groove)
		w.position = Vector3(0.0, -link_len * 2.4 - 0.15, 0.0)
		w.rotation.z = PI * 0.5
	# Chaînes : de la ceinture au sol, puis à plat jusqu'au lingot (le dos du héros est en +Z)
	for side: float in [-1.0, 1.0]:
		var from := Vector3(side * 0.17, hip, 0.14)
		var ground := Vector3(side * 0.3, link_len * 0.17, 0.55)
		var end := Vector3(side * 0.36, link_len * 0.17, drag - float(ingot_size[0]) * 0.5)
		var prev := from
		for i in n:
			var k := (float(i) + 0.5) / float(n)
			# descente tendue jusqu'au sol sur la première moitié, puis maillons couchés
			var p := from.lerp(ground, minf(k * 2.0, 1.0)) if k < 0.5 else ground.lerp(end, (k - 0.5) * 2.0)
			_link(self, link_mesh, iron, p, (p - prev).normalized() if i > 0 else (ground - from).normalized(), i)
			prev = p
		var ingot := _ingot(self, Vector3(float(ingot_size[0]), float(ingot_size[1]), float(ingot_size[2])), cast, groove)
		ingot.position = Vector3(side * 0.36, 0.0, drag)
		ingot.rotation.y = PI * 0.5 + side * 0.22
		ingots.append(ingot)
	# Écailles de rouille qui tombent des épaules
	var flakes := CPUParticles3D.new()
	flakes.amount = 18
	flakes.lifetime = 0.9
	flakes.position = Vector3(0.0, yoke_y, 0.0)
	flakes.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	flakes.emission_sphere_radius = 0.4
	flakes.direction = Vector3.DOWN
	flakes.spread = 12.0
	flakes.initial_velocity_min = 1.0
	flakes.initial_velocity_max = 2.0
	flakes.gravity = Vector3(0.0, -14.0, 0.0)
	flakes.scale_amount_min = 0.5
	flakes.scale_amount_max = 1.0
	var quad := BoxMesh.new()
	quad.size = Vector3(0.05, 0.015, 0.04)
	flakes.mesh = quad
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(0.3, 0.16, 0.09)
	fm.metallic = 0.4
	fm.roughness = 0.7
	flakes.material_override = fm
	add_child(flakes)


## Maillon de chaîne : boucle oblongue de `length` m (hors tout) et `width` m, fil carré de demi-côté `wire` m,
## couchée dans le plan XY, son grand axe sur Y. Un seul maillage pour toute la chaîne.
static func link_mesh_of(length: float, width: float, wire: float) -> ArrayMesh:
	var r := width * 0.5 - wire
	var straight := maxf(length * 0.5 - width * 0.5, 0.0)
	var path: Array[Vector2] = []
	var steps := 5
	for i in steps + 1:
		var a := PI * float(i) / float(steps)
		path.append(Vector2(cos(a) * r, straight + sin(a) * r))
	for i in steps + 1:
		var a := PI + PI * float(i) / float(steps)
		path.append(Vector2(cos(a) * r, -straight + sin(a) * r))
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var count := path.size()
	for i in count:
		var p0 := path[i]
		var p1 := path[(i + 1) % count]
		var n0 := (p0 - Vector2(0.0, signf(p0.y) * straight)).normalized()
		var n1 := (p1 - Vector2(0.0, signf(p1.y) * straight)).normalized()
		if n0 == Vector2.ZERO:
			n0 = Vector2(signf(p0.x), 0.0)
		if n1 == Vector2.ZERO:
			n1 = Vector2(signf(p1.x), 0.0)
		# quatre faces du fil carré entre deux sections (coins : dehors/dedans × devant/derrière)
		var ring0: Array[Vector3] = []
		var ring1: Array[Vector3] = []
		for c: Vector2 in [Vector2(1, 1), Vector2(1, -1), Vector2(-1, -1), Vector2(-1, 1)]:
			ring0.append(Vector3(p0.x + n0.x * wire * c.x, p0.y + n0.y * wire * c.x, wire * c.y))
			ring1.append(Vector3(p1.x + n1.x * wire * c.x, p1.y + n1.y * wire * c.x, wire * c.y))
		for f in 4:
			var a0 := ring0[f]
			var b0 := ring0[(f + 1) % 4]
			var a1 := ring1[f]
			var b1 := ring1[(f + 1) % 4]
			for v: Vector3 in [a0, a1, b1, a0, b1, b0]:
				st.add_vertex(v)
	st.generate_normals()
	return st.commit()


func _link(parent: Node3D, mesh: Mesh, mat: Material, at: Vector3, along: Vector3, index: int) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	m.mesh = mesh
	m.material_override = mat
	m.position = at
	# grand axe (Y du maillon) le long de la chaîne ; un maillon sur deux tourné d'un quart autour de cet axe
	var y := along.normalized() if along.length() > 0.001 else Vector3.DOWN
	var x := y.cross(Vector3.RIGHT if absf(y.dot(Vector3.RIGHT)) < 0.9 else Vector3.FORWARD).normalized()
	m.basis = Basis(x, y, x.cross(y)) * Basis(Vector3.UP, PI * 0.5 if index % 2 == 1 else 0.0)
	parent.add_child(m)
	links.append(m)
	return m


## Lingot de fonte : tronc de pyramide à base rectangulaire (dépouille des lingotières), rainure à la couleur du sort.
func _ingot(parent: Node3D, size: Vector3, mat: Material, groove: Material) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var b := Vector2(size.x, size.z) * 0.5
	var t := b * 0.74
	var lo: Array[Vector3] = [Vector3(-b.x, 0, -b.y), Vector3(b.x, 0, -b.y), Vector3(b.x, 0, b.y), Vector3(-b.x, 0, b.y)]
	var hi: Array[Vector3] = [Vector3(-t.x, size.y, -t.y), Vector3(t.x, size.y, -t.y), Vector3(t.x, size.y, t.y), Vector3(-t.x, size.y, t.y)]
	for i in 4:
		var j := (i + 1) % 4
		for v: Vector3 in [lo[i], hi[i], hi[j], lo[i], hi[j], lo[j]]:
			st.add_vertex(v)
	for v: Vector3 in [hi[0], hi[3], hi[2], hi[0], hi[2], hi[1], lo[0], lo[1], lo[2], lo[0], lo[2], lo[3]]:
		st.add_vertex(v)
	st.generate_normals()
	m.mesh = st.commit()
	m.material_override = mat
	parent.add_child(m)
	var g := MeshInstance3D.new()
	var gm := BoxMesh.new()
	gm.size = Vector3(size.x * 0.5, 0.012, size.z * 0.16)
	g.mesh = gm
	g.position.y = size.y + 0.004
	g.material_override = groove
	g.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	m.add_child(g)
	return m


func _box(size: Vector3, at: Vector3, mat: Material) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	m.mesh = bm
	m.position = at
	m.material_override = mat
	add_child(m)
	return m


func _process(delta: float) -> void:
	_t += delta
	# Les contrepoids se balancent lourdement (lent, faible amplitude), en opposition
	for i in _swing.size():
		_swing[i].rotation.x = sin(_t * 2.4 + float(i) * PI) * 0.12

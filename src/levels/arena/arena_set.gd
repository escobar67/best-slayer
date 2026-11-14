extends RefCounted
## Décor de l'arène d'après le moodboard « Arène industrielle » (2026-11-10) : cour pavée de pierre gris-bleu,
## arcades gothiques en ogive renforcées de treillis rouillés, presses hydrauliques et néons froids dans les
## alcôves, tuyaux, vapeur, silhouettes de château au loin. Présentation seulement : aucune collision ajoutée
## (les murs invisibles de la scène gardent les joueurs dans l'aire de jeu).

const Toon := preload("res://src/core/toon.gd")
const StaticBatch := preload("res://src/core/static_batch.gd")

const HALF := 30.5          # demi-côté de l'aire de jeu (murs de collision)
const BAY := 7.625          # largeur d'une travée (8 travées par côté)
const PIER := 1.5
const SPRING := 6.0         # hauteur de naissance de l'ogive
const WALL_TOP := 12.5
const DEPTH := 5.0          # profondeur des alcôves

var stone: Material
var stone_dark: StandardMaterial3D
var rust: StandardMaterial3D
var iron: StandardMaterial3D
var neon: StandardMaterial3D
var root: Node3D


func build(arena: Node) -> void:
	root = Node3D.new()
	root.name = "ArenaSet"
	arena.add_child.call_deferred(root)
	# pierre appareillée (joints, grain, suie au pied, coulures de mousse) plutôt qu'un aplat
	var masonry := ShaderMaterial.new()
	masonry.shader = preload("res://assets/shaders/fonderie_stone.gdshader")
	masonry.set_shader_parameter("block_a", Color(0.20, 0.21, 0.235))
	masonry.set_shader_parameter("block_b", Color(0.27, 0.28, 0.305))
	stone = masonry
	stone_dark = _mat(Color(0.05, 0.055, 0.065), 0.0, 1.0)
	rust = _mat(Color(0.30, 0.13, 0.07), 0.5, 0.7)
	iron = _mat(Color(0.2, 0.21, 0.23), 0.6, 0.55)
	neon = StandardMaterial3D.new()
	neon.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	neon.albedo_color = Color(0.85, 0.95, 1.0)
	neon.emission_enabled = true
	neon.emission = Color(0.8, 0.95, 1.0)
	neon.emission_energy_multiplier = 3.0
	for side in 4:
		_side(side)
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		_corner(Vector3(c.x * (HALF + 1.5), 0.0, c.y * (HALF + 1.5)))
	_castle()
	# Un maillage par matériau et par côté au lieu de ~1 100 boîtes et cylindres (appels de dessin, ADR-0012)
	StaticBatch.merge(root)


func _mat(col: Color, metal: float, rough: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.metallic = metal
	m.roughness = rough
	Toon.stylize_material(m, {"outline": 0.0, "rim": 0.15})
	return m


## Repère d'un côté : origine sur la ligne de mur, X le long du mur, Z vers l'extérieur.
func _side(side: int) -> void:
	var holder := Node3D.new()
	root.add_child(holder)
	holder.rotation.y = side * PI * 0.5
	holder.position = Vector3(0, 0, HALF).rotated(Vector3.UP, side * PI * 0.5)
	# muret + garde-corps côté jeu
	_box(holder, Vector3(HALF * 2.0, 0.5, 0.8), Vector3(0, 0.25, 0.3), stone)
	_box(holder, Vector3(HALF * 2.0, 0.07, 0.07), Vector3(0, 1.15, 0.1), rust)
	for i in 31:
		_box(holder, Vector3(0.07, 0.65, 0.07), Vector3(-HALF + i * (HALF * 2.0 / 30.0), 0.82, 0.1), rust)
	var n := 8
	for i in n + 1:
		var x := -HALF + i * BAY
		_pier(holder, x)
	for i in n:
		var x := -HALF + BAY * (i + 0.5)
		_bay(holder, x, (i + side) % 3)
	# bandeau supérieur + créneaux
	_box(holder, Vector3(HALF * 2.0 + 3.0, WALL_TOP - SPRING - 2.6, 1.6), Vector3(0, (WALL_TOP + SPRING + 2.6) * 0.5, 1.0), stone)
	for i in 21:
		_box(holder, Vector3(1.4, 1.0, 1.6), Vector3(-HALF - 1.0 + i * 3.1, WALL_TOP + 0.5, 1.0), stone)
	# fond des alcôves
	_box(holder, Vector3(HALF * 2.0 + 3.0, WALL_TOP, 0.6), Vector3(0, WALL_TOP * 0.5, DEPTH), stone_dark)
	# grand tuyau courant le long du mur, dans les alcôves
	_pipe(holder, Vector3(-HALF, 2.6, DEPTH - 0.8), Vector3(HALF, 2.6, DEPTH - 0.8), 0.32, rust)


func _pier(holder: Node3D, x: float) -> void:
	_box(holder, Vector3(PIER, WALL_TOP, 1.8), Vector3(x, WALL_TOP * 0.5, 1.0), stone)
	_box(holder, Vector3(PIER + 0.3, 0.9, 2.1), Vector3(x, 0.45, 1.0), stone)                # socle
	# treillis rouillé en X sur la face
	var h := SPRING + 1.0
	_box(holder, Vector3(0.12, h, 0.12), Vector3(x - 0.55, h * 0.5 + 0.9, 0.0), rust)
	_box(holder, Vector3(0.12, h, 0.12), Vector3(x + 0.55, h * 0.5 + 0.9, 0.0), rust)
	for k in 3:
		var y := 1.6 + k * 2.1
		var a := _box(holder, Vector3(0.09, 2.4, 0.09), Vector3(x, y + 1.0, -0.02), rust)
		a.rotation.z = 0.48
		var b := _box(holder, Vector3(0.09, 2.4, 0.09), Vector3(x, y + 1.0, -0.02), rust)
		b.rotation.z = -0.48
		_box(holder, Vector3(1.2, 0.1, 0.12), Vector3(x, y, 0.0), rust)


## Travée : ogive + contenu de l'alcôve (presse hydraulique, citerne ou vide) + néon.
func _bay(holder: Node3D, x: float, kind: int) -> void:
	var mi := MeshInstance3D.new()
	mi.mesh = _ogive_mesh(BAY - PIER, 0.55, 1.8)
	mi.material_override = stone
	holder.add_child(mi)
	mi.position = Vector3(x, SPRING, 1.0)
	# tympan sombre au-dessus de l'ogive
	_box(holder, Vector3(BAY - PIER, 2.0, 0.3), Vector3(x, SPRING + 3.4, 1.9), stone)
	# néon froid
	_box(holder, Vector3(1.6, 0.08, 0.08), Vector3(x, SPRING + 1.2, 2.2), neon)
	var l := OmniLight3D.new()
	l.light_color = Color(0.78, 0.9, 1.0)
	l.light_energy = 1.4
	l.omni_range = 9.0
	holder.add_child(l)
	l.position = Vector3(x, SPRING + 0.9, 1.5)
	match kind:
		0:
			_press(holder, Vector3(x, 0, DEPTH - 2.0))
		1:
			_tank(holder, Vector3(x - 1.4, 0, DEPTH - 1.6))
			_steam(holder, Vector3(x + 1.2, 0.4, DEPTH - 2.2))
		2:
			_steam(holder, Vector3(x, 0.4, DEPTH - 2.0))
			_box(holder, Vector3(2.2, 0.8, 1.0), Vector3(x, 0.4, DEPTH - 1.2), iron)


func _press(holder: Node3D, p: Vector3) -> void:
	_box(holder, Vector3(3.6, 0.9, 2.4), p + Vector3(0, 0.45, 0), stone)                    # base
	for s: float in [-1.0, 1.0]:
		_box(holder, Vector3(0.45, 5.2, 0.6), p + Vector3(1.35 * s, 3.1, 0), iron)            # montants
	_box(holder, Vector3(3.4, 0.7, 0.9), p + Vector3(0, 5.5, 0), rust)                        # traverse haute
	_box(holder, Vector3(2.4, 0.5, 1.2), p + Vector3(0, 2.6, 0), rust)                        # plateau mobile
	var c := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 0.32
	cm.bottom_radius = 0.32
	cm.height = 2.6
	c.mesh = cm
	c.material_override = iron
	holder.add_child(c)
	c.position = p + Vector3(0, 4.0, 0)
	_steam(holder, p + Vector3(1.9, 0.9, -0.6))


func _tank(holder: Node3D, p: Vector3) -> void:
	var t := MeshInstance3D.new()
	var cm := CapsuleMesh.new()
	cm.radius = 0.9
	cm.height = 3.6
	t.mesh = cm
	t.material_override = iron
	holder.add_child(t)
	t.position = p + Vector3(0, 1.8, 0)
	for y: float in [1.0, 2.6]:
		var ring := MeshInstance3D.new()
		var tm := TorusMesh.new()
		tm.inner_radius = 0.88
		tm.outer_radius = 0.98
		ring.mesh = tm
		ring.material_override = rust
		holder.add_child(ring)
		ring.position = p + Vector3(0, y, 0)
	_pipe(holder, p + Vector3(0, 3.4, 0), p + Vector3(0, 3.4, -1.6), 0.15, rust)


func _corner(p: Vector3) -> void:
	_box(root, Vector3(3.5, WALL_TOP + 3.0, 3.5), p + Vector3(0, (WALL_TOP + 3.0) * 0.5, 0), stone)
	_box(root, Vector3(4.0, 0.6, 4.0), p + Vector3(0, WALL_TOP + 3.3, 0), stone)
	var dir := Vector3(-signf(p.x), 0, -signf(p.z)) * 1.9
	_pipe(root, p + dir + Vector3(0, 0.0, 0), p + dir + Vector3(0, 9.0, 0), 0.38, rust)


## Silhouettes de château au loin (gothique, brumeuses).
func _castle() -> void:
	var far := _mat(Color(0.16, 0.18, 0.22), 0.0, 1.0)
	var spots := [Vector3(-22, 0, -62), Vector3(-6, 0, -70), Vector3(14, 0, -64), Vector3(34, 0, -58),
		Vector3(-58, 0, -24), Vector3(62, 0, 10), Vector3(-60, 0, 30), Vector3(10, 0, 66)]
	var i := 0
	for s: Vector3 in spots:
		var h := 22.0 + float((i * 37) % 17)
		_box(root, Vector3(9, h, 9), s + Vector3(0, h * 0.5, 0), far)
		_box(root, Vector3(4, 10, 4), s + Vector3(2.5, h + 5.0, 1.0), far)
		var spire := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.0
		cm.bottom_radius = 2.4
		cm.height = 7.0
		cm.radial_segments = 4
		spire.mesh = cm
		spire.material_override = far
		root.add_child(spire)
		spire.position = s + Vector3(2.5, h + 13.5, 1.0)
		_box(root, Vector3(26, 14, 3), s + Vector3(13, 7, 4), far)            # courtine
		i += 1


# --- primitives ---------------------------------------------------------------

func _box(parent: Node3D, size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	mi.mesh = b
	mi.material_override = mat
	parent.add_child(mi)
	mi.position = pos
	return mi


func _pipe(parent: Node3D, a: Vector3, b: Vector3, r: float, mat: Material) -> void:
	var mi := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = r
	cm.bottom_radius = r
	cm.height = a.distance_to(b)
	cm.radial_segments = 12
	mi.mesh = cm
	mi.material_override = mat
	parent.add_child(mi)
	mi.position = (a + b) * 0.5
	var d := (b - a).normalized()
	if absf(d.dot(Vector3.UP)) < 0.999:
		mi.basis = Basis(Quaternion(Vector3.UP, d))
	# colliers
	var n := int(a.distance_to(b) / 2.5)
	for k in n + 1:
		var ring := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = r * 1.18
		cyl.bottom_radius = r * 1.18
		cyl.height = 0.14
		ring.mesh = cyl
		ring.material_override = iron
		parent.add_child(ring)
		ring.position = a.lerp(b, float(k) / maxf(n, 1))
		ring.basis = mi.basis


func _steam(parent: Node3D, p: Vector3) -> void:
	var ps := CPUParticles3D.new()
	ps.amount = 14
	ps.lifetime = 3.2
	ps.preprocess = 3.0
	ps.direction = Vector3(0, 1, 0)
	ps.spread = 18.0
	ps.initial_velocity_min = 0.5
	ps.initial_velocity_max = 1.1
	ps.gravity = Vector3(0, 0.15, 0)
	ps.scale_amount_min = 0.8
	ps.scale_amount_max = 1.6
	var curve := Curve.new()
	curve.add_point(Vector2(0, 0.4))
	curve.add_point(Vector2(1, 2.2))
	ps.scale_amount_curve = curve
	var grad := Gradient.new()
	grad.set_color(0, Color(0.85, 0.88, 0.9, 0.0))
	grad.add_point(0.2, Color(0.85, 0.88, 0.9, 0.22))
	grad.set_color(grad.get_point_count() - 1, Color(0.85, 0.88, 0.9, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(1.2, 1.2)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.vertex_color_use_as_albedo = true
	m.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	m.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	var tex := GradientTexture2D.new()
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(1.0, 0.5)
	var g2 := Gradient.new()
	g2.set_color(0, Color(1, 1, 1, 1))
	g2.set_color(1, Color(1, 1, 1, 0))
	tex.gradient = g2
	m.albedo_texture = tex
	q.material = m
	ps.mesh = q
	parent.add_child(ps)
	ps.position = p


## Ogive : anneau en arc brisé (deux arcs de cercle) extrudé en profondeur. Centré en X, base à y = 0.
func _ogive_mesh(span: float, band: float, depth: float) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var w := span * 0.5
	var r := span * 0.85                 # rayon des arcs (> demi-portée : ogive pointue)
	var seg := 10
	var outer: Array = []
	var inner: Array = []
	for side: float in [-1.0, 1.0]:
		var cx := -side * (r - w)         # centre de l'arc de ce côté
		var top_ang := acos((r - w) / r)  # angle au sommet
		var pts_o: Array = []
		var pts_i: Array = []
		for k in seg + 1:
			var t := float(k) / seg
			var ang := lerpf(0.0, top_ang, t)
			pts_o.append(Vector2(cx + side * r * cos(ang), r * sin(ang)))
			pts_i.append(Vector2(cx + side * (r - band) * cos(ang), (r - band) * sin(ang)))
		if side > 0:
			pts_o.reverse()
			pts_i.reverse()
		outer.append_array(pts_o)
		inner.append_array(pts_i)
	for k in outer.size() - 1:
		var o0: Vector2 = outer[k]
		var o1: Vector2 = outer[k + 1]
		var i0: Vector2 = inner[k]
		var i1: Vector2 = inner[k + 1]
		for z in [0.0, depth]:
			_quad(st, Vector3(o0.x, o0.y, z), Vector3(o1.x, o1.y, z), Vector3(i1.x, i1.y, z), Vector3(i0.x, i0.y, z))
		_quad(st, Vector3(i0.x, i0.y, 0), Vector3(i1.x, i1.y, 0), Vector3(i1.x, i1.y, depth), Vector3(i0.x, i0.y, depth))
		_quad(st, Vector3(o0.x, o0.y, 0), Vector3(o0.x, o0.y, depth), Vector3(o1.x, o1.y, depth), Vector3(o1.x, o1.y, 0))
	st.generate_normals()
	return st.commit()


func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3) -> void:
	for v in [a, b, c, a, c, d]:
		st.add_vertex(v)

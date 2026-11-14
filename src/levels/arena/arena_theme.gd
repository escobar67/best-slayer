extends RefCounted
## Univers de décor d'une arène générée (GDD Arène procédurale) : ciel, lumière, sol, pourtour, obstacles.
## Présentation seulement : les collisions viennent d'ArenaBuilder. Chaque univers (themes/*.gd) redéfinit
## `apply_environment`, `floor_material`, `build_perimeter`, `build_obstacle` et `build_wall_block`.
## Les formes sont construites à la main (boîtes, cylindres, arcs, tissus) puis regroupées par StaticBatch.

const STONE := preload("res://assets/shaders/fonderie_stone.gdshader")
const FLOOR := preload("res://assets/shaders/fonderie_floor.gdshader")
const SKY := preload("res://assets/shaders/arena_sky.gdshader")
const GameRng := preload("res://src/core/game_rng.gd")
const Rng := preload("res://src/core/rng.gd")
const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")

## Épaisseur du couronnement des massifs de contour.
const WALL_CAP := 0.32
## Demi-côté du carré de jeu (murs de collision de la scène) et largeur d'une travée du pourtour (8 par côté).
const HALF := 30.5
const BAY := 7.625

## Hasard de décor : dérivé de la graine de l'arène, sans toucher aux flux de jeu.
var deco: GameRng
var layout: ArenaLayout


func setup(arena_layout: ArenaLayout) -> void:
	layout = arena_layout
	deco = GameRng.new(Rng.derive_stream_seed(arena_layout.arena_seed, "decor"))


# --- À redéfinir par univers -----------------------------------------------------------------------------------

func apply_environment(_env: Environment, _sun: DirectionalLight3D) -> void:
	pass


func floor_material() -> Material:
	return floor_shader({})


func build_perimeter(_root: Node3D) -> void:
	pass


## Habille un obstacle : `center` au sol, `size` = largeur, hauteur, profondeur réelles.
func build_obstacle(_root: Node3D, _obstacle: Dictionary, _center: Vector3, _size: Vector3) -> void:
	pass


## Matières des massifs de contour : [corps, couronnement].
func wall_materials() -> Array[Material]:
	return [null, null]


## Ornement posé sur un grand massif (au moins 6 m de côté) : flèche, citerne, mât…
func build_wall_ornament(_root: Node3D, _center: Vector3, _size: Vector3) -> void:
	pass


## Habille un massif de contour plein : `center` au sol, `size` = largeur, hauteur, profondeur.
func build_wall_block(root: Node3D, center: Vector3, size: Vector3) -> void:
	var mats := wall_materials()
	box(root, Vector3(size.x, size.y - WALL_CAP, size.z), center + Vector3(0, (size.y - WALL_CAP) * 0.5, 0), mats[0])
	box(root, Vector3(size.x + 0.25, WALL_CAP, size.z + 0.25), center + Vector3(0, size.y - WALL_CAP * 0.5, 0), mats[1])
	if minf(size.x, size.z) >= 6.0:
		build_wall_ornament(root, center, size)


## Habille un biseau de contour : triangle au sol (x, z), hauteur.
func build_wall_wedge(root: Node3D, triangle: PackedVector2Array, height: float) -> void:
	var mats := wall_materials()
	prism(root, triangle, 0.0, height - WALL_CAP, mats[0])
	prism(root, triangle, height - WALL_CAP, height, mats[1])


# --- Matières --------------------------------------------------------------------------------------------------

func stone(block_a: Color, block_b: Color, joint: Color, block: Vector2 = Vector2(1.1, 0.55), moss := 0.0) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = STONE
	m.set_shader_parameter("block_a", block_a)
	m.set_shader_parameter("block_b", block_b)
	m.set_shader_parameter("joint", joint)
	m.set_shader_parameter("block_w", block.x)
	m.set_shader_parameter("block_h", block.y)
	m.set_shader_parameter("moss_amount", moss)
	return m


func flat(color: Color, roughness := 0.9, metallic := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = roughness
	m.metallic = metallic
	return m


func glow(color: Color, energy := 2.5) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.albedo_color = color
	m.emission_enabled = true
	m.emission = color
	m.emission_energy_multiplier = energy
	return m


func cloth_material(color: Color) -> StandardMaterial3D:
	var m := flat(color, 1.0)
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	return m


func floor_shader(params: Dictionary) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = FLOOR
	for key: String in params:
		m.set_shader_parameter(key, params[key])
	return m


func sky(params: Dictionary) -> Sky:
	var m := ShaderMaterial.new()
	m.shader = SKY
	for key: String in params:
		m.set_shader_parameter(key, params[key])
	var s := Sky.new()
	s.sky_material = m
	return s


# --- Formes ----------------------------------------------------------------------------------------------------

func node(parent: Node3D, at: Vector3 = Vector3.ZERO, yaw := 0.0) -> Node3D:
	var n := Node3D.new()
	parent.add_child(n)
	n.position = at
	n.rotation.y = yaw
	return n


func mesh(parent: Node3D, shape: Mesh, at: Vector3, material: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = shape
	mi.material_override = material
	parent.add_child(mi)
	mi.position = at
	return mi


func box(parent: Node3D, size: Vector3, at: Vector3, material: Material) -> MeshInstance3D:
	var b := BoxMesh.new()
	b.size = size
	return mesh(parent, b, at, material)


func cylinder(parent: Node3D, top: float, bottom: float, height: float, at: Vector3, material: Material, sides := 12) -> MeshInstance3D:
	var c := CylinderMesh.new()
	c.top_radius = top
	c.bottom_radius = bottom
	c.height = height
	c.radial_segments = sides
	c.rings = 1
	return mesh(parent, c, at, material)


## Tronc de pyramide à base rectangulaire (socles en trapèze, toits, glacis) posé sur `at` (centre de la base).
func frustum(parent: Node3D, bottom: Vector2, top: Vector2, height: float, at: Vector3, material: Material) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var b := [Vector3(-bottom.x, 0, -bottom.y) * 0.5, Vector3(bottom.x, 0, -bottom.y) * 0.5,
		Vector3(bottom.x, 0, bottom.y) * 0.5, Vector3(-bottom.x, 0, bottom.y) * 0.5]
	var t := [Vector3(-top.x * 0.5, height, -top.y * 0.5), Vector3(top.x * 0.5, height, -top.y * 0.5),
		Vector3(top.x * 0.5, height, top.y * 0.5), Vector3(-top.x * 0.5, height, top.y * 0.5)]
	for k in 4:
		var n := (k + 1) % 4
		for v: Vector3 in [b[k], t[k], b[n], b[n], t[k], t[n]]:
			st.add_vertex(v)
	for v: Vector3 in [t[0], t[2], t[1], t[0], t[3], t[2]]:
		st.add_vertex(v)
	st.generate_normals()
	return mesh(parent, st.commit(), at, material)


## Prisme droit à base triangulaire (x, z) entre deux hauteurs : biseaux du contour.
func prism(parent: Node3D, triangle: PackedVector2Array, y0: float, y1: float, material: Material) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var pts := Array(triangle)
	# sens horaire vu de dessus : faces tournées vers l'extérieur
	var a: Vector2 = pts[0]
	var b: Vector2 = pts[1]
	var c: Vector2 = pts[2]
	if (b - a).cross(c - a) > 0.0:
		pts.reverse()
	var low: Array[Vector3] = []
	var high: Array[Vector3] = []
	for p: Vector2 in pts:
		low.append(Vector3(p.x, y0, p.y))
		high.append(Vector3(p.x, y1, p.y))
	for v: Vector3 in [high[0], high[1], high[2]]:
		st.add_vertex(v)
	for k in 3:
		var n := (k + 1) % 3
		for v: Vector3 in [low[k], high[k], low[n], low[n], high[k], high[n]]:
			st.add_vertex(v)
	st.generate_normals()
	return mesh(parent, st.commit(), Vector3.ZERO, material)


## Arc de blocs dans le plan XY du parent (arcades, anneaux d'astrolabe) : `section` = épaisseur, profondeur.
func arc(parent: Node3D, center: Vector3, radii: Vector2, start: float, stop: float, section: Vector2, count: int, material: Material) -> void:
	var unit := BoxMesh.new()
	unit.size = Vector3.ONE
	for i in count:
		var a := lerpf(start, stop, float(i) / count)
		var b := lerpf(start, stop, float(i + 1) / count)
		var p := Vector3(radii.x * cos(a), radii.y * sin(a), 0)
		var q := Vector3(radii.x * cos(b), radii.y * sin(b), 0)
		var tangent := q - p
		var block := mesh(parent, unit, center + (p + q) * 0.5, material)
		block.rotation.z = atan2(tangent.y, tangent.x)
		block.scale = Vector3(tangent.length() + 0.045, section.x, section.y)


## Ogive (arc brisé) : bandeau d'épaisseur `band`, de profondeur `depth`, naissance en (0, 0), portée `span`.
func ogive(parent: Node3D, span: float, band: float, depth: float, at: Vector3, material: Material, pointed := 0.85) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var w := span * 0.5
	var r := span * pointed
	var seg := 10
	var outer: Array[Vector2] = []
	var inner: Array[Vector2] = []
	for side: float in [-1.0, 1.0]:
		var cx := -side * (r - w)
		var top_angle := acos(clampf((r - w) / r, -1.0, 1.0))
		var po: Array[Vector2] = []
		var pi: Array[Vector2] = []
		for k in seg + 1:
			var angle := lerpf(0.0, top_angle, float(k) / seg)
			po.append(Vector2(cx + side * r * cos(angle), r * sin(angle)))
			pi.append(Vector2(cx + side * (r - band) * cos(angle), (r - band) * sin(angle)))
		if side > 0:
			po.reverse()
			pi.reverse()
		outer.append_array(po)
		inner.append_array(pi)
	var z := depth * 0.5
	for k in outer.size() - 1:
		var o0 := outer[k]
		var o1 := outer[k + 1]
		var i0 := inner[k]
		var i1 := inner[k + 1]
		for face: float in [-1.0, 1.0]:
			var quad := [Vector3(o0.x, o0.y, z * face), Vector3(o1.x, o1.y, z * face), Vector3(i1.x, i1.y, z * face), Vector3(i0.x, i0.y, z * face)]
			for v: Vector3 in [quad[0], quad[1], quad[2], quad[0], quad[2], quad[3]]:
				st.add_vertex(v)
		# intrados et extrados
		for pair: Array in [[i0, i1], [o1, o0]]:
			var a: Vector2 = pair[0]
			var b: Vector2 = pair[1]
			for v: Vector3 in [Vector3(a.x, a.y, -z), Vector3(b.x, b.y, -z), Vector3(b.x, b.y, z), Vector3(a.x, a.y, -z), Vector3(b.x, b.y, z), Vector3(a.x, a.y, z)]:
				st.add_vertex(v)
	st.generate_normals()
	return mesh(parent, st.commit(), at, material)


## Tenture : bande de tissu de largeur `width` qui pend en feston (`drop`) et tombe de `fall` mètres.
func drape(parent: Node3D, at: Vector3, width: float, drop: float, fall: float, material: Material, yaw := 0.0) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var cols := 14
	var rows := 4
	var point := func(u: float, v: float) -> Vector3:
		return Vector3((u - 0.5) * width, -sin(u * PI) * drop - v * fall, sin(u * TAU * 3.0 + v * 2.0) * 0.16)
	for r in rows:
		for c in cols:
			var a: Vector3 = point.call(float(c) / cols, float(r) / rows)
			var b: Vector3 = point.call(float(c + 1) / cols, float(r) / rows)
			var d: Vector3 = point.call(float(c) / cols, float(r + 1) / rows)
			var e: Vector3 = point.call(float(c + 1) / cols, float(r + 1) / rows)
			for v: Vector3 in [a, d, b, b, d, e]:
				st.add_vertex(v)
	st.generate_normals()
	var mi := mesh(parent, st.commit(), at, material)
	mi.rotation.y = yaw
	return mi


## Bannière verticale (largeur × hauteur), bas en pointe.
func banner(parent: Node3D, at: Vector3, width: float, height: float, material: Material, yaw := 0.0) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var w := width * 0.5
	var pts := [Vector3(-w, 0, 0), Vector3(w, 0, 0), Vector3(w, -height * 0.85, 0.05), Vector3(0, -height, 0.1), Vector3(-w, -height * 0.85, 0.05)]
	for tri: Array in [[0, 4, 1], [1, 4, 2], [2, 4, 3]]:
		for k: int in tri:
			st.add_vertex(pts[k])
	st.generate_normals()
	var mi := mesh(parent, st.commit(), at, material)
	mi.rotation.y = yaw
	return mi


func light(parent: Node3D, at: Vector3, color: Color, energy: float, reach: float) -> OmniLight3D:
	var l := OmniLight3D.new()
	l.light_color = color
	l.light_energy = energy
	l.omni_range = reach
	l.shadow_enabled = false
	parent.add_child(l)
	l.position = at
	return l


## Repère d'un côté du carré : origine sur la ligne de mur, X le long du mur, Z vers l'extérieur.
## 0 : sud (+Z), 1 : est, 2 : nord (−Z, face au héros au départ), 3 : ouest.
func side_holder(root: Node3D, side: int) -> Node3D:
	var holder := Node3D.new()
	holder.name = "Cote%d" % side
	root.add_child(holder)
	holder.rotation.y = side * PI * 0.5
	holder.position = Vector3(0, 0, HALF).rotated(Vector3.UP, side * PI * 0.5)
	return holder


## Garde-corps : lisse haute, lisse basse et poteaux tous les `step` mètres, le long de X, centré sur `at`.
func railing(parent: Node3D, at: Vector3, length: float, height: float, step: float, material: Material, bar := 0.08) -> void:
	box(parent, Vector3(length, bar, bar), at + Vector3(0, height, 0), material)
	box(parent, Vector3(length, bar * 0.8, bar * 0.8), at + Vector3(0, height * 0.55, 0), material)
	var count := int(length / step)
	for i in count + 1:
		box(parent, Vector3(bar, height, bar), at + Vector3(-length * 0.5 + i * (length / count), height * 0.5, 0), material)

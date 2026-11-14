extends "res://src/levels/arena/arena_theme.gd"
## Cour des Astres morts (planche validée `design/art/PNG/Image ChatGPT 11 nov. 2026, 17_21_47.png` et
## `design/art/concepts/env_cour_des_astres_morts_v1.png`) : arcades gothiques de pierre claire, tentures rouge
## sombre, bougies, balustrade ouverte sur le vide, grand astrolabe et croissant de lune, ciel de nébuleuse.
## Sol d'ardoise sombre et mat, socles bas : le centre reste lisible (bible artistique §6).

const COLUMN_HEIGHT := 8.2
const ARCH_RISE := 3.0
const ENTABLATURE := 12.0

var pale: ShaderMaterial
var shade: ShaderMaterial
var dark: StandardMaterial3D
var cloth: StandardMaterial3D
var bronze: StandardMaterial3D
var ember: StandardMaterial3D
var far: StandardMaterial3D
var moon: StandardMaterial3D


func setup(arena_layout: ArenaLayout) -> void:
	super.setup(arena_layout)
	pale = stone(Color(0.50, 0.48, 0.46), Color(0.60, 0.57, 0.54), Color(0.33, 0.31, 0.31), Vector2(1.6, 0.8), 0.04)
	shade = stone(Color(0.27, 0.26, 0.27), Color(0.33, 0.32, 0.32), Color(0.17, 0.16, 0.17), Vector2(1.6, 0.8), 0.0)
	dark = flat(Color(0.045, 0.045, 0.06), 1.0)
	cloth = cloth_material(Color(0.34, 0.06, 0.075))
	bronze = flat(Color(0.42, 0.30, 0.14), 0.45, 0.8)
	ember = glow(Color(1.0, 0.62, 0.28), 2.6)
	far = flat(Color(0.075, 0.08, 0.125), 1.0)
	moon = flat(Color(0.40, 0.40, 0.46), 0.85)


func apply_environment(env: Environment, sun: DirectionalLight3D) -> void:
	env.sky = sky({"zenith": Color(0.05, 0.055, 0.10), "horizon": Color(0.20, 0.20, 0.28), "ground": Color(0.04, 0.04, 0.06),
		"cloud_color": Color(0.24, 0.24, 0.33), "cloud_amount": 0.65, "rift_strength": 1.0, "star_amount": 1.0})
	env.ambient_light_color = Color(0.50, 0.50, 0.58)
	env.ambient_light_energy = 0.75
	env.fog_light_color = Color(0.20, 0.19, 0.27)
	env.fog_density = 0.0045
	env.tonemap_exposure = 1.0
	if sun:
		sun.light_color = Color(0.92, 0.90, 0.98)
		sun.light_energy = 1.15


func floor_material() -> Material:
	return floor_shader({"stone_a": Color(0.10, 0.10, 0.11), "stone_b": Color(0.135, 0.135, 0.145), "grout": Color(0.05, 0.05, 0.055),
		"moss": Color(0.07, 0.07, 0.085), "tile_size": 3.0, "grate_chance": 0.0, "base_roughness": 0.78, "roughness_spread": 0.3,
		"edge_half": HALF, "edge_width": 7.0, "edge_dark": 0.75})


func build_perimeter(root: Node3D) -> void:
	var open_side := deco.int_range(0, 3)
	for side in 4:
		var holder := side_holder(root, side)
		if side == open_side:
			_open_side(holder)
		else:
			_arcade(holder, side)
	var corners := node(root)
	corners.name = "Tours"
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		_tower(corners, Vector3(c.x * (HALF + 2.6), 0.0, c.y * (HALF + 2.6)))
	_horizon(root)


# --- Pourtour ---------------------------------------------------------------------------------------------------

func _column(parent: Node3D, x: float, z: float, height: float) -> void:
	box(parent, Vector3(1.9, 0.5, 1.9), Vector3(x, 0.25, z), pale)
	box(parent, Vector3(1.5, 0.3, 1.5), Vector3(x, 0.65, z), pale)
	cylinder(parent, 0.52, 0.6, height - 1.5, Vector3(x, 0.8 + (height - 1.5) * 0.5, z), pale, 10)
	for dx: float in [-0.62, 0.62]:
		cylinder(parent, 0.13, 0.16, height - 1.5, Vector3(x + dx, 0.8 + (height - 1.5) * 0.5, z - 0.5), pale, 6)
	box(parent, Vector3(1.6, 0.3, 1.6), Vector3(x, height - 0.55, z), pale)
	box(parent, Vector3(1.95, 0.4, 1.95), Vector3(x, height - 0.2, z), pale)


func _arcade(holder: Node3D, side: int) -> void:
	var length := HALF * 2.0
	box(holder, Vector3(length + 5.0, 0.9, 4.4), Vector3(0, 0.45, 2.4), shade)             # stylobate
	box(holder, Vector3(length, 0.3, 0.7), Vector3(0, 0.15, -0.1), shade)                    # marche
	box(holder, Vector3(length + 5.0, 15.0, 0.6), Vector3(0, 7.5, 4.9), dark)                # fond d'ombre
	for i in 9:
		var x := -HALF + i * BAY
		_column(holder, x, 1.2, COLUMN_HEIGHT + 0.9)
		# pinacle au-dessus de chaque pile
		box(holder, Vector3(1.0, 2.4, 1.0), Vector3(x, ENTABLATURE + 2.5, 1.2), pale)
		frustum(holder, Vector2(1.3, 1.3), Vector2(0.08, 0.08), 2.2, Vector3(x, ENTABLATURE + 3.7, 1.2), pale)
		if (i + side) % 3 == 0:
			banner(holder, Vector3(x, COLUMN_HEIGHT - 0.2, 0.15), 1.5, 5.2, cloth)
	for i in 8:
		var x := -HALF + BAY * (i + 0.5)
		var radius := BAY * 0.5 - 0.7
		arc(holder, Vector3(x, COLUMN_HEIGHT + 0.9, 1.2), Vector2(radius, ARCH_RISE), 0.0, PI, Vector2(0.75, 1.5), 14, pale)
		arc(holder, Vector3(x, COLUMN_HEIGHT + 0.9, 1.05), Vector2(radius + 0.5, ARCH_RISE + 0.5), 0.0, PI, Vector2(0.22, 1.7), 14, pale)
		var kind := (i * 2 + side) % 4
		if kind == 0:
			drape(holder, Vector3(x, COLUMN_HEIGHT + 0.4, 0.5), BAY - 2.0, 1.7, 1.6, cloth)
		if kind == 1 or kind == 3:
			_candelabra(holder, Vector3(x, 0.9, 3.4), kind == 1)
		if kind == 2:
			box(holder, Vector3(2.6, 3.4, 0.5), Vector3(x, 2.6, 4.5), shade)                 # porte murée
			ogive(holder, 2.6, 0.35, 0.6, Vector3(x, 4.3, 4.45), pale)
	# entablement, corniche, garde-corps haut
	box(holder, Vector3(length + 4.0, 1.4, 2.3), Vector3(0, ENTABLATURE + 0.2, 1.3), pale)
	box(holder, Vector3(length + 4.6, 0.35, 2.8), Vector3(0, ENTABLATURE + 1.05, 1.3), pale)
	box(holder, Vector3(length + 4.0, 0.22, 0.45), Vector3(0, ENTABLATURE + 2.25, 0.3), pale)
	for i in 77:
		box(holder, Vector3(0.2, 0.95, 0.22), Vector3(-HALF + 0.4 + i * 0.795, ENTABLATURE + 1.7, 0.3), pale)


func _candelabra(holder: Node3D, at: Vector3, lit: bool) -> void:
	cylinder(holder, 0.05, 0.16, 2.2, at + Vector3(0, 1.1, 0), bronze, 6)
	box(holder, Vector3(1.1, 0.06, 0.06), at + Vector3(0, 2.1, 0), bronze)
	for dx: float in [-0.5, 0.0, 0.5]:
		cylinder(holder, 0.035, 0.035, 0.32, at + Vector3(dx, 2.3, 0), pale, 5)
		box(holder, Vector3(0.07, 0.11, 0.07), at + Vector3(dx, 2.52, 0), ember)
	if lit:
		light(holder, at + Vector3(0, 2.7, -0.4), Color(1.0, 0.72, 0.42), 2.2, 11.0)


func _open_side(holder: Node3D) -> void:
	var length := HALF * 2.0
	box(holder, Vector3(length + 5.0, 0.5, 1.0), Vector3(0, 0.25, 0.5), shade)
	box(holder, Vector3(length + 5.0, 0.24, 0.7), Vector3(0, 1.3, 0.5), pale)
	for i in 68:
		cylinder(holder, 0.1, 0.14, 0.7, Vector3(-HALF + i * 0.91, 0.85, 0.5), pale, 6)
	for i in 9:
		box(holder, Vector3(0.8, 1.7, 0.9), Vector3(-HALF + i * BAY, 0.85, 0.5), pale)
	# deux arches libres qui encadrent l'astrolabe
	for s: float in [-1.0, 1.0]:
		var x := s * BAY * 2.5
		for dx: float in [-BAY * 0.5, BAY * 0.5]:
			_column(holder, x + dx, 1.4, COLUMN_HEIGHT + 0.9)
		arc(holder, Vector3(x, COLUMN_HEIGHT + 0.9, 1.4), Vector2(BAY * 0.5 - 0.7, ARCH_RISE), 0.0, PI, Vector2(0.75, 1.5), 14, pale)
		box(holder, Vector3(BAY + 2.4, 1.2, 2.0), Vector3(x, ENTABLATURE + 0.1, 1.4), pale)
		box(holder, Vector3(BAY * 0.5, 1.0, 1.6), Vector3(x - s * 2.2, ENTABLATURE + 1.2, 1.4), pale)   # couronnement ruiné
		drape(holder, Vector3(x, COLUMN_HEIGHT + 0.5, 0.7), BAY - 2.0, 1.9, 1.8, cloth)
		_candelabra(holder, Vector3(x + s * (BAY * 0.5 + 1.6), 0.5, 1.0), true)
	_astrolabe(holder, Vector3(0, 14.0, 20.0))


func _astrolabe(holder: Node3D, at: Vector3) -> void:
	var instrument := node(holder, at)
	instrument.name = "Astrolabe"
	var tilts := [Vector3(52, -14, 12), Vector3(-34, 22, -20), Vector3(66, 20, 6)]
	var radii := [17.0, 13.2, 9.6]
	for i in 3:
		var orbit := node(instrument)
		orbit.rotation_degrees = tilts[i]
		var start := 0.5 + float(i) * 1.7
		arc(orbit, Vector3.ZERO, Vector2(radii[i], radii[i]), start, start + TAU - 0.42, Vector2(0.95, 1.25), 52, pale)
		arc(orbit, Vector3.ZERO, Vector2(radii[i] - 0.75, radii[i] - 0.75), start, start + TAU - 0.52, Vector2(0.2, 0.34), 46, shade)
		for k in 3:
			var a := start + 0.6 + k * 2.0
			cylinder(orbit, 0.55, 0.55, 1.1, Vector3(cos(a), sin(a), 0) * radii[i], bronze, 8)
	cylinder(instrument, 0.12, 0.12, 30.0, Vector3.ZERO, bronze, 6).rotation_degrees = Vector3(0, 0, 18)
	var crescent := node(instrument)
	crescent.rotation_degrees = Vector3(10, -12, -30)
	mesh(crescent, _moon_shard(), Vector3.ZERO, moon)
	# piles qui portent l'instrument
	for s: float in [-1.0, 1.0]:
		box(holder, Vector3(3.0, 16.0, 3.0), Vector3(at.x + s * 14.0, at.y - 13.0, at.z + 1.0), shade)
		frustum(holder, Vector2(3.6, 3.6), Vector2(1.6, 1.6), 2.0, Vector3(at.x + s * 14.0, at.y - 5.0, at.z + 1.0), pale)


func _moon_shard() -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var section := func(t: float) -> PackedVector3Array:
		var angle := lerpf(-1.26, 1.26, t)
		var taper := maxf(0.025, sin(PI * t))
		var outer := cos(angle) * 3.1 - 1.65
		var y := sin(angle) * 3.25
		var inner := outer - taper * (1.35 + 0.22 * sin(t * 52.0))
		return PackedVector3Array([Vector3(outer, y, 0), Vector3(inner, y, taper * 0.62),
			Vector3(inner - 0.28 * taper, y, 0), Vector3(inner, y, -taper * 0.57)])
	for i in 12:
		var a: PackedVector3Array = section.call(float(i) / 12.0)
		var b: PackedVector3Array = section.call(float(i + 1) / 12.0)
		for j in 4:
			var k := (j + 1) % 4
			for v: Vector3 in [a[j], a[k], b[j], a[k], b[k], b[j]]:
				st.add_vertex(v)
	st.generate_normals()
	return st.commit()


func _tower(parent: Node3D, at: Vector3) -> void:
	box(parent, Vector3(6.0, 18.0, 6.0), at + Vector3(0, 9.0, 0), pale)
	box(parent, Vector3(6.8, 0.6, 6.8), at + Vector3(0, 18.2, 0), pale)
	frustum(parent, Vector2(6.0, 6.0), Vector2(0.3, 0.3), 7.0, at + Vector3(0, 18.5, 0), shade)
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		box(parent, Vector3(0.8, 2.4, 0.8), at + Vector3(c.x * 2.9, 19.6, c.y * 2.9), pale)
		frustum(parent, Vector2(1.0, 1.0), Vector2(0.06, 0.06), 1.8, at + Vector3(c.x * 2.9, 20.8, c.y * 2.9), pale)


## Ruines flottantes et flèches au loin : silhouettes sombres que le brouillard fond dans le ciel.
func _horizon(root: Node3D) -> void:
	var holder := node(root)
	holder.name = "Horizon"
	for i in 22:
		var angle := TAU * i / 22.0 + deco.range_f(-0.1, 0.1)
		var distance := deco.range_f(58.0, 95.0)
		var height := deco.range_f(8.0, 26.0)
		var at := Vector3(cos(angle), 0, sin(angle)) * distance + Vector3.UP * deco.range_f(-6.0, 9.0)
		box(holder, Vector3(deco.range_f(3.0, 7.0), height, deco.range_f(3.0, 6.0)), at + Vector3.UP * height * 0.5, far)
		frustum(holder, Vector2(2.4, 2.4), Vector2(0.1, 0.1), deco.range_f(4.0, 9.0), at + Vector3.UP * height, far)
		if i % 3 == 0:
			frustum(holder, Vector2(0.4, 0.4), Vector2(deco.range_f(4.0, 8.0), deco.range_f(3.0, 6.0)), 3.5, at + Vector3.DOWN * 3.4, far)


# --- Obstacles --------------------------------------------------------------------------------------------------

func build_obstacle(root: Node3D, obstacle: Dictionary, center: Vector3, size: Vector3) -> void:
	var turned := size.z > size.x
	var holder := node(root, center, PI * 0.5 if turned else 0.0)
	var length := maxf(size.x, size.z)
	var depth := minf(size.x, size.z)
	var h := size.y
	match str(obstacle["kind"]):
		"socle":
			box(holder, Vector3(length + 0.25, 0.2, depth + 0.25), Vector3(0, 0.1, 0), shade)
			box(holder, Vector3(length - 0.2, h - 0.38, depth - 0.2), Vector3(0, 0.2 + (h - 0.38) * 0.5, 0), pale)
			box(holder, Vector3(length + 0.1, 0.18, depth + 0.1), Vector3(0, h - 0.09, 0), pale)
			var count := int((length - 0.6) / 0.8)
			for k in count:
				var x := -(count - 1) * 0.4 + k * 0.8
				for s: float in [-1.0, 1.0]:
					box(holder, Vector3(0.46, (h - 0.38) * 0.72, 0.04), Vector3(x, 0.2 + (h - 0.38) * 0.5, s * ((depth - 0.2) * 0.5 + 0.005)), dark)
			if deco.chance(0.6):
				var end := -1.0 if deco.chance(0.5) else 1.0
				var x := end * length * 0.24
				box(holder, Vector3(1.7, 0.035, depth + 0.16), Vector3(x, h + 0.018, 0), cloth)
				for s: float in [-1.0, 1.0]:
					box(holder, Vector3(1.7, h * 0.7, 0.035), Vector3(x, h - h * 0.35, s * (depth * 0.5 + 0.075)), cloth)
		"estrade":
			var r := depth * 0.5
			cylinder(holder, r, r + 0.12, 0.26, Vector3(0, 0.13, 0), shade, 16)
			cylinder(holder, r - 0.32, r - 0.32, h - 0.26, Vector3(0, 0.26 + (h - 0.26) * 0.5, 0), pale, 16)
			cylinder(holder, r - 0.75, r - 0.75, 0.02, Vector3(0, h + 0.01, 0), bronze, 16)
			cylinder(holder, r - 0.92, r - 0.92, 0.02, Vector3(0, h + 0.022, 0), shade, 16)
		"pilier":
			box(holder, Vector3(depth + 0.1, 0.5, depth + 0.1), Vector3(0, 0.25, 0), pale)
			cylinder(holder, depth * 0.34, depth * 0.4, h - 1.1, Vector3(0, 0.5 + (h - 1.1) * 0.5, 0), pale, 10)
			box(holder, Vector3(depth - 0.05, 0.3, depth - 0.05), Vector3(0, h - 0.45, 0), pale)
			box(holder, Vector3(depth + 0.15, 0.3, depth + 0.15), Vector3(0, h - 0.15, 0), pale)
		"muret":
			box(holder, Vector3(length, 0.25, depth + 0.1), Vector3(0, 0.125, 0), shade)
			box(holder, Vector3(length, 0.22, depth + 0.15), Vector3(0, h - 0.11, 0), pale)
			var count := int(length / 0.55)
			for k in count:
				cylinder(holder, 0.1, 0.15, h - 0.47, Vector3(-length * 0.5 + 0.3 + k * ((length - 0.6) / maxf(count - 1, 1)), 0.25 + (h - 0.47) * 0.5, 0), pale, 6)
			for s: float in [-1.0, 1.0]:
				box(holder, Vector3(0.5, h + 0.15, depth + 0.2), Vector3(s * (length * 0.5 - 0.25), (h + 0.15) * 0.5, 0), pale)
		_:
			box(holder, Vector3(depth, 0.3, depth), Vector3(0, 0.15, 0), shade)
			box(holder, Vector3(depth - 0.4, h - 1.0, depth - 0.4), Vector3(0, 0.3 + (h - 1.0) * 0.5, 0), pale)
			box(holder, Vector3(depth - 0.1, 0.2, depth - 0.1), Vector3(0, h - 0.6, 0), pale)
			cylinder(holder, 0.6, 0.3, 0.45, Vector3(0, h - 0.275, 0), bronze, 10)
			cylinder(holder, 0.5, 0.5, 0.05, Vector3(0, h - 0.03, 0), ember, 10)


func wall_materials() -> Array[Material]:
	return [shade, pale]


func build_wall_ornament(root: Node3D, center: Vector3, size: Vector3) -> void:
	frustum(root, Vector2(1.8, 1.8), Vector2(0.4, 0.4), 5.0, center + Vector3(0, size.y, 0), pale)
	box(root, Vector3(2.4, 0.5, 2.4), center + Vector3(0, size.y + 0.25, 0), pale)

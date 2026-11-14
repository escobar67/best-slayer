extends "res://src/levels/arena/arena_theme.gd"
## Terminus de Demain (planche `design/art/concepts/env_terminus_de_demain_v1.png`) : dalle de béton sombre sous des
## viaducs brutalistes à bandeaux lumineux, garde-corps d'acier, eau brumeuse, ruines gothiques noyées, tours au
## loin, deux rames de monorail qui convergent vers une déchirure de Faille, lune dans un ciel de nuit.
## Les bandeaux jaune-vert restent sur le pourtour ; au centre, les repères lumineux sont blanc froid pour ne pas
## se confondre avec les tirs (vert acide réservé, bible artistique).

var concrete: ShaderMaterial
var concrete_dark: ShaderMaterial
var ruin: ShaderMaterial
var steel: StandardMaterial3D
var strip: StandardMaterial3D
var lamp: StandardMaterial3D
var window: StandardMaterial3D
var rift: StandardMaterial3D
var water: StandardMaterial3D
var far: StandardMaterial3D


func setup(arena_layout: ArenaLayout) -> void:
	super.setup(arena_layout)
	concrete = stone(Color(0.21, 0.22, 0.24), Color(0.27, 0.28, 0.30), Color(0.12, 0.125, 0.135), Vector2(3.2, 1.6), 0.0)
	concrete_dark = stone(Color(0.13, 0.135, 0.15), Color(0.165, 0.17, 0.19), Color(0.08, 0.08, 0.09), Vector2(3.2, 1.6), 0.0)
	ruin = stone(Color(0.19, 0.21, 0.20), Color(0.27, 0.29, 0.27), Color(0.08, 0.09, 0.09), Vector2(1.1, 0.55), 0.7)
	steel = flat(Color(0.16, 0.17, 0.19), 0.5, 0.7)
	strip = glow(Color(0.80, 0.90, 0.42), 2.0)
	lamp = glow(Color(0.85, 0.93, 1.0), 1.8)
	window = glow(Color(1.0, 0.78, 0.45), 1.5)
	rift = glow(Color(0.62, 0.33, 0.95), 3.5)
	water = flat(Color(0.035, 0.05, 0.075), 0.12, 0.4)
	far = flat(Color(0.06, 0.075, 0.115), 1.0)


func apply_environment(env: Environment, sun: DirectionalLight3D) -> void:
	env.sky = sky({"zenith": Color(0.035, 0.045, 0.09), "horizon": Color(0.17, 0.20, 0.28), "ground": Color(0.04, 0.05, 0.07),
		"cloud_color": Color(0.20, 0.23, 0.31), "cloud_amount": 0.6, "star_amount": 0.6, "rift_strength": 0.3,
		"rift_azimuth": -0.2, "moon_size": 0.05, "moon_direction": Vector3(-0.42, 0.5, -0.76)})
	env.ambient_light_color = Color(0.48, 0.52, 0.62)
	env.ambient_light_energy = 0.9
	env.fog_light_color = Color(0.15, 0.18, 0.25)
	env.fog_density = 0.005
	env.tonemap_exposure = 1.05
	if sun:
		sun.light_color = Color(0.82, 0.87, 1.0)
		sun.light_energy = 1.15


func floor_material() -> Material:
	return floor_shader({"stone_a": Color(0.13, 0.135, 0.148), "stone_b": Color(0.16, 0.165, 0.18), "grout": Color(0.055, 0.06, 0.07),
		"moss": Color(0.06, 0.065, 0.075), "grate": Color(0.09, 0.095, 0.105), "tile_size": 4.0, "tile_ratio": Vector2(1.5, 1.0),
		"grate_chance": 0.012, "grate_clear_half": 14.0, "base_roughness": 0.86, "roughness_spread": 0.16,
		"edge_half": HALF, "edge_width": 7.0, "edge_dark": 0.72})


func build_perimeter(root: Node3D) -> void:
	var open_side := deco.int_range(0, 3)
	for side in 4:
		var holder := side_holder(root, side)
		if side == open_side:
			_open_side(holder)
		else:
			_viaduct(holder)
	var corners := node(root)
	corners.name = "Pylones"
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		var at := Vector3(c.x * (HALF + 3.0), 0.0, c.y * (HALF + 3.0))
		frustum(corners, Vector2(6.4, 6.4), Vector2(4.4, 4.4), 24.0, at, concrete)
		box(corners, Vector3(5.2, 1.0, 5.2), at + Vector3(0, 24.5, 0), concrete_dark)
		for s: float in [-1.0, 1.0]:
			box(corners, Vector3(0.14, 9.0, 0.14), at + Vector3(-c.x * 3.0, 7.0, s * 1.4 * c.y), lamp)
	var sea := node(root)
	sea.name = "Eau"
	box(sea, Vector3(420.0, 0.2, 420.0), Vector3(0, -2.4, 0), water)
	_skyline(root)


func _viaduct(holder: Node3D) -> void:
	var length := HALF * 2.0
	box(holder, Vector3(length, 0.3, 1.0), Vector3(0, 0.15, 0.5), concrete_dark)
	railing(holder, Vector3(0, 0.3, 0.35), length, 1.0, 2.0, steel)
	for i in 5:
		var x := -HALF + i * BAY * 2.0
		frustum(holder, Vector2(3.6, 4.6), Vector2(2.5, 3.8), 17.0, Vector3(x, 0, 3.2), concrete)
		frustum(holder, Vector2(1.5, 2.0), Vector2(0.9, 0.6), 7.0, Vector3(x, 0, 1.3), concrete_dark)   # contrefort
		box(holder, Vector3(0.12, 4.6, 0.08), Vector3(x, 5.2, 0.92), lamp)
		box(holder, Vector3(1.4, 0.1, 0.35), Vector3(x, 8.82, 1.4), lamp)
		if i % 2 == 1:
			light(holder, Vector3(x, 7.6, 0.2), Color(0.82, 0.90, 1.0), 2.0, 13.0)
	box(holder, Vector3(length + 7.0, 2.6, 5.4), Vector3(0, 10.2, 3.2), concrete)                # tablier bas
	box(holder, Vector3(length + 7.0, 0.5, 5.9), Vector3(0, 11.7, 3.2), concrete_dark)
	box(holder, Vector3(length + 7.0, 1.6, 3.8), Vector3(0, 15.0, 3.9), concrete_dark)           # tablier haut
	for i in 4:
		var x := -HALF + BAY * 2.0 * (i + 0.5)
		for dx: float in [-3.4, 3.4]:
			box(holder, Vector3(4.6, 0.38, 0.1), Vector3(x + dx, 10.5, 0.46), strip)
		box(holder, Vector3(8.0, 0.2, 0.1), Vector3(x, 15.0, 1.96), strip)
		box(holder, Vector3(0.5, 3.2, 0.5), Vector3(x, 13.3, 3.4), concrete)                     # potelets entre tabliers
	# soubassement sombre sous le tablier : les travées restent ouvertes sur la brume
	box(holder, Vector3(length + 7.0, 1.2, 6.5), Vector3(0, -0.6, 3.6), concrete_dark)


func _open_side(holder: Node3D) -> void:
	var length := HALF * 2.0
	box(holder, Vector3(length + 6.0, 0.3, 1.0), Vector3(0, 0.15, 0.5), concrete_dark)
	railing(holder, Vector3(0, 0.3, 0.35), length + 6.0, 1.0, 2.0, steel)
	box(holder, Vector3(length + 6.0, 1.6, 2.4), Vector3(0, -0.8, 1.2), concrete_dark)
	# ruines gothiques noyées, escalier qui descend vers l'eau
	for s: float in [-1.0, 1.0]:
		var x := s * 13.0
		for k in 3:
			var cx := x + (k - 1) * 5.2
			for dx: float in [-2.1, 2.1]:
				box(holder, Vector3(1.1, 9.0 - k * 1.3 * s, 1.4), Vector3(cx + dx, 2.0 - k * 0.65 * s, 17.0), ruin)
			ogive(holder, 4.2, 0.7, 1.4, Vector3(cx, 6.0 - k * 1.2 * s, 17.0), ruin)
		box(holder, Vector3(15.0, 1.4, 1.6), Vector3(x, 9.6, 17.0), ruin)
	for k in 9:
		box(holder, Vector3(9.0 - k * 0.3, 0.45, 1.0), Vector3(0, 1.4 - k * 0.42, 12.0 + k * 1.0), ruin)
	# viaduc lointain
	var bridge := node(holder, Vector3(0, 0, 52.0))
	box(bridge, Vector3(150.0, 1.6, 3.0), Vector3(0, 13.0, 0), far)
	for i in 13:
		var x := -72.0 + i * 12.0
		box(bridge, Vector3(2.4, 15.0, 3.0), Vector3(x, 5.0, 0), far)
		if i < 12:
			arc(bridge, Vector3(x + 6.0, 7.5, 0), Vector2(4.8, 4.6), 0.0, PI, Vector2(1.2, 3.0), 10, far)
	_monorail(holder)


func _monorail(holder: Node3D) -> void:
	var tear := node(holder, Vector3(2.0, 27.0, 44.0))
	tear.name = "Dechirure"
	box(tear, Vector3(0.3, 17.0, 0.3), Vector3.ZERO, rift)
	for k in 3:
		var arm := box(tear, Vector3(0.16, 7.0 - k * 1.6, 0.16), Vector3(0, 1.5 - k * 2.4, 0), rift)
		arm.rotation.z = 1.0 + k * 0.5
	for s: float in [-1.0, 1.0]:
		var train := node(holder, Vector3(2.0 + s * 21.0, 24.5 + (2.2 if s > 0 else -1.4), 44.0))
		train.rotation.z = s * 0.11
		box(train, Vector3(46.0, 0.5, 1.2), Vector3(-s * 1.0, -1.25, 0), far)                  # poutre de voie
		for car in 3:
			var x := (car - 1) * 11.4
			box(train, Vector3(10.6, 2.0, 2.2), Vector3(x, 0, 0), steel)
			box(train, Vector3(9.4, 0.5, 2.26), Vector3(x, 0.25, 0), window)
		var nose := frustum(train, Vector2(2.0, 2.2), Vector2(0.5, 1.0), 4.5, Vector3(-s * 16.7, 0, 0), steel)
		nose.rotation.z = s * PI * 0.5


func _skyline(root: Node3D) -> void:
	var holder := node(root)
	holder.name = "Horizon"
	for i in 30:
		var angle := TAU * i / 30.0 + deco.range_f(-0.08, 0.08)
		var distance := deco.range_f(70.0, 130.0)
		var height := deco.range_f(18.0, 62.0)
		var width := deco.range_f(4.0, 9.0)
		var at := Vector3(cos(angle), 0, sin(angle)) * distance
		box(holder, Vector3(width, height, width), at + Vector3.UP * (height * 0.5 - 3.0), far)
		box(holder, Vector3(width * 0.45, height * 0.25, width * 0.45), at + Vector3.UP * (height * 1.1 - 3.0), far)
		if i % 2 == 0:
			var facing := node(holder, at + Vector3.UP * (height * deco.range_f(0.45, 0.8)), atan2(-at.x, -at.z))
			box(facing, Vector3(width * 0.6, 0.35, 0.1), Vector3(0, 0, width * 0.52), window if i % 4 == 0 else strip)


# --- Obstacles --------------------------------------------------------------------------------------------------

func build_obstacle(root: Node3D, obstacle: Dictionary, center: Vector3, size: Vector3) -> void:
	var turned := size.z > size.x
	var holder := node(root, center, PI * 0.5 if turned else 0.0)
	var length := maxf(size.x, size.z)
	var depth := minf(size.x, size.z)
	var h := size.y
	match str(obstacle["kind"]):
		"socle":
			box(holder, Vector3(length + 0.2, 0.12, depth + 0.2), Vector3(0, 0.06, 0), concrete_dark)
			frustum(holder, Vector2(length, depth), Vector2(length - 1.1, depth - 0.55), h - 0.12, Vector3(0, 0.12, 0), concrete)
			for s: float in [-1.0, 1.0]:
				box(holder, Vector3(length * 0.55, 0.06, 0.05), Vector3(0, 0.16, s * (depth * 0.5 + 0.12)), lamp)
		"estrade":
			var r := depth * 0.5
			cylinder(holder, r, r + 0.1, 0.2, Vector3(0, 0.1, 0), concrete_dark, 20)
			cylinder(holder, r - 0.2, r - 0.2, 0.07, Vector3(0, 0.235, 0), lamp, 20)
			cylinder(holder, r - 0.12, r - 0.3, h - 0.27, Vector3(0, 0.27 + (h - 0.27) * 0.5, 0), concrete, 20)
		"pilier":
			frustum(holder, Vector2(depth, depth), Vector2(depth * 0.72, depth * 0.72), h, Vector3.ZERO, concrete)
			box(holder, Vector3(depth + 0.25, 0.3, depth + 0.25), Vector3(0, 0.15, 0), concrete_dark)
			for s: float in [-1.0, 1.0]:
				box(holder, Vector3(0.1, h * 0.45, 0.06), Vector3(0, h * 0.5, s * depth * 0.44), lamp)
		"muret":
			frustum(holder, Vector2(length, depth), Vector2(length - 0.15, depth * 0.38), h, Vector3.ZERO, concrete)
			box(holder, Vector3(length - 0.6, 0.05, 0.05), Vector3(0, h + 0.03, 0), lamp)
		_:
			box(holder, Vector3(depth, h * 0.9, depth), Vector3(0, h * 0.45, 0), steel)
			box(holder, Vector3(depth + 0.12, 0.14, depth + 0.12), Vector3(0, 0.07, 0), concrete_dark)
			box(holder, Vector3(depth + 0.12, 0.14, depth + 0.12), Vector3(0, h * 0.9, 0), concrete_dark)
			for cx: float in [-1.0, 1.0]:
				for cz: float in [-1.0, 1.0]:
					box(holder, Vector3(0.14, h * 0.9, 0.14), Vector3(cx * depth * 0.5, h * 0.45, cz * depth * 0.5), concrete_dark)
			box(holder, Vector3(depth * 0.5, 0.07, 0.05), Vector3(0, h * 0.62, depth * 0.5 + 0.03), lamp)
			box(holder, Vector3(depth * 0.5, 0.07, 0.05), Vector3(0, h * 0.62, -depth * 0.5 - 0.03), lamp)


func wall_materials() -> Array[Material]:
	return [concrete, concrete_dark]


func build_wall_ornament(root: Node3D, center: Vector3, size: Vector3) -> void:
	frustum(root, Vector2(2.2, 2.2), Vector2(1.2, 1.2), 3.0, center + Vector3(0, size.y, 0), concrete)
	box(root, Vector3(0.16, 7.0, 0.16), center + Vector3(0, size.y + 6.5, 0), steel)
	box(root, Vector3(0.3, 0.3, 0.3), center + Vector3(0, size.y + 10.1, 0), lamp)

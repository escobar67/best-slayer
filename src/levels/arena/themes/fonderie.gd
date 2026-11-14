extends "res://src/levels/arena/arena_theme.gd"
## La Fonderie (moodboard « Arène industrielle », `moodboard/arene-industrielle.png`) : cour de dalles gris-bleu et
## grilles, arcades gothiques renforcées de treillis rouillés, presses, citernes, néons froids et vapeur
## (pourtour : ArenaSet), ciel couvert. Obstacles de pierre cerclée de rouille et de fonte.

const ArenaSet := preload("res://src/levels/arena/arena_set.gd")

var block: ShaderMaterial
var curb: ShaderMaterial
var rust: StandardMaterial3D
var iron: StandardMaterial3D
var grate: StandardMaterial3D
var neon: StandardMaterial3D


func setup(arena_layout: ArenaLayout) -> void:
	super.setup(arena_layout)
	block = stone(Color(0.23, 0.24, 0.265), Color(0.30, 0.31, 0.335), Color(0.09, 0.095, 0.105), Vector2(1.1, 0.45), 0.25)
	curb = stone(Color(0.15, 0.16, 0.18), Color(0.19, 0.20, 0.22), Color(0.07, 0.075, 0.085), Vector2(1.1, 0.45), 0.2)
	rust = flat(Color(0.36, 0.20, 0.13), 0.7, 0.55)
	iron = flat(Color(0.19, 0.20, 0.22), 0.55, 0.6)
	grate = flat(Color(0.05, 0.05, 0.055), 0.6, 0.5)
	neon = glow(Color(0.82, 0.94, 1.0), 2.6)


func apply_environment(env: Environment, sun: DirectionalLight3D) -> void:
	env.sky = sky({"zenith": Color(0.20, 0.23, 0.28), "horizon": Color(0.42, 0.45, 0.50), "ground": Color(0.10, 0.11, 0.12),
		"cloud_color": Color(0.50, 0.53, 0.58), "cloud_amount": 0.85})
	env.ambient_light_color = Color(0.58, 0.63, 0.72)
	env.ambient_light_energy = 0.5
	env.fog_light_color = Color(0.33, 0.36, 0.41)
	env.fog_density = 0.008
	if sun:
		sun.light_color = Color(0.82, 0.87, 0.95)
		sun.light_energy = 0.8


func floor_material() -> Material:
	return floor_shader({"grate_clear_half": 6.0, "edge_half": HALF, "edge_width": 7.0, "edge_dark": 0.78})


func build_perimeter(root: Node3D) -> void:
	ArenaSet.new().build(root)


func build_obstacle(root: Node3D, obstacle: Dictionary, center: Vector3, size: Vector3) -> void:
	var turned := size.z > size.x
	var holder := node(root, center, PI * 0.5 if turned else 0.0)
	var length := maxf(size.x, size.z)
	var depth := minf(size.x, size.z)
	var h := size.y
	match str(obstacle["kind"]):
		"socle":
			box(holder, Vector3(length + 0.3, 0.18, depth + 0.3), Vector3(0, 0.09, 0), curb)
			box(holder, Vector3(length, h - 0.18, depth), Vector3(0, 0.18 + (h - 0.18) * 0.5, 0), block)
			box(holder, Vector3(length - 1.4, 0.03, depth - 0.6), Vector3(0, h + 0.012, 0), grate)
			for cx: float in [-1.0, 1.0]:
				for cz: float in [-1.0, 1.0]:
					box(holder, Vector3(0.6, h + 0.04, 0.16), Vector3(cx * (length * 0.5 - 0.3), (h + 0.04) * 0.5, cz * (depth * 0.5)), rust)
					box(holder, Vector3(0.16, h + 0.04, 0.6), Vector3(cx * (length * 0.5), (h + 0.04) * 0.5, cz * (depth * 0.5 - 0.3)), rust)
		"estrade":
			var r := depth * 0.5
			cylinder(holder, r + 0.3, r + 0.36, 0.18, Vector3(0, 0.09, 0), curb, 8)
			cylinder(holder, r, r, h - 0.1, Vector3(0, 0.1 + (h - 0.1) * 0.5, 0), block, 8)
			for k in 8:
				var a := TAU * (k + 0.5) / 8.0
				var b := box(holder, Vector3(0.6, h + 0.05, 0.2), Vector3(sin(a), 0, cos(a)) * (r * 0.925) + Vector3(0, (h + 0.05) * 0.5, 0), rust)
				b.rotation.y = a
		"pilier":
			box(holder, Vector3(depth + 0.2, 0.7, depth + 0.2), Vector3(0, 0.35, 0), block)
			cylinder(holder, depth * 0.3, depth * 0.3, h - 1.1, Vector3(0, 0.7 + (h - 1.1) * 0.5, 0), iron, 10)
			for k in 4:
				cylinder(holder, depth * 0.36, depth * 0.36, 0.16, Vector3(0, 1.3 + k * (h - 2.2) / 3.0, 0), rust, 10)
			box(holder, Vector3(depth + 0.1, 0.4, depth + 0.1), Vector3(0, h - 0.2, 0), iron)
			box(holder, Vector3(0.9, 0.07, 0.07), Vector3(0, h - 0.5, depth * 0.5 + 0.1), neon)
		"muret":
			box(holder, Vector3(length, 0.5, depth), Vector3(0, 0.25, 0), block)
			railing(holder, Vector3(0, 0.5, 0), length - 0.3, h - 0.5, 1.2, rust, 0.07)
			var pipe := cylinder(holder, 0.16, 0.16, length - 0.2, Vector3(0, 0.72, depth * 0.5 - 0.1), rust, 8)
			pipe.rotation.z = PI * 0.5
		_:
			box(holder, Vector3(depth + 0.1, 0.25, depth + 0.1), Vector3(0, 0.125, 0), curb)
			box(holder, Vector3(depth - 0.1, h - 0.65, depth - 0.1), Vector3(0, 0.25 + (h - 0.65) * 0.5, 0), iron)
			for y: float in [0.6, h - 0.7]:
				box(holder, Vector3(depth, 0.14, depth), Vector3(0, y, 0), rust)
			cylinder(holder, depth * 0.28, depth * 0.34, 0.4, Vector3(0, h - 0.2, 0), rust, 10)


func wall_materials() -> Array[Material]:
	return [block, curb]


func build_wall_ornament(root: Node3D, center: Vector3, size: Vector3) -> void:
	cylinder(root, 1.3, 1.3, 3.2, center + Vector3(0, size.y + 1.6, 0), iron, 12)
	cylinder(root, 1.38, 1.38, 0.18, center + Vector3(0, size.y + 0.6, 0), rust, 12)
	cylinder(root, 1.38, 1.38, 0.18, center + Vector3(0, size.y + 2.6, 0), rust, 12)
	cylinder(root, 0.9, 1.3, 0.5, center + Vector3(0, size.y + 3.45, 0), rust, 12)

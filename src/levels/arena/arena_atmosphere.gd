extends RefCounted
## Particules d'ambiance d'une arène (fil « graphismes AAA », 2026-12-14) : cendres qui tombent, escarbilles qui montent
## des feux, poussière dans la lumière. Décrites dans les données (`lighting_peint* > atmosphere`, `look_* >
## atmosphere`) : liste de systèmes { node (nom du nœud), amount, lifetime, center [x,y,z], extents [x,y,z], size m, color "#RRGGBB",
## alpha, energy (≥ 1,5 = lueur), drift [x,y,z] m/s, turbulence (tourbillon, m/s²), from_lights "Brasero" (option : naissent aux
## lumières de ce nom) }. Cosmétique seulement : pas de collision, hasard visuel hors simulation.

const MOTE_SHADER := preload("res://assets/shaders/fx_mote.gdshader")
const ROOT_NAME := "AmbianceParticules"


## Reconstruit les particules de `systems` sous `arena` (supprime les précédentes). `enabled` faux : les retire seulement.
## Exemple : `ArenaAtmosphere.build(arena, cfg.get("atmosphere", []), true)`.
static func build(arena: Node3D, systems: Array, enabled: bool) -> Node3D:
	var old := arena.get_node_or_null(ROOT_NAME)
	if old != null:
		old.free()
	if not enabled or systems.is_empty():
		return null
	var root := Node3D.new()
	root.name = ROOT_NAME
	arena.add_child(root)
	for s: Variant in systems:
		if s is Dictionary:
			root.add_child(make_system(arena, s as Dictionary))
	return root


## Un système de particules d'après sa description (voir l'en-tête). Logique pure hors `from_lights`.
static func make_system(arena: Node3D, s: Dictionary) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.name = str(s.get("node", "Particules"))   # nom de nœud, pas un texte affiché (pas de traduction)
	ps.amount = int(s.get("amount", 60))
	ps.lifetime = float(s.get("lifetime", 8.0))
	ps.preprocess = ps.lifetime
	ps.local_coords = false
	var c: Array = s.get("center", [0.0, 3.0, 0.0])
	ps.position = Vector3(float(c[0]), float(c[1]), float(c[2]))
	var e: Array = s.get("extents", [20.0, 3.0, 20.0])
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	ps.emission_box_extents = Vector3(float(e[0]), float(e[1]), float(e[2]))
	var lights := str(s.get("from_lights", ""))
	if lights != "" and arena != null:
		var pts := PackedVector3Array()
		for n in arena.find_children(lights + "*", "Light3D", true, false):
			pts.append((n as Node3D).global_position)
		if not pts.is_empty():
			ps.position = Vector3.ZERO
			ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_POINTS
			ps.emission_points = pts
	var d: Array = s.get("drift", [0.0, 0.0, 0.0])
	var drift := Vector3(float(d[0]), float(d[1]), float(d[2]))
	ps.direction = drift.normalized() if drift.length() > 0.001 else Vector3.UP
	ps.spread = float(s.get("spread", 25.0))
	ps.initial_velocity_min = drift.length() * 0.6
	ps.initial_velocity_max = drift.length() * 1.4
	ps.gravity = Vector3.ZERO
	var turb := float(s.get("turbulence", 0.0))
	if turb > 0.0:
		# CPUParticles3D n'a pas de bruit de turbulence : tourbillon par accélération tangentielle de signe aléatoire
		ps.tangential_accel_min = -turb
		ps.tangential_accel_max = turb
	ps.scale_amount_min = 0.5
	ps.scale_amount_max = 1.3
	var col := Color(str(s.get("color", "#FFFFFF")))
	col.a = float(s.get("alpha", 0.6))
	var grad := Gradient.new()
	grad.set_color(0, Color(col, 0.0))
	grad.add_point(0.15, col)
	grad.add_point(0.75, col)
	grad.set_color(grad.get_point_count() - 1, Color(col, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	var size := float(s.get("size", 0.06))
	q.size = Vector2(size, size)
	var m := ShaderMaterial.new()
	m.shader = MOTE_SHADER
	m.set_shader_parameter("energy", float(s.get("energy", 1.0)))
	q.material = m
	ps.mesh = q
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return ps

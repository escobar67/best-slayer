extends Node3D
## Traînée du dash du Fantassin (bible §5 : énergie turquoise fissurée, armure rouillée).
## - Images rémanentes : la pose courante du modèle est figée (bake_mesh_from_current_skeleton_pose) et rendue en énergie.
## - Sillon au sol turquoise qui s'éteint.
## - Quelques étincelles de rouille/laiton arrachées au départ.
## Présentation seulement, aucun effet sur la simulation. Enfant du joueur ; travaille en coordonnées monde.

const GHOST_SHADER := preload("res://assets/shaders/hero_ghost.gdshader")
const ENERGY := Color(0.25, 0.95, 0.85)
const RUST := Color(1.0, 0.45, 0.15)

@export var ghost_every_ticks := 3
@export var ghost_life := 0.4
@export var streak_life := 0.45

var _player: Node3D
var _model: Node3D
var _energy := ENERGY
var _tick := 0
var _was_dashing := false
var _burst := 0
var _fx: Array = []   # [node, age, life, kind]


func _ready() -> void:
	_player = get_parent() as Node3D
	_model = _player.get_node_or_null("Body/Model") as Node3D
	top_level = true
	global_transform = Transform3D.IDENTITY
	if _player.has_signal("dashed"):
		_player.connect("dashed", _on_dashed)


func set_model(model: Node3D, energy: Color) -> void:
	_model = model
	_energy = energy


func _on_dashed(direction: Vector3) -> void:
	_tick = 0
	_spawn_ghost()
	_spawn_sparks(direction)


func _physics_process(_delta: float) -> void:
	var dashing: bool = _player.get("is_dashing") == true or int(_player.get("_strike_ticks_left")) > 0
	if dashing:
		_tick += 1
		if _tick % ghost_every_ticks == 0:
			_spawn_ghost()
		_spawn_streak_segment()
	_was_dashing = dashing


func _process(delta: float) -> void:
	for i in range(_fx.size() - 1, -1, -1):
		var e: Array = _fx[i]
		e[1] += delta
		var t: float = clampf(e[1] / e[2], 0.0, 1.0)
		var n: Node3D = e[0]
		match e[3]:
			"ghost":
				for mi: MeshInstance3D in n.get_children():
					(mi.material_override as ShaderMaterial).set_shader_parameter("alpha", (1.0 - t) * 0.7)
				n.scale = Vector3.ONE * (1.0 + t * 0.06)
			"streak":
				var m := (n as MeshInstance3D).material_override as StandardMaterial3D
				m.albedo_color.a = (1.0 - t) * 0.55
				n.scale.x = 1.0 - t * 0.7
			"spark":
				n.position += (n.get_meta("v") as Vector3) * delta
				n.set_meta("v", (n.get_meta("v") as Vector3) + Vector3.DOWN * 18.0 * delta)
				n.scale = Vector3.ONE * (1.0 - t)
		if t >= 1.0:
			n.queue_free()
			_fx.remove_at(i)


func _spawn_ghost() -> void:
	if _model == null:
		return
	var root := Node3D.new()
	add_child(root)
	for mi in _model.find_children("*", "MeshInstance3D", true, false):
		var src := mi as MeshInstance3D
		if not src.visible or src.mesh == null:
			continue
		var g := MeshInstance3D.new()
		var skel := src.get_node_or_null(src.skeleton) as Skeleton3D if src.skin != null else null
		var baked := src.mesh
		var baked_pose := false
		if skel != null and DisplayServer.get_name() != "headless":
			var posed_mesh := src.bake_mesh_from_current_skeleton_pose()
			if posed_mesh != null:
				baked = posed_mesh
				baked_pose = true
		g.mesh = baked
		var mat := ShaderMaterial.new()
		mat.shader = GHOST_SHADER
		mat.set_shader_parameter("energy", _energy)
		g.material_override = mat
		g.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(g)
		# Une pose figée est exprimée dans l'espace du squelette, pas dans celui du nœud du maillage
		g.global_transform = skel.global_transform if baked_pose else src.global_transform
	_fx.append([root, 0.0, ghost_life, "ghost"])


func _spawn_streak_segment() -> void:
	var seg := MeshInstance3D.new()
	var q := QuadMesh.new()
	q.size = Vector2(0.22, 1.1)
	q.orientation = PlaneMesh.FACE_Y
	seg.mesh = q
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	m.albedo_color = Color(_energy, 0.8)
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	seg.material_override = m
	seg.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(seg)
	var p := _player.global_position
	seg.global_position = Vector3(p.x, p.y + 0.06, p.z)
	var dir: Vector3 = _player.get("_dash_direction") if _player.get("_dash_direction") != null else Vector3.FORWARD
	seg.global_rotation.y = atan2(dir.x, dir.z)
	_fx.append([seg, 0.0, streak_life, "streak"])


func _spawn_sparks(direction: Vector3) -> void:
	# Cosmétique : variation pseudo-aléatoire par hachage, sans toucher aux flux seedés de la simulation (ADR-0007)
	_burst += 1
	for i in 7:
		var s := MeshInstance3D.new()
		var b := BoxMesh.new()
		b.size = Vector3(0.05, 0.05, 0.14)
		s.mesh = b
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.albedo_color = RUST if i % 3 else ENERGY
		s.material_override = m
		add_child(s)
		s.global_position = _player.global_position + Vector3(0, 0.3 + _h(i, 1) * 0.8, 0)
		var v := -direction * lerpf(2.0, 5.0, _h(i, 2)) + Vector3(lerpf(-2.0, 2.0, _h(i, 3)), lerpf(1.5, 4.0, _h(i, 4)), lerpf(-2.0, 2.0, _h(i, 5)))
		s.set_meta("v", v)
		_fx.append([s, 0.0, 0.35 + _h(i, 6) * 0.2, "spark"])


func _h(i: int, k: int) -> float:
	return fposmod(sin(float(_burst * 131 + i * 17 + k * 7)) * 43758.5453, 1.0)

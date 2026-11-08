extends Node3D
## Gemme d'expérience lâchée par un ennemi. Attirée vers le joueur quand il s'approche.

const Rng := preload("res://src/core/rng.gd")

var value := 1
var magnetized := false

var _player: Node3D
var _speed := 0.0
var _time := 0.0
var _mesh: MeshInstance3D


func _ready() -> void:
	add_to_group("xp_gem")
	_player = get_tree().get_first_node_in_group("player") as Node3D
	_time = Rng.cosmetic().randf() * TAU
	_mesh = MeshInstance3D.new()
	var gem := SphereMesh.new()
	gem.radial_segments = 4
	gem.rings = 2
	gem.radius = 0.16 + 0.03 * mini(value, 8)
	gem.height = gem.radius * 2.6
	_mesh.mesh = gem
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1.0, 0.45, 0.9) if value >= 5 else Color(0.3, 0.9, 1.0)
	_mesh.material_override = mat
	_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_mesh)


func _physics_process(delta: float) -> void:
	_time += delta
	_mesh.rotation.y += 3.0 * delta
	if not is_instance_valid(_player):
		return
	var target := _player.global_position + Vector3(0.0, 0.9, 0.0)
	if not magnetized and global_position.distance_to(target) < float(_player.call("get_pickup_radius")):
		magnetized = true
	if magnetized:
		_speed = minf(_speed + 45.0 * delta, 32.0)
		global_position = global_position.move_toward(target, _speed * delta)
		if global_position.distance_to(target) < 0.6:
			Audio.play("gem")
			_player.call("add_xp", value)
			queue_free()
	else:
		_mesh.position.y = sin(_time * 3.0) * 0.15

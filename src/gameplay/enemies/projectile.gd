extends Node3D
## Orbe tiré par un Cracheur. Un coup d'épée du joueur le RENVOIE (vitesse x1,8, dégâts x2).

var direction := Vector3.FORWARD
var speed := 11.0
var damage := 10.0
var lifetime := 4.0
var reflected := false
## Taille (rayon visuel) ; les zones de touche suivent
var size := 0.28
## Coups nécessaires pour renvoyer (orbe géant de la Mère-Crachat : 3)
var hits_to_reflect := 1
## Dégâts du renvoi (0 = dégâts × 2)
var reflect_damage := 0.0
var knockback_on_player := 5.0
var _hits := 0

var _player: Node3D
var _mat: StandardMaterial3D
var _light: OmniLight3D


func _ready() -> void:
	add_to_group("enemy_projectile")
	_player = get_tree().get_first_node_in_group("player") as Node3D
	var mesh_instance := MeshInstance3D.new()
	var sphere := SphereMesh.new()
	sphere.radius = size
	sphere.height = size * 2.0
	mesh_instance.mesh = sphere
	_mat = StandardMaterial3D.new()
	_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_mat.albedo_color = Color(0.45, 1.0, 0.35)
	mesh_instance.material_override = _mat
	mesh_instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mesh_instance)
	_light = OmniLight3D.new()
	_light.light_color = _mat.albedo_color
	_light.light_energy = 1.5
	_light.omni_range = 3.0 * maxf(size / 0.28, 1.0)
	add_child(_light)


func _physics_process(delta: float) -> void:
	lifetime -= delta
	if lifetime <= 0.0:
		queue_free()
		return
	var from := global_position
	var to := from + direction * speed * delta
	var query := PhysicsRayQueryParameters3D.create(from, to, 1)
	if not get_world_3d().direct_space_state.intersect_ray(query).is_empty():
		_pop()
		return
	global_position = to
	if reflected:
		_check_enemies()
	else:
		_check_player()


func _check_player() -> void:
	if not is_instance_valid(_player) or _player.call("is_invulnerable"):
		return  # un dash bien placé traverse l'orbe
	var center := _player.global_position + Vector3(0.0, 0.9, 0.0)
	if center.distance_to(global_position) < 0.62 + size:
		_player.call("take_hit", damage, global_position, knockback_on_player)
		_pop()


func _check_enemies() -> void:
	for node in get_tree().get_nodes_in_group("enemy"):
		var enemy := node as Node3D
		var center := enemy.global_position + Vector3(0.0, 0.8, 0.0)
		var reach := 0.82 + size + (2.0 if enemy.is_in_group("boss") else 0.0)
		if center.distance_to(global_position) < reach:
			enemy.call("take_hit", damage, global_position, 6.0)
			_pop()
			return


func reflect(new_direction: Vector3) -> void:
	if reflected:
		return
	_hits += 1
	if _hits < hits_to_reflect:
		# Pas encore : l'orbe tremble et ralentit un peu
		speed *= 0.85
		scale = Vector3.ONE * (1.0 + 0.15 * _hits)
		Audio.play("shield_block", global_position)
		return
	Audio.play("reflect", global_position)
	reflected = true
	remove_from_group("enemy_projectile")
	direction = new_direction.normalized()
	speed *= 1.8
	damage = reflect_damage if reflect_damage > 0.0 else damage * 2.0
	lifetime = 3.0
	_mat.albedo_color = Color(1.0, 0.85, 0.3)
	_light.light_color = _mat.albedo_color


func _pop() -> void:
	set_physics_process(false)
	remove_from_group("enemy_projectile")
	var tween := create_tween()
	tween.tween_property(self, "scale", Vector3.ONE * 1.8, 0.06)
	tween.tween_property(self, "scale", Vector3.ONE * 0.01, 0.1)
	tween.tween_callback(queue_free)

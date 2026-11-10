extends Node3D

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
## Orbe tiré par un Cracheur. Un coup d'épée du joueur le RENVOIE (vitesse x1,8, dégâts x2).

var direction := Vector3.FORWARD
var speed := 11.0
var damage := 10.0
var lifetime := 4.0
var reflected := false
## Type de dégâts (Cracheur : faille)
var damage_type := "faille"
## Renvoi (CA-07) : vitesse ×1,8 et dégâts ×2 sur les ennemis (valeurs du Cracheur dans enemies.json)
var reflect_speed_mult := 1.8
var reflect_damage_mult := 2.0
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
	# Zone de détection pour les coups du héros (calque 8, trouvée par les requêtes de forme)
	var hurtbox := Area3D.new()
	hurtbox.name = "Hurtbox"
	hurtbox.collision_layer = HitQuery.LAYER_PROJECTILE
	hurtbox.collision_mask = 0
	hurtbox.monitoring = false
	var hb_shape := CollisionShape3D.new()
	var hb_sphere := SphereShape3D.new()
	hb_sphere.radius = size + 0.25
	hb_shape.shape = hb_sphere
	hurtbox.add_child(hb_shape)
	add_child(hurtbox)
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
		_check_enemies(from, to)
	else:
		_check_player(from, to)


func _check_player(from: Vector3, to: Vector3) -> void:
	# Capsule balayée : un dash bien placé traverse l'orbe (Combat ignore le héros invulnérable)
	for hero in HitQuery.sweep(get_world_3d(), from, to, size + 0.1, HitQuery.LAYER_HERO):
		if Combat.hit(hero, damage, global_position, knockback_on_player, {"team": "enemy", "tag": "projectile", "type": damage_type}) > 0:
			_pop()
			return


func _check_enemies(from: Vector3, to: Vector3) -> void:
	var stat := 1.0
	if is_instance_valid(_player) and _player.has_method("stat"):
		stat = float(_player.call("stat", "damage_mult"))
	for enemy in HitQuery.sweep(get_world_3d(), from, to, size + 0.2, HitQuery.LAYER_ENEMY):
		if Combat.hit(enemy, damage, global_position, 6.0, {"team": "hero", "tag": "reflect", "damage_stat": stat,
				"type": damage_type, "source": _player}) > 0:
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
	speed *= reflect_speed_mult
	damage = reflect_damage if reflect_damage > 0.0 else damage * reflect_damage_mult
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

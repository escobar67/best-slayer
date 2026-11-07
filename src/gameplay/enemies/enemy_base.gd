extends CharacterBody3D
## Base commune à tous les ennemis : vie, dégâts reçus, recul, flash, barre de vie, mort.
## Chaque type d'ennemi hérite de ce script et remplit seulement _setup() et _think().

const Fx := preload("res://src/core/fx.gd")
const XpGemScript := preload("res://src/gameplay/progression/xp_gem.gd")

signal died(enemy: Node3D)

@export var max_health := 30.0
@export var move_speed := 4.0
@export var turn_speed := 10.0
@export var damage := 15.0
@export var xp_value := 1

## Réglés par le gestionnaire de vagues AVANT l'apparition
var health_multiplier := 1.0
var is_elite := false

@onready var body: Node3D = $Body
@onready var mesh: MeshInstance3D = $Body/Mesh
@onready var health_bar: Node3D = $HealthBar3D

var gravity: float = ProjectSettings.get_setting("physics/3d/default_gravity")
var health := 0.0
var is_dead := false

var _visual_scale := 1.0
var _knockback := Vector3.ZERO
var _knockback_resist := 1.0
var _mat: StandardMaterial3D
var _base_color := Color.WHITE
var _player: Node3D


func _ready() -> void:
	add_to_group("enemy")
	# Matériau propre à cet ennemi, pour qu'il clignote seul
	_mat = (mesh.get_surface_override_material(0) as StandardMaterial3D).duplicate()
	mesh.set_surface_override_material(0, _mat)
	_base_color = _mat.albedo_color
	if is_elite:
		_make_elite()
	max_health *= health_multiplier
	health = max_health
	_player = get_tree().get_first_node_in_group("player") as Node3D
	_setup()
	# Apparition : petit "pop"
	body.scale = Vector3.ONE * 0.1 * _visual_scale
	create_tween().tween_property(body, "scale", Vector3.ONE * _visual_scale, 0.3) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


func _make_elite() -> void:
	_visual_scale = 1.6
	health_multiplier *= 5.0
	damage *= 1.5
	xp_value *= 8
	_knockback_resist = 0.3
	_base_color = _base_color.lerp(Color(0.75, 0.12, 0.1), 0.55)
	_mat.albedo_color = _base_color
	var shape_node := $CollisionShape3D as CollisionShape3D
	var capsule := (shape_node.shape as CapsuleShape3D).duplicate() as CapsuleShape3D
	capsule.radius *= _visual_scale
	capsule.height *= _visual_scale
	shape_node.shape = capsule
	shape_node.position.y *= _visual_scale
	health_bar.position.y *= _visual_scale
	health_bar.scale = Vector3.ONE * 1.6


func _physics_process(delta: float) -> void:
	if is_dead:
		return
	if not is_on_floor():
		velocity.y -= gravity * 2.0 * delta
	_knockback = _knockback.move_toward(Vector3.ZERO, 30.0 * delta)
	var desired := _think(delta)
	velocity.x = desired.x + _knockback.x
	velocity.z = desired.z + _knockback.z
	move_and_slide()


# --- À remplir par chaque type d'ennemi ---------------------------------------

func _setup() -> void:
	pass


## Renvoie la vitesse horizontale voulue pour cette frame
func _think(_delta: float) -> Vector3:
	return Vector3.ZERO


func _on_hit(_knockback_force: float) -> void:
	pass


# --- Outils communs ------------------------------------------------------------

func player_offset() -> Vector3:
	if not is_instance_valid(_player):
		return Vector3.ZERO
	var to := _player.global_position - global_position
	to.y = 0.0
	return to


func face(dir: Vector3, delta: float) -> void:
	if dir.length() < 0.1:
		return
	var target_yaw := atan2(-dir.x, -dir.z)
	body.rotation.y = lerp_angle(body.rotation.y, target_yaw, 1.0 - exp(-turn_speed * delta))


func hit_player(amount: float, knockback: float) -> void:
	if is_instance_valid(_player):
		_player.call("take_hit", amount, global_position, knockback)


func set_glow(amount: float) -> void:
	_mat.emission_energy_multiplier = amount


func take_hit(amount: float, from: Vector3, knockback: float, is_crit := false) -> void:
	if is_dead:
		return
	health -= amount
	Fx.damage_number(get_parent(), global_position + Vector3(0.0, 2.0 * _visual_scale + 0.4, 0.0), amount, is_crit)
	health_bar.call("set_ratio", health / max_health)
	var dir := global_position - from
	dir.y = 0.0
	_knockback = dir.normalized() * knockback * _knockback_resist
	_flash()
	if health <= 0.0:
		_die()
		return
	_on_hit(knockback)


func _flash() -> void:
	_mat.albedo_color = Color.WHITE
	create_tween().tween_property(_mat, "albedo_color", _base_color, 0.15)


func _die() -> void:
	is_dead = true
	remove_from_group("enemy")
	collision_layer = 0
	collision_mask = 0
	health_bar.visible = false
	died.emit(self)
	# Gemme d'expérience
	var gem := XpGemScript.new() as Node3D
	gem.set("value", xp_value)
	gem.position = Vector3(global_position.x, 0.6, global_position.z)
	get_parent().add_child(gem)
	if is_instance_valid(_player) and _player.has_method("on_enemy_killed"):
		_player.call("on_enemy_killed", self)
	var tween := create_tween()
	tween.tween_property(body, "scale", Vector3.ONE * 1.4 * _visual_scale, 0.08)
	tween.tween_property(body, "scale", Vector3.ONE * 0.01, 0.15)
	tween.tween_callback(queue_free)

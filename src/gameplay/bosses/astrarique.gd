extends "res://src/gameplay/bosses/boss_base.gd"
## L'Astrarique, rencontre optionnelle dans la Cour des Astres Morts.

var _warning: MeshInstance3D
var _impact_center := Vector3.ZERO

@onready var _left: Node3D = $Body/LeftShutter
@onready var _right: Node3D = $Body/RightShutter
@onready var _crown: Node3D = $Body/CrownShutter
@onready var _core: MeshInstance3D = $Body/Core


func is_invulnerable_now() -> bool:
	return state != State.RECOVER and state != State.STUNNED


func _on_windup_start(attack_id: String) -> void:
	_impact_center = _player.global_position if attack_id == "eclipse" and has_target() else global_position
	_impact_center.y = 0.05
	var radius := _impact_radius()
	var disc := CylinderMesh.new()
	disc.top_radius = radius
	disc.bottom_radius = radius
	disc.height = 0.025
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	material.albedo_color = Color(0.63, 0.23, 1.0, 0.26)
	_warning = MeshInstance3D.new()
	_warning.mesh = disc
	_warning.material_override = material
	_warning.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_warning)
	_warning.global_position = _impact_center


func _windup_visual(t: float, delta: float, to_player: Vector3) -> void:
	face(to_player, delta)
	_pose_shutters(0.48 * t)
	if is_instance_valid(_warning):
		var material := _warning.material_override as StandardMaterial3D
		material.albedo_color.a = lerpf(0.26, 0.68, t)


func _on_release(_attack_id: String) -> bool:
	_clear_warning()
	var radius := _impact_radius()
	for hero in HitQuery.disc(get_world_3d(), _impact_center, radius, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, boss_damage(float(_attack_cfg.get("damage", 24.0))), _impact_center, 7.0,
				enemy_opts({"type": "faille", "area": true, "tag": "astrarique_eclipse"}))
	Fx.ring(get_parent(), _impact_center, radius, Color(0.73, 0.39, 1.0, 0.95))
	_pose_shutters(1.0)
	Audio.play("boss_slam", _impact_center)
	return false


func _boss_tick(_delta: float) -> void:
	if state == State.RECOVER or state == State.STUNNED:
		_pose_shutters(1.0)
	elif state != State.WINDUP:
		_pose_shutters(0.0)


func _cleanup_effects() -> void:
	_clear_warning()
	_pose_shutters(0.0)


func _impact_radius() -> float:
	return float(_attack_cfg.get("radius_phase2" if phase >= 2 else "radius", 3.5))


func _clear_warning() -> void:
	if is_instance_valid(_warning):
		_warning.hide()
		_warning.queue_free()
	_warning = null


func _pose_shutters(open: float) -> void:
	_left.rotation.y = 1.05 * open
	_right.rotation.y = -1.05 * open
	_crown.rotation.x = -0.90 * open
	_core.visible = open > 0.52

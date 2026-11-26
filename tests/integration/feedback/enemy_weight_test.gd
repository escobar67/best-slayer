extends GdUnitTestSuite
## Intégration des attaques ennemies pesantes (2026-11-26) : un Faucheur réel se ramasse pendant sa préparation et
## fige son geste quand son coup touche le héros ; la position simulée et les durées de l'IA ne changent pas.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const Phase := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node
var player: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _faucheur() -> Node3D:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = player.global_position + Vector3(0, 0, -6.0)
	await get_tree().physics_frame
	e.set_physics_process(false)
	return e


func test_windup_pose_leans_back_and_crouches_the_model_only() -> void:
	var e := await _faucheur()
	var model := (e.get("body") as Node3D).get_node("Model") as Node3D
	e.set("ai_phase", Phase.WINDUP)
	e.set("phase_time", float(e.get("_windup")) * 0.95)
	for i in 30:
		await get_tree().process_frame
	assert_float(model.rotation.x).is_greater(0.05)    # buste en arrière (signe inverse de la bascule avant)
	assert_float(model.position.y).is_less(-0.03)       # se ramasse
	assert_float(e.global_position.y).is_equal_approx(player.global_position.y, 0.6)


func test_landing_a_hit_on_the_hero_freezes_the_attacker_clip() -> void:
	var e := await _faucheur()
	var model := (e.get("body") as Node3D).get_node("Model")
	var anim := model.get("player") as AnimationPlayer
	player.set("hub_mode", false)
	Combat.hit(player, 1.0, e.global_position, 0.0, e.call("enemy_opts"))
	assert_float(float(model.get("_hold_left"))).is_greater(0.0)
	model.call("_process", 0.02)   # pas fixe : une image de test sans écran dépasse les 70 ms de l'arrêt
	assert_float(anim.speed_scale).is_equal(0.0)
	model.call("_process", 0.2)
	assert_float(anim.speed_scale).is_greater(0.0)

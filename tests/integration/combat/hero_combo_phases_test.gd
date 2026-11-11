extends GdUnitTestSuite
## Story combat-et-degats/003 : le combo du héros joue préparation / active / récupération en ticks (CA-04)
## et balaie un arc de 140° sur 2,8 m, une seule touche par cible et par coup (CA-05).

const Rng := preload("res://src/core/rng.gd")
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")

var arena: Node
var player: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)  # le héros ne subit rien pendant le test


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


## Place un ennemi à `dist` m du héros, à `angle_deg` de la direction d'attaque (positif = à gauche).
func _spawn_at(angle_deg: float, dist: float) -> Node3D:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	var yaw: float = (player.get_node("CameraPivot") as Node3D).rotation.y
	var dir := Vector3.FORWARD.rotated(Vector3.UP, yaw).rotated(Vector3.UP, deg_to_rad(angle_deg))
	e.global_position = player.global_position + dir * dist
	e.set_physics_process(false)  # ennemi immobile : on ne teste que la zone de frappe
	await get_tree().physics_frame
	return e


func test_no_damage_during_windup_then_hit_in_active_phase() -> void:  # CA-04
	var e := await _spawn_at(0.0, 2.0)
	var before: float = e.get("health")
	player.call("_request_attack")
	var runner: RefCounted = player.get("_attack_runner")
	var phases := []
	var hit_tick := -1
	for i in 16:
		phases.append(runner.phase)
		await get_tree().physics_frame
		if hit_tick < 0 and float(e.get("health")) < before:
			hit_tick = i + 1
	assert_array(phases.slice(0, 3)).is_equal([AttackRunner.Phase.WINDUP, AttackRunner.Phase.WINDUP, AttackRunner.Phase.WINDUP])
	assert_int(phases.count(AttackRunner.Phase.ACTIVE)).is_equal(3)
	assert_int(phases.count(AttackRunner.Phase.RECOVERY)).is_equal(8)
	assert_int(hit_tick).is_between(4, 6)  # le centre de l'arc est balayé au 2e tick actif (tick 5)


func test_target_inside_arc_edge_is_hit_once() -> void:  # CA-05 : ±70°, une touche par coup
	var e := await _spawn_at(-60.0, 2.0)
	var before: float = e.get("health")
	player.call("_request_attack")
	for i in 16:
		await get_tree().physics_frame
	var lost := before - float(e.get("health"))
	assert_float(lost).is_greater(0.0)
	# Un seul coup de 10 de base (armure de l'ennemi possible) : jamais deux
	assert_float(lost).is_less_equal(10.0 * float(player.call("stat", "damage_mult")) * 2.0 + 0.01)
	assert_float(lost).is_less(20.0)


func test_target_outside_arc_is_not_hit() -> void:  # CA-05 : 80° > 70°
	var e := await _spawn_at(85.0, 2.0)
	var before: float = e.get("health")
	player.call("_request_attack")
	for i in 16:
		await get_tree().physics_frame
	assert_float(e.get("health")).is_equal(before)


func test_target_beyond_reach_is_not_hit() -> void:  # CA-05 : portée 2,8 m
	var e := await _spawn_at(0.0, 4.5)
	var before: float = e.get("health")
	player.call("_request_attack")
	for i in 16:
		await get_tree().physics_frame
	assert_float(e.get("health")).is_equal(before)


func test_click_during_recovery_chains_next_combo_hit() -> void:  # fenêtre de combo ouverte en récupération
	player.call("_request_attack")
	for i in 8:
		await get_tree().physics_frame
	assert_int(player.get("_combo_step")).is_equal(0)
	player.call("_request_attack")
	for i in 10:
		await get_tree().physics_frame
	assert_int(player.get("_combo_step")).is_equal(1)

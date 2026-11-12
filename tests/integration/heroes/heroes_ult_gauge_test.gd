extends GdUnitTestSuite
## Couvre : GDD Héros & compétences F2, R4, CA-05/CA-06 (jauge) — la jauge du héros branchée sur les événements de
## Combat (coups, kills, interruptions, dégâts subis). Story heros-et-competences-001.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node
var player: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	player.set("ult_charge", 0.0)


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _enemy(offset: Vector3) -> Node3D:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = player.global_position + offset
	await get_tree().physics_frame
	return e


func test_hero_hit_adds_half_point_and_ultimate_hit_adds_nothing() -> void:
	var e := await _enemy(Vector3(0, 0, -3))
	Combat.hit(e, 1.0, player.global_position, 0.0, {"team": "hero", "source": player, "tag": "combo"})
	assert_float(player.get("ult_charge")).is_equal(0.5)
	Combat.hit(e, 1.0, player.global_position, 0.0, {"team": "hero", "source": player, "tag": "blade_ult"})
	assert_float(player.get("ult_charge")).is_equal(0.5)


func test_hit_from_someone_else_adds_nothing() -> void:
	var e := await _enemy(Vector3(0, 0, -3))
	Combat.hit(e, 1.0, player.global_position, 0.0, {"team": "hero", "source": null, "tag": "combo"})
	assert_float(player.get("ult_charge")).is_equal(0.0)


func test_interrupting_a_windup_adds_ten_points() -> void:
	var e := await _enemy(Vector3(0, 0, 3))
	e.call("set_phase", P.MOVE)
	e.call("set_phase", P.WINDUP)
	# Coup du finisher (recul 14) venant de derrière l'ennemi : interruption (Combat F7)
	Combat.hit(e, 1.0, e.global_position + Vector3(0, 0, 2), 14.0, {"team": "hero", "source": player, "tag": "finisher"})
	assert_int(e.get("ai_phase")).is_equal(P.RECOVER)
	assert_float(player.get("ult_charge")).is_equal(10.5)


func test_damage_taken_fills_one_point_per_five() -> void:
	player.set("hub_mode", false)
	player.set("_hurt_ticks", 0)
	var before: float = player.get("health")
	var dealt := Combat.hit(player, 12.0, player.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_float(before - float(player.get("health"))).is_equal(float(dealt))
	assert_float(player.get("ult_charge")).is_equal(float(floori(dealt / 5.0)))


func test_gauge_is_kept_on_death_and_ultimate_needs_full_gauge() -> void:
	player.set("ult_charge", 64.0)
	player.call("_die")
	assert_float(player.get("ult_charge")).is_equal(64.0)
	player.call("respawn", player.global_position, 0.0)
	player.call("_use_ultimate")
	assert_float(player.get("ult_charge")).is_equal(64.0)
	player.set("ult_charge", 100.0)
	player.call("_use_ultimate")
	assert_float(player.get("ult_charge")).is_equal(0.0)

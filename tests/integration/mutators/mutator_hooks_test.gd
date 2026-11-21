extends GdUnitTestSuite
## Story mutateurs-de-partie/story-003 — crochets Sang Chaud et Cadence Folle dans la vraie partie.
## GDD Mutateurs de partie F3 ; CA-03, CA-04.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")

const HIT := 20.0
const FAR := Vector3(14.0, 0.0, 14.0)

var arena: Node
var server: Node
var waves: Node
var player: Node3D


func _open(mutators: String) -> void:
	MatchSettings.mutators = mutators
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	waves = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	MatchSettings.mutators = "off"
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _spawn(type: String) -> Node3D:
	waves.call("_spawn_enemy", {"type": type, "elite": false, "affix": ""}, FAR)
	await get_tree().physics_frame
	var list := get_tree().get_nodes_in_group("enemy")
	return list[list.size() - 1] as Node3D


func _hit_player() -> int:
	return Combat.hit(player, HIT, player.global_position + Vector3(0, 0, -2), 0.0, {"team": "enemy"})


func _kill(enemy: Node3D) -> void:
	Combat.hit(enemy, 100000.0, player.global_position, 0.0, {"team": "hero", "source": player})


func test_hot_blood_multiplies_damage_taken_by_one_and_a_half() -> void:  # CA-03
	await _open("off")
	var normal := _hit_player()
	arena.queue_free()
	await get_tree().process_frame
	await _open("sang_chaud")
	var hot := _hit_player()
	assert_int(normal).is_greater(0)
	assert_int(hot).is_equal(roundi(normal * 1.5))


func test_hot_blood_heals_killer_two_percent_of_max_health() -> void:  # CA-03
	await _open("sang_chaud")
	var enemy := await _spawn("faucheur")
	var max_hp := float(player.get("max_health"))
	player.set("health", max_hp * 0.5)
	_kill(enemy)
	assert_float(player.get("health")).is_equal_approx(max_hp * 0.5 + max_hp * 0.02, 0.01)


func test_hot_blood_heal_never_exceeds_max_health() -> void:
	await _open("sang_chaud")
	var enemy := await _spawn("faucheur")
	_kill(enemy)
	assert_float(player.get("health")).is_equal(float(player.get("max_health")))


func test_no_heal_on_kill_without_hot_blood() -> void:
	await _open("cadence_folle")
	var enemy := await _spawn("faucheur")
	var max_hp := float(player.get("max_health"))
	player.set("health", max_hp * 0.5)
	_kill(enemy)
	assert_float(player.get("health")).is_equal_approx(max_hp * 0.5, 0.01)


func test_enemies_do_not_heal_on_kill() -> void:  # CA-03
	await _open("sang_chaud")
	var killer := await _spawn("faucheur")
	var victim := await _spawn("faucheur")
	Combat.hit(killer, 5.0, player.global_position, 0.0, {"team": "hero", "source": player})
	var wounded := float(killer.get("health"))
	assert_float(wounded).is_less(float(killer.get("max_health")))
	# Un ennemi « tueur » (tir ami, explosion) puis la mort d'un héros : aucun soin côté ennemi
	Combat.events().killed.emit(victim, killer)
	Combat.events().killed.emit(player, killer)
	assert_float(killer.get("health")).is_equal(wounded)


func test_enemies_take_normal_damage_under_hot_blood() -> void:
	await _open("sang_chaud")
	var enemy := await _spawn("tank")
	assert_float((enemy.get("stat_block") as RefCounted).get_stat(&"damage_taken_mult")).is_equal(1.0)


func test_dead_hero_is_not_healed() -> void:
	await _open("sang_chaud")
	var enemy := await _spawn("faucheur")
	player.call("_die")
	var before := float(player.get("health"))
	Combat.events().killed.emit(enemy, player)
	assert_float(player.get("health")).is_equal(before)


func test_frantic_pace_shortens_hero_cooldowns_within_bounds() -> void:  # CA-04
	await _open("cadence_folle")
	var floor_mult := float(GameData.get_domain("hero_controller")["dash"]["cooldown_mult_floor"])
	assert_float(player.call("stat", "dash_cooldown_mult")).is_equal_approx(0.6, 0.0001)
	var base_total := float(player.get("dash_cooldown"))
	assert_float(player.call("_dash_cooldown_total")).is_equal_approx(base_total * 0.6, 0.0001)
	(player.get("stat_block") as RefCounted).add_modifier(&"dash_cooldown_mult", "mult", 0.1, "item:test")
	assert_float(player.call("stat", "dash_cooldown_mult")).is_equal_approx(floor_mult, 0.0001)
	# Plancher absolu (décision du 2026-11-21) : jamais sous durée du dash + 0,25 s, même au plancher du multiplicateur
	var extra := float(GameData.get_domain("hero_controller")["dash"]["cooldown_min_extra_seconds"])
	var min_total := float(player.get("dash_ticks")) / 60.0 + extra
	assert_float(player.call("_dash_cooldown_total")).is_equal_approx(maxf(base_total * floor_mult, min_total), 0.0001)
	assert_float(player.call("_dash_cooldown_total")).is_greater_equal(min_total - 0.0001)


func test_frantic_pace_speeds_up_ranged_enemies() -> void:
	await _open("cadence_folle")
	var data: Dictionary = GameData.get_domain("enemies")["types"]["tireur"]
	var enemy := await _spawn("tireur")
	assert_float(enemy.get("fire_interval")).is_equal_approx(float(data["fire_interval"]) * 0.6, 0.0001)
	assert_float(enemy.get("recover_time")).is_equal_approx(float(data["recover"]) * 0.6, 0.0001)

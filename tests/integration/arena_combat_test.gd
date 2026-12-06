extends GdUnitTestSuite
## Intégration : l'arène tourne, le combo du héros touche un ennemi par requête de forme,
## les dégâts passent par Combat.apply (armure en points, critique ×crit_damage), niveaux et objets passent par le StatBlock.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

var arena: Node
var player: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	get_tree().paused = false  # le niveau gagné ouvre l'écran d'amélioration, qui met le jeu en pause
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _spawn_enemy(id_scene: String, offset: Vector3) -> Node3D:
	var e := (load(id_scene) as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = player.global_position + offset
	await get_tree().physics_frame
	await get_tree().physics_frame
	return e


func test_player_has_stat_block_with_hero_values() -> void:
	assert_float(player.call("stat", "armor")).is_equal(10.0)
	assert_float(player.call("stat", "max_health")).is_equal(100.0)
	assert_float(player.get("max_health")).is_equal(100.0)


func test_melee_combo_damages_enemy_in_front_through_combat() -> void:
	var e := await _spawn_enemy("res://src/gameplay/enemies/enemy.tscn", Vector3(0, 0, -2.0))
	var before: float = e.get("health")
	player.call("_request_attack")
	await get_tree().physics_frame
	# GDD Combat F3 : 3 ticks de préparation, aucun dégât au premier tick
	assert_float(e.get("health")).is_equal(before)
	for i in 16:
		await get_tree().physics_frame
	# CA-05 : une seule touche par cible et par coup (coup 1 du combo, ou double en critique)
	var hit := float(Roster.data("fantassin")["attack"]["combo_damage"][0])
	assert_float(before - float(e.get("health"))).is_in([hit, hit * 2.0])


func test_enemy_behind_is_not_hit() -> void:
	var e := await _spawn_enemy("res://src/gameplay/enemies/enemy.tscn", Vector3(0, 0, 2.0))
	var before: float = e.get("health")
	player.call("_request_attack")
	for i in 16:
		await get_tree().physics_frame
	assert_float(e.get("health")).is_equal(before)


func test_enemy_armor_reduces_hit() -> void:
	var e := await _spawn_enemy("res://src/gameplay/enemies/enemy.tscn", Vector3(0, 0, -2.0))
	e.get("stat_block").add_modifier(&"armor", "flat", 100.0, "test")
	var before: float = e.get("health")
	var landed := Combat.hit(e, 20.0, player.global_position, 0.0, {"team": "hero"})
	assert_int(landed).is_equal(10)
	assert_float(before - float(e.get("health"))).is_equal_approx(10.0, 0.01)


func test_hero_takes_armor_in_points() -> void:
	var h0: float = player.get("health")
	var landed := Combat.hit(player, 100.0, player.global_position + Vector3(0, 0, -2), 0.0, {"team": "enemy"})
	# armure 10 → 100 × (1 − 10/110) = 90.9 → 91
	assert_int(landed).is_equal(91)
	assert_float(h0 - float(player.get("health"))).is_equal_approx(91.0, 0.01)


func test_hero_invulnerable_after_hit() -> void:
	Combat.hit(player, 10.0, player.global_position + Vector3(0, 0, -2), 0.0, {"team": "enemy"})
	assert_int(Combat.hit(player, 10.0, player.global_position, 0.0, {"team": "enemy"})).is_equal(0)


func test_level_up_applies_level_bonus_through_stat_block() -> void:
	player.call("add_xp", 4)  # coût du niveau 1 : 4
	assert_int(player.get("level")).is_equal(2)
	assert_float(player.call("stat", "max_health")).is_equal(103.0)
	assert_float(player.call("stat", "damage_mult")).is_equal_approx(1.015, 0.0001)
	assert_float(player.get("health")).is_equal(100.0 + 3.0 - 0.0)


func test_item_pickup_goes_through_stat_block() -> void:
	player.call("add_item", {"id": "oeil_chasseur", "stats": {"crit_chance": 0.1}})
	player.call("add_item", {"id": "coeur_robuste", "stats": {"max_health_add": 20}})
	assert_float(player.call("stat", "crit_chance")).is_equal_approx(0.1, 0.0001)
	assert_float(player.get("max_health")).is_equal(120.0)
	assert_float(player.get("health")).is_equal(120.0)


func test_reactor_item_never_kills() -> void:
	player.set("health", 10.0)
	player.call("add_item", {"id": "coeur_reacteur_maudit", "stats": {"damage_mult": 0.5, "max_health_add": -30}})
	assert_float(player.get("health")).is_equal(10.0)
	assert_float(player.get("max_health")).is_equal(70.0)


func test_save_state_replays_level_bonuses() -> void:
	player.call("add_xp", 4)
	var state: Dictionary = player.call("save_state")
	var p2 := (load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(p2)
	await get_tree().physics_frame
	p2.call("load_state", state)
	assert_int(p2.get("level")).is_equal(2)
	assert_float(p2.call("stat", "max_health")).is_equal(103.0)
	p2.queue_free()


func test_arena_runs_waves_without_error() -> void:
	for i in 400:
		await get_tree().physics_frame
	assert_bool(is_instance_valid(arena)).is_true()


## Story combat-004 : les écouteurs XP (gemme) et Objets (charge d'ultime) réagissent à Combat.events().killed.
func test_kill_event_drops_xp_and_charges_ultimate() -> void:
	var e := await _spawn_enemy("res://src/gameplay/enemies/enemy.tscn", Vector3(0, 0, -2.0))
	var gems_before := get_tree().get_nodes_in_group("xp_gem").size()
	var ult_before: float = player.get("ult_charge")
	var dealt := Combat.hit(e, 10000.0, player.global_position, 0.0, {"team": "hero", "source": player})
	assert_int(dealt).is_greater(0)
	await get_tree().process_frame
	assert_int(get_tree().get_nodes_in_group("xp_gem").size()).is_equal(gems_before + 1)
	assert_float(player.get("ult_charge")).is_greater(ult_before)

extends GdUnitTestSuite
## Couvre : GDD Héros & compétences CA-01 (le jeu lit la fiche), CA-08 (étourdi : rien ne part, rien n'est consommé),
## TR-heros-002 (un client ne consomme ni recharge ni jauge). Story heros-et-competences-002.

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
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_hero_values_come_from_the_sheet() -> void:
	var data: Dictionary = Roster.data("fantassin")
	assert_float(player.get("max_health")).is_equal(float(data["stats"]["max_health"]))
	assert_float(player.get("move_speed")).is_equal(float(data["stats"]["move_speed"]))
	assert_float(player.call("stat", "armor")).is_equal(float(data["stats"]["armor"]))
	assert_array(Array(player.get("combo_damage"))).is_equal(Array(data["attack"]["combo_damage"]))
	assert_float(player.get("skill_cooldown")).is_equal(float(data["skill"]["cooldown"]))
	assert_float(player.call("ult_max")).is_equal(float(data["ultimate"]["charge_max"]))


func test_stunned_hero_throws_nothing_and_keeps_gauge() -> void:
	player.call("apply_stagger", 30)
	player.set("ult_charge", 100.0)
	player.call("_use_skill")
	player.call("_use_ultimate")
	assert_bool(player.call("is_skill_in_flight")).is_false()
	assert_float(player.get("_skill_cooldown_left")).is_equal(0.0)
	assert_float(player.get("ult_charge")).is_equal(100.0)


func test_ready_hero_throws_blade_and_starts_cooldown() -> void:
	player.call("_use_skill")
	assert_bool(player.call("is_skill_in_flight")).is_true()
	assert_float(player.get("_skill_cooldown_left")).is_equal(float(Roster.data("fantassin")["skill"]["cooldown"]))


func test_client_process_does_not_consume_cooldown_or_gauge() -> void:
	Rng.authority_override = 0
	player.set("ult_charge", 100.0)
	player.call("_use_skill")
	player.call("_use_ultimate")
	assert_bool(player.call("is_skill_in_flight")).is_false()
	assert_float(player.get("_skill_cooldown_left")).is_equal(0.0)
	assert_float(player.get("ult_charge")).is_equal(100.0)

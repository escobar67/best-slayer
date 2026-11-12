extends GdUnitTestSuite
## Difficulté choisie au lancement (GDD Gestion de partie R5b) dans l'arène réelle : vies, ennemis plus nombreux et
## plus durs, dégâts montant avec les vagues (Vagues F8), difficulté gardée à la suspension.

const GameData := preload("res://src/core/game_data.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")

var arena: Node
var wm: Node3D
var _previous := ""


func _open(difficulty: String) -> void:
	_previous = MatchSettings.difficulty
	MatchSettings.difficulty = difficulty
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager") as Node3D


func after_test() -> void:
	MatchSettings.difficulty = _previous if _previous != "" else "normal"
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_nightmare_gives_a_single_life() -> void:
	await _open("cauchemar")
	var server: Node = arena.get_node("MatchServer")
	assert_int(int(server.call("respawns_total"))).is_equal(0)
	assert_str(str((wm.get("cfg") as Dictionary)["difficulty"])).is_equal("cauchemar")


func test_normal_keeps_two_respawns() -> void:
	await _open("normal")
	assert_int(int(arena.get_node("MatchServer").call("respawns_total"))).is_equal(2)


## Un ennemi apparu à la vague 12 en Difficile frappe avec la montée par vague × le multiplicateur du niveau.
func test_enemy_damage_scales_with_wave_and_difficulty() -> void:
	await _open("difficile")
	wm.set("current_wave", 12)
	wm.call("_spawn_enemy", {"type": "faucheur", "elite": false}, Vector3(6, 0, 6))
	var enemy: Node = get_tree().get_nodes_in_group("enemy").back()
	var expected := WaveComposer.damage_multiplier(12, DifficultyRules.apply(GameData.get_domain("arena_waves"), "difficile"))
	assert_float(float(enemy.get("wave_damage_scale"))).is_equal_approx(expected, 0.0001)
	assert_float(float((enemy.call("enemy_opts") as Dictionary)["damage_stat"])).is_equal_approx(expected, 0.0001)
	assert_bool(expected > 1.4).is_true()

extends GdUnitTestSuite
## Apparition M2 de la Mère-Crachat (saut géant, 2026-12-11) en partie : elle est cachée puis vole au-dessus de
## l'arène, la caméra la suit, elle atterrit à sa place et le modèle retrouve son repère à la fin de l'entrée.

const SCENE := "res://src/levels/arena/arena.tscn"
const GameData := preload("res://src/core/game_data.gd")

var arena: Node3D


func before_test() -> void:
	MatchSettings.mutators = "off"
	MatchSettings.practice = true
	arena = (load(SCENE) as PackedScene).instantiate()
	add_child(arena)
	for i in 3:
		await get_tree().physics_frame


func after_test() -> void:
	MatchSettings.practice = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _wait(seconds: float) -> void:
	for i in ceili(seconds * Engine.physics_ticks_per_second):
		await get_tree().physics_frame


func test_mother_leaps_in_lands_on_her_spot_and_gets_her_model_back() -> void:
	# Arrange
	var a: Dictionary = (GameData.get_domain("bosses")["mere_crachat"] as Dictionary)["arrival"]
	var waves := arena.get_node("WaveManager")
	# Act : apparition
	waves.call("practice_spawn_boss", "mere_crachat")
	var boss := waves.get("boss") as Node3D
	await _wait(0.2)
	var model := boss.get_node("Body/Model") as Node3D
	var arrival := model.get_node("Arrival")
	# Assert : cachée avant le saut, la caméra a une cible mise en scène
	assert_bool(model.visible).is_false()
	assert_bool(boss.has_meta(&"intro_focus")).is_true()
	assert_float(float(arrival.call("focus_size_m"))).is_greater(0.0)
	# Act : en plein vol
	await _wait((float(a["launch_t"]) + float(a["land_t"])) * 0.5 - 0.2)
	# Assert : très haut au-dessus du sol, visible
	assert_bool(model.visible).is_true()
	assert_float(model.global_position.y - boss.global_position.y).is_greater(10.0)
	# Act : juste après le contact
	await _wait(float(a["land_t"]) - (float(a["launch_t"]) + float(a["land_t"])) * 0.5 + 0.1)
	# Assert : au sol, à sa place
	var flat := Vector2(model.global_position.x - boss.global_position.x, model.global_position.z - boss.global_position.z)
	assert_float(flat.length()).is_less(0.5)
	assert_float(absf(model.global_position.y - boss.global_position.y)).is_less(1.0)
	# Act : fin de l'entrée
	await _wait(float((GameData.get_domain("bosses")["mere_crachat"] as Dictionary)["intro_time"]))
	# Assert : modèle à son repère, plus de cible mise en scène, combat lancé
	assert_bool(boss.has_meta(&"intro_focus")).is_false()
	assert_bool(bool(arrival.get("done"))).is_true()
	assert_int(int(boss.get("state"))).is_not_equal(0)

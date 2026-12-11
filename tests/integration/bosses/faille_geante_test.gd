extends GdUnitTestSuite
## Apparition A2 de l'Astrarique (très grande Faille, 2026-12-11) en partie : la Faille s'ouvre sur un endroit vide,
## le boss en sort, la Faille se résorbe et le modèle retrouve son repère à la fin de l'entrée.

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


func test_astrarique_walks_out_of_a_giant_rift_that_then_closes() -> void:
	# Arrange
	var b: Dictionary = GameData.get_domain("bosses")["astrarique"]
	var a: Dictionary = b["arrival"]
	var waves := arena.get_node("WaveManager")
	# Act : apparition
	waves.call("practice_spawn_boss", "astrarique")
	var boss := waves.get("boss") as Node3D
	await _wait(0.3)
	var model := boss.get_node("Body/Model") as Node3D
	var arrival := model.get_node("Arrival")
	# Assert : endroit vide (boss caché), la caméra a une cible, la Faille est posée dans le monde
	assert_bool(model.visible).is_false()
	assert_bool(boss.has_meta(&"intro_focus")).is_true()
	var root := arrival.get("_root") as Node3D
	assert_bool(is_instance_valid(root)).is_true()
	assert_bool(root.is_inside_tree()).is_true()
	var shell := boss.get_node_or_null("GuardShell") as Node3D
	if shell != null:
		assert_bool(shell.visible).override_failure_message("dôme de garde sur une place vide").is_false()
	# Act : pendant la sortie
	await _wait((float(a["emerge"][0]) + float(a["emerge"][1])) * 0.5 - 0.3)
	# Assert : visible, encore derrière sa place
	assert_bool(model.visible).is_true()
	var flat := Vector2(model.global_position.x - boss.global_position.x, model.global_position.z - boss.global_position.z)
	assert_float(flat.length()).is_greater(0.5)
	# Act : fin de l'entrée
	await _wait(float(b["intro_time"]))
	# Assert : modèle à son repère, plus de cible mise en scène, combat lancé
	flat = Vector2(model.global_position.x - boss.global_position.x, model.global_position.z - boss.global_position.z)
	assert_float(flat.length()).is_less(0.3)
	assert_bool(boss.has_meta(&"intro_focus")).is_false()
	assert_bool(bool(arrival.get("done"))).is_true()
	assert_int(int(boss.get("state"))).is_not_equal(0)

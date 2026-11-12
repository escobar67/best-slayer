extends GdUnitTestSuite
## Story hud-006 (GDD HUD de combat R7, CA-08) : défaite par temps écoulé → l'écran de fin indique « Temps écoulé »,
## temps, kills, niveau, vague ; « Rejouer » a le focus (Entrée) et relance la partie, « Hub » ramène au hub.

const Rng := preload("res://src/core/rng.gd")

var arena: Node
var wm: Node
var hud: CanvasLayer


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	hud = arena.get_node("HUD") as CanvasLayer


func after_test() -> void:
	Rng.authority_override = -1
	Engine.time_scale = 1.0
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_time_defeat_shows_cause_stats_and_focuses_replay() -> void:
	# Arrange
	wm.current_wave = 7
	# Act
	(wm.get("server") as Node).call("lose", "time")
	await get_tree().process_frame
	# Assert
	var screen: Control = hud.get("end_screen")
	assert_object(screen).is_not_null()
	assert_bool(screen.visible).is_true()
	assert_str((screen.get("cause_label") as Label).text).is_equal("Temps écoulé")
	var lines := (screen.get("lines_label") as Label).text
	for part in ["Temps : ", "Kills : 0", "Niveau : 1", "Vague atteinte : 7", "Dégâts infligés : "]:
		assert_str(lines).contains(part)
	var replay: Button = screen.get("replay_button")
	assert_bool(replay.has_focus()).is_true()
	assert_bool(screen.is_connected("replay_requested", Callable(hud, "_replay"))).is_true()
	assert_bool(screen.is_connected("hub_requested", Callable(hud, "_go_hub"))).is_true()


func test_victory_shows_title_without_cause() -> void:
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	var screen: Control = hud.get("end_screen")
	assert_str((screen.get("title_label") as Label).text).is_equal("VICTOIRE")
	assert_bool((screen.get("cause_label") as Label).visible).is_false()

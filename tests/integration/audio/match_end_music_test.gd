extends GdUnitTestSuite
## Retour de Juan David (2026-12-12) : « ni musique de victoire, ni musique de défaite ». À la fin de la partie, la
## musique passe sur la piste de victoire ou de défaite (`audio.json > music > end_themes`) au lieu du silence.

const MatchMath := preload("res://src/gameplay/match/match_math.gd")

var arena: Node
var _saved_scene: Node


func before_test() -> void:
	_saved_scene = get_tree().current_scene
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	get_tree().root.add_child(arena)
	get_tree().current_scene = arena
	await get_tree().physics_frame
	(arena.get_node("WaveManager") as Node).set_physics_process(false)


func after_test() -> void:
	get_tree().paused = false
	get_tree().current_scene = _saved_scene
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _end_and_wait(outcome: int) -> void:
	var server := arena.get_node("MatchServer")
	server.call("end_match", outcome, "test", "")
	for i in 5:
		await get_tree().process_frame


func test_victory_plays_the_victory_track() -> void:
	# Arrange : partie en cours (before_test)
	# Act
	await _end_and_wait(MatchMath.Outcome.VICTORY)
	# Assert
	assert_str(Music.current_theme()).is_equal("victory")
	assert_str(Music.mode_of("victory")).is_equal("single")


func test_defeat_plays_the_defeat_track() -> void:
	# Arrange : partie en cours (before_test)
	# Act
	await _end_and_wait(MatchMath.Outcome.DEFEAT)
	# Assert
	assert_str(Music.current_theme()).is_equal("defeat")
	assert_str(Music.mode_of("defeat")).is_equal("single")

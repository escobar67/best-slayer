extends GdUnitTestSuite
## Feuille de route M1 (2026-12-02) : en partie, la musique choisie (`audio.json > music > match_theme`, « Call of Tyr »)
## n'existe que dans le dossier local, lu par l'éditeur seulement. Sans ce fichier (le .exe des testeurs, ou ce test dans
## le cloud), la partie doit jouer la musique publiée du dépôt, pas le silence.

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


func test_match_plays_published_music_when_the_local_theme_is_missing() -> void:
	# Arrange : le thème local de partie est absent (aucun dossier local dans le cloud ni dans le .exe)
	var theme := str((((JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json")) as Dictionary)
		["music"]) as Dictionary).get("match_theme", ""))
	if Audio.local_wav("music/" + theme + ".wav") != null:
		return   # PC de Juan David : le thème local existe et joue, rien à vérifier ici
	# Act : quelques images de partie
	for i in 10:
		await get_tree().process_frame
	# Assert : un thème publié joue
	assert_str(Music.current_theme()).override_failure_message("Partie sans musique (thème local %s absent)" % theme)\
		.is_not_empty()
	assert_bool(Music.current_theme().begins_with("local_")).is_false()

# Fondus calés sur la mesure (audit point 66, 2026-12-04 ; GDD Sons & musique R9) : temps jusqu'à la prochaine barre
# de mesure à partir du tempo des données (`audio.json > music > bpm / beats_per_bar / tempo`).
extends GdUnitTestSuite

const M := preload("res://src/core/music_model.gd")


func _music() -> Dictionary:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	return cfg.get("music", {})


func before_test() -> void:
	M.configure(_music())


func after() -> void:
	M.configure(_music())


func test_time_to_next_bar_at_120_bpm_in_four_four() -> void:
	# Mesure de 2 s : à 2,5 s on est 0,5 s dans la 2ᵉ mesure → 1,5 s à attendre
	assert_float(M.seconds_to_next_bar(2.5, 120.0, 4)).is_equal_approx(1.5, 0.0001)
	assert_float(M.seconds_to_next_bar(0.1, 120.0, 4)).is_equal_approx(1.9, 0.0001)
	# 3/4 à 90 BPM : mesure de 2 s aussi
	assert_float(M.seconds_to_next_bar(3.0, 90.0, 3)).is_equal_approx(1.0, 0.0001)


func test_on_the_bar_or_without_tempo_the_fade_starts_now() -> void:
	assert_float(M.seconds_to_next_bar(4.0, 120.0, 4)).is_equal(0.0)
	assert_float(M.seconds_to_next_bar(0.0, 96.0, 4)).is_equal(0.0)
	assert_float(M.seconds_to_next_bar(1.2, 0.0, 4)).is_equal(0.0)
	assert_float(M.seconds_to_next_bar(1.2, 120.0, 0)).is_equal(0.0)
	assert_float(M.seconds_to_next_bar(-1.0, 120.0, 4)).is_equal(0.0)


func test_tempo_comes_from_the_data_per_theme_with_defaults() -> void:
	var music := _music()
	var arena: Dictionary = music["tempo"]["arena"]
	assert_vector(M.tempo_of("arena")).is_equal(Vector2(float(arena["bpm"]), float(arena["beats_per_bar"])))
	# Thème local : réglage du thème du même nom ; thème inconnu : valeurs par défaut des données
	assert_vector(M.tempo_of("local_arena")).is_equal(M.tempo_of("arena"))
	assert_vector(M.tempo_of("inconnu")).is_equal(Vector2(float(music["bpm"]), float(music["beats_per_bar"])))
	# Au milieu de la 2e mesure de l'arène (tempo des données), il reste une demi-mesure avant la barre suivante
	var t := M.tempo_of("arena")
	var bar := 60.0 / t.x * t.y
	assert_float(M.seconds_to_next_bar(bar * 1.5, t.x, int(t.y))).is_equal_approx(bar * 0.5, 0.0001)


func test_defaults_apply_when_the_data_has_no_tempo() -> void:
	M.configure({})
	assert_bool(bool(M.setting("bar_sync"))).is_true()
	assert_vector(M.tempo_of("arena")).is_equal(Vector2(120.0, 4.0))


func test_layer_sets_compare_ints_and_floats() -> void:
	assert_bool(M.layers_equal([1, 1, 0], [1.0, 1.0, 0.0])).is_true()
	assert_bool(M.layers_equal([1.0, 0.0, 0.0], [1.0, 1.0, 0.0])).is_false()

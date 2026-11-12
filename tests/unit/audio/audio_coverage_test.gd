# Couverture d'audio.json et déclencheurs partagés avec le Feedback (GDD Sons & musique R5, R6, F2, CA-06 ;
# story sons-et-musique-003).
extends GdUnitTestSuite

const Voices := preload("res://src/core/audio_voice_model.gd")


func _cfg() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))


func _gd_files(dir: String, out: Array[String]) -> void:
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			out.append(dir + "/" + f)
	for d in DirAccess.get_directories_at(dir):
		_gd_files(dir + "/" + d, out)


func test_every_sound_played_by_code_exists_in_audio_json() -> void:
	var events: Dictionary = _cfg()["events"]
	var re := RegEx.create_from_string("Audio\\.play\\(\"([a-z0-9_]+)\"")
	var files: Array[String] = []
	_gd_files("res://src", files)
	var missing: Array[String] = []
	for path in files:
		for m in re.search_all(FileAccess.get_file_as_string(path)):
			if not events.has(m.get_string(1)):
				missing.append("%s : %s" % [path.get_file(), m.get_string(1)])
	assert_array(missing).is_empty()


func test_combat_and_damage_type_mappings_point_to_known_events() -> void:
	var cfg := _cfg()
	var events: Dictionary = cfg["events"]
	for table: String in ["combat_events", "damage_types"]:
		for key: String in cfg[table]:
			var ev := str(cfg[table][key])
			assert_bool(ev == "" or events.has(ev)).override_failure_message("%s.%s → %s inconnu" % [table, key, ev]).is_true()
	assert_str(str(cfg["combat_events"]["killed"])).is_equal("enemy_die")


func test_same_trigger_heard_twice_in_the_same_frame_plays_once() -> void:
	var v := Voices.new()
	v.note_started("reflect", Vector3(1, 0, 1), 1000)
	assert_bool(v.is_duplicate("reflect", Vector3(1.5, 0, 1), 1010, 40, 1.5)).is_true()
	assert_bool(v.is_duplicate("reflect", Vector3(9, 0, 1), 1010, 40, 1.5)).is_false()
	assert_bool(v.is_duplicate("reflect", Vector3(1, 0, 1), 1100, 40, 1.5)).is_false()
	assert_bool(v.is_duplicate("hit", Vector3(1, 0, 1), 1010, 40, 1.5)).is_false()


func test_distance_attenuation_follows_f2_with_p1_floor() -> void:
	assert_float(Voices.attenuation_db(3.0, 3, 5.0, 40.0, -18.0)).is_equal(0.0)
	assert_float(Voices.attenuation_db(22.5, 3, 5.0, 40.0, -18.0)).is_equal_approx(linear_to_db(0.5), 0.01)
	assert_float(Voices.attenuation_db(41.0, 3, 5.0, 40.0, -18.0)).is_equal(-80.0)
	assert_float(Voices.attenuation_db(41.0, 1, 5.0, 40.0, -18.0)).is_equal(-18.0)
	assert_float(Voices.attenuation_db(10.0, 1, 5.0, 40.0, -18.0)).is_greater(-18.0)


## CA-06 (partiel) : la préparation des ennemis n'a pas encore de son propre à chaque type. Ce test fige la liste des
## types qui partagent le son générique « telegraph » : il échouera (à mettre à jour) dès qu'un type aura le sien.
func test_shared_telegraph_users_are_known() -> void:
	var shared: Array[String] = []
	for path in ["res://src/gameplay/enemies/enemy.gd", "res://src/gameplay/enemies/enemy_ranged.gd",
			"res://src/gameplay/enemies/tank.gd", "res://src/gameplay/bosses/boss_base.gd"]:
		if FileAccess.get_file_as_string(path).contains("Audio.play(\"telegraph\""):
			shared.append(path.get_file())
	assert_array(shared).contains_exactly_in_any_order(["enemy.gd", "enemy_ranged.gd", "tank.gd", "boss_base.gd"])

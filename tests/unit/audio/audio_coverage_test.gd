# Couverture d'audio.json et déclencheurs partagés avec le Feedback (GDD Sons & musique R5, R6, F2, CA-06 ;
# story sons-et-musique-003).
extends GdUnitTestSuite

const Voices := preload("res://src/core/audio_voice_model.gd")
const AudioServiceScript := preload("res://src/core/audio_service.gd")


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


## CA-06 : les ennemis ont chacun leur préparation (2026-12-02), les boss aussi depuis le 2026-12-12 (« l'Astrarique
## fait le même bruit que tous les monstres ») : plus personne ne joue le « telegraph » générique directement.
func test_shared_telegraph_users_are_known() -> void:
	var shared: Array[String] = []
	for path in ["res://src/gameplay/enemies/enemy.gd", "res://src/gameplay/enemies/enemy_ranged.gd",
			"res://src/gameplay/enemies/tank.gd", "res://src/gameplay/bosses/boss_base.gd"]:
		if FileAccess.get_file_as_string(path).contains("Audio.play(\"telegraph\""):
			shared.append(path.get_file())
	assert_array(shared).is_empty()
	assert_bool(FileAccess.get_file_as_string("res://src/gameplay/bosses/boss_base.gd")
			.contains("Audio.play_boss_telegraph(boss_id")).is_true()
	for path in ["res://src/gameplay/enemies/enemy.gd", "res://src/gameplay/enemies/enemy_ranged.gd",
			"res://src/gameplay/enemies/tank.gd"]:
		assert_bool(FileAccess.get_file_as_string(path).contains("Audio.play_telegraph(enemy_id")) \
			.override_failure_message("%s ne joue pas sa préparation propre" % path.get_file()).is_true()


## CA-06 : chaque type d'ennemi qui prépare une attaque (tous sauf le Pétard, qui a son bip de mèche) a un événement de
## préparation déclaré, dont les fichiers existent et ne sont partagés ni avec un autre type ni avec « telegraph ».
func test_each_enemy_type_has_its_own_telegraph_files() -> void:
	var cfg := _cfg()
	var events: Dictionary = cfg["events"]
	var table: Dictionary = cfg["enemy_telegraphs"]
	var types: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/enemies.json"))["types"]
	var file_owner := {}  # fichier -> type
	for file: String in events["telegraph"]["files"]:
		file_owner[file] = "telegraph"
	for enemy_id: String in types:
		if enemy_id == "petard":
			continue
		assert_bool(table.has(enemy_id)).override_failure_message("%s sans préparation propre" % enemy_id).is_true()
		var ev := str(table.get(enemy_id, ""))
		assert_bool(events.has(ev)).override_failure_message("%s → %s non déclaré" % [enemy_id, ev]).is_true()
		var ev_cfg: Dictionary = events.get(ev, {})
		assert_int(int(ev_cfg.get("priority", 3))).is_equal(1)
		for file: String in ev_cfg.get("files", []):
			assert_bool(FileAccess.file_exists("res://assets/audio/sfx/" + file)) \
				.override_failure_message("fichier manquant : " + file).is_true()
			assert_bool(file_owner.has(file)).override_failure_message("%s partagé avec %s" % [file, file_owner.get(file, "")]) \
				.is_false()
			file_owner[file] = enemy_id


## Audit point 64 (2026-12-04) : le Pétard a sa propre entrée (son de mèche existant) et ne baisse pas la musique,
## même en combat de boss ; sa mèche passe par la table au lieu du « telegraph » générique.
func test_petard_telegraph_is_its_own_and_never_ducks() -> void:
	var cfg := _cfg()
	var events: Dictionary = cfg["events"]
	var table: Dictionary = cfg["enemy_telegraphs"]
	assert_bool(table.has("petard")).override_failure_message("petard sans préparation propre").is_true()
	var ev := AudioServiceScript.telegraph_event(cfg, "petard")
	assert_str(ev).is_not_equal("telegraph")
	var ev_cfg: Dictionary = events.get(ev, {})
	assert_array(ev_cfg.get("files", []) as Array).is_not_empty()
	for file: String in ev_cfg.get("files", []):
		assert_bool(FileAccess.file_exists("res://assets/audio/sfx/" + file)) \
			.override_failure_message("fichier manquant : " + file).is_true()
	assert_bool(Voices.ducks(ev_cfg.get("duck", false), true)).is_false()
	var src := FileAccess.get_file_as_string("res://src/gameplay/enemies/petard.gd")
	assert_bool(src.contains("Audio.play_telegraph(enemy_id")).is_true()
	assert_bool(src.contains("Audio.play(\"telegraph\"")).is_false()


func test_telegraph_event_falls_back_to_the_generic_sound() -> void:
	var cfg := {"events": {"telegraph": {}, "telegraph_tank": {}}, "enemy_telegraphs": {"tank": "telegraph_tank",
			"tireur": "telegraph_inconnu"}}
	assert_str(AudioServiceScript.telegraph_event(cfg, "tank")).is_equal("telegraph_tank")
	assert_str(AudioServiceScript.telegraph_event(cfg, "tireur")).is_equal("telegraph")
	assert_str(AudioServiceScript.telegraph_event(cfg, "petard")).is_equal("telegraph")
	assert_str(AudioServiceScript.telegraph_event({}, "faucheur")).is_equal("telegraph")

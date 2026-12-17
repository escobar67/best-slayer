extends GdUnitTestSuite
## Sons du mode PvP Débordement (lot 8, Story PVP-LOT8) : chaque moment du mode a son événement dans `audio.json`,
## son fichier sur le disque, et un point du code ou des données qui le déclenche.

const GameData := preload("res://src/core/game_data.gd")

const SFX := "res://assets/audio/sfx/"
## Moments demandés par le lot : Brèche (ouverture, fermeture), envoi reçu, Foreuse (danger, détruite), fin (défaite,
## égalité), mini-boss (annonce, sortie).
const EVENTS: Array[String] = ["pvp_breach_open", "pvp_breach_close", "pvp_send_in", "pvp_foreuse_danger",
	"pvp_foreuse_destroyed", "pvp_defeat", "pvp_draw", "pvp_miniboss_warn", "pvp_miniboss_emerge", "pvp_guide"]


func _events() -> Dictionary:
	return GameData.get_domain("audio")["events"]


func test_every_pvp_moment_has_an_event_with_its_file() -> void:
	var events := _events()
	for id: String in EVENTS:
		assert_bool(events.has(id)).override_failure_message("événement manquant : " + id).is_true()
		var ev: Dictionary = events[id]
		assert_array(ev["files"]).is_not_empty()
		for f: String in ev["files"]:
			assert_bool(FileAccess.file_exists(SFX + f)).override_failure_message("fichier manquant : " + f).is_true()


func test_pvp_sounds_are_flagged_provisional() -> void:
	# montés à partir de prises déjà dans le jeu : chacun le dit, pour être remplacé après écoute
	var events := _events()
	for id: String in EVENTS:
		assert_str(str((events[id] as Dictionary).get("_doc", ""))).override_failure_message(id + " : note absente") \
			.contains("PROVISOIRE")


func test_breach_and_foreuse_sounds_are_played_by_the_director() -> void:
	var code := FileAccess.get_file_as_string("res://src/gameplay/pvp/debordement_director.gd")
	for id: String in ["pvp_breach_open", "pvp_breach_close", "pvp_foreuse_destroyed"]:
		assert_str(code).override_failure_message(id + " jamais joué").contains("Audio.play(\"%s\")" % id)


func test_end_screen_has_a_sound_for_each_result() -> void:
	var sounds: Dictionary = GameData.get_domain("hud")["pvp_menus"]["end"]["sounds"]
	var events := _events()
	var used := {}
	for result: String in ["won", "lost", "draw"]:
		var id := str(sounds.get(result, ""))
		assert_str(id).override_failure_message("aucun son pour : " + result).is_not_empty()
		assert_bool(events.has(id)).override_failure_message("son inconnu : " + id).is_true()
		assert_bool(used.has(id)).override_failure_message("même son pour deux résultats : " + id).is_false()
		used[id] = true


func test_hud_sounds_point_to_known_events() -> void:
	var hud: Dictionary = GameData.get_domain("hud")["pvp_hud"]
	var events := _events()
	for key: String in ["send_in", "danger"]:
		assert_bool(events.has(str(hud["sounds"][key]))).override_failure_message("son inconnu : " + key).is_true()
	assert_float(float(hud["sounds"]["danger_repeat_s"])).is_greater_equal(3.0)   # un avertisseur, pas une sirène
	assert_float(float(hud["sounds"]["danger_hp_ratio"])).is_between(0.05, 0.5)


func test_music_settings_make_the_music_rise_with_pressure() -> void:
	var pvp: Dictionary = GameData.get_domain("audio")["music"]["pvp"]
	assert_float(float(pvp["calm_volume"])).is_between(0.3, 0.9)
	assert_float(float(pvp["pressure"])).is_greater(float(pvp["breach"]))
	assert_float(float(pvp["enemy_share"])).is_less(1.0)
	assert_array(pvp["boss_layers"]).is_equal([1.0, 1.0, 1.0])

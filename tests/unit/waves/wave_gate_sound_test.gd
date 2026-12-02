extends GdUnitTestSuite
## Son des portes des vagues (GDD Vagues & apparitions § Visual/Audio Requirements ; GDD Sons & musique R2, R5 ;
## 2026-12-02) : chaque temps de la porte a son son jumeau, joué une fois, déclaré dans `audio.json`, spatialisé ;
## l'annonce est un avertissement P1 (audible hors champ, il dit d'où vient la vague).

const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const WaveGateMarker := preload("res://src/vfx/wave_gate_marker.gd")


func _look(map_id: String) -> Dictionary:
	var cfg := MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), GameData.get_domain("arena_maps"), map_id)
	return WaveGates.settings(cfg).get("look", {})


func _marker(look: Dictionary) -> Node3D:
	var m: Node3D = auto_free(WaveGateMarker.new())
	add_child(m)
	m.call("setup", Vector3(0.0, 0.0, -24.0), Vector3.ZERO, Color("#c81e2e"), look)
	return m


func test_gate_sounds_are_declared_spatial_and_have_files() -> void:
	var audio: Dictionary = GameData.get_domain("audio")
	for map_id: String in ["cour", "radome"]:
		var look := _look(map_id)
		for key: String in ["sound_announce", "sound_open"]:
			var ev := str(look.get(key, ""))
			assert_bool(audio["events"].has(ev)).override_failure_message("%s %s : %s" % [map_id, key, ev]).is_true()
			var entry: Dictionary = audio["events"][ev]
			assert_bool(bool(entry.get("ui", false))).override_failure_message(ev).is_false()   # à la porte
			assert_str(str(entry.get("bus", ""))).is_equal("Effets")
			for f: String in entry["files"]:
				assert_bool(ResourceLoader.exists("res://assets/audio/sfx/" + f)).override_failure_message(f).is_true()
	var events: Dictionary = audio["events"]
	assert_int(int(events["gate_announce"]["priority"])).is_equal(1)   # P1 : jamais coupé, audible hors champ
	assert_int(int(events["gate_open"]["priority"])).is_less_equal(2)
	assert_bool(events["gate_announce"]["files"] != events["gate_open"]["files"]).is_true()


func test_announce_then_open_each_play_their_sound_once() -> void:
	var m := _marker(_look("cour"))
	m.call("announce")
	m.call("announce")
	m.call("open")
	m.call("open")
	assert_array(Array(m.get("played"))).is_equal(["gate_announce", "gate_open"])


func test_announce_without_sound_then_open_plays_only_the_open() -> void:
	var m := _marker(_look("cour"))
	m.call("announce", false)
	m.call("open")
	assert_array(Array(m.get("played"))).is_equal(["gate_open"])


func test_closing_gate_announced_again_plays_again() -> void:
	var m := _marker(_look("cour"))
	m.call("announce")
	m.call("close")
	m.call("announce")
	assert_array(Array(m.get("played"))).is_equal(["gate_announce", "gate_announce"])


func test_missing_or_empty_event_name_keeps_the_gate_silent() -> void:
	var look := _look("cour").duplicate(true)
	look["sound_announce"] = ""
	look.erase("sound_open")
	var m := _marker(look)
	m.call("announce")
	m.call("open")
	assert_array(Array(m.get("played"))).is_empty()

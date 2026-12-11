# Identité sonore des ennemis, ambiances d'arène et branchement des répliques (audit AAA 2026-12-09, constat 15 ;
# GDD Sons & musique R6, R10). Avant : les impacts sur les ennemis réutilisaient des sons du héros (`blade_catch`,
# `shield_block`, `reflect`, transposés), une seule mort générique, aucune ambiance, rien sur le bus Voix.
extends GdUnitTestSuite

const AudioService := preload("res://src/core/audio_service.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const SFX_DIR := "res://assets/audio/sfx/"
const TYPES := ["faucheur", "tireur", "tank", "petard", "fissureur"]
## Moments de réplique prévus (R10) : ultime, mort et montée de niveau du héros ; entrée et phase des boss.
const VOICE_KEYS := ["hero_ult", "hero_death", "hero_level_up", "boss_intro", "boss_phase"]


func _cfg() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))


func _maps() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/arena_maps.json"))


func _enemy(id: String) -> Node:
	var n: Node = auto_free(Node3D.new())
	n.set_script(load("res://tests/unit/audio/fixtures/fake_enemy.gd"))
	n.set("enemy_id", id)
	n.add_to_group("enemy")
	return n


## Événements joués sur un ennemi commun : impacts, préparation, vocalisation, mort.
func _enemy_events(cfg: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for t: String in TYPES:
		for layer: Variant in (cfg["enemy_impacts"] as Dictionary).get(t, []):
			out.append(str(layer))
		for table: String in ["enemy_telegraphs", "enemy_deaths", "enemy_vocals"]:
			var ev := str((cfg.get(table, {}) as Dictionary).get(t, ""))
			if ev != "":
				out.append(ev)
	return out


func test_no_enemy_event_points_to_a_hero_sound() -> void:
	# Un fichier joué sur un ennemi n'est utilisé par aucun autre événement (héros, interface, boss…)
	var cfg := _cfg()
	var events: Dictionary = cfg["events"]
	var enemy := _enemy_events(cfg)
	var owner := {}   # fichier -> événement non ennemi qui l'utilise
	for id: String in events:
		if id in enemy:
			continue
		for f: Variant in (events[id] as Dictionary).get("files", []):
			owner[str(f)] = id
	var shared: Array[String] = []
	for id: String in enemy:
		assert_bool(events.has(id)).override_failure_message(id + " non déclaré").is_true()
		for f: Variant in (events.get(id, {}) as Dictionary).get("files", []):
			if owner.has(str(f)):
				shared.append("%s → %s (aussi joué par %s)" % [id, f, owner[str(f)]])
	assert_array(shared).override_failure_message("Sons empruntés : %s" % str(shared)).is_empty()


func test_every_referenced_file_exists() -> void:
	var missing: Array[String] = []
	var events: Dictionary = _cfg()["events"]
	for id: String in events:
		for f: Variant in (events[id] as Dictionary).get("files", []):
			if not ResourceLoader.exists(SFX_DIR + str(f)):
				missing.append("%s : %s" % [id, f])
	assert_array(missing).is_empty()


func test_each_type_has_three_hits_its_own_death_and_a_vocal() -> void:
	var cfg := _cfg()
	var events: Dictionary = cfg["events"]
	var deaths := {}
	for t: String in TYPES:
		for layer: Variant in (cfg["enemy_impacts"] as Dictionary)[t]:
			assert_int(((events[str(layer)] as Dictionary)["files"] as Array).size()) \
				.override_failure_message("%s : moins de 3 variantes" % layer).is_greater_equal(3)
		var death := AudioService.death_event(cfg, t)
		assert_str(death).is_not_equal("enemy_die")
		assert_bool(deaths.has(death)).override_failure_message("%s partage sa mort" % t).is_false()
		deaths[death] = t
		var voc := AudioService.vocal_event(cfg, t)
		assert_str(voc).is_not_empty()
		assert_int(int((events[voc] as Dictionary)["priority"])).is_greater(1)   # jamais devant un télégraphe P1


func test_death_and_vocal_lookups_fall_back() -> void:
	var cfg := {"events": {"enemy_die": {}, "enemy_tank_death": {}, "enemy_tank_voc": {}},
		"combat_events": {"killed": "enemy_die"},
		"enemy_deaths": {"tank": "enemy_tank_death", "tireur": "inconnu"},
		"enemy_vocals": {"tank": "enemy_tank_voc", "tireur": ""}}
	assert_str(AudioService.death_event(cfg, "tank")).is_equal("enemy_tank_death")
	assert_str(AudioService.death_event(cfg, "tireur")).is_equal("enemy_die")
	assert_str(AudioService.death_event(cfg, "")).is_equal("enemy_die")
	assert_str(AudioService.vocal_event(cfg, "tank")).is_equal("enemy_tank_voc")
	assert_str(AudioService.vocal_event(cfg, "tireur")).is_empty()
	assert_str(AudioService.vocal_event({}, "tank")).is_empty()
	# Le service lit bien le type de la victime
	assert_str(AudioService.death_event(_cfg(), str(_enemy("petard").get("enemy_id")))).is_equal("enemy_petard_death")


func test_every_map_has_a_stereo_ambience_loop_on_the_ambience_bus() -> void:
	var cfg := _cfg()
	var maps := _maps()
	for id: String in MapCatalog.ids(maps):
		var ev := MapCatalog.ambience(maps, id)
		assert_str(ev).override_failure_message("Carte %s sans ambiance" % id).is_not_empty()
		var e: Dictionary = (cfg["events"] as Dictionary).get(ev, {})
		assert_str(str(e.get("bus", ""))).is_equal("Ambiance")
		assert_bool(bool(e.get("loop", false))).is_true()
		var stream: AudioStream = load(SFX_DIR + str((e["files"] as Array)[0]))
		assert_object(stream).is_instanceof(AudioStreamOggVorbis)
		assert_float(stream.get_length()).is_greater_equal(30.0)
	assert_str(MapCatalog.ambience({"maps": {"x": {}}}, "x")).is_empty()


func test_ambience_bus_exists_and_follows_the_effects_slider() -> void:
	var idx := AudioServer.get_bus_index("Ambiance")
	assert_int(idx).is_greater(0)
	assert_str(str(AudioServer.get_bus_send(idx))).is_equal("Effets")
	assert_str(AudioService.resolve_bus("Ambiance")).is_equal("Ambiance")


func test_voice_hooks_are_wired_and_empty_until_lines_exist() -> void:
	var cfg := _cfg()
	var table: Dictionary = cfg["voice_events"]
	for k: String in VOICE_KEYS:
		assert_bool(table.has(k)).override_failure_message("voice_events sans " + k).is_true()
	for k: String in table:
		var ev := str(table[k])
		if ev != "":
			assert_str(str(((cfg["events"] as Dictionary)[ev] as Dictionary)["bus"])).is_equal("Voix")
	# Branchement dans le code (présentation seule)
	# player.gd et ses parties sorties (audit AAA 2026-12-09, constat 24) : ultime, dégâts reçus, XP
	var player := FileAccess.get_file_as_string("res://src/gameplay/player/player.gd")
	for part: String in ["hero_ultimate", "hero_hurt", "hero_progress"]:
		player += FileAccess.get_file_as_string("res://src/gameplay/player/%s.gd" % part)
	for k: String in ["hero_ult", "hero_death", "hero_level_up"]:
		assert_bool(player.contains("Audio.play_voice(\"%s\"" % k)).override_failure_message(k + " non branché").is_true()
	assert_bool(FileAccess.get_file_as_string("res://src/gameplay/bosses/boss_model.gd").contains("Audio.play_voice(\"boss_\"")) \
		.is_true()


func test_voice_event_prefers_the_specific_line_then_the_generic_one() -> void:
	var cfg := {"events": {"vo_a": {}, "vo_b": {}},
		"voice_events": {"boss_intro": "vo_a", "boss_intro_contremaitre": "vo_b", "hero_ult": ""}}
	assert_str(AudioService.voice_event(cfg, "boss_intro", "contremaitre")).is_equal("vo_b")
	assert_str(AudioService.voice_event(cfg, "boss_intro", "astrarique")).is_equal("vo_a")
	assert_str(AudioService.voice_event(cfg, "hero_ult", "fantassin")).is_empty()
	assert_str(AudioService.voice_event({}, "hero_ult")).is_empty()


func test_voice_gap_and_telegraph_guard() -> void:
	# R10 : au plus une réplique toutes les 8 s, jamais juste après le départ d'un télégraphe P1
	assert_bool(AudioService.voice_allowed(10000, -1, -1, 8000, 1000)).is_true()
	assert_bool(AudioService.voice_allowed(10000, 5000, -1, 8000, 1000)).is_false()
	assert_bool(AudioService.voice_allowed(13000, 5000, -1, 8000, 1000)).is_true()
	assert_bool(AudioService.voice_allowed(13000, -1, 12500, 8000, 1000)).is_false()
	assert_bool(AudioService.voice_allowed(13000, -1, 11000, 8000, 1000)).is_true()

# Sons montés depuis les banques (tools/audio/build_sfx.py) : chaque événement a ses variantes présentes.
extends GdUnitTestSuite

const SFX_DIR := "res://assets/audio/sfx/"


func _events() -> Dictionary:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	return cfg["events"]


func test_every_event_lists_existing_variants() -> void:
	var missing: Array[String] = []
	for id: String in _events():
		var event: Dictionary = _events()[id]
		var files: Array = event.get("files", [])
		if bool(event.get("local_only", false)):
			if not files.is_empty():
				missing.append(id + " : variantes publiées sur un événement local")
			continue
		if files.is_empty():
			missing.append(id + " : aucune variante")
		for f: Variant in files:
			if not ResourceLoader.exists(SFX_DIR + str(f)):
				missing.append(id + " : " + str(f))
	assert_array(missing).is_empty()


func test_frequent_sounds_have_several_variants() -> void:
	for id: String in ["hit", "enemy_die", "dash", "explosion", "finisher"]:
		assert_int((_events()[id]["files"] as Array).size()).is_greater_equal(3)


func test_audio_service_never_plays_the_same_variant_twice_in_a_row() -> void:
	var service: Node = (load("res://src/core/audio_service.gd") as GDScript).new()
	add_child(service)
	await get_tree().process_frame
	assert_int(service.call("variant_count", "hit")).is_equal(4)
	var previous: AudioStream = null
	for i in 40:
		var s: AudioStream = service.call("_pick_variant", "hit")
		assert_bool(s == previous).is_false()
		previous = s
	service.queue_free()

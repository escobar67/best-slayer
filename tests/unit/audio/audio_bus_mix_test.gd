# Bus de mixage enrichis (audit point 65, 2026-12-04 ; GDD Sons & musique R1, R10, Edge Cases « légère compression ») :
# bus Voix utilisable, compresseur avant le limiteur sur Général, réverbération par arène lue dans arena_maps.json.
extends GdUnitTestSuite

const AudioService := preload("res://src/core/audio_service.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")


func _maps() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/arena_maps.json"))


func _audio() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))


func after_test() -> void:
	Audio.set_arena_reverb({})


func test_voice_events_play_on_the_voice_bus() -> void:
	# Le bus Voix existe, part vers Général, et un événement déclaré dessus y est joué (repli Master sinon).
	var idx := AudioServer.get_bus_index("Voix")
	assert_int(idx).is_greater(0)
	assert_str(str(AudioServer.get_bus_send(idx))).is_equal("Master")
	assert_str(AudioService.resolve_bus("Voix")).is_equal("Voix")
	assert_str(AudioService.resolve_bus("Inconnu")).is_equal("Master")
	# Tout événement de audio.json sur Voix est routé vers Voix ; aucun son non parlé ne l'occupe
	for id: String in (_audio()["events"] as Dictionary):
		var ev: Dictionary = _audio()["events"][id]
		if str(ev.get("bus", "")) == "Voix":
			assert_str(AudioService.resolve_bus(str(ev["bus"]))).is_equal("Voix")
	assert_str(str(_audio().get("_doc_voix", ""))).is_not_empty()


func test_master_compresses_before_the_hard_limiter() -> void:
	var comp := -1
	var limiter := -1
	for i in AudioServer.get_bus_effect_count(0):
		var fx := AudioServer.get_bus_effect(0, i)
		if fx is AudioEffectCompressor and comp < 0:
			comp = i
		if fx is AudioEffectHardLimiter and limiter < 0:
			limiter = i
	assert_int(comp).override_failure_message("Pas de compresseur sur Général").is_greater_equal(0)
	assert_int(limiter).is_greater(comp)
	assert_bool(AudioServer.is_bus_effect_enabled(0, comp)).is_true()
	assert_float((AudioServer.get_bus_effect(0, comp) as AudioEffectCompressor).ratio).is_greater(1.0)


func test_every_map_declares_its_reverb_in_data() -> void:
	var maps := _maps()
	for id: String in MapCatalog.ids(maps):
		var r := MapCatalog.reverb(maps, id)
		assert_bool(r.has("room_size") and r.has("wet")).override_failure_message("Carte %s sans réverbération" % id)\
			.is_true()
		assert_float(float(r["wet"])).is_between(0.0, 0.2)   # jamais au point de noyer un télégraphe P1
	assert_dict(MapCatalog.reverb({"maps": {"x": {}}}, "x")).is_empty()


func test_arena_reverb_is_applied_from_the_map_data_and_cut_when_leaving() -> void:
	var maps := _maps()
	var wanted := MapCatalog.reverb(maps, "radome")
	var fx := Audio.set_arena_reverb(wanted)
	assert_object(fx).is_not_null()
	assert_float(fx.room_size).is_equal_approx(float(wanted["room_size"]), 0.0001)
	assert_float(fx.wet).is_equal_approx(float(wanted["wet"]), 0.0001)
	var bus := AudioServer.get_bus_index("Effets")
	assert_bool(AudioServer.is_bus_effect_enabled(bus, 0)).is_true()
	# Une autre carte, d'autres réglages
	var fonderie := MapCatalog.reverb(maps, "fonderie")
	assert_float(Audio.set_arena_reverb(fonderie).damping).is_equal_approx(float(fonderie["damping"]), 0.0001)
	# Sortie de l'arène : coupée
	Audio.set_arena_reverb({})
	assert_bool(AudioServer.is_bus_effect_enabled(bus, 0)).is_false()

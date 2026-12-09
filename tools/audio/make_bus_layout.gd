extends SceneTree
## Génère res://default_bus_layout.tres (GDD Sons & musique R1, ADR-0013) : Master (« Général ») ← Musique, Effets,
## Voix, Interface. Limiteur sur Master (anti-saturation) ; passe-bas sur Musique, coupé par défaut, activé pendant
## la pause solo (Edge Cases). Lancer : <godot> --headless --path . -s res://tools/audio/make_bus_layout.gd

const BUSES := ["Musique", "Effets", "Voix", "Interface"]


func _initialize() -> void:
	while AudioServer.bus_count > 1:
		AudioServer.remove_bus(AudioServer.bus_count - 1)
	for i in AudioServer.get_bus_effect_count(0):
		AudioServer.remove_bus_effect(0, 0)
	var limiter := AudioEffectHardLimiter.new()
	limiter.ceiling_db = -0.3
	AudioServer.add_bus_effect(0, limiter)
	for bus_name: String in BUSES:
		AudioServer.add_bus()
		var idx := AudioServer.bus_count - 1
		AudioServer.set_bus_name(idx, bus_name)
		AudioServer.set_bus_send(idx, "Master")
	# Ambiance d'arène (audit AAA 2026-12-09, constat 15) : envoyée vers Effets, réglée par le curseur Effets
	AudioServer.add_bus()
	var amb := AudioServer.bus_count - 1
	AudioServer.set_bus_name(amb, "Ambiance")
	AudioServer.set_bus_send(amb, "Effets")
	var music := AudioServer.get_bus_index("Musique")
	var lowpass := AudioEffectLowPassFilter.new()
	lowpass.cutoff_hz = 900.0
	AudioServer.add_bus_effect(music, lowpass)
	AudioServer.set_bus_effect_enabled(music, 0, false)
	var err := ResourceSaver.save(AudioServer.generate_bus_layout(), "res://default_bus_layout.tres")
	print("default_bus_layout.tres : ", err)
	quit()

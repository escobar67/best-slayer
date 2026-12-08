extends GdUnitTestSuite
## Lumière tenue du Sceau de braise de Sévère (clic droit, 2026-12-08) : elle suit ce qui se passe à l'écran (pose,
## vacillement des flammes, claquement à chaque pulsation, chauffe avec les pulsations tombées, refroidissement).

const SealLight := preload("res://src/vfx/seal_light.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const GameData := preload("res://src/core/game_data.gd")


func before() -> void:
	GameData.load_all()


func _light(photo := false) -> OmniLight3D:
	var light: OmniLight3D = auto_free(SealLight.new())
	light.call("setup", SevereFx.cfg().get("seal_light", {}), 3.6, photo)
	return light


func test_settings_come_from_the_data() -> void:
	var c: Dictionary = SevereFx.cfg().get("seal_light", {})
	assert_bool(c.has("energy") and c.has("pulse_kick") and c.has("energy_per_pulse")).is_true()
	var light := _light()
	assert_float(light.omni_range).is_equal_approx(3.6 * float(c["range_mult"]), 0.001)


func test_light_warms_up_with_each_fallen_pulse() -> void:
	# Arrange : sans à-coup en cours
	var light := _light(true)
	light.set("_kick", 0.0)
	var cold := float(light.call("energy_at", 0.0))
	# Act : deux pulsations tombées, à-coups retombés
	light.call("kick")
	light.call("kick")
	light.set("_kick", 0.0)
	# Assert
	var per := float(SevereFx.cfg()["seal_light"]["energy_per_pulse"])
	assert_float(float(light.call("energy_at", 0.0)) - cold).is_equal_approx(2.0 * per, 0.001)


func test_pulse_kick_spikes_then_falls_back() -> void:
	# Arrange
	var light := _light()
	add_child(light)
	light.set("_kick", 0.0)
	var calm := float(light.call("energy_at", 0.0))
	# Act
	light.call("kick")
	var spike := float(light.call("energy_at", 0.0))
	await get_tree().create_timer(0.6).timeout
	# Assert : le claquement dépasse la lueur, puis retombe
	assert_float(spike).is_greater(calm + 1.0)
	assert_float(float(light.get("_kick"))).is_less(0.3)


func test_photosensitive_mode_has_no_flicker_and_softer_kicks() -> void:
	var calm := _light(true)
	calm.set("_kick", 0.0)
	assert_float(float(calm.call("energy_at", 0.1))).is_equal_approx(float(calm.call("energy_at", 0.37)), 0.0001)
	var normal := _light(false)
	var photo := _light(true)
	normal.call("kick")
	photo.call("kick")
	assert_float(float(photo.get("_kick"))).is_less(float(normal.get("_kick")))


func test_seal_zone_carries_the_light_and_it_fades_with_the_zone() -> void:
	# Arrange
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	# Act
	var zone := SevereFx.seal_zone(parent, Vector3(1.0, 0.0, 2.0), 3.6)
	# Assert : une seule lumière, posée au-dessus du centre (dans le monde, pas à l'échelle de la tache)
	var light := zone.get_node_or_null(^"SealLight") as OmniLight3D
	assert_object(light).is_not_null()
	assert_float(light.global_position.x).is_equal_approx(1.0, 0.001)
	assert_float(light.global_position.y).is_greater(0.5)
	SevereFx.seal_pulse(parent, zone, Vector3(1.0, 0.0, 2.0), 3.6)
	assert_int(int(light.get("heat"))).is_equal(1)
	SevereFx.free_zone(zone)
	await get_tree().create_timer(float(SevereFx.cfg()["seal_light"]["fade_s"]) + 0.2).timeout
	assert_bool(is_instance_valid(light)).is_false()

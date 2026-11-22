extends GdUnitTestSuite
## Impact riche des coups du héros (graphismes du 2026-11-22) : couches selon la force du coup et la qualité,
## plafond de lumières, couleur par type de dégâts ou par héros, réglages vidéo bornés.

const HitImpact := preload("res://src/vfx/hit_impact.gd")
const GameData := preload("res://src/core/game_data.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const SettingsModel := preload("res://src/core/settings_model.gd")

var _root: Node3D


func before_test() -> void:
	_root = auto_free(Node3D.new())
	add_child(_root)


func _cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("impact", {})


func test_light_hit_low_quality_draws_star_and_cut_without_light() -> void:
	var lights_before := HitImpact.lights_alive()
	var layers := HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.LIGHT, _cfg(), 0)
	assert_int(layers).is_equal(2)
	assert_int(HitImpact.lights_alive()).is_equal(lights_before)


func test_heavy_hit_high_quality_draws_all_layers_and_a_light() -> void:
	var light_free := HitImpact.lights_alive() < int(_cfg().get("lights_max", 4))
	var wave := 1 if float(_cfg().get("wave_size", 0.0)) > 0.0 else 0
	var layers := HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, _cfg(), 2)
	# éclat + entaille (+ onde si elle n'est pas coupée), + lumière si le plafond n'est pas atteint
	assert_int(layers).is_equal(2 + wave + (1 if light_free else 0))


func test_impact_light_and_layers_are_freed_after_their_life() -> void:
	var lights_before := HitImpact.lights_alive()
	var layers_before := HitImpact.layers_alive()
	HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, _cfg(), 2)
	await get_tree().create_timer(0.6).timeout
	await get_tree().process_frame
	assert_int(HitImpact.lights_alive()).is_less_equal(lights_before)
	assert_int(HitImpact.layers_alive()).is_less_equal(layers_before)


func test_crowded_screen_draws_only_the_star() -> void:
	var cap := int(_cfg().get("layers_max", 48))
	for i in cap:
		HitImpact.spawn(_root, Vector3(i * 0.1, 0, 0), Vector3.FORWARD, Color.CYAN, HitImpact.LIGHT, _cfg(), 0)
	var layers := HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, _cfg(), 2)
	assert_int(layers).is_equal(1)


func test_area_hit_has_no_cut() -> void:
	var wave := 1 if float(_cfg().get("wave_size", 0.0)) > 0.0 else 0
	var layers := HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.AREA, _cfg(), 1)
	# éclat (+ onde), pas d'entaille ni de lumière (coup de zone non lourd en qualité moyenne)
	assert_int(layers).is_equal(1 + wave)


func test_impact_lights_never_exceed_the_cap() -> void:
	var cap := int(_cfg().get("lights_max", 4))
	for i in cap + 3:
		HitImpact.spawn(_root, Vector3(i, 0, 0), Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, _cfg(), 2)
	assert_int(HitImpact.lights_alive()).is_less_equal(cap)


func test_zero_readability_scale_draws_nothing() -> void:
	assert_int(HitImpact.spawn(_root, Vector3.ZERO, Vector3.FORWARD, Color.CYAN, HitImpact.HEAVY, _cfg(), 2, 0.0)).is_equal(0)


func test_physical_hit_uses_hero_energy_and_fire_hit_uses_orange() -> void:
	var script := GDScript.new()
	script.source_code = "extends Node3D\nvar hero_id := \"fantassin\"\n"
	script.reload()
	var hero: Node3D = auto_free(script.new())
	var packet := DamagePacket.new()
	packet.type = "physique"
	packet.source = hero
	assert_str(Feedback.impact_color(packet).to_html(false)).is_equal("40f2d9")
	# Sans source : blanc chaud des étincelles physiques
	packet.source = null
	assert_str(Feedback.impact_color(packet).to_html(false)).is_equal(Color("#FFE9C4").to_html(false))
	packet.type = "feu"
	assert_str(Feedback.impact_color(packet).to_html(false)).is_equal(Color("#FF8A1F").to_html(false))


func test_video_settings_for_render_look_and_fx_quality_are_clamped() -> void:
	var v := SettingsModel.clamp_video({"fx_quality": 7, "render_look": -3})
	assert_int(int(v["fx_quality"])).is_equal(2)
	assert_int(int(v["render_look"])).is_equal(0)
	assert_int(int(SettingsModel.VIDEO_DEFAULTS["render_look"])).is_equal(1)

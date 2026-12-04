extends GdUnitTestSuite
## Sonde de reflets des arènes (audit du 2026-12-04, point 45) : réglages lus dans `arena_maps.json`, coupée en
## qualité basse, appliqués tels quels à la ReflectionProbe.

const ArenaProbe := preload("res://src/levels/arena/arena_probe.gd")
const GameData := preload("res://src/core/game_data.gd")
const MAPS := ["cour", "cour_jour", "radome", "fonderie"]


func test_every_map_has_a_probe_block_cut_at_low_quality() -> void:
	var maps := GameData.get_domain("arena_maps")
	for id: String in MAPS:
		var cfg := ArenaProbe.config(maps, id)
		assert_bool(cfg.is_empty()).override_failure_message(id).is_false()
		assert_bool(ArenaProbe.wanted(cfg, 0)).override_failure_message(id).is_false()
		assert_bool(ArenaProbe.wanted(cfg, 1)).override_failure_message(id).is_true()
		assert_bool(ArenaProbe.wanted(cfg, 2)).override_failure_message(id).is_true()


func test_probe_box_covers_the_play_area() -> void:
	var maps := GameData.get_domain("arena_maps")
	# Bords de l'aire de jeu : Cour carrée (arena_layout.half_size), Fonderie (muret), Radôme (muret circulaire)
	var edges := {"cour": float(GameData.get_domain("arena_layout")["half_size"]),
		"fonderie": float(GameData.get_domain("arena_fonderie")["half"]),
		"radome": float(GameData.get_domain("arena_radome")["play_radius"])}
	for id: String in edges:
		var size: Array = ArenaProbe.config(maps, id)["size"]
		assert_float(float(size[0]) * 0.5).override_failure_message(id).is_greater_equal(edges[id])
		assert_float(float(size[2]) * 0.5).override_failure_message(id).is_greater_equal(edges[id])


func test_wanted_follows_enabled_and_min_quality() -> void:
	assert_bool(ArenaProbe.wanted({}, 2)).is_false()
	assert_bool(ArenaProbe.wanted({"enabled": false, "min_quality": 0}, 2)).is_false()
	assert_bool(ArenaProbe.wanted({"min_quality": 2}, 1)).is_false()
	assert_bool(ArenaProbe.wanted({"min_quality": 2}, 2)).is_true()


func test_configure_applies_the_data() -> void:
	var cfg := ArenaProbe.config(GameData.get_domain("arena_maps"), "fonderie")
	var probe := ReflectionProbe.new()
	ArenaProbe.configure(probe, cfg)
	var s: Array = cfg["size"]
	var c: Array = cfg["center"]
	assert_vector(probe.size).is_equal(Vector3(float(s[0]), float(s[1]), float(s[2])))
	assert_vector(probe.position).is_equal(Vector3(float(c[0]), float(c[1]), float(c[2])))
	assert_float(probe.intensity).is_equal(float(cfg["intensity"]))
	assert_int(probe.update_mode).is_equal(ReflectionProbe.UPDATE_ONCE)
	assert_int(probe.ambient_mode).is_equal(ArenaProbe.AMBIENT_MODES[str(cfg["ambient_mode"])])
	assert_bool(probe.box_projection).is_equal(bool(cfg["box_projection"]))
	probe.free()

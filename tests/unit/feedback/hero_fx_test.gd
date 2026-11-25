extends GdUnitTestSuite
## Effets de Sévère, Brèche et Demain-9 refaits le 2026-11-22 : chaque héros a son module, ses réglages dans ses
## données, aucun anneau au sol, et le rendu « Classique » rend les anciens effets.

const SevereFx := preload("res://src/vfx/severe_fx.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D
var _saved := {}
var _saved_breche := {}


func before_test() -> void:
	_saved = (Settings.video as Dictionary).duplicate()
	_saved_breche = GameData.get_domain("hero_breche")
	_root = auto_free(Node3D.new())
	add_child(_root)


func after_test() -> void:
	Settings.video = _saved
	GameData._domains["hero_breche"] = _saved_breche


func _count(type: String) -> int:
	var n := 0
	for c in _root.find_children("*", "MeshInstance3D", true, false):
		var m := (c as MeshInstance3D).mesh
		if m != null and m.get_class() == type:
			n += 1
	return n


func test_each_hero_has_its_own_vfx_settings() -> void:
	for domain in ["hero_severe", "hero_breche", "hero_demain_9", "hero_fantassin"]:
		assert_bool(GameData.get_domain(domain).has("vfx")).override_failure_message(domain).is_true()


func test_severe_effects_spawn_flames_and_scorch_without_rings() -> void:
	SevereFx.eruption(_root, Vector3.ZERO, 3.0)
	var zone := SevereFx.seal_zone(_root, Vector3(5, 0, 0), 2.0)
	SevereFx.seal_pulse(_root, zone, Vector3(5, 0, 0), 2.0)
	assert_int(_root.get_child_count()).is_greater(10)
	assert_int(_count("TorusMesh")).is_equal(0)
	SevereFx.free_zone(zone)


func test_breche_wave_raises_stone_spikes_and_caps_their_number() -> void:
	# Ancien rendu « peint » (2026-11-22) : le rendu par défaut est désormais les vagues d'énergie (breche_aaa_fx_test)
	var peint: Dictionary = _saved_breche.duplicate(true)
	(peint["vfx"] as Dictionary)["style"] = "peint"
	GameData._domains["hero_breche"] = peint
	BrecheFx.wave(_root, Vector3.ZERO, 8.0, 0.5, 1.0)
	var spikes := _count("CylinderMesh")
	var cap := int((GameData.get_domain("hero_breche")["vfx"]["wave"] as Dictionary).get("max_spikes", 56))
	assert_int(spikes).is_greater(10)
	# plafond par onde (+ une couronne d'arrondi)
	assert_int(spikes).is_less_equal(cap + 16)
	assert_int(_count("TorusMesh")).is_equal(0)


func test_breche_guard_wall_opens_and_closes() -> void:
	var holder: Node3D = auto_free(Node3D.new())
	_root.add_child(holder)
	var wall := BrecheFx.guard(holder, Vector3.FORWARD)
	assert_object(wall).is_not_null()
	BrecheFx.close_guard(wall)
	await get_tree().create_timer(0.45).timeout
	assert_bool(is_instance_valid(wall)).is_false()


func test_demain_time_shards_hang_then_vanish() -> void:
	DemainFx.time_shards(_root, Vector3.ZERO, 6, 4.0, 0.1)
	assert_int(_root.get_child_count()).is_equal(6)
	await get_tree().create_timer(0.6).timeout
	await get_tree().process_frame
	var left := 0
	for c in _root.get_children():
		if not c.is_queued_for_deletion():
			left += 1
	assert_int(left).is_equal(0)


func test_classic_render_disables_all_new_hero_effects() -> void:
	Settings.video["render_look"] = 0
	assert_bool(SevereFx.enabled(_root)).is_false()
	assert_bool(BrecheFx.enabled(_root)).is_false()
	assert_bool(DemainFx.enabled(_root)).is_false()


func test_demain_dive_keeps_a_volumetric_impact_at_low_quality() -> void:
	Settings.video["fx_quality"] = 0
	DemainFx.dive_impact(_root, Vector3.ZERO, 3.0)
	assert_int(_count("PrismMesh")).is_equal(17)
	assert_int(_count("PlaneMesh")).is_equal(0)
	await get_tree().create_timer(0.7).timeout
	await get_tree().process_frame
	assert_int(_root.get_child_count()).is_equal(0)

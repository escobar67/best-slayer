extends GdUnitTestSuite
## Une sonde de reflets par arène (audit du 2026-12-04, point 45) : la Cour, la Fonderie et le Radôme posent leur
## ReflectionProbe avec les valeurs de `arena_maps.json`, sauf en qualité des effets basse ; changer la qualité en
## pleine partie la retire ou la remet.

const GameData := preload("res://src/core/game_data.gd")
const ArenaProbe := preload("res://src/levels/arena/arena_probe.gd")
const SCENES := {"cour": "res://src/levels/arena/arena.tscn",
	"fonderie": "res://src/levels/fonderie/fonderie_arena.tscn",
	"radome": "res://src/levels/radome/radome_arena.tscn"}

var arena: Node3D
var _saved_quality: Variant


func before_test() -> void:
	_saved_quality = Settings.video.get("fx_quality", 2)


func after_test() -> void:
	Settings.video["fx_quality"] = _saved_quality
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _open(id: String, quality: int) -> void:
	MatchSettings.mutators = "off"
	Settings.video["fx_quality"] = quality
	arena = (load(SCENES[id]) as PackedScene).instantiate()
	add_child(arena)
	await get_tree().process_frame


func _probe() -> ReflectionProbe:
	return arena.get_node_or_null("ArenaLook/" + ArenaProbe.NODE_NAME) as ReflectionProbe


func _assert_probe_matches_data(id: String) -> void:
	var cfg := ArenaProbe.config(GameData.get_domain("arena_maps"), id)
	var probe := _probe()
	assert_object(probe).override_failure_message("%s : pas de sonde" % id).is_not_null()
	if probe == null:
		return
	var s: Array = cfg["size"]
	assert_vector(probe.size).is_equal(Vector3(float(s[0]), float(s[1]), float(s[2])))
	assert_float(probe.intensity).is_equal(float(cfg["intensity"]))
	assert_int(probe.update_mode).is_equal(ReflectionProbe.UPDATE_ONCE)
	assert_int(probe.ambient_mode).is_equal(ArenaProbe.AMBIENT_MODES[str(cfg["ambient_mode"])])
	assert_int(arena.find_children("*", "ReflectionProbe", true, false).size()).is_equal(1)


func test_court_has_its_probe_at_high_quality() -> void:
	await _open("cour", 2)
	_assert_probe_matches_data("cour")


func test_fonderie_has_its_probe_at_high_quality() -> void:
	await _open("fonderie", 2)
	_assert_probe_matches_data("fonderie")


func test_radome_has_its_probe_at_medium_quality() -> void:
	await _open("radome", 1)
	_assert_probe_matches_data("radome")


func test_no_probe_at_low_quality() -> void:
	for id: String in SCENES:
		await _open(id, 0)
		assert_object(_probe()).override_failure_message(id).is_null()
		assert_int(arena.find_children("*", "ReflectionProbe", true, false).size()).override_failure_message(id).is_equal(0)
		arena.queue_free()
		await get_tree().process_frame


func test_lowering_quality_in_game_removes_the_probe_and_raising_it_restores_it() -> void:
	await _open("fonderie", 2)
	var look := arena.get_node("ArenaLook")
	look.call("apply_quality", {"fx_quality": 0})
	await get_tree().process_frame
	assert_object(_probe()).is_null()
	look.call("apply_quality", {"fx_quality": 1})
	_assert_probe_matches_data("fonderie")

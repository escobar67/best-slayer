extends GdUnitTestSuite
## Effets du Fantassin refaits le 2026-11-22 : aucun cercle au sol, couches créées puis libérées, réglages dans les
## données du héros, rendu « Classique » qui garde les anciens effets.

const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D
var _saved := {}


func before_test() -> void:
	_saved = (Settings.video as Dictionary).duplicate()
	_root = auto_free(Node3D.new())
	add_child(_root)


func after_test() -> void:
	Settings.video = _saved


func _torus_count() -> int:
	var n := 0
	for c in _root.get_children():
		if c is MeshInstance3D and (c as MeshInstance3D).mesh is TorusMesh:
			n += 1
	return n


func test_fantassin_vfx_settings_live_in_hero_data() -> void:
	var v: Dictionary = GameData.get_domain("hero_fantassin").get("vfx", {})
	assert_bool(v.has("slash")).is_true()
	assert_bool((v["slash"] as Dictionary).has("finisher")).is_true()
	assert_bool(v.has("ultimate")).is_true()


func test_finisher_and_ultimate_draw_no_ground_ring() -> void:
	FantassinFx.finisher_impact(_root, Vector3.ZERO, Vector3.FORWARD, 2.8)
	FantassinFx.ult_release(_root, Vector3.ZERO, 8)
	FantassinFx.emprise_burst(_root, Vector3.ZERO, 2.0)
	FantassinFx.emprise_rip(_root, Vector3.ZERO, 3, _root)
	assert_int(_root.get_child_count()).is_greater(5)
	assert_int(_torus_count()).is_equal(0)


func test_slash_layers_are_freed_after_their_life() -> void:
	FantassinFx.slash(_root, Vector3.ZERO, Vector3.FORWARD, 2.8, 70.0, 1.0, 20.0, FantassinFx.COMBO)
	# Entaille AAA (2026-11-23) : un pivot porte la lame en volume et sa traîne (au moins deux maillages)
	var made := _root.find_children("*", "MeshInstance3D", true, false).size()
	assert_int(made).is_greater_equal(2)
	await get_tree().create_timer(0.8).timeout
	await get_tree().process_frame
	var left := 0
	for c in _root.get_children():
		# Le réservoir de gerbes (fx_bursts.gd) est réutilisé d'un coup à l'autre : il reste, par construction
		if not c.is_queued_for_deletion() and c.name != &"FxBurstsPool":
			left += 1
	assert_int(left).is_equal(0)


func test_classic_render_disables_new_effects() -> void:
	Settings.video["render_look"] = 0
	assert_bool(FantassinFx.enabled(_root)).is_false()
	Settings.video["render_look"] = 1
	assert_bool(FantassinFx.enabled(_root)).is_true()

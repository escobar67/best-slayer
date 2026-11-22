extends GdUnitTestSuite
## Rendu de l'arène (graphismes du 2026-11-22) : le réglage « Rendu » bascule entre les valeurs d'avant (classique)
## et le rendu peint ; la qualité des effets coupe les effets coûteux.

const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var look: Node
var _saved := {}


func before_test() -> void:
	_saved = (Settings.video as Dictionary).duplicate()
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	arena.get_node("WaveManager").set_physics_process(false)
	look = arena.get_node("ArenaLook")


func after_test() -> void:
	Settings.video = _saved
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _env() -> Environment:
	return (arena.get_node("WorldEnvironment") as WorldEnvironment).environment


func _apply(render_look: int, quality: int, ssao := true) -> void:
	Settings.video["render_look"] = render_look
	Settings.video["fx_quality"] = quality
	Settings.video["ssao"] = ssao
	look.call("apply_look")


func test_classic_look_restores_previous_lighting() -> void:
	_apply(0, 2)
	assert_float(_env().ambient_light_energy).is_equal_approx(0.55, 0.001)
	assert_bool(_env().volumetric_fog_enabled).is_false()
	assert_bool(_env().ssr_enabled).is_false()
	assert_bool((arena.get_node("ContreJour") as Light3D).visible).is_false()


func test_painted_look_high_quality_enables_expensive_effects() -> void:
	_apply(1, 2)
	var c: Dictionary = GameData.get_domain("arena_layout")["lighting_peint"]
	assert_float(_env().ambient_light_energy).is_equal_approx(float(c["ambient_energy"]), 0.001)
	assert_bool(_env().volumetric_fog_enabled).is_true()
	assert_bool(_env().ssr_enabled).is_true()
	assert_bool(_env().ssil_enabled).is_true()
	assert_bool((arena.get_node("ContreJour") as Light3D).visible).is_true()
	assert_bool((arena.get_node("LumiereHeros") as Light3D).visible).is_true()


func test_painted_look_low_quality_cuts_expensive_effects() -> void:
	_apply(1, 0)
	assert_bool(_env().volumetric_fog_enabled).is_false()
	assert_bool(_env().ssr_enabled).is_false()
	assert_bool(_env().ssil_enabled).is_false()
	assert_bool((arena.get_node("ContreJour") as Light3D).visible).is_false()
	assert_bool((arena.get_node("LumiereHeros") as Light3D).visible).is_false()


func test_switching_back_and_forth_is_reversible() -> void:
	_apply(0, 2)
	var before := _env().ambient_light_color
	_apply(1, 2)
	_apply(0, 2)
	assert_str(_env().ambient_light_color.to_html()).is_equal(before.to_html())


func test_classic_look_follows_the_ssao_option() -> void:
	_apply(0, 2, false)
	assert_bool(_env().ssao_enabled).is_false()


func test_painted_look_strengthens_candles_and_classic_restores_them() -> void:
	await get_tree().process_frame
	var candles := arena.find_children("Bougies*", "OmniLight3D", true, false)
	if candles.is_empty():
		return   # arène sans bougies allumées (graine) : rien à vérifier
	var c: Dictionary = GameData.get_domain("arena_layout")["lighting_peint"]
	_apply(1, 2)
	look.call("_refresh_candles")
	assert_float((candles[0] as Light3D).light_energy).is_equal_approx(float(c["candle_energy"]), 0.001)
	_apply(0, 2)
	assert_float((candles[0] as Light3D).light_energy).is_equal_approx(1.6, 0.001)

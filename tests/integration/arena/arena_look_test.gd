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


# --- Audit AAA 2026-12-09, constat 6 : braseros du bord de piste ---------------------------------------------

func _braziers() -> Array[Node]:
	return arena.find_children("Brasero*", "OmniLight3D", true, false)


func test_court_has_eight_edge_braziers_outside_the_play_area() -> void:
	await get_tree().process_frame
	var lights := _braziers()
	assert_int(lights.size()).is_equal(8)
	var half := float(GameData.get_domain("arena_waves")["arena_half_size"])
	for l: Node in lights:
		var p := (l as Node3D).global_position
		# au bord : hors de l'aire de jeu, centre laissé sombre pour les télégraphes
		assert_float(maxf(absf(p.x), absf(p.z))).is_greater(half)


func test_painted_look_drives_brazier_light_from_data() -> void:
	await get_tree().process_frame
	_apply(1, 2)
	var c: Dictionary = GameData.get_domain("arena_layout")["lighting_peint"]
	var l := _braziers()[0] as OmniLight3D
	assert_float(float(l.get_meta(&"base_energy"))).is_equal_approx(float(c["brazier_energy"]), 0.001)
	assert_float(l.omni_range).is_equal_approx(float(c["brazier_range"]), 0.001)
	_apply(1, 0)
	assert_float(float(l.get_meta(&"base_energy"))).is_equal_approx(float(c["brazier_energy_low"]), 0.001)


func test_brazier_flicker_stays_around_one() -> void:
	var Cour := preload("res://src/levels/arena/arena_cour.gd")
	assert_float(Cour.brazier_flicker(0.0, 0)).is_equal_approx(1.0, 0.0001)
	for i in 50:
		var k := Cour.brazier_flicker(i * 0.137, i % 8)
		assert_float(k).is_between(0.85, 1.15)


## Régression : l'énergie du profil se posait avant l'ajout (différé) de la Cour et ne trouvait aucune lumière.
func test_braziers_get_profile_values_on_load_without_reapply() -> void:
	var c: Dictionary = GameData.get_domain("arena_layout")["lighting_peint"]
	var l := _braziers()[0] as OmniLight3D
	var look_on := int(Settings.video.get("render_look", 1)) == 1 and int(Settings.video.get("fx_quality", 2)) >= 1
	var want := float(c["brazier_energy"]) if look_on else float(c["brazier_energy_low"])
	assert_float(float(l.get_meta(&"base_energy"))).is_equal_approx(want, 0.001)
	assert_float(l.omni_range).is_equal_approx(float(c["brazier_range"]), 0.001)

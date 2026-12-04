extends GdUnitTestSuite
## La Fonderie suit le pipeline de rendu commun des arènes (audit du 2026-12-04, point 13) : étalonnage `ArenaGrade`
## (même signature de couleur que la Cour et le Radôme), rendu « peint » et qualité des effets des options vidéo
## (SSR, SSIL, brouillard volumétrique, contre-jour, lumière du héros, vignette), réglages lus dans
## `arena_fonderie.json > lighting_peint` ; profil d'étalonnage `arena_fonderie.json > grade_profile`.

const GameData := preload("res://src/core/game_data.gd")
const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const SCENE := "res://src/levels/fonderie/fonderie_arena.tscn"

var arena: Node
var look: Node
var _saved := {}


func before_test() -> void:
	_saved = (Settings.video as Dictionary).duplicate()
	MatchSettings.mutators = "off"
	arena = (load(SCENE) as PackedScene).instantiate()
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


func _apply(render_look: int, quality: int) -> void:
	Settings.video["render_look"] = render_look
	Settings.video["fx_quality"] = quality
	Settings.video["ssao"] = true
	Settings.video["glow"] = true
	look.call("apply_look")


func test_fonderie_applies_the_common_grade() -> void:
	_apply(1, 2)
	var p := ArenaGrade.profile(str(GameData.get_domain("arena_fonderie")["grade_profile"]))
	assert_bool(p.is_empty()).is_false()
	var lut := _env().adjustment_color_correction as GradientTexture1D
	assert_object(lut).is_not_null()
	assert_bool(_env().adjustment_enabled).is_true()
	var colors := lut.gradient.colors
	assert_bool(colors[0].is_equal_approx(Color(str(p["shadow"])))).is_true()
	assert_bool(colors[2].is_equal_approx(Color(str(p["highlight"])))).is_true()
	assert_float(_env().adjustment_saturation).is_less_equal(float(p["saturation_cap"]) + 0.0001)
	assert_bool(_env().fog_light_color.is_equal_approx(Color(str(p["fog_color"])))).is_true()


func test_painted_high_quality_enables_the_shared_effects() -> void:
	_apply(1, 2)
	var c: Dictionary = GameData.get_domain("arena_fonderie")["lighting_peint"]
	assert_float(_env().ambient_light_energy).is_equal_approx(float(c["ambient_energy"]), 0.001)
	assert_bool(_env().ssr_enabled).is_true()
	assert_bool(_env().ssil_enabled).is_true()
	assert_bool(_env().volumetric_fog_enabled).is_true()
	assert_bool((arena.get_node("ContreJour") as Light3D).visible).is_true()
	assert_bool((arena.get_node("LumiereHeros") as Light3D).visible).is_true()
	assert_bool((look.get_node("Vignette") as CanvasLayer).visible).is_true()


func test_low_quality_cuts_the_expensive_effects() -> void:
	_apply(1, 0)
	assert_bool(_env().ssr_enabled).is_false()
	assert_bool(_env().ssil_enabled).is_false()
	assert_bool(_env().volumetric_fog_enabled).is_false()
	assert_bool((arena.get_node("ContreJour") as Light3D).visible).is_false()
	assert_bool((arena.get_node("LumiereHeros") as Light3D).visible).is_false()


func test_classic_look_keeps_the_grade_and_drops_the_painted_nodes() -> void:
	_apply(0, 2)
	assert_object(_env().adjustment_color_correction).is_not_null()
	assert_bool(_env().ssr_enabled).is_false()
	assert_bool((look.get_node("Vignette") as CanvasLayer).visible).is_false()


func test_fonderie_keeps_its_overcast_sky_and_no_court() -> void:
	assert_object(_env().sky.sky_material).is_instanceof(ProceduralSkyMaterial)
	await get_tree().process_frame
	assert_object(arena.get_node_or_null("Cour")).is_null()

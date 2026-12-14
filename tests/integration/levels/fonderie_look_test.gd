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
	# dernier arrêt = blanc chaud (3 arrêts, ou courbe en S `s_stops` depuis l'audit AAA 2026-12-09, constat 6)
	assert_bool(colors[colors.size() - 1].is_equal_approx(Color(str(p["highlight"])))).is_true()
	assert_float(_env().adjustment_saturation).is_less_equal(float(p["saturation_cap"]) + 0.0001)
	assert_bool(_env().fog_light_color.is_equal_approx(Color(str(p["fog_color"])))).is_true()


func test_painted_high_quality_enables_the_shared_effects() -> void:
	_apply(1, 2)
	var c: Dictionary = GameData.get_domain("arena_fonderie")["lighting_peint"]
	# Physique de la lumière (2026-12-12) : en qualité haute, l'ambiance vient du ciel et la lumière rebondit (SDFGI)
	var phys: Dictionary = c["physique"]
	assert_int(_env().ambient_light_source).is_equal(Environment.AMBIENT_SOURCE_SKY)
	assert_float(_env().ambient_light_energy).is_equal_approx(float(phys["sky_energy"]), 0.001)
	assert_bool(_env().sdfgi_enabled).is_true()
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
	# Ciel couvert propre à la Fonderie (nuages depuis le 2026-12-07), jamais le ciel de nuit de la Cour
	var sky := _env().sky.sky_material as ShaderMaterial
	assert_object(sky).is_not_null()
	assert_str(sky.shader.resource_path).is_equal("res://assets/shaders/fonderie_ciel.gdshader")
	await get_tree().process_frame
	assert_object(arena.get_node_or_null("Cour")).is_null()


## Depuis le 2026-12-12 (physique de la lumière, retour de Juan David) plus d'appoint qui suit la caméra. Depuis la DA
## globale validée le 2026-12-14 (§ 6) : la clé est la lune blanc lunaire (froid de la paire), le chaud vient des feux
## et des lampes cuivre ambré.
func test_painted_look_has_a_cold_moon_key_and_no_camera_fill() -> void:
	_apply(1, 2)
	var c: Dictionary = GameData.get_domain("arena_fonderie")["lighting_peint"]
	var sun := arena.get_node("Sun") as DirectionalLight3D
	var fill := arena.get_node("Appoint") as DirectionalLight3D
	assert_bool(fill.visible and fill.light_energy > 0.0).is_false()
	assert_float(sun.light_color.b - sun.light_color.r).is_greater(0.05)
	assert_bool(sun.light_color.is_equal_approx(Color(str(c["moon_color"])))).is_true()
	assert_float(_env().fog_density).is_equal_approx(float(c["fog_density"]), 0.0001)


## Le rendu « classique » rend la lumière d'origine : soleil, orientation et brume d'avant, pas d'appoint.
func test_classic_look_restores_the_original_sun_and_hides_the_fill() -> void:
	_apply(0, 2)
	var sun_basis := (arena.get_node("Sun") as DirectionalLight3D).basis
	var fog := _env().fog_density
	_apply(1, 2)
	_apply(0, 2)
	assert_bool((arena.get_node("Appoint") as Light3D).visible).is_false()
	assert_bool((arena.get_node("Sun") as DirectionalLight3D).basis.is_equal_approx(sun_basis)).is_true()
	assert_float(_env().fog_density).is_equal_approx(fog, 0.00001)


func test_low_quality_drops_the_fill() -> void:
	_apply(1, 0)
	assert_bool((arena.get_node("Appoint") as Light3D).visible).is_false()

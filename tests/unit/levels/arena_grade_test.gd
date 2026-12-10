extends GdUnitTestSuite
## Étalonnage commun des arènes (audit visuel du 2026-12-03, axe 1) : `ArenaGrade` pose la même signature de couleur
## (ombres froides, hautes lumières or) sur la Cour et le Radôme ; le jour ajoute une brume teintée.

const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const GameData := preload("res://src/core/game_data.gd")


func before() -> void:
	GameData.load_all()


func test_both_moments_of_the_day_have_a_profile() -> void:
	for id: String in ["night", "day"]:
		var p := ArenaGrade.profile(id)
		assert_bool(p.has("shadow") and p.has("mid") and p.has("highlight")).is_true()


func test_curve_lifts_shadows_cold_and_pushes_highlights_warm() -> void:
	for id: String in ["night", "day"]:
		var g := ArenaGrade.curve(ArenaGrade.profile(id)).gradient
		var shadow := g.sample(0.0)
		var high := g.sample(1.0)
		assert_bool(shadow.b >= shadow.r).is_true()   # ombres froides
		assert_bool(high.r >= high.b).is_true()   # hautes lumières chaudes
		assert_float(high.get_luminance()).is_greater(0.85)   # le blanc reste presque blanc : pas de voile terne
		assert_float(shadow.get_luminance()).is_less(0.12)   # le noir reste sombre


func test_apply_sets_the_curve_and_the_day_haze_without_accumulating() -> void:
	var env := Environment.new()
	env.adjustment_saturation = 1.0
	env.fog_density = 0.0002
	ArenaGrade.apply(env, "day")
	ArenaGrade.apply(env, "day")
	var p := ArenaGrade.profile("day")
	assert_bool(env.adjustment_enabled).is_true()
	assert_object(env.adjustment_color_correction).is_not_null()
	assert_float(env.adjustment_saturation).is_equal_approx(float(p["saturation_cap"]), 0.0001)
	assert_float(env.fog_density).is_equal_approx(float(p["fog_density_min"]), 0.000001)
	assert_bool(env.fog_light_color.is_equal_approx(Color(str(p["fog_color"])))).is_true()


func test_saturation_ramp_is_bounded_by_the_day_cap() -> void:
	# Audit du 2026-12-04, point 14 : la rampe ne dépasse jamais le plafond, elle descend en dessous en fin de partie
	var ramp := {"start": 1.0, "end": 0.72, "time_s": 1500.0}
	var p := {"saturation_cap": 0.94}
	assert_float(ArenaGrade.saturation_at(0.0, ramp, p)).is_equal_approx(0.94, 0.0001)
	assert_float(ArenaGrade.saturation_at(750.0, ramp, p)).is_equal_approx(0.86, 0.0001)
	assert_float(ArenaGrade.saturation_at(1500.0, ramp, p)).is_equal_approx(0.72, 0.0001)
	assert_float(ArenaGrade.saturation_at(9000.0, ramp, p)).is_equal_approx(0.72, 0.0001)


func test_saturation_ramp_without_cap_follows_the_ramp() -> void:
	var ramp := {"start": 1.0, "end": 0.72, "time_s": 1500.0}
	assert_float(ArenaGrade.saturation_at(0.0, ramp, {})).is_equal_approx(1.0, 0.0001)
	assert_float(ArenaGrade.saturation_at(1500.0, ramp, {})).is_equal_approx(0.72, 0.0001)


func test_desaturation_ramp_comes_from_the_data() -> void:
	var ramp := ArenaGrade.desaturation()
	assert_bool(ramp.has("start") and ramp.has("end") and ramp.has("time_s")).is_true()
	assert_float(float(ramp["end"])).is_less(float(ramp["start"]))


func test_unknown_profile_changes_nothing() -> void:
	var env := Environment.new()
	ArenaGrade.apply(env, "aube")
	assert_bool(env.adjustment_enabled).is_false()
	assert_object(env.adjustment_color_correction).is_null()


# --- Audit du 2026-12-04, point 14, partie 2 : la désaturation touche le décor, pas les effets -----------------------

## Matériaux du décor des arènes qui suivent `decor_saturation`
const DECOR_SHADERS := ["res://assets/shaders/arena_floor.gdshader", "res://assets/shaders/arena_stone.gdshader",
	"res://assets/shaders/arena_decor_flat.gdshader", "res://assets/shaders/arena_decor_cloth.gdshader"]


func test_apply_without_environment_cap_leaves_the_environment_saturated() -> void:
	# Arrange
	var env := Environment.new()
	env.adjustment_saturation = 1.0
	# Act : la Cour porte le plafond sur son décor
	ArenaGrade.apply(env, "day", false)
	# Assert : courbe posée, saturation de l'image intacte
	assert_object(env.adjustment_color_correction).is_not_null()
	assert_float(env.adjustment_saturation).is_equal_approx(1.0, 0.0001)


func test_decor_saturation_global_is_declared_at_full_colour() -> void:
	var key := "shader_globals/" + String(ArenaGrade.DECOR_GLOBAL)
	assert_bool(ProjectSettings.has_setting(key)).is_true()
	var g: Dictionary = ProjectSettings.get_setting(key)
	assert_str(str(g["type"])).is_equal("float")
	assert_float(float(g["value"])).is_equal_approx(1.0, 0.0001)


func test_decor_materials_read_the_global_and_effects_do_not() -> void:
	# Le décor passe son albédo par decor_desaturate (directement ou par l'include commun)
	var flat_inc := FileAccess.get_file_as_string("res://assets/shaders/arena_decor_flat.gdshaderinc")
	assert_str(flat_inc).contains("ALBEDO = decor_desaturate(")
	for path: String in DECOR_SHADERS:
		var code := (load(path) as Shader).code
		assert_bool(code.contains("ALBEDO = decor_desaturate(") or code.contains("arena_decor_flat.gdshaderinc")) \
			.override_failure_message(path).is_true()
	# Aucun shader d'effet, de télégraphe, de héros ou d'ennemi ne lit la désaturation du décor
	for file: String in DirAccess.get_files_at("res://assets/shaders/"):
		if not file.ends_with(".gdshader"):
			continue
		if file.begins_with("fx_") or file.begins_with("enemy_") or file.begins_with("hero_") or file in [
				"energy_blade.gdshader", "slash_arc.gdshader", "weapon_aura.gdshader", "health_bar.gdshader",
				"rim_flash.gdshader", "outline.gdshader", "transfo_ring.gdshader"]:
			var code := FileAccess.get_file_as_string("res://assets/shaders/" + file)
			assert_str(code).override_failure_message(file).not_contains("decor_saturation")


func test_arena_materials_desaturable_ones_use_the_decor_shaders() -> void:
	var mats := preload("res://src/levels/arena/arena_materials.gd").new()
	for m: ShaderMaterial in [mats.floor_mat, mats.stone_pale, mats.stone_mid, mats.cloth, mats.bronze, mats.wax]:
		assert_bool(m.shader.resource_path in DECOR_SHADERS).override_failure_message(m.shader.resource_path).is_true()
	# Les flammes des bougies (source de lumière) gardent leur couleur
	assert_object(mats.flame).is_instanceof(StandardMaterial3D)
	# Même couleur qu'avant la conversion (StandardMaterial3D du 2026-11-14)
	assert_bool((mats.bronze.get_shader_parameter("albedo") as Color).is_equal_approx(Color(0.32, 0.25, 0.17))).is_true()
	assert_float(float(mats.cloth.get_shader_parameter("roughness"))).is_equal_approx(0.95, 0.0001)


## Fonderie (2026-12-06, rendu AAA, écart 1) : le profil gardait les noirs relevés au bleu nuit (#0C2130) et toute l'arène
## baignait dans un voile bleu-vert, loin du moodboard (pierre grise, noirs francs). Noirs francs, gris neutre, blanc chaud.
func test_fonderie_keeps_deep_blacks_and_neutral_greys() -> void:
	var g := ArenaGrade.curve(ArenaGrade.profile("fonderie")).gradient
	var shadow := g.sample(0.0)
	var mid := g.sample(0.5)
	var high := g.sample(1.0)
	assert_float(shadow.get_luminance()).is_less(0.04)   # pas de noir relevé : le voile vient de là
	assert_float(mid.b - mid.r).is_less(0.1)   # gris moyen à peine froid, pas bleu-vert
	assert_bool(high.r >= high.b).is_true()   # hautes lumières chaudes (signature commune)
	assert_float(high.get_luminance()).is_greater(0.9)


# --- Plan graphique, étape 1 (2026-12-07) : une seule ambiance pour toutes les arènes --------------------------------

func test_every_arena_profile_shares_the_same_ambiance() -> void:
	var base: Dictionary = GameData.get_domain("arena_grade").get("ambiance", {})
	assert_bool(base.has("glow_intensity") and base.has("ssao_intensity") and base.has("vol_fog_density")).is_true()
	for id: String in ["night", "day", "fonderie"]:
		var env := Environment.new()
		ArenaGrade.apply(env, id)
		var a := ArenaGrade.ambiance(id)
		assert_float(env.glow_intensity).is_equal_approx(float(a["glow_intensity"]), 0.0001)
		assert_float(env.ssao_intensity).is_equal_approx(float(a["ssao_intensity"]), 0.0001)
		assert_float(env.ssil_intensity).is_equal_approx(float(a["ssil_intensity"]), 0.0001)
		assert_float(env.volumetric_fog_density).is_equal_approx(float(a["vol_fog_density"]), 0.000001)


func test_ambiance_keeps_the_video_toggles_and_does_not_accumulate() -> void:
	var env := Environment.new()
	env.ssao_enabled = false
	env.glow_enabled = false
	env.volumetric_fog_enabled = false
	env.adjustment_saturation = 0.86
	ArenaGrade.apply(env, "day")
	ArenaGrade.apply(env, "day")
	assert_bool(env.ssao_enabled or env.glow_enabled or env.volumetric_fog_enabled).is_false()
	assert_float(env.glow_intensity).is_equal_approx(float(ArenaGrade.ambiance("day")["glow_intensity"]), 0.0001)
	# la saturation reste au profil (plafond) et à l'arène : l'ambiance n'y touche pas
	assert_float(env.adjustment_saturation).is_equal_approx(0.86, 0.0001)


func test_profile_can_override_one_ambiance_key() -> void:
	var a := ArenaGrade.ambiance("fonderie")
	var p: Dictionary = ArenaGrade.profile("fonderie").get("ambiance", {})
	for k: String in p:
		assert_float(float(a[k])).is_equal_approx(float(p[k]), 0.000001)


func test_classic_render_keeps_its_own_ambiance() -> void:
	var env := Environment.new()
	env.glow_intensity = 0.55
	ArenaGrade.apply(env, "night", true, false)
	assert_float(env.glow_intensity).is_equal_approx(0.55, 0.0001)
	assert_bool(env.adjustment_enabled).is_true()


# --- Audit AAA 2026-12-09, constat 6 : courbe en S de la Cour de nuit -------------------------------------------------

## La nuit a sa courbe en S comme la Fonderie et le Radôme, centrée sur les tons sombres de la scène : le premier
## arrêt intermédiaire passe sous la droite noir → gris moyen (ombres plus noires), le second au-dessus (pierre et
## personnages plus clairs) ; les trois arrêts d'origine ne bougent pas.
func test_night_has_an_s_curve_that_keeps_its_black_mid_and_white() -> void:
	var p := ArenaGrade.profile("night")
	var stops: Array = p["s_stops"]
	var g := ArenaGrade.curve(p).gradient
	assert_int(g.get_point_count()).is_equal(stops.size())
	var shadow := Color(str(p["shadow"]))
	var mid := Color(str(p["mid"]))
	var high := Color(str(p["highlight"]))
	var mid_at := float(p["mid_at"])
	assert_float(g.sample(0.0).get_luminance()).is_equal_approx(shadow.get_luminance(), 0.002)
	assert_float(g.sample(mid_at).get_luminance()).is_equal_approx(mid.get_luminance(), 0.002)
	assert_float(g.sample(1.0).get_luminance()).is_equal_approx(high.get_luminance(), 0.002)
	var dark_at := float(stops[1][0])
	var light_at := float(stops[2][0])
	assert_float(light_at).is_less(mid_at)
	assert_float(g.sample(dark_at).get_luminance()).is_less(shadow.lerp(mid, dark_at / mid_at).get_luminance())
	assert_float(g.sample(light_at).get_luminance()).is_greater(shadow.lerp(mid, light_at / mid_at).get_luminance())
	var low := g.sample(dark_at)
	assert_bool(low.b >= low.r).is_true()   # ombres froides : la nuit reste bleutée

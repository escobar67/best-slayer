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

extends GdUnitTestSuite
## Heure du Radôme (fil « graphismes de tout le jeu », 2026-12-14, Juan David : crépuscule doré) :
## `arena_radome.json > time_of_day` choisit le profil ; hors « day », `look_<heure>` recouvre `look_aaa` clé par clé
## et pose les couleurs du ciel peint.

const RadomeLook := preload("res://src/levels/radome/radome_look.gd")


func test_time_of_day_reads_dusk_and_night_and_falls_back_to_day() -> void:
	# Arrange / Act / Assert
	assert_str(RadomeLook.time_of_day({"time_of_day": "dusk"})).is_equal("dusk")
	assert_str(RadomeLook.time_of_day({"time_of_day": "night"})).is_equal("night")
	assert_str(RadomeLook.time_of_day({"time_of_day": "midi"})).is_equal("day")
	assert_str(RadomeLook.time_of_day({})).is_equal("day")


func test_hour_look_overrides_only_its_own_keys() -> void:
	# Arrange
	var base := {"sun_energy": 1.85, "contrast": 1.14}
	var dusk := {"sun_energy": 0.6, "_doc": "note"}
	# Act
	var out := RadomeLook.merged_look(base, dusk)
	# Assert : clé du crépuscule prise, clé du jour gardée, notes ignorées, base intacte
	assert_float(float(out["sun_energy"])).is_equal_approx(0.6, 0.0001)
	assert_float(float(out["contrast"])).is_equal_approx(1.14, 0.0001)
	assert_bool(out.has("_doc")).is_false()
	assert_float(float(base["sun_energy"])).is_equal_approx(1.85, 0.0001)


func test_sky_settings_reach_the_painted_sky() -> void:
	# Arrange
	var env := RadomeLook.day_environment(true)
	# Act
	RadomeLook._apply_sky(env, {"stars": 1.0, "zenith": "#1E2148"})
	# Assert
	var m := env.sky.sky_material as ShaderMaterial
	assert_float(float(m.get_shader_parameter("stars"))).is_equal_approx(1.0, 0.0001)
	var z: Color = m.get_shader_parameter("zenith")
	assert_float(z.b).is_equal_approx(Color("#1E2148").b, 0.001)

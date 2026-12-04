extends GdUnitTestSuite
## Audit du 2026-12-04, point 46 : un seul tonemapper (AgX) et un seul jeu exposition / blanc pour toutes les arènes,
## lus dans `arena_grade.json > tonemap`. La Cour (nuit et jour), la Fonderie et le Radôme (blocage et rendu « AAA »)
## doivent tous finir avec les mêmes valeurs.

const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const ArenaLook := preload("res://src/levels/arena/arena_look.gd")
const FonderieLook := preload("res://src/levels/fonderie/fonderie_look.gd")
const RadomeLook := preload("res://src/levels/radome/radome_look.gd")
const GameData := preload("res://src/core/game_data.gd")


func before() -> void:
	GameData.load_all()


func _tonemap() -> Dictionary:
	return GameData.get_domain("arena_grade").get("tonemap", {})


func _assert_common(env: Environment, where: String) -> void:
	var t := _tonemap()
	assert_int(env.tonemap_mode).override_failure_message("%s : tonemapper %d" % [where, env.tonemap_mode]) \
			.is_equal(Environment.TONE_MAPPER_AGX)
	assert_float(env.tonemap_exposure).override_failure_message("%s : exposition %f" % [where, env.tonemap_exposure]) \
			.is_equal_approx(float(t["exposure"]), 0.0001)
	assert_float(env.tonemap_agx_white).override_failure_message("%s : blanc AgX %f" % [where, env.tonemap_agx_white]) \
			.is_equal_approx(float(t["white"]), 0.0001)
	assert_float(env.tonemap_agx_contrast).is_equal_approx(float(t["agx_contrast"]), 0.0001)


func _cour_env(day: bool) -> Environment:
	var arena := auto_free(Node3D.new()) as Node3D
	var we := WorldEnvironment.new()
	we.name = "WorldEnvironment"
	we.environment = Environment.new()
	arena.add_child(we)
	var look := auto_free(ArenaLook.new()) as Node
	look.call("_dress_environment", arena)
	if day:
		look.call("_dress_day", arena, GameData.get_domain("arena_layout").get("lighting_jour", {}))
	return we.environment


func test_tonemap_data_is_agx_with_exposure_and_white() -> void:
	var t := _tonemap()
	assert_str(str(t.get("mode", ""))).is_equal("agx")
	assert_bool(t.has("exposure") and t.has("white") and t.has("agx_contrast")).is_true()


func test_cour_night_and_day_use_the_common_tonemap() -> void:
	_assert_common(_cour_env(false), "Cour nuit")
	_assert_common(_cour_env(true), "Cour jour")


func test_fonderie_uses_the_common_tonemap() -> void:
	_assert_common(FonderieLook.overcast_environment(), "Fonderie")


func test_radome_uses_the_common_tonemap_with_and_without_the_aaa_look() -> void:
	_assert_common(RadomeLook.day_environment(false), "Radôme blocage")
	var env := RadomeLook.day_environment(true)
	var look: Dictionary = GameData.get_domain("arena_radome").get("look_aaa", {})
	RadomeLook.apply_aaa(env, look, 2, {})
	ArenaGrade.apply(env, "day")
	_assert_common(env, "Radôme AAA")

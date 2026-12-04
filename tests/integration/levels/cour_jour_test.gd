extends GdUnitTestSuite
## Jour et nuit selon la carte (demande de Juan David du 2026-11-23, mission du 2026-12-02) : la carte « cour_jour »
## joue la même Cour que la nuit, éclairée en plein jour (ciel de cumulus, soleil chaud, sol sec) ; la Cour de nuit
## garde son ciel, sa lune et son sol mouillé.

const GameData := preload("res://src/core/game_data.gd")
const ArenaLook := preload("res://src/levels/arena/arena_look.gd")
const DAY_SCENE := "res://src/levels/arena/arena_jour.tscn"
const NIGHT_SCENE := "res://src/levels/arena/arena.tscn"
const DAY_SKY := "res://assets/shaders/radome/radome_sky.gdshader"
const NIGHT_SKY := "res://assets/shaders/arena_ciel.gdshader"

var arena: Node3D


func _open(path: String) -> void:
	MatchSettings.mutators = "off"
	arena = (load(path) as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _sky_shader() -> String:
	var env := (arena.get_node("WorldEnvironment") as WorldEnvironment).environment
	return ((env.sky.sky_material as ShaderMaterial).shader as Shader).resource_path


func test_day_scene_declares_the_day_court_and_plays_the_same_arena() -> void:
	await _open(DAY_SCENE)
	var waves := arena.get_node("WaveManager")
	assert_str(str(waves.call("map_id"))).is_equal("cour_jour")
	# Même arène que la Cour de nuit : carrée, sans disque du Radôme
	assert_bool((waves.get("cfg") as Dictionary).has("arena_radius")).is_false()
	assert_object(arena.get_node("ArenaLook").get_script()).is_equal(load("res://src/levels/arena/arena_look.gd"))
	assert_bool(ArenaLook.is_day_map(arena)).is_true()


func test_day_court_has_a_cloud_sky_and_a_warm_sun() -> void:
	await _open(DAY_SCENE)
	assert_bool(bool(arena.get_node("ArenaLook").get("day"))).is_true()
	assert_str(_sky_shader()).is_equal(DAY_SKY)
	var c: Dictionary = GameData.get_domain("arena_layout")["lighting_jour"]
	var sun := arena.get_node("Sun") as DirectionalLight3D
	# Soleil chaud (rouge > bleu), plus haut et plus fort que la lune ; le contre-jour ne s'affiche pas dans le ciel
	assert_float(sun.light_color.r).is_greater(sun.light_color.b)
	assert_float(sun.rotation_degrees.x).is_equal_approx(float(c["sun_rotation_deg"][0]), 0.01)
	var rim := arena.get_node("ContreJour") as DirectionalLight3D
	assert_int(rim.sky_mode).is_equal(DirectionalLight3D.SKY_MODE_LIGHT_ONLY)


func test_day_court_painted_look_uses_the_day_profile() -> void:
	await _open(DAY_SCENE)
	var look := arena.get_node("ArenaLook")
	look.set("_applied_key", "")
	look.call("apply_look")
	var c: Dictionary = GameData.get_domain("arena_layout")["lighting_peint_jour"]
	var mats: Object = arena.get_node("Terrain").get("materials")
	assert_float(float(mats.get("floor_mat").get_shader_parameter("wet_amount"))).is_equal_approx(float(c["floor_wet"]), 0.001)
	var sun := arena.get_node("Sun") as DirectionalLight3D
	assert_float(sun.light_energy).is_equal_approx(float(c["moon_energy"]), 0.001)


func test_night_court_keeps_its_night_sky_and_wet_floor() -> void:
	await _open(NIGHT_SCENE)
	assert_bool(bool(arena.get_node("ArenaLook").get("day"))).is_false()
	assert_str(_sky_shader()).is_equal(NIGHT_SKY)
	var look := arena.get_node("ArenaLook")
	look.set("_applied_key", "")
	look.call("apply_look")
	var c: Dictionary = GameData.get_domain("arena_layout")["lighting_peint"]
	var mats: Object = arena.get_node("Terrain").get("materials")
	assert_float(float(mats.get("floor_mat").get_shader_parameter("wet_amount"))).is_equal_approx(float(c["floor_wet"]), 0.001)


## Audit du 2026-12-04, point 15 : le masque radial de l'humidité est poussé dans le sol (centre mat, bible §6)
func test_court_floor_receives_the_radial_wet_mask() -> void:
	await _open(NIGHT_SCENE)
	var mask: Dictionary = GameData.get_domain("arena_layout")["floor_wet_mask"]
	var floor_mat: ShaderMaterial = arena.get_node("Terrain").get("materials").get("floor_mat")
	assert_float(float(floor_mat.get_shader_parameter("wet_center"))).is_equal_approx(float(mask["center"]), 0.0001)
	assert_float(float(floor_mat.get_shader_parameter("wet_outer"))).is_equal_approx(float(mask["outer"]), 0.0001)

extends GdUnitTestSuite
## Barres de vie d'ennemis à taille fixe à l'écran, plafonnée (fin du chantier 1 « voir son héros dans la mêlée »,
## 2026-11-23) : `health_bar_3d.screen_width` reprend le calcul du shader `health_bar.gdshader`.

const Bar := preload("res://src/ui/health_bar_3d.gd")
const CFG := {"min_px": 58.0, "max_px": 104.0, "ref_height": 1080.0, "elite_mult": 1.3}


func test_foreground_bar_is_capped() -> void:
	# Ennemi à ~3 m de la caméra : 281 px en perspective
	assert_float(Bar.screen_width(281.0, 1080.0, CFG)).is_equal(104.0)


func test_far_bar_keeps_a_readable_minimum() -> void:
	assert_float(Bar.screen_width(30.0, 1080.0, CFG)).is_equal(58.0)


func test_mid_distance_bar_keeps_perspective() -> void:
	assert_float(Bar.screen_width(80.0, 1080.0, CFG)).is_equal(80.0)


func test_bounds_follow_screen_height() -> void:
	assert_float(Bar.screen_width(600.0, 2160.0, CFG)).is_equal(208.0)
	assert_float(Bar.screen_width(10.0, 720.0, CFG)).is_equal_approx(58.0 * 720.0 / 1080.0, 0.001)


func test_elite_bounds_are_larger() -> void:
	assert_float(Bar.screen_width(281.0, 1080.0, CFG, 1.3)).is_equal_approx(135.2, 0.001)


func test_without_bounds_bar_keeps_perspective() -> void:
	assert_float(Bar.screen_width(281.0, 1080.0, {})).is_equal(281.0)


## Les bornes jouées viennent des données et laissent un écart min < max.
func test_values_come_from_feedback_json() -> void:
	var cfg := JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary
	var size: Dictionary = (cfg["hero_readability"] as Dictionary)["bar_size"]
	assert_float(float(size["min_px"])).is_greater(0.0)
	assert_float(float(size["max_px"])).is_greater(float(size["min_px"]))
	assert_float(float(size["elite_mult"])).is_greater_equal(1.0)


## Rectangle de la barre vu par une caméra (sert à l'effacer sur le héros) : largeur bornée, proportions gardées,
## bornes agrandies pour un Élite.
func test_screen_size_caps_width_and_keeps_aspect() -> void:
	# Arrange : barre seule (sans scène), réglages injectés
	var bar := auto_free(Bar.new()) as MeshInstance3D
	var quad := QuadMesh.new()
	quad.size = Vector2(1.2, 0.16)
	bar.mesh = quad
	bar.set("_size_cfg", CFG)
	var cam := auto_free(Camera3D.new()) as Camera3D
	add_child(cam)
	# Act : 281 px en perspective (premier plan)
	var size: Vector2 = bar.call("screen_size", cam, 281.0 / 1.2)
	var vh := cam.get_viewport().get_visible_rect().size.y
	# Assert
	assert_float(size.x).is_equal_approx(104.0 * vh / 1080.0, 0.01)
	assert_float(size.y / size.x).is_equal_approx(0.16 / 1.2, 0.0001)
	bar.set("_elite", true)
	var elite: Vector2 = bar.call("screen_size", cam, 400.0 / 1.2)
	assert_float(elite.x).is_equal_approx(minf(400.0, 104.0 * 1.3 * vh / 1080.0), 0.01)


func test_inverted_bounds_never_exceed_max() -> void:
	assert_float(Bar.screen_width(10.0, 1080.0, {"min_px": 120.0, "max_px": 100.0})).is_equal(100.0)

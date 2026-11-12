extends GdUnitTestSuite
## Story hud-007 (GDD HUD de combat R8) : taille 75 – 125 % et opacité 50 – 100 % bornées par hud.json ;
## mise à l'échelle autour du point d'ancrage (rien ne sort de l'écran).

const S := preload("res://src/ui/hud_scaler.gd")
const CFG := {"hud_scale_default": 1.0, "hud_scale_min": 0.75, "hud_scale_max": 1.25,
	"hud_opacity_default": 1.0, "hud_opacity_min": 0.5, "hud_opacity_max": 1.0}
const VIEW := Vector2(1920, 1080)


func test_read_clamps_to_data_bounds_and_uses_defaults() -> void:
	assert_dict(S.read({}, CFG)).is_equal({"scale": 1.0, "opacity": 1.0})
	assert_dict(S.read({"hud_scale": 2.0, "hud_opacity": 0.1}, CFG)).is_equal({"scale": 1.25, "opacity": 0.5})
	assert_dict(S.read({"hud_scale": 0.8, "hud_opacity": 0.7}, CFG)).is_equal({"scale": 0.8, "opacity": 0.7})


func test_top_left_element_grows_away_from_corner() -> void:
	var anchors := Rect2(0, 0, 0, 0)
	var pos := Vector2(40, 16)
	var pivot := S.pivot_for(anchors, pos, VIEW)
	var r := S.scaled_rect(pos, Vector2(180, 32), pivot, 1.25)
	assert_vector(r.position).is_equal(Vector2(50, 20))   # l'écart au coin grandit avec l'échelle, comme le contenu
	assert_bool(Rect2(Vector2.ZERO, VIEW).encloses(r)).is_true()


func test_bottom_center_element_stays_on_screen_at_125() -> void:
	var anchors := Rect2(0.5, 1.0, 0.0, 0.0)
	var pos := Vector2(960 - 250, 1080 - 74)
	var size := Vector2(500, 22)
	var r := S.scaled_rect(pos, size, S.pivot_for(anchors, pos, VIEW), 1.25)
	assert_float(r.get_center().x).is_equal_approx(960.0, 0.01)
	assert_float(r.end.y).is_less_equal(1080.0)
	assert_bool(Rect2(Vector2.ZERO, VIEW).encloses(r)).is_true()


func test_bottom_right_element_stays_in_corner_at_75() -> void:
	var anchors := Rect2(1.0, 1.0, 0.0, 0.0)
	var pos := Vector2(1920 - 220, 1080 - 60)
	var r := S.scaled_rect(pos, Vector2(200, 40), S.pivot_for(anchors, pos, VIEW), 0.75)
	assert_vector(r.end).is_equal(Vector2(1920 - 15, 1080 - 15))

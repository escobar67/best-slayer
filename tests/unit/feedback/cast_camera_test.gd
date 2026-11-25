extends GdUnitTestSuite
## Plan d'ultime (2026-11-25, Sévère) : la caméra se resserre pendant la préparation, est éjectée plus large que la
## normale à la frappe, puis revient exactement à la normale. Modèle pur (`cast_camera.gd`).

const CastCamera := preload("res://src/gameplay/player/cast_camera.gd")
const CFG := {"zoom_fov_deg": -12.0, "zoom_distance": -1.5, "snap_fov_deg": 10.0, "snap_distance": 1.2, "snap_s": 0.08,
	"settle_s": 0.4, "max_hold_s": 0.5}


func test_camera_tightens_during_the_windup() -> void:
	var cc: RefCounted = CastCamera.new()
	cc.begin(1.0, CFG)
	var half: Vector2 = cc.tick(0.5)
	var full: Vector2 = cc.tick(0.5)
	assert_float(half.x).is_less(0.0)
	assert_float(full.x).is_equal_approx(-12.0, 0.01)
	assert_float(full.y).is_equal_approx(-1.5, 0.01)


func test_release_snaps_wider_than_normal_then_settles_back_to_zero() -> void:
	var cc: RefCounted = CastCamera.new()
	cc.begin(1.0, CFG)
	cc.tick(1.0)
	cc.release(CFG)
	var snapped: Vector2 = cc.tick(0.08)
	assert_float(snapped.x).is_equal_approx(10.0, 0.01)
	assert_float(snapped.y).is_greater(0.0)
	var settled: Vector2 = cc.tick(0.41)
	assert_vector(settled).is_equal(Vector2.ZERO)
	assert_bool(cc.active()).is_false()


func test_missing_release_lets_the_camera_go_back_by_itself() -> void:
	var cc: RefCounted = CastCamera.new()
	cc.begin(0.5, CFG)
	for i in 120:
		cc.tick(1.0 / 60.0)
	assert_bool(cc.active()).is_false()


func test_cancel_returns_to_normal_at_once() -> void:
	var cc: RefCounted = CastCamera.new()
	cc.begin(1.0, CFG)
	cc.tick(0.6)
	cc.cancel()
	assert_vector(cc.tick(0.01)).is_equal(Vector2.ZERO)

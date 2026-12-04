extends GdUnitTestSuite
## Audit du 2026-12-04, point 34 : le kick de FOV du dash suit l'option « Secousse de l'écran » (`_motion_scale()`),
## comme les autres mouvements d'écran. Option à 0 : aucun élargissement pendant le dash.

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")

var _root: Node3D
var _previous_hero: String
var _previous_shake: Variant


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_previous_shake = Settings.gameplay.get("screen_shake", 1.0)
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	Settings.gameplay["screen_shake"] = _previous_shake
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _hero() -> CharacterBody3D:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero("fantassin")
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	await get_tree().physics_frame
	return hero


func test_dash_fov_kick_follows_the_screen_motion_option() -> void:
	var hero := await _hero()
	var kick := float(hero.get("dash_fov_kick"))
	assert_float(kick).is_greater(0.0)
	for scale: float in [1.0, 0.5, 0.0]:
		Settings.gameplay["screen_shake"] = scale
		assert_float(float(hero.call("_dash_fov_target", true))).is_equal_approx(float(hero.get("_base_fov")) + kick * scale, 0.0001)
		assert_float(float(hero.call("_dash_fov_target", false))).is_equal_approx(float(hero.get("_base_fov")), 0.0001)

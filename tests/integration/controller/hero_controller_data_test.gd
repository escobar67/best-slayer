extends GdUnitTestSuite
## Audit du 2026-12-04, point 52 : les réglages communs du héros viennent de `hero_controller.json` (movement, jump,
## dash), plus des `@export` de player.gd. Changer une valeur du domaine change celle du héros ; les valeurs lues
## par défaut égalent les anciennes (aucun changement de comportement).

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const GameData := preload("res://src/core/game_data.gd")

## Anciennes valeurs en jeu (`@export` de player.gd, `fov_rate` en dur, gravité des ennemis en dur).
const OLD := {"acceleration": 60.0, "air_control": 0.4, "turn_speed": 14.0, "jump_velocity": 8.0,
	"gravity_multiplier": 2.2, "dash_fov_kick": 12.0, "fov_lerp_k": 12.0}
const OLD_ENEMY_GRAVITY_MULT := 2.0

var _root: Node3D
var _previous_hero: String
var _saved: Dictionary


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_saved = GameData.get_domain("hero_controller")
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	GameData._domains["hero_controller"] = _saved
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


func test_changing_the_domain_changes_the_hero_values() -> void:
	var d: Dictionary = _saved.duplicate(true)
	(d["movement"] as Dictionary).merge({"acceleration": 33.0, "air_control": 0.7, "turn_speed": 9.0}, true)
	(d["jump"] as Dictionary).merge({"velocity": 10.5, "gravity_multiplier": 1.7}, true)
	(d["dash"] as Dictionary).merge({"fov_kick_deg": 5.0, "fov_lerp_k": 30.0}, true)
	GameData._domains["hero_controller"] = d
	var hero := await _hero()
	assert_float(float(hero.get("acceleration"))).is_equal_approx(33.0, 0.0001)
	assert_float(float(hero.get("air_control"))).is_equal_approx(0.7, 0.0001)
	assert_float(float(hero.get("turn_speed"))).is_equal_approx(9.0, 0.0001)
	assert_float(float(hero.get("jump_velocity"))).is_equal_approx(10.5, 0.0001)
	assert_float(float(hero.get("gravity_multiplier"))).is_equal_approx(1.7, 0.0001)
	assert_float(float(hero.get("dash_fov_kick"))).is_equal_approx(5.0, 0.0001)
	assert_float(float(hero.get("fov_lerp_k"))).is_equal_approx(30.0, 0.0001)


func test_default_data_keeps_the_old_values() -> void:
	var hero := await _hero()
	for key: String in OLD:
		assert_float(float(hero.get(key))).override_failure_message(key).is_equal_approx(float(OLD[key]), 0.0001)
	var ai: Dictionary = GameData.get_domain("enemies")["ai"]
	assert_float(float(ai.get("gravity_multiplier", -1.0))).is_equal_approx(OLD_ENEMY_GRAVITY_MULT, 0.0001)

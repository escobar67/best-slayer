extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-08 (F4) — bouclier du Bastion, avant armure et résistances. Story ia-004.

const EnemyRules := preload("res://src/gameplay/enemies/enemy_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

const FWD := Vector3(0, 0, -1)
const BASE := 10.0

var _half := 60.0
var _red := 0.8


func before_test() -> void:
	var b: Dictionary = GameData.load_json("res://assets/data/enemies.json")["types"]["bastion"]
	_half = float(b["shield_half_angle"])
	_red = float(b["shield_reduction"])


func _taken(to_source: Vector3, area := false, lowered := false) -> float:
	return BASE * EnemyRules.shield_multiplier(FWD, to_source, area, lowered, _half, _red)


func test_front_back_and_frontal_explosion_give_2_10_10() -> void:
	assert_float(_taken(Vector3(0, 0, -3))).is_equal_approx(2.0, 0.0001)
	assert_float(_taken(Vector3(0, 0, 3))).is_equal_approx(10.0, 0.0001)
	assert_float(_taken(Vector3(0, 0, -3), true)).is_equal_approx(10.0, 0.0001)


func test_sixty_degrees_is_still_front_seventy_is_not() -> void:
	var at60 := Vector3(sin(deg_to_rad(59.9)), 0, -cos(deg_to_rad(59.9)))
	var at70 := Vector3(sin(deg_to_rad(70.0)), 0, -cos(deg_to_rad(70.0)))
	assert_float(_taken(at60)).is_equal_approx(2.0, 0.0001)
	assert_float(_taken(at70)).is_equal_approx(10.0, 0.0001)


func test_lowered_shield_during_recovery_blocks_nothing() -> void:
	assert_float(_taken(Vector3(0, 0, -3), false, true)).is_equal_approx(10.0, 0.0001)


func test_height_difference_ignored() -> void:
	assert_float(_taken(Vector3(0, 5, -3))).is_equal_approx(2.0, 0.0001)

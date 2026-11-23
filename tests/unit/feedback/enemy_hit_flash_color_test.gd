extends GdUnitTestSuite
## Coup reçu par un ennemi (code couleur, chantier 2 du 2026-11-23) : le flash garde la couleur d'attaque de l'ennemi
## au lieu d'un blanc qui délavait le rouge des Faucheurs.

const Enemy := preload("res://src/gameplay/enemies/enemy_base.gd")
const RED := Color("#E0331F")
const LIGHT := Color("#FFF3DD")


func test_melee_enemy_flash_stays_red() -> void:
	var c := Enemy.hit_flash_color(RED, LIGHT, 0.35)
	assert_float(c.r).is_greater(c.g + 0.2)
	assert_float(c.r).is_greater(c.b + 0.2)


func test_tint_zero_is_attack_color_and_one_is_old_white() -> void:
	assert_object(Enemy.hit_flash_color(RED, LIGHT, 0.0)).is_equal(RED)
	assert_object(Enemy.hit_flash_color(RED, LIGHT, 1.0)).is_equal(LIGHT)


func test_flash_tint_comes_from_feedback_json() -> void:
	var cfg := JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary
	var tint := float((cfg["rim"] as Dictionary)["hit_tint"])
	assert_float(tint).is_between(0.0, 0.6)

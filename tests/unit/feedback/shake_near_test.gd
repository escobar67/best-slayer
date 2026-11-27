extends GdUnitTestSuite
## Secousse des gros impacts ennemis proches (2026-11-26) : forte au contact, nulle au rayon, en carré entre les deux.

const FeedbackService := preload("res://src/core/feedback_service.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_trauma_falls_with_the_square_of_distance() -> void:
	assert_float(FeedbackService.near_trauma(0.4, 10.0, 0.0)).is_equal_approx(0.4, 0.0001)
	assert_float(FeedbackService.near_trauma(0.4, 10.0, 5.0)).is_equal_approx(0.1, 0.0001)
	assert_float(FeedbackService.near_trauma(0.4, 10.0, 10.0)).is_equal(0.0)
	assert_float(FeedbackService.near_trauma(0.4, 0.0, 1.0)).is_equal(0.0)


func test_shipped_shakes_stay_light_under_the_hurt_shake() -> void:
	var fb: Dictionary = GameData.get_domain("feedback")
	var hurt := float((fb["shake"] as Dictionary)["hurt"])
	for kind: String in ["tank_slam", "petard_explosion"]:
		var c: Dictionary = (fb["shake_near"] as Dictionary)[kind]
		assert_float(float(c["trauma"])).is_less(hurt)   # « léger » : toujours sous la secousse d'un coup reçu

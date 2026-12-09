# Audit AAA 2026-12-09, constats 3 et 11 : un chiffre de dégâts né sur un ennemi au premier plan ne doit plus remplir
# l'écran (« 20 » de 150 px devant le héros). Sa hauteur à l'écran est plafonnée
# (feedback.json > numbers > max_height_px, pour un écran de 1080 px de haut).
extends GdUnitTestSuite

const FeedbackService := preload("res://src/core/feedback_service.gd")
const BASE_PX := 0.012
const FONT := 42


func test_far_number_keeps_its_pixel_size() -> void:
	# Arrange : 8 m de la caméra, ≈ 70 px par mètre en 1080p : 42 × 0,012 × 70 ≈ 35 px
	# Act
	var px: float = FeedbackService.capped_pixel_size(BASE_PX, FONT, 70.0, 1080.0, 56.0)
	# Assert
	assert_float(px).is_equal_approx(BASE_PX, 0.00001)


func test_near_number_is_capped_to_max_height() -> void:
	# Arrange : 1,5 m de la caméra, ≈ 400 px par mètre : 200 px sans plafond
	# Act
	var px: float = FeedbackService.capped_pixel_size(BASE_PX, FONT, 400.0, 1080.0, 56.0)
	# Assert
	assert_float(FONT * px * 400.0).is_equal_approx(56.0, 0.01)


func test_cap_scales_with_screen_height() -> void:
	# Act : écran de 720 px, plafond 56 px à 1080 → 37,3 px
	var px: float = FeedbackService.capped_pixel_size(BASE_PX, FONT, 400.0, 720.0, 56.0)
	# Assert
	assert_float(FONT * px * 400.0).is_equal_approx(56.0 * 720.0 / 1080.0, 0.01)


func test_zero_cap_disables_the_limit() -> void:
	var px: float = FeedbackService.capped_pixel_size(BASE_PX, FONT, 400.0, 1080.0, 0.0)
	assert_float(px).is_equal_approx(BASE_PX, 0.00001)


func test_cap_comes_from_data_and_is_readable() -> void:
	var cfg := (JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary)
	var cap := float((cfg["numbers"] as Dictionary).get("max_height_px", 0.0))
	assert_float(cap).is_greater_equal(40.0)
	assert_float(cap).is_less_equal(72.0)


func test_marks_cap_comes_from_data() -> void:
	var cfg := (JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary)
	var cap := float((cfg["hero_readability"] as Dictionary).get("marks_max_height_px", 0.0))
	assert_float(cap).is_greater_equal(18.0)
	assert_float(cap).is_less_equal(40.0)

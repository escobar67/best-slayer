extends GdUnitTestSuite
## Vieillissement des murs de la Fonderie (2026-12-19, « pousser le réalisme des murs ») : coulures sous la corniche et
## remontée d'humidité au pied (`fonderie_stone.gdshader`, `arena_fonderie.json > relief > stone > scan`).

const GameData := preload("res://src/core/game_data.gd")
const Decor := preload("res://src/levels/fonderie/fonderie_decor.gd")
const STONE := preload("res://assets/shaders/fonderie_stone.gdshader")


func before() -> void:
	GameData.load_all()


func _scan() -> Dictionary:
	return GameData.get_domain("arena_fonderie").get("relief", {}).get("stone", {}).get("scan", {})


func test_weathering_is_off_by_default_for_other_stone() -> void:
	# Arrange : les autres pierres qui partagent le shader gardent leur rendu
	var code := STONE.code
	# Act / Assert
	for k: String in ["streak_amount", "damp_amount"]:
		assert_bool(code.contains("uniform float %s = 0.0;" % k)).override_failure_message(k).is_true()


func test_streaks_start_under_the_wall_top() -> void:
	# Arrange
	var scan := _scan()
	# Act
	var top := float(scan.get("streak_top_m", 99.0))
	var length := float(scan.get("streak_len_m", 0.0))
	# Assert : les coulures partent de la corniche, pas du ciel, et ne touchent pas le sol
	assert_float(float(scan.get("streak_amount", 0.0))).is_between(0.05, 0.7)
	assert_float(top).is_less(Decor.WALL_TOP)
	assert_float(top - length).is_greater(float(scan.get("damp_height_m", 0.0)))


func test_rising_damp_stays_at_the_foot_of_the_wall() -> void:
	# Arrange
	var scan := _scan()
	# Act
	var h := float(scan.get("damp_height_m", 0.0))
	# Assert : au pied (bord haut irrégulier jusqu'à ×1,3), jamais à hauteur des héros entiers
	assert_float(float(scan.get("damp_amount", 0.0))).is_between(0.1, 1.0)
	assert_float(h * 1.3 + 0.06).is_less(2.0)

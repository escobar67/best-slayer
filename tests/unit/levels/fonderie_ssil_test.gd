extends GdUnitTestSuite
## Lumière indirecte à l'écran (SSIL) de La Fonderie et du Débordement : à 1,3, le rouge de la robe de Sévère rebondissait
## sur sa peau et le sol et virait au violet sous la lune (retour de Juan David, 2026-12-19). Plafond 1,0.

const GameData := preload("res://src/core/game_data.gd")


func test_ssil_does_not_paint_characters_with_their_own_colour() -> void:
	# Arrange
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var look: Dictionary = GameData.get_domain("arena_fonderie").get("lighting_peint", {})
	# Act / Assert
	assert_float(float(look.get("ssil_intensity", 0.0))).is_less_equal(1.0)

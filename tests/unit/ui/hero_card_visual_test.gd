extends GdUnitTestSuite
## Carte de héros (sélection solo et coop) : une seule carte a l'air choisie (audit visuel du 2026-12-03, axe 8 : la
## carte survolée ressemblait à la carte choisie).

const HeroCard := preload("res://src/ui/hero_card.gd")
const Orn := preload("res://src/ui/celeste_ornament.gd")


func test_hovered_card_has_no_cyan_glow_or_accent_bar() -> void:
	# Act
	var hovered := HeroCard.visual(1.0, 0.0)
	# Assert
	assert_float(float(hovered["glow"])).is_equal(0.0)
	assert_float(float(hovered["bar"])).is_equal(0.0)
	assert_float(float(hovered["shadow"])).is_equal(0.0)
	var border: Color = hovered["border"]
	assert_bool(border.is_equal_approx(Color(Orn.IVORY, border.a))).is_true()


func test_selected_card_stands_out_from_a_hovered_one() -> void:
	# Act
	var hovered := HeroCard.visual(1.0, 0.0)
	var selected := HeroCard.visual(0.0, 1.0)
	# Assert
	assert_float(float(selected["glow"])).is_equal(0.0)   # plus de halo depuis la refonte du 2026-12-14
	assert_float(float(selected["bar"])).is_equal(1.0)
	assert_float(float(selected["dim"]) - float(hovered["dim"])).is_greater(0.2)
	assert_float(float(selected["lift"])).is_greater(float(hovered["lift"]))
	assert_int(int(selected["border_width"])).is_greater(int(hovered["border_width"]))


func test_hovering_the_selected_card_changes_nothing() -> void:
	# Act / Assert
	assert_dict(HeroCard.visual(1.0, 1.0)).is_equal(HeroCard.visual(0.0, 1.0))

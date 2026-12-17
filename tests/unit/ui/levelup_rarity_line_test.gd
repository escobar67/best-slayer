extends GdUnitTestSuite
## Audit AAA 2026-12-09, lot 3 (2026-12-10) : sur une carte d'amélioration étroite, la ligne de rareté se coupait au
## milieu du nom (« SUPER » / « RARE »). Le nom de rareté et la touche restent d'un seul bloc (espaces insécables).

const LevelupCard := preload("res://src/ui/levelup_card.gd")
const NBSP := " "


func test_rarity_name_has_no_breakable_space() -> void:
	var text := LevelupCard.rarity_text(1, 3, "Super rare")
	assert_str(text).ends_with("SUPER" + NBSP + "RARE")
	assert_str(text).starts_with("[2]" + NBSP + NBSP)


## Refonte du 2026-12-14 : plus de losanges dans la ligne ; la touche et le nom restent insécables, aucune coupure.
func test_rarity_line_has_no_pips_and_no_break_point() -> void:
	var text := LevelupCard.rarity_text(0, 1, "Légendaire mythique")
	assert_int(text.count(" ")).is_equal(0)
	assert_str(text).is_equal("[1]" + NBSP + NBSP + "LÉGENDAIRE" + NBSP + "MYTHIQUE")
	assert_bool(text.contains("◆") or text.contains("◇")).is_false()

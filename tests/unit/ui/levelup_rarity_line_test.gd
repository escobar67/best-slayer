extends GdUnitTestSuite
## Audit AAA 2026-12-09, lot 3 (2026-12-10) : sur une carte d'amélioration étroite, la ligne de rareté se coupait au
## milieu du nom (« SUPER » / « RARE »). Le nom de rareté et la touche restent d'un seul bloc (espaces insécables).

const LevelupCard := preload("res://src/ui/levelup_card.gd")
const NBSP := " "


func test_rarity_name_has_no_breakable_space() -> void:
	var text := LevelupCard.rarity_text(1, 3, "Super rare")
	assert_str(text).ends_with("SUPER" + NBSP + "RARE")
	assert_str(text).starts_with("[2]" + NBSP + NBSP)


func test_only_break_point_is_between_pips_and_name() -> void:
	var text := LevelupCard.rarity_text(0, 1, "Légendaire mythique")
	# Une seule coupure possible : les deux espaces ordinaires entre les losanges et le nom.
	assert_int(text.count(" ")).is_equal(2)
	assert_str(text).contains(LevelupCard.rank_pips(1) + "  LÉGENDAIRE" + NBSP + "MYTHIQUE")

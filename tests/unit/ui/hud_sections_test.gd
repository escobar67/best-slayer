extends GdUnitTestSuite
## Tableau de bord (GDD HUD de combat R4, CA-06) : sections par rareté et ligne de graine — logique pure.

const HudModel := preload("res://src/ui/hud_model.gd")
const SeedCode := preload("res://src/core/seed_code.gd")


func _item(id: String, rarity: String) -> Dictionary:
	return {"id": id, "name": id, "rarity": rarity, "description": ""}


func test_sections_follow_rarity_order_and_count_copies() -> void:
	# Arrange : deux exemplaires d'un rare, un commun, un légendaire
	var picked := [_item("a", "rare"), _item("b", "commun"), _item("a", "rare"), _item("c", "legendaire")]
	# Act
	var sections := HudModel.rarity_sections(HudModel.group_items(picked))
	# Assert
	assert_int(sections.size()).is_equal(3)
	assert_str(sections[0]["rarity"]).is_equal("legendaire")
	assert_str(sections[1]["rarity"]).is_equal("rare")
	assert_int(sections[1]["count"]).is_equal(2)
	assert_str(sections[2]["rarity"]).is_equal("commun")


func test_no_items_gives_no_section() -> void:
	assert_array(HudModel.rarity_sections([])).is_empty()


func test_seed_line_uses_the_shareable_code() -> void:
	assert_str(HudModel.seed_line(123456789)).is_equal("Graine : %s" % SeedCode.encode(123456789))
	assert_str(HudModel.seed_line(123456789)).starts_with("Graine : BS-")

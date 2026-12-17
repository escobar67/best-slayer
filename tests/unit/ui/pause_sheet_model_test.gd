extends GdUnitTestSuite
## Couvre : écran de pause v3 (maquette validée le 2026-12-14) — bandeau des stats clés en écarts signés, objets et
## augments de kit séparés, nombres du bilan groupés par milliers.

const Model := preload("res://src/ui/pause_sheet_model.gd")


class FakeBlock:
	extends RefCounted
	var stats := {}
	func has_stat(key: StringName) -> bool:
		return stats.has(key)
	func get_stat(key: StringName) -> float:
		return float(stats[key])


func test_signed_percent_reads_gain_and_loss() -> void:
	assert_str(Model.signed_percent(1.24)).contains("+24")
	assert_str(Model.signed_percent(0.92)).contains("−8")
	assert_str(Model.signed_percent(1.0)).starts_with("0")


func test_stat_band_has_health_then_three_percent_stats() -> void:
	# Arrange
	var block := FakeBlock.new()
	block.stats = {&"damage_mult": 1.24, &"move_speed_mult": 1.1, &"skill_cooldown_mult": 0.92}
	# Act
	var band := Model.stat_band(block, 54.0, 100.0)
	# Assert
	assert_int(band.size()).is_equal(4)
	assert_str(str(band[0]["key"])).is_equal("health")
	assert_str(str(band[0]["value"])).is_equal("54")
	assert_float(float(band[0]["ratio"])).is_equal_approx(0.54, 0.001)
	assert_str(str(band[1]["value"])).contains("+24")
	assert_str(str(band[3]["value"])).contains("−8")


func test_split_items_puts_kit_augments_apart() -> void:
	# Arrange
	var common := {"id": "lame_aiguisee", "name": "Puissance brute", "rarity": "commun", "description": "+10 %"}
	var kit := {"id": "boomerang_jumeau", "name": "Boomerang Jumeau", "rarity": "epique", "description": "Une lame de plus",
		"hero": "fantassin", "kit": "skill"}
	# Act
	var split := Model.split_items([common, common, kit])
	# Assert
	assert_int((split["items"] as Array).size()).is_equal(1)
	assert_int(int(split["items"][0]["count"])).is_equal(2)
	assert_int((split["augments"] as Array).size()).is_equal(1)
	assert_str(str(split["augments"][0]["item"]["kit"])).is_equal("skill")


func test_group_digits_uses_thousand_separator() -> void:
	assert_str(Model.group_digits(18420)).is_equal("18 420")
	assert_str(Model.group_digits(412)).is_equal("412")
	assert_str(Model.group_digits(1284000)).is_equal("1 284 000")

extends GdUnitTestSuite
## Couvre : GDD Héros & compétences R8, TR-heros-004 — les objets déclarent la pièce du kit qu'ils modifient.
## Story heros-et-competences-005.

const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


func test_every_hero_item_declares_a_known_kit_piece() -> void:
	var errors := HeroKit.item_kit_errors(ItemDB.data()["items"], Roster.IDS)
	assert_array(errors).override_failure_message("\n".join(errors)).is_empty()


func test_item_without_kit_tag_is_reported() -> void:
	var errors := HeroKit.item_kit_errors([{"id": "x", "hero": "fantassin"}], Roster.IDS)
	assert_array(errors).contains(["x : objet de héros sans étiquette de pièce « kit »"])


func test_twin_boomerang_targets_fantassin_skill() -> void:
	var twin := _item("boomerang_jumeau")
	assert_str(str(twin["kit"])).is_equal("skill")
	assert_str(str(twin["hero"])).is_equal("fantassin")


func test_wide_storm_targets_fantassin_ultimate_and_only_drops_for_him() -> void:
	var storm := _item("tempete_elargie")
	assert_str(str(storm["kit"])).is_equal("ultimate")
	assert_str(str(storm["special"])).is_equal("storm_blades")
	var for_fantassin := ItemDB.items_for_hero(ItemDB.data(), "fantassin").map(func(i: Dictionary) -> String: return i["id"])
	var for_severe := ItemDB.items_for_hero(ItemDB.data(), "severe").map(func(i: Dictionary) -> String: return i["id"])
	assert_array(for_fantassin).contains(["tempete_elargie"])
	assert_array(for_severe).not_contains(["tempete_elargie"])

extends GdUnitTestSuite
## Plan multijoueur E05a ; ADR-0007 (un flux par emplacement) : les Uniques d'une offre sont tirés dans le flux de
## l'emplacement de cette offre (« loot:2 » → « uniques:2 »). Les Uniques du joueur 2 ne décalent jamais ceux du
## joueur 1, et le solo garde « uniques:1 » (test d'or).

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")

const SEED := 20261121


func after_test() -> void:
	Rng.end_match()


func test_unique_stream_follows_offer_slot() -> void:
	assert_str(ItemDB.unique_stream("loot:1")).is_equal("uniques:1")
	assert_str(ItemDB.unique_stream("loot:2")).is_equal("uniques:2")
	assert_str(ItemDB.unique_stream("loot_reroll:3")).is_equal("uniques:3")
	assert_str(ItemDB.unique_stream("test")).is_equal("uniques:1")


func test_player_two_uniques_do_not_shift_player_one_uniques() -> void:
	# Arrange : référence = premier Unique du joueur 1 sans rien d'autre
	Rng.begin_match(SEED)
	var reference := ItemDB.generate_unique("uniques:1", "fantassin")
	Rng.begin_match(SEED)
	# Act : une offre d'Uniques seulement (rareté minimale « unique ») pour le joueur 2, puis l'Unique du joueur 1
	var offer: Array = ItemDB.roll_choices(3, {}, "loot:2", "unique", 0.0, "fantassin")
	var after := ItemDB.generate_unique("uniques:1", "fantassin")
	# Assert
	assert_int(offer.filter(func(i: Dictionary) -> bool: return str(i.get("rarity", "")) == "unique").size()) \
		.is_greater(0)
	assert_str(str(after.get("name", ""))).is_equal(str(reference.get("name", "")))
	assert_dict(after.get("stats", {})).is_equal(reference.get("stats", {}))
	assert_str(str(after.get("special", ""))).is_equal(str(reference.get("special", "")))

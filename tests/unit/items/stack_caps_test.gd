extends GdUnitTestSuite
## Plafonds des effets empilables (GDD Multijoueur PVE, A2 point 4, recommandation 6) : 2 exemplaires au plus du
## Finisher explosif, du Gant de surcharge et du Vampirisme rouillé ; croissants, tessons et flammèches en plus bornés
## dans `stats.json` (6 / 10 / 4).

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Rng := preload("res://src/core/rng.gd")

const CAPPED_ITEMS := ["finisher_explosif", "gant_surcharge", "vampirisme_rouille"]
const ITEM_CAP := 2
const OFFERS := 300


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data().get("items", []):
		if str(item.get("id", "")) == id:
			return item
	return {}


func test_stackable_effects_are_capped_at_two_copies() -> void:
	for id: String in CAPPED_ITEMS:
		assert_int(int(_item(id).get("max_stacks", 0))).override_failure_message(id).is_equal(ITEM_CAP)


## Deux exemplaires possédés : l'objet n'est plus jamais proposé (LootOffer.is_maxed), sur 300 offres.
func test_capped_effect_is_never_offered_after_two_copies() -> void:
	# Arrange
	Rng.begin_match(77)
	var inventory := {}
	for id: String in CAPPED_ITEMS:
		inventory[id] = ITEM_CAP
	# Act
	var seen := 0
	for i in OFFERS:
		for item: Dictionary in ItemDB.roll_choices(3, inventory, "loot:1", "rare", 0.0, "fantassin"):
			if CAPPED_ITEMS.has(str(item.get("id", ""))):
				seen += 1
	# Assert
	assert_int(seen).is_equal(0)


## Compteurs de projectiles : la stat plafonne quel que soit le nombre de sources.
func test_projectile_counters_are_bounded() -> void:
	var block := StatCatalog.create_block()
	for i in 12:
		StatCatalog.apply_item(block, {"id": "c%d" % i, "stats": {"crescent_count_add": 1, "shard_count_add": 2,
			"ember_count_add": 1}})
	assert_float(block.get_stat(&"crescent_count_add")).is_equal(6.0)
	assert_float(block.get_stat(&"shard_count_add")).is_equal(10.0)
	assert_float(block.get_stat(&"ember_count_add")).is_equal(4.0)

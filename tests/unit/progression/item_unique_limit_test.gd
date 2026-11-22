extends GdUnitTestSuite
## Un Unique par partie et par joueur (GDD Objets & raretés R9 ; GDD Multijoueur PVE CA-13, recommandation 3) :
## `loot_items.json > unique_generator.max_per_match`, lu par `ItemDB.roll_choices` dans l'inventaire du héros.

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")
const OFFERS := 300


func before_test() -> void:
	Rng.begin_match(4242)


func _count_uniques(inventory: Dictionary, min_rarity: String) -> int:
	var n := 0
	for i in OFFERS:
		for item: Dictionary in ItemDB.roll_choices(3, inventory, "loot:1", min_rarity, 0.0, "fantassin"):
			if str(item.get("rarity", "")) == "unique":
				n += 1
	return n


## CA-13 : un Unique déjà pris → plus aucune offre n'en propose, même « épique ou mieux » (Faille, boss, Autel).
func test_no_unique_is_offered_once_one_was_taken() -> void:
	# Arrange
	var inventory := {"unique:1:1": 1, "lame_aiguisee": 2}
	# Act
	var seen := _count_uniques(inventory, "epique")
	# Assert
	assert_int(seen).is_equal(0)


## Avant la limite, les Uniques restent proposés (18 % des cartes d'une offre « épique ou mieux », GDD A2).
func test_uniques_are_still_offered_before_the_limit() -> void:
	assert_int(_count_uniques({"lame_aiguisee": 2}, "epique")).is_greater(OFFERS / 10)


## Une offre reste complète (3 cartes) quand la seule rareté permise est « unique » et que la limite est atteinte.
func test_offer_stays_full_when_only_uniques_were_allowed() -> void:
	var offer := ItemDB.roll_choices(3, {"unique:1:1": 1}, "loot:1", "unique", 0.0, "fantassin")
	assert_int(offer.size()).is_equal(3)
	assert_bool(offer.any(func(it: Dictionary) -> bool: return str(it.get("rarity", "")) == "unique")).is_false()


## Données livrées : 1 Unique par partie ; l'inventaire compte les ids « unique:<emplacement>:<n> ».
func test_shipped_limit_is_one_and_inventory_count_reads_unique_ids() -> void:
	var gen: Dictionary = ItemDB.data().get("unique_generator", {})
	assert_int(int(gen.get("max_per_match", 0))).is_equal(1)
	assert_int(ItemDB.uniques_owned({"unique:2:1": 1, "unique:2:3": 1, "frenesie": 4})).is_equal(2)

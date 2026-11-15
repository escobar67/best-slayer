extends GdUnitTestSuite
## Transformations de build (GDD Objets & raretés R14, R15, F5 ; CA-10, CA-11, CA-12).

const Transformations := preload("res://src/gameplay/items/transformations.gd")
const ItemBudget := preload("res://src/gameplay/items/item_budget.gd")
const GameData := preload("res://src/core/game_data.gd")

const CATALOG := {
	"family_labels": {"puissance": "Puissance"},
	"transformations": {
		"threshold": 3,
		"awakening_threshold": 2,
		"families": {
			"puissance": {"id": "bourreau", "name": "Bourreau", "color": "#ff3b2f", "stats": {}, "special": "finisher_blast"},
			"armure": {"id": "bastion", "name": "Bastion", "color": "#b9c6d8", "stats": {"armor": 20}, "special": ""},
		},
		"awakenings": {
			"severe": {"id": "reine", "name": "Reine", "color": "#ff6a2a", "stats": {"ember_count_add": 1}, "special": ""},
		},
	},
}


func _item(family: String) -> Dictionary:
	return {"id": "x_" + family, "family": family}


var _kit_serial := 0


func _kit(hero: String, id := "") -> Dictionary:
	_kit_serial += 1
	var kit_id := id if id != "" else "kit_%s_%d" % [hero, _kit_serial]
	return {"id": kit_id, "family": kit_id, "hero": hero, "kit": "skill"}


func test_three_items_of_a_family_reach_its_transformation() -> void:
	var picked := [_item("puissance"), _item("puissance")]
	assert_array(Transformations.reached(picked, "fantassin", CATALOG)).is_empty()
	picked.append(_item("puissance"))
	var reached := Transformations.reached(picked, "fantassin", CATALOG)
	assert_int(reached.size()).is_equal(1)
	assert_str(str(reached[0]["id"])).is_equal("bourreau")
	assert_str(str(reached[0]["kind"])).is_equal(Transformations.KIND_FAMILY)


func test_transformation_is_gained_once() -> void:
	var picked := [_item("puissance"), _item("puissance"), _item("puissance"), _item("puissance")]
	assert_int(Transformations.newly_reached(picked, "fantassin", CATALOG, []).size()).is_equal(1)
	assert_array(Transformations.newly_reached(picked, "fantassin", CATALOG, ["bourreau"])).is_empty()


func test_items_without_family_and_uniques_do_not_count() -> void:
	var picked := [{"id": "u1", "rarity": "unique"}, {"id": "u2"}, {"id": "u3"}]
	assert_dict(Transformations.family_counts(picked)).is_empty()


func test_awakening_counts_only_kit_items_of_the_hero() -> void:
	var picked := [_kit("breche"), _kit("breche"), _kit("severe")]
	assert_array(Transformations.reached(picked, "severe", CATALOG)).is_empty()
	picked.append(_kit("severe"))
	var reached := Transformations.reached(picked, "severe", CATALOG)
	assert_int(reached.size()).is_equal(1)
	assert_str(str(reached[0]["id"])).is_equal("reine")
	assert_str(str(reached[0]["kind"])).is_equal(Transformations.KIND_AWAKENING)


func test_awakening_needs_distinct_kit_items() -> void:
	var same := _kit("severe", "kit_meme")
	assert_array(Transformations.reached([same, same, same, same], "severe", CATALOG)).is_empty()
	assert_int(Transformations.reached([same, _kit("severe")], "severe", CATALOG).size()).is_equal(1)


func test_kit_items_do_not_count_for_their_own_family() -> void:
	var picked := [_kit("severe"), _kit("severe"), _kit("severe")]
	assert_dict(Transformations.family_counts(picked)).is_empty()


func test_card_progress_shows_count_then_completion_then_done() -> void:
	var item := _item("puissance")
	var p1 := Transformations.card_progress([], "fantassin", item, CATALOG)
	assert_str(str(p1["text"])).is_equal("Puissance 1/3 → Bourreau")
	assert_bool(bool(p1["completes"])).is_false()
	var p3 := Transformations.card_progress([item, item], "fantassin", item, CATALOG)
	assert_str(str(p3["text"])).is_equal("Puissance 3/3 → TRANSFORMATION : Bourreau !")
	assert_bool(bool(p3["completes"])).is_true()
	var done := Transformations.card_progress([item, item, item], "fantassin", item, CATALOG)
	assert_str(str(done["text"])).is_equal("Bourreau ✓")
	assert_dict(Transformations.card_progress([], "fantassin", {"id": "sans_famille"}, CATALOG)).is_empty()


func test_source_is_prefixed() -> void:
	assert_str(Transformations.source({"id": "bourreau"})).is_equal("transfo:bourreau")


## CA-12 / F5 : chaque transformation et chaque Éveil des données valent entre un super rare et un épique.
func test_data_transformations_cost_between_super_rare_and_epic() -> void:
	var catalog := GameData.load_json("res://assets/data/loot_items.json")
	var budget: Dictionary = catalog["budget"]
	var tolerance := float(budget["tolerance"])
	var low := ItemBudget.target("super_rare", budget) * (1.0 - tolerance)
	var high := ItemBudget.target("epique", budget) * (1.0 + tolerance)
	var cfg: Dictionary = catalog["transformations"]
	var all: Array = (cfg["families"] as Dictionary).values() + (cfg["awakenings"] as Dictionary).values()
	assert_int(all.size()).is_equal(10)
	for t: Dictionary in all:
		var pts := ItemBudget.points(t, budget)
		assert_float(pts).override_failure_message("%s vaut %.2f points (F5 : %.2f à %.2f)" % [t["id"], pts, low, high]) \
			.is_between(low, high)


## Toutes les familles d'objets génériques ont une transformation, chaque héros jouable a son Éveil.
func test_data_covers_families_and_heroes() -> void:
	var catalog := GameData.load_json("res://assets/data/loot_items.json")
	var cfg: Dictionary = catalog["transformations"]
	for item: Dictionary in catalog["items"]:
		if item.has("family") and not item.has("hero"):
			assert_bool((cfg["families"] as Dictionary).has(item["family"])) \
				.override_failure_message("famille sans transformation : %s" % item["family"]).is_true()
	for hero in ["fantassin", "severe", "breche", "demain_9"]:
		assert_bool((cfg["awakenings"] as Dictionary).has(hero)).is_true()

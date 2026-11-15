extends GdUnitTestSuite
## Affinité par héros dans les offres (GDD Objets & raretés R13, F6 ; CA-13).

const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")


func test_weight_defaults_to_one_and_is_clamped() -> void:
	var aff := {"armure": 9.0, "cadence": 0.0, "vitalite": 1.6}
	assert_float(LootOffer.affinity_weight({"family": "armure"}, aff)).is_equal(LootOffer.AFFINITY_MAX)
	assert_float(LootOffer.affinity_weight({"family": "cadence"}, aff)).is_equal(LootOffer.AFFINITY_MIN)
	assert_float(LootOffer.affinity_weight({"family": "vitalite"}, aff)).is_equal_approx(1.6, 0.0001)
	assert_float(LootOffer.affinity_weight({"family": "puissance"}, aff)).is_equal(1.0)
	assert_float(LootOffer.affinity_weight({"id": "sans_famille"}, aff)).is_equal(1.0)


func test_same_seed_gives_same_offers() -> void:
	Rng.begin_match(4242)
	var a: Array = []
	for i in 20:
		a.append(ItemDB.roll_choices(3, {}, "loot:1", "", 0.0, "breche").map(func(it: Dictionary) -> String: return str(it["id"])))
	Rng.begin_match(4242)
	var b: Array = []
	for i in 20:
		b.append(ItemDB.roll_choices(3, {}, "loot:1", "", 0.0, "breche").map(func(it: Dictionary) -> String: return str(it["id"])))
	assert_array(a).is_equal(b)


func _family_share(hero: String, family: String, offers: int) -> float:
	Rng.begin_match(777)
	var hits := 0
	var total := 0
	for i in offers:
		for item: Dictionary in ItemDB.roll_choices(3, {}, "loot:1", "", 0.0, hero):
			total += 1
			if str(item.get("family", "")) == family:
				hits += 1
	return float(hits) / float(maxi(total, 1))


## Brèche (Rempart) voit nettement plus d'armure que Sévère (Arcaniste) ; Sévère plus de canalisation.
func test_offers_follow_hero_affinity() -> void:
	var breche_armor := _family_share("breche", "armure", 600)
	var severe_armor := _family_share("severe", "armure", 600)
	assert_float(breche_armor).is_greater(severe_armor * 2.0)
	var severe_skill := _family_share("severe", "canalisation", 600)
	var breche_skill := _family_share("breche", "canalisation", 600)
	assert_float(severe_skill).is_greater(breche_skill * 1.3)


func test_each_playable_hero_has_affinities_for_every_generic_family() -> void:
	var data := ItemDB.data()
	var families := {}
	for item: Dictionary in data["items"]:
		if item.has("family") and not item.has("hero"):
			families[item["family"]] = true
	for hero in ["fantassin", "severe", "breche", "demain_9"]:
		var aff: Dictionary = (data["hero_affinity"] as Dictionary)[hero]
		for family: String in families:
			assert_bool(aff.has(family)).override_failure_message("%s : %s" % [hero, family]).is_true()

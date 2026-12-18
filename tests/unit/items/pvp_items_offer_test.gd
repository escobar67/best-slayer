extends GdUnitTestSuite
## Carte spéciale PvP des offres de niveau (GDD multijoueur-pvp D4 ; audit objets PvP du 2026-12-13 §2.3) :
## PvE inchangé, 3e carte spéciale en PvP, exemplaires respectés, déterminisme à graine égale.

const PvpItems := preload("res://src/gameplay/items/pvp_items.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const SEED := 4242


func _base_offer() -> Array:
	return [{"id": "a", "rarity": "commun"}, {"id": "b", "rarity": "rare"}, {"id": "c", "rarity": "commun"}]


## Catalogue d'essai : deux objets, l'un commun à 2 exemplaires, l'autre rare à 1.
func _fixture() -> Dictionary:
	return {"offer": {"slot_index": 2, "rarity_weights": {"commun": 50, "rare": 35, "super_rare": 15}},
		"items": {
			"x_commun": {"name": "X", "description": "Effet X.", "rarity": "commun", "copies": 2, "enabled": true},
			"y_rare": {"name": "Y", "description": "Effet Y.", "rarity": "rare", "copies": 1, "enabled": true},
			"z_off": {"name": "Z", "description": "Effet Z.", "rarity": "super_rare", "copies": 1, "enabled": false},
		}}


func test_pve_offer_is_unchanged_and_draws_nothing() -> void:
	var rng := GameRng.new(SEED)
	var before := rng.get_state()
	var offer := _base_offer()
	assert_array(PvpItems.adjust_offer("solo", false, rng, offer, {}, {}, _fixture())).is_equal(offer)
	assert_array(PvpItems.adjust_offer("coop", false, rng, offer, {}, {}, _fixture())).is_equal(offer)
	assert_int(rng.get_state()).is_equal(before)


func test_boss_reward_in_pvp_is_unchanged() -> void:
	var offer := _base_offer()
	assert_array(PvpItems.adjust_offer("pvp", true, GameRng.new(SEED), offer, {}, {}, _fixture())).is_equal(offer)


func test_pvp_offer_third_card_is_a_special_item() -> void:
	var out := PvpItems.adjust_offer("pvp", false, GameRng.new(SEED), _base_offer(), {}, {}, _fixture())
	assert_int(out.size()).is_equal(3)
	assert_str(str(out[0]["id"])).is_equal("a")
	assert_str(str(out[1]["id"])).is_equal("b")
	var card: Dictionary = out[2]
	assert_bool(bool(card.get("pvp", false))).is_true()
	assert_str(str(card["special"])).is_equal(str(card["id"]))
	assert_array(["x_commun", "y_rare"]).contains([str(card["id"])])
	assert_str(str(card["description"])).is_not_empty()


func test_disabled_item_is_never_offered() -> void:
	for s in 40:
		var card := PvpItems.draw_special(GameRng.new(s), _fixture(), {})
		assert_str(str(card["id"])).is_not_equal("z_off")


func test_copies_are_respected() -> void:
	# x_commun possédé 2 fois (max), y_rare 0 : seul y_rare peut sortir
	for s in 30:
		var card := PvpItems.draw_special(GameRng.new(s), _fixture(), {"x_commun": 2})
		assert_str(str(card["id"])).is_equal("y_rare")
	assert_int(int(PvpItems.card(_fixture(), "x_commun")["max_stacks"])).is_equal(2)


func test_all_maxed_keeps_the_pve_card() -> void:
	var offer := _base_offer()
	var out := PvpItems.adjust_offer("pvp", false, GameRng.new(SEED), offer, {"x_commun": 2, "y_rare": 1}, {}, _fixture())
	assert_array(out).is_equal(offer)


func test_same_seed_gives_same_cards() -> void:
	var a: Array = []
	var b: Array = []
	var ra := GameRng.new(SEED)
	var rb := GameRng.new(SEED)
	for i in 10:
		a.append(str(PvpItems.draw_special(ra, _fixture(), {})["id"]))
		b.append(str(PvpItems.draw_special(rb, _fixture(), {})["id"]))
	assert_array(a).is_equal(b)


func test_rarity_without_item_has_no_weight() -> void:
	# Seul le rare est disponible : 100 % des tirages le donnent, même si le commun pèse plus
	var cat := _fixture()
	for s in 20:
		assert_str(str(PvpItems.draw_special(GameRng.new(s), cat, {"x_commun": 2})["rarity"])).is_equal("rare")


func test_team_item_needs_an_ally() -> void:
	var cat := {"offer": {"rarity_weights": {"rare": 1}}, "items": {
		"bouclier_dernier_coup": {"rarity": "rare", "copies": 1, "enabled": true, "requires_team": 2}}}
	assert_bool(PvpItems.draw_special(GameRng.new(1), cat, {}, [], {"team_size": 1}).is_empty()).is_true()
	assert_bool(PvpItems.draw_special(GameRng.new(1), cat, {}, [], {"team_size": 2}).is_empty()).is_false()


func test_real_catalog_offers_only_enabled_items_with_text() -> void:
	var cat := PvpItems.catalog()
	for id in PvpItems.offerable_ids(cat, {"team_size": 2}):
		var card := PvpItems.card(cat, id)
		assert_str(str(card["name"])).is_not_empty()
		assert_str(str(card["description"])).override_failure_message(id).is_not_empty()
		assert_bool(bool((cat["items"][id] as Dictionary).get("enabled", false))).is_true()


func test_special_card_counts_through_hero_specials() -> void:
	# La carte prise passe par HeroItems.add : `special` = id → special_count(id) = exemplaires
	var card := PvpItems.card(PvpItems.catalog(), "pacte_sang")
	assert_str(str(card["special"])).is_equal("pacte_sang")
	assert_dict(card["stats"]).is_empty()

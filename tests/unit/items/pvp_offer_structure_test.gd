extends GdUnitTestSuite
## Offre de niveau PvP structurée (audit `pvp-equilibrage-objets-rancune-2026-12-13.md` §2.1 à 2.4 ; GDD multijoueur-pvp
## D4) : attaque + défense + spéciale, raretés ≤ super rare, plafonds cumulés, augment de kit, protections, déterminisme.

const PvpItems := preload("res://src/gameplay/items/pvp_items.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const SEEDS := 60
const PVP_RARITIES: Array[String] = ["commun", "rare", "super_rare"]


## Catalogue d'essai : 3 cartes d'attaque, 3 de défense, 2 objets spéciaux.
func _cat() -> Dictionary:
	return {"offer": {"slot_index": 2, "rarity_weights": {"commun": 50, "rare": 35, "super_rare": 15},
			"special_fallback_after": 2, "kit_max_rarity": "super_rare"},
		"base_caps": {"_doc": "essai", "damage_mult": 0.3, "armor": 30},
		"base_cards": [
			_base("puissance_commun_pvp", "commun", "attaque", {"damage_mult": 0.1}),
			_base("puissance_rare_pvp", "rare", "attaque", {"damage_mult": 0.2}),
			_base("armure_commun_pvp", "commun", "defense", {"armor": 15}),
			_base("armure_rare_pvp", "rare", "defense", {"armor": 27}),
			_base("puissance_super_rare_pvp", "super_rare", "attaque", {"damage_mult": 0.3}),
			_base("vitesse_rare_pvp", "rare", "defense", {"move_speed_mult": 0.12}),
		],
		"items": {
			"x_commun": {"name": "X", "description": "Effet X.", "rarity": "commun", "copies": 1, "enabled": true},
			"y_rare": {"name": "Y", "description": "Effet Y.", "rarity": "rare", "copies": 1, "enabled": true},
		}}


func _base(id: String, rarity: String, slot: String, stats: Dictionary) -> Dictionary:
	return {"id": id, "name": id, "rarity": rarity, "description": id, "stats": stats, "family": "f",
		"pvp_slot": slot, "pvp_base": true}


func _slots(items: Array) -> Array:
	return items.map(func(it: Dictionary) -> String:
		return "special" if bool(it.get("pvp", false)) else str(it.get("pvp_slot", "kit")))


func test_pvp_level_offer_is_attack_defense_special() -> void:
	for s in SEEDS:
		# Act
		var out := PvpItems.roll_level_offer(GameRng.new(s), {}, [], {}, _cat())
		# Assert
		assert_array(_slots(out["items"])).is_equal(["attaque", "defense", "special"])
		assert_bool(bool(out["special"])).is_true()


func test_real_catalog_offer_never_above_super_rare() -> void:
	var cat := PvpItems.catalog()
	for s in SEEDS:
		var out := PvpItems.roll_level_offer(GameRng.new(s), {}, [], {"team_size": 2,
			"pity_misses": 5, "pity_after": 3, "special_misses": 4}, cat)
		assert_int((out["items"] as Array).size()).is_equal(3)
		for it: Dictionary in out["items"]:
			assert_array(PVP_RARITIES).contains([str(it["rarity"])])
			assert_bool(str(it.get("special", "")) != "" or str(it["id"]).ends_with("_pvp")).is_true()


func test_real_base_cards_have_spec_values() -> void:
	# Audit §2.4 : valeurs exactes de quelques cartes (bornes du tableau)
	var by_id := {}
	for c: Dictionary in PvpItems.base_cards(PvpItems.catalog()):
		by_id[c["id"]] = c
	assert_float(float(by_id["puissance_super_rare_pvp"]["stats"]["damage_mult"])).is_equal_approx(0.3, 0.0001)
	assert_float(float(by_id["recharge_super_rare_pvp"]["stats"]["skill_cooldown_mult"])).is_equal_approx(-0.28, 0.0001)
	assert_float(float(by_id["vitesse_rare_pvp"]["stats"]["move_speed_mult"])).is_equal_approx(0.12, 0.0001)
	assert_float(float(by_id["reflexes_rare_pvp"]["stats"]["dash_cooldown_mult"])).is_equal_approx(-0.15, 0.0001)
	assert_bool(by_id.has("precision_super_rare_pvp")).is_false()
	assert_float(float(PvpItems.base_caps(PvpItems.catalog())["damage_mult"])).is_equal_approx(0.9, 0.0001)


func test_capped_stat_is_never_offered() -> void:
	# Arrange : dégâts au plafond (0,1 + 0,2 = 0,3)
	var picked := [_base("puissance_commun_pvp", "commun", "attaque", {"damage_mult": 0.1}),
		_base("puissance_rare_pvp", "rare", "attaque", {"damage_mult": 0.2})]
	for s in SEEDS:
		# Act
		var out := PvpItems.roll_level_offer(GameRng.new(s), {}, picked, {}, _cat())
		# Assert : aucune carte de dégâts, l'attaque manquante est remplacée par une autre carte de base
		for it: Dictionary in out["items"]:
			assert_bool((it.get("stats", {}) as Dictionary).has("damage_mult")).is_false()


func test_taking_a_card_never_exceeds_the_cap() -> void:
	# Arrange : 15 d'armure déjà prise, plafond 30
	var picked := [_base("armure_commun_pvp", "commun", "defense", {"armor": 15})]
	# Act
	var out := PvpItems.clamp_to_caps(_base("armure_rare_pvp", "rare", "defense", {"armor": 27}), picked, _cat())
	# Assert
	assert_float(float(out["stats"]["armor"])).is_equal_approx(15.0, 0.0001)
	var pve := {"id": "lame_aiguisee", "stats": {"damage_mult": 0.5}}
	assert_dict(PvpItems.clamp_to_caps(pve, picked, _cat())).is_equal(pve)


func test_negative_cap_clamps_reductions() -> void:
	var cat := {"base_caps": {"skill_cooldown_mult": -0.45}}
	var picked := [_base("a", "rare", "attaque", {"skill_cooldown_mult": -0.28})]
	var out := PvpItems.clamp_to_caps(_base("b", "rare", "attaque", {"skill_cooldown_mult": -0.28}), picked, cat)
	assert_float(float(out["stats"]["skill_cooldown_mult"])).is_equal_approx(-0.17, 0.0001)


func test_kit_augment_never_replaces_the_special() -> void:
	# Arrange : augment de kit commun et rare, chance 1
	var kit := [{"id": "kit_c", "rarity": "commun", "hero": "h", "kit": "k"},
		{"id": "kit_r", "rarity": "rare", "hero": "h", "kit": "k"}]
	var replaced := 0
	for s in SEEDS:
		# Act
		var items: Array = PvpItems.roll_level_offer(GameRng.new(s), {}, [], {"kit_items": kit, "kit_chance": 1.0},
			_cat())["items"]
		# Assert : la spéciale reste en 3e place ; l'augment a la rareté de la carte remplacée
		assert_bool(bool((items[2] as Dictionary).get("pvp", false))).is_true()
		for i in 2:
			if str(items[i].get("id", "")).begins_with("kit_"):
				replaced += 1
				assert_str(str(items[i]["rarity"])).is_not_equal("super_rare")
	assert_int(replaced).is_equal(SEEDS)


func test_kit_augment_above_super_rare_is_never_offered() -> void:
	var kit := [{"id": "kit_e", "rarity": "epique", "hero": "h", "kit": "k"}]
	for s in SEEDS:
		var items: Array = PvpItems.roll_level_offer(GameRng.new(s), {}, [], {"kit_items": kit, "kit_chance": 1.0},
			_cat())["items"]
		for it: Dictionary in items:
			assert_str(str(it.get("id", ""))).is_not_equal("kit_e")


func test_pity_makes_attack_card_at_least_rare() -> void:
	for s in SEEDS:
		var items: Array = PvpItems.roll_level_offer(GameRng.new(s), {}, [], {"pity_misses": 3, "pity_after": 3},
			_cat())["items"]
		assert_str(str(items[0]["pvp_slot"])).is_equal("attaque")
		assert_str(str(items[0]["rarity"])).is_not_equal("commun")


func test_no_special_available_gives_base_card_then_bumped_rarity() -> void:
	var owned := {"x_commun": 1, "y_rare": 1}
	var commons := 0
	for s in SEEDS:
		# Act : 1re offre sans spéciale (rareté tirée), puis 2e (rareté +1 : jamais commune)
		var first := PvpItems.roll_level_offer(GameRng.new(s), owned, [], {"special_misses": 0}, _cat())
		var second := PvpItems.roll_level_offer(GameRng.new(s), owned, [], {"special_misses": 1}, _cat())
		# Assert
		assert_bool(bool(first["special"])).is_false()
		assert_int((first["items"] as Array).size()).is_equal(3)
		assert_bool(bool((second["items"][2] as Dictionary).get("pvp_base", false))).is_true()
		assert_str(str(second["items"][2]["rarity"])).is_not_equal("commun")
		if str(first["items"][2]["rarity"]) == "commun":
			commons += 1
	assert_int(commons).is_greater(0)


func test_same_seed_gives_same_pvp_offer() -> void:
	var a: Array = []
	var b: Array = []
	var ra := GameRng.new(4242)
	var rb := GameRng.new(4242)
	for i in 15:
		a.append((PvpItems.roll_level_offer(ra, {}, [], {}, PvpItems.catalog())["items"] as Array).map(
			func(it: Dictionary) -> String: return str(it["id"])))
		b.append((PvpItems.roll_level_offer(rb, {}, [], {}, PvpItems.catalog())["items"] as Array).map(
			func(it: Dictionary) -> String: return str(it["id"])))
	assert_array(a).is_equal(b)


func test_pve_offers_never_contain_pvp_base_cards() -> void:
	# PvE : chemin `ItemDB.roll_choices` inchangé, même graine → même offre, aucune carte `_pvp`
	Rng.begin_match(4242)
	var a: Array = []
	for i in 30:
		a.append(ItemDB.roll_choices(3, {}, "loot:1", "", 0.0, "fantassin").map(func(it: Dictionary) -> String: return str(it["id"])))
	Rng.begin_match(4242)
	var b: Array = []
	for i in 30:
		b.append(ItemDB.roll_choices(3, {}, "loot:1", "", 0.0, "fantassin").map(func(it: Dictionary) -> String: return str(it["id"])))
	assert_array(a).is_equal(b)
	for offer: Array in a:
		for id: String in offer:
			assert_bool(id.ends_with("_pvp")).is_false()


func test_duel_crit_is_one_and_a_half_instead_of_two() -> void:
	assert_float(PvpHeroCombat.duel_crit_damage(2.0, {"crit_damage_ratio": 0.5})).is_equal_approx(1.5, 0.0001)
	assert_float(PvpHeroCombat.duel_crit_damage(2.0, {"crit_damage_ratio": 1.0})).is_equal_approx(2.0, 0.0001)
	assert_float(float(GameData.get_domain("pvp")["combat"]["crit_damage_ratio"])).is_equal_approx(0.5, 0.0001)


## Manches de la Faille (revue AAA 2026-12-21) : rareté imposée pour tous ; ici « rare » pour les 3 cartes de chaque tirage.
func test_forced_rank_gives_every_card_that_rarity_when_available() -> void:
	for s in SEEDS:
		# Act
		var out := PvpItems.roll_level_offer(GameRng.new(s), {}, [], {"rank": 1}, _cat())
		# Assert
		for it: Dictionary in out["items"]:
			assert_str(str(it["rarity"])).is_equal("rare")


func test_forced_rank_falls_back_to_the_nearest_rarity() -> void:
	for s in SEEDS:
		var out := PvpItems.roll_level_offer(GameRng.new(s), {}, [], {"rank": 2}, _cat())
		var rarities: Array = (out["items"] as Array).map(func(it: Dictionary) -> String: return str(it["rarity"]))
		# seule l'attaque a une super rare ; la défense et la spéciale prennent la plus proche (rare)
		assert_str(str(rarities[0])).is_equal("super_rare")
		assert_str(str(rarities[1])).is_equal("rare")
		assert_str(str(rarities[2])).is_equal("rare")

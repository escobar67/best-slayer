extends GdUnitTestSuite
## Enchantement d'objets — règles pures et état dans RunForge (GDD Artisanat d'objets n° 19, R3, F3, CA-04).

const Enchantments := preload("res://src/gameplay/items/enchantments.gd")
const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")


## Données de test : deux enchantements, coût 1 sève + 30 or, puissance par rareté.
func _cfg() -> Dictionary:
	return {"cost": {"sap": 1, "gold": 30}, "choices": 3,
		"rarity_power": {"commun": 1.0, "rare": 2.0, "legendaire": 5.0},
		"list": {"a": {"label": "A", "stats": {"damage_mult": 0.05}, "weight": 5},
			"b": {"label": "B", "stats": {"armor": 7}, "weight": 5}}}


func test_shipped_bonus_has_the_same_strength_at_every_rarity() -> void:
	# R3 révisée : plus de multiplicateur par rareté dans les données livrées
	var cfg := Enchantments.config()
	assert_bool(cfg.has("rarity_power")).is_false()
	for rarity: String in ["commun", "rare", "super_rare", "epique", "legendaire", "unique"]:
		assert_float(float(Enchantments.scaled_stats("fil_astre", rarity, cfg)["damage_mult"])).is_equal_approx(
			float(cfg["list"]["fil_astre"]["stats"]["damage_mult"]), 0.0001)


func test_a_rarity_power_in_the_data_still_multiplies_the_bonus() -> void:
	# Réglage gardé possible : des données qui redéfinissent rarity_power le multiplient
	assert_float(float(Enchantments.scaled_stats("a", "commun", _cfg())["damage_mult"])).is_equal_approx(0.05, 0.0001)
	assert_float(float(Enchantments.scaled_stats("a", "rare", _cfg())["damage_mult"])).is_equal_approx(0.10, 0.0001)
	assert_float(float(Enchantments.scaled_stats("b", "legendaire", _cfg())["armor"])).is_equal_approx(35.0, 0.0001)
	# rareté inconnue : ×1, enchantement inconnu : aucune stat
	assert_float(float(Enchantments.scaled_stats("a", "mystere", _cfg())["damage_mult"])).is_equal_approx(0.05, 0.0001)
	assert_dict(Enchantments.scaled_stats("zz", "rare", _cfg())).is_empty()


func test_draw_gives_distinct_choices_and_the_same_seed_gives_the_same_choices() -> void:
	var cfg := Enchantments.config()
	var first := Enchantments.draw(GameRng.new(1234), cfg)
	assert_int(first.size()).is_equal(int(cfg["choices"]))
	var unique := {}
	for id in first:
		unique[id] = true
		assert_bool((cfg["list"] as Dictionary).has(id)).is_true()
	assert_int(unique.size()).is_equal(first.size())
	assert_array(Enchantments.draw(GameRng.new(1234), cfg)).is_equal(first)   # CA-04
	# catalogue plus petit que le nombre de propositions : tout le catalogue, sans doublon
	assert_int(Enchantments.draw(GameRng.new(7), _cfg()).size()).is_equal(2)


func test_a_power_with_a_family_gets_its_family_bonuses_in_data_order() -> void:
	var cfg := _cfg()
	cfg["families"] = {"puissance": ["b", "a", "inconnu"]}
	assert_array(Enchantments.draw(GameRng.new(1), cfg, "puissance")).is_equal(["b", "a"])
	assert_array(Enchantments.draw(GameRng.new(2), cfg, "puissance")).is_equal(["b", "a"])   # pas de hasard
	# famille sans liste (carte de kit) : tirage dans fallback
	cfg["fallback"] = ["a"]
	assert_array(Enchantments.draw(GameRng.new(1), cfg, "ram_wave_mult")).is_equal(["a"])


func test_shipped_families_offer_three_distinct_known_bonuses() -> void:
	var cfg := Enchantments.config()
	var families: Dictionary = cfg["families"]
	for family: String in ["puissance", "cadence", "vitalite", "armure", "canalisation", "recharge"]:
		var ids := Enchantments.family_choices(family, cfg)
		assert_int(ids.size()).is_equal(3)
		assert_int(ids.size()).is_equal((families[family] as Array).size())   # aucun id inconnu ni doublon
	for id: Variant in cfg["fallback"]:
		assert_bool((cfg["list"] as Dictionary).has(str(id))).is_true()
	assert_dict(Enchantments.cost(cfg)).is_equal({"sap": 1})


func test_refusal_order_owned_then_already_enchanted_then_offered() -> void:
	assert_str(Enchantments.refusal("x", "a", {}, {}, ["a"])).is_equal(Enchantments.REFUSAL_NOT_OWNED)
	assert_str(Enchantments.refusal("x", "a", {"x": 1}, {"x": {"id": "b"}}, ["a"])).is_equal(Enchantments.REFUSAL_ENCHANTED)
	assert_str(Enchantments.refusal("x", "c", {"x": 1}, {}, ["a", "b"])).is_equal(Enchantments.REFUSAL_NOT_OFFERED)
	assert_str(Enchantments.refusal("x", "a", {"x": 2}, {}, ["a", "b"])).is_empty()


func test_shipped_enchants_use_known_item_stats_and_cost_sap() -> void:
	var cfg := Enchantments.config()
	assert_int(int(Enchantments.cost(cfg).get("sap", 0))).is_greater(0)
	for id: String in Enchantments.catalog(cfg):
		var entry: Dictionary = Enchantments.catalog(cfg)[id]
		assert_str(str(entry.get("label", ""))).is_not_empty()
		assert_int(int(entry.get("weight", 0))).is_greater(0)
		for key: String in entry.get("stats", {}):
			assert_dict(StatCatalog.item_target(key)).is_not_empty()


func test_forge_keeps_the_offer_pays_and_applies_the_enchant_under_its_own_source() -> void:
	var forge := RunForge.new()
	forge.wallet.set_amount("sap", 1)
	forge.wallet.set_amount("gold", 30)
	var owned := {"lame_aiguisee": 1}
	var choices := forge.enchant_choices("lame_aiguisee", GameRng.new(99))
	assert_int(choices.size()).is_equal(3)
	# rouvrir l'écran ne relance pas : mêmes propositions, même avec un autre flux
	assert_array(forge.enchant_choices("lame_aiguisee", GameRng.new(5))).is_equal(choices)
	assert_str(forge.enchant_refusal("lame_aiguisee", "inconnu", owned)).is_equal(Enchantments.REFUSAL_NOT_OFFERED)
	var id := str(choices[0])
	assert_str(forge.enchant("lame_aiguisee", id, "rare", owned)).is_empty()
	assert_int(forge.wallet.amount("sap")).is_equal(0)
	assert_int(forge.wallet.amount("gold")).is_equal(30)   # 1 sève seulement : l'or n'est pas pris
	assert_array(forge.enchant_choices("lame_aiguisee", GameRng.new(99))).is_empty()
	assert_str(forge.enchant_refusal("lame_aiguisee", id, owned)).is_equal(Enchantments.REFUSAL_ENCHANTED)
	var block := StatCatalog.create_block()
	var stats := Enchantments.scaled_stats(id, "rare")
	var key: String = stats.keys()[0]
	var stat := StringName(str(StatCatalog.item_target(key)["stat"]))
	var before: float = block.get_stat(stat)
	forge.apply(block, "fantassin")
	forge.apply(block, "fantassin")   # réappliquer ne double pas l'effet
	assert_bool(absf(block.get_stat(stat) - before) > 0.00001).is_true()
	var after: float = block.get_stat(stat)
	block.remove_source(Enchantments.SOURCE_PREFIX + "lame_aiguisee")
	assert_float(block.get_stat(stat)).is_equal_approx(before, 0.00001)
	forge.apply(block, "fantassin")
	assert_float(block.get_stat(stat)).is_equal_approx(after, 0.00001)


func test_enchant_without_sap_is_refused_and_nothing_is_paid() -> void:
	var forge := RunForge.new()
	forge.wallet.set_amount("gold", 500)
	forge.wallet.set_amount("sap", 0)
	var choices := forge.enchant_choices("x", GameRng.new(1))
	assert_str(forge.enchant("x", str(choices[0]), "commun", {"x": 1})).is_equal(RunForge.REFUSAL_COST)
	assert_int(forge.wallet.amount("gold")).is_equal(500)
	assert_dict(forge.enchants).is_empty()


func test_snapshot_and_restore_keep_enchants_and_pending_offers() -> void:
	var forge := RunForge.new()
	forge.wallet.set_amount("sap", 2)
	forge.wallet.set_amount("gold", 100)
	var first := forge.enchant_choices("x", GameRng.new(3))
	forge.enchant("x", str(first[1]), "epique", {"x": 1, "y": 1})
	var pending := forge.enchant_choices("y", GameRng.new(4))
	var saved := forge.snapshot()
	var other := RunForge.new()
	other.restore(saved)
	assert_dict(other.enchants).is_equal({"x": {"id": str(first[1]), "rarity": "epique"}})
	assert_array(other.enchant_choices("y", GameRng.new(77))).is_equal(pending)
	# enchantement retiré des données entre deux versions : ignoré à la reprise
	saved["enchants"] = {"z": {"id": "disparu", "rarity": "rare"}}
	other.restore(saved)
	assert_dict(other.enchants).is_empty()

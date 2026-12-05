extends GdUnitTestSuite
## Couvre : GDD Héros & compétences R8 (augments de kit) — règles pures des augments du 2026-11-12 :
## armure → puissance (Brèche), armure gagnée en garde, cibles des flammèches et éventail de tessons (Sévère),
## carte de kit dans les offres (GDD Objets & raretés F2 bis).

const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const KitBolts := preload("res://src/gameplay/player/kit_bolts.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const GameRngScript := preload("res://src/core/game_rng.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const ItemBudget := preload("res://src/gameplay/items/item_budget.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const LevelupModel := preload("res://src/ui/levelup_model.gd")
const RustMarks := preload("res://src/gameplay/player/rust_marks.gd")

const RATE := 0.005
const CAP := 0.4
const KIT_PIECES := ["attack", "skill", "ultimate", "passive"]
## Sévère : « Braise royale » est jouable depuis l'audit des héros du 2026-12-05, mais n'a pas encore d'augment de passif.
const PIECES_WITHOUT_AUGMENT := {"severe": ["passive"]}


func test_armor_power_grows_with_bonus_armor_then_caps() -> void:
	assert_float(HeroKit.armor_power(0.0, RATE, CAP)).is_equal(0.0)
	assert_float(HeroKit.armor_power(40.0, RATE, CAP)).is_equal_approx(0.2, 0.0001)
	assert_float(HeroKit.armor_power(500.0, RATE, CAP)).is_equal_approx(CAP, 0.0001)


func test_armor_power_ignores_armor_below_the_hero_base() -> void:
	assert_float(HeroKit.armor_power(-12.0, RATE, CAP)).is_equal(0.0)


func test_armor_power_scale_raises_rate_and_cap_together() -> void:
	assert_float(HeroKit.armor_power(40.0, RATE, CAP, 1.3)).is_equal_approx(0.26, 0.0001)
	assert_float(HeroKit.armor_power(500.0, RATE, CAP, 1.3)).is_equal_approx(0.52, 0.0001)


func test_armor_power_scale_below_one_never_weakens_the_passive() -> void:
	assert_float(HeroKit.armor_power(40.0, RATE, CAP, 0.0)).is_equal_approx(0.2, 0.0001)


func test_guard_armor_needs_the_augment() -> void:
	assert_float(HeroKit.guard_armor_after(0.0, 2.0, 20.0, 0.0)).is_equal(0.0)


func test_guard_armor_steps_then_stops_at_the_cap() -> void:
	assert_float(HeroKit.guard_armor_after(0.0, 2.0, 20.0, 1.0)).is_equal(2.0)
	assert_float(HeroKit.guard_armor_after(19.0, 2.0, 20.0, 1.0)).is_equal(20.0)
	assert_float(HeroKit.guard_armor_after(20.0, 2.0, 20.0, 1.0)).is_equal(20.0)


func test_guard_armor_second_copy_doubles_step_and_cap() -> void:
	assert_float(HeroKit.guard_armor_after(0.0, 2.0, 20.0, 2.0)).is_equal(4.0)
	assert_float(HeroKit.guard_armor_after(38.0, 2.0, 20.0, 2.0)).is_equal(40.0)


func test_fan_spreads_projectiles_evenly_around_forward() -> void:
	var fan := KitBolts.fan(Vector3.FORWARD, 3, 60.0)
	assert_int(fan.size()).is_equal(3)
	assert_bool(fan[1].is_equal_approx(Vector3.FORWARD)).is_true()
	assert_float(rad_to_deg(fan[0].angle_to(fan[2]))).is_equal_approx(60.0, 0.01)


func test_fan_spread_keeps_two_shards_tight_and_caps_a_wide_volley() -> void:
	assert_float(KitBolts.fan_spread(1, 12.0, 50.0)).is_equal(0.0)
	assert_float(KitBolts.fan_spread(2, 12.0, 50.0)).is_equal(12.0)
	assert_float(KitBolts.fan_spread(8, 12.0, 50.0)).is_equal(50.0)


func test_fan_of_one_goes_straight_and_fan_of_zero_is_empty() -> void:
	assert_bool(KitBolts.fan(Vector3.FORWARD, 1, 60.0)[0].is_equal_approx(Vector3.FORWARD)).is_true()
	assert_array(KitBolts.fan(Vector3.FORWARD, 0, 60.0)).is_empty()


func _enemy_at(x: float, z: float) -> Node3D:
	var enemy: Node3D = auto_free(Node3D.new())
	add_child(enemy)
	enemy.global_position = Vector3(x, 0.0, z)
	return enemy


func test_ember_targets_prefer_enemies_outside_the_seal_nearest_first() -> void:
	var inside := _enemy_at(1.0, 0.0)
	var near := _enemy_at(4.0, 0.0)
	var far := _enemy_at(0.0, 8.0)
	var targets := KitBolts.ember_targets([far, inside, near], Vector3.ZERO, 2.5, 2)
	assert_array(targets).is_equal([near, far])


func test_ember_targets_fall_back_inside_and_cycle_when_enemies_are_few() -> void:
	var inside := _enemy_at(1.0, 0.0)
	var outside := _enemy_at(4.0, 0.0)
	var targets := KitBolts.ember_targets([inside, outside], Vector3.ZERO, 2.5, 3)
	assert_array(targets).is_equal([outside, inside, outside])


func test_ember_targets_without_enemy_is_empty() -> void:
	assert_array(KitBolts.ember_targets([], Vector3.ZERO, 2.5, 2)).is_empty()


const CATALOG := [
	{"id": "c1", "rarity": "commun"}, {"id": "c2", "rarity": "commun"},
	{"id": "r1", "rarity": "rare"},
	{"id": "kit_rare", "rarity": "rare", "hero": "severe", "kit": "skill", "family": "kit_a", "max_stacks": 1},
	{"id": "kit_epic", "rarity": "epique", "hero": "severe", "kit": "attack"},
]


func _offer(ids: Array) -> Array[String]:
	var out: Array[String] = []
	out.assign(ids)
	return out


func test_kit_card_replaces_a_card_of_the_same_rarity() -> void:
	var rng := GameRngScript.new(7)
	var offer := LootOffer.ensure_kit_card(rng, _offer(["c1", "r1", "c2"]), CATALOG, {}, 1.0)
	assert_array(offer).is_equal(["c1", "kit_rare", "c2"])


func test_kit_card_is_not_forced_when_no_kit_item_shares_a_rarity() -> void:
	var rng := GameRngScript.new(7)
	var offer := LootOffer.ensure_kit_card(rng, _offer(["c1", "c2"]), CATALOG, {}, 1.0)
	assert_array(offer).is_equal(["c1", "c2"])


func test_kit_card_leaves_an_offer_that_already_has_one() -> void:
	var rng := GameRngScript.new(7)
	var offer := LootOffer.ensure_kit_card(rng, _offer(["kit_epic", "r1", "c1"]), CATALOG, {}, 1.0)
	assert_array(offer).is_equal(["kit_epic", "r1", "c1"])


func test_kit_card_respects_owned_copies() -> void:
	var rng := GameRngScript.new(7)
	var offer := LootOffer.ensure_kit_card(rng, _offer(["c1", "r1", "c2"]), CATALOG, {"kit_rare": 1}, 1.0)
	assert_array(offer).is_equal(["c1", "r1", "c2"])


func test_kit_card_chance_zero_changes_nothing_and_draws_nothing() -> void:
	var rng := GameRngScript.new(7)
	var state := rng.get_state()
	var offer := LootOffer.ensure_kit_card(rng, _offer(["c1", "r1", "c2"]), CATALOG, {}, 0.0)
	assert_array(offer).is_equal(["c1", "r1", "c2"])
	assert_int(rng.get_state()).is_equal(state)


func test_kit_card_is_seeded() -> void:
	var a := LootOffer.ensure_kit_card(GameRngScript.new(42), _offer(["c1", "r1", "c2"]), CATALOG, {}, 0.5)
	var b := LootOffer.ensure_kit_card(GameRngScript.new(42), _offer(["c1", "r1", "c2"]), CATALOG, {}, 0.5)
	assert_array(a).is_equal(b)


## Chaque héros a au moins un augment par pièce de son kit (demande du 2026-11-12), sauf exceptions listées.
func test_every_hero_has_an_augment_for_each_kit_piece() -> void:
	var missing: Array[String] = []
	for hero_id: String in Roster.IDS:
		var covered := {}
		for item: Dictionary in ItemDB.data()["items"]:
			if str(item.get("hero", "")) == hero_id:
				covered[str(item.get("kit", ""))] = true
		for piece: String in KIT_PIECES:
			if not covered.has(piece) and not piece in PIECES_WITHOUT_AUGMENT.get(hero_id, []):
				missing.append("%s : aucun augment pour « %s »" % [hero_id, piece])
	assert_array(missing).override_failure_message("\n".join(missing)).is_empty()


## Les augments de projectiles de Sévère existent dès la rareté rare (ils doivent apparaître souvent).
func test_severe_has_projectile_augments_from_rare() -> void:
	var rare_projectiles: Array[String] = []
	for item: Dictionary in ItemDB.data()["items"]:
		var stats: Dictionary = item.get("stats", {})
		if str(item.get("hero", "")) == "severe" and str(item.get("rarity", "")) == "rare" \
				and (stats.has("ember_count_add") or stats.has("shard_count_add")):
			rare_projectiles.append(str(item["id"]))
	assert_array(rare_projectiles).contains_exactly_in_any_order(["ember_count_add_rare", "shard_count_add_rare"])


func test_new_kit_augments_respect_the_rarity_budget() -> void:
	var budget: Dictionary = ItemDB.data()["budget"]
	var out: Array[String] = []
	for item: Dictionary in ItemDB.data()["items"]:
		if LootOffer.is_kit_item(item) and not ItemBudget.within_budget(item, budget):
			out.append("%s : %.2f points pour une cible de %.0f" % [item["id"], ItemBudget.points(item, budget),
				ItemBudget.target(str(item["rarity"]), budget)])
	assert_array(out).override_failure_message("\n".join(out)).is_empty()


func test_capped_kit_stat_is_no_longer_offered() -> void:
	var block = StatCatalog.create_block({})
	assert_array(ItemDB.capped_kit_stats(ItemDB.data(), "severe", block)).is_empty()
	block.add_modifier(&"rust_marks_add", "flat", 2.0, "test")
	assert_array(ItemDB.capped_kit_stats(ItemDB.data(), "fantassin", block)).contains_exactly(["rust_marks_add"])


func test_capped_reduction_stat_counts_its_floor() -> void:
	var block = StatCatalog.create_block({})
	block.add_modifier(&"braise_interval_mult", "add", -5.0, "test")
	# Plus aucune carte du catalogue n'utilise une stat de réduction depuis la revue du 2026-11-13 (Soufflet ardent
	# ajoute des pulsations) : la règle se vérifie sur un catalogue d'essai avec une telle carte.
	var catalog: Dictionary = ItemDB.data().duplicate(true)
	(catalog["items"] as Array).append({"id": "test_soufflet", "rarity": "rare", "hero": "severe", "kit": "skill",
		"stats": {"braise_interval_mult": -0.16}})
	assert_array(ItemDB.capped_kit_stats(catalog, "severe", block)).contains(["braise_interval_mult"])


func test_capped_stats_of_another_hero_are_ignored() -> void:
	var block = StatCatalog.create_block({})
	block.add_modifier(&"rust_marks_add", "flat", 2.0, "test")
	assert_array(ItemDB.capped_kit_stats(ItemDB.data(), "breche", block)).is_empty()


func test_kit_card_names_the_kit_piece_it_changes() -> void:
	assert_array(LevelupModel.tags_for({"hero": "severe", "kit": "ultimate", "stats": {"couronne_echo_mult": 0.3}})) \
		.contains_exactly(["Ultime"])
	assert_array(LevelupModel.tags_for({"hero": "breche", "kit": "passive", "stats": {"armor_power_mult": 0.3}})) \
		.contains_exactly(["Passif"])


func test_rust_marks_turn_white_at_the_burst_threshold_not_at_the_raised_maximum() -> void:
	var label: Label3D = auto_free(RustMarks.new())
	add_child(label)
	for i in 3:
		label.add_mark(4, 3)
	assert_int(label.count).is_equal(3)
	# Emprise (2026-11-25) : le signe passe au blanc froid quand la prochaine lame le fera éclater
	assert_bool(label.modulate.is_equal_approx(RustMarks.SIGN_FULL)).is_true()
	label.add_mark(4, 3)
	assert_int(label.count).is_equal(4)


func test_cooldown_cut_stops_at_the_floor() -> void:
	assert_float(HeroKit.cooldown_after_cut(3.0, 0.45, 1.0)).is_equal_approx(2.55, 0.0001)
	assert_float(HeroKit.cooldown_after_cut(1.2, 0.45, 1.0)).is_equal(1.0)


func test_cooldown_already_under_the_floor_is_left_alone() -> void:
	assert_float(HeroKit.cooldown_after_cut(0.6, 0.45, 1.0)).is_equal(0.6)
	assert_float(HeroKit.cooldown_after_cut(0.0, 0.45, 1.0)).is_equal(0.0)


func test_cooldown_without_augment_is_untouched() -> void:
	assert_float(HeroKit.cooldown_after_cut(3.0, 0.0, 1.0)).is_equal(3.0)


## Les exemplaires cumulables d'un augment ne dépassent pas (de plus d'une carte) la borne de sa stat :
## pas de carte achetable qui ne ferait rien.
func test_kit_augment_copies_fit_inside_the_stat_bounds() -> void:
	var stats: Dictionary = GameData.get_domain("stats")["stats"]
	var totals := {}
	var smallest := {}
	for item: Dictionary in ItemDB.data()["items"]:
		if not LootOffer.is_kit_item(item):
			continue
		for key: String in item.get("stats", {}):
			var value := absf(float(item["stats"][key]))
			totals[key] = float(totals.get(key, 0.0)) + value * float(item.get("max_stacks", 1))
			smallest[key] = minf(float(smallest.get(key, INF)), value)
	var over: Array[String] = []
	for key: String in ["ember_count_add", "shard_count_add", "couronne_echo_mult", "armor_power_mult",
			"guard_armor_add", "rust_marks_add", "sword_reach_mult", "kick_cooldown_cut"]:
		var entry: Dictionary = stats[key]
		var room := float(entry["max"]) - float(entry["base"])
		if float(totals[key]) - room > float(smallest[key]) + 0.0001:
			over.append("%s : %.2f cumulable pour %.2f de marge" % [key, totals[key], room])
	assert_array(over).override_failure_message("\n".join(over)).is_empty()


func test_energy_extension_grows_with_combo_reach() -> void:
	assert_float(HeroKit.energy_extension_length(1.0, 2.8, 0.6)).is_equal(0.0)
	assert_float(HeroKit.energy_extension_length(1.35, 2.8, 0.6)).is_equal_approx(0.588, 0.0001)
	assert_float(HeroKit.energy_extension_length(0.8, 2.8, 0.6)).is_equal(0.0)


## Lame de renfort : les lames partent en éventail centré, écart réduit pour ne jamais dépasser ±max_side.
func test_blade_fan_spreads_alternately_and_stays_bounded() -> void:
	var step := HeroKit.blade_fan_step(3, 22.0, 75.0)
	assert_float(rad_to_deg(step)).is_equal_approx(22.0, 0.001)
	assert_float(HeroKit.blade_fan_offset(0, step)).is_equal(0.0)
	assert_float(HeroKit.blade_fan_offset(1, step)).is_equal_approx(step, 0.0001)
	assert_float(HeroKit.blade_fan_offset(2, step)).is_equal_approx(-step, 0.0001)
	for total in [1, 2, 5, 11, 40]:
		var s := HeroKit.blade_fan_step(total, 22.0, 75.0)
		var widest := 0.0
		for i in total:
			widest = maxf(widest, absf(HeroKit.blade_fan_offset(i, s)))
		assert_float(rad_to_deg(widest)).is_less_equal(75.0 + 0.001)

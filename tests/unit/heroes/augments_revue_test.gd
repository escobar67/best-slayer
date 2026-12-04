extends GdUnitTestSuite
## Augments revus le 2026-11-13 (design/audits/augments-2026-11-13/revue.md, GDD Héros R8, Objets F3) :
## règles pures de HeroKit et cohérence du catalogue (cartes retirées, nouvelles cartes, plafonds, textes).

const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const GameData := preload("res://src/core/game_data.gd")
const HEROES := ["fantassin", "breche", "severe", "demain_9"]
## Cartes retirées ou refaites : sans décision de jeu (rayon / portée seuls), doublons ou sans effet mesurable.
const REMOVED := ["blade_range_mult_rare", "blade_return_mult_epique", "rempart_range_mult_rare",
	"braise_radius_mult_epique", "seisme_radius_mult_super_rare", "echo_damage_mult_super_rare",
	"couronne_echo_mult_super_rare", "braise_detonation_mult_legendaire", "armor_power_mult_rare",
	"recall_cut_mult_rare", "rempart_guard_mult_epique", "anchor_time_mult_rare", "runner_heal_mult_epique",
	"runner_dash_refund_super_rare", "braise_interval_mult_rare", "sablier_fele",
	"plaques_blindage", "braise_detonation_mult_super_rare"]


func _loot() -> Dictionary:
	return GameData.get_domain("loot_items")


func _item(id: String) -> Dictionary:
	for item: Dictionary in _loot()["items"]:
		if item["id"] == id:
			return item
	return {}


func test_perfect_guard_window_accepts_only_a_real_hit_inside_the_window() -> void:
	assert_bool(HeroKit.is_perfect_guard(0.1, 0.17, false)).is_true()
	assert_bool(HeroKit.is_perfect_guard(0.17, 0.17, false)).is_true()
	assert_bool(HeroKit.is_perfect_guard(0.2, 0.17, false)).is_false()
	assert_bool(HeroKit.is_perfect_guard(0.05, 0.17, true)).is_false()
	assert_bool(HeroKit.is_perfect_guard(0.05, 0.0, false)).is_false()


func test_contained_seal_bonus_adds_remaining_pulses_only_with_the_augment() -> void:
	assert_float(HeroKit.contained_seal_bonus(2, 12.0, 1.0)).is_equal(24.0)
	assert_float(HeroKit.contained_seal_bonus(2, 12.0, 2.0)).is_equal(48.0)
	assert_float(HeroKit.contained_seal_bonus(2, 12.0, 0.0)).is_equal(0.0)
	assert_float(HeroKit.contained_seal_bonus(0, 12.0, 2.0)).is_equal(0.0)


func test_capped_cut_never_exceeds_what_is_left_of_the_throw_budget() -> void:
	assert_float(HeroKit.capped_cut(0.9, 2.4)).is_equal_approx(0.9, 0.0001)
	assert_float(HeroKit.capped_cut(0.9, 0.4)).is_equal_approx(0.4, 0.0001)
	assert_float(HeroKit.capped_cut(0.9, 0.0)).is_equal(0.0)
	assert_float(HeroKit.capped_cut(0.9, -1.0)).is_equal_approx(0.9, 0.0001)


func test_riposte_heal_respects_ratio_cap_and_missing_health() -> void:
	assert_float(HeroKit.riposte_heal(40.0, 0.6, 50.0, 100.0)).is_equal_approx(24.0, 0.0001)
	assert_float(HeroKit.riposte_heal(40.0, 0.6, 10.0, 100.0)).is_equal_approx(10.0, 0.0001)
	assert_float(HeroKit.riposte_heal(40.0, 0.6, 50.0, 5.0)).is_equal_approx(5.0, 0.0001)
	assert_float(HeroKit.riposte_heal(40.0, 0.6, -3.0, 100.0)).is_equal(0.0)


func test_breath_recharge_counts_kills_down_to_ready() -> void:
	assert_int(HeroKit.breath_kills_after(30, 1)).is_equal(29)
	assert_int(HeroKit.breath_kills_after(1, 5)).is_equal(0)
	assert_int(HeroKit.breath_kills_after(0, 1)).is_equal(0)


func test_weak_cards_are_gone_from_the_catalog() -> void:
	for id: String in REMOVED:
		assert_bool(_item(id).is_empty()).override_failure_message("%s devrait être retiré" % id).is_true()


func test_every_hero_has_a_legendary_augment_and_one_per_kit_piece() -> void:
	for hero: String in HEROES:
		var pieces := {}
		var legendary := false
		for item: Dictionary in _loot()["items"]:
			if str(item.get("hero", "")) != hero:
				continue
			pieces[str(item.get("kit", ""))] = true
			legendary = legendary or item["rarity"] == "legendaire"
		assert_bool(legendary).override_failure_message("%s sans augment légendaire" % hero).is_true()
		for piece in ["attack", "skill", "ultimate"]:
			assert_bool(pieces.has(piece)).override_failure_message("%s : aucune carte %s" % [hero, piece]).is_true()


func test_kit_card_texts_are_short_and_stats_exist_with_a_cap_above_one_card() -> void:
	var stats: Dictionary = GameData.get_domain("stats")["stats"]
	for item: Dictionary in _loot()["items"]:
		if not item.has("hero"):
			continue
		assert_int(str(item["description"]).length()).override_failure_message(item["id"]).is_less_equal(110)
		for key: String in item.get("stats", {}):
			assert_bool(stats.has(key)).override_failure_message("stat %s absente de stats.json" % key).is_true()
			var cap := float(stats[key].get("max", 999.0)) - float(stats[key].get("base", 0.0))
			assert_float(cap).override_failure_message("%s : plafond sous la valeur d'une carte" % item["id"]) \
				.is_greater_equal(absf(float(item["stats"][key])) - 0.0001)


func test_second_wind_parameters_are_data_driven_and_cape_text_matches() -> void:
	var cape := _item("cape_dernier_souffle")
	var params: Dictionary = _loot()["special_params"]["last_breath"]
	for key in ["invuln", "riposte_time", "riposte_heal", "riposte_heal_cap", "recharge_kills", "burst_radius"]:
		assert_bool(params.has(key)).override_failure_message(key).is_true()
	assert_str(str(cape["description"])).contains("%d éliminations" % int(params["recharge_kills"]))
	assert_str(str(cape["description"])).contains("%d s" % int(params["riposte_time"]))


func test_dague_phase_is_capped_at_three_copies() -> void:
	assert_int(int(_item("dague_phase").get("max_stacks", 0))).is_equal(3)

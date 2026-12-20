extends GdUnitTestSuite
## Règles pures des objets spéciaux PvP (audit objets PvP du 2026-12-13 §1.1 et §1.3 ; `pvp_item_behaviors.gd`).

const B := preload("res://src/gameplay/items/pvp_item_behaviors.gd")
const TPS := 60


func _p(id: String) -> Dictionary:
	return ((B.catalog()["items"] as Dictionary)[id] as Dictionary)["params"]


# --- P-Soins-objets ---

func test_wound_reduces_item_heal() -> void:
	assert_float(B.wounded_heal(10.0, true, 0.6)).is_equal_approx(6.0, 0.001)
	assert_float(B.wounded_heal(10.0, false, 0.6)).is_equal_approx(10.0, 0.001)
	assert_float(B.wounded_heal(-3.0, false, 0.6)).is_equal(0.0)


# --- Pacte de sang ---

func test_blood_pact_heals_a_share_of_dealt_damage() -> void:
	assert_float(B.lifesteal(50.0, 0.04, 1)).is_equal_approx(2.0, 0.001)
	assert_float(B.lifesteal(0.0, 0.04, 1)).is_equal(0.0)


func test_blood_pact_data_matches_audit() -> void:
	assert_float(float(_p("pacte_sang")["lifesteal"])).is_equal_approx(0.04, 0.0001)
	assert_float(float(_p("pacte_sang")["damage_taken_mult_add"])).is_equal_approx(0.1, 0.0001)


# --- Pari du combat ---

func test_bet_gains_one_stack_per_tick_and_caps() -> void:
	assert_int(B.bet_step(3, 10, 12, 10)).is_equal(4)
	assert_int(B.bet_step(3, 12, 12, 10)).is_equal(3)   # même tick : une attaque qui touche 5 monstres compte une fois
	assert_int(B.bet_step(10, 1, 50, 10)).is_equal(10)


func test_bet_bonus_is_capped_lower_against_heroes() -> void:
	assert_float(B.bet_bonus(4, 0.02, 0.2, 0.1, false)).is_equal_approx(0.08, 0.0001)
	assert_float(B.bet_bonus(10, 0.02, 0.2, 0.1, false)).is_equal_approx(0.2, 0.0001)
	assert_float(B.bet_bonus(10, 0.02, 0.2, 0.1, true)).is_equal_approx(0.1, 0.0001)


# --- Coup de grâce ---

func test_execute_monster_below_threshold_only() -> void:
	var p := _p("coup_de_grace")
	assert_float(B.execute_mult("monster", 5.0, 100.0, 10.0, p)).is_greater(1.0)   # 5 % < 10 %
	assert_float(B.execute_mult("monster", 5.0, 100.0, 10.0, p) * 10.0).is_greater_equal(5.0 * 3.0 - 0.001)
	assert_float(B.execute_mult("monster", 12.0, 100.0, 10.0, p)).is_equal(1.0)


func test_execute_elite_and_hero_thresholds() -> void:
	var p := _p("coup_de_grace")
	assert_float(B.execute_mult("elite", 6.0, 100.0, 10.0, p)).is_equal(1.0)        # 6 % ≥ 5 %
	assert_float(B.execute_mult("elite", 4.0, 100.0, 10.0, p)).is_greater(1.0)
	assert_float(B.execute_mult("hero", 9.0, 100.0, 10.0, p)).is_equal(1.0)         # 9 % ≥ 8 %
	assert_float(B.execute_mult("hero", 7.0, 100.0, 1.0, p)).is_greater(1.0)


func test_boss_is_never_executed_but_takes_bonus_below_10() -> void:
	var p := _p("coup_de_grace")
	assert_float(B.execute_mult("boss", 5.0, 100.0, 1.0, p)).is_equal_approx(1.2, 0.0001)
	assert_float(B.execute_mult("boss", 50.0, 100.0, 1.0, p)).is_equal(1.0)


# --- Dernier élan ---

func test_last_push_full_bonus_below_threshold_reduced_after_hero_hit() -> void:
	var p := _p("dernier_elan")
	var step := B.elan_step(0.2, 0, false, p, TPS)
	assert_float(float(step[0])).is_equal_approx(0.25, 0.0001)
	assert_int(int(step[1])).is_equal(120)
	assert_float(float(B.elan_step(0.2, 0, true, p, TPS)[0])).is_equal_approx(0.15, 0.0001)


func test_last_push_lingers_two_seconds_above_threshold() -> void:
	var p := _p("dernier_elan")
	var s := B.elan_step(0.5, 120, false, p, TPS)
	assert_float(float(s[0])).is_equal_approx(0.25, 0.0001)
	assert_int(int(s[1])).is_equal(119)
	assert_float(float(B.elan_step(0.5, 1, false, p, TPS)[0])).is_equal(0.0)
	assert_float(float(B.elan_step(0.9, 0, false, p, TPS)[0])).is_equal(0.0)


# --- Écorce vive ---

func test_bark_turns_on_after_two_still_seconds_and_off_after_half_second_moving() -> void:
	var p := _p("ecorce_vive")
	var s := [0, 0, false]
	for i in 119:
		s = B.bark_step(int(s[0]), int(s[1]), bool(s[2]), 0.1, p, TPS)
	assert_bool(bool(s[2])).is_false()
	s = B.bark_step(int(s[0]), int(s[1]), bool(s[2]), 0.1, p, TPS)
	assert_bool(bool(s[2])).is_true()
	for i in 29:
		s = B.bark_step(int(s[0]), int(s[1]), bool(s[2]), 3.0, p, TPS)
	assert_bool(bool(s[2])).is_true()
	s = B.bark_step(int(s[0]), int(s[1]), bool(s[2]), 3.0, p, TPS)
	assert_bool(bool(s[2])).is_false()


# --- Armure en colère ---

func test_anger_knockback_grows_with_missing_health_and_caps_on_heroes() -> void:
	assert_float(B.anger_knockback(1.0, 1.0, false, 1.5)).is_equal_approx(1.0, 0.0001)
	assert_float(B.anger_knockback(0.1, 1.0, false, 1.5)).is_equal_approx(1.9, 0.0001)
	assert_float(B.anger_knockback(0.1, 1.0, true, 1.5)).is_equal_approx(1.5, 0.0001)


# --- Bouclier de Rancune et P-Bouclier ---

func test_grudge_shield_needs_a_big_enough_hard_hit_and_ready_cooldown() -> void:
	assert_bool(B.grudge_triggers(3.0, 100.0, false, 10, 0, 0.03)).is_true()
	assert_bool(B.grudge_triggers(2.9, 100.0, false, 10, 0, 0.03)).is_false()
	assert_bool(B.grudge_triggers(30.0, 100.0, true, 10, 0, 0.03)).is_false()    # coup doux
	assert_bool(B.grudge_triggers(30.0, 100.0, false, 10, 11, 0.03)).is_false()  # recharge


func test_item_shields_do_not_stack_biggest_wins_and_refreshes() -> void:
	assert_array(B.shield_merge(10.0, 100, 25.0, 300, 50)).is_equal([25.0, 300])
	assert_array(B.shield_merge(25.0, 100, 10.0, 300, 50)).is_equal([25.0, 300])
	assert_array(B.shield_merge(25.0, 100, 10.0, 300, 150)).is_equal([10.0, 300])   # l'ancien a expiré


# --- Sceau d'ultime ---

func test_seal_heal_grows_with_targets_and_caps() -> void:
	var p := _p("sceau_ultime")
	assert_float(B.seal_share(0, 0, p)).is_equal(0.0)
	assert_float(B.seal_share(1, 0, p)).is_equal_approx(0.1, 0.0001)
	assert_float(B.seal_share(3, 0, p)).is_equal_approx(0.14, 0.0001)
	assert_float(B.seal_share(1, 2, p)).is_equal_approx(0.2, 0.0001)
	assert_float(B.seal_share(0, 1, p)).is_equal_approx(0.1, 0.0001)
	assert_float(B.seal_share(20, 0, p)).is_equal_approx(0.2, 0.0001)


# --- Relais de la foule ---

func test_relay_share_by_victim_kind_and_copies() -> void:
	var p := _p("relais_foule")
	assert_float(B.relay_share("monster", p, 1)).is_equal_approx(0.01, 0.0001)
	assert_float(B.relay_share("elite", p, 1)).is_equal_approx(0.04, 0.0001)
	assert_float(B.relay_share("hero", p, 1)).is_equal_approx(0.06, 0.0001)
	assert_float(B.relay_share("monster", p, 2)).is_equal_approx(0.02, 0.0001)


# --- Poche profonde ---

func test_purse_drops_without_random_every_ninth_kill() -> void:
	var p := _p("poche_profonde")
	var acc := 0.0
	var purses := 0
	var first := -1
	for i in 25:
		var s := B.purse_step(acc, "monster", p, 1)
		acc = float(s[0])
		purses += int(s[1])
		if first < 0 and int(s[1]) > 0:
			first = i + 1
	assert_int(first).is_equal(9)          # 9 × 0,12 = 1,08
	assert_int(purses).is_equal(3)         # 25 × 0,12 = 3
	assert_array(B.purse_step(0.5, "elite", p, 1)).is_equal([0.5, 1])
	assert_array(B.purse_step(0.5, "hero", p, 1)).is_equal([0.5, 0])


func test_purse_gold_scales_with_wave_and_elite() -> void:
	var p := _p("poche_profonde")
	assert_int(B.purse_gold(10, false, p)).is_equal(3)
	assert_int(B.purse_gold(10, true, p)).is_equal(17)


func test_effect_tags_never_feed_effects() -> void:
	assert_bool(B.is_effect_tag("pvp_voisine")).is_true()
	assert_bool(B.is_effect_tag("kill_burst")).is_true()
	assert_bool(B.is_effect_tag("finisher")).is_false()


# --- Garde brisée ---

func test_guard_break_counts_blows_inside_the_window() -> void:
	assert_array(B.blows_in_window([10, 100, 150], 200, 180)).is_equal([100, 150, 200])
	assert_int(B.blows_in_window([], 5, 180).size()).is_equal(1)
	assert_int(B.blows_in_window([0, 1], 300, 180).size()).is_equal(1)


func test_hero_knockback_goes_through_p_recul() -> void:
	var combat := {"knockback_mult": 0.6, "knockback_max": 17.0}
	assert_float(B.hero_knockback(14.0, combat)).is_equal_approx(8.4, 0.001)
	assert_float(B.hero_knockback(40.0, combat)).is_equal_approx(17.0, 0.001)


# --- Chaîne de poids ---

func test_chain_needs_three_distinct_targets_in_window() -> void:
	assert_array(B.chain_pick({1: 10, 2: 20}, 30, 120, 3)).is_empty()
	assert_array(B.chain_pick({1: 10, 2: 20, 3: 30}, 40, 120, 3)).is_equal([3, 2, 1])
	assert_array(B.chain_pick({1: 0, 2: 100, 3: 110}, 125, 120, 3)).is_empty()   # la 1re est sortie de la fenêtre
	assert_array(B.chain_pick({4: 50, 1: 50, 2: 60, 3: 10}, 70, 120, 3)).is_equal([2, 1, 4])


# --- P-Ralenti ---

func _rules() -> Dictionary:
	return (B.catalog()["rules"] as Dictionary)["p_ralenti"]


func test_ralenti_caps_and_exits_then_grants_immunity() -> void:
	var s := B.ralenti_apply({}, 0.3, 120, 0, _rules(), TPS)
	assert_float(float(s["value"])).is_equal_approx(0.25, 0.0001)
	assert_int(int(s["end"])).is_equal(72)          # sortie au plus 1,2 s
	assert_int(int(s["immune"])).is_equal(192)      # puis 2 s d'immunité
	# Pendant l'immunité : aucune nouvelle application
	assert_dict(B.ralenti_apply(s, 0.2, 60, 100, _rules(), TPS)).is_equal(s)
	# Après l'immunité : nouvel épisode
	assert_int(int(B.ralenti_apply(s, 0.2, 60, 200, _rules(), TPS)["start"])).is_equal(200)


func test_ralenti_does_not_stack_strongest_wins_and_episode_is_bounded() -> void:
	var s := B.ralenti_apply({}, 0.1, 30, 0, _rules(), TPS)
	s = B.ralenti_apply(s, 0.2, 30, 20, _rules(), TPS)
	assert_float(float(s["value"])).is_equal_approx(0.2, 0.0001)
	assert_int(int(s["end"])).is_equal(50)
	# Réappliqué sans cesse (traînée) : l'épisode ne dépasse jamais 1,2 s depuis son début
	s = B.ralenti_apply(s, 0.2, 30, 49, _rules(), TPS)
	s = B.ralenti_apply(s, 0.2, 30, 70, _rules(), TPS)
	assert_int(int(s["end"])).is_equal(72)


func test_pvp_slows_on_heroes_stay_under_monster_slows() -> void:
	assert_float(float(_p("chaine_poids")["slow_hero"])).is_less_equal(float(_rules()["cap"]))
	assert_float(float(_p("pas_fossoyeur")["slow_hero"])).is_less_equal(float(_rules()["cap"]))


# --- Sabots de foudre ---

func test_hooves_charge_after_three_running_seconds() -> void:
	var p := _p("sabots_foudre")
	var s := [0, false]
	for i in 179:
		s = B.hooves_step(int(s[0]), bool(s[1]), 6.0, 7.0, false, p, TPS)
	assert_bool(bool(s[1])).is_false()
	s = B.hooves_step(int(s[0]), bool(s[1]), 6.0, 7.0, false, p, TPS)
	assert_bool(bool(s[1])).is_true()


func test_hooves_reset_when_too_slow() -> void:
	var p := _p("sabots_foudre")
	assert_array(B.hooves_step(100, false, 2.0, 7.0, false, p, TPS)).is_equal([0, false])   # 2 < 3,5 m/s
	assert_array(B.hooves_step(100, false, 6.0, 7.0, true, p, TPS)).is_equal([100, false])  # dash : compteur gelé


# --- Données ---

func test_all_nineteen_items_are_offered_and_family_shield_needs_a_team() -> void:
	var items: Dictionary = B.catalog()["items"]
	# Cape de fumée proposée depuis le 2026-12-20 (P-Furtif répliqué, `pvp_stealth.gd`)
	assert_bool(bool(items["cape_fumee"].get("enabled", false))).is_true()
	assert_int(int(items["bouclier_dernier_coup"].get("requires_team", 1))).is_equal(2)


# --- Lot 3 ---

const RerollState := preload("res://src/gameplay/items/reroll_state.gd")


func test_breach_merchant_rerolls_are_stored_up_to_two() -> void:
	var r := RerollState.new(3)
	assert_int(r.grant_bonus(1, 1, 2)).is_equal(1)
	assert_int(r.grant_bonus(1, 1, 2)).is_equal(2)
	assert_int(r.grant_bonus(1, 1, 2)).is_equal(2)
	assert_int(r.remaining(1)).is_equal(5)
	assert_int(r.remaining(2)).is_equal(3)   # par joueur


func test_free_rerolls_are_spent_first_and_only_on_level_offers() -> void:
	var r := RerollState.new(1)
	r.grant_bonus(1, 1, 2)
	assert_bool(r.consume(1)).is_true()
	assert_int(r.bonus(1)).is_equal(0)
	assert_int(r.remaining(1, false)).is_equal(1)
	r.grant_bonus(1, 1, 2)
	assert_bool(r.consume(1, false)).is_true()     # récompense de boss : relance de la partie
	assert_int(r.bonus(1)).is_equal(1)
	assert_bool(r.can_reroll(1, false)).is_false()
	assert_bool(r.can_reroll(1, true)).is_true()


func test_reroll_reset_clears_free_rerolls() -> void:
	var r := RerollState.new(3)
	r.grant_bonus(1, 2, 2)
	r.reset(3)
	assert_int(r.remaining(1)).is_equal(3)


func test_hourglass_fires_once_per_new_wave() -> void:
	assert_bool(B.wave_started(-1, 1)).is_true()
	assert_bool(B.wave_started(1, 1)).is_false()
	assert_bool(B.wave_started(1, 2)).is_true()
	assert_bool(B.wave_started(2, 0)).is_false()


func test_merchant_and_hourglass_data_match_audit() -> void:
	assert_int(int(_p("marchand_breche")["rerolls_per_breach"])).is_equal(1)
	assert_int(int(_p("marchand_breche")["max_stored"])).is_equal(2)
	assert_float(float(_p("sablier_fele")["first_seconds"])).is_equal_approx(10.0, 0.001)
	assert_float(float(_p("sablier_fele")["speed_bonus"])).is_equal_approx(0.15, 0.001)

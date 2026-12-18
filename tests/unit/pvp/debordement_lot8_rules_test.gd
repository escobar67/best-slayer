extends GdUnitTestSuite
## Lot 8 du Débordement (Story PVP-LOT8 ; GDD multijoueur-pvp.md D5) : mini-boss envoyable. Prix, ouverture, recharge
## propre, accord d'un allié, contenu de l'envoi, poids dans la pression, et bots qui épargnent pour lui.

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Eco := preload("res://src/gameplay/pvp/pvp_economy.gd")
const MatchState := preload("res://src/gameplay/pvp/pvp_match_state.gd")
const Brain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")
const Arrival := preload("res://src/vfx/pvp_miniboss_arrival.gd")

const KIND := "miniboss"
## Horloge d'une partie où le mini-boss est ouvert (6:00 passées).
const OPEN_S := 400.0
const RICH := 1000.0
const FIRST_WAVE := 1

var deb: Dictionary
var waves: Dictionary


func before_test() -> void:
	deb = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	waves = GameData.get_domain("arena_waves")


func test_miniboss_is_in_the_menu_and_is_a_monster_send() -> void:
	assert_array(deb["menu"]).contains([KIND])
	assert_str(Rules.send_nature(KIND, deb)).is_equal("monsters")
	assert_bool(Rules.send_is_miniboss(KIND, deb)).is_true()
	assert_bool(Rules.send_is_miniboss("champion", deb)).is_false()
	assert_array(Rules.send_affixes(KIND, deb)).is_empty()   # affixes fixes : aucun choix au menu


func test_miniboss_is_the_most_expensive_send_and_costs_two_champions() -> void:
	var costs: Dictionary = deb["troll_costs"]
	for kind: String in deb["menu"]:
		assert_float(float(costs[kind])).is_less_equal(float(costs[KIND]))
	assert_float(float(costs[KIND])).is_equal(2.0 * float(costs["champion"]))
	# le prix suit s(w) comme les autres : vague 1 = la base
	assert_int(Eco.send_price(KIND, FIRST_WAVE, deb, waves)).is_equal(int(costs[KIND]))
	assert_int(Eco.send_price(KIND, 9, deb, waves)).is_greater(int(costs[KIND]))


func test_miniboss_always_needs_an_ally_in_a_team_of_two() -> void:
	# même à la vague 1 (prix le plus bas), il dépasse le seuil de confirmation
	var price := float(Eco.send_price(KIND, FIRST_WAVE, deb, waves))
	assert_float(price).is_greater(float((deb["confirm"] as Dictionary)["above_rancune"]))
	assert_bool(Rules.send_needs_confirm(price, 2, deb)).is_true()
	assert_bool(Rules.send_needs_confirm(price, 1, deb)).is_false()   # seul dans l'équipe : personne à qui demander


func test_miniboss_opens_at_the_end_of_the_opening_hull() -> void:
	var unlock := float((deb["send_unlock_s"] as Dictionary)[KIND])
	assert_float(unlock).is_equal(float(deb["opening_fanal_until_s"]))
	assert_bool(Eco.send_unlocked(KIND, unlock - 1.0, deb)).is_false()
	assert_bool(Eco.send_unlocked(KIND, unlock, deb)).is_true()
	var m := MatchState.new(deb, waves)
	(m.rancune as Dictionary)["rouge"] = RICH
	assert_str(m.send_refusal("rouge", KIND, unlock - 1.0, FIRST_WAVE)).is_equal("locked")
	assert_str(m.send_refusal("rouge", KIND, unlock, FIRST_WAVE)).is_equal("")


func test_miniboss_has_its_own_long_cooldown() -> void:
	var common := float(deb["troll_cooldown_s"])
	var own := float(deb["miniboss_cooldown_s"])
	assert_float(own).is_greater(common)
	assert_float(Rules.send_cooldown_s("pack", deb)).is_equal(common)
	assert_float(Rules.send_cooldown_s(KIND, deb)).is_equal(own)
	# jamais parti : libre
	assert_float(Rules.send_ready_in(KIND, OPEN_S, -INF, -INF, deb)).is_equal(0.0)
	# parti à OPEN_S : la Meute repart après la recharge commune, le mini-boss seulement après la sienne
	var after_common := OPEN_S + common
	assert_float(Rules.send_ready_in("pack", after_common, OPEN_S, -INF, deb)).is_equal(0.0)
	assert_float(Rules.send_ready_in(KIND, after_common, OPEN_S, OPEN_S, deb)).is_equal_approx(own - common, 0.001)
	assert_float(Rules.send_ready_in(KIND, OPEN_S + own, OPEN_S, OPEN_S, deb)).is_equal(0.0)
	# un autre envoi parti entre-temps ne remet pas la recharge du mini-boss à zéro, mais impose la commune
	assert_float(Rules.send_ready_in(KIND, OPEN_S + own, OPEN_S + own - 1.0, OPEN_S, deb)).is_equal_approx(common - 1.0, 0.001)


func test_miniboss_cooldown_allows_one_per_breach_cycle_at_most() -> void:
	assert_float(float(deb["miniboss_cooldown_s"])).is_less_equal(float((deb["breaches"] as Dictionary)["every_s"]))
	assert_float(float(deb["miniboss_cooldown_s"])).is_greater_equal(60.0)


func test_miniboss_entry_is_one_marked_elite_with_fixed_affixes() -> void:
	var spec: Dictionary = (deb["sends"] as Dictionary)[KIND]
	var entries := Rules.send_entries(KIND, 3, deb, "rapide")
	assert_int(entries.size()).is_equal(1)   # un seul corps, quel que soit le nombre d'unités demandé
	var e: Dictionary = entries[0]
	assert_str(str(e["type"])).is_equal(str(spec["type"]))
	assert_bool(bool(e["elite"])).is_true()
	assert_bool(bool(e["_miniboss"])).is_true()
	assert_str(str(e["affix"])).is_equal(str(spec["affix"]))     # l'affixe demandé (« rapide ») est ignoré
	assert_str(str(e["affix2"])).is_equal(str(spec["affix2"]))
	assert_float(float(e["_miniboss_hp"])).is_equal(float(spec["hp_mult"]))
	assert_float(float(e["_miniboss_scale"])).is_equal(float(spec["scale_mult"]))
	assert_float(float(e["_marker_time"])).is_equal(float(spec["arrive_delay_s"]))
	assert_bool(bool(e["_no_pool"])).is_true()   # aucune lueur au sol : l'annonce est en volume


func test_miniboss_reuses_an_existing_enemy_and_known_affixes() -> void:
	var spec: Dictionary = (deb["sends"] as Dictionary)[KIND]
	var enemies: Dictionary = GameData.get_domain("enemies")
	assert_bool((enemies["types"] as Dictionary).has(str(spec["type"]))).is_true()
	var affixes: Dictionary = (enemies["elite"] as Dictionary)["affixes"]
	assert_bool(affixes.has(str(spec["affix"]))).is_true()
	assert_bool(affixes.has(str(spec["affix2"]))).is_true()
	assert_str(str(spec["affix"])).is_not_equal(str(spec["affix2"]))
	assert_float(float(spec["hp_mult"])).is_greater(1.0)
	assert_float(float(spec["scale_mult"])).is_greater(1.0)


func test_miniboss_arrives_later_than_other_sends_so_it_can_be_read() -> void:
	assert_float(Rules.send_arrive_delay(KIND, deb)).is_greater(float(waves["marker_time"]) * 2.0)
	assert_float(Rules.send_arrive_delay("pack", deb)).is_equal(-1.0)   # délai habituel des apparitions


func test_miniboss_comes_out_in_front_of_the_fanal_never_behind_it() -> void:
	var arena: Dictionary = GameData.get_domain("arena_debordement")
	var layout: Dictionary = arena["layout"]
	var half := float(arena.get("half", 30.0))
	var radius := float(layout.get("fanal_radius", 2.0))
	var scale := float(((deb["sends"] as Dictionary)[KIND] as Dictionary)["scale_mult"])
	for team: String in Rules.TEAMS:
		var fanal := Rules.fanal_pos(team, layout)
		for i in 5:   # les cinq couloirs d'arrivée
			var p := Rules.send_arrival_for(KIND, team, i, layout, half, deb)
			assert_str(Rules.zone_of(p, layout)).is_equal(team)
			# plus près du mur central que le Fanal, et hors de sa collision (corps d'Élite agrandi compris)
			assert_float(absf(p.x)).is_less(absf(fanal.x))
			assert_float(Vector2(p.x - fanal.x, p.z - fanal.z).length()).is_greater(radius + 2.0 * scale)
	# les autres envois gardent leur point d'arrivée
	assert_vector(Rules.send_arrival_for("pack", "bleu", 0, layout, half, deb)) \
		.is_equal(Rules.send_arrival("bleu", 0, layout, half, deb))


func test_no_send_comes_out_behind_the_fanal() -> void:
	var arena: Dictionary = GameData.get_domain("arena_debordement")
	var layout: Dictionary = arena["layout"]
	var half := float(arena.get("half", 30.0))
	var sends: Dictionary = deb["sends"]
	# toute la troupe (écart `spread` autour du point) reste hors de la tour
	var keep := float(layout.get("fanal_radius", 3.0)) + float(sends.get("spread", 2.5))
	for team: String in Rules.TEAMS:
		var fanal := Rules.fanal_pos(team, layout)
		for kind: String in ["pack", "barrage", "petards", "wall", "champion"]:
			for i in 5:   # les cinq couloirs d'arrivée
				var p := Rules.send_arrival_for(kind, team, i, layout, half, deb)
				assert_str(Rules.zone_of(p, layout)).is_equal(team)
				var on_fanal_lane := absf(p.z - fanal.z) < keep
				if on_fanal_lane:   # couloir du Fanal : devant lui, côté mur central
					assert_float(absf(p.x)).is_less(absf(fanal.x) - keep)
				assert_float(Vector2(p.x - fanal.x, p.z - fanal.z).length()).is_greater(keep)
	# couloir 0 (z = 0) : chez « bleu », sort à x > 0 mais devant le Fanal
	var p0 := Rules.send_arrival("bleu", 0, layout, half, deb)
	assert_float(p0.x).is_greater(0.0)
	assert_float(p0.x).is_less(float(layout["fanal_x"]))


func test_miniboss_counts_one_sent_alive_and_weighs_four_notches() -> void:
	var m := MatchState.new(deb, waves)
	assert_int(m.send_monsters(KIND, 9)).is_equal(1)
	(m.rancune as Dictionary)["rouge"] = RICH
	var r := m.try_send("rouge", KIND, OPEN_S, FIRST_WAVE)
	assert_bool(bool(r["ok"])).is_true()
	assert_int(int(r["units"])).is_equal(1)
	assert_float(float((m.rancune as Dictionary)["rouge"])).is_equal(RICH - float(r["price"]))
	assert_int(int((m.sent_alive as Dictionary)["bleu"])).is_equal(1)
	assert_float(Rules.overflow_weight(true, true, deb)).is_equal(float((deb["overflow_weight"] as Dictionary)["miniboss"]))
	assert_float(Rules.overflow_weight(true, true, deb)).is_greater(Rules.overflow_weight(true, false, deb))


func test_miniboss_refused_without_funds_keeps_the_rancune() -> void:
	var m := MatchState.new(deb, waves)
	var price := float(Eco.send_price(KIND, FIRST_WAVE, deb, waves))
	(m.rancune as Dictionary)["rouge"] = price - 1.0
	var r := m.try_send("rouge", KIND, OPEN_S, FIRST_WAVE)
	assert_bool(bool(r["ok"])).is_false()
	assert_str(str(r["reason"])).is_equal("funds")
	assert_float(float((m.rancune as Dictionary)["rouge"])).is_equal(price - 1.0)


# --- Annonce ---------------------------------------------------------------------------------------

func test_arrival_ramp_reads_pairs_and_single_values() -> void:
	assert_float(Arrival.ramp([0.5, 0.1], 0.0)).is_equal(0.5)
	assert_float(Arrival.ramp([0.5, 0.1], 1.0)).is_equal_approx(0.1, 0.0001)
	assert_float(Arrival.ramp([0.5, 0.1], 0.5)).is_equal_approx(0.3, 0.0001)
	assert_float(Arrival.ramp(2.0, 0.7)).is_equal(2.0)
	assert_float(Arrival.ramp(null, 0.7, 9.0)).is_equal(9.0)


func test_arrival_settings_tighten_the_bursts_and_use_known_sounds() -> void:
	var a: Dictionary = deb["miniboss_arrival"]
	var every: Array = a["burst_every_s"]
	assert_float(float(every[1])).is_less(float(every[0]))   # les gerbes se resserrent : l'arrivée approche
	var events: Dictionary = GameData.get_domain("audio")["events"]
	var shakes: Dictionary = GameData.get_domain("feedback")["shake_near"]
	for key: String in ["sound_warn", "sound_emerge"]:
		assert_bool(events.has(str(a[key]))).override_failure_message("son inconnu : " + str(a[key])).is_true()
	for key: String in ["shake", "shake_emerge"]:
		assert_bool(shakes.has(str(a[key]))).override_failure_message("secousse inconnue : " + str(a[key])).is_true()


# --- Bots ------------------------------------------------------------------------------------------

func _bots() -> Dictionary:
	return deb["bots"]


func _menu(miniboss_price: float, reason := "") -> Array:
	var out: Array = []
	for kind: String in deb["menu"]:
		var e := {"kind": kind, "price": 8.0, "ok": true, "reason": ""}
		if kind == KIND:
			e = {"kind": kind, "price": miniboss_price, "ok": reason == "", "reason": reason}
		out.append(e)
	return out


func _turn_of_miniboss() -> int:
	return Brain.rotation_sequence(_bots()["send"]["rotation"]).find(KIND)


func test_bots_know_the_miniboss() -> void:
	assert_int(_turn_of_miniboss()).is_greater_equal(0)
	assert_array(_bots()["send"]["pressure_kinds"]).contains([KIND])
	var reserve := float(_bots()["send"]["reserve"])
	var s := {"rancune": 80.0 + reserve, "menu": _menu(80.0), "enemy_pressure": 0.0, "send_index": _turn_of_miniboss(),
		"now": OPEN_S, "last_send": OPEN_S - 20.0}
	assert_str(Brain.plan_send(s, _bots())).is_equal(KIND)


func test_bots_save_for_the_miniboss_when_only_rancune_is_missing() -> void:
	var s := {"rancune": 50.0, "menu": _menu(80.0, "funds"), "enemy_pressure": 0.0, "send_index": _turn_of_miniboss(),
		"now": OPEN_S, "last_send": OPEN_S - 20.0}
	assert_str(Brain.plan_send(s, _bots())).is_empty()   # il épargne au lieu de partir sur la Meute
	# abordable mais sans laisser la réserve : il épargne encore
	s["menu"] = _menu(45.0)
	assert_str(Brain.plan_send(s, _bots())).is_empty()


func test_bots_stop_saving_after_the_max_wait() -> void:
	var wait := float(_bots()["send"]["save"]["max_wait_s"])
	var s := {"rancune": 50.0, "menu": _menu(80.0, "funds"), "enemy_pressure": 0.0, "send_index": _turn_of_miniboss(),
		"now": OPEN_S, "last_send": OPEN_S - wait}
	assert_str(Brain.plan_send(s, _bots())).is_not_empty()
	assert_str(Brain.plan_send(s, _bots())).is_not_equal(KIND)


func test_bots_do_not_save_for_a_locked_or_recharging_miniboss() -> void:
	for reason: String in ["locked", "cooldown", "cap", "full"]:
		var s := {"rancune": 50.0, "menu": _menu(80.0, reason), "enemy_pressure": 0.0, "send_index": _turn_of_miniboss(),
			"now": OPEN_S, "last_send": OPEN_S - 20.0}
		assert_str(Brain.plan_send(s, _bots())).override_failure_message("épargne à tort : " + reason).is_not_empty()


func test_bots_finish_an_overflowing_enemy_with_the_miniboss() -> void:
	var p := float(_bots()["send"]["finish_pressure"])
	var s := {"rancune": 80.0, "menu": _menu(80.0), "enemy_pressure": p, "send_index": 0, "now": OPEN_S,
		"last_send": OPEN_S - 20.0}
	assert_str(Brain.plan_send(s, _bots())).is_equal(KIND)   # la réserve y passe : c'est le coup de grâce
	s["enemy_pressure"] = 0.0
	assert_str(Brain.plan_send(s, _bots())).is_not_equal(KIND)

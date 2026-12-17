extends GdUnitTestSuite
## État du mode Débordement sur le réseau (lot 10 du plan PvP, `pvp_state_codec.gd`) : aller-retour fidèle, valeurs
## bornées, paquets illisibles refusés, clé de changement insensible au temps qui s'écoule seul.

const Codec := preload("res://src/net/pvp_state_codec.gd")
const EventBatch := preload("res://src/net/event_batch.gd")

const CLOCK_S := 754.3
const WAVE := 9
const THRESHOLD := 19.5
const BREACH_LEFT_S := 31.2
const HP_ROUGE := 812.5
const HP_MAX := 1200.0
const ALIVE_BLEU := 14.0
const RANCUNE_ROUGE := 123.4
const FOG_LEFT_S := 7.5
const BOSS_HP := 5400.0
const BOSS_MAX := 11400.0
const DMG_ROUGE := 3100.0
const DMG_BLEU := 2900.0
const TOLERANCE := 0.051


func _sample() -> Dictionary:
	var s := Codec.blank()
	s.merge({"clock": CLOCK_S, "wave": WAVE, "threshold": THRESHOLD, "sudden": true, "breach_open": true,
		"breach_index": 3, "breach_left": BREACH_LEFT_S, "next_boss": 1}, true)
	s["teams"]["rouge"] = {"hp": HP_ROUGE, "hp_max": HP_MAX, "alive": 3.0, "rancune": RANCUNE_ROUGE,
		"curses": {"curse_fog": FOG_LEFT_S}, "menu": ["", "cooldown", "funds", "locked"]}
	s["teams"]["bleu"] = {"hp": HP_MAX, "hp_max": HP_MAX, "alive": ALIVE_BLEU, "rancune": 0.0, "curses": {},
		"menu": ["cap", "", "", "full"]}
	s["boss"] = {"alive": true, "hp": BOSS_HP, "hp_max": BOSS_MAX, "damage": {"rouge": DMG_ROUGE, "bleu": DMG_BLEU}}
	return s


func test_round_trip_keeps_every_field() -> void:
	var back := Codec.decode(Codec.encode(_sample()))
	assert_float(float(back["clock"])).is_equal_approx(CLOCK_S, TOLERANCE)
	assert_int(int(back["wave"])).is_equal(WAVE)
	assert_float(float(back["threshold"])).is_equal_approx(THRESHOLD, TOLERANCE)
	assert_bool(bool(back["sudden"])).is_true()
	assert_bool(bool(back["finished"])).is_false()
	assert_bool(bool(back["breach_open"])).is_true()
	assert_bool(bool(back["breach_warn"])).is_false()
	assert_int(int(back["breach_index"])).is_equal(3)
	assert_float(float(back["breach_left"])).is_equal_approx(BREACH_LEFT_S, TOLERANCE)
	assert_int(int(back["next_boss"])).is_equal(1)
	var rouge: Dictionary = back["teams"]["rouge"]
	assert_float(float(rouge["hp"])).is_equal_approx(HP_ROUGE, TOLERANCE)
	assert_float(float(rouge["hp_max"])).is_equal_approx(HP_MAX, TOLERANCE)
	assert_float(float(rouge["rancune"])).is_equal_approx(RANCUNE_ROUGE, TOLERANCE)
	assert_float(float(rouge["curses"]["curse_fog"])).is_equal_approx(FOG_LEFT_S, TOLERANCE)
	assert_bool((rouge["curses"] as Dictionary).has("curse_heavy")).is_false()
	assert_array(rouge["menu"]).is_equal(["", "cooldown", "funds", "locked"])
	var bleu: Dictionary = back["teams"]["bleu"]
	assert_float(float(bleu["alive"])).is_equal_approx(ALIVE_BLEU, TOLERANCE)
	assert_array(bleu["menu"]).is_equal(["cap", "", "", "full"])
	assert_bool(bool(back["boss"]["alive"])).is_true()
	assert_float(float(back["boss"]["hp"])).is_equal(BOSS_HP)
	assert_float(float(back["boss"]["hp_max"])).is_equal(BOSS_MAX)
	assert_float(float(back["boss"]["damage"]["rouge"])).is_equal(DMG_ROUGE)
	assert_float(float(back["boss"]["damage"]["bleu"])).is_equal(DMG_BLEU)


func test_winner_and_reason_cross_the_wire() -> void:
	for winner: String in ["", "rouge", "bleu"]:
		var s := _sample()
		s.merge({"finished": true, "winner": winner, "reason": "timeout"}, true)
		var back := Codec.decode(Codec.encode(s))
		assert_bool(bool(back["finished"])).is_true()
		assert_str(str(back["winner"])).is_equal(winner)
		assert_str(str(back["reason"])).is_equal("timeout")


func test_no_boss_and_closed_breach_give_minus_one() -> void:
	var back := Codec.decode(Codec.encode(Codec.blank()))
	assert_int(int(back["breach_index"])).is_equal(-1)
	assert_int(int(back["next_boss"])).is_equal(-1)
	assert_bool(bool(back["boss"]["alive"])).is_false()


func test_out_of_range_values_are_clamped_not_wrapped() -> void:
	var s := Codec.blank()
	s["clock"] = -5.0
	s["teams"]["rouge"]["hp"] = 1.0e9
	s["teams"]["bleu"]["rancune"] = NAN
	var back := Codec.decode(Codec.encode(s))
	assert_float(float(back["clock"])).is_equal(0.0)
	assert_float(float(back["teams"]["rouge"]["hp"])).is_equal(6553.5)
	assert_float(float(back["teams"]["bleu"]["rancune"])).is_equal(0.0)


func test_unreadable_packets_are_refused() -> void:
	var good := Codec.encode(_sample())
	assert_dict(Codec.decode(PackedByteArray())).is_empty()
	assert_dict(Codec.decode(good.slice(0, good.size() - 1))).is_empty()
	var wrong_version := good.duplicate()
	wrong_version[0] = Codec.VERSION + 1
	assert_dict(Codec.decode(wrong_version)).is_empty()
	var bad_winner := good.duplicate()
	bad_winner[14] = 9
	assert_dict(Codec.decode(bad_winner)).is_empty()
	var bad_menu := good.duplicate()
	bad_menu[Codec.HEAD_BYTES + Codec.TEAM_BYTES] = 200
	assert_dict(Codec.decode(bad_menu)).is_empty()


func test_change_key_ignores_time_passing_within_a_second() -> void:
	var a := _sample()
	var b := _sample()
	b["clock"] = CLOCK_S + 0.4
	b["breach_left"] = BREACH_LEFT_S - 0.1
	assert_array(Codec.change_key(Codec.encode(a))).is_equal(Codec.change_key(Codec.encode(b)))
	b["clock"] = CLOCK_S + 1.0
	assert_array(Codec.change_key(Codec.encode(a))).is_not_equal(Codec.change_key(Codec.encode(b)))


func test_change_key_sees_health_rancune_and_menu() -> void:
	var base := Codec.change_key(Codec.encode(_sample()))
	var hurt := _sample()
	hurt["teams"]["rouge"]["hp"] = HP_ROUGE - 1.0
	assert_array(Codec.change_key(Codec.encode(hurt))).is_not_equal(base)
	var paid := _sample()
	paid["teams"]["rouge"]["rancune"] = RANCUNE_ROUGE + 5.0
	assert_array(Codec.change_key(Codec.encode(paid))).is_not_equal(base)
	var menu := _sample()
	menu["teams"]["bleu"]["menu"] = ["", "", "", "full"]
	assert_array(Codec.change_key(Codec.encode(menu))).is_not_equal(base)


func test_state_fits_the_event_size_limit() -> void:
	var s := _sample()
	for team: String in Codec.TEAMS:
		var menu: Array = []
		menu.resize(Codec.MENU_MAX + 4)
		menu.fill("funds")
		s["teams"][team]["menu"] = menu
	var bytes := Codec.encode(s)
	assert_int(bytes.size()).is_less_equal(EventBatch.PVP_STATE_MAX)
	assert_bool(EventBatch.valid([EventBatch.E_PVP, bytes])).is_true()
	assert_int((Codec.decode(bytes)["teams"]["rouge"]["menu"] as Array).size()).is_equal(Codec.MENU_MAX)


func test_pvp_events_are_checked_by_shape() -> void:
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "send_launched", ["rouge", "pack", 4]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "boss_withdrew", []])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "send_launched", ["rouge", "pack"]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "inconnu", []])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "curse_changed", ["rouge", "curse_fog", true, [1]]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_PVP, "pas des octets"])).is_false()


func test_unknown_menu_reason_closes_the_send_instead_of_opening_it() -> void:
	# Arrange : un motif que le codec ne connaît pas (ajouté plus tard côté règles)
	var s := _sample()
	s["teams"]["rouge"]["menu"] = ["", "motif_futur", "cooldown"]
	# Act
	var menu: Array = Codec.decode(Codec.encode(s))["teams"]["rouge"]["menu"]
	# Assert : « unknown » (envoi refusé à l'affichage), jamais « » (envoi possible)
	assert_str(str(menu[0])).is_equal("")
	assert_str(str(menu[1])).is_equal("unknown")
	assert_str(str(menu[2])).is_equal("cooldown")
	# l'équipe au menu plus court : entrées manquantes fermées elles aussi
	s["teams"]["bleu"]["menu"] = [""]
	var short: Array = Codec.decode(Codec.encode(s))["teams"]["bleu"]["menu"]
	assert_str(str(short[1])).is_equal("unknown")


func test_end_game_amounts_are_not_dropped_by_event_bounds() -> void:
	# Rancune d'un boss de fin de partie et or d'un cadeau : au-delà des 1 000 des impacts de boss
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "boss_defeated", ["bleu", 48000.0, 2500.0]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "gift_resolved", ["bleu", "gold", 12500, false]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "boss_defeated", ["bleu", INF, 0.0]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "boss_defeated", ["bleu", "beaucoup", 0.0]])).is_false()


func test_dated_breach_event_carries_two_flags_and_a_host_tick() -> void:
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "breach", [true, false, 216000]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "breach", [true, false, 12.5]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "breach", [1, 0, 9000]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "breach", [true, false]])).is_false()

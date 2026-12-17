extends GdUnitTestSuite
## Plan PvP lot 6 : écran de fin PvP (`pvp_end_model.gd`) : résultat par équipe, raison, bilan par joueur ;
## compteurs du bilan (`pvp_match_stats.gd`).

const Model := preload("res://src/ui/pvp_end_model.gd")
const Stats := preload("res://src/gameplay/pvp/pvp_match_stats.gd")
const TIME_S := 754.0

var _saved_locale := ""


func before_test() -> void:
	_saved_locale = TranslationServer.get_locale()
	TranslationServer.set_locale("fr")


func after_test() -> void:
	TranslationServer.set_locale(_saved_locale)


func _players() -> Array:
	return [
		{"slot": 3, "hero_id": "severe", "name": "Sévère", "is_local": false, "bot": true, "kills": 12, "hero_damage": 80,
			"kos": 0, "deaths": 2, "foreuse_damage": 4},
		{"slot": 1, "hero_id": "fantassin", "name": "Fantassin", "is_local": true, "bot": false, "kills": 30,
			"hero_damage": 240, "kos": 3, "deaths": 1, "foreuse_damage": 9},
		{"slot": 2, "hero_id": "breche", "name": "Brèche", "is_local": false, "bot": true, "kills": 21, "hero_damage": 150,
			"kos": 2, "deaths": 1, "foreuse_damage": 0},
		{"slot": 4, "hero_id": "demain_9", "name": "Demain-9", "is_local": false, "bot": true, "kills": 9, "hero_damage": 60,
			"kos": 1, "deaths": 3, "foreuse_damage": 2},
	]


func _teams() -> Dictionary:
	return {"rouge": {"spent": 140, "sends": 6, "bosses": 1, "foreuse": 0.62},
		"bleu": {"spent": 90, "sends": 4, "bosses": 0, "foreuse": 0.0}}


func test_result_is_read_from_the_local_team() -> void:
	assert_str(Model.result("rouge", "rouge")).is_equal("won")
	assert_str(Model.result("bleu", "rouge")).is_equal("lost")
	assert_str(Model.result("rouge", "bleu")).is_equal("lost")
	assert_str(Model.result("", "rouge")).is_equal("draw")


func test_title_follows_the_result() -> void:
	assert_str(tr(Model.title_key("won"))).is_equal("VICTOIRE")
	assert_str(tr(Model.title_key("lost"))).is_equal("DÉFAITE")
	assert_str(tr(Model.title_key("draw"))).is_equal("ÉGALITÉ")
	# Abandon : atteint en jeu par le menu pause (`debordement_director.gd > abandon_local`, test d'intégration)
	assert_str(tr(Model.reason_key("lost", "abandoned"))).is_equal("Partie abandonnée.")


func test_every_reason_has_its_own_translated_text() -> void:
	var seen := {}
	for reason: String in ["foreuse", "timeout"]:
		for res: String in ["won", "lost", "draw"]:
			var key := Model.reason_key(res, reason)
			var text := Model.reason_text(res, reason, false)
			assert_str(text).is_not_equal(key)
			assert_str(text).is_not_empty()
			seen[text] = true
	assert_int(seen.size()).is_equal(6)
	assert_str(Model.reason_text("won", "inconnu", false)).is_not_equal("pvp.end.reason.other")


func test_sudden_death_is_named_when_a_foreuse_falls() -> void:
	var plain := Model.reason_text("won", "foreuse", false)
	var sudden := Model.reason_text("won", "foreuse", true)
	assert_str(sudden).contains(plain)
	assert_str(sudden).contains("Mort subite")
	assert_str(Model.reason_text("won", "timeout", true)).is_equal(Model.reason_text("won", "timeout", false))


func test_build_puts_my_team_first_with_its_players_by_slot() -> void:
	var data := Model.build("rouge", "foreuse", false, "rouge", TIME_S, _players(), _teams())
	assert_str(str(data["result"])).is_equal("won")
	assert_str(str(data["title"])).is_equal("VICTOIRE")
	assert_str(str(data["time"])).contains("12:34")
	var teams: Array = data["teams"]
	assert_int(teams.size()).is_equal(2)
	assert_str(str(teams[0]["id"])).is_equal("rouge")
	assert_bool(bool(teams[0]["mine"])).is_true()
	assert_bool(bool(teams[0]["won"])).is_true()
	assert_bool(bool(teams[1]["won"])).is_false()
	var slots: Array = (teams[0]["players"] as Array).map(func(p: Dictionary) -> int: return int(p["slot"]))
	assert_array(slots).is_equal([1, 3])
	slots = (teams[1]["players"] as Array).map(func(p: Dictionary) -> int: return int(p["slot"]))
	assert_array(slots).is_equal([2, 4])
	assert_int(int(teams[0]["players"][0]["hero_damage"])).is_equal(240)
	assert_int(int(teams[0]["players"][0]["kills"])).is_equal(30)
	assert_str(str(teams[0]["foreuse_text"])).is_equal("62")
	assert_str(str(teams[1]["foreuse_text"])).is_equal("0")
	assert_int(int(teams[0]["bosses"])).is_equal(1)
	assert_int(int(teams[0]["players"][0]["kos"])).is_equal(3)
	assert_int(int(teams[0]["players"][0]["deaths"])).is_equal(1)
	assert_int(int(teams[0]["players"][0]["foreuse_damage"])).is_equal(9)
	assert_int(int(teams[0]["spent"])).is_equal(140)
	assert_int(int(teams[1]["sends"])).is_equal(4)


func test_build_from_the_blue_side_shows_blue_first_and_a_loss() -> void:
	var data := Model.build("rouge", "timeout", false, "bleu", TIME_S, _players(), _teams())
	assert_str(str(data["result"])).is_equal("lost")
	assert_str(str(data["teams"][0]["id"])).is_equal("bleu")
	assert_bool(bool(data["teams"][1]["won"])).is_true()


func test_draw_has_no_winning_team() -> void:
	var data := Model.build("", "timeout", false, "rouge", TIME_S, _players(), _teams())
	assert_str(str(data["title"])).is_equal("ÉGALITÉ")
	for team: Dictionary in data["teams"]:
		assert_bool(bool(team["won"])).is_false()


func test_team_lines_carry_foreuse_spent_sends_and_bosses() -> void:
	var team := {"foreuse_text": "62", "spent": 140, "sends": 6, "bosses": 1}
	assert_str(Model.foreuse_line(team)).is_equal("Foreuse 62 %")
	assert_str(Model.team_line(team)).is_equal("Rancune dépensée 140  ·  Envois 6  ·  Boss communs 1")


func test_foreuse_percent_never_contradicts_the_verdict() -> void:
	# Mêmes entiers, Foreuses différentes : une décimale
	assert_array(Model.foreuse_texts(0.624, 0.616)).is_equal(["62,4", "61,6"])
	# Presque détruite : jamais « 0 » tant qu'il reste des PV
	assert_array(Model.foreuse_texts(0.004, 0.5)).is_equal(["1", "50"])
	assert_array(Model.foreuse_texts(0.0, 0.5)).is_equal(["0", "50"])
	# Vraie égalité : entiers
	assert_array(Model.foreuse_texts(0.62, 0.62)).is_equal(["62", "62"])
	assert_array(Model.foreuse_texts(0.004, 0.006)).is_equal(["0,4", "0,6"])


func test_best_value_of_each_column_is_marked_and_fewest_deaths_win() -> void:
	var best := Model.best_values(_players())
	assert_dict(best).is_equal({"hero_damage": 240, "kos": 3, "deaths": 1, "foreuse_damage": 9, "kills": 30})
	var data := Model.build("rouge", "foreuse", false, "rouge", TIME_S, _players(), _teams())
	var me: Dictionary = data["teams"][0]["players"][0]
	assert_array(me["best"]).contains_exactly_in_any_order(["hero_damage", "kos", "deaths", "foreuse_damage", "kills"])
	var breche: Dictionary = data["teams"][1]["players"][0]
	assert_array(breche["best"]).is_equal(["deaths"])
	assert_array(data["teams"][1]["players"][1]["best"]).is_empty()


func test_a_column_where_nobody_did_anything_has_no_best_value() -> void:
	var players := _players()
	for p: Dictionary in players:
		p["kos"] = 0
		p["deaths"] = 0
	var best := Model.best_values(players)
	assert_bool(best.has("kos")).is_false()
	assert_bool(best.has("deaths")).is_false()


func test_match_closed_by_the_server_is_never_titled_a_draw() -> void:
	var data := Model.build("", "abandoned", false, "rouge", TIME_S, _players(), _teams(), "lost")
	assert_str(str(data["result"])).is_equal("lost")
	assert_str(str(data["title"])).is_equal("DÉFAITE")
	assert_str(str(data["reason"])).is_equal("Partie abandonnée.")
	for team: Dictionary in data["teams"]:
		assert_bool(bool(team["won"])).is_false()


func test_stats_count_per_slot_and_per_team() -> void:
	var s := Stats.new()
	assert_bool(s.is_blank()).is_true()
	s.add_hero_damage(1, 40)
	s.add_hero_damage(1, 2)
	s.add_hero_damage(0, 99)
	s.add_hero_damage(2, -5)
	s.add_foreuse_damage(1, 1.0)
	s.add_foreuse_damage(1, 0.5)
	s.add_ko(1, 2)
	s.add_ko(0, 2)   # tué par un monstre : K.O. subi, crédité à personne
	s.add_send("rouge", 8)
	s.add_send("rouge", 12)
	s.add_send("vert", 50)
	s.add_boss("bleu")
	s.add_boss("")
	assert_bool(s.is_blank()).is_false()
	assert_dict(s.player(1)).is_equal({"hero_damage": 42, "kos": 1, "deaths": 0, "foreuse_damage": 2})
	assert_dict(s.player(2)).is_equal({"hero_damage": 0, "kos": 0, "deaths": 2, "foreuse_damage": 0})
	assert_dict(s.team("rouge")).is_equal({"spent": 20, "sends": 2, "bosses": 0})
	assert_dict(s.team("bleu")).is_equal({"spent": 0, "sends": 0, "bosses": 1})

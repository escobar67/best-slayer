extends GdUnitTestSuite
## Plan PvP lot 6 : salon 2v2 local du Débordement (`pvp_lobby_model.gd`) : équipes par emplacement, choix du héros,
## tirage des bots « aléatoires » d'après la graine.

const Model := preload("res://src/ui/pvp_lobby_model.gd")
const HEROES := ["fantassin", "breche", "severe", "demain_9"]
const SEED_A := 20261216
const SEED_B := 77


func test_slots_one_and_three_face_two_and_four() -> void:
	assert_array(Model.team_slots("rouge")).is_equal([1, 3])
	assert_array(Model.team_slots("bleu")).is_equal([2, 4])


func test_defaults_put_the_local_hero_in_slot_one_and_random_bots() -> void:
	var c := Model.defaults("severe")
	assert_str(str(c[1])).is_equal("severe")
	for slot: int in [2, 3, 4]:
		assert_str(str(c[slot])).is_equal(Model.RANDOM)


func test_cycle_walks_bot_options_and_wraps() -> void:
	var c := Model.defaults("fantassin")
	c = Model.cycle(c, 2, 1, HEROES)
	assert_str(str(c[2])).is_equal("fantassin")
	c = Model.cycle(c, 2, -1, HEROES)
	assert_str(str(c[2])).is_equal(Model.RANDOM)
	c = Model.cycle(c, 2, -1, HEROES)
	assert_str(str(c[2])).is_equal("demain_9")


func test_local_slot_only_takes_playable_heroes_and_never_random() -> void:
	var c := Model.defaults("fantassin")
	c = Model.cycle(c, 1, 1, HEROES, ["fantassin", "severe"])
	assert_str(str(c[1])).is_equal("severe")
	c = Model.cycle(c, 1, 1, HEROES, ["fantassin", "severe"])
	assert_str(str(c[1])).is_equal("fantassin")


func test_cycle_does_not_change_the_given_choices() -> void:
	var c := Model.defaults("fantassin")
	Model.cycle(c, 3, 1, HEROES)
	assert_str(str(c[3])).is_equal(Model.RANDOM)


func test_resolve_keeps_chosen_heroes_and_marks_local_and_bots() -> void:
	var players := Model.resolve({1: "breche", 2: "severe", 3: "fantassin", 4: "demain_9"}, SEED_A, HEROES)
	assert_int(players.size()).is_equal(4)
	var ids: Array = players.map(func(p: Dictionary) -> String: return str(p["hero_id"]))
	assert_array(ids).is_equal(["breche", "severe", "fantassin", "demain_9"])
	assert_bool(bool(players[0]["is_local"])).is_true()
	assert_bool(bool(players[0]["bot"])).is_false()
	for i: int in [1, 2, 3]:
		assert_bool(bool(players[i]["bot"])).is_true()
		assert_bool(bool(players[i]["is_local"])).is_false()
		assert_int(int(players[i]["slot"])).is_equal(i + 1)


func test_random_bots_are_the_same_for_the_same_seed() -> void:
	var c := Model.defaults("fantassin")
	assert_array(Model.resolve(c, SEED_A, HEROES)).is_equal(Model.resolve(c, SEED_A, HEROES))


func test_random_bots_take_heroes_not_yet_taken() -> void:
	for seed: int in [SEED_A, SEED_B, 1, 2, 3]:
		var ids: Array = Model.resolve(Model.defaults("fantassin"), seed, HEROES).map(
			func(p: Dictionary) -> String: return str(p["hero_id"]))
		ids.sort()
		var all := HEROES.duplicate()
		all.sort()
		assert_array(ids).is_equal(all)


func test_random_draw_depends_on_the_seed() -> void:
	var seen := {}
	for seed in 40:
		seen[str(Model.resolve(Model.defaults("fantassin"), seed, HEROES)[1]["hero_id"])] = true
	assert_int(seen.size()).is_greater(1)


func test_slot_labels_are_read_from_the_local_player() -> void:
	assert_str(Model.slot_label_key(1)).is_equal("pvp.lobby.you")
	assert_str(Model.slot_label_key(3)).is_equal("pvp.lobby.ally_bot")
	assert_str(Model.slot_label_key(2)).is_equal("pvp.lobby.enemy_bot")
	assert_str(Model.slot_label_key(4)).is_equal("pvp.lobby.enemy_bot")


func test_loading_info_names_the_mode_map_and_the_four_players() -> void:
	var players := Model.resolve(Model.defaults("fantassin"), SEED_A, HEROES)
	var info := Model.loading_info(players)
	assert_str(str(info["mode"])).is_equal("debordement")
	assert_str(str(info["map"])).is_equal("debordement")
	assert_str(str(info["difficulty"])).is_equal("")
	assert_int((info["players"] as Array).size()).is_equal(4)
	assert_int(int(info["my_slot"])).is_equal(1)

extends GdUnitTestSuite
## Couvre : Soigneur (2026-12-16, GDD IA ennemie § Les types et § Soigneur) — règles pures du soin (montant, plafond
## par cible, borne aux PV max, Élite ciblée réduite, jamais lui-même ni un boss, cibles les plus blessées d'abord,
## ordre déterministe), du déplacement (fuite, retrait derrière les alliés, laisse de l'arène), données de
## `enemies.json > types > soigneur`, vagues (`arena_waves.json`) et couleur du soin hors palette de danger.

const Soigneur := preload("res://src/gameplay/enemies/soigneur.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const CFG := {"radius": 7.0, "fraction": 0.15, "elite_target_mult": 0.5, "cap_fraction": 0.6, "min_missing": 0.05,
		"max_targets": 3}
const MOVE := {"flee_distance": 5.5, "flee_speed_mult": 1.15, "retreat_offset": 3.0, "keep_distance": 10.0,
		"arrive_distance": 0.8, "leash_radius": 16.0, "center": Vector3.ZERO}


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func _c(pos: Vector3, hp: float, mx := 100.0, extra := {}) -> Dictionary:
	var c := {"pos": pos, "health": hp, "max_health": mx, "healed": 0.0, "elite": false, "boss": false,
			"self": false, "dead": false, "hidden": false}
	c.merge(extra, true)
	return c


func test_heal_amount_is_a_fraction_of_max_health() -> void:
	assert_float(Soigneur.heal_amount(100.0, 40.0, 0.0, false, CFG)).is_equal_approx(15.0, 0.001)


func test_heal_amount_never_exceeds_missing_health() -> void:
	assert_float(Soigneur.heal_amount(100.0, 95.0, 0.0, false, CFG)).is_equal_approx(5.0, 0.001)
	assert_float(Soigneur.heal_amount(100.0, 100.0, 0.0, false, CFG)).is_equal(0.0)


func test_heal_amount_stops_at_the_cumulative_cap() -> void:
	assert_float(Soigneur.heal_amount(100.0, 10.0, 50.0, false, CFG)).is_equal_approx(10.0, 0.001)
	assert_float(Soigneur.heal_amount(100.0, 10.0, 60.0, false, CFG)).is_equal(0.0)


func test_elite_target_receives_reduced_heal() -> void:
	assert_float(Soigneur.heal_amount(500.0, 100.0, 0.0, true, CFG)).is_equal_approx(37.5, 0.001)


func test_never_targets_self_boss_dead_hidden_or_healthy() -> void:
	var o := Vector3.ZERO
	assert_bool(Soigneur.is_valid_target(o, _c(Vector3(1, 0, 0), 50.0), CFG)).is_true()
	assert_bool(Soigneur.is_valid_target(o, _c(Vector3(1, 0, 0), 50.0, 100.0, {"self": true}), CFG)).is_false()
	assert_bool(Soigneur.is_valid_target(o, _c(Vector3(1, 0, 0), 50.0, 100.0, {"boss": true}), CFG)).is_false()
	assert_bool(Soigneur.is_valid_target(o, _c(Vector3(1, 0, 0), 50.0, 100.0, {"dead": true}), CFG)).is_false()
	assert_bool(Soigneur.is_valid_target(o, _c(Vector3(1, 0, 0), 50.0, 100.0, {"hidden": true}), CFG)).is_false()
	assert_bool(Soigneur.is_valid_target(o, _c(Vector3(1, 0, 0), 97.0), CFG)).is_false()   # manque 3 % < 5 %
	assert_bool(Soigneur.is_valid_target(o, _c(Vector3(1, 0, 0), 95.0), CFG)).is_true()    # 5 % : limite incluse


func test_targets_beyond_radius_are_ignored() -> void:
	assert_bool(Soigneur.is_valid_target(Vector3.ZERO, _c(Vector3(7.0, 0, 0), 10.0), CFG)).is_true()
	assert_bool(Soigneur.is_valid_target(Vector3.ZERO, _c(Vector3(7.2, 0, 0), 10.0), CFG)).is_false()


func test_select_picks_most_wounded_first_up_to_max_targets() -> void:
	var list := [_c(Vector3(1, 0, 0), 80.0), _c(Vector3(2, 0, 0), 20.0), _c(Vector3(3, 0, 0), 50.0),
			_c(Vector3(4, 0, 0), 60.0), _c(Vector3(0, 0, 1), 100.0)]
	var picks := Soigneur.select_targets(Vector3.ZERO, list, CFG)
	assert_int(picks.size()).is_equal(3)
	assert_float(float(picks[0]["health"])).is_equal(20.0)
	assert_float(float(picks[1]["health"])).is_equal(50.0)
	assert_float(float(picks[2]["health"])).is_equal(60.0)


func test_select_is_deterministic_whatever_the_input_order() -> void:
	var a := _c(Vector3(2, 0, 0), 50.0)
	var b := _c(Vector3(-2, 0, 0), 50.0)
	var c := _c(Vector3(0, 0, 1), 50.0)
	var first := Soigneur.select_targets(Vector3.ZERO, [a, b, c], CFG)
	var second := Soigneur.select_targets(Vector3.ZERO, [c, b, a], CFG)
	for i in first.size():
		assert_vector(first[i]["pos"] as Vector3).is_equal(second[i]["pos"] as Vector3)
	assert_vector(first[0]["pos"] as Vector3).is_equal(Vector3(0, 0, 1))   # le plus proche à blessure égale


func test_flees_when_the_hero_is_close() -> void:
	var v := Soigneur.move_velocity(Vector3(0, 0, -3), Vector3.ZERO, true, Vector3.ZERO, false, 3.6, MOVE)
	assert_float(v.length()).is_equal_approx(3.6 * 1.15, 0.001)
	assert_float(v.z).is_less(0.0)


func test_retreats_behind_allies_away_from_the_hero() -> void:
	# Héros en z = 0, alliés en z = −8 : il vise z = −11 (3 m derrière eux)
	var v := Soigneur.move_velocity(Vector3(0, 0, -7), Vector3.ZERO, true, Vector3(0, 0, -8), true, 3.6, MOVE)
	assert_float(v.z).is_less(0.0)
	var rest := Soigneur.move_velocity(Vector3(0, 0, -11), Vector3.ZERO, true, Vector3(0, 0, -8), true, 3.6, MOVE)
	assert_vector(rest).is_equal(Vector3.ZERO)


func test_alone_he_keeps_his_distance() -> void:
	var rest := Soigneur.move_velocity(Vector3(10, 0, 0), Vector3.ZERO, true, Vector3.ZERO, false, 3.6, MOVE)
	assert_vector(rest).is_equal(Vector3.ZERO)
	var closer := Soigneur.move_velocity(Vector3(20, 0, 0), Vector3.ZERO, true, Vector3.ZERO, false, 3.6, MOVE)
	assert_float(closer.x).is_less(0.0)


func test_leash_keeps_him_inside_the_arena_while_fleeing() -> void:
	var v := Soigneur.move_velocity(Vector3(17, 0, 0), Vector3(13, 0, 0), true, Vector3.ZERO, false, 3.6, MOVE)
	assert_float(v.x).is_less_equal(0.0001)
	assert_float(v.length()).is_greater(1.0)   # il glisse le long du bord au lieu de s'arrêter


func test_no_hero_no_movement() -> void:
	assert_vector(Soigneur.move_velocity(Vector3(3, 0, 0), Vector3.ZERO, false, Vector3.ZERO, false, 3.6, MOVE)) \
			.is_equal(Vector3.ZERO)


func test_data_is_valid() -> void:
	var all := _json("res://assets/data/enemies.json")
	var d: Dictionary = all["types"]["soigneur"]
	assert_float(float(d["health"])).is_less(float(all["types"]["faucheur"]["health"]))   # fragile : cible prioritaire
	assert_float(float(d["damage"])).is_equal(0.0)                                         # aucune attaque propre
	assert_float(float(d["windup"])).is_greater_equal(float(all["min_telegraph"]))
	assert_float(float(d["heal_fraction"])).is_between(0.01, 0.5)
	assert_float(float(d["heal_cap_fraction"])).is_between(float(d["heal_fraction"]), 1.0)
	assert_float(float(d["elite_target_mult"])).is_between(0.0, 1.0)
	assert_float(float(d["flee_distance"])).is_less(float(d["keep_distance"]))
	assert_float(float(d["heal_interval"])).is_greater(float(d["windup"]) + float(d["active"]) + float(d["recover"]))
	assert_int(int(d["max_targets"])).is_greater(0)


func test_heal_colour_is_pale_and_far_from_danger_colours() -> void:
	var c := Color(str(_json("res://assets/data/enemies.json")["types"]["soigneur"]["heal_color"]))
	assert_float(c.s).is_less(0.15)    # nacre presque blanche : aucune teinte de danger saturée
	assert_float(c.v).is_greater(0.9)
	var fb := _json("res://assets/data/feedback.json")
	assert_str(str(fb["telegraph"]["colors"]["soigneur"]).to_upper()).is_equal("#" + c.to_html(false).to_upper())
	# Énergie du Fantassin (turquoise #40F2D9) : même famille de teinte, mais bien plus saturée
	assert_float(Color("#40F2D9").s - c.s).is_greater(0.5)


func test_waves_bring_one_or_two_healers_from_wave_seven() -> void:
	var cfg := _json("res://assets/data/arena_waves.json")
	var enemy_cfg := _json("res://assets/data/enemies.json")
	var max_seen := 0
	for seed in 200:
		for e: Dictionary in WaveComposer.compose(6, "", 1, cfg, enemy_cfg, GameRng.new(seed), GameRng.new(seed + 7)):
			assert_bool(str(e["type"]) == "soigneur" and not bool(e["elite"])).is_false()
		var n := 0
		for e: Dictionary in WaveComposer.compose(12, "", 1, cfg, enemy_cfg, GameRng.new(seed), GameRng.new(seed + 7)):
			if str(e["type"]) == "soigneur" and not bool(e["elite"]):
				n += 1
		max_seen = maxi(max_seen, n)
	assert_int(max_seen).is_between(1, 2)

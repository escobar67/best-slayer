extends GdUnitTestSuite
## Cerveau des bots du Débordement (plan PvP lot 7, `pvp_bot_brain.gd`) : choix d'utilité (défense prioritaire sous
## pression, invasion seulement en Brèche, repli sous le seuil de PV, un bot reste défendre, boss commun), cible de
## monstre (partage, poids de débordement), envois en suite tournante (réserve, cadence, une Chair lourde par Brèche),
## déplacement (marches simulées dans l'arène réelle), et déterminisme (mêmes entrées, mêmes décisions).
## Les seuils viennent de `pvp.json > modes.debordement > bots` : les essais se placent de part et d'autre.

const GameData := preload("res://src/core/game_data.gd")
const Brain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")

## Écart posé de part et d'autre d'un seuil des données.
const STEP := 0.05

var cfg: Dictionary
var layout: Dictionary
var arena: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("pvp")["modes"]["debordement"]["bots"]
	arena = GameData.get_domain("arena_debordement")
	layout = arena["layout"]


## État d'un bot en pleine forme, chez lui, moitié calme, Brèche fermée, libre de partir ; `over` remplace des champs.
func _ctx(over := {}) -> Dictionary:
	var c := {"hp_ratio": 1.0, "in_home": true, "pressure": 0.0, "breach_open": false, "breach_left_s": 0.0,
		"boss_active": false, "anchor": false, "ally_home": true, "solo": false, "escort_boss": false,
		"home_dist": 0.0, "enemy_hp_ratio": 1.0, "prev_goal": Brain.DEFEND}
	c.merge(over, true)
	return c


func _breach(over := {}) -> Dictionary:
	var c := _ctx({"breach_open": true, "breach_left_s": float(cfg["invade"]["min_time_left_s"]) + 10.0})
	c.merge(over, true)
	return c


# --- Buts ----------------------------------------------------------------------------------------

func test_defends_by_default() -> void:
	assert_str(Brain.decide(_ctx(), cfg)).is_equal(Brain.DEFEND)


func test_invades_only_while_a_breach_is_open() -> void:
	assert_str(Brain.decide(_breach(), cfg)).is_equal(Brain.INVADE)
	assert_str(Brain.decide(_breach({"breach_open": false}), cfg)).is_equal(Brain.DEFEND)
	# déjà parti : la Brèche qui se referme le ramène à la défense
	assert_str(Brain.decide(_breach({"breach_open": false, "prev_goal": Brain.INVADE, "in_home": false}), cfg)) \
		.is_equal(Brain.DEFEND)


func test_defense_wins_when_pressure_is_high_even_with_breach_and_boss() -> void:
	var high := float(cfg["boss"]["leave_pressure"]) + STEP
	for prev: String in Brain.GOALS:
		var goal := Brain.decide(_breach({"pressure": high, "boss_active": true, "prev_goal": prev}), cfg)
		assert_str(goal).is_equal(Brain.DEFEND)


func test_invasion_needs_a_calm_half() -> void:
	var limit := float(cfg["invade"]["max_pressure"])
	assert_str(Brain.decide(_breach({"pressure": limit + STEP}), cfg)).is_equal(Brain.DEFEND)
	assert_str(Brain.decide(_breach({"pressure": 0.0}), cfg)).is_equal(Brain.INVADE)


func test_invasion_needs_a_favorable_hp_ratio() -> void:
	var min_hp := float(cfg["invade"]["min_hp"])
	assert_str(Brain.decide(_breach({"hp_ratio": min_hp - STEP, "enemy_hp_ratio": 0.1}), cfg)).is_equal(Brain.DEFEND)
	# en forme, mais l'adversaire l'est davantage : on reste
	assert_str(Brain.decide(_breach({"hp_ratio": min_hp + STEP, "enemy_hp_ratio": 1.0}), cfg)).is_equal(Brain.DEFEND)
	assert_str(Brain.decide(_breach({"hp_ratio": min_hp + STEP, "enemy_hp_ratio": min_hp}), cfg)).is_equal(Brain.INVADE)


func test_invasion_not_started_when_the_breach_is_about_to_close() -> void:
	var left := float(cfg["invade"]["min_time_left_s"]) - 1.0
	assert_str(Brain.decide(_breach({"breach_left_s": left}), cfg)).is_equal(Brain.DEFEND)
	# déjà engagé : il finit sa Brèche
	assert_str(Brain.decide(_breach({"breach_left_s": left, "prev_goal": Brain.INVADE, "in_home": false}), cfg)) \
		.is_equal(Brain.INVADE)


func test_retreats_under_the_hp_threshold_away_from_home() -> void:
	var low := float(cfg["retreat"]["hp"]) - STEP
	for prev: String in [Brain.INVADE, Brain.BOSS]:
		var goal := Brain.decide(_breach({"hp_ratio": low, "in_home": false, "prev_goal": prev, "boss_active": true,
			"enemy_hp_ratio": 0.0}), cfg)
		assert_str(goal).is_equal(Brain.RETREAT)
	# juste au-dessus du seuil, l'invasion engagée continue
	var above := float(cfg["retreat"]["hp"]) + STEP
	assert_str(Brain.decide(_breach({"hp_ratio": above, "in_home": false, "prev_goal": Brain.INVADE,
		"enemy_hp_ratio": 0.0}), cfg)).is_equal(Brain.INVADE)


func test_retreat_threshold_rises_with_the_distance_home() -> void:
	var ret: Dictionary = cfg["retreat"]
	assert_float(Brain.retreat_hp(0.0, cfg)).is_equal(float(ret["hp"]))
	assert_float(Brain.retreat_hp(1000.0, cfg)).is_equal(float(ret["hp_max"]))
	assert_float(float(ret["hp_max"])).is_greater(float(ret["hp"]))
	# mêmes PV, entre le seuil de base et le plafond : on reste près de chez soi, on rentre de loin
	var hp := (float(ret["hp"]) + float(ret["hp_max"])) * 0.5
	var far := (float(ret["hp_max"]) - float(ret["hp"])) / float(ret["hp_per_m"])
	var near := _breach({"hp_ratio": hp, "in_home": false, "home_dist": 1.0, "prev_goal": Brain.INVADE, "enemy_hp_ratio": 0.0})
	assert_str(Brain.decide(near, cfg)).is_equal(Brain.INVADE)
	near["home_dist"] = far
	assert_str(Brain.decide(near, cfg)).is_equal(Brain.RETREAT)


func test_engaged_invasion_is_dropped_when_the_hp_ratio_turns_against_the_bot() -> void:
	var abort := float(cfg["invade"]["abort_hp_ratio"])
	var hp := float(cfg["retreat"]["hp_max"]) + STEP   # au-dessus de tout seuil de repli : c'est bien le rapport qui joue
	var c := _breach({"hp_ratio": hp, "in_home": false, "prev_goal": Brain.INVADE, "enemy_hp_ratio": hp / abort - STEP})
	assert_str(Brain.decide(c, cfg)).is_equal(Brain.INVADE)
	c["enemy_hp_ratio"] = minf(hp / abort + STEP, 1.0)
	assert_float(hp).is_less(float(c["enemy_hp_ratio"]) * abort)
	assert_str(Brain.decide(c, cfg)).is_equal(Brain.DEFEND)


func test_retreat_holds_until_home_and_does_not_bounce_back() -> void:
	var mid := (float(cfg["retreat"]["hp"]) + float(cfg["retreat"]["recover_hp"])) * 0.5
	# PV un peu remontés en chemin : il rentre quand même
	assert_str(Brain.decide(_breach({"hp_ratio": mid, "in_home": false, "prev_goal": Brain.RETREAT,
		"enemy_hp_ratio": 0.0}), cfg)).is_equal(Brain.RETREAT)
	# rentré, toujours blessé : il défend, il ne repart pas
	assert_str(Brain.decide(_breach({"hp_ratio": mid, "in_home": true, "prev_goal": Brain.RETREAT,
		"enemy_hp_ratio": 0.0}), cfg)).is_equal(Brain.DEFEND)


func test_one_bot_stays_home() -> void:
	# la sentinelle ne part jamais, ni en Brèche ni pour le boss
	assert_str(Brain.decide(_breach({"anchor": true, "boss_active": true}), cfg)).is_equal(Brain.DEFEND)
	# l'autre ne part que si un allié vivant tient la maison
	assert_str(Brain.decide(_breach({"ally_home": false, "boss_active": true}), cfg)).is_equal(Brain.DEFEND)
	assert_str(Brain.decide(_breach({"ally_home": true}), cfg)).is_equal(Brain.INVADE)
	# l'allié quitte la maison pendant l'invasion : le bot rentre défendre
	assert_str(Brain.decide(_breach({"ally_home": false, "prev_goal": Brain.INVADE, "in_home": false}), cfg)) \
		.is_equal(Brain.DEFEND)


func test_exactly_one_of_two_bots_leaves() -> void:
	var sentinel := Brain.decide(_breach({"anchor": true, "ally_home": true}), cfg)
	var rover := Brain.decide(_breach({"anchor": false, "ally_home": true}), cfg)
	assert_str(sentinel).is_equal(Brain.DEFEND)
	assert_str(rover).is_equal(Brain.INVADE)


func test_solo_bot_may_leave() -> void:
	assert_str(Brain.decide(_breach({"solo": true, "ally_home": false}), cfg)).is_equal(Brain.INVADE)


func test_goes_to_the_common_boss_when_home_is_calm() -> void:
	assert_str(Brain.decide(_breach({"boss_active": true}), cfg)).is_equal(Brain.BOSS)
	var busy := float(cfg["boss"]["max_pressure"]) + STEP
	assert_str(Brain.decide(_breach({"boss_active": true, "pressure": busy}), cfg)).is_equal(Brain.DEFEND)


func test_leaves_the_boss_when_the_drill_overflows() -> void:
	var at_boss := {"boss_active": true, "prev_goal": Brain.BOSS, "in_home": false}
	var busy := float(cfg["boss"]["max_pressure"]) + STEP
	var over := at_boss.duplicate()
	over["pressure"] = busy
	assert_str(Brain.decide(_breach(over), cfg)).is_equal(Brain.BOSS)   # engagé : il reste un peu au-delà du seuil d'entrée
	over["pressure"] = float(cfg["boss"]["leave_pressure"])
	assert_str(Brain.decide(_breach(over), cfg)).is_equal(Brain.DEFEND)


func test_bot_escorts_its_human_ally_to_the_boss_only_when_home_is_nearly_empty() -> void:
	var bo: Dictionary = cfg["boss"]
	var c := _breach({"boss_active": true, "ally_home": false, "escort_boss": true})
	assert_str(Brain.decide(c, cfg)).is_equal(Brain.BOSS)
	c["pressure"] = float(bo["escort_max_pressure"]) + STEP
	assert_str(Brain.decide(c, cfg)).is_equal(Brain.DEFEND)
	# l'allié n'est pas au boss : personne à escorter, la maison vide retient le bot
	assert_str(Brain.decide(_breach({"boss_active": true, "ally_home": false}), cfg)).is_equal(Brain.DEFEND)
	# la sentinelle n'escorte pas ; et l'escorte ne permet pas d'envahir
	assert_str(Brain.decide(_breach({"boss_active": true, "ally_home": false, "escort_boss": true, "anchor": true}), cfg)) \
		.is_equal(Brain.DEFEND)
	assert_str(Brain.decide(_breach({"ally_home": false, "escort_boss": true}), cfg)).is_equal(Brain.DEFEND)


func test_escorting_bot_comes_home_earlier_than_a_covered_one() -> void:
	var bo: Dictionary = cfg["boss"]
	assert_float(float(bo["escort_leave_pressure"])).is_less(float(bo["leave_pressure"]))
	var c := _breach({"boss_active": true, "ally_home": false, "escort_boss": true, "prev_goal": Brain.BOSS,
		"in_home": false, "pressure": float(bo["escort_leave_pressure"]) - STEP})
	assert_str(Brain.decide(c, cfg)).is_equal(Brain.BOSS)
	c["pressure"] = float(bo["escort_leave_pressure"])
	assert_str(Brain.decide(c, cfg)).is_equal(Brain.DEFEND)


func test_boss_leave_threshold_is_the_one_that_decides() -> void:
	# juste sous `leave_pressure`, l'utilité garde le bot au boss : c'est bien le seuil des données qui le fait partir
	var c := _breach({"boss_active": true, "prev_goal": Brain.BOSS, "in_home": false,
		"pressure": float(cfg["boss"]["leave_pressure"]) - 0.01})
	assert_str(Brain.decide(c, cfg)).is_equal(Brain.BOSS)


func test_held_flag_follows_a_change_only_after_the_hold_time() -> void:
	var state := {}
	assert_bool(Brain.held_flag(state, true, 0, 90)).is_true()
	assert_bool(Brain.held_flag(state, false, 10, 90)).is_true()    # l'allié sort un instant
	assert_bool(Brain.held_flag(state, true, 20, 90)).is_true()     # … et revient : rien n'a bougé
	assert_bool(Brain.held_flag(state, false, 30, 90)).is_true()
	assert_bool(Brain.held_flag(state, false, 109, 90)).is_true()   # 90 ticks comptés depuis le dernier « vrai » (tick 20)
	assert_bool(Brain.held_flag(state, false, 110, 90)).is_false()
	assert_bool(Brain.held_flag(state, true, 111, 90)).is_false()


# --- Cible ---------------------------------------------------------------------------------------

func _monster(id: int, x: float, z: float, type := "faucheur", weight := 1.0) -> Dictionary:
	return {"id": id, "pos": Vector3(x, 0.0, z), "type": type, "weight": weight}


func test_picks_the_monster_closest_to_the_bot() -> void:
	var drill := Vector3(24.0, 0.0, 0.0)
	# le plus proche du bot gagne, même si un autre est collé à la Foreuse (c'est le nombre de vivants qui fait déborder)
	var list := [_monster(1, 22.0, 0.0), _monster(2, 11.0, 1.0), _monster(3, 16.0, -8.0)]
	assert_int(Brain.pick_monster(list, drill, Vector3(10.0, 0.0, 0.0), -1, cfg)).is_equal(1)
	assert_int(Brain.pick_monster([], drill, Vector3.ZERO, -1, cfg)).is_equal(-1)


func test_drill_distance_breaks_a_tie_between_equally_close_monsters() -> void:
	var drill := Vector3(24.0, 0.0, 0.0)
	var list := [_monster(1, 11.0, 0.0), _monster(2, 19.0, 0.0)]   # à 4 m du bot chacun
	assert_int(Brain.pick_monster(list, drill, Vector3(15.0, 0.0, 0.0), -1, cfg)).is_equal(1)


func test_petard_is_killed_first_when_distances_are_close() -> void:
	var drill := Vector3(24.0, 0.0, 0.0)
	var lead := float(cfg["target"]["danger"]["petard"]) * 0.5   # le Pétard est plus loin, de moins que sa prime
	var list := [_monster(1, 18.0, 0.0), _monster(2, 18.0 - lead, 0.0, "petard")]
	assert_int(Brain.pick_monster(list, drill, Vector3(18.0, 0.0, 0.0), -1, cfg)).is_equal(1)


func test_heavier_overflow_weight_is_killed_first() -> void:
	var drill := Vector3(24.0, 0.0, 0.0)
	var me := Vector3(15.0, 0.0, 0.0)
	var list := [_monster(1, 15.0, 3.0), _monster(2, 15.0, -3.0, "faucheur", 2.0)]   # même distance, une Élite
	assert_int(Brain.pick_monster(list, drill, me, -1, cfg)).is_equal(1)


func test_current_target_is_kept_over_an_equal_one() -> void:
	var drill := Vector3(24.0, 0.0, 0.0)
	var list := [_monster(1, 18.0, 3.0), _monster(2, 18.0, -3.0)]
	var me := Vector3(15.0, 0.0, 0.0)
	assert_int(Brain.pick_monster(list, drill, me, -1, cfg)).is_equal(0)   # égalité : le premier
	assert_int(Brain.pick_monster(list, drill, me, 2, cfg)).is_equal(1)    # déjà engagé : on finit


func test_two_bots_share_targets() -> void:
	var drill := Vector3(24.0, 0.0, 0.0)
	var list := [_monster(1, 18.0, 1.0), _monster(2, 18.0, -1.5)]
	var me := Vector3(15.0, 0.0, 0.0)
	assert_int(Brain.pick_monster(list, drill, me, -1, cfg)).is_equal(0)
	# l'allié vise déjà le premier : le bot prend l'autre, à peine plus loin
	assert_int(Brain.pick_monster(list, drill, me, -1, cfg, 1)).is_equal(1)
	# seul monstre vivant : on s'y met à deux quand même
	assert_int(Brain.pick_monster([list[0]], drill, me, -1, cfg, 1)).is_equal(0)


# --- Envois --------------------------------------------------------------------------------------

const PRICE := 8.0


func _menu() -> Array:
	var out: Array = []
	for kind: String in ["pack", "barrage", "petards", "wall", "champion", "gift", "curse_fog", "curse_heavy", "miniboss"]:
		out.append({"kind": kind, "price": PRICE, "ok": true})
	return out


func _send(over := {}) -> Dictionary:
	var s := {"rancune": 30.0, "menu": _menu(), "enemy_pressure": 0.0, "duel": false, "heavy_used": false,
		"send_index": 0, "now": 300.0, "last_send": -INF}
	s.merge(over, true)
	return s


func _sequence() -> Array[String]:
	return Brain.rotation_sequence(cfg["send"]["rotation"])


func test_rotation_sequence_gives_each_send_its_weight() -> void:
	assert_array(Brain.rotation_sequence([{"kind": "a", "weight": 2}, {"kind": "b", "weight": 1}])).is_equal(["a", "b", "a"])
	var seq := _sequence()
	var total := 0
	for e: Dictionary in cfg["send"]["rotation"]:
		total += int(e["weight"])
		assert_int(seq.count(str(e["kind"]))).is_equal(int(e["weight"]))
	assert_int(seq.size()).is_equal(total)
	# étalé : dans un tour de la suite, jamais deux fois le même envoi d'affilée
	for i in seq.size() - 1:
		assert_bool(seq[i] == seq[i + 1]).is_false()


func test_sends_follow_the_rotation_and_reach_champion_and_fog() -> void:
	var seq := _sequence()
	var seen := {}
	for i in seq.size() * 2:
		var kind := Brain.plan_send(_send({"send_index": i}), cfg)
		assert_str(kind).is_equal(seq[i % seq.size()])
		seen[kind] = true
	assert_bool(seen.has("champion")).is_true()
	assert_bool(seen.has("curse_fog")).is_true()
	assert_int(seen.size()).is_greater_equal(5)


func test_spends_regularly_above_the_reserve_even_when_the_enemy_is_calm() -> void:
	assert_str(Brain.plan_send(_send({"enemy_pressure": 0.0}), cfg)).is_not_empty()


func test_high_enemy_pressure_sends_only_pressure_kinds() -> void:
	var p := float(cfg["send"]["monsters_pressure"]) + STEP
	var allowed: Array = cfg["send"]["pressure_kinds"]
	var seq := _sequence()
	assert_bool(seq.has("gift")).is_true()
	for i in seq.size():
		assert_array(allowed).contains([Brain.plan_send(_send({"enemy_pressure": p, "send_index": i}), cfg)])
	# au tour du cadeau, calme : le cadeau ; sous pression : le suivant de la suite qui presse
	assert_str(Brain.plan_send(_send({"send_index": seq.find("gift")}), cfg)).is_equal("gift")


func test_sends_heavy_flesh_when_enemies_are_dueling_once_per_breach() -> void:
	assert_str(Brain.plan_send(_send({"duel": true}), cfg)).is_equal("curse_heavy")
	var again := Brain.plan_send(_send({"duel": true, "heavy_used": true}), cfg)
	assert_str(again).is_not_equal("curse_heavy")
	assert_str(again).is_equal(_sequence()[0])


func test_heavy_flesh_is_never_sent_outside_a_duel() -> void:
	for i in _sequence().size():
		assert_str(Brain.plan_send(_send({"send_index": i}), cfg)).is_not_equal("curse_heavy")


func test_reserve_is_kept_in_the_bank() -> void:
	var reserve := float(cfg["send"]["reserve"])
	assert_str(Brain.plan_send(_send({"rancune": reserve + PRICE - 1.0}), cfg)).is_empty()
	assert_str(Brain.plan_send(_send({"rancune": reserve + PRICE}), cfg)).is_not_empty()


func test_reserve_is_spent_to_finish_an_overflowing_enemy() -> void:
	var p := float(cfg["send"]["finish_pressure"]) + STEP
	assert_str(Brain.plan_send(_send({"enemy_pressure": p, "rancune": PRICE}), cfg)).is_not_empty()
	assert_str(Brain.plan_send(_send({"enemy_pressure": p - 2.0 * STEP, "rancune": PRICE}), cfg)).is_empty()


func test_send_cadence_is_capped() -> void:
	var gap := float(cfg["send"]["min_interval_s"])
	assert_str(Brain.plan_send(_send({"last_send": 300.0 - gap + 1.0}), cfg)).is_empty()
	assert_str(Brain.plan_send(_send({"last_send": 300.0 - gap}), cfg)).is_not_empty()


func test_refused_menu_lines_are_skipped() -> void:
	var seq := _sequence()
	var menu := _menu()
	for e: Dictionary in menu:
		if str(e["kind"]) == seq[0]:
			e["ok"] = false   # en recharge, plafond, moitié pleine, pas encore ouvert…
	assert_str(Brain.plan_send(_send({"menu": menu}), cfg)).is_equal(seq[1])


# --- Déplacement ---------------------------------------------------------------------------------

func test_yaw_and_move_point_at_the_target() -> void:
	var from := Vector3(3.0, 0.0, -2.0)
	var to := Vector3(-4.0, 0.0, 5.0)
	var yaw := Brain.yaw_to(from, to)
	var forward := Vector3.FORWARD.rotated(Vector3.UP, yaw)
	var want := (to - from).normalized()
	assert_float(forward.dot(want)).is_equal_approx(1.0, 0.001)
	# marcher vers la cible en la regardant = « avant » (y négatif), sans pas de côté
	var move := Brain.move_for(Vector2(want.x, want.z), yaw)
	assert_float(move.x).is_equal_approx(0.0, 0.001)
	assert_float(move.y).is_equal_approx(-1.0, 0.001)


func test_same_half_target_is_reached_directly() -> void:
	var target := Vector3(20.0, 0.0, 12.0)
	assert_vector(Brain.next_waypoint(Vector3(16.0, 0.0, -5.0), target, layout, cfg)).is_equal(target)


func test_other_half_is_reached_through_the_nearest_breach() -> void:
	var gaps: Array = layout["gaps_z"]
	var from := Vector3(15.0, 0.0, 10.0)
	var target := Vector3(-24.0, 0.0, 0.0)
	var entry := Brain.next_waypoint(from, target, layout, cfg)
	assert_float(entry.z).is_equal(float(gaps[0]))   # la Brèche du côté z > 0
	assert_float(entry.x).is_greater(0.0)
	# arrivé à l'entrée : on vise la sortie, de l'autre côté du mur
	var exit := Brain.next_waypoint(entry, target, layout, cfg)
	assert_float(exit.x).is_less(0.0)
	assert_float(exit.z).is_equal(float(gaps[0]))
	# de l'autre côté : droit sur la cible
	assert_vector(Brain.next_waypoint(exit, target, layout, cfg)).is_equal(target)


func test_pit_is_entered_and_left_through_its_gate() -> void:
	var pit := float(layout["pit_radius"])
	var boss := Vector3(0.0, 0.0, 0.0)
	var gate := Brain.next_waypoint(Vector3(20.0, 0.0, 9.0), boss, layout, cfg)
	assert_float(gate.z).is_equal(0.0)
	assert_float(gate.x).is_greater(pit)
	assert_vector(Brain.next_waypoint(gate, boss, layout, cfg)).is_equal(boss)
	# retour : par l'entrée du côté de la maison
	var out := Brain.next_waypoint(Vector3(2.0, 0.0, 5.0), Vector3(17.0, 0.0, 3.0), layout, cfg)
	assert_float(out.z).is_equal(0.0)
	assert_float(out.x).is_greater(0.0)
	assert_float(out.x).is_less(pit)


func test_steer_goes_around_an_obstacle_and_straight_without_one() -> void:
	var obstacles := [{"c": Vector2(5.0, 0.0), "r": 2.0}]
	var straight := Brain.steer(Vector3.ZERO, Vector3(10.0, 0.0, 6.0), obstacles, 0.5)
	assert_float(straight.angle_to(Vector2(10.0, 6.0))).is_equal_approx(0.0, 0.001)
	var around := Brain.steer(Vector3.ZERO, Vector3(10.0, 0.0, 0.0), obstacles, 0.5)
	assert_float(around.length()).is_equal_approx(1.0, 0.001)
	assert_float(absf(around.y)).is_greater(0.3)   # dévié
	assert_float(around.x).is_greater(0.0)         # mais toujours vers l'avant
	# la ligne suivie ne coupe plus l'obstacle gonflé
	var along := Vector2(5.0, 0.0).dot(around)
	assert_float((Vector2(5.0, 0.0) - around * along).length()).is_greater_equal(2.5 - 0.001)


func test_obstacle_behind_the_waypoint_does_not_deflect() -> void:
	# obstacle juste derrière le point visé, sans le contenir : la ligne droite est libre
	var obstacles := [{"c": Vector2(5.0, 0.9), "r": 1.0}]   # à 1,35 m du point visé (4, 0), marge 0,3 : dehors
	var dir := Brain.steer(Vector3.ZERO, Vector3(4.0, 0.0, 0.0), obstacles, 0.3)
	assert_float(dir.angle_to(Vector2.RIGHT)).is_equal_approx(0.0, 0.001)


## Marche simulée de `from` à `to` (pas de `WALK_STEP` m, `next_waypoint` + `steer`, sans physique) : renvoie
## {steps, arrived, crossed_wall_outside_gap, min_clearance (m, par rapport aux obstacles ronds qui ne contiennent
## ni le départ ni l'arrivée ; la fosse est jugée à part : on n'y entre que par ses entrées)}.
const WALK_STEP := 0.2
const WALK_ARRIVE := 1.0


func _walk(from: Vector3, to: Vector3, stop_at: float) -> Dictionary:
	var obstacles := Brain.obstacles(arena)
	var margin := float(cfg["move"]["avoid_margin"])
	var pit := float(layout["pit_radius"])
	var pos := from
	var out := {"steps": 0, "arrived": false, "crossed_wall_outside_gap": false, "min_clearance": INF,
		"ring_crossed_outside_gate": false}
	var limit := int(Brain.flat_distance(from, to) * 3.0 / WALK_STEP) + 200
	while int(out["steps"]) < limit:
		if Brain.flat_distance(pos, to) <= stop_at:
			out["arrived"] = true
			break
		var dir := Brain.steer(pos, Brain.next_waypoint(pos, to, layout, cfg), obstacles, margin)
		var next := pos + Vector3(dir.x, 0.0, dir.y) * WALK_STEP
		if signf(next.x) != signf(pos.x) and Vector2(pos.x, pos.z).length() >= pit and Vector2(next.x, next.z).length() >= pit:
			var in_gap := false
			for z: Variant in layout["gaps_z"]:
				in_gap = in_gap or absf(pos.z - float(z)) < float(layout["gap_width"]) * 0.5
			if not in_gap:
				out["crossed_wall_outside_gap"] = true
		if (Vector2(pos.x, pos.z).length() < pit) != (Vector2(next.x, next.z).length() < pit) \
				and absf(next.z) > float(layout["pit_gap_width"]) * 0.5:
			out["ring_crossed_outside_gate"] = true
		pos = next
		for o: Dictionary in obstacles:
			var c: Vector2 = o["c"]
			if bool(o.get("pit", false)) or (Vector2(to.x, to.z) - c).length() < float(o["r"]) + margin \
					or (Vector2(from.x, from.z) - c).length() < float(o["r"]) + margin:
				continue
			out["min_clearance"] = minf(float(out["min_clearance"]), (Vector2(pos.x, pos.z) - c).length() - float(o["r"]))
		out["steps"] = int(out["steps"]) + 1
	return out


func test_simulated_walks_reach_the_enemy_drill_the_pit_and_home() -> void:
	var drill_reach := float(layout["foreuse_radius"]) + 2.0
	var walks := [
		[Vector3(17.0, 0.0, 3.0), Vector3(-24.0, 0.0, 0.0), drill_reach],    # poste bleu → Foreuse rouge (Brèche z > 0)
		[Vector3(17.0, 0.0, -3.0), Vector3(-24.0, 0.0, 0.0), drill_reach],   # … par la Brèche z < 0
		[Vector3(-17.0, 0.0, -3.0), Vector3(24.0, 0.0, 0.0), drill_reach],   # poste rouge → Foreuse bleue
		[Vector3(17.0, 0.0, -3.0), Vector3(0.0, 0.0, 0.0), WALK_ARRIVE],     # poste bleu → boss au centre de la fosse
		[Vector3(-20.0, 0.0, 14.0), Vector3(0.0, 0.0, 2.0), WALK_ARRIVE],    # coin rouge → fosse
		[Vector3(1.0, 0.0, -6.0), Vector3(17.0, 0.0, 3.0), WALK_ARRIVE],     # fond de la fosse → poste bleu
		[Vector3(-22.0, 0.0, 4.0), Vector3(17.0, 0.0, -3.0), WALK_ARRIVE],   # retour d'invasion
		[Vector3(29.0, 0.0, -1.0), Vector3(12.0, 0.0, -8.0), WALK_ARRIVE],   # derrière sa Foreuse → devant : Foreuse à contourner
	]
	for w: Array in walks:
		var r := _walk(w[0], w[1], float(w[2]))
		assert_bool(bool(r["arrived"])).override_failure_message("pas arrivé : %s → %s (%s)" % [w[0], w[1], r]).is_true()
		assert_bool(bool(r["crossed_wall_outside_gap"])).override_failure_message("mur traversé : %s → %s" % [w[0], w[1]]).is_false()
		assert_bool(bool(r["ring_crossed_outside_gate"])).override_failure_message("anneau traversé : %s → %s" % [w[0], w[1]]).is_false()
		assert_float(float(r["min_clearance"])).override_failure_message("obstacle traversé : %s → %s (%s)" % [w[0], w[1], r]) \
			.is_greater_equal(0.0)


func test_arena_obstacles_cover_drills_pit_plinths_and_islands() -> void:
	var list := Brain.obstacles(arena)
	var expected := (arena["plinths"] as Array).size() + (arena["islands"]["items"] as Array).size() + 3
	assert_int(list.size()).is_equal(expected)


# --- Déterminisme --------------------------------------------------------------------------------

## Suite d'états d'une partie (pression qui monte et retombe, Brèches, boss, PV) : fonction du seul numéro d'étape.
func _scenario(step: int, prev: String) -> Dictionary:
	return _ctx({"hp_ratio": 0.2 + 0.8 * absf(sin(float(step) * 0.37)), "in_home": step % 5 != 0,
		"home_dist": float(step % 9) * 6.0, "escort_boss": step % 6 == 2,
		"pressure": 0.75 + 0.75 * sin(float(step) * 0.21), "breach_open": step % 7 < 3,
		"breach_left_s": float(45 - (step % 7) * 12), "boss_active": step % 11 < 4, "anchor": step % 13 == 0,
		"ally_home": step % 4 != 1, "enemy_hp_ratio": 0.5 + 0.5 * cos(float(step) * 0.5), "prev_goal": prev})


func _play(steps: int) -> Array:
	var log: Array = []
	var goal := Brain.DEFEND
	var last_send := -INF
	var sends := 0
	for i in steps:
		goal = Brain.decide(_scenario(i, goal), cfg)
		var monsters := [_monster(1, 10.0 + float(i % 9), float(i % 5)), _monster(2, 20.0 - float(i % 6), -3.0, "petard"),
			_monster(3, 14.0, float(i % 7) - 3.0, "tank", 2.0 if i % 4 == 0 else 1.0)]
		var pick := Brain.pick_monster(monsters, Vector3(24.0, 0.0, 0.0), Vector3(16.0, 0.0, 0.0), 1 + i % 3, cfg, 1 + i % 2)
		var kind := Brain.plan_send(_send({"rancune": float(5 + (i * 3) % 50), "enemy_pressure": 0.6 + 0.6 * sin(float(i) * 0.3),
			"duel": i % 6 == 0, "heavy_used": i % 12 == 0, "send_index": sends, "now": float(i) * 4.0,
			"last_send": last_send}), cfg)
		if kind != "":
			last_send = float(i) * 4.0
			sends += 1
		var way := Brain.next_waypoint(Vector3(15.0, 0.0, float(i % 20) - 10.0), Vector3(-20.0, 0.0, 4.0), layout, cfg)
		var dir := Brain.steer(Vector3(15.0, 0.0, float(i % 20) - 10.0), way, Brain.obstacles(arena), 1.0)
		log.append([goal, pick, kind, way, dir])
	return log


func test_same_inputs_give_the_same_decisions() -> void:
	var first := _play(240)
	var second := _play(240)
	assert_array(second).is_equal(first)
	# le scénario n'est pas dégénéré : les quatre buts et plusieurs envois y passent
	var goals := {}
	var kinds := {}
	for row: Array in first:
		goals[row[0]] = true
		if str(row[2]) != "":
			kinds[row[2]] = true
	assert_int(goals.size()).is_equal(Brain.GOALS.size())
	assert_int(kinds.size()).is_greater(1)

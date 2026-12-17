extends GdUnitTestSuite
## Règles du Débordement (GDD multijoueur-pvp.md D2, F-P9, F-P10) : zones en miroir, pli des apparitions, calendrier
## des Brèches, débordement, coups de héros sur la Foreuse, coque d'ouverture, vainqueur, contenu des envois.

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")

var deb: Dictionary
var layout: Dictionary


func before_test() -> void:
	deb = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	layout = GameData.get_domain("arena_debordement").get("layout", {})


func test_zone_of_splits_halves_and_centre_pit() -> void:
	assert_str(Rules.zone_of(Vector3(-5, 0, 12), layout)).is_equal("rouge")
	assert_str(Rules.zone_of(Vector3(5, 0, -12), layout)).is_equal("bleu")
	assert_str(Rules.zone_of(Vector3(1, 0, 1), layout)).is_equal("centre")


func test_fold_keeps_point_in_team_half_away_from_wall_and_pit() -> void:
	var p := Rules.fold(Vector3(0.5, 0, 2.0), "rouge", layout, 30.0)
	assert_float(p.x).is_less_equal(-float(layout["spawn_wall_clear"]))
	var keep := float(layout["pit_radius"]) + float(layout["spawn_pit_clear"])
	assert_float(Vector2(p.x, p.z).length()).is_greater_equal(keep - 0.001)
	var q := Rules.fold(Vector3(-40, 0, 40), "bleu", layout, 30.0)
	assert_float(q.x).is_equal_approx(30.0 - float(layout["spawn_edge"]), 0.001)
	assert_float(q.z).is_equal_approx(30.0 - float(layout["spawn_edge"]), 0.001)


func test_fold_of_mirror_is_mirror_of_fold() -> void:
	var p := Vector3(-12.0, 0.0, 7.0)
	assert_vector(Rules.fold(Rules.mirror(p), "bleu", layout, 30.0)).is_equal(Rules.mirror(Rules.fold(p, "rouge", layout, 30.0)))


func test_breach_schedule_opens_at_2_30_for_45_s_then_every_3_min() -> void:
	assert_bool(Rules.breach_state(149.0, deb)["open"]).is_false()
	assert_bool(Rules.breach_state(141.0, deb)["warn"]).is_true()
	assert_bool(Rules.breach_state(150.0, deb)["open"]).is_true()
	assert_bool(Rules.breach_state(194.9, deb)["open"]).is_true()
	assert_bool(Rules.breach_state(195.0, deb)["open"]).is_false()
	assert_float(Rules.breach_state(200.0, deb)["next_open"]).is_equal(330.0)
	assert_bool(Rules.breach_state(690.0, deb)["open"]).is_true()   # 11:30, boss commun
	assert_int(Rules.breach_state(690.0, deb)["index"]).is_equal(3)


func test_breaches_every_2_min_after_sudden_death() -> void:
	# réglages d'essai (règle seule) : mort subite à 20:00 ; 2:30 + 6 × 3 min = 20:30, puis toutes les 2 min
	var late := {"breaches": deb["breaches"], "end": {"sudden_death_s": 1200.0}}
	assert_bool(Rules.breach_state(1230.0, late)["open"]).is_true()
	assert_float(Rules.breach_state(1300.0, late)["next_open"]).is_equal(1350.0)


func test_shipped_sudden_death_keeps_a_breach_calendar() -> void:
	var sudden_at := float(deb["end"]["sudden_death_s"])
	var after := Rules.breach_state(sudden_at + 1.0, deb)
	assert_float(float(after["next_open"]) - sudden_at).is_less_equal(float(deb["breaches"]["every_s"]))
	assert_float(float(deb["end"]["timeout_s"])).is_greater(sudden_at)


## Réglages de l'exemple F-P9 du GDD (règle seule, indépendante de l'équilibrage livré).
const FP9 := {"foreuse": {"health": 1200.0, "overflow_threshold": 18, "overflow_per_enemy_s": 0.4,
	"overflow_cap_per_min": 0.15, "sudden_death_mult": 2.0, "sudden_threshold_drop_per_min": 4.0}}


func test_overflow_matches_fp9_example() -> void:
	assert_float(Rules.overflow_loss_per_s(18.0, false, FP9)).is_equal(0.0)
	assert_float(Rules.overflow_loss_per_s(24.0, false, FP9)).is_equal_approx(2.4, 0.001)
	# moitié pleine : 4,8 PV/s plafonné à 15 % de 1 200 PV par minute = 3 PV/s
	assert_float(Rules.overflow_loss_per_s(30.0, false, FP9)).is_equal_approx(3.0, 0.001)
	assert_float(Rules.overflow_loss_per_s(30.0, true, FP9)).is_equal_approx(9.6, 0.001)


# Mort subite : le seuil baisse avec le temps (jusqu'à 0), la partie finit forcément.
func test_overflow_threshold_drops_during_sudden_death() -> void:
	assert_float(Rules.overflow_threshold(0.0, FP9)).is_equal(18.0)
	assert_float(Rules.overflow_threshold(120.0, FP9)).is_equal(10.0)
	assert_float(Rules.overflow_threshold(600.0, FP9)).is_equal(0.0)
	# 12 monstres : sous le seuil au début de la mort subite, 2 de trop après 2 min → 0,4 × 2 × 2
	assert_float(Rules.overflow_loss_per_s(12.0, true, FP9, 0.0)).is_equal(0.0)
	assert_float(Rules.overflow_loss_per_s(12.0, true, FP9, 120.0)).is_equal_approx(1.6, 0.001)
	# hors mort subite, le temps passé ne change rien ; sans la donnée, seuil fixe
	assert_float(Rules.overflow_loss_per_s(12.0, false, FP9, 120.0)).is_equal(0.0)
	assert_float(Rules.overflow_threshold(120.0, {"foreuse": {"overflow_threshold": 18}})).is_equal(18.0)


func test_shipped_overflow_is_capped_before_sudden_death_and_empties_a_full_half_after() -> void:
	var f: Dictionary = deb["foreuse"]
	var cap := float(f["overflow_cap_per_min"]) * float(f["health"]) / 60.0
	assert_float(Rules.overflow_loss_per_s(30.0, false, deb)).is_less_equal(cap + 0.0001)
	assert_float(Rules.overflow_loss_per_s(30.0, true, deb)).is_greater(cap)
	assert_float(Rules.overflow_loss_per_s(float(f["overflow_threshold"]), false, deb)).is_equal(0.0)


func test_overflow_weights_elites_and_minibosses() -> void:
	assert_float(Rules.overflow_weight(false, false, deb)).is_equal(1.0)
	assert_float(Rules.overflow_weight(true, false, deb)).is_equal(2.0)
	assert_float(Rules.overflow_weight(true, true, deb)).is_equal(4.0)


func test_hero_hit_loss_is_halved_when_defended() -> void:
	var f: Dictionary = deb["foreuse"]
	assert_float(Rules.hero_hit_loss(false, deb)).is_equal(float(f["hero_hit_loss"]))
	assert_float(Rules.hero_hit_loss(true, deb)).is_equal(float(f["hero_hit_loss"]) * float(f["defended_mult"]))
	assert_float(Rules.hero_hit_loss(true, {"foreuse": {"hero_hit_loss": 1.0, "defended_mult": 0.5}})).is_equal(0.5)


func test_hit_limiter_counts_three_hits_per_second_per_hero() -> void:
	var lim := Rules.HitLimiter.new()
	assert_bool(lim.admit(1, 0.0, 3)).is_true()
	assert_bool(lim.admit(1, 0.1, 3)).is_true()
	assert_bool(lim.admit(1, 0.2, 3)).is_true()
	assert_bool(lim.admit(1, 0.3, 3)).is_false()
	assert_bool(lim.admit(2, 0.3, 3)).is_true()
	assert_bool(lim.admit(1, 1.05, 3)).is_true()


func test_opening_shell_keeps_foreuse_above_half_before_6_min() -> void:
	assert_float(Rules.apply_loss(700.0, 500.0, 1200.0, 300.0, deb)).is_equal(600.0)
	assert_float(Rules.apply_loss(700.0, 500.0, 1200.0, 400.0, deb)).is_equal(200.0)
	assert_float(Rules.apply_loss(500.0, 10.0, 1200.0, 100.0, deb)).is_equal(500.0)


func test_timeout_winner_is_highest_ratio_or_draw() -> void:
	assert_str(Rules.winner_on_timeout(0.6, 0.4)).is_equal("rouge")
	assert_str(Rules.winner_on_timeout(0.2, 0.4)).is_equal("bleu")
	assert_str(Rules.winner_on_timeout(0.5, 0.5)).is_equal("")


func test_send_entries_build_packs_and_one_champion() -> void:
	var pack := Rules.send_entries("pack", 4, deb)
	assert_int(pack.size()).is_equal(4)
	assert_str(str(pack[0]["type"])).is_equal("faucheur")
	var champ := Rules.send_entries("champion", 5, deb, "blinde")
	assert_int(champ.size()).is_equal(1)
	assert_bool(bool(champ[0]["elite"])).is_true()
	assert_str(str(champ[0]["affix"])).is_equal("blinde")
	assert_str(str(Rules.send_entries("champion", 1, deb, "bidon")[0]["affix"])).is_equal("rapide")
	assert_array(Rules.send_entries("inconnu", 3, deb)).is_empty()


func test_spawn_points_stand_in_front_of_own_foreuse() -> void:
	var pts := Rules.spawn_points("bleu", 2, layout)
	assert_int(pts.size()).is_equal(2)
	for p in pts:
		assert_str(Rules.zone_of(p, layout)).is_equal("bleu")
		assert_float(p.x).is_less(Rules.foreuse_pos("bleu", layout).x)


# --- Boss commun du centre (audit pvp-equilibrage §3.6) ---

func test_centre_boss_appears_only_at_the_11_30_and_17_30_breaches() -> void:
	assert_int(Rules.centre_boss_slot(690.0, deb)).is_equal(0)
	assert_int(Rules.centre_boss_slot(1050.0, deb)).is_equal(1)
	assert_int(Rules.centre_boss_slot(510.0, deb)).is_equal(-1)
	assert_int(Rules.centre_boss_slot(150.0, deb)).is_equal(-1)


func test_centre_boss_hp_is_base_times_wave_health_multiplier() -> void:
	var base := float(deb["boss_hp_per_h"])
	assert_float(Rules.centre_boss_hp(6.5, deb)).is_equal_approx(base * 6.5, 0.01)
	assert_float(Rules.centre_boss_hp(0.2, deb)).is_equal_approx(base, 0.01)   # jamais sous la base
	assert_float(Rules.centre_boss_hp(6.5, {"boss_hp_per_h": 1750.0})).is_equal_approx(11375.0, 0.01)


func test_centre_boss_goes_to_most_damage_last_hit_breaks_near_ties() -> void:
	assert_str(Rules.centre_boss_winner({"rouge": 7000.0, "bleu": 4000.0}, "bleu", deb)).is_equal("rouge")
	assert_str(Rules.centre_boss_winner({"rouge": 6000.0, "bleu": 5800.0}, "bleu", deb)).is_equal("bleu")
	assert_str(Rules.centre_boss_winner({"rouge": 0.0, "bleu": 0.0}, "", deb)).is_equal("")


func test_centre_boss_reward_catch_up() -> void:
	var even := Rules.centre_boss_reward(2.0, 0, 0.0, deb)
	assert_float(float(even["rancune"])).is_equal_approx(70.0, 0.01)
	assert_float(float(even["repair"])).is_equal_approx(0.06, 0.0001)
	var leader := Rules.centre_boss_reward(2.0, 2, 30.0, deb)
	assert_float(float(leader["rancune"])).is_equal_approx(52.5, 0.01)
	assert_float(float(leader["repair"])).is_equal(0.0)
	var behind := Rules.centre_boss_reward(2.0, 0, -12.0, deb)
	assert_float(float(behind["rancune"])).is_equal_approx(87.5, 0.01)


func test_send_nature_sorts_monsters_curses_and_gift() -> void:
	assert_str(Rules.send_nature("pack", deb)).is_equal("monsters")
	assert_str(Rules.send_nature("champion", deb)).is_equal("monsters")
	assert_str(Rules.send_nature("curse_fog", deb)).is_equal("curse")
	assert_str(Rules.send_nature("curse_heavy", deb)).is_equal("curse")
	assert_str(Rules.send_nature("gift", deb)).is_equal("gift")
	assert_str(Rules.send_nature("spread", deb)).is_equal("")
	assert_str(Rules.send_nature("miniboss", deb)).is_equal("monsters")   # lot 8 : le mini-boss est codé


func test_curse_durations_follow_the_gdd() -> void:
	assert_float(Rules.curse_duration("curse_fog", deb)).is_equal(15.0)
	assert_float(Rules.curse_duration("curse_heavy", deb)).is_equal(12.0)
	assert_float(Rules.curse_duration("pack", deb)).is_equal(0.0)


func test_gift_gives_gold_under_the_chance_else_petards() -> void:
	# 60 % d'or : 10 × niveau moyen ; sinon 3 Pétards
	assert_dict(Rules.gift_outcome(0.0, 4.5, deb)).is_equal({"gold": 45})
	assert_dict(Rules.gift_outcome(0.59, 1.0, deb)).is_equal({"gold": 10})
	assert_dict(Rules.gift_outcome(0.6, 9.0, deb)).is_equal({"petards": 3})
	assert_dict(Rules.gift_outcome(0.2, 0.0, deb)).is_equal({"gold": 10})


func test_gift_drops_in_front_of_the_defenders_clear_of_the_foreuse() -> void:
	for i in 3:
		var p := Rules.gift_drop("rouge", i, deb, layout, 30.0)
		assert_str(Rules.zone_of(p, layout)).is_equal("rouge")
		assert_float(p.distance_to(Rules.foreuse_pos("rouge", layout))).is_greater(6.0)
		assert_vector(Rules.gift_drop("bleu", i, deb, layout, 30.0)).is_equal(Rules.mirror(p))


func test_start_camera_faces_the_central_wall_not_the_own_foreuse() -> void:
	for team: String in ["rouge", "bleu"]:
		var forward := Basis(Vector3.UP, Rules.facing_wall_yaw(team)) * Vector3.FORWARD
		var to_wall := -Rules.foreuse_pos(team, layout).normalized()
		assert_float(forward.dot(to_wall)).is_greater(0.99)


# Lot 1 (PVP-LOT1) : le résultat se lit pour l'équipe du joueur de chaque poste.
func test_result_is_read_for_each_team() -> void:
	assert_str(Rules.result_for("bleu", "bleu")).is_equal("won")
	assert_str(Rules.result_for("bleu", "rouge")).is_equal("lost")
	assert_str(Rules.result_for("", "rouge")).is_equal("draw")


# Lot 1 : clés jamais lues qui contredisaient une clé lue (bloc `gift`, `catchup_bounty_cap`, `breaches.duration_s`).
func test_dead_contradicting_keys_are_gone() -> void:
	for key: String in ["gift_gold_per_level", "gift_gold_chance", "gift_refund", "catchup_total_cap", "boss_window_s"]:
		assert_bool(deb.has(key)).override_failure_message("clé morte encore présente : " + key).is_false()
	assert_bool((deb["gift"] as Dictionary).has("gold_chance")).is_true()
	assert_bool(deb.has("miniboss_cooldown_s")).is_true()   # lue depuis le lot 8 (`Rules.send_cooldown_s`)

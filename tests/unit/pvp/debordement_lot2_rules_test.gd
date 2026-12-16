extends GdUnitTestSuite
## Lot 2 du Débordement (Story PVP-LOT2, GDD multijoueur-pvp.md D2 R6, R8, D5, CA-P17, F-P13) : règles pures ajoutées.
## Deux Foreuses à 0 au même tick = nul ; réapparition raccourcie pendant une Brèche ; récompense partielle du boss
## commun au prorata des dégâts ; envoi refusé quand la moitié adverse n'a plus de place (Rancune gardée).

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Eco := preload("res://src/gameplay/pvp/pvp_economy.gd")
const State := preload("res://src/gameplay/pvp/pvp_match_state.gd")

## Réglages d'essai indépendants de l'équilibrage : seules les règles sont vérifiées ici.
const DEB := {"boss_rancune": 35.0, "centre_boss": {"partial_rancune_mult": 0.6},
	"end": {"sudden_respawn_mult": 1.5}, "breaches": {"respawn_mult": 0.5}}
const BOSS_HP := 10000.0

var deb: Dictionary
var waves: Dictionary


func before_test() -> void:
	deb = GameData.get_domain("pvp")["modes"]["debordement"]
	waves = GameData.get_domain("arena_waves")


func test_one_fallen_drill_gives_the_other_team_the_win() -> void:
	assert_str(Rules.winner_on_fall(["rouge"])).is_equal("bleu")
	assert_str(Rules.winner_on_fall(["bleu"])).is_equal("rouge")


func test_both_drills_fallen_in_the_same_tick_is_a_draw() -> void:
	assert_str(Rules.winner_on_fall(["rouge", "bleu"])).is_equal("")
	assert_str(Rules.winner_on_fall(["bleu", "rouge"])).is_equal("")


func test_respawn_is_shorter_while_a_breach_is_open() -> void:
	assert_float(Rules.respawn_mult(false, false, DEB)).is_equal(1.0)
	assert_float(Rules.respawn_mult(false, true, DEB)).is_equal(0.5)
	assert_float(Rules.respawn_mult(true, false, DEB)).is_equal(1.5)
	assert_float(Rules.respawn_mult(true, true, DEB)).is_equal_approx(0.75, 0.0001)


func test_respawn_mult_without_data_changes_nothing() -> void:
	assert_float(Rules.respawn_mult(false, true, {})).is_equal(1.0)


func test_shipped_breach_respawn_mult_shortens_without_removing_death() -> void:
	var m := float((deb["breaches"] as Dictionary)["respawn_mult"])
	assert_float(m).is_between(0.3, 0.8)


func test_partial_boss_reward_follows_each_team_damage_share() -> void:
	var paid := Rules.centre_boss_partial({"rouge": 5000.0, "bleu": 2000.0}, BOSS_HP, 2.0, DEB)
	assert_float(float(paid["rouge"])).is_equal_approx(35.0 * 2.0 * 0.6 * 0.5, 0.0001)
	assert_float(float(paid["bleu"])).is_equal_approx(35.0 * 2.0 * 0.6 * 0.2, 0.0001)


func test_partial_boss_reward_is_nothing_without_damage_or_without_the_setting() -> void:
	var none := Rules.centre_boss_partial({"rouge": 0.0, "bleu": 0.0}, BOSS_HP, 2.0, DEB)
	assert_float(float(none["rouge"]) + float(none["bleu"])).is_equal(0.0)
	var off := Rules.centre_boss_partial({"rouge": 5000.0, "bleu": 0.0}, BOSS_HP, 2.0, {"boss_rancune": 35.0})
	assert_float(float(off["rouge"])).is_equal(0.0)
	assert_float(float(Rules.centre_boss_partial({"rouge": 1.0}, 0.0, 2.0, DEB)["rouge"])).is_equal(0.0)


func test_partial_boss_reward_never_beats_the_kill_reward() -> void:
	# même en retirant presque tous les PV du boss, on touche moins que l'équipe qui le tue (palier 0, pas en retard)
	var paid := Rules.centre_boss_partial({"rouge": BOSS_HP * 0.99, "bleu": 0.0}, BOSS_HP, 2.0, deb)
	var full := Rules.centre_boss_reward(2.0, 0, 0.0, deb)
	assert_float(float(paid["rouge"])).is_less(float(full["rancune"]))
	assert_float(float(paid["rouge"])).is_greater(0.0)


func test_a_send_fits_only_if_the_target_half_has_room_for_all_its_units() -> void:
	assert_bool(Eco.send_fits(4, 4)).is_true()
	assert_bool(Eco.send_fits(4, 3)).is_false()
	assert_bool(Eco.send_fits(4, 0)).is_false()
	assert_bool(Eco.send_fits(0, 0)).is_true()    # malédiction, cadeau : aucun monstre
	assert_bool(Eco.send_fits(4, -1)).is_true()   # place inconnue : non vérifié


# CA-P17 : moitié adverse pleine → envoi refusé, Rancune gardée, aucun envoyé compté.
func test_send_to_a_full_half_is_refused_and_keeps_the_rancune() -> void:
	var m := State.new(deb, waves)
	m.rancune["rouge"] = 100.0
	var r: Dictionary = m.try_send("rouge", "pack", 100.0, 1, 0)
	assert_bool(bool(r["ok"])).is_false()
	assert_str(str(r["reason"])).is_equal("full")
	assert_float(m.rancune["rouge"]).is_equal(100.0)
	assert_int(m.sent_alive["bleu"]).is_equal(0)
	# une malédiction ne pose aucun monstre : elle part même si la moitié est pleine
	assert_bool(bool(m.try_send("rouge", "curse_fog", 100.0, 1, 0)["ok"])).is_true()
	# de la place pour toute la meute : l'envoi part
	assert_bool(bool(m.try_send("rouge", "pack", 100.0, 1, int(r.get("units", 4)) + 4)["ok"])).is_true()


## Réglages d'essai de la mort subite (règles seules) : seuil 22 → plancher 12 à −3 par minute, ×2, usure 0,25 par
## minute (5 PV/s), plafond 0,35 par minute (7 PV/s), Foreuse 1 200 PV ; fenêtre de nul 1 s.
const SUDDEN := {"foreuse": {"health": 1200.0, "overflow_threshold": 22, "overflow_per_enemy_s": 0.6,
	"overflow_cap_per_min": 0.2, "sudden_death_mult": 2.0, "sudden_threshold_drop_per_min": 3.0,
	"sudden_threshold_floor": 12, "sudden_drain_per_min": 0.25, "sudden_cap_per_min": 0.35},
	"end": {"draw_window_s": 1.0}}


func test_sudden_death_threshold_drops_slowly_and_stops_at_its_floor() -> void:
	assert_float(Rules.overflow_threshold(0.0, SUDDEN)).is_equal(22.0)
	assert_float(Rules.overflow_threshold(120.0, SUDDEN)).is_equal(16.0)
	assert_float(Rules.overflow_threshold(200.0, SUDDEN)).is_equal(12.0)
	assert_float(Rules.overflow_threshold(3600.0, SUDDEN)).is_equal(12.0)   # jamais sous le plancher
	# une moitié tenue au plancher ne perd que l'usure commune, même au bout de la mort subite
	assert_float(Rules.overflow_loss_per_s(12.0, true, SUDDEN, 3600.0)).is_equal_approx(5.0, 0.0001)


func test_a_floor_above_the_threshold_never_raises_it() -> void:
	var odd := {"foreuse": {"overflow_threshold": 10, "sudden_threshold_floor": 14, "sudden_threshold_drop_per_min": 3.0}}
	assert_float(Rules.overflow_threshold(600.0, odd)).is_equal(10.0)


func test_sudden_death_wears_both_drills_and_is_capped_per_second() -> void:
	assert_float(Rules.sudden_drain_per_s(false, SUDDEN)).is_equal(0.0)
	assert_float(Rules.sudden_drain_per_s(true, SUDDEN)).is_equal_approx(5.0, 0.0001)
	# moitié vide : usure seule ; 1 monstre de trop : +0,6 × 2 ; moitié pleine : plafonnée à 7 PV/s
	assert_float(Rules.overflow_loss_per_s(0.0, true, SUDDEN, 0.0)).is_equal_approx(5.0, 0.0001)
	assert_float(Rules.overflow_loss_per_s(23.0, true, SUDDEN, 0.0)).is_equal_approx(6.2, 0.0001)
	assert_float(Rules.overflow_loss_per_s(30.0, true, SUDDEN, 600.0)).is_equal_approx(7.0, 0.0001)
	assert_float(Rules.overflow_cap_per_s(true, SUDDEN)).is_equal_approx(7.0, 0.0001)
	assert_float(Rules.overflow_cap_per_s(false, SUDDEN)).is_equal_approx(4.0, 0.0001)
	# hors mort subite : pas d'usure
	assert_float(Rules.overflow_loss_per_s(0.0, false, SUDDEN)).is_equal(0.0)


# Avec les réglages livrés : une mort seule (réapparition la plus longue, en mort subite) ne coûte qu'une petite part de
# la Foreuse de plus qu'à l'adversaire, et 300 PV d'avance survivent à deux morts de suite.
func test_shipped_sudden_death_does_not_let_one_death_decide_the_match() -> void:
	var f: Dictionary = deb["foreuse"]
	var worst_gap_per_s := Rules.overflow_cap_per_s(true, deb) - Rules.sudden_drain_per_s(true, deb)
	var longest_death := float((waves["pvp_respawn"] as Dictionary)["max"]) * Rules.respawn_mult(true, false, deb)
	assert_float(worst_gap_per_s).is_greater(0.0)
	assert_float(worst_gap_per_s * longest_death).is_less_equal(0.1 * float(f["health"]))
	assert_float(300.0 / worst_gap_per_s).is_greater_equal(2.0 * longest_death)
	# une Foreuse pleine tient au moins 2 min au pire rythme : pas de chute en quelques secondes
	assert_float(float(f["health"]) / Rules.overflow_cap_per_s(true, deb)).is_greater_equal(120.0)
	assert_float(float(f["sudden_threshold_floor"])).is_greater_equal(10.0)
	# et l'usure finit la partie avant le chronomètre final
	var sudden_span := float(deb["end"]["timeout_s"]) - float(deb["end"]["sudden_death_s"])
	assert_float(Rules.sudden_drain_per_s(true, deb) * sudden_span).is_greater_equal(float(f["health"]))


func test_fall_verdict_waits_for_the_draw_window() -> void:
	assert_bool(bool(Rules.fall_verdict({}, 900.0, SUDDEN)["decided"])).is_false()
	assert_bool(bool(Rules.fall_verdict({"rouge": 900.0}, 900.5, SUDDEN)["decided"])).is_false()
	var late := Rules.fall_verdict({"rouge": 900.0}, 901.0, SUDDEN)
	assert_bool(bool(late["decided"])).is_true()
	assert_str(str(late["winner"])).is_equal("bleu")


func test_fall_verdict_is_a_draw_only_inside_the_window() -> void:
	var inside := Rules.fall_verdict({"rouge": 900.0, "bleu": 900.6}, 900.6, SUDDEN)
	assert_bool(bool(inside["decided"])).is_true()
	assert_str(str(inside["winner"])).is_equal("")
	assert_str(str(Rules.fall_verdict({"bleu": 900.0, "rouge": 901.0}, 901.0, SUDDEN)["winner"])).is_equal("")
	# hors fenêtre : la première tombée perd, quel que soit l'ordre de traitement
	assert_str(str(Rules.fall_verdict({"rouge": 900.0, "bleu": 901.5}, 901.5, SUDDEN)["winner"])).is_equal("bleu")
	assert_str(str(Rules.fall_verdict({"bleu": 900.0, "rouge": 901.5}, 901.5, SUDDEN)["winner"])).is_equal("rouge")
	# sans fenêtre (donnée absente) : seul le même instant est un nul
	assert_str(str(Rules.fall_verdict({"rouge": 900.0, "bleu": 900.0}, 900.0, {})["winner"])).is_equal("")
	assert_str(str(Rules.fall_verdict({"rouge": 900.0, "bleu": 900.1}, 900.1, {})["winner"])).is_equal("bleu")


# Le menu d'envois donne le même motif de refus que l'achat (plafonds compris).
func test_send_refusal_names_the_same_reason_as_the_purchase() -> void:
	var m := State.new(deb, waves)
	m.rancune["rouge"] = 100.0
	assert_str(m.send_refusal("rouge", "pack", 60.0, 1)).is_equal("locked")
	assert_str(m.send_refusal("rouge", "pack", 100.0, 1)).is_equal("")
	m.sent_alive["bleu"] = int(deb["max_sent_alive"])
	assert_str(m.send_refusal("rouge", "pack", 100.0, 1)).is_equal("cap")
	assert_str(str(m.try_send("rouge", "pack", 100.0, 1)["reason"])).is_equal("cap")
	assert_str(m.send_refusal("rouge", "curse_fog", 100.0, 1)).is_equal("")   # aucun monstre : pas de plafond de vivants
	m.sent_alive["bleu"] = 0
	assert_str(m.send_refusal("rouge", "pack", 100.0, 1, 0)).is_equal("full")
	m.rancune["rouge"] = 0.0
	assert_str(m.send_refusal("rouge", "pack", 100.0, 1)).is_equal("funds")
	assert_float(m.rancune["rouge"]).is_equal(0.0)


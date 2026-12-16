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

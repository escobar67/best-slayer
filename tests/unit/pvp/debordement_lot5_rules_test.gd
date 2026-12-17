extends GdUnitTestSuite
## Lot 5 du Débordement (Story PVP-LOT5 ; GDD multijoueur-pvp.md D5 anti-sabotage, CA-P17, F-P9) : confirmation d'un
## allié au-delà de 30 Rancune, affixe choisi du Champion, crans de pression de la Foreuse (seuil en vigueur).

const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

const DEB := {
	"confirm": {"above_rancune": 30.0, "window_s": 5.0, "bot_delay_s": 1.0},
	"foreuse": {"overflow_threshold": 22, "sudden_threshold_drop_per_min": 3.0, "sudden_threshold_floor": 12},
	"sends": {"pack": {"type": "faucheur"},
		"champion": {"type": "faucheur", "elite": true, "affixes": ["rapide", "blinde", "incendiaire", "instable"]}},
}


func test_confirm_needed_only_above_threshold_in_a_team_of_two() -> void:
	assert_bool(Rules.send_needs_confirm(30.0, 2, DEB)).is_false()   # « 30 ou moins part tout de suite »
	assert_bool(Rules.send_needs_confirm(31.0, 2, DEB)).is_true()
	assert_bool(Rules.send_needs_confirm(80.0, 1, DEB)).is_false()   # équipe de 1 : jamais
	assert_bool(Rules.send_needs_confirm(80.0, 3, DEB)).is_true()


func test_confirm_window_closes_after_five_seconds() -> void:
	assert_bool(Rules.confirm_open(100.0, 104.9, DEB)).is_true()
	assert_bool(Rules.confirm_open(100.0, 105.0, DEB)).is_false()


func test_champion_affix_is_the_chosen_one_or_the_first_allowed() -> void:
	assert_array(Rules.send_affixes("champion", DEB)).contains_exactly(["rapide", "blinde", "incendiaire", "instable"])
	assert_array(Rules.send_affixes("pack", DEB)).is_empty()
	assert_str(Rules.send_affix("champion", "incendiaire", DEB)).is_equal("incendiaire")
	assert_str(Rules.send_affix("champion", "inconnu", DEB)).is_equal("rapide")
	assert_str(Rules.send_affix("pack", "blinde", DEB)).is_equal("")
	var entries := Rules.send_entries("champion", 1, DEB, "instable")
	assert_str(str((entries[0] as Dictionary)["affix"])).is_equal("instable")


func test_pressure_notches_separate_count_from_threshold() -> void:
	var calm := Rules.pressure_notches(15.0, 22.0, DEB)
	assert_int(int(calm["total"])).is_equal(22)
	assert_int(int(calm["limit"])).is_equal(22)
	assert_int(int(calm["filled"])).is_equal(15)
	assert_int(int(calm["over"])).is_equal(0)
	assert_bool(bool(calm["overflowing"])).is_false()
	var over := Rules.pressure_notches(25.0, 22.0, DEB)
	assert_int(int(over["filled"])).is_equal(22)
	assert_int(int(over["over"])).is_equal(3)
	assert_bool(bool(over["overflowing"])).is_true()


func test_pressure_limit_drops_in_sudden_death() -> void:
	# 2 min de mort subite : 22 − 3 × 2 = 16 ; le total dessiné reste 22, 6 crans sont condamnés
	var now := Rules.overflow_threshold(120.0, DEB)
	var n := Rules.pressure_notches(18.0, now, DEB)
	assert_int(int(n["total"])).is_equal(22)
	assert_int(int(n["limit"])).is_equal(16)
	assert_int(int(n["filled"])).is_equal(16)
	assert_int(int(n["over"])).is_equal(2)
	assert_int(int(Rules.pressure_notches(5.0, Rules.overflow_threshold(600.0, DEB), DEB)["limit"])).is_equal(12)


func test_shipped_data_has_the_confirm_rule_and_no_reserved_team_colour() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var deb: Dictionary = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	assert_float(float((deb.get("confirm", {}) as Dictionary).get("above_rancune", 0.0))).is_equal(30.0)
	var colors: Dictionary = deb.get("colors", {})
	# paire de La Fonderie (direction-artistique.md § 3) : froid (refroidi) = allié, chaud = adversaire ; plus de rose
	assert_str(str(colors.get("ally")).to_upper()).is_equal("#BCD0E6")
	assert_str(str(colors.get("enemy")).to_upper()).is_equal("#E8A25A")

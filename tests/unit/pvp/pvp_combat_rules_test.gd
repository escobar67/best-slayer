extends GdUnitTestSuite
## Règles de combat héros contre héros du Débordement (scénarios T-03 et T-05 à T-09 de l'audit d'équilibrage du 2026-12-13).

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")

var cfg: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("pvp").get("combat", {})


func test_finisher_of_demain_9_on_a_fantassin_scaled_value() -> void:
	assert_float(Rules.scale_damage(55.0, "demain_9", "fantassin", 10.0, cfg)).is_equal_approx(9.38, 0.01)


func test_power_never_reaches_four_and_floors_at_a_quarter() -> void:
	assert_float(Rules.power(1000.0, cfg)).is_less(4.0)
	assert_float(Rules.power(1.0, cfg)).is_equal_approx(1.75, 0.0001)
	assert_float(Rules.power(-2.0, cfg)).is_equal_approx(0.25, 0.0001)


func test_single_big_hit_is_softened() -> void:
	assert_float(Rules.soften(100.0, 200.0, false, cfg)).is_equal_approx(60.0, 0.001)
	assert_float(Rules.soften(100.0, 200.0, true, cfg)).is_equal_approx(70.0, 0.001)
	assert_float(Rules.soften(60.0, 200.0, false, cfg)).is_equal_approx(50.0, 0.001)
	assert_float(Rules.soften(30.0, 200.0, false, cfg)).is_equal(30.0)


func test_four_packets_of_one_salvo_total_sixty() -> void:
	var salvo := Rules.SalvoTracker.new()
	var out: Array[float] = []
	for i in 4:
		out.append(salvo.add(25.0, 200.0, false, cfg))
	assert_float(out[0]).is_equal_approx(25.0, 0.001)
	assert_float(out[1]).is_equal_approx(20.0, 0.001)
	assert_float(out[2]).is_equal_approx(12.5, 0.001)
	assert_float(out[3]).is_equal_approx(2.5, 0.001)


func test_burst_window_caps_eighty_per_second_and_recovers() -> void:
	var win := Rules.BurstWindow.new()
	assert_float(win.admit(70.0, 0, 200.0, cfg)).is_equal(70.0)
	assert_float(win.admit(30.0, 48, 200.0, cfg)).is_equal_approx(10.0, 0.001)
	assert_float(win.admit(30.0, 61, 200.0, cfg)).is_equal_approx(30.0, 0.001)


func test_two_unlimited_attackers_cannot_kill_before_two_seconds() -> void:
	var win := Rules.BurstWindow.new()
	var health := 200.0
	var tick := 0
	while health > 0.0 and tick < 600:
		health -= win.admit(9999.0, tick, 200.0, cfg)
		health -= win.admit(9999.0, tick, 200.0, cfg)
		tick += 1
	assert_int(tick).is_greater_equal(120)


# Lot 1 (PVP-LOT1) : les entrées sorties de la fenêtre glissante sont purgées (la liste ne grossit pas toute la partie).
func test_burst_window_drops_expired_entries() -> void:
	var win := Rules.BurstWindow.new()
	var c := {"hero_burst_cap_per_s": 0.4, "hero_burst_window_ticks": 60}
	for i in 50:
		win.admit(1.0, i * 100, 300.0, c)
	assert_int((win.get("_entries") as Array).size()).is_less_equal(1)
	# le plafond glissant reste exact après la purge
	assert_float(win.admit(500.0, 5000, 300.0, c)).is_equal_approx(120.0, 0.001)
	assert_float(win.admit(500.0, 5030, 300.0, c)).is_equal(0.0)

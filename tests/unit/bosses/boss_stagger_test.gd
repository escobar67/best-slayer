extends GdUnitTestSuite
## Story boss-003 — Jauge de déséquilibre (GDD Boss scriptés R6, F2, R10 ; CA-06, CA-12 volet jauge).

const Stagger := preload("res://src/gameplay/bosses/boss_stagger.gd")
const GameData := preload("res://src/core/game_data.gd")


func _cfg() -> Dictionary:
	return GameData.get_domain("bosses")["stagger"]


func _new(heroes := 1) -> RefCounted:
	var coop: Dictionary = GameData.get_domain("bosses")["coop"]
	return Stagger.new(_cfg(), heroes, float(coop["stagger_per_extra_hero"]))


func test_three_broken_eggs_and_five_finishers_in_5s_stun_for_three_seconds() -> void:  # CA-06
	# Arrange
	var st: RefCounted = _new()
	var stunned := false
	var egg := float((GameData.get_domain("bosses")["mere_crachat"]["attacks"]["brood"] as Dictionary)["egg_stagger"])
	# Act : 3 œufs brisés (60) + 5 finishers (40) = 100, un événement toutes les 0,5 s (≈ 4 s au total) ;
	# pas de baisse pendant l'assaut : un œuf brisé compte comme un coup pour le délai de décroissance
	for tag: String in ["egg", "finisher", "finisher", "egg", "finisher", "finisher", "finisher", "egg"]:
		for t in 32:
			st.tick()
		stunned = st.add_amount(egg) if tag == "egg" else st.add_hit(tag, false)
	# Assert
	assert_bool(stunned).is_true()
	assert_bool(st.is_stunned()).is_true()
	assert_float(st.taken_mult()).is_equal(1.25)
	for t in 179:
		assert_bool(st.tick()).is_false()
	assert_bool(st.tick()).is_true()  # 180 ticks = 3 s
	assert_float(st.value).is_equal(0.0)
	assert_float(st.taken_mult()).is_equal(1.0)


func test_102_points_at_once_stun_solo() -> void:  # exemple du GDD F2
	var st: RefCounted = _new()
	for tag: String in ["reflect_giant", "reflect_giant", "finisher", "finisher", "finisher"]:
		assert_bool(st.add_hit(tag, false)).is_false()
	assert_bool(st.add_hit("finisher", false)).is_true()


func test_gains_match_f2() -> void:
	var st: RefCounted = _new()
	assert_float(st.gain_for("combo", false)).is_equal(1.0)
	assert_float(st.gain_for("finisher", false)).is_equal(8.0)
	assert_float(st.gain_for("blade", false)).is_equal(3.0)
	assert_float(st.gain_for("blade", true)).is_equal(6.0)
	assert_float(st.gain_for("blade_ult", true)).is_equal(6.0)
	assert_float(st.gain_for("reflect", false)).is_equal(25.0)
	assert_float(st.gain_for("reflect_giant", false)).is_equal(35.0)


func test_hits_during_stun_do_not_fill_gauge() -> void:
	var st: RefCounted = _new()
	st.value = 99.0
	assert_bool(st.add_hit("finisher", false)).is_true()
	assert_bool(st.add_hit("finisher", false)).is_false()
	assert_float(st.value).is_equal(100.0)


func test_gauge_decays_five_per_second_after_one_second_without_hit() -> void:
	var st: RefCounted = _new()
	st.add_hit("finisher", false)
	st.add_hit("finisher", false)
	st.add_hit("finisher", false)  # 24
	for t in 60:
		st.tick()
	assert_float(st.value).is_equal(24.0)  # encore « en attaque »
	for t in 60:
		st.tick()
	assert_float(st.value).is_equal_approx(19.0, 0.001)
	for t in 600:
		st.tick()
	assert_float(st.value).is_equal(0.0)


func test_coop_threshold_scales_with_heroes() -> void:  # CA-12 (jauge)
	assert_float(_new(1).threshold).is_equal(100.0)
	# GDD Multijoueur PVE B2 (s = 1,0 depuis le 2026-12-04) : seuil × N, autant d'étourdissements par combat qu'en solo
	assert_float(_new(2).threshold).is_equal_approx(200.0, 0.001)
	assert_float(_new(4).threshold).is_equal_approx(400.0, 0.001)


func test_back_hit_needs_more_than_120_degrees() -> void:
	var fwd := Vector3(0, 0, -1)
	assert_bool(Stagger.is_back_hit(fwd, Vector3.ZERO, Vector3(0, 1, 3), 120.0)).is_true()     # 180°
	assert_bool(Stagger.is_back_hit(fwd, Vector3.ZERO, Vector3(3, 0, 0), 120.0)).is_false()    # 90°
	assert_bool(Stagger.is_back_hit(fwd, Vector3.ZERO, Vector3(0, 0, -3), 120.0)).is_false()   # 0°
	var at_130 := Vector3(sin(deg_to_rad(130.0)), 0, -cos(deg_to_rad(130.0))) * 2.0
	assert_bool(Stagger.is_back_hit(fwd, Vector3.ZERO, at_130, 120.0)).is_true()


func test_direct_gain_is_ignored_while_stunned_and_delays_the_decay() -> void:
	# Arrange
	var st: RefCounted = _new()
	# Act : un gain direct, puis moins que le délai de décroissance
	st.add_amount(20.0)
	for t in 30:
		st.tick()
	# Assert : pas encore de baisse
	assert_float(st.value).is_equal(20.0)
	# Act : étourdi, un nouveau gain ne compte pas
	st.add_amount(1000.0)
	assert_bool(st.is_stunned()).is_true()
	assert_bool(st.add_amount(50.0)).is_false()

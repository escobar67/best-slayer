extends GdUnitTestSuite
## Caméra verrouillée sur le boss pendant son apparition (2026-12-10, demande de Juan David) : règle pure de
## `src/gameplay/camera/boss_focus.gd`, la même pour tous les boss et tous les modes.

const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")
const CFG := {"enabled": true, "max_extra_s": 0.5, "aim_up_m": 1.6}


class FakeBoss extends Node3D:
	var state := 0
	var is_dead := false
	var boss := {"intro_time": 4.0, "model": {"scale": 2.0}}


func _boss() -> FakeBoss:
	var b := FakeBoss.new()
	add_child(b)
	auto_free(b)
	return b


func test_locks_while_the_boss_enters_and_releases_when_it_has_appeared() -> void:
	var f := BossFocus.new(CFG)
	var b := _boss()
	assert_object(f.tick([b], 0.1)).is_same(b)
	assert_bool(f.locked()).is_true()
	b.state = 1   # CHOOSE : le boss est apparu
	assert_object(f.tick([b], 0.1)).is_null()
	assert_bool(f.locked()).is_false()


func test_a_boss_already_fighting_never_locks() -> void:
	var f := BossFocus.new(CFG)
	var b := _boss()
	b.state = 3
	assert_object(f.tick([b], 0.1)).is_null()
	b.state = 0   # revenu à 0 plus tard (ne doit pas arriver) : déjà vu, pas de nouveau verrou
	assert_object(f.tick([b], 0.1)).is_null()


func test_lock_is_bounded_by_intro_time() -> void:
	var f := BossFocus.new(CFG)
	var b := _boss()   # état qui ne bouge jamais (réplique réseau)
	assert_object(f.tick([b], 0.0)).is_same(b)
	assert_object(f.tick([b], 4.4)).is_same(b)
	assert_object(f.tick([b], 0.2)).is_null()   # 4,6 s > intro_time 4 + marge 0,5


func test_dead_or_removed_boss_frees_the_camera() -> void:
	var f := BossFocus.new(CFG)
	var b := _boss()
	f.tick([b], 0.1)
	b.is_dead = true
	assert_object(f.tick([b], 0.1)).is_null()
	var c := _boss()
	f.tick([c], 0.1)
	assert_bool(f.locked()).is_true()
	assert_object(f.tick([], 0.1)).is_null()   # retiré du groupe « boss »
	assert_bool(f.locked()).is_false()


func test_disabled_never_locks() -> void:
	var f := BossFocus.new({"enabled": false})
	assert_object(f.tick([_boss()], 0.1)).is_null()
	assert_bool(f.locked()).is_false()


func test_look_angles() -> void:
	var a := BossFocus.look_angles(Vector3.ZERO, Vector3(0, 0, -10))
	assert_float(a.x).is_equal_approx(0.0, 0.0001)
	assert_float(a.y).is_equal_approx(0.0, 0.0001)
	a = BossFocus.look_angles(Vector3.ZERO, Vector3(-10, 0, 0))   # à gauche : lacet +90°
	assert_float(a.x).is_equal_approx(PI / 2.0, 0.0001)
	a = BossFocus.look_angles(Vector3(0, 10, 0), Vector3(0, 0, -10))   # plus bas : regard plongeant
	assert_float(a.y).is_equal_approx(-PI / 4.0, 0.0001)
	assert_bool(is_nan(BossFocus.look_angles(Vector3.ZERO, Vector3.UP).x)).is_true()


func test_approach_takes_the_short_way() -> void:
	assert_float(BossFocus.approach(0.0, PI / 2.0, 8.0, 1.0)).is_equal_approx(PI / 2.0, 0.01)
	var v := BossFocus.approach(TAU * 3.0 - 0.1, 0.1, 1000.0, 1.0)   # lacet cumulé : passe par le plus court
	assert_float(wrapf(v, -PI, PI)).is_equal_approx(0.1, 0.01)
	assert_float(BossFocus.approach(1.0, 2.0, 5.0, 0.0)).is_equal(1.0)


func test_aim_point_follows_model_scale() -> void:
	var b := _boss()
	b.global_position = Vector3(3, 0, 4)
	var p := BossFocus.aim_point(b, CFG)
	assert_vector(p).is_equal_approx(Vector3(3, 3.2, 4), Vector3.ONE * 0.001)


# --- Recul du combat de boss (audit AAA point 14, 2026-12-11) -------------------------------------------

func test_fighting_is_true_only_after_the_entry_and_within_range() -> void:
	# Arrange
	var b := _boss()
	b.global_position = Vector3(10.0, 0.0, 0.0)
	# Act / Assert : entrée en cours → pas encore de recul
	assert_bool(BossFocus.fighting(b, Vector3.ZERO, 45.0)).is_false()
	# Act / Assert : il se bat, à portée
	b.state = 1
	assert_bool(BossFocus.fighting(b, Vector3.ZERO, 45.0)).is_true()
	# Act / Assert : trop loin, ou mort
	assert_bool(BossFocus.fighting(b, Vector3.ZERO, 5.0)).is_false()
	b.is_dead = true
	assert_bool(BossFocus.fighting(b, Vector3.ZERO, 45.0)).is_false()


func test_fight_share_eases_towards_its_target_without_overshoot() -> void:
	# Arrange
	var share := 0.0
	# Act : une seconde à 60 images/s, k = 1,2
	for i in 60:
		share = BossFocus.ease_share(share, 1.0, 1.2, 1.0 / 60.0)
	# Assert : 1 − e^(−1,2) ≈ 0,70, jamais au-delà de la cible
	assert_float(share).is_equal_approx(1.0 - exp(-1.2), 0.01)
	assert_float(BossFocus.ease_share(0.99, 1.0, 50.0, 1.0)).is_less_equal(1.0)

extends GdUnitTestSuite
## Couvre : esquive au dernier moment (hero_controller.json > read_dodge, GDD Contrôleur du héros, Player Fantasy) —
## règles pures de HeroKit : quel coup évité compte, et recharge du dash rendue sans passer sous le plancher du
## 2026-11-21 (pas de dash enchaîné sans fin).

const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")


func test_real_hit_evaded_during_a_fresh_dash_is_read() -> void:
	assert_bool(HeroKit.is_read_dodge(true, false, false)).is_true()


func test_second_hit_evaded_during_the_same_dash_is_not_read() -> void:
	assert_bool(HeroKit.is_read_dodge(true, true, false)).is_false()


func test_soft_zone_tick_is_never_read() -> void:
	assert_bool(HeroKit.is_read_dodge(true, false, true)).is_false()


func test_hit_evaded_outside_the_dash_is_not_read() -> void:
	# Invulnérable pour une autre raison (coup reçu juste avant, ultime) : pas une esquive
	assert_bool(HeroKit.is_read_dodge(false, false, false)).is_false()


func test_cooldown_becomes_dash_left_plus_refill() -> void:
	# 0,1 s de dash restant + 0,25 s : prêt 0,35 s plus tard au lieu de 0,6 s
	assert_float(HeroKit.read_dodge_cooldown(0.6, 0.1, 0.25, 0.25)).is_equal_approx(0.35, 0.0001)


func test_cooldown_is_never_lengthened() -> void:
	assert_float(HeroKit.read_dodge_cooldown(0.2, 0.1, 0.25, 0.25)).is_equal_approx(0.2, 0.0001)


func test_refill_never_goes_under_the_dash_floor() -> void:
	# Un réglage à 0 s garderait quand même le plancher de 0,25 s après la fin du dash
	assert_float(HeroKit.read_dodge_cooldown(0.6, 0.1, 0.0, 0.25)).is_equal_approx(0.35, 0.0001)

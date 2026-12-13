extends GdUnitTestSuite
## Garde d'un boss fermé (`boss_guard.gd`, Astrarique, demande de Juan David du 2026-12-10) : fermée hors récupération
## et Étourdi, dégâts réduits à `closed_damage_mult` fermée, fondu de la coque et de la barre.

const BossGuard := preload("res://src/gameplay/bosses/boss_guard.gd")

const CHOOSE := 1
const WINDUP := 2
const ACTIVE := 3
const RECOVER := 4
const STUNNED := 6


func test_is_closed_outside_recover_and_stun_open_during_them() -> void:
	# Arrange / Act / Assert
	for s in [CHOOSE, WINDUP, ACTIVE]:
		assert_bool(BossGuard.is_closed(s)).is_true()
	assert_bool(BossGuard.is_closed(RECOVER)).is_false()
	assert_bool(BossGuard.is_closed(STUNNED)).is_false()


func test_damage_mult_closed_uses_data_and_open_is_full() -> void:
	# Arrange
	var cfg := {"closed_damage_mult": 0.1}
	# Act / Assert
	assert_float(BossGuard.damage_mult(true, cfg)).is_equal_approx(0.1, 0.0001)
	assert_float(BossGuard.damage_mult(false, cfg)).is_equal(1.0)


func test_damage_mult_closed_never_zero_by_default_and_clamped() -> void:
	# Arrange / Act / Assert : sans donnée, jamais intouchable (le bug d'origine) ; borné à 0..1
	assert_float(BossGuard.damage_mult(true, {})).is_equal_approx(BossGuard.DEFAULT_CLOSED_MULT, 0.0001)
	assert_float(BossGuard.damage_mult(true, {})).is_greater(0.0)
	assert_float(BossGuard.damage_mult(true, {"closed_damage_mult": 3.0})).is_equal(1.0)


func test_approach_moves_by_delta_over_fade_and_snaps_without_fade() -> void:
	# Arrange / Act / Assert
	assert_float(BossGuard.approach(0.0, 1.0, 0.1, 0.2)).is_equal_approx(0.5, 0.0001)
	assert_float(BossGuard.approach(0.9, 1.0, 0.1, 0.2)).is_equal(1.0)
	assert_float(BossGuard.approach(1.0, 0.0, 0.1, 0.0)).is_equal(0.0)

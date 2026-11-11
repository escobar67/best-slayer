extends GdUnitTestSuite
## Couvre : ADR-0004, GDD Combat & dégâts F1 — Combat.apply est le seul point d'entrée des dégâts.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")


class FakeTarget extends Node:
	var armor := 0.0
	var resist := {}
	var invulnerable := false
	var dead := false
	var team := "enemy"
	var mult := 1.0
	var received: Array = []

	func combat_profile() -> Dictionary:
		return {"armor": armor, "resist": resist, "invulnerable": invulnerable, "dead": dead, "team": team}

	func incoming_multiplier(_p: RefCounted) -> float:
		return mult

	func on_damage(final: int, packet: RefCounted) -> void:
		received.append([final, packet])


func _target() -> FakeTarget:
	return auto_free(FakeTarget.new())


func test_plain_hit() -> void:
	var t := _target()
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO)).is_equal(10)
	assert_int(t.received.size()).is_equal(1)


func test_armor_is_in_points_with_diminishing_returns() -> void:
	var t := _target()
	t.armor = 100.0  # 100 / (100 + 100) = 50 %
	assert_int(Combat.hit(t, 20.0, Vector3.ZERO)).is_equal(10)
	t.armor = 10.0   # ≈ 9 %
	assert_int(Combat.hit(t, 100.0, Vector3.ZERO)).is_equal(91)


func test_armor_does_not_reduce_non_physical_types() -> void:
	var t := _target()
	t.armor = 100.0
	assert_int(Combat.hit(t, 20.0, Vector3.ZERO, 0.0, {"type": "feu"})).is_equal(20)


func test_resistance_by_type() -> void:
	var t := _target()
	t.resist = {"feu": 0.5}
	assert_int(Combat.hit(t, 20.0, Vector3.ZERO, 0.0, {"type": "feu"})).is_equal(10)
	assert_int(Combat.hit(t, 20.0, Vector3.ZERO, 0.0, {"type": "foudre"})).is_equal(20)


func test_crit_uses_crit_damage_stat_not_a_hardcoded_x2() -> void:
	var t := _target()
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO, 0.0, {"is_crit": true, "crit_damage": 2.0})).is_equal(20)
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO, 0.0, {"is_crit": true, "crit_damage": 3.5})).is_equal(35)


func test_damage_stat_multiplies() -> void:
	var t := _target()
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO, 0.0, {"damage_stat": 1.5})).is_equal(15)


func test_invulnerable_and_dead_targets_ignore_the_hit() -> void:
	var t := _target()
	t.invulnerable = true
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO)).is_equal(0)
	t.invulnerable = false
	t.dead = true
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO)).is_equal(0)
	assert_int(t.received.size()).is_equal(0)


func test_same_team_is_ignored_unless_friendly_fire() -> void:
	var t := _target()
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(0)
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO, 0.0, {"team": "enemy", "friendly_fire": true})).is_equal(10)
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO, 0.0, {"team": "hero"})).is_equal(10)


func test_incoming_multiplier_applies_before_armor() -> void:
	var t := _target()
	t.mult = 0.2
	assert_int(Combat.hit(t, 10.0, Vector3.ZERO)).is_equal(2)


func test_zero_base_emits_nothing_and_minimum_is_one() -> void:
	var t := _target()
	assert_int(Combat.hit(t, 0.0, Vector3.ZERO)).is_equal(0)
	t.armor = 150.0
	assert_int(Combat.hit(t, 0.5, Vector3.ZERO)).is_equal(1)


func test_invalid_target_is_safe() -> void:
	assert_int(Combat.hit(null, 10.0, Vector3.ZERO)).is_equal(0)
	assert_int(Combat.hit(auto_free(Node.new()), 10.0, Vector3.ZERO)).is_equal(0)

extends GdUnitTestSuite
## Couvre : GDD IA ennemie — squelette commun (States and Transitions), rythme de pensée (R11). Story ia-001.

const EnemyPhases := preload("res://src/gameplay/enemies/enemy_phases.gd")
const P := EnemyPhases.Phase


func test_attack_cycle_follows_skeleton_order_allowed() -> void:
	var cycle := [P.SPAWN, P.MOVE, P.WINDUP, P.ACTIVE, P.RECOVER, P.MOVE]
	for i in cycle.size() - 1:
		assert_bool(EnemyPhases.can_transition(cycle[i], cycle[i + 1])).is_true()


func test_skipping_windup_is_refused() -> void:
	assert_bool(EnemyPhases.can_transition(P.MOVE, P.ACTIVE)).is_false()
	assert_bool(EnemyPhases.can_transition(P.SPAWN, P.WINDUP)).is_false()
	assert_bool(EnemyPhases.can_transition(P.RECOVER, P.WINDUP)).is_false()


func test_stun_and_death_reachable_from_every_living_phase() -> void:
	for p in [P.SPAWN, P.MOVE, P.WINDUP, P.ACTIVE, P.RECOVER, P.STUNNED]:
		assert_bool(EnemyPhases.can_transition(p, P.STUNNED)).is_true()
		assert_bool(EnemyPhases.can_transition(p, P.DEAD)).is_true()


func test_dead_is_terminal() -> void:
	for p in P.values():
		assert_bool(EnemyPhases.can_transition(P.DEAD, p)).is_false()


func test_interrupt_windup_to_recover_allowed() -> void:
	assert_bool(EnemyPhases.can_transition(P.WINDUP, P.RECOVER)).is_true()


func test_stunned_returns_to_move_only() -> void:
	assert_bool(EnemyPhases.can_transition(P.STUNNED, P.MOVE)).is_true()
	assert_bool(EnemyPhases.can_transition(P.STUNNED, P.WINDUP)).is_false()
	assert_bool(EnemyPhases.can_transition(P.STUNNED, P.ACTIVE)).is_false()


func test_acting_phases_exclude_spawn_stun_dead() -> void:
	assert_bool(EnemyPhases.is_acting(P.SPAWN)).is_false()
	assert_bool(EnemyPhases.is_acting(P.STUNNED)).is_false()
	assert_bool(EnemyPhases.is_acting(P.DEAD)).is_false()
	assert_bool(EnemyPhases.is_acting(P.WINDUP)).is_true()


func test_decision_tick_every_three_ticks_twenty_hz() -> void:
	var decisions := 0
	for t in 60:
		if EnemyPhases.is_decision_tick(t, 3):
			decisions += 1
	assert_int(decisions).is_equal(20)
	assert_bool(EnemyPhases.is_decision_tick(7, 1)).is_true()

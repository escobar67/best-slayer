extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-09 (F5) — explosion du Pétard et crédit. Story ia-004.

const EnemyRules := preload("res://src/gameplay/enemies/enemy_rules.gd")


func test_killed_before_fuse_does_not_explode() -> void:
	assert_bool(EnemyRules.petard_explodes_on_death(false, true)).is_false()


func test_killed_during_fuse_explodes() -> void:
	assert_bool(EnemyRules.petard_explodes_on_death(true, true)).is_true()


func test_out_of_arena_death_never_explodes() -> void:
	assert_bool(EnemyRules.petard_explodes_on_death(true, false)).is_false()


func test_credit_goes_to_killer_during_fuse() -> void:
	var killer: Node = auto_free(Node.new())
	var pusher: Node = auto_free(Node.new())
	assert_object(EnemyRules.blast_credit(killer, true, pusher, 9.5, 10.0, 2.0)).is_same(killer)


func test_credit_goes_to_recent_pusher_otherwise() -> void:
	var pusher: Node = auto_free(Node.new())
	assert_object(EnemyRules.blast_credit(null, false, pusher, 8.0, 10.0, 2.0)).is_same(pusher)
	assert_object(EnemyRules.blast_credit(null, false, pusher, 7.9, 10.0, 2.0)).is_null()


func test_no_credit_without_hero() -> void:
	assert_object(EnemyRules.blast_credit(null, true, null, 0.0, 10.0, 2.0)).is_null()

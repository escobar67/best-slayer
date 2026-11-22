extends GdUnitTestSuite
## Plan multijoueur E12 / ADR-0015 point 9 : les identifiants réseau ne valent jamais 0, ne sont jamais donnés deux fois
## tant que l'entité vit, et un identifiant libéré n'est pas redonné aussitôt (un instantané en retard ne peut pas viser
## le nouvel ennemi).

const NetIds := preload("res://src/net/net_ids.gd")

const COUNT := 50


func test_ids_are_never_zero_and_never_taken_twice() -> void:
	# Arrange
	var ids := NetIds.new()
	var seen := {}
	# Act
	for i in COUNT:
		seen[ids.take()] = true
	# Assert
	assert_int(seen.size()).is_equal(COUNT)
	assert_bool(seen.has(0)).is_false()
	assert_int(ids.in_use()).is_equal(COUNT)


func test_a_released_id_is_not_given_back_at_once() -> void:
	# Arrange
	var ids := NetIds.new()
	var first := ids.take()
	ids.release(first)
	# Act
	var next := ids.take()
	# Assert
	assert_int(next).is_not_equal(first)
	assert_int(ids.in_use()).is_equal(1)


func test_after_a_full_turn_a_live_id_is_skipped() -> void:
	# Arrange : l'identifiant 1 reste vivant pendant que tous les autres font le tour.
	var ids := NetIds.new()
	var kept := ids.take()
	for i in NetIds.MAX_ID - 1:
		ids.release(ids.take())
	# Act
	var next := ids.take()
	# Assert
	assert_int(kept).is_equal(1)
	assert_int(next).is_not_equal(kept)
	assert_int(next).is_between(1, NetIds.MAX_ID)

extends GdUnitTestSuite
## Story vagues-005 — GDD Vagues & apparitions F6 (anneau), R7 (groupes), R9 (contraintes). CA-07 (partie logique).

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

## Fixture : deux héros à 10 m l'un de l'autre, un bloc (faux obstacle) de 4 × 4 m au nord
const HERO_A := Vector3(-5.0, 0.0, 0.0)
const HERO_B := Vector3(5.0, 0.0, 0.0)
const BLOCK_CENTER := Vector3(0.0, 0.0, 12.0)
const BLOCK_HALF := 2.0

var cfg: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("arena_waves")


func _fake_floor(p: Vector3) -> bool:
	return absf(p.x - BLOCK_CENTER.x) > BLOCK_HALF or absf(p.z - BLOCK_CENTER.z) > BLOCK_HALF


func test_500_positions_two_heroes_respect_ring_and_distances() -> void:
	var rng := GameRng.new(2026)
	var heroes := [HERO_A, HERO_B]
	var bad := 0
	for i in 500:
		var p := SpawnPlacer.pick(HERO_A, heroes, [], cfg, rng, _fake_floor)
		var d_anchor := SpawnPlacer.flat_distance(p, HERO_A)
		if SpawnPlacer.nearest(p, heroes) < float(cfg["spawn_min_distance"]):
			bad += 1
		elif d_anchor < float(cfg["spawn_ring_min"]) - 0.001 or d_anchor > float(cfg["spawn_ring_max"]) + 0.001:
			bad += 1
		elif not _fake_floor(p) or not SpawnPlacer.in_arena(p, cfg):
			bad += 1
	assert_int(bad).is_equal(0)


func test_position_avoids_hazard_zones() -> void:
	var rng := GameRng.new(4)
	var hazards := [Vector3(0.0, 0.0, -12.0), Vector3(-15.0, 0.0, 0.0)]
	for i in 300:
		var p := SpawnPlacer.pick(Vector3.ZERO, [Vector3.ZERO], hazards, cfg, rng, func(_p: Vector3) -> bool: return true)
		assert_float(SpawnPlacer.nearest(p, hazards)).is_greater_equal(float(cfg["spawn_hazard_distance"]))


func test_no_valid_attempt_falls_back_to_farthest_point_in_arena() -> void:
	var rng := GameRng.new(9)
	# Héros au centre, distance minimale impossible à respecter : on garde l'essai le plus éloigné
	var strict := cfg.duplicate()
	strict["spawn_min_distance"] = 100.0
	var p := SpawnPlacer.pick(Vector3.ZERO, [Vector3.ZERO], [], strict, rng, func(_p: Vector3) -> bool: return true)
	assert_bool(SpawnPlacer.in_arena(p, strict)).is_true()
	assert_float(SpawnPlacer.flat_distance(p, Vector3.ZERO)).is_greater_equal(float(cfg["spawn_ring_min"]))


func test_group_members_within_three_meters_of_each_other() -> void:
	var rng := GameRng.new(11)
	var center := Vector3(15.0, 0.0, 0.0)
	var members: Array = [center]
	for i in 3:
		members.append(SpawnPlacer.group_member(center, [Vector3.ZERO], [], cfg, rng, _fake_floor))
	for a: Vector3 in members:
		for b: Vector3 in members:
			assert_float(SpawnPlacer.flat_distance(a, b)).is_less(3.0)


func test_group_member_never_closer_than_min_distance_to_hero() -> void:
	var rng := GameRng.new(12)
	var center := Vector3(8.5, 0.0, 0.0)  # centre tout juste valable
	for i in 200:
		var p := SpawnPlacer.group_member(center, [Vector3.ZERO], [], cfg, rng, _fake_floor)
		assert_float(SpawnPlacer.nearest(p, [Vector3.ZERO])).is_greater_equal(float(cfg["spawn_min_distance"]))


func test_anchor_rotates_between_heroes() -> void:
	assert_array([SpawnPlacer.anchor_index(1, 3), SpawnPlacer.anchor_index(2, 3), SpawnPlacer.anchor_index(3, 3)]) \
		.is_equal([1, 2, 0])
	assert_int(SpawnPlacer.anchor_index(5, 0)).is_equal(0)

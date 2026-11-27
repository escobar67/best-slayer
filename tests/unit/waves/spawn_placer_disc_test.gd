extends GdUnitTestSuite
## Arène ronde (Radôme 12, carte « radome » de arena_maps.json, 2026-11-25) : les apparitions et les points ramenés
## dans l'arène restent dans le disque `arena_radius`. Les coins du carré d'avant sortaient du muret.

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")

var cfg: Dictionary


func before_test() -> void:
	cfg = MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), GameData.get_domain("arena_maps"), "radome")


func _always_free(_p: Vector3) -> bool:
	return true


func test_corner_of_the_square_is_outside_the_disc() -> void:
	var r := float(cfg["arena_radius"])
	assert_bool(SpawnPlacer.in_arena(Vector3(r * 0.8, 0, r * 0.8), cfg)).is_false()
	assert_bool(SpawnPlacer.in_arena(Vector3(0, 0, r - 0.1), cfg)).is_true()


func test_clamp_brings_points_back_inside_the_disc() -> void:
	var p := SpawnPlacer.clamp_to_arena(Vector3(40, 0.3, 40), cfg)
	assert_float(Vector2(p.x, p.z).length()).is_equal_approx(float(cfg["arena_radius"]), 0.001)
	assert_float(p.y).is_equal_approx(0.3, 0.0001)


## 1 000 tirages depuis des héros près du muret : aucune apparition hors du disque.
func test_1000_spawns_near_the_wall_stay_inside_the_disc() -> void:
	var rng := GameRng.new(1225)
	var r := float(cfg["arena_radius"])
	var outside := 0
	for i in 1000:
		var a := TAU * i / 1000.0
		var hero := Vector3(cos(a) * (r - 2.0), 0, sin(a) * (r - 2.0))
		var p := SpawnPlacer.pick(hero, [hero], [], cfg, rng, _always_free)
		if Vector2(p.x, p.z).length() > r + 0.001:
			outside += 1
	assert_int(outside).is_equal(0)


func test_square_arena_is_unchanged_without_radius() -> void:
	var square := GameData.get_domain("arena_waves")
	assert_bool(SpawnPlacer.in_arena(Vector3(20, 0, 20), square)).is_true()
	assert_object(SpawnPlacer.clamp_to_arena(Vector3(40, 0, 0), square)).is_equal(
		Vector3(float(square["arena_half_size"]), 0, 0))


## Filet de sécurité (2026-11-27) : derrière le muret du Radôme (30 à 30,8 m) = sorti ; au pied du muret = dedans.
func test_enemy_behind_the_radome_wall_counts_as_escaped() -> void:
	assert_bool(SpawnPlacer.escaped(Vector3(31.5, 0, 0), cfg)).is_true()
	assert_bool(SpawnPlacer.escaped(Vector3(0, 0, -40), cfg)).is_true()


func test_enemy_against_the_inner_face_of_the_wall_is_not_escaped() -> void:
	# centre d'un ennemi plaqué au muret : 30 m moins son rayon
	assert_bool(SpawnPlacer.escaped(Vector3(0, 0, 29.5), cfg)).is_false()
	assert_bool(SpawnPlacer.escaped(Vector3(20, 0, 20), cfg)).is_false()


func test_square_arena_escape_starts_at_the_court_wall() -> void:
	var square := GameData.get_domain("arena_waves")
	assert_bool(SpawnPlacer.escaped(Vector3(30.5, 0, 0), square)).is_false()
	assert_bool(SpawnPlacer.escaped(Vector3(0, 0, -32.0), square)).is_true()

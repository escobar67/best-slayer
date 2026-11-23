extends GdUnitTestSuite
## Arène « Le Radôme 12 » (planche validée le 2026-11-23, agrandie pour la coop) : la disposition tirée de
## `assets/data/arena_radome.json` respecte les règles de jouabilité du GDD Arène procédurale (passages ≥ 3 m et
## connexité F2/F3, apparitions 4d/4e, hauteur des obstacles règle 7) et laisse la place à 4 héros.

const RadomeLayout := preload("res://src/levels/radome/radome_layout.gd")
const MIN_PASSAGE := 3.0
const CELL := 0.5

var _layout: Dictionary


func before() -> void:
	var cfg := JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/arena_radome.json")) as Dictionary
	_layout = RadomeLayout.build(cfg)


## Plus grande que la planche (Ø 46 m) et aussi grande que la Cour (54 × 54 m), inscrite dans 70 × 70 m (ADR-0012).
func test_arena_is_bigger_than_the_board_and_fits_the_budget() -> void:
	var r := float(_layout["play_radius"])
	assert_float(r * 2.0).is_greater(46.0)
	assert_float(RadomeLayout.play_area(_layout)).is_greater_equal(54.0 * 54.0 * 0.95)
	assert_float(r * 2.0 + 2.0 * float((_layout["wall"] as Dictionary).get("thickness", 0.8))).is_less_equal(70.0)


## F2 / F3 : un passage de 3 m (héros + Tank) relie toute la piste depuis l'apparition du héros.
func test_whole_pad_is_reachable_with_three_meter_passages() -> void:
	var cells := RadomeLayout.open_cells(_layout, CELL, MIN_PASSAGE * 0.5)
	var spawn: Vector2 = _layout["hero_spawns"][0]
	var start := Vector2i(roundi(spawn.x / CELL), roundi(spawn.y / CELL))
	assert_float(RadomeLayout.reachable_ratio(cells, start)).is_equal(1.0)


## Règle 7 : les couverts restent bas (aucun ennemi caché derrière).
func test_barriers_stay_low() -> void:
	assert_int((_layout["barriers"] as Array).size()).is_greater(0)
	for b: Dictionary in _layout["barriers"]:
		assert_float((b["size"] as Vector3).y).is_less_equal(0.8)


## Mêlée à plusieurs : aucun bloc dans le cercle central.
func test_center_stays_clear_for_coop_melee() -> void:
	var clear := float(_layout["center_clear"])
	assert_float(clear).is_greater_equal(10.0)
	for b: Dictionary in _layout["barriers"]:
		assert_float((b["pos"] as Vector2).length() - (b["size"] as Vector3).x * 0.5).is_greater_equal(clear)


## Coop : 4 points d'apparition de héros, à ≥ 2 m l'un de l'autre et ≥ 1,5 m de tout obstacle (règle 4e).
func test_four_hero_spawns_are_spaced_and_clear() -> void:
	var heroes: Array = _layout["hero_spawns"]
	assert_int(heroes.size()).is_equal(4)
	for i in heroes.size():
		assert_bool(RadomeLayout.is_open(_layout, heroes[i], 1.5)).is_true()
		for j in range(i + 1, heroes.size()):
			assert_float((heroes[i] as Vector2).distance_to(heroes[j])).is_greater_equal(2.0)


## Règle 4d : au moins 12 points d'apparition d'ennemis, libres, loin des héros et sur la piste.
func test_enemy_spawns_ring_is_valid() -> void:
	var spawns: Array = _layout["enemy_spawns"]
	assert_int(spawns.size()).is_greater_equal(12)
	for p: Vector2 in spawns:
		assert_bool(RadomeLayout.is_open(_layout, p, 1.0)).is_true()
		assert_float(p.length()).is_between(9.0, 22.0)
		for h: Vector2 in _layout["hero_spawns"]:
			assert_float(p.distance_to(h)).is_greater_equal(8.0)


func test_barrier_distance_is_zero_inside_and_grows_outside() -> void:
	var b: Dictionary = (_layout["barriers"] as Array)[0]
	var c: Vector2 = b["pos"]
	assert_float(RadomeLayout.barrier_distance(_layout, c)).is_equal(0.0)
	assert_float(RadomeLayout.barrier_distance(_layout, c * 1.0 + c.normalized() * 3.0)).is_greater(2.0)


func test_tangent_rotation_lays_the_block_along_the_ring() -> void:
	# Un bloc à l'est (angle 0) est posé le long de l'axe nord-sud
	var lay := RadomeLayout.build({"play_radius": 30.0, "barriers": {"size": [2.6, 0.75, 1.0],
		"rings": [{"radius": 15.0, "angles": [0]}]}, "hero_spawns": [[0, 9]], "enemy_spawns": {"count": 0}})
	assert_float(RadomeLayout.barrier_distance(lay, Vector2(15.0, 1.2))).is_equal(0.0)   # dans la longueur (1,3 m)
	assert_float(RadomeLayout.barrier_distance(lay, Vector2(16.2, 0.0))).is_greater(0.5)   # hors de l'épaisseur

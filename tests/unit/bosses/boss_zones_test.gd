extends GdUnitTestSuite
## Zones au sol des attaques de boss (GDD Boss scriptés, refonte 2026-11-18) : géométrie pure de `boss_zones.gd`.

const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")

const ORIGIN := Vector3.ZERO
const INNER := 4.0
const OUTER := 9.0


func test_annulus_spares_the_inner_disc_and_the_outside() -> void:
	assert_bool(BossZones.in_annulus(Vector3(2.0, 0.0, 0.0), ORIGIN, INNER, OUTER)).is_false()
	assert_bool(BossZones.in_annulus(Vector3(0.0, 0.0, 6.0), ORIGIN, INNER, OUTER)).is_true()
	assert_bool(BossZones.in_annulus(Vector3(9.5, 0.0, 0.0), ORIGIN, INNER, OUTER)).is_false()


func test_corridor_covers_its_length_and_half_width_only() -> void:
	var dir := Vector3(1.0, 0.0, 0.0)
	assert_bool(BossZones.in_corridor(Vector3(6.0, 0.0, 0.8), ORIGIN, dir, 12.0, 0.9)).is_true()
	assert_bool(BossZones.in_corridor(Vector3(6.0, 0.0, 1.0), ORIGIN, dir, 12.0, 0.9)).is_false()
	assert_bool(BossZones.in_corridor(Vector3(-1.0, 0.0, 0.0), ORIGIN, dir, 12.0, 0.9)).is_false()
	assert_bool(BossZones.in_corridor(Vector3(12.5, 0.0, 0.0), ORIGIN, dir, 12.0, 0.9)).is_false()


func test_sector_wraps_around_the_full_turn() -> void:
	var quarter := TAU / 4.0
	# Secteur de 315° à 405° : il passe par l'angle 0
	assert_bool(BossZones.in_sector(Vector3(5.0, 0.0, 0.0), ORIGIN, deg_to_rad(315.0), quarter, 14.0)).is_true()
	assert_bool(BossZones.in_sector(Vector3(0.0, 0.0, 5.0), ORIGIN, deg_to_rad(315.0), quarter, 14.0)).is_false()
	assert_bool(BossZones.in_sector(Vector3(15.0, 0.0, 0.0), ORIGIN, deg_to_rad(315.0), quarter, 14.0)).is_false()


func test_dial_lights_every_other_sector_first() -> void:
	assert_array(BossZones.dial_first(4)).contains_exactly([0, 2])
	assert_array(BossZones.dial_first(6)).contains_exactly([0, 2, 4])


func test_star_lanes_are_evenly_spread() -> void:
	var dirs := BossZones.star_dirs(0.3, 5)
	assert_int(dirs.size()).is_equal(5)
	for i in 5:
		assert_float(rad_to_deg(dirs[i].angle_to(dirs[(i + 1) % 5]))).is_equal_approx(72.0, 0.01)


func test_sweep_turns_by_the_arc_towards_the_chosen_side() -> void:
	var start := Vector3(1.0, 0.0, 0.0)
	assert_vector(BossZones.sweep_dir(start, 100.0, 1.0, 0.0)).is_equal_approx(start, Vector3.ONE * 0.001)
	assert_float(rad_to_deg(start.angle_to(BossZones.sweep_dir(start, 100.0, 1.0, 1.0)))).is_equal_approx(100.0, 0.01)
	var target := start.rotated(Vector3.UP, 0.5)
	assert_float(BossZones.sweep_side(start, target)).is_equal(1.0)
	assert_float(BossZones.sweep_side(start, start.rotated(Vector3.UP, -0.5))).is_equal(-1.0)
	# À mi-course le balayage va bien vers la cible, pas à l'opposé
	assert_bool(BossZones.sweep_dir(start, 100.0, 1.0, 0.5).dot(target) > start.dot(target)).is_true()


func test_gulp_gives_one_orb_per_three_puddles_within_bounds() -> void:
	assert_int(BossZones.gulp_orbs(0, 3, 1, 4)).is_equal(1)
	assert_int(BossZones.gulp_orbs(3, 3, 1, 4)).is_equal(1)
	assert_int(BossZones.gulp_orbs(4, 3, 1, 4)).is_equal(2)
	assert_int(BossZones.gulp_orbs(10, 3, 1, 4)).is_equal(4)
	assert_int(BossZones.gulp_orbs(30, 3, 1, 4)).is_equal(4)


func test_saw_bounces_back_inside_the_arena() -> void:
	var edge := 20.0
	assert_vector(BossZones.bounce(Vector3(20.5, 0.0, 0.0), Vector3(1.0, 0.0, 0.3), edge)).is_equal(Vector3(-1.0, 0.0, 0.3))
	assert_vector(BossZones.bounce(Vector3(0.0, 0.0, -20.5), Vector3(0.4, 0.0, -1.0), edge)).is_equal(Vector3(0.4, 0.0, 1.0))
	assert_vector(BossZones.bounce(Vector3(5.0, 0.0, 5.0), Vector3(1.0, 0.0, 0.0), edge)).is_equal(Vector3(1.0, 0.0, 0.0))
	# Déjà en train de revenir : pas de second rebond
	assert_vector(BossZones.bounce(Vector3(20.5, 0.0, 0.0), Vector3(-1.0, 0.0, 0.0), edge)).is_equal(Vector3(-1.0, 0.0, 0.0))


func test_orbit_points_share_the_ring_evenly() -> void:
	var a := BossZones.orbit_point(ORIGIN, 5.0, 0, 6, 0.0)
	var b := BossZones.orbit_point(ORIGIN, 5.0, 3, 6, 0.0)
	assert_float(a.length()).is_equal_approx(5.0, 0.001)
	assert_vector(a + b).is_equal_approx(Vector3.ZERO, Vector3.ONE * 0.001)


func test_sector_triangles_stay_between_the_two_radii() -> void:
	var tris := BossZones.sector_triangles(0.0, TAU / 4.0, 4.0, 9.0, 8)
	assert_int(tris.size()).is_equal(8 * 6)
	for p: Vector3 in tris:
		assert_float(p.length()).is_between(3.999, 9.001)
		assert_float(p.y).is_equal(0.0)

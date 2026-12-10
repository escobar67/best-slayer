extends GdUnitTestSuite
## Laser verrouillé du Crapaud (`laser_lock.gd`, demande de Juan David du 2026-12-10) : un seul héros visé, cible qui
## suit puis se fige, temps d'esquive, zone touchée (ligne basse du faisceau + explosion), enveloppe du tir.

const LaserLock := preload("res://src/gameplay/bosses/laser_lock.gd")
const GameData := preload("res://src/core/game_data.gd")

const CFG := {"lock_time": 1.0, "follow_speed": 10.0, "max_range": 20.0, "width": 2.0, "impact_radius": 2.0,
	"beam": {"muzzle_forward": 2.4, "muzzle_height": 3.0, "hit_height": 1.9, "fade": 0.2}}


func test_pick_index_chooses_exactly_one_hero_among_four() -> void:
	# Arrange / Act / Assert : en coop, un seul des 4, couvrant les 4 selon le tirage ; aucun héros → -1
	assert_int(LaserLock.pick_index(4, 0.0)).is_equal(0)
	assert_int(LaserLock.pick_index(4, 0.3)).is_equal(1)
	assert_int(LaserLock.pick_index(4, 0.99)).is_equal(3)
	assert_int(LaserLock.pick_index(4, 1.0)).is_equal(3)
	assert_int(LaserLock.pick_index(1, 0.7)).is_equal(0)
	assert_int(LaserLock.pick_index(0, 0.5)).is_equal(-1)


func test_lock_happens_at_lock_time_and_leaves_the_rest_to_dodge() -> void:
	# Arrange / Act / Assert
	assert_bool(LaserLock.is_locked(0.99, CFG)).is_false()
	assert_bool(LaserLock.is_locked(1.0, CFG)).is_true()
	assert_float(LaserLock.dodge_window(1.45, CFG)).is_equal_approx(0.45, 0.0001)
	assert_float(LaserLock.dodge_window(0.5, CFG)).is_equal(0.0)


func test_data_leaves_a_real_dodge_window_after_the_lock() -> void:
	# Arrange
	var jet: Dictionary = ((GameData.get_domain("bosses")["mere_crachat"] as Dictionary)["attacks"] as Dictionary)["jet"]
	# Act
	var window := LaserLock.dodge_window(float(jet["windup"]), jet)
	# Assert : quelques images pour esquiver (au moins 0,3 s), mais pas une éternité
	assert_float(window).is_greater_equal(0.3)
	assert_float(window).is_less_equal(0.8)


func test_follow_moves_toward_the_hero_at_follow_speed() -> void:
	# Arrange
	var from := Vector3.ZERO
	# Act
	var step := LaserLock.follow(from, Vector3(5.0, 1.2, 0.0), 0.1, CFG)
	# Assert : 10 m/s × 0,1 s = 1 m, au sol
	assert_vector(step).is_equal_approx(Vector3(1.0, 0.0, 0.0), Vector3.ONE * 0.0001)


func test_clamp_range_keeps_the_target_within_max_range() -> void:
	# Act / Assert
	assert_vector(LaserLock.clamp_range(Vector3.ZERO, Vector3(30.0, 0.0, 0.0), CFG)).is_equal_approx(
			Vector3(20.0, 0.0, 0.0), Vector3.ONE * 0.0001)
	assert_vector(LaserLock.clamp_range(Vector3.ZERO, Vector3(5.0, 0.0, 0.0), CFG)).is_equal(Vector3(5.0, 0.0, 0.0))


func test_beam_reach_follows_the_beam_geometry() -> void:
	# Bouche 2,4 m devant à 3 m de haut, sol à 16 m : le faisceau passe sous 1,9 m à 16 − 13,6 × 1,9 / 3 = 7,387 m
	assert_float(LaserLock.beam_reach(16.0, CFG["beam"])).is_equal_approx(7.3867, 0.001)
	assert_float(LaserLock.beam_reach(16.0, {"muzzle_forward": 2.4, "muzzle_height": 3.0, "hit_height": 5.0})) \
			.is_equal_approx(2.4, 0.001)


func test_hits_on_the_low_line_and_in_the_blast_only() -> void:
	# Arrange : boss à l'origine, point visé à 16 m sur +X
	var boss := Vector3.ZERO
	var aim := Vector3(16.0, 0.0, 0.0)
	# Act / Assert
	assert_bool(LaserLock.hits(boss, aim, Vector3(16.0, 0.0, 1.5), CFG)).is_true()    # explosion
	assert_bool(LaserLock.hits(boss, aim, Vector3(10.0, 0.0, 0.8), CFG)).is_true()    # ligne basse
	assert_bool(LaserLock.hits(boss, aim, Vector3(4.0, 0.0, 0.0), CFG)).is_false()    # sous le faisceau, trop près
	assert_bool(LaserLock.hits(boss, aim, Vector3(10.0, 0.0, 1.3), CFG)).is_false()   # hors de la ligne
	assert_bool(LaserLock.hits(boss, aim, Vector3(-10.0, 0.0, 0.0), CFG)).is_false()  # dans son dos


func test_fire_envelope_starts_full_and_fades_at_the_end() -> void:
	# Act / Assert
	assert_float(LaserLock.fire_envelope(0.0, 0.8, CFG["beam"])).is_equal(1.0)
	assert_float(LaserLock.fire_envelope(0.7, 0.8, CFG["beam"])).is_equal_approx(0.5, 0.0001)
	assert_float(LaserLock.fire_envelope(0.9, 0.8, CFG["beam"])).is_equal(0.0)

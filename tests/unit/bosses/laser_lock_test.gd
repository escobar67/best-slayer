extends GdUnitTestSuite
## Laser verrouillé du Crapaud (`laser_lock.gd`, demande de Juan David du 2026-12-10) : un seul héros visé, cible qui
## suit puis se fige, temps d'esquive, laser qui traverse l'arène jusqu'au mur, zone touchée (tous les héros dans
## le faisceau, un coup par `tick`), éjection sur le côté, enveloppe du tir.

const LaserLock := preload("res://src/gameplay/bosses/laser_lock.gd")
const GameData := preload("res://src/core/game_data.gd")

const CFG := {"lock_time": 1.0, "follow_speed": 10.0, "max_length": 70.0, "front": 1.0, "width": 4.0, "tick": 0.25,
	"beam": {"fade": 0.2}}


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
	# Assert : de quoi sortir d'un faisceau large (au moins 0,5 s), mais pas une éternité ; charge longue (≥ 2,5 s) et
	# tir qui dure (≈ 2 s), demandés par Juan David
	assert_float(window).is_greater_equal(0.5)
	assert_float(window).is_less_equal(1.0)
	assert_float(float(jet["windup"])).is_greater_equal(2.5)
	assert_float(float(jet["beam_time"])).is_equal_approx(2.0, 0.25)


func test_follow_moves_toward_the_hero_at_follow_speed() -> void:
	# Arrange
	var from := Vector3.ZERO
	# Act
	var step := LaserLock.follow(from, Vector3(5.0, 1.2, 0.0), 0.1, CFG)
	# Assert : 10 m/s × 0,1 s = 1 m, au sol
	assert_vector(step).is_equal_approx(Vector3(1.0, 0.0, 0.0), Vector3.ONE * 0.0001)


func test_aim_dir_points_from_the_boss_to_the_target_on_the_ground() -> void:
	# Act / Assert
	assert_vector(LaserLock.aim_dir(Vector3(2.0, 3.0, 0.0), Vector3(2.0, 0.0, 5.0))).is_equal_approx(
			Vector3(0.0, 0.0, 1.0), Vector3.ONE * 0.0001)
	assert_vector(LaserLock.aim_dir(Vector3.ZERO, Vector3.ZERO, Vector3.LEFT)).is_equal(Vector3.LEFT)


func test_beam_length_stops_at_the_wall_or_crosses_the_arena() -> void:
	# Act / Assert : mur à 34 m → 34 ; pas de mur → toute la portée ; mur au-delà → portée
	assert_float(LaserLock.beam_length(34.0, CFG)).is_equal(34.0)
	assert_float(LaserLock.beam_length(-1.0, CFG)).is_equal(70.0)
	assert_float(LaserLock.beam_length(90.0, CFG)).is_equal(70.0)


func test_hits_everyone_in_the_beam_far_past_the_target() -> void:
	# Arrange : boss à l'origine, tir vers +X sur 40 m, faisceau de 4 m
	var boss := Vector3.ZERO
	var dir := Vector3(1.0, 0.0, 0.0)
	# Act / Assert
	assert_bool(LaserLock.hits(boss, dir, 40.0, Vector3(8.0, 0.0, 1.9), CFG)).is_true()    # près, dans la largeur
	assert_bool(LaserLock.hits(boss, dir, 40.0, Vector3(35.0, 0.0, -1.5), CFG)).is_true()  # très loin derrière la cible
	assert_bool(LaserLock.hits(boss, dir, 40.0, Vector3(8.0, 0.0, 2.1), CFG)).is_false()   # juste hors de la largeur
	assert_bool(LaserLock.hits(boss, dir, 40.0, Vector3(42.0, 0.0, 0.0), CFG)).is_false()  # derrière le mur
	assert_bool(LaserLock.hits(boss, dir, 40.0, Vector3(-6.0, 0.0, 0.0), CFG)).is_false()  # dans son dos
	assert_bool(LaserLock.hits(boss, dir, 40.0, Vector3(0.5, 0.0, 0.0), CFG)).is_false()   # sous la gueule


func test_can_hit_once_per_tick() -> void:
	# Act / Assert
	assert_bool(LaserLock.can_hit(-1.0, 0.0, CFG)).is_true()
	assert_bool(LaserLock.can_hit(0.0, 0.2, CFG)).is_false()
	assert_bool(LaserLock.can_hit(0.0, 0.25, CFG)).is_true()


func test_push_dir_ejects_sideways_toward_the_nearest_edge() -> void:
	# Arrange
	var dir := Vector3(1.0, 0.0, 0.0)
	# Act / Assert
	assert_vector(LaserLock.push_dir(Vector3.ZERO, dir, Vector3(10.0, 0.0, 0.5))).is_equal_approx(
			Vector3(0.0, 0.0, 1.0), Vector3.ONE * 0.0001)
	assert_vector(LaserLock.push_dir(Vector3.ZERO, dir, Vector3(10.0, 0.0, -0.5))).is_equal_approx(
			Vector3(0.0, 0.0, -1.0), Vector3.ONE * 0.0001)


func test_fire_envelope_starts_full_and_fades_at_the_end() -> void:
	# Act / Assert
	assert_float(LaserLock.fire_envelope(0.0, 2.0, CFG["beam"])).is_equal(1.0)
	assert_float(LaserLock.fire_envelope(1.9, 2.0, CFG["beam"])).is_equal_approx(0.5, 0.0001)
	assert_float(LaserLock.fire_envelope(2.1, 2.0, CFG["beam"])).is_equal(0.0)


func test_charge_and_shot_sounds_carry_across_the_arena() -> void:
	# Arrange : la charge était inaudible de loin (priorité 2, −8 dB : atténuée jusqu'au silence à 40 m)
	var events: Dictionary = GameData.get_domain("audio")["events"]
	# Act / Assert : télégraphe de boss = priorité 1 (plancher d'atténuation) et baisse la musique
	for id: String in ["bos_mere_crachat_windup_jet", "bos_mere_crachat_attack_jet"]:
		var ev: Dictionary = events[id]
		assert_int(int(ev["priority"])).is_equal(1)
		assert_bool(bool(ev.get("duck", false))).is_true()
		assert_float(float(ev["volume_db"])).is_greater_equal(-3.0)

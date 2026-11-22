extends GdUnitTestSuite
## Plan multijoueur E02a : le serveur ne fait jamais confiance à une trame reçue (ADR-0006, ADR-0015).
## `MatchServer.sanitize_frame` recopie la trame en la bornant et la numérote au tick serveur.

const MatchServer := preload("res://src/gameplay/match/match_server.gd")
const F := preload("res://src/gameplay/player/input_frame.gd")


func test_sanitize_renumbers_frame_at_server_tick() -> void:
	# Arrange : une trame qui prétend venir du tick 999
	var sent := F.make(999, Vector2(0.0, -1.0), 0.5, F.DASH)
	# Act
	var got: RefCounted = MatchServer.sanitize_frame(sent, 42)
	# Assert
	assert_int(got.tick).is_equal(42)
	assert_bool(got.has(F.DASH)).is_true()
	assert_float(got.yaw).is_equal(0.5)


func test_sanitize_drops_unknown_buttons_and_limits_move() -> void:
	var sent := F.make(0, Vector2.ZERO, 0.0, 0)
	sent.move = Vector2(5.0, 5.0)  # trame fabriquée à la main, sans passer par make()
	sent.buttons = 0xFFFF
	sent.held = 0xFFFF
	var got: RefCounted = MatchServer.sanitize_frame(sent, 1)
	var known := F.JUMP | F.DASH | F.ATTACK | F.SKILL | F.ULTIMATE | F.INTERACT   # INTERACT : plan multijoueur E06b
	assert_int(got.buttons).is_equal(known)
	assert_int(got.held).is_equal(known)
	assert_float(got.move.length()).is_less_equal(1.0001)


func test_sanitize_replaces_non_finite_values() -> void:
	var sent := F.make(0, Vector2.ZERO, 0.0, 0)
	sent.move = Vector2(NAN, INF)
	sent.yaw = NAN
	var got: RefCounted = MatchServer.sanitize_frame(sent, 1)
	assert_vector(got.move).is_equal(Vector2.ZERO)
	assert_float(got.yaw).is_equal(0.0)


func test_sanitize_returns_a_copy_not_the_received_frame() -> void:
	var sent := F.make(3, Vector2(1, 0), 0.0, F.JUMP)
	var got: RefCounted = MatchServer.sanitize_frame(sent, 4)
	assert_object(got).is_not_same(sent)
	assert_int(sent.tick).is_equal(3)


## Relecture sécurité 2026-11-22 : un lacet énorme (fini) d'un client est ramené dans [−π, π], même direction.
func test_huge_yaw_is_wrapped_into_minus_pi_pi() -> void:
	# Arrange
	var sent: RefCounted = F.make(0, Vector2(0.0, -1.0), 1.0e6, 0)
	# Act
	var got: RefCounted = MatchServer.sanitize_frame(sent, 1)
	# Assert
	assert_float(got.yaw).is_between(-PI, PI)
	assert_float(cos(got.yaw)).is_equal_approx(cos(1.0e6), 0.001)
	assert_float(sin(got.yaw)).is_equal_approx(sin(1.0e6), 0.001)

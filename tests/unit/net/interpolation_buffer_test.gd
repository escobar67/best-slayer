extends GdUnitTestSuite
## Plan multijoueur E13b / ADR-0015 point 5 : chez l'invité, une réplique glisse entre deux instantanés reçus (pas de
## saut 20 fois par seconde), ne part pas au-delà du dernier état connu (pas d'extrapolation) et ignore un état plus
## ancien que le dernier reçu.

const InterpolationBuffer := preload("res://src/net/interpolation_buffer.gd")

const A := Vector3(0.0, 0.0, 0.0)
const B := Vector3(3.0, 0.0, -6.0)
const STEP := 3


func _buffer() -> RefCounted:
	var buf := InterpolationBuffer.new()
	buf.push(100, A, 0.0)
	buf.push(100 + STEP, B, PI * 0.5)
	return buf


func test_sample_between_two_states_is_interpolated() -> void:
	# Arrange
	var buf := _buffer()
	# Act
	var s: Dictionary = buf.sample(100.0 + STEP * 0.5)
	# Assert
	assert_vector(s["pos"]).is_equal_approx(A.lerp(B, 0.5), Vector3.ONE * 0.0001)
	assert_float(float(s["yaw"])).is_equal_approx(PI * 0.25, 0.0001)


func test_sample_after_the_last_state_holds_it() -> void:
	# Arrange
	var buf := _buffer()
	# Act
	var s: Dictionary = buf.sample(100.0 + STEP * 4.0)
	# Assert
	assert_vector(s["pos"]).is_equal(B)


func test_sample_before_the_first_state_holds_the_first() -> void:
	var buf := _buffer()
	assert_vector(buf.sample(10.0)["pos"]).is_equal(A)


func test_an_older_state_is_ignored() -> void:
	# Arrange
	var buf := _buffer()
	# Act
	buf.push(101, Vector3(99.0, 0.0, 0.0), 0.0)
	# Assert
	assert_int(buf.latest_tick()).is_equal(100 + STEP)
	assert_vector(buf.sample(101.0)["pos"]).is_equal_approx(A.lerp(B, 1.0 / STEP), Vector3.ONE * 0.0001)


func test_only_the_last_states_are_kept() -> void:
	# Arrange
	var buf := InterpolationBuffer.new()
	# Act
	for i in InterpolationBuffer.KEEP + 3:
		buf.push(i * STEP, Vector3(float(i), 0.0, 0.0), 0.0)
	# Assert : le plus ancien gardé est tenu avant lui.
	assert_vector(buf.sample(0.0)["pos"]).is_equal(Vector3(3.0, 0.0, 0.0))
	assert_bool(InterpolationBuffer.new().sample(1.0).is_empty()).is_true()

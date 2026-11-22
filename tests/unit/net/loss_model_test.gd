extends GdUnitTestSuite
## Couvre : perte simulée du harnais réseau (plan multijoueur E19, `--net-loss`, `--net-burst`) : perte moyenne visée,
## rafales de 3 à 8 messages (Gilbert-Elliott), suite reproductible à graine fixe.

const LossModel := preload("res://src/net/loss_model.gd")


func _run(m: RefCounted, n: int) -> Array:
	var out: Array = []
	for i in n:
		out.append(bool(m.call("next_lost")))
	return out


func test_uniform_loss_averages_the_target() -> void:
	# Arrange
	var m: RefCounted = LossModel.new(0.02, false, 3, 8, 5)
	# Act
	_run(m, 50000)
	# Assert
	assert_float(float(m.get("lost")) / 50000.0).is_equal_approx(0.02, 0.003)


func test_bursts_average_the_target_and_last_three_to_eight_messages() -> void:
	# Arrange
	var m: RefCounted = LossModel.new(0.02, true, 3, 8, 5)
	# Act
	var seq := _run(m, 100000)
	# Assert : perte moyenne ≈ 2 %, chaque rafale entre 3 et 8 messages de suite
	assert_float(float(m.get("lost")) / 100000.0).is_equal_approx(0.02, 0.004)
	var runs: Array = []
	var cur := 0
	for lost: bool in seq:
		if lost:
			cur += 1
		elif cur > 0:
			runs.append(cur)
			cur = 0
	assert_int(runs.size()).is_greater(100)
	for r: int in runs:
		assert_int(r).is_between(3, 16)   # deux rafales collées restent possibles (rare)
	assert_int(runs.filter(func(r: int) -> bool: return r > 8).size()).is_less(runs.size() / 20)


func test_same_seed_gives_the_same_losses() -> void:
	# Act / Assert
	assert_array(_run(LossModel.new(0.05, true, 3, 8, 11), 2000)).is_equal(_run(LossModel.new(0.05, true, 3, 8, 11), 2000))


func test_burst_start_chance_keeps_the_mean_loss() -> void:
	# 2 % en rafales de 5,5 messages : p = 0,02 / (5,5 × 0,98 + 0,02)
	assert_float(LossModel.burst_start_chance(0.02, 3, 8)).is_equal_approx(0.02 / (5.5 * 0.98 + 0.02), 0.000001)


func test_zero_loss_never_drops() -> void:
	var m: RefCounted = LossModel.new(0.0, true, 3, 8, 1)
	assert_array(_run(m, 100)).not_contains([true])

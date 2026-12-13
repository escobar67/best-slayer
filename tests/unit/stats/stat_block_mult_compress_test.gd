extends GdUnitTestSuite
## Rendements décroissants de la couche mult (questionnaire 2026-12-13) : ×2 ×2 ×2 ne vaut plus ×8.

const StatBlock := preload("res://src/gameplay/stats/stat_block.gd")


func test_compression_formula() -> void:
	assert_float(StatBlock.mult_compressed(1.0, 4.0)).is_equal(1.0)
	assert_float(StatBlock.mult_compressed(1.5, 4.0)).is_equal(1.5)
	assert_float(StatBlock.mult_compressed(2.0, 4.0)).is_equal(2.0)
	assert_float(StatBlock.mult_compressed(8.0, 4.0)).is_equal_approx(4.4, 0.001)
	assert_float(StatBlock.mult_compressed(8.0, 0.0)).is_equal(8.0)
	assert_float(StatBlock.mult_compressed(0.5, 4.0)).is_equal(0.5)


func test_compression_is_monotonic_and_below_raw() -> void:
	var last := 1.0
	for p in [3.0, 4.0, 8.0, 27.0]:
		var v := StatBlock.mult_compressed(p, 4.0)
		assert_float(v).is_greater(last)
		assert_float(v).is_less(p)
		last = v


func test_three_doubles_stack_below_eight() -> void:
	var block := StatBlock.new({"damage_mult": {"base": 1.0, "min": 0.1, "max": 10.0, "soft_cap": 3.0, "mult_soft_cap": 4.0}})
	for i in 3:
		block.add_modifier(&"damage_mult", "mult", 2.0, "test:%d" % i)
	assert_float(block.get_stat(&"damage_mult")).is_equal_approx(4.4, 0.01)

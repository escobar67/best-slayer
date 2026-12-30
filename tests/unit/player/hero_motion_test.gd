extends GdUnitTestSuite
## Mouvement des héros (2026-12-30) : règles pures des pieds plantés, de l'enchaînement par élan et des plaques du sol.

const HeroFeet := preload("res://src/gameplay/player/hero_feet.gd")
const HeroInertia := preload("res://src/gameplay/player/hero_inertia.gd")
const HeroMotion := preload("res://src/gameplay/player/hero_motion.gd")
const HeroFootsteps := preload("res://src/gameplay/player/hero_footsteps.gd")
const FloorInlay := preload("res://src/levels/arena/floor_inlay.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_gait_covers_the_real_speed_when_not_clamped() -> void:
	var g := HeroFeet.gait(7.0, 5.6, 0.5, 0.8, 1.25)
	assert_float(g.x * g.y * 5.6).is_equal_approx(7.0, 0.001)
	assert_float(g.x).is_equal_approx(g.y, 0.001)


func test_gait_gives_the_rest_to_cadence_when_stride_is_clamped() -> void:
	var g := HeroFeet.gait(9.0, 5.0, 0.2, 0.8, 1.25)
	assert_float(g.y).is_equal(1.25)
	assert_float(g.x * g.y * 5.0).is_equal_approx(9.0, 0.001)


func test_a_sunken_foot_is_lifted_exactly_to_the_floor() -> void:
	assert_float(HeroFeet.lift_for(-0.12, 0.0, true, 0.07)).is_equal_approx(0.12, 0.0001)
	assert_float(HeroFeet.lift_for(0.3, 9.0, false, 0.07)).is_equal(0.0)


func test_a_foot_dragged_along_the_floor_is_raised_into_a_step() -> void:
	assert_float(HeroFeet.lift_for(0.0, 6.0, false, 0.07)).is_equal_approx(0.07, 0.0001)
	assert_float(HeroFeet.lift_for(0.0, 6.0, true, 0.07)).is_equal(0.0)
	assert_float(HeroFeet.lift_for(0.0, 0.5, false, 0.07)).is_equal(0.0)


func test_soft_reach_is_exact_then_never_reaches_a_straight_leg() -> void:
	assert_float(HeroFeet.soft_reach(0.9, 1.0)).is_equal(0.9)
	assert_float(HeroFeet.soft_reach(3.0, 1.0)).is_less(1.0)
	assert_float(HeroFeet.soft_reach(1.0, 1.0)).is_greater(0.96)


func test_inertia_decay_halves_smoothly() -> void:
	assert_float(HeroInertia.decay(0.0, 0.05)).is_equal(1.0)
	assert_float(HeroInertia.decay(0.5, 0.05)).is_less(0.001)


func test_strike_settling_starts_at_body_speed_and_ends_at_rest() -> void:
	assert_vector(HeroInertia.settle(0.0)).is_equal(Vector2(1.0, 0.0))
	assert_float(HeroInertia.settle(0.001).y).is_equal_approx(0.001, 0.0001)
	assert_float(HeroInertia.settle(0.8).x).is_between(0.03, 0.08)
	assert_vector(HeroInertia.settle(1.0)).is_equal(Vector2.ZERO)


## Presser le pas raccourcit la foulée : la distance couverte ne change pas, donc le pied ne glisse pas.
func test_run_cadence_trades_stride_for_steps() -> void:
	var feet: Node = auto_free(HeroFeet.new())
	var plain := HeroMotion.run_pace(feet, {"run_ground_mps": 6.8}, 5.9, 7.0)
	var stride := float(feet.get("stride"))
	var quick := HeroMotion.run_pace(feet, {"run_ground_mps": 6.8, "run_cadence": 1.25}, 5.9, 7.0)
	assert_float(quick).is_equal_approx(plain * 1.25, 0.001)
	assert_float(quick * float(feet.get("stride"))).is_equal_approx(plain * stride, 0.001)


func test_two_steps_in_a_row_never_sound_the_same() -> void:
	for i in 20:
		var a := HeroFootsteps.lilt(i % 2, i, 2.0)
		assert_float(absf(a)).is_less_equal(2.0)
		assert_float(absf(a - HeroFootsteps.lilt((i + 1) % 2, i + 1, 2.0))).is_greater(0.1)


## Le tirage GDScript doit rester la copie exacte de `cell_hash` du shader (valeurs calculées à part, entiers 32 bits).
func test_floor_inlay_hash_matches_reference_values() -> void:
	for c: Array in REFS:
		assert_float(FloorInlay.cell_hash(c[0], c[1])).is_equal_approx(c[2], 0.00001)


func test_floor_inlay_shader_uses_the_same_constants() -> void:
	var code := FileAccess.get_file_as_string("res://assets/shaders/pbr_floor.gdshader")
	for k in ["374761393u", "668265263u", "1274126177u", "0xFFFFu", "+ 4096"]:
		assert_str(code).contains(k)


func test_floor_inlay_never_in_the_fighting_square() -> void:
	var cfg: Dictionary = GameData.get_domain("arena_fonderie")["floor"]
	var found := 0
	for x in range(-24, 25):
		for z in range(-24, 25):
			if FloorInlay.is_metal(Vector2(x, z), cfg):
				found += 1
				assert_bool(maxf(absf(x), absf(z)) > float(cfg["inlay_clear_half"]) - 1.3).is_true()
	assert_int(found).is_greater(20)


const REFS := [[0, 0, 0.833127], [-6, 3, 0.297978], [5, -6, 0.061280], [9, 2, 0.086595]]

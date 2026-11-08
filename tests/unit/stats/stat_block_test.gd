# Epic Stats : StatBlock et formules (CA-02, 03, 04, 05, 06, 07, 08, 10 du GDD Stats & modificateurs)
extends GdUnitTestSuite

const StatBlock := preload("res://src/gameplay/stats/stat_block.gd")
const StatFormulas := preload("res://src/gameplay/stats/stat_formulas.gd")

const CATALOG := {
	"damage": {"base": 10.0, "min": 0.0, "max": 1000.0},
	"move_speed": {"base": 1.0, "min": 0.5, "max": 2.5},
	"dash_cd": {"base": 0.7, "kind": "cooldown"},
}


func _block() -> StatBlock:
	return StatBlock.new(CATALOG)


func test_defaults_equal_base() -> void:
	var b := _block()
	assert_float(b.get_stat("damage")).is_equal(10.0)
	assert_float(b.get_stat("dash_cd")).is_equal_approx(0.7, 0.000001)


func test_layers_combine_as_in_gdd() -> void:  # CA-02
	var b := _block()
	b.add_modifier("damage", "add", 0.15, "item:a")
	b.add_modifier("damage", "add", 0.15, "item:b")
	b.add_modifier("damage", "mult", 1.5, "unique:c")
	assert_float(b.get_stat("damage")).is_equal_approx(19.5, 0.000001)
	assert_float(StatFormulas.expected_damage(b.get_stat("damage"), 0.10, 2.0)).is_equal_approx(21.45, 0.000001)


func test_order_of_addition_never_matters() -> void:  # CA-03
	var mods := [["damage", "add", 0.15, "a"], ["damage", "add", 0.15, "b"], ["damage", "mult", 1.5, "c"],
		["damage", "flat", 2.0, "d"], ["damage", "add", -0.05, "e"]]
	var reference := _block()
	for m in mods:
		reference.add_modifier(m[0], m[1], m[2], m[3])
	for perm in _permutations(mods):
		var b := _block()
		for m in perm:
			b.add_modifier(m[0], m[1], m[2], m[3])
		assert_float(b.get_stat("damage")).is_equal(reference.get_stat("damage"))


func test_remove_source_and_expiry() -> void:  # CA-04
	var b := _block()
	b.add_modifier("damage", "add", 0.1, "item:A")
	b.add_modifier("damage", "flat", 1.0, "item:A")
	b.add_modifier("damage", "add", 0.5, "buff:B", 5)
	b.remove_source("item:A")
	assert_float(b.get_stat("damage")).is_equal_approx(15.0, 0.000001)
	for i in 4:
		b.tick()
	assert_float(b.get_stat("damage")).is_equal_approx(15.0, 0.000001)
	b.tick()
	assert_float(b.get_stat("damage")).is_equal_approx(10.0, 0.000001)


func test_no_float_drift_after_many_cycles() -> void:  # CA-05
	var b := StatBlock.new({"damage": {"base": 1.0, "min": 0.0, "max": 100.0}})
	for i in 10000:
		b.add_modifier("damage", "add", 0.1, "x")
		b.remove_source("x")
	assert_float(b.get_stat("damage")).is_equal(1.0)


func test_floor_cap_and_breakdown_flags() -> void:  # CA-06
	var b := _block()
	b.add_modifier("move_speed", "add", -1.5, "debuff")
	assert_float(b.get_stat("move_speed")).is_equal(0.5)
	assert_bool(b.get_breakdown("move_speed")["at_floor"]).is_true()
	b.remove_source("debuff")
	b.add_modifier("move_speed", "add", 3.0, "buff")
	assert_float(b.get_stat("move_speed")).is_equal(2.5)
	assert_bool(b.get_breakdown("move_speed")["at_cap"]).is_true()


func test_cooldown_floor_is_thirty_percent() -> void:  # CA-07
	var b := _block()
	b.add_modifier("dash_cd", "add", -0.2, "item:a")
	b.add_modifier("dash_cd", "add", -0.2, "item:b")
	assert_float(b.get_stat("dash_cd")).is_equal_approx(0.7 * 0.6, 0.000001)
	b.add_modifier("dash_cd", "mult", 0.7, "unique:c")
	b.add_modifier("dash_cd", "add", -0.5, "item:d")
	assert_float(b.get_stat("dash_cd")).is_equal_approx(0.21, 0.000001)


func test_armor_curve() -> void:  # CA-08
	var expected := [0.0, 0.0909, 0.3333, 0.50, 0.60]
	var armors := [0.0, 10.0, 50.0, 100.0, 150.0]
	var effective := [100.0, 110.0, 150.0, 200.0, 250.0]
	for i in 5:
		assert_float(StatFormulas.armor_reduction(armors[i])).is_equal_approx(expected[i], 0.0001)
		assert_float(StatFormulas.effective_health(100.0, armors[i])).is_equal_approx(effective[i], 0.0001)
	assert_float(StatFormulas.armor_reduction(900.0)).is_equal(0.60)


func test_max_health_change_never_kills() -> void:  # CA-10
	var up := StatFormulas.apply_max_health_change(70.0, 100.0, 120.0)
	assert_float(up["current"]).is_equal(90.0)
	var down := StatFormulas.apply_max_health_change(1.0, 100.0, 10.0)
	assert_float(down["current"]).is_equal(1.0)
	var loss := StatFormulas.apply_max_health_change(100.0, 100.0, 70.0)
	assert_float(loss["current"]).is_equal(70.0)


func test_invalid_inputs_are_refused() -> void:
	var b := _block()
	assert_bool(b.add_modifier("inconnue", "add", 1.0, "x")).is_false()
	assert_bool(b.add_modifier("damage", "bizarre", 1.0, "x")).is_false()
	assert_bool(b.add_modifier("damage", "add", 1.0, "meta:upgrade")).is_false()  # CA-12 (partie bloc)


func test_signal_emitted_only_on_real_change() -> void:
	var b := _block()
	var calls := [0]
	b.stat_changed.connect(func(_s: StringName, _o: float, _n: float) -> void: calls[0] += 1)
	b.add_modifier("damage", "add", 0.0, "noop")
	assert_int(calls[0]).is_equal(0)
	b.add_modifier("damage", "add", 0.5, "real")
	assert_int(calls[0]).is_equal(1)


func test_real_catalog_loads_in_game_data_and_builds_a_block() -> void:  # CA-01
	const GameData := preload("res://src/core/game_data.gd")
	GameData.reset()
	GameData.load_all()
	assert_int(GameData.get_state()).is_equal(GameData.State.READY)
	var catalog: Dictionary = GameData.get_domain("stats")["stats"]
	var b := StatBlock.new(catalog.duplicate(true))
	assert_float(b.get_stat("crit_damage")).is_equal(2.0)
	assert_float(b.get_stat("move_speed_mult")).is_equal(1.0)
	GameData.reset()


func _permutations(items: Array) -> Array:
	if items.size() <= 1:
		return [items.duplicate()]
	var out: Array = []
	for i in items.size():
		var rest := items.duplicate()
		var head = rest.pop_at(i)
		for p in _permutations(rest):
			out.append([head] + p)
	return out

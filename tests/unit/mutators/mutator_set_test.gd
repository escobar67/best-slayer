extends GdUnitTestSuite
## Stories mutateurs-de-partie/story-002 et 003 — GDD Mutateurs de partie R4, R5 ; CA-04.

const GameData := preload("res://src/core/game_data.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const MutatorSet := preload("res://src/gameplay/mutators/mutator_set.gd")

## Bornes de la formule des recharges (GDD Stats F2)
const COOLDOWN_FLOOR := 0.3
const COOLDOWN_CEILING := 2.0


func _data() -> Dictionary:
	return GameData.get_domain("mutators")


func _active(ids: Array) -> MutatorSet:
	return MutatorSet.new(_data(), ids)


func test_unknown_ids_are_ignored_and_order_is_kept() -> void:
	var s := _active(["sang_chaud", "inconnu", "nuit_neon", "sang_chaud"])
	assert_array(s.ids).is_equal(["sang_chaud", "nuit_neon"])


func test_modifiers_use_the_mutator_source() -> void:
	var block := StatCatalog.create_block()
	_active(["sang_chaud"]).apply_to(block, "players")
	var sources: Array = []
	for m: Dictionary in block.get_breakdown(&"damage_taken_mult")["modifiers"]:
		sources.append(m["source"])
	assert_array(sources).is_equal(["mutator:sang_chaud"])
	assert_float(block.get_stat(&"damage_taken_mult")).is_equal_approx(1.5, 0.0001)


func test_scope_players_does_not_touch_enemies() -> void:
	var block := StatCatalog.create_block()
	assert_int(_active(["sang_chaud", "gravite_lunaire"]).apply_to(block, "enemies")).is_equal(0)
	assert_float(block.get_stat(&"damage_taken_mult")).is_equal(1.0)
	assert_float(block.get_stat(&"gravity_mult")).is_equal(1.0)


func test_modifier_scope_overrides_mutator_scope() -> void:
	var hero := StatCatalog.create_block()
	var enemy := StatCatalog.create_block()
	var s := _active(["cadence_folle"])
	s.apply_to(hero, "players")
	s.apply_to(enemy, "enemies")
	assert_float(hero.get_stat(&"dash_cooldown_mult")).is_equal_approx(0.6, 0.0001)
	assert_float(hero.get_stat(&"skill_cooldown_mult")).is_equal_approx(0.6, 0.0001)
	assert_float(hero.get_stat(&"attack_cooldown_mult")).is_equal(1.0)
	assert_float(enemy.get_stat(&"attack_cooldown_mult")).is_equal_approx(0.6, 0.0001)
	assert_float(enemy.get_stat(&"dash_cooldown_mult")).is_equal(1.0)


func test_apply_twice_does_not_stack() -> void:
	var block := StatCatalog.create_block()
	var s := _active(["gravite_lunaire"])
	s.apply_to(block, "players")
	s.apply_to(block, "players")
	assert_float(block.get_stat(&"gravity_mult")).is_equal_approx(0.5, 0.0001)


func test_remove_restores_base_values() -> void:
	var block := StatCatalog.create_block()
	var s := _active(["gravite_lunaire", "sang_chaud"])
	s.apply_to(block, "players")
	s.remove_from(block)
	for stat: StringName in [&"gravity_mult", &"jump_velocity_mult", &"dash_speed_mult", &"damage_taken_mult"]:
		assert_float(block.get_stat(stat)).is_equal(1.0)


func test_lunar_gravity_makes_jumps_higher_and_dashes_longer() -> void:
	var block := StatCatalog.create_block()
	_active(["gravite_lunaire"]).apply_to(block, "players")
	assert_float(block.get_stat(&"gravity_mult")).is_less(1.0)
	assert_float(block.get_stat(&"jump_velocity_mult")).is_greater(1.0)
	assert_float(block.get_stat(&"dash_speed_mult")).is_greater(1.0)


func test_cadence_folle_respects_cooldown_floor_with_items() -> void:  # CA-04
	var block := StatCatalog.create_block()
	_active(["cadence_folle"]).apply_to(block, "players")
	# Objets de recharge par-dessus le mutateur : le plancher de la formule tient
	block.add_modifier(&"dash_cooldown_mult", "mult", 0.5, "item:test_a")
	block.add_modifier(&"dash_cooldown_mult", "add", -0.5, "item:test_b")
	assert_float(block.get_stat(&"dash_cooldown_mult")).is_equal_approx(COOLDOWN_FLOOR, 0.0001)


func test_cadence_folle_respects_cooldown_ceiling() -> void:  # CA-04
	var block := StatCatalog.create_block()
	_active(["cadence_folle"]).apply_to(block, "players")
	block.add_modifier(&"skill_cooldown_mult", "mult", 10.0, "item:test_slow")
	assert_float(block.get_stat(&"skill_cooldown_mult")).is_equal_approx(COOLDOWN_CEILING, 0.0001)


func test_hooks_are_read_from_active_mutators_only() -> void:
	var s := _active(["sang_chaud"])
	assert_float(s.hook("on_kill_heal_pct")).is_equal_approx(0.02, 0.0001)
	assert_bool(s.has_hook("boss_count")).is_false()
	assert_float(s.hook("boss_count", 1.0)).is_equal(1.0)
	assert_float(_active(["double_boss"]).hook("boss_count", 1.0)).is_equal(2.0)


func test_lines_describe_active_mutators() -> void:
	var lines := _active(["nuit_neon", "cadence_folle"]).lines()
	assert_int(lines.size()).is_equal(2)
	assert_str(lines[0]["label"]).is_equal("Nuit Néon")
	assert_str(lines[1]["desc"]).is_not_empty()


func test_snapshot_round_trip() -> void:
	var s := _active(["double_boss", "gravite_lunaire"])
	var back := MutatorSet.new(_data(), s.snapshot())
	assert_array(back.ids).is_equal(s.ids)


func test_empty_set_is_harmless() -> void:
	var s := MutatorSet.new()
	var block := StatCatalog.create_block()
	assert_int(s.apply_to(block, "players")).is_equal(0)
	assert_bool(s.is_empty()).is_true()
	assert_array(s.lines()).is_empty()


func test_kill_heal_is_a_share_of_max_health_capped_at_max() -> void:  # F3
	assert_float(MutatorSet.kill_heal(50.0, 200.0, 0.02)).is_equal_approx(54.0, 0.0001)
	assert_float(MutatorSet.kill_heal(199.0, 200.0, 0.02)).is_equal(200.0)
	assert_float(MutatorSet.kill_heal(0.0, 200.0, 0.02)).is_equal(0.0)
	assert_float(MutatorSet.kill_heal(50.0, 200.0, 0.0)).is_equal(50.0)

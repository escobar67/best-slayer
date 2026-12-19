extends GdUnitTestSuite
## F1 bis, chaîne de dégâts (questionnaire 2026-12-13 : « pas de plafond fixe, mais un calcul qui évite ×2 + ×2 + ×2 »).
## Verrouille la formule, les données de `stats.json > damage_chain` et la compression des dégâts de compétence.

const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")


func _cfg() -> Dictionary:
	return GameData.get_domain("stats").get("damage_chain", {})


func _compressed(chain: float) -> float:
	var c := _cfg()
	return chain * CombatMath.chain_factor(chain, float(c["free_until"]), float(c["soft_cap"]))


func test_formula_is_untouched_below_free() -> void:
	assert_float(CombatMath.chain_factor(1.0, 3.0, 3.0)).is_equal(1.0)
	assert_float(CombatMath.chain_factor(3.0, 3.0, 3.0)).is_equal(1.0)
	assert_float(CombatMath.chain_factor(8.0, 3.0, 0.0)).is_equal(1.0)


func test_formula_examples() -> void:
	# free 3, k 3 : ×4 → ×3,75 ; ×8 → ×4,875
	assert_float(4.0 * CombatMath.chain_factor(4.0, 3.0, 3.0)).is_equal_approx(3.75, 0.001)
	assert_float(8.0 * CombatMath.chain_factor(8.0, 3.0, 3.0)).is_equal_approx(4.875, 0.001)


func test_data_is_present_and_sane() -> void:
	var c := _cfg()
	assert_bool(c.has("free_until") and c.has("soft_cap")).is_true()
	# Un critique ×2 sur un héros à ×2 de dégâts n'est jamais rogné
	assert_float(float(c["free_until"])).is_greater_equal(4.0)


func test_three_doubles_no_longer_make_eight() -> void:
	var v := _compressed(8.0)
	assert_float(v).is_less(6.0)
	assert_float(v).is_greater(5.0)   # mais l'investissement paie encore


func test_double_damage_with_double_crit_is_untouched() -> void:
	assert_float(_compressed(4.0)).is_equal_approx(4.0, 0.0001)


func test_chain_is_monotonic_and_bounded() -> void:
	var last := 0.0
	var c := _cfg()
	var ceiling := float(c["free_until"]) + float(c["soft_cap"])
	for raw in [1.0, 2.0, 3.0, 4.0, 6.0, 8.0, 16.0, 64.0]:
		var v := _compressed(raw)
		assert_float(v).is_greater(last)
		assert_float(v).is_less_equal(raw)
		assert_float(v).is_less(ceiling)
		last = v


func test_skill_damage_mult_layer_is_compressed() -> void:
	var block := StatCatalog.create_block()
	for i in 3:
		block.add_modifier(&"skill_damage_mult", "mult", 2.0, "test:%d" % i)
	assert_float(block.get_stat(&"skill_damage_mult")).is_equal_approx(4.4, 0.01)

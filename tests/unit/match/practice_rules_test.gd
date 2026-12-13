extends GdUnitTestSuite
## Mode Entraînement (outil de test, `practice_rules.gd`) : disponible depuis l'éditeur seulement, boss invocables,
## paliers de dégâts, tricheries posées et retirées sur le bloc de stats sous la source `practice`.

const PracticeRules := preload("res://src/gameplay/match/practice_rules.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")


func test_only_available_from_the_editor() -> void:
	assert_bool(PracticeRules.available(true)).is_true()
	assert_bool(PracticeRules.available(false)).is_false()


func test_every_listed_boss_has_an_existing_scene() -> void:
	for id: String in PracticeRules.BOSS_ORDER:
		var path := PracticeRules.boss_scene(id)
		assert_str(path).override_failure_message("boss sans scène : " + id).is_not_empty()
		assert_bool(ResourceLoader.exists(path)).override_failure_message("scène absente : " + path).is_true()
	assert_str(PracticeRules.boss_scene("inconnu")).is_empty()


func test_damage_steps_cycle_back_to_one() -> void:
	assert_float(PracticeRules.next_damage_step(1.0)).is_equal(3.0)
	assert_float(PracticeRules.next_damage_step(3.0)).is_equal(10.0)
	assert_float(PracticeRules.next_damage_step(10.0)).is_equal(1.0)
	assert_float(PracticeRules.next_damage_step(7.0)).is_equal(1.0)


func test_no_cheat_means_no_modifier() -> void:
	assert_array(PracticeRules.cheat_modifiers(1.0, false)).is_empty()


func test_cheats_are_applied_then_removed_from_the_stat_block() -> void:
	var block: RefCounted = StatCatalog.create_block()
	var base_damage := float(block.call("get_stat", &"damage_mult"))
	var base_skill := float(block.call("get_stat", &"skill_cooldown_mult"))
	PracticeRules.apply(block, 3.0, true)
	assert_float(float(block.call("get_stat", &"damage_mult"))).is_equal_approx(base_damage * 3.0, 0.001)
	assert_float(float(block.call("get_stat", &"skill_damage_mult"))).is_equal_approx(3.0, 0.001)
	assert_float(float(block.call("get_stat", &"skill_cooldown_mult"))).is_less(base_skill)
	# Reposer remplace (pas de cumul), revenir à ×1 sans recharges rend les valeurs de départ
	PracticeRules.apply(block, 3.0, true)
	assert_float(float(block.call("get_stat", &"damage_mult"))).is_equal_approx(base_damage * 3.0, 0.001)
	PracticeRules.apply(block, 1.0, false)
	assert_float(float(block.call("get_stat", &"damage_mult"))).is_equal_approx(base_damage, 0.001)
	assert_float(float(block.call("get_stat", &"skill_cooldown_mult"))).is_equal_approx(base_skill, 0.001)


func test_xp_to_next_level_is_never_zero() -> void:
	assert_int(PracticeRules.xp_to_next_level(10, 30)).is_equal(20)
	assert_int(PracticeRules.xp_to_next_level(30, 30)).is_equal(1)

extends GdUnitTestSuite
## Couvre : projection contre le décor (idée retenue du 2026-12-02 « projeter un ennemi contre un mur ou un obstacle
## l'étourdit ») — règles pures d'`enemy_rules.gd` et réglages de `enemies.json > ai > wall_slam`.

const EnemyRules := preload("res://src/gameplay/enemies/enemy_rules.gd")

const CFG := {"enabled": true, "min_knockback": 9.5, "min_impact_speed": 3.0, "max_normal_y": 0.5, "stun_s": 1.0,
		"elite_stun_s": 0.5}


func _data_cfg() -> Dictionary:
	var d: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/enemies.json"))
	return d["ai"]["wall_slam"]


func test_strong_hero_push_arms_the_enemy() -> void:
	assert_bool(EnemyRules.wall_slam_arms(CFG, 14.0, true)).is_true()
	assert_bool(EnemyRules.wall_slam_arms(CFG, 9.5, true)).is_true()


func test_weak_push_enemy_push_or_disabled_rule_does_not_arm() -> void:
	assert_bool(EnemyRules.wall_slam_arms(CFG, 9.4, true)).is_false()
	assert_bool(EnemyRules.wall_slam_arms(CFG, 30.0, false)).is_false()
	var off := CFG.duplicate()
	off["enabled"] = false
	assert_bool(EnemyRules.wall_slam_arms(off, 30.0, true)).is_false()


func test_impact_speed_is_the_push_component_into_the_wall() -> void:
	# Recul vers −X contre un mur dont la face regarde +X : tout le recul rentre dans le mur
	assert_float(EnemyRules.wall_impact_speed(Vector3(-8, 0, 0), Vector3(1, 0, 0), 0.5)).is_equal_approx(8.0, 0.001)
	# En biais à 60° : seule la part perpendiculaire compte (8 × cos 60° = 4)
	var slanted := Vector3(-cos(deg_to_rad(60.0)), 0, sin(deg_to_rad(60.0))) * 8.0
	assert_float(EnemyRules.wall_impact_speed(slanted, Vector3(1, 0, 0), 0.5)).is_equal_approx(4.0, 0.001)


func test_floor_slope_or_receding_push_gives_no_impact() -> void:
	assert_float(EnemyRules.wall_impact_speed(Vector3(-8, 0, 0), Vector3(0, 1, 0), 0.5)).is_equal(0.0)
	assert_float(EnemyRules.wall_impact_speed(Vector3(-8, 0, 0), Vector3(0.6, 0.8, 0).normalized(), 0.5)).is_equal(0.0)
	assert_float(EnemyRules.wall_impact_speed(Vector3(8, 0, 0), Vector3(1, 0, 0), 0.5)).is_equal(0.0)


func test_stun_lasts_stun_s_and_half_for_an_elite() -> void:
	assert_float(EnemyRules.wall_slam_stun(CFG, 6.0, false)).is_equal(1.0)
	assert_float(EnemyRules.wall_slam_stun(CFG, 6.0, true)).is_equal(0.5)


func test_soft_impact_below_min_speed_does_not_stun() -> void:
	assert_float(EnemyRules.wall_slam_stun(CFG, 2.9, false)).is_equal(0.0)
	assert_float(EnemyRules.wall_slam_stun(CFG, 3.0, false)).is_equal(1.0)


## Les finishers étourdissent, les coups de combo jamais (recul des héros dans assets/data/heroes/*.json :
## finisher du Fantassin 14, de Sévère 10 ; combo de Brèche 7 et 9, du Fantassin 4).
func test_data_lets_finishers_arm_but_not_combo_hits() -> void:
	var cfg := _data_cfg()
	assert_bool(bool(cfg["enabled"])).is_true()
	for kb: float in [14.0, 10.0, 20.0]:
		assert_bool(EnemyRules.wall_slam_arms(cfg, kb, true)).override_failure_message("finisher %s" % kb).is_true()
	for kb: float in [4.0, 7.0, 9.0, 5.5]:
		assert_bool(EnemyRules.wall_slam_arms(cfg, kb, true)).override_failure_message("combo %s" % kb).is_false()
	assert_float(float(cfg["stun_s"])).is_equal(1.0)
	assert_float(float(cfg["elite_stun_s"])).is_less(float(cfg["stun_s"]))

extends GdUnitTestSuite
## Attaques ennemies pesantes (2026-11-26) : anticipation qui s'arme en fin de préparation, bascule à la frappe,
## déséquilibre tenu puis retour au repos ; réglages par type fusionnés aux défauts.

const M := preload("res://src/gameplay/enemies/attack_weight_model.gd")
const Phase := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const GameData := preload("res://src/core/game_data.gd")
const CFG := {"lean_back_deg": 10.0, "crouch_m": 0.1, "strike_lean_deg": 20.0, "recover_lean": 0.5, "recover_hold": 0.4}


func test_windup_coils_slowly_then_fully_at_the_end() -> void:
	var mid: Dictionary = M.pose(Phase.WINDUP, 0.5, CFG)
	var end: Dictionary = M.pose(Phase.WINDUP, 1.0, CFG)
	assert_float(float(end["lean"])).is_equal_approx(-deg_to_rad(10.0), 0.0001)
	assert_float(float(end["crouch"])).is_equal_approx(0.1, 0.0001)
	assert_float(float(mid["lean"])).is_equal_approx(-deg_to_rad(10.0) * 0.25, 0.0001)   # ease-in : 25 % à mi-course


func test_strike_leans_forward() -> void:
	assert_float(float(M.pose(Phase.ACTIVE, 0.0, CFG)["lean"])).is_equal_approx(deg_to_rad(20.0), 0.0001)


func test_recover_holds_the_imbalance_then_returns_to_rest() -> void:
	var held: Dictionary = M.pose(Phase.RECOVER, 0.3, CFG)
	assert_float(float(held["lean"])).is_equal_approx(deg_to_rad(20.0) * 0.5, 0.0001)
	assert_float(float(M.pose(Phase.RECOVER, 1.0, CFG)["lean"])).is_equal_approx(0.0, 0.0001)
	var a := float(M.pose(Phase.RECOVER, 0.6, CFG)["lean"])
	var b := float(M.pose(Phase.RECOVER, 0.8, CFG)["lean"])
	assert_float(b).is_less(a)


func test_idle_phases_add_no_pose() -> void:
	for ph: int in [Phase.MOVE, Phase.SPAWN, Phase.STUNNED]:
		assert_float(float(M.pose(ph, 0.5, CFG)["lean"])).is_equal(0.0)


func test_type_overrides_defaults_and_disabled_block_is_empty() -> void:
	var w := {"defaults": {"crouch_m": 0.08, "hit_hold_s": 0.07}, "types": {"tank": {"crouch_m": 0.15}}}
	var c: Dictionary = M.config_for(w, "tank")
	assert_float(float(c["crouch_m"])).is_equal(0.15)
	assert_float(float(c["hit_hold_s"])).is_equal(0.07)
	assert_dict(M.config_for({"enabled": false, "defaults": {"crouch_m": 1.0}}, "tank")).is_empty()
	assert_dict(M.config_for({}, "tank")).is_empty()


func test_shipped_data_gives_every_enemy_a_short_hit_hold_and_slower_recovery() -> void:
	var w: Dictionary = GameData.get_domain("feedback").get("enemy_weight", {})
	for id: String in ["faucheur", "tireur", "tank", "petard", "fissureur"]:
		var c: Dictionary = M.config_for(w, id)
		assert_float(float(c.get("hit_hold_s", 0.0))).is_between(0.03, 0.12)   # sous le plafond de 120 ms
		assert_float(M.recover_rate(c)).is_less_equal(1.0)

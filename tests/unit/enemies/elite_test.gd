extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-10 (R8, F3) — Élites et affixe unique. Story ia-005.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const EliteRules := preload("res://src/gameplay/enemies/elite_rules.gd")

var _cfg := {}


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(21)
	_cfg = GameData.load_json("res://assets/data/enemies.json")


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _spawn_elite(affix: String) -> Node3D:
	var e: Node3D = auto_free((load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate())
	e.set("is_elite", true)
	e.set("affix", affix)
	e.set("health_multiplier", 1.0)  # vague 1
	add_child(e)
	return e


func _affix_labels(e: Node) -> Array:
	return e.get_children().filter(func(c: Node) -> bool: return c is Label3D)


func test_rule_gives_150_hp_22_5_damage_xp_times_8_for_wave_1_rouillard() -> void:
	var t: Dictionary = _cfg["types"]["rouillard"]
	var s := EliteRules.elite_stats(t, _cfg["elite"], 1.0)
	assert_float(float(s["health"])).is_equal_approx(150.0, 0.001)
	assert_float(float(s["damage"])).is_equal_approx(22.5, 0.001)
	assert_int(int(s["xp"])).is_equal(int(t["xp"]) * 8)
	assert_float(float(s["knockback_resist"])).is_equal_approx(0.7, 0.001)
	assert_float(float(s["scale"])).is_equal_approx(1.6, 0.001)


func test_spawned_elite_rouillard_matches_ca10() -> void:
	var e := _spawn_elite("blinde")
	var t: Dictionary = _cfg["types"]["rouillard"]
	assert_float(float(e.get("max_health"))).is_equal_approx(150.0, 0.001)
	assert_float(float(e.get("health"))).is_equal_approx(150.0, 0.001)
	assert_float(float(e.get("damage"))).is_equal_approx(22.5, 0.001)
	assert_int(int(e.get("xp_value"))).is_equal(int(t["xp"]) * 8)
	assert_float(float(e.get("_visual_scale"))).is_equal_approx(1.6, 0.001)
	assert_float(float(e.get("knockback_resist"))).is_equal_approx(0.7, 0.001)
	assert_int(_affix_labels(e).size()).is_equal(1)
	assert_str((_affix_labels(e)[0] as Label3D).text).is_equal("BLINDÉ")


func test_elite_without_affix_from_waves_gets_exactly_one() -> void:
	var e := _spawn_elite("")
	var affixes: Dictionary = _cfg["elite"]["affixes"]
	assert_bool(affixes.has(str(e.get("affix")))).is_true()
	assert_int(_affix_labels(e).size()).is_equal(1)


func test_normal_enemy_never_has_affix() -> void:
	assert_str(EliteRules.ensure_affix(false, "rapide", _cfg["elite"]["affixes"], GameRng.new(1))).is_equal("")


func test_fallback_affix_is_deterministic_for_same_seed() -> void:
	var affixes: Dictionary = _cfg["elite"]["affixes"]
	var a := EliteRules.ensure_affix(true, "", affixes, GameRng.new(77))
	var b := EliteRules.ensure_affix(true, "", affixes, GameRng.new(77))
	assert_str(a).is_equal(b)


func test_rouillard_elite_mods_come_from_data() -> void:
	var e := _spawn_elite("blinde")
	var mods: Dictionary = _cfg["types"]["rouillard"]["elite_mods"]
	var base: Dictionary = _cfg["types"]["rouillard"]
	assert_float(float(e.get("windup_base"))).is_equal_approx(float(base["windup"]) * float(mods["windup_mult"]), 0.0001)
	assert_float(float(e.get("hit_radius"))).is_equal_approx(float(base["hit_radius"]) * float(mods["hit_radius_mult"]), 0.0001)


func test_rapide_and_blinde_apply_their_effects() -> void:
	var r := _spawn_elite("rapide")
	var mods: Dictionary = _cfg["types"]["rouillard"]["elite_mods"]
	var expected_speed := float(_cfg["types"]["rouillard"]["speed"]) * 1.35 * float(mods["speed_mult"])
	assert_float(float(r.get("move_speed"))).is_equal_approx(expected_speed, 0.0001)
	assert_float(float(r.get("_prep_mult"))).is_equal_approx(0.85, 0.0001)
	var b := _spawn_elite("blinde")
	assert_float(float(b.get("armor"))).is_equal_approx(50.0, 0.0001)

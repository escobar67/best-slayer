extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-01 (R2, F2) — durée des préparations. Story ia-002.

const Telegraph := preload("res://src/gameplay/enemies/telegraph.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const SAMPLES := 1000
const HALF_TICK := 0.5 / 60.0


func _cfg() -> Dictionary:
	return GameData.load_json("res://assets/data/enemies.json")


## Base de préparation de chaque type, Élite comprise (préparation ×1,4 du Rouillard Élite).
func _bases(cfg: Dictionary) -> Array:
	var types: Dictionary = cfg["types"]
	var out: Array = []
	for id: String in types:
		var t: Dictionary = types[id]
		var base := float(t.get("windup", t.get("fuse", 0.0)))
		out.append(base)
		var mods: Dictionary = t.get("elite_mods", {})
		out.append(base * float(mods.get("windup_mult", 1.0)))
	return out


func test_thousand_preps_never_below_24_ticks_and_within_jitter() -> void:
	var cfg := _cfg()
	var jitter := float(cfg["prep_jitter"])
	var min_t := float(cfg["min_telegraph"])
	var rapide := float(cfg["elite"]["affixes"]["rapide"]["prep_mult"])
	var rng := GameRng.new(1234)
	var below := 0
	var outside := 0
	for base: float in _bases(cfg):
		for affix_mult: float in [1.0, rapide]:
			var b := base * affix_mult
			for i in SAMPLES:
				var u := rng.range_f(-jitter, jitter)
				var p := Telegraph.prep_duration(base, affix_mult, u, min_t)
				if roundi(p * 60.0) < 24:
					below += 1
				var lo := maxf(b * (1.0 - jitter), min_t) - HALF_TICK
				var hi := maxf(b * (1.0 + jitter), min_t) + HALF_TICK
				if p < lo or p > hi:
					outside += 1
	assert_int(below).is_equal(0)
	assert_int(outside).is_equal(0)


func test_floor_applies_even_with_rapide_and_minus_jitter() -> void:
	# 0,4 × 0,85 × 0,85 = 0,289 s → relevé à 0,4 s (24 ticks)
	assert_float(Telegraph.prep_duration(0.4, 0.85, -0.15, 0.4)).is_equal_approx(0.4, 0.0001)


func test_rounded_to_tick() -> void:
	var p := Telegraph.prep_duration(0.55, 1.0, 0.013, 0.4)
	assert_float(p * 60.0).is_equal_approx(float(roundi(p * 60.0)), 0.0001)


func test_gdd_example_elite_rapide_rouillard_in_range() -> void:
	# GDD F2 : 0,55 × 1,4 × 0,85 = 0,65 s → entre 0,56 et 0,75 s
	var lo := Telegraph.prep_duration(0.55 * 1.4, 0.85, -0.15, 0.4)
	var hi := Telegraph.prep_duration(0.55 * 1.4, 0.85, 0.15, 0.4)
	assert_float(lo).is_between(0.55, 0.57)
	assert_float(hi).is_between(0.74, 0.76)

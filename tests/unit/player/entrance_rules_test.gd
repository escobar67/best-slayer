extends GdUnitTestSuite
## Courbes d'arrivée, de mort, de réapparition et de relève (cadrage 2026-11-25) — fonctions pures de entrance_rules.gd.

const Rules := preload("res://src/gameplay/player/entrance_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const HEROES := ["fantassin", "severe", "breche", "demain_9"]


func _entrance(hero: String) -> Dictionary:
	var f := FileAccess.open("res://assets/data/heroes/%s.json" % hero, FileAccess.READ)
	return (JSON.parse_string(f.get_as_text()) as Dictionary)["entrance"]


func test_every_hero_has_all_four_phases_and_lock_shorter_than_prep() -> void:
	var prep := float(GameData.get_domain("arena_waves").get("prep_time", 5.0))
	for h: String in HEROES:
		var e := _entrance(h)
		for phase: String in Rules.PHASES:
			assert_bool((e.get(phase, {}) as Dictionary).has("duration")).is_true()
		var arrival: Dictionary = e["arrival"]
		assert_float(float(arrival["lock_s"])).is_less(prep)
		assert_float(float(arrival["lock_s"])).is_less_equal(float(arrival["duration"]))


func test_arrival_ends_at_rest_for_every_style() -> void:
	for h: String in HEROES:
		var e := _entrance(h)
		var s := Rules.sample("arrival", str(e["style"]), 1.0, e["arrival"])
		assert_float(float(s["up"])).is_equal_approx(0.0, 0.001)
		assert_float(float(s["back"])).is_equal_approx(0.0, 0.001)
		assert_vector((s["scale"] as Vector3)).is_equal_approx(Vector3.ONE, Vector3(0.01, 0.01, 0.01))
		assert_bool(bool(s["visible"])).is_true()


func test_arrival_starts_displaced() -> void:
	var f := _entrance("fantassin")
	assert_float(float(Rules.sample("arrival", "plant", 0.0, f["arrival"])["up"])).is_greater(5.0)
	var s := _entrance("severe")
	assert_float(float(Rules.sample("arrival", "float", 0.0, s["arrival"])["up"])).is_greater(3.0)
	var b := _entrance("breche")
	assert_float((Rules.sample("arrival", "rift", 0.0, b["arrival"])["scale"] as Vector3).x).is_less(0.2)
	var d := _entrance("demain_9")
	assert_float(float(Rules.sample("arrival", "trail", 0.0, d["arrival"])["back"])).is_greater(3.0)


func test_death_ends_lying_and_revive_ends_standing() -> void:
	for h: String in HEROES:
		var e := _entrance(h)
		var dead := Rules.sample("death", str(e["style"]), 1.0, e["death"])
		assert_vector((dead["scale"] as Vector3)).is_equal_approx(Rules.LYING_SCALE, Vector3(0.01, 0.01, 0.01))
		var up := Rules.sample("revive", str(e["style"]), 1.0, e["revive"])
		assert_vector((up["scale"] as Vector3)).is_equal_approx(Vector3.ONE, Vector3(0.01, 0.01, 0.01))
		assert_float(float(up["up"])).is_equal_approx(0.0, 0.001)


func test_respawn_is_lower_than_arrival() -> void:
	var e := _entrance("fantassin")
	var a := float(Rules.sample("arrival", "plant", 0.1, e["arrival"])["up"])
	var r := float(Rules.sample("respawn", "plant", 0.1, e["respawn"])["up"])
	assert_float(r).is_less(a)


func test_sample_is_deterministic() -> void:
	var e := _entrance("severe")
	assert_dict(Rules.sample("death", "float", 0.37, e["death"])).is_equal(Rules.sample("death", "float", 0.37, e["death"]))

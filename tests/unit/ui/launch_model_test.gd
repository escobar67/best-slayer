extends GdUnitTestSuite

const L := preload("res://src/core/launch_model.gd")


func test_parse_seed_cases() -> void:
	assert_int(L.parse_seed("")["seed"]).is_equal(0)
	assert_bool(L.parse_seed("")["ok"]).is_true()
	var free := L.parse_seed("ferraille")
	assert_bool(free["ok"]).is_true()
	assert_int(free["seed"]).is_equal(L.parse_seed("ferraille")["seed"])  # même texte, même partie
	assert_bool(L.parse_seed("BS-XXXX")["ok"]).is_false()
	assert_bool(L.parse_seed("BS XXXX")["ok"]).is_false()
	var word := L.parse_seed("BSoleil")
	assert_bool(word["ok"]).is_true()
	assert_int(word["seed"]).is_equal("BSoleil".hash())
	var code := L.seed_code_of({"seed": 4242})
	assert_int(L.parse_seed(code)["seed"]).is_equal(4242)
	var compact := code.replace("-", "")
	assert_int(L.parse_seed(compact)["seed"]).is_equal(4242)
	var wrong_control := compact.substr(0, 15) + ("0" if compact.substr(15, 1) != "0" else "1")
	assert_bool(L.parse_seed(wrong_control)["ok"]).is_false()
	assert_bool(L.parse_seed(compact.substr(0, 10) + "!" + compact.substr(11))["ok"]).is_false()
	assert_bool(L.parse_seed(wrong_control.substr(0, 8) + " " + wrong_control.substr(8))["ok"]).is_false()


func test_records_lines() -> void:
	assert_int(L.records_lines({}).size()).is_equal(2)
	var lines := L.records_lines({"played": 4, "won": 1, "kills": 300, "best_time": 125.0, "best_level": 9})
	assert_str(lines[1]).contains("25 %")
	assert_str(lines[3]).contains("2:05")


func test_hero_lines() -> void:
	var hero = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/fantassin.json"))
	var lines := L.hero_lines(hero)
	assert_int(lines.size()).is_equal(5)
	var combo := "/".join(PackedStringArray((hero["attack"]["combo_damage"] as Array).map(func(d) -> String: return str(int(d)))))
	assert_str(lines[2]).contains(combo)


func test_rolling_dps() -> void:
	var ev := [[0.0, 100.0], [4.0, 50.0], [9.0, 25.0]]
	assert_float(L.rolling_dps(ev, 10.0, 5.0)).is_equal_approx(5.0, 0.001)  # seul le coup à t=9


# --- Menus & hub (stories menus-001 à 004) ---------------------------------------------------

func test_history_lines_show_result_and_canonical_seed_code() -> void:
	var lines := L.history_lines([{"date": "2026-11-10T22:00:00", "hero": "fantassin", "result": "won",
		"duration": 1450.0, "level": 18, "seed": 12345}])
	assert_int(lines.size()).is_equal(1)
	assert_str(lines[0]).contains("Victoire")
	assert_str(lines[0]).contains("24:10")
	assert_str(lines[0]).contains("niv. 18")
	assert_str(lines[0]).contains(L.seed_code_of({"seed": 12345}))
	assert_str(L.seed_code_of({"seed": 12345})).starts_with("BS")


func test_history_lines_ignore_garbage_entries() -> void:
	assert_int(L.history_lines([1, "x", {"result": "abandoned"}]).size()).is_equal(1)


func test_resume_label_has_hero_wave_and_time() -> void:   # CA-02
	assert_str(L.resume_label({"hero": "fantassin", "wave": 7, "elapsed": 754.0})).contains("Fantassin · vague 7 · 12:34")


func test_locked_hero_cannot_be_picked() -> void:   # CA-04
	var heroes := {"fantassin": {"name": "Fantassin"}, "lame": {"name": "Lame", "unlock_condition": "Gagner une partie"}}
	var entries := L.locker_entries(heroes, func(id: String) -> bool: return id == "fantassin")
	assert_bool(entries[1]["unlocked"]).is_false()
	assert_str(entries[1]["condition"]).is_equal("Gagner une partie")
	assert_str(L.pick_hero(entries, "lame", "fantassin")).is_equal("fantassin")
	assert_str(L.pick_hero(entries, "fantassin", "x")).is_equal("fantassin")


func test_suspend_hint_uses_gdd_text() -> void:   # CA-06
	assert_str(L.suspend_hint(false)).contains("Disponible à la fin de la vague")
	assert_str(L.suspend_hint(true)).is_equal("Suspendre et quitter")


func test_hero_records_lines_sorted_with_win_rate() -> void:   # menus-002 : stats par héros
	var lines := L.hero_records_lines({
		"lame": {"played": 4, "won": 1, "best_time": 0.0, "best_level": 7},
		"fantassin": {"played": 10, "won": 5, "best_time": 610.0, "best_level": 18},
		"severe": {"played": 0}}, {"fantassin": "Le Fantassin"})
	assert_int(lines.size()).is_equal(2)
	assert_str(lines[0]).starts_with("Le Fantassin : 10 parties")
	assert_str(lines[0]).contains("5 victoires (50 %)")
	assert_str(lines[0]).contains("10:10")
	assert_str(lines[1]).contains("Lame : 4 parties  ·  1 victoire (25 %)")


func test_records_lines_include_abandons_and_damage() -> void:
	var lines := L.records_lines({"played": 4, "won": 1, "lost": 3, "abandoned": 1, "kills": 10,
		"damage_dealt": 999, "time_played": 125.0, "best_time": 60.0, "best_level": 5})
	assert_str(" ".join(lines)).contains("Abandons : 1")
	assert_str(" ".join(lines)).contains("Dégâts infligés : 999")

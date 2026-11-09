extends GdUnitTestSuite

const L := preload("res://src/core/launch_model.gd")


func test_parse_seed_cases() -> void:
	assert_int(L.parse_seed("")["seed"]).is_equal(0)
	assert_bool(L.parse_seed("")["ok"]).is_true()
	var free := L.parse_seed("ferraille")
	assert_bool(free["ok"]).is_true()
	assert_int(free["seed"]).is_equal(L.parse_seed("ferraille")["seed"])  # même texte, même partie
	assert_bool(L.parse_seed("BS-XXXX")["ok"]).is_false()


func test_records_lines() -> void:
	assert_int(L.records_lines({}).size()).is_equal(2)
	var lines := L.records_lines({"played": 4, "won": 1, "kills": 300, "best_time": 125.0, "best_level": 9})
	assert_str(lines[1]).contains("25 %")
	assert_str(lines[3]).contains("2:05")


func test_hero_lines() -> void:
	var hero = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/fantassin.json"))
	var lines := L.hero_lines(hero)
	assert_int(lines.size()).is_equal(5)
	assert_str(lines[2]).contains("10/10/34")


func test_rolling_dps() -> void:
	var ev := [[0.0, 100.0], [4.0, 50.0], [9.0, 25.0]]
	assert_float(L.rolling_dps(ev, 10.0, 5.0)).is_equal_approx(5.0, 0.001)  # seul le coup à t=9

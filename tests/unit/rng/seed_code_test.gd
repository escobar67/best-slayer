# Story 2-3 : code de seed partageable (CA-08, CA-09 du GDD Hasard à graine)
extends GdUnitTestSuite

const SeedCode := preload("res://src/core/seed_code.gd")
const GOLDEN := "res://tests/unit/rng/fixtures/seed_codes.json"


func test_codes_match_python_reference() -> void:
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(GOLDEN))
	for c: Dictionary in data["cases"]:
		var master := (int(c["master_hi"]) << 32) | int(c["master_lo"])
		assert_str(SeedCode.encode(master)).is_equal(c["code"])


func test_round_trip_on_fixed_seeds() -> void:  # CA-08
	var x := 1
	var masters: Array[int] = [0, 1, 1 << 63, -1]
	for i in 1000:
		x = x * 6364136223846793005 + 1442695040888963407
		masters.append(x)
	for m in masters:
		var code := SeedCode.encode(m)
		assert_bool(_matches_format(code)).is_true()
		var parsed := SeedCode.parse(code)
		assert_bool(parsed["ok"]).is_true()
		assert_int(parsed["master"]).is_equal(m)


func test_parse_is_tolerant() -> void:
	var code := SeedCode.encode(123456789)
	var messy := code.to_lower().replace("-", " ")
	assert_int(SeedCode.parse(messy)["master"]).is_equal(123456789)


func test_single_character_typos_are_mostly_rejected() -> void:  # CA-09
	var x := 7
	var total := 0
	var rejected := 0
	for i in 100:
		x = x * 6364136223846793005 + 1442695040888963407
		var chars := SeedCode.encode(x).replace("BS-", "").replace("-", "")
		for pos in 13:
			for ci in 32:
				var ch: String = SeedCode.ALPHABET[ci]
				if ch == chars[pos]:
					continue
				var mutated := chars.substr(0, pos) + ch + chars.substr(pos + 1)
				total += 1
				if not SeedCode.parse("BS" + mutated)["ok"]:
					rejected += 1
	assert_float(float(rejected) / total).is_greater_equal(0.95)


func test_control_character_change_is_always_rejected() -> void:  # CA-09
	var chars := SeedCode.encode(424242).replace("BS-", "").replace("-", "")
	for ci in 32:
		var ch: String = SeedCode.ALPHABET[ci]
		if ch == chars[13]:
			continue
		var mutated := chars.substr(0, 13) + ch
		assert_bool(SeedCode.parse("BS" + mutated)["ok"]).is_false()


func test_invalid_codes_return_the_standard_message() -> void:
	for bad in ["", "BS-123", "XX-00000-00000-0000", "BS-UUUUU-00000-0000"]:
		var r := SeedCode.parse(bad)
		assert_bool(r["ok"]).is_false()
		assert_str(r["error"]).is_equal("Code de seed invalide")


func _matches_format(code: String) -> bool:
	var re := RegEx.create_from_string("^BS-[0-9A-HJKMNP-TV-Z]{5}-[0-9A-HJKMNP-TV-Z]{5}-[0-9A-HJKMNP-TV-Z]{4}$")
	return re.search(code) != null

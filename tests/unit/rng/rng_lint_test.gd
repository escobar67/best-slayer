# Story 2-4 : lint RNG (CA-07 du GDD Hasard à graine)
# Échoue si du hasard global apparaît dans src/ au-delà des violations historiques de rng_lint_baseline.json.
extends GdUnitTestSuite

const SAMPLE := "res://tests/unit/rng/fixtures/lint_violation_sample.gd.txt"
const BASELINE := "res://tests/unit/rng/fixtures/rng_lint_baseline.json"
const ALLOWED := ["res://src/core/rng.gd", "res://src/core/game_rng.gd"]


func test_trap_file_is_detected() -> void:
	assert_int(_count(FileAccess.get_file_as_string(SAMPLE))).is_equal(8)


func test_no_new_global_randomness_in_src() -> void:
	var baseline: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(BASELINE))["files"]
	var offenders: Array[String] = []
	for path in _gd_files("res://src"):
		if ALLOWED.has(path):
			continue
		var n := _count(FileAccess.get_file_as_string(path))
		if n > int(baseline.get(path, 0)):
			offenders.append("%s : %d (autorisé %d)" % [path, n, int(baseline.get(path, 0))])
	assert_array(offenders).is_empty()


func _count(text: String) -> int:
	var re := RegEx.create_from_string("\\b(randf|randi|randf_range|randi_range|randomize|shuffle|pick_random)\\s*\\(|RandomNumberGenerator\\.new")
	var n := 0
	for line in text.split("\n"):
		if line.strip_edges().begins_with("#"):
			continue
		n += re.search_all(line).size()
	return n


func _gd_files(dir: String) -> Array[String]:
	var out: Array[String] = []
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			out.append(dir + "/" + f)
	for d in DirAccess.get_directories_at(dir):
		out.append_array(_gd_files(dir + "/" + d))
	return out

extends GdUnitTestSuite
## Couvre : ADR-0004 (règles « must never ») — aucun dégât hors de Combat.apply, aucune détection de coup à la distance.

func _gd_files(dir: String, out: Array) -> void:
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			out.append(dir.path_join(f))
	for d in DirAccess.get_directories_at(dir):
		_gd_files(dir.path_join(d), out)


func test_no_legacy_take_hit_anywhere_in_src() -> void:
	var files: Array = []
	_gd_files("res://src", files)
	assert_int(files.size()).is_greater(20)
	for path: String in files:
		var text := FileAccess.get_file_as_string(path)
		for line in text.split("\n"):
			if line.strip_edges().begins_with("##") or line.strip_edges().begins_with("#"):
				continue
			assert_bool(line.contains("take_hit")).override_failure_message("%s : %s" % [path, line.strip_edges()]).is_false()


func test_no_hand_made_arc_detection_in_attackers() -> void:
	var files: Array = []
	_gd_files("res://src/gameplay", files)
	for path: String in files:
		var text := FileAccess.get_file_as_string(path)
		for key: String in ["angle_to(to_orb", "rad_to_deg(fwd.angle_to(to", "rad_to_deg(_attack_dir.angle_to"]:
			assert_bool(text.contains(key)).override_failure_message("%s contient « %s »" % [path, key]).is_false()

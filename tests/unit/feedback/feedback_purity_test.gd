# Stories feedback-001 / sons-001 : le feedback et l'audio sont de la présentation pure (GDD Feedback R1, CA-01 ;
# ADR-0005, ADR-0013). Lint : aucun fichier de présentation ne modifie Engine.time_scale, n'applique de dégâts ni
# ne tire dans un flux de hasard de gameplay.
extends GdUnitTestSuite

const PRESENTATION := [
	"res://src/core/feedback_service.gd",
	"res://src/core/fx.gd",
	"res://src/core/audio_service.gd",
	"res://src/core/music_service.gd",
	"res://src/core/music_model.gd",
]
const DIRS := ["res://src/core/feedback", "res://src/core/audio"]


func _files() -> Array[String]:
	var out: Array[String] = []
	for f in PRESENTATION:
		out.append(f)
	for d in DIRS:
		if DirAccess.dir_exists_absolute(d):
			for f in DirAccess.get_files_at(d):
				if f.ends_with(".gd"):
					out.append(d + "/" + f)
	return out


func _code_lines(path: String) -> Array[String]:
	var out: Array[String] = []
	for line in FileAccess.get_file_as_string(path).split("\n"):
		var s := line.strip_edges()
		if s.begins_with("#"):
			continue
		var cut := s.find("##")
		out.append(s if cut < 0 else s.substr(0, cut))
	return out


func test_presentation_never_writes_time_scale() -> void:
	var offenders: Array[String] = []
	var re := RegEx.create_from_string("time_scale\\s*=")
	for path in _files():
		for line in _code_lines(path):
			if re.search(line) != null:
				offenders.append(path + " : " + line)
	assert_array(offenders).is_empty()


func test_presentation_never_touches_gameplay_rng_or_damage() -> void:
	var offenders: Array[String] = []
	var re := RegEx.create_from_string("Rng\\.stream\\(|Combat\\.(hit|apply)\\(|\\.on_damage\\(|take_damage\\(")
	for path in _files():
		for line in _code_lines(path):
			if re.search(line) != null:
				offenders.append(path + " : " + line)
	assert_array(offenders).is_empty()


func test_every_presentation_file_exists() -> void:
	for path in PRESENTATION:
		assert_bool(FileAccess.file_exists(path)).is_true()

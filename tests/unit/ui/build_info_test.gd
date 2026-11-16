extends GdUnitTestSuite
## Build alpha testeurs (2026-11-16) : version affichée au menu titre et lien « Signaler un bug »
## (`src/core/build_info.gd`, `assets/data/alpha.json`). GDD : design/gdd/menus-et-hub.md.

const BuildInfo := preload("res://src/core/build_info.gd")


func _info(url: String, param := "version") -> Dictionary:
	return {"version": "0.1.0", "build": 3, "bug_report_url": url, "bug_report_version_param": param}


func test_version_id_combines_version_build_and_data_version() -> void:
	# Arrange
	var info := _info("")
	# Act
	var id := BuildInfo.version_id(info, 19)
	# Assert
	assert_str(id).is_equal("0.1.0-b3-d19")


func test_label_shows_version_build_and_data_version() -> void:
	assert_str(BuildInfo.label(_info(""), 19)).is_equal("Alpha 0.1.0 · build 3 · données v19")


func test_label_with_missing_file_still_shows_data_version() -> void:
	assert_str(BuildInfo.label({}, 19)).is_equal("Alpha ? · build 0 · données v19")


func test_bug_url_is_empty_when_no_url_is_configured() -> void:
	assert_str(BuildInfo.bug_url(_info(""), 19)).is_empty()
	assert_str(BuildInfo.bug_url(_info("   "), 19)).is_empty()
	assert_str(BuildInfo.bug_url({}, 19)).is_empty()


func test_bug_url_appends_version_as_first_parameter() -> void:
	var url := BuildInfo.bug_url(_info("https://forms.example/f"), 19)
	assert_str(url).is_equal("https://forms.example/f?version=0.1.0-b3-d19")


func test_bug_url_appends_version_to_existing_query_with_custom_param() -> void:
	var url := BuildInfo.bug_url(_info("https://forms.example/f?usp=pp_url", "entry.123"), 19)
	assert_str(url).is_equal("https://forms.example/f?usp=pp_url&entry.123=0.1.0-b3-d19")


func test_real_alpha_file_has_version_and_build() -> void:
	var info := BuildInfo.load_info()
	assert_bool(info.has("version")).is_true()
	assert_int(int(info.get("build", 0))).is_greater(0)
	assert_bool(info.has("bug_report_url")).is_true()


func test_missing_file_loads_as_empty() -> void:
	assert_dict(BuildInfo.load_info("res://nope/alpha.json")).is_empty()

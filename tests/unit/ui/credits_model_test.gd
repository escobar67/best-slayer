extends GdUnitTestSuite
## Couvre : écran de crédits (mission « Écran de crédits : polices, sons et modèles sous licence », 2026-12-02) —
## validation des données, mise en forme des lignes, et présence des mentions exigées par les licences des
## ressources réellement dans le jeu (CC BY 4.0, SIL OFL 1.1, MIT, FreeType).

const Model := preload("res://src/ui/credits_model.gd")


func _fixture() -> Dictionary:
	return {"sections": [
		{"id": "sons", "title": "Sons", "entries": [
			{"name": "Pack", "author": "Auteur", "license": "CC BY 4.0", "notice": "Pack by Auteur", "url": "exemple.org", "required": true},
			{"name": "Banque", "license": "CC0 1.0"},
		]},
	]}


func test_validate_accepts_complete_data() -> void:
	assert_array(Model.validate(_fixture())).is_empty()


func test_validate_flags_required_entry_without_notice() -> void:
	var data := _fixture()
	(data["sections"][0]["entries"][0] as Dictionary).erase("notice")
	assert_array(Model.validate(data)).contains(["missing_notice:Pack"])


func test_validate_flags_empty_sections_and_nameless_entries() -> void:
	assert_array(Model.validate({})).contains(["no_sections"])
	var data := {"sections": [{"id": "x", "title": "", "entries": [{"author": "A"}]}]}
	assert_array(Model.validate(data)).contains(["no_title:x", "no_name:x"])


func test_entry_lines_join_author_license_and_url() -> void:
	var lines := Model.entry_lines(_fixture()["sections"][0]["entries"][0], "Licence : %s")
	assert_str(str(lines["title"])).is_equal("Pack — Auteur")
	assert_str(str(lines["license"])).is_equal("Licence : CC BY 4.0  ·  exemple.org")
	assert_str(str(lines["notice"])).is_equal("Pack by Auteur")


func test_entry_lines_without_author_or_url_stay_short() -> void:
	var lines := Model.entry_lines({"name": "Banque", "license": "CC0 1.0"}, "Licence : %s")
	assert_str(str(lines["title"])).is_equal("Banque")
	assert_str(str(lines["license"])).is_equal("Licence : CC0 1.0")
	assert_str(str(lines["role"])).is_empty()


func test_required_notices_lists_only_required_entries() -> void:
	assert_array(Model.required_notices(_fixture())).is_equal(PackedStringArray(["Pack by Auteur"]))


func test_engine_components_merge_parts_without_duplicates() -> void:
	var info := [{"name": "Lib", "parts": [
		{"files": ["a"], "copyright": ["2020, X"], "license": "MIT"},
		{"files": ["b"], "copyright": ["2020, X", "2021, Y"], "license": "Zlib"},
		{"files": ["c"], "copyright": ["2021, Y"], "license": "MIT"},
	]}]
	var out := Model.engine_components(info)
	assert_int(out.size()).is_equal(1)
	assert_str(str(out[0]["copyright"])).is_equal("© 2020, X\n© 2021, Y")
	assert_str(str(out[0]["licenses"])).is_equal("MIT, Zlib")


func test_engine_license_texts_are_sorted_by_id() -> void:
	var out := Model.engine_license_texts({"Zlib": " z ", "Apache-2.0": "a"})
	assert_str(str(out[0]["id"])).is_equal("Apache-2.0")
	assert_str(str(out[1]["text"])).is_equal("z")


## Garde-fou sur les vraies données : le fichier est valide et chaque mention exigée par une licence d'une
## ressource du jeu y figure (assets/audio/CREDITS.md, assets/ui/fonts/CREDITS.md, licence MIT de Godot).
func test_shipped_credits_are_valid_and_carry_mandatory_notices() -> void:
	var data := Model.load_data()
	assert_array(Model.validate(data)).is_empty()
	var notices := "\n".join(Model.required_notices(data))
	for needle: String in ["\"Oculus Audio Pack 01\" by Oculus VR, LLC, licensed under CC BY 4.0", "creativecommons.org/licenses/by/4.0", "qubodup", "freesound.org/s/442827",
			"Marcellus SC © 2012 Brian J. Bonislawsky", "Barlow Semi Condensed © 2017 The Barlow Project Authors", "Inter © 2020 The Inter Project Authors", "Godot Engine", "MIT",
			"The FreeType Project"]:
		assert_str(notices).override_failure_message("Mention absente des crédits : " + needle).contains(needle)


func test_long_author_list_moves_to_its_own_line() -> void:
	var many := "Auteur Un, Auteur Deux, Auteur Trois, Auteur Quatre, Auteur Cinq"
	var lines := Model.entry_lines({"name": "Banque", "author": many}, "%s")
	assert_str(str(lines["title"])).is_equal("Banque")
	assert_str(str(lines["authors"])).is_equal(many)



## Les textes complets des licences OFL sont livrés : présents dans le dépôt et inclus par les préréglages d'export
## (sinon le jeu exporté n'aurait que la mention, ce que l'OFL §2 interdit).
func test_font_license_texts_exist_and_are_exported() -> void:
	var data := Model.load_data()
	assert_array(Array(Model.missing_license_files(data))).is_empty()
	assert_int(Model.license_files(data).size()).is_equal(3)   # Marcellus SC, Barlow, Inter (secours des symboles)
	var presets := FileAccess.get_file_as_string("res://export_presets.cfg")
	var filters := 0
	for line: String in presets.split("\n"):
		if line.begins_with("include_filter="):
			assert_str(line).contains("assets/ui/fonts/*-OFL.txt")
			filters += 1
	assert_int(filters).is_greater(0)

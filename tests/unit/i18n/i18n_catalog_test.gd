extends GdUnitTestSuite
## Couvre : audit AAA 2026-12-09, constat 17 (texte en français seulement) ; ADR-0014 §3 et §5.
## - fr.po et en.po ont exactement les mêmes clés, aucune traduction vide, mêmes paramètres (%s, %d, {nom}) ;
## - tous les textes de contenu des JSON de assets/data/ ont une entrée dans en.po ;
## - aucune chaîne française affichable en dur dans src/ (hors liste historique) qui ne soit pas un msgid des .po ;
## - la langue suit le réglage puis le système, les données sont traduites au chargement, le français reste intact.

const Loc := preload("res://src/core/loc.gd")
const GameData := preload("res://src/core/game_data.gd")
const StringLint := preload("res://tests/unit/ui/string_lint_test.gd")
const FR := "res://assets/i18n/fr.po"
const EN := "res://assets/i18n/en.po"
## Textes des JSON qui sont des identifiants (banques d'animation, motifs de croissants) et non du texte affiché.
const NOT_TEXT := ["banque", "epaules", "taille", "vague"]
## Chaînes du lint sans texte à traduire : formats purement typographiques, couleurs, journaux de développement, ligne de
## préchauffage invisible (alpha 0,01) de l'écran d'amélioration.
const NOT_DISPLAYED := ["%d / %d", "%s  ·  %s", "♥ ×%d", "Manette %d", " x%d", "×", "—  %s  (%d)", "  ×%d", "%s :  %s%s",
	"      %s  %s", "%s : %s → %s", "[%d]  %s  %s", "  (%d/%d)", "×%d → ×%d", "Échauffement 0123456789",
	"Texte de préchauffage.", "%s — %s", "#DCE4EA", "#FFC93C", "[%s]  %s", "open_offer (serveur)",
	"Écran d'amélioration : aucun MatchServer, offre ignorée"]

var _saved_locale := ""


func before_test() -> void:
	_saved_locale = TranslationServer.get_locale()


func after_test() -> void:
	TranslationServer.set_locale(_saved_locale)
	GameData.reload_if_loaded()


## Lit un .po : {msgid: msgstr}. Gère les chaînes sur plusieurs lignes et les échappements usuels.
static func parse_po(path: String) -> Dictionary:
	var out := {}
	var cur_id := ""
	var cur_str := ""
	var mode := ""
	var have := false
	for raw in FileAccess.get_file_as_string(path).split("\n"):
		var line := raw.strip_edges()
		if line.begins_with("msgid "):
			if have:
				out[cur_id] = cur_str
			cur_id = _unquote(line.substr(6))
			cur_str = ""
			mode = "id"
			have = true
		elif line.begins_with("msgstr "):
			cur_str = _unquote(line.substr(7))
			mode = "str"
		elif line.begins_with("\"") and mode == "id":
			cur_id += _unquote(line)
		elif line.begins_with("\"") and mode == "str":
			cur_str += _unquote(line)
	if have:
		out[cur_id] = cur_str
	out.erase("")
	return out


static func _unquote(s: String) -> String:
	return s.substr(1, s.length() - 2).replace("\\n", "\n").replace("\\t", "\t").replace("\\\"", "\"").replace("\\\\", "\\")


## Signature des paramètres d'un texte : %s, %d, %.1f… et {nom}, dans l'ordre.
static func placeholders(text: String) -> Array[String]:
	var out: Array[String] = []
	var rx := RegEx.create_from_string("%[-+0-9.]*[sdfx]|\\{[a-z_]+\\}")
	for m in rx.search_all(text):
		out.append(m.get_string())
	return out


func test_fr_and_en_have_the_same_keys() -> void:
	var fr := parse_po(FR)
	var en := parse_po(EN)
	var missing_en: Array[String] = []
	var missing_fr: Array[String] = []
	for k: String in fr:
		if not en.has(k):
			missing_en.append(k)
	for k: String in en:
		if not fr.has(k):
			missing_fr.append(k)
	assert_array(missing_en).override_failure_message("clés absentes de en.po : %s" % str(missing_en)).is_empty()
	assert_array(missing_fr).override_failure_message("clés absentes de fr.po : %s" % str(missing_fr)).is_empty()
	assert_int(fr.size()).is_greater(1000)


func test_no_empty_translation() -> void:
	for path: String in [FR, EN]:
		var empty: Array[String] = []
		var po := parse_po(path)
		for k: String in po:
			if str(po[k]).strip_edges().is_empty():
				empty.append(k)
		assert_array(empty).override_failure_message("%s : traductions vides %s" % [path, str(empty)]).is_empty()


func test_placeholders_match_between_languages() -> void:
	var fr := parse_po(FR)
	var en := parse_po(EN)
	var bad: Array[String] = []
	for k: String in fr:
		if en.has(k) and placeholders(str(fr[k])) != placeholders(str(en[k])):
			bad.append("%s : %s / %s" % [k, str(fr[k]).left(50), str(en[k]).left(50)])
	assert_array(bad).override_failure_message("paramètres différents : %s" % str(bad)).is_empty()


func test_english_is_loaded_and_translates() -> void:
	TranslationServer.set_locale("en")
	assert_str(TranslationServer.translate("pause.resume")).is_equal("Resume")
	assert_str(TranslationServer.translate("hud.boss_final")).is_equal("Final boss")
	assert_str(TranslationServer.translate("Lame boomerang")).is_equal("Boomerang Blade")
	TranslationServer.set_locale("fr")
	assert_str(TranslationServer.translate("pause.resume")).is_equal("Reprendre")
	assert_str(TranslationServer.translate("Lame boomerang")).is_equal("Lame boomerang")


func test_unknown_system_language_falls_back_to_english() -> void:
	assert_str(Loc.resolve("auto", "fr_FR")).is_equal("fr")
	assert_str(Loc.resolve("auto", "fr")).is_equal("fr")
	assert_str(Loc.resolve("auto", "en_US")).is_equal("en")
	assert_str(Loc.resolve("auto", "de_DE")).is_equal("en")
	assert_str(Loc.resolve("auto", "")).is_equal("en")
	assert_str(Loc.resolve("fr", "en_US")).is_equal("fr")
	assert_str(Loc.resolve("en", "fr_FR")).is_equal("en")
	assert_str(Loc.resolve("xx", "fr_FR")).is_equal("fr")   # réglage invalide : on suit le système
	assert_str(str(ProjectSettings.get_setting("internationalization/locale/fallback"))).is_equal("en")


func test_tests_keep_french_whatever_the_machine_language() -> void:
	assert_bool(Loc.is_test_run()).is_true()
	assert_str(Loc.startup_language("auto")).is_equal("fr")


func test_language_setting_has_a_default() -> void:
	var Model := preload("res://src/core/settings_model.gd")
	assert_str(str(Model.GAMEPLAY_DEFAULTS["language"])).is_equal("auto")


## Parcourt les JSON de données comme `Loc.localize_data` : renvoie les textes affichés.
func _data_texts() -> Array[String]:
	var out: Array[String] = []
	var manifest: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/data_manifest.json"))
	for domain: String in manifest["files"]:
		var data: Variant = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/" + str(manifest["files"][domain])))
		_collect(data, false, out)
	return out


func _collect(node: Variant, all_text: bool, out: Array[String]) -> void:
	if node is Dictionary:
		for k: Variant in node:
			var ks := str(k)
			if ks.begins_with("_"):
				continue
			var v: Variant = node[k]
			if v is String:
				if all_text or Loc.TEXT_KEYS.has(ks):
					_add(v, out)
			elif v is Dictionary or v is Array:
				_collect(v, all_text or Loc.TEXT_CONTAINERS.has(ks), out)
	elif node is Array:
		for v: Variant in node:
			if v is String:
				if all_text:
					_add(v, out)
			elif v is Dictionary or v is Array:
				_collect(v, all_text, out)


func _add(t: String, out: Array[String]) -> void:
	if t.is_empty() or t.begins_with("res://") or NOT_TEXT.has(t) or (t.find(" ") == -1 and t.find(".") > 0):
		return
	if RegEx.create_from_string("[A-Za-zÀ-ÿ]").search(t) == null:
		return
	out.append(t)


func test_every_data_text_is_translated() -> void:
	var en := parse_po(EN)
	var fr := parse_po(FR)
	var missing: Array[String] = []
	for t in _data_texts():
		if not en.has(t) or not fr.has(t):
			missing.append(t)
	assert_array(missing).override_failure_message("textes de assets/data/ sans traduction : %s" % str(missing)).is_empty()


func test_displayable_literals_in_ui_are_translatable_msgids() -> void:
	# Une chaîne affichable en dur (liste historique du lint) doit au moins être un msgid : elle est alors passée à tr()
	# plus loin (libellés de tables). Sinon elle s'affiche en français quelle que soit la langue.
	var fr := parse_po(FR)
	var files: Array[String] = []
	for r: String in ["res://src/ui/", "res://src/levels/hub/"]:
		StringLint._scripts(r, files)
	var untranslated: Array[String] = []
	for f in files:
		for text in StringLint.displayable_literals(FileAccess.get_file_as_string(f)):
			if not fr.has(text) and not NOT_DISPLAYED.has(text) and not text.begins_with("["):
				untranslated.append("%s : %s" % [f.get_file(), text.left(60)])
	assert_array(untranslated).override_failure_message("chaînes françaises en dur, ni tr() ni msgid : %s" % str(untranslated)).is_empty()


func test_data_is_translated_at_load_in_english_and_untouched_in_french() -> void:
	TranslationServer.set_locale("fr")
	GameData.load_all()
	var fr_items: Dictionary = GameData.get_domain("loot_items")["items"][0]
	assert_str(str(fr_items["name"])).is_equal("Puissance brute")
	assert_str(str(GameData.get_domain("mutators")["mutators"]["sang_chaud"]["label"])).is_equal("Sang Chaud")
	TranslationServer.set_locale("en")
	GameData.load_all()
	var en_item: Dictionary = GameData.get_domain("loot_items")["items"][0]
	assert_str(str(en_item["name"])).is_equal("Raw Power")
	assert_str(str(en_item["description"])).is_equal("+10% damage.")
	assert_str(str(GameData.get_domain("mutators")["mutators"]["sang_chaud"]["label"])).is_equal("Hot Blood")
	assert_str(str(GameData.get_domain("hero_severe")["name"])).is_equal("Sévère")
	assert_str(str(GameData.get_domain("hero_breche")["skill"]["name"])).is_equal("Imperial Ramparts")
	assert_str(str(GameData.get_domain("currencies")["resources"]["ash"]["label"])).is_equal("Dead Star Ash")


func test_content_hash_does_not_depend_on_language() -> void:
	TranslationServer.set_locale("fr")
	GameData.load_all()
	var fr_hash := GameData.content_hash
	TranslationServer.set_locale("en")
	GameData.load_all()
	assert_str(GameData.content_hash).is_equal(fr_hash)


func test_ids_are_never_translated() -> void:
	TranslationServer.set_locale("en")
	GameData.load_all()
	var items: Array = GameData.get_domain("loot_items")["items"]
	assert_str(str((items[0] as Dictionary)["id"])).is_equal("lame_aiguisee")
	assert_str(str((items[0] as Dictionary)["rarity"])).is_equal("commun")
	var patterns: Array = (GameData.get_domain("hero_severe")["orbit"] as Dictionary)["patterns"]
	assert_str(str((patterns[0] as Dictionary)["name"])).is_equal("epaules")


func test_unique_names_follow_the_language() -> void:
	const UniqueGenerator := preload("res://src/gameplay/items/unique_generator.gd")
	TranslationServer.set_locale("fr")
	assert_str(UniqueGenerator.compose_name("La Rancune", "la Faille")).is_equal("La Rancune de la Faille")
	TranslationServer.set_locale("en")
	assert_str(UniqueGenerator.compose_name("Grudge", "the Rift")).is_equal("Grudge of the Rift")


func test_number_formats_follow_the_language() -> void:
	const HudModel := preload("res://src/ui/hud_model.gd")
	TranslationServer.set_locale("fr")
	assert_str(HudModel.format_value("mult", 1.25)).is_equal("×1,25")
	assert_str(HudModel.format_value("pct", 0.12)).is_equal("12,0 %")
	TranslationServer.set_locale("en")
	assert_str(HudModel.format_value("mult", 1.25)).is_equal("×1.25")
	assert_str(HudModel.format_value("pct", 0.12)).is_equal("12.0%")

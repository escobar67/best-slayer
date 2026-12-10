extends GdUnitTestSuite
## Couvre : GDD Menus & hub R13, CA-09 ; ADR-0014 §3 et §5 — textes d'interface dans assets/i18n/fr.po via tr(),
## lint des chaînes affichées en dur dans src/ui/ et src/levels/hub/ avec une liste historique qui ne peut que
## décroître (comme le lint du hasard). Story : production/epics/menus-et-hub/story-005-textes-traduisibles.md
##
## Une chaîne est « affichable » si elle contient une lettre et une espace, une lettre accentuée ou un mot en
## capitales, et qu'elle n'est ni un chemin, ni un identifiant/une clé (`pause.title`, `ui_cancel`), ni dans `tr(…)`.
## Limite connue : un mot seul en minuscules ou capitalisé (« Options ») n'est pas détecté (trop proche d'un nom de nœud).
## Mettre à jour `string_lint_baseline.json` en BAISSANT un compteur quand un fichier est migré.

const ROOTS := ["res://src/ui/", "res://src/levels/hub/"]
const BASELINE := "res://tests/unit/ui/string_lint_baseline.json"
## Fichiers déjà migrés : aucune chaîne affichée en dur tolérée.
const MIGRATED := ["res://src/ui/pause_menu.gd", "res://src/ui/confirm_dialog.gd", "res://src/ui/save_indicator.gd",
	"res://src/ui/save_indicator_model.gd", "res://src/levels/hub/training_dummy.gd"]


static func displayable_literals(source: String) -> Array[String]:
	var out: Array[String] = []
	var lit := RegEx.create_from_string("(&|\\^)?\"((?:[^\"\\\\]|\\\\.)*)\"")
	var ident := RegEx.create_from_string("^[A-Za-z0-9_./:%#@-]*$")
	var shouting := RegEx.create_from_string("[A-ZÀ-Ý]{3,}")
	var accent := RegEx.create_from_string("[À-ÿŒœ—«»’…·]")
	for raw_line in source.split("\n"):
		var line := raw_line.strip_edges()
		if line.begins_with("#") or line.begins_with("const ") and line.contains("preload("):
			continue
		for m in lit.search_all(raw_line):
			if m.get_string(1) != "":
				continue   # StringName / NodePath
			var text := m.get_string(2)
			if text.is_empty() or text.begins_with("res://") or text.begins_with("user://"):
				continue
			var all_caps := shouting.search(text) != null and text == text.to_upper()
			if ident.search(text) != null and not all_caps:
				continue
			var has_letter := RegEx.create_from_string("[A-Za-zÀ-ÿ]").search(text) != null
			if not has_letter:
				continue
			if not (text.contains(" ") or accent.search(text) != null or shouting.search(text) != null):
				continue
			var before := raw_line.substr(0, m.get_start()).strip_edges()
			if before.ends_with("tr(") or before.ends_with("tr_n(") or before.ends_with("_t("):
				continue
			out.append(text)
	return out


static func _scripts(dir: String, out: Array[String]) -> void:
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			out.append(dir.path_join(f))
	for d in DirAccess.get_directories_at(dir):
		_scripts(dir.path_join(d), out)


func _counts() -> Dictionary:
	var files: Array[String] = []
	for r: String in ROOTS:
		_scripts(r, files)
	var counts := {}
	for f in files:
		counts[f] = displayable_literals(FileAccess.get_file_as_string(f)).size()
	return counts


func test_lint_detects_hardcoded_and_ignores_keys() -> void:
	var src := "\tb.text = \"Reprendre la partie\"\n\tl.text = tr(\"pause.title\")\n\tif event.is_action_pressed(\"ui_cancel\"):\n\t## « Commentaire »\n\tx = \"ABANDONNER\"\n"
	assert_array(displayable_literals(src)).is_equal(["Reprendre la partie", "ABANDONNER"])


func test_migrated_files_have_no_hardcoded_text() -> void:
	for f: String in MIGRATED:
		var found := displayable_literals(FileAccess.get_file_as_string(f))
		assert_array(found).override_failure_message("%s : %s" % [f, str(found)]).is_empty()


func test_hardcoded_text_never_grows_beyond_baseline() -> void:
	var baseline: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(BASELINE))
	var counts := _counts()
	var over: Array[String] = []
	for f: String in counts:
		if int(counts[f]) > int(baseline.get(f, 0)):
			over.append("%s : %d > %d" % [f, counts[f], int(baseline.get(f, 0))])
	assert_array(over).override_failure_message("Chaînes en dur ajoutées (passer par tr() et assets/i18n/fr.po) : %s" % str(over)).is_empty()


func test_french_translation_is_loaded_with_fallback() -> void:
	assert_str(tr("pause.title")).is_equal("PAUSE")
	assert_str(tr("pause.suspend_later")).is_equal("Suspendre — Disponible à la fin de la vague")
	assert_str(tr("confirm.cancel")).is_equal("Annuler")

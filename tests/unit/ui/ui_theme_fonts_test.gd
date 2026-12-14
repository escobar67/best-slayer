extends GdUnitTestSuite
## Couvre : typographie unique Cormorant + Source Sans 3 (2026-12-14, agent DA extérieur ; avant Marcellus SC + Barlow du 2026-12-11, Cinzel + Inter du 2026-12-02) —
## Cinzel et Inter ») — mêmes familles dans les deux styles d'interface, Pirata One et Oxanium plus jamais affichées,
## accents et signes présents, chiffres de même largeur, boutons en Source Sans 3.
## Réf. : design/ux/style-interface.md § 3, design/art/art-bible.md, assets/ui/fonts/CREDITS.md

const UiTheme := preload("res://src/ui/ui_theme.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const FRENCH := "éèêëàâäîïôöùûüçœÉÈÊËÀÂÎÏÔÙÛÇŒ«»’"
const SIGNS := "+−-%×/:·!?0123456789→…"
const STYLES := ["celeste", "classique"]
const RETIRED := ["PirataOne-Regular.ttf", "Oxanium-Variable.ttf", "Cinzel-Variable.ttf", "MarcellusSC-Regular.ttf",
	"BarlowSemiCondensed-Medium.ttf", "BarlowSemiCondensed-SemiBold.ttf", "BarlowSemiCondensed-Bold.ttf"]
## Marques des polices retirées dans le code et les scènes : nom de fichier ou uid de leur import.
const RETIRED_MARKS := ["PirataOne", "Oxanium", "Cinzel-Variable", "uid://b2e6pv8csic3e", "uid://25movxrl6rlp"]
## Lignes de code (hors commentaires) autorisées à nommer une police retirée : aucune.
const SCAN_DIRS := ["res://src"]

var _style_before := ""


func before_test() -> void:
	_style_before = UiTheme.style


func after_test() -> void:
	UiTheme.set_style(_style_before)


func _base_path(font: Font) -> String:
	return ((font as FontVariation).base_font as FontFile).resource_path


## Polices que l'interface peut afficher dans le style courant (thème + accès directs aux chiffres 3D).
func _shown_fonts() -> Array[Font]:
	var t := UiTheme.build()
	var fonts: Array[Font] = [UiTheme.title_font(), UiTheme.tech_font(), UiTheme.number_font(), UiTheme.body_font(),
		UiFonts.number(), t.default_font]
	for type in ["TitleLabel", "HeaderLabel", "TechLabel", "NumberLabel", "Button", "OptionButton", "MenuButton",
			"CheckBox", "CheckButton", "TabContainer", "ProgressBar"]:
		if t.has_font("font", type):
			fonts.append(t.get_font("font", type))
	return fonts


func test_titles_are_cormorant_and_short_labels_source_sans_in_both_styles() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		assert_str(_base_path(UiTheme.title_font())).override_failure_message(s).ends_with("Cormorant-Variable.ttf")
		assert_str(_base_path(UiTheme.tech_font())).override_failure_message(s).ends_with("SourceSans3-Variable.ttf")


func test_numbers_and_body_are_source_sans_with_tabular_figures_in_both_styles() -> void:
	var tnum := TextServerManager.get_primary_interface().name_to_tag("tnum")
	for s: String in STYLES:
		UiTheme.set_style(s)
		for f: Font in [UiTheme.number_font(), UiTheme.body_font()]:
			assert_str(_base_path(f)).override_failure_message(s).contains("SourceSans3-")
			assert_int(int((f as FontVariation).opentype_features.get(tnum, 0))).override_failure_message(s).is_equal(1)


func test_damage_numbers_use_bold_source_sans_with_tabular_figures() -> void:
	var ts := TextServerManager.get_primary_interface()
	var f := UiFonts.number() as FontVariation
	assert_str(_base_path(f)).contains("SourceSans3-")
	assert_int(int(f.opentype_features.get(ts.name_to_tag("tnum"), 0))).is_equal(1)
	assert_str(_base_path(f)).ends_with("SourceSans3-Variable.ttf")


func test_no_retired_font_is_shown_in_either_style() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		for f: Font in _shown_fonts():
			for retired: String in RETIRED:
				assert_bool(_base_path(f).ends_with(retired)).override_failure_message(
					"style %s : %s encore affichée" % [s, retired]).is_false()


func test_buttons_are_source_sans_in_both_styles() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		var t := UiTheme.build()
		assert_object(t.get_font("font", "Button")).override_failure_message(s).is_same(UiFonts.celeste_button())
		assert_str(_base_path(t.get_font("font", "Button"))).contains("SourceSans3-")


func test_classic_theme_places_each_family_on_its_controls() -> void:
	UiTheme.set_style("classique")
	var t := UiTheme.build()
	assert_object(t.default_font).is_same(UiTheme.body_font())
	assert_object(t.get_font("font", "TitleLabel")).is_same(UiTheme.title_font())
	assert_object(t.get_font("font", "HeaderLabel")).is_same(UiTheme.title_font())
	assert_object(t.get_font("font", "TabContainer")).is_same(UiTheme.tech_font())
	assert_object(t.get_font("font", "TechLabel")).is_same(UiTheme.tech_font())
	assert_object(t.get_font("font", "NumberLabel")).is_same(UiTheme.number_font())


## Titres du thème classique ramenés à 75 % comme dans le style nouveau : Cinzel est plus large que Pirata One.
func test_classic_titles_use_the_cinzel_heading_scale() -> void:
	UiTheme.set_style("classique")
	var t := UiTheme.build()
	assert_int(t.get_font_size("font_size", "TitleLabel")).is_equal(UiTheme.heading_size(84))
	assert_int(t.get_font_size("font_size", "HeaderLabel")).is_equal(UiTheme.heading_size(40))


func test_interface_uses_only_two_font_families() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		var families := {}
		for f: Font in _shown_fonts():
			families[_base_path(f).get_file().get_slice("-", 0)] = true
		assert_int(families.size()).override_failure_message("%s : %s" % [s, families.keys()]).is_equal(2)


func test_every_family_has_french_accents_and_math_signs() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		for f: Font in [UiTheme.title_font(), UiTheme.tech_font(), UiTheme.body_font(), UiFonts.number()]:
			for c in FRENCH + SIGNS:
				assert_bool(_covers(f, c.unicode_at(0))).override_failure_message(
					"%s (%s) : glyphe manquant « %s »" % [_base_path(f), s, c]).is_true()


## Vrai si la police ou l'une de ses polices de secours du thème a le glyphe (pas la police du système).
func _covers(f: Font, ch: int) -> bool:
	if f.has_char(ch):
		return true
	for fb: Font in f.fallbacks:
		if fb.has_char(ch):
			return true
	return false


func test_display_families_fall_back_to_inter_for_missing_signs() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		for f: Font in [UiTheme.title_font(), UiTheme.tech_font(), UiTheme.number_font(), UiFonts.number()]:
			assert_array(f.fallbacks).contains([UiTheme.body_font()])


func test_end_screen_title_keeps_a_thin_outline() -> void:
	UiTheme.set_style("classique")
	var screen: Node = auto_free(load("res://src/ui/hud_end_screen.gd").new())
	add_child(screen)
	await await_idle_frame()
	var title: Label = screen.get("title_label")
	assert_str(_base_path(title.get_theme_font("font"))).ends_with("Cormorant-Variable.ttf")
	assert_int(title.get_theme_constant("outline_size")).is_less_equal(4)


func test_number_fonts_digits_share_one_width() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		for font: Font in [UiTheme.number_font(), UiFonts.number()]:
			var width := font.get_string_size("0", HORIZONTAL_ALIGNMENT_LEFT, -1, 32).x
			for d in "123456789":
				assert_float(font.get_string_size(d, HORIZONTAL_ALIGNMENT_LEFT, -1, 32).x).is_equal_approx(width, 0.01)


## L'estimation de place des chiffres de dégâts (`number_layout.gd` : 0,6 × la hauteur par caractère) reste juste
## avec Barlow gras : l'écart à la largeur réelle d'un chiffre reste sous 15 %.
func test_damage_number_width_estimate_matches_bold_barlow() -> void:
	var width := UiFonts.number().get_string_size("0", HORIZONTAL_ALIGNMENT_LEFT, -1, 100).x / 100.0
	assert_float(width).is_between(0.6 * 0.85, 0.6 * 1.15)


func test_titles_keep_thin_outlines() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		var t := UiTheme.build()
		assert_int(t.get_constant("outline_size", "TitleLabel")).is_less_equal(4)
		assert_int(t.get_constant("outline_size", "HeaderLabel")).is_less_equal(4)


## Aucun script ni aucune scène du jeu ne charge Pirata One ou Oxanium (par chemin ou par uid) : un écran qui
## reprendrait une ancienne police par son fichier échapperait aux tests du thème.
func test_no_game_file_loads_a_retired_font() -> void:
	var hits: Array[String] = []
	for dir: String in SCAN_DIRS:
		_scan(dir, hits)
	assert_array(hits).override_failure_message("anciennes polices encore chargées : %s" % [hits]).is_empty()


func _scan(dir: String, hits: Array[String]) -> void:
	for sub: String in DirAccess.get_directories_at(dir):
		_scan(dir.path_join(sub), hits)
	for f: String in DirAccess.get_files_at(dir):
		if not (f.ends_with(".gd") or f.ends_with(".tscn") or f.ends_with(".tres")):
			continue
		var path := dir.path_join(f)
		var n := 0
		for line: String in FileAccess.get_file_as_string(path).split("\n"):
			n += 1
			var code := line.split("#")[0] if f.ends_with(".gd") else line
			for mark: String in RETIRED_MARKS:
				if code.contains(mark):
					hits.append("%s:%d" % [path, n])


## La touche « [1] » des cartes d'offre et les chiffres du HUD (vague, niveau) sont en Barlow : le 1 des capitales gravées se lit
## comme un I.
func test_card_key_and_hud_numbers_are_not_titling_capitals() -> void:
	for s: String in STYLES:
		UiTheme.set_style(s)
		var t := UiTheme.build()
		assert_str(_base_path(t.get_font("font", "NumberLabel"))).override_failure_message(s).contains("SourceSans3-")
		var icon: Control = auto_free(load("res://src/ui/hud_ability_icon.gd").new())
		add_child(icon)
		await await_idle_frame()
		var key := icon.get("_key_label") as Label
		assert_str(_base_path(key.get_theme_font("font"))).override_failure_message(s).contains("SourceSans3-")

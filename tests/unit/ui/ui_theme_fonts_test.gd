extends GdUnitTestSuite
## Couvre : typographie « occulte futuriste » (tâche de nuit du 2026-11-15, mission 1) — trois familles au plus,
## chacune à sa place (art bible > Typographie), accents et signes présents, chiffres de même largeur.
## Réf. : design/art/art-bible.md, assets/ui/fonts/CREDITS.md

const UiTheme := preload("res://src/ui/ui_theme.gd")
const FRENCH := "éèêëàâäîïôöùûüçœÉÈÊËÀÂÎÏÔÙÛÇŒ«»’"
const SIGNS := "+−-%×/:·!?0123456789→…"

var _style_before := ""


## Ces règles décrivent la typographie du style classique (Pirata One, Oxanium, Inter) ; celle du style nouveau est
## couverte par ui_style_test.gd.
func before_test() -> void:
	_style_before = UiTheme.style
	UiTheme.set_style("classique")


func after_test() -> void:
	UiTheme.set_style(_style_before)


func _base_path(font: Font) -> String:
	return ((font as FontVariation).base_font as FontFile).resource_path


func test_title_font_is_pirata_one() -> void:
	assert_str(_base_path(UiTheme.title_font())).ends_with("PirataOne-Regular.ttf")


func test_tech_and_number_fonts_are_oxanium_with_number_bolder() -> void:
	var wght := TextServerManager.get_primary_interface().name_to_tag("wght")
	assert_str(_base_path(UiTheme.tech_font())).ends_with("Oxanium-Variable.ttf")
	assert_str(_base_path(UiTheme.number_font())).ends_with("Oxanium-Variable.ttf")
	var tech_w: int = (UiTheme.tech_font() as FontVariation).variation_opentype[wght]
	var number_w: int = (UiTheme.number_font() as FontVariation).variation_opentype[wght]
	assert_int(number_w).is_greater(tech_w)


func test_body_font_is_inter_with_tabular_figures() -> void:
	var tnum := TextServerManager.get_primary_interface().name_to_tag("tnum")
	assert_str(_base_path(UiTheme.body_font())).ends_with("Inter-Variable.ttf")
	assert_int(int((UiTheme.body_font() as FontVariation).opentype_features.get(tnum, 0))).is_equal(1)


func test_theme_places_each_family_on_its_controls() -> void:
	var t := UiTheme.build()
	assert_object(t.default_font).is_same(UiTheme.body_font())
	assert_object(t.get_font("font", "TitleLabel")).is_same(UiTheme.title_font())
	assert_object(t.get_font("font", "HeaderLabel")).is_same(UiTheme.title_font())
	assert_object(t.get_font("font", "Button")).is_same(UiTheme.tech_font())
	assert_object(t.get_font("font", "TabContainer")).is_same(UiTheme.tech_font())
	assert_object(t.get_font("font", "TechLabel")).is_same(UiTheme.tech_font())
	assert_object(t.get_font("font", "NumberLabel")).is_same(UiTheme.number_font())


func test_theme_uses_no_more_than_three_font_files() -> void:
	var files := {}
	for f: Font in [UiTheme.title_font(), UiTheme.tech_font(), UiTheme.number_font(), UiTheme.body_font()]:
		files[_base_path(f)] = true
	assert_int(files.size()).is_equal(3)


func test_every_family_has_french_accents_and_math_signs() -> void:
	for f: Font in [UiTheme.title_font(), UiTheme.tech_font(), UiTheme.body_font()]:
		for c in FRENCH + SIGNS:
			assert_bool(_covers(f, c.unicode_at(0))).override_failure_message(
				"%s : glyphe manquant « %s »" % [_base_path(f), c]).is_true()


## Vrai si la police ou l'une de ses polices de secours du thème a le glyphe (pas la police du système).
func _covers(f: Font, ch: int) -> bool:
	if f.has_char(ch):
		return true
	for fb: Font in f.fallbacks:
		if fb.has_char(ch):
			return true
	return false


func test_display_families_fall_back_to_inter_for_missing_signs() -> void:
	for f: Font in [UiTheme.title_font(), UiTheme.tech_font(), UiTheme.number_font()]:
		assert_array(f.fallbacks).contains([UiTheme.body_font()])


func test_end_screen_title_keeps_a_thin_outline() -> void:
	var screen: Node = auto_free(load("res://src/ui/hud_end_screen.gd").new())
	add_child(screen)
	await await_idle_frame()
	var title: Label = screen.get("title_label")
	assert_object(title.get_theme_font("font")).is_same(UiTheme.title_font())
	assert_int(title.get_theme_constant("outline_size")).is_less_equal(4)


func test_number_font_digits_share_one_width() -> void:
	var font := UiTheme.number_font()
	var width := font.get_string_size("0", HORIZONTAL_ALIGNMENT_LEFT, -1, 32).x
	for d in "123456789":
		assert_float(font.get_string_size(d, HORIZONTAL_ALIGNMENT_LEFT, -1, 32).x).is_equal_approx(width, 0.01)


func test_titles_keep_thin_outlines() -> void:
	var t := UiTheme.build()
	assert_int(t.get_constant("outline_size", "TitleLabel")).is_less_equal(4)
	assert_int(t.get_constant("outline_size", "HeaderLabel")).is_less_equal(4)

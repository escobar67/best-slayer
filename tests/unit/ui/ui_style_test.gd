extends GdUnitTestSuite
## Style d'interface nouveau / classique (maquette du 2026-11-23, design/ux/style-interface.md, brouillon) :
## bascule de style, thème par défaut remis à zéro entre deux styles, compteur d'éliminations, bandeaux de menu,
## éclats du HUD, losanges des capacités.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const CelesteBox := preload("res://src/ui/celeste_box.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const Hud := preload("res://src/ui/hud.gd")
const AbilityIcon := preload("res://src/ui/hud_ability_icon.gd")
const FRENCH := "éèêëàâäîïôöùûüçœÉÈÊËÀÂÎÏÔÙÛÇŒ«»’"

var _style_before := ""


func before_test() -> void:
	_style_before = UiTheme.style


func after_test() -> void:
	UiTheme.set_style(_style_before)


func test_unknown_style_falls_back_to_new_style() -> void:
	UiTheme.set_style("classique")
	assert_bool(UiTheme.is_celeste()).is_false()
	UiTheme.set_style("inconnu")
	assert_bool(UiTheme.is_celeste()).is_true()


## Passer au classique ne garde pas les variantes qui n'existent que dans le style nouveau (entrées de menu).
func test_switching_style_restarts_from_engine_default_theme() -> void:
	UiTheme.set_style("celeste")
	assert_bool(ThemeDB.get_default_theme().has_stylebox("hover", "MenuItem")).is_true()
	UiTheme.set_style("classique")
	assert_bool(ThemeDB.get_default_theme().has_stylebox("hover", "MenuItem")).is_false()
	# Le thème du moteur est toujours là (un bouton garde ses états)
	assert_bool(ThemeDB.get_default_theme().has_stylebox("normal", "Button")).is_true()


func test_kills_value_is_three_digits_and_never_negative() -> void:
	assert_str(Model.kills_value(0)).is_equal("000")
	assert_str(Model.kills_value(37)).is_equal("037")
	assert_str(Model.kills_value(1234)).is_equal("1234")
	assert_str(Model.kills_value(-4)).is_equal("000")


func test_kills_display_follows_style() -> void:
	UiTheme.set_style("celeste")
	assert_str(Hud.kills_display(17)).is_equal("017")
	UiTheme.set_style("classique")
	assert_str(Hud.kills_display(17)).is_equal(Model.kills_text(17))


## Grands titres ramenés à 75 % (Cinzel plus large que Pirata One) dans les deux styles : même typographie depuis
## le 2026-12-02.
func test_heading_size_shrinks_in_both_styles() -> void:
	UiTheme.set_style("celeste")
	assert_int(UiTheme.heading_size(44)).is_equal(33)
	UiTheme.set_style("classique")
	assert_int(UiTheme.heading_size(44)).is_equal(33)


## Bandeau de menu : transparent aux deux bouts, plein au centre, montée linéaire sur 22 % de la largeur.
func test_menu_strip_fades_at_both_ends() -> void:
	assert_float(CelesteBox.strip_alpha(0.0)).is_equal(0.0)
	assert_float(CelesteBox.strip_alpha(1.0)).is_equal(0.0)
	assert_float(CelesteBox.strip_alpha(0.5)).is_equal(1.0)
	assert_float(CelesteBox.strip_alpha(0.11)).is_equal_approx(0.5, 0.001)


## Même graine et même taille : même découpe d'éclat (l'interface ne tire jamais au hasard).
func test_shard_outline_is_deterministic_per_seed() -> void:
	var rect := Rect2(0, 0, 200, 60)
	var a := CelesteBox.shard_outline(rect, 3.0, 37)
	assert_array(Array(a)).is_equal(Array(CelesteBox.shard_outline(rect, 3.0, 37)))
	assert_array(Array(a)).is_not_equal(Array(CelesteBox.shard_outline(rect, 3.0, 11)))
	assert_object(a[0]).is_equal(a[a.size() - 1])   # contour fermé


## Recharge d'une capacité : le trait fait le tour du losange depuis la pointe du haut, dans le sens horaire.
func test_diamond_cooldown_path_runs_clockwise_from_top() -> void:
	var c := Vector2(23, 23)
	var half := AbilityIcon._diamond_path(c, 20.0, 0.5)
	assert_object(half[0]).is_equal(c + Vector2(0, -20))
	assert_object(half[half.size() - 1]).is_equal(c + Vector2(0, 20))
	assert_int(AbilityIcon._diamond_path(c, 20.0, 0.0).size()).is_equal(1)
	assert_int(AbilityIcon._diamond_path(c, 20.0, 1.0).size()).is_equal(5)


func _base_path(font: Font) -> String:
	return ((font as FontVariation).base_font as FontFile).resource_path


## Typographie du style nouveau (2026-12-11, choix « Gravé + condensé ») : Marcellus SC pour les titres et libellés
## courts, Barlow Semi Condensed pour les boutons, la lecture et les chiffres (de même largeur) ; deux familles seulement.
func test_new_style_typography_uses_marcellus_and_barlow() -> void:
	UiTheme.set_style("celeste")
	var t := UiTheme.build()
	assert_str(_base_path(UiTheme.title_font())).ends_with("MarcellusSC-Regular.ttf")
	assert_str(_base_path(UiTheme.tech_font())).ends_with("MarcellusSC-Regular.ttf")
	assert_str(_base_path(t.get_font("font", "Button")).get_file()).starts_with("BarlowSemiCondensed-")
	assert_str(_base_path(t.get_font("font", "MenuItem"))).ends_with("MarcellusSC-Regular.ttf")
	var tnum := TextServerManager.get_primary_interface().name_to_tag("tnum")
	assert_int(int((UiTheme.number_font() as FontVariation).opentype_features.get(tnum, 0))).is_equal(1)
	var files := {}
	for f: Font in [UiTheme.title_font(), UiTheme.tech_font(), UiTheme.number_font(), UiTheme.body_font()]:
		files[_base_path(f).get_file().get_slice("-", 0)] = true
	assert_int(files.size()).is_equal(2)


func test_cinzel_covers_french_accents() -> void:
	UiTheme.set_style("celeste")
	for c in FRENCH:
		assert_bool(UiTheme.title_font().has_char(c.unicode_at(0)) or UiTheme.body_font().has_char(c.unicode_at(0))) \
			.override_failure_message("glyphe manquant « %s »" % c).is_true()


## Les plaques du HUD se triangulent pour toutes les graines et tailles usuelles (un contour qui se recoupe faisait
## disparaître le fond de la plaque « Éliminations », graine 37 en 196×78).
func test_shard_outline_never_self_intersects() -> void:
	for size: Vector2 in [Vector2(196, 78), Vector2(186, 70), Vector2(400, 66), Vector2(660, 86), Vector2(300, 60)]:
		for seed_value in range(1, 64):
			var outline := CelesteBox.shard_outline(Rect2(Vector2.ZERO, size), 3.0, seed_value)
			var poly := outline.slice(0, outline.size() - 1)
			assert_bool(Geometry2D.triangulate_polygon(poly).is_empty()).override_failure_message(
				"graine %d, taille %s : contour qui se recoupe" % [seed_value, str(size)]).is_false()


## Changer de style recharge l'accueil ; ailleurs, le style attend l'écran suivant ; même style : rien.
func test_style_change_reloads_menu_and_waits_elsewhere() -> void:
	assert_str(UiTheme.style_change_action("classique", "celeste", UiTheme.MAIN_MENU)).is_equal("reload")
	assert_str(UiTheme.style_change_action("classique", "celeste", "res://src/levels/arena/arena.tscn")).is_equal("defer")
	assert_str(UiTheme.style_change_action("celeste", "celeste", UiTheme.MAIN_MENU)).is_equal("none")

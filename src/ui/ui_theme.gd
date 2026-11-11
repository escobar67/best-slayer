extends Node
## Thème d'interface « métal peint » (art bible §3 et §7), appliqué à tout le jeu au démarrage (autoload `UiTheme`).
## Plaques aux coins coupés à 45° (`assets/ui/theme/*.png`, générées par `tools/ui/gen_ui_plates.py`),
## titres en Bebas Neue, textes en Inter (polices OFL dans `assets/ui/fonts/`).
##
## Variations de type disponibles pour les écrans :
##   label.theme_type_variation = &"TitleLabel"    # grand titre (logo, bannières)
##   label.theme_type_variation = &"HeaderLabel"   # titre de section
##   panel.theme_type_variation = &"PlatePanel"    # petite plaque (HUD, infobulles)

const DIR := "res://assets/ui/theme/"
const TEXT := Color("#E8E2D6")
const TEXT_DIM := Color("#9AA0A6")
const ACCENT := Color("#FF8A1F")
const GOLD := Color("#FFC93C")

static var _theme: Theme


func _ready() -> void:
	# Fusionné dans le thème par défaut (et non posé sur la fenêtre) pour atteindre aussi les contrôles placés sous
	# un CanvasLayer (HUD, menus de pause) : la propagation de thème s'arrête aux nœuds qui ne sont pas des Control.
	ThemeDB.get_default_theme().merge_with(build())
	ThemeDB.fallback_font = _theme.default_font
	ThemeDB.fallback_font_size = _theme.default_font_size


## Thème partagé (construit une seule fois).
static func build() -> Theme:
	if _theme != null:
		return _theme
	var t := Theme.new()
	var body := FontVariation.new()
	body.base_font = load("res://assets/ui/fonts/Inter-Variable.ttf")
	body.variation_opentype = {TextServerManager.get_primary_interface().name_to_tag("wght"): 560}
	var display := FontVariation.new()
	display.base_font = load("res://assets/ui/fonts/BebasNeue-Regular.ttf")
	display.spacing_glyph = 1
	t.default_font = body
	t.default_font_size = 18

	# Textes
	t.set_color("font_color", "Label", TEXT)
	t.set_color("font_outline_color", "Label", Color.BLACK)
	t.set_color("font_shadow_color", "Label", Color(0, 0, 0, 0.55))
	t.set_constant("shadow_offset_y", "Label", 2)
	_variation(t, "TitleLabel", "Label")
	t.set_font("font", "TitleLabel", display)
	t.set_font_size("font_size", "TitleLabel", 96)
	t.set_color("font_color", "TitleLabel", ACCENT)
	t.set_constant("outline_size", "TitleLabel", 10)
	_variation(t, "HeaderLabel", "Label")
	t.set_font("font", "HeaderLabel", display)
	t.set_font_size("font_size", "HeaderLabel", 40)
	t.set_constant("outline_size", "HeaderLabel", 6)

	# Boutons (plaques de métal)
	for type in ["Button", "OptionButton", "MenuButton"]:
		t.set_stylebox("normal", type, _plate("btn_normal", 20, 14, 10))
		t.set_stylebox("hover", type, _plate("btn_hover", 20, 14, 10))
		t.set_stylebox("pressed", type, _plate("btn_pressed", 20, 14, 10, 2))
		t.set_stylebox("hover_pressed", type, _plate("btn_pressed", 20, 14, 10, 2))
		t.set_stylebox("disabled", type, _plate("btn_disabled", 20, 14, 10))
		t.set_stylebox("focus", type, _plate("btn_focus", 20, 14, 10))
		t.set_font("font", type, display)
		t.set_font_size("font_size", type, 28)
		t.set_color("font_color", type, TEXT)
		t.set_color("font_hover_color", type, Color.WHITE)
		t.set_color("font_pressed_color", type, Color("#FFC07A"))
		t.set_color("font_hover_pressed_color", type, Color("#FFC07A"))
		t.set_color("font_focus_color", type, Color.WHITE)
		t.set_color("font_disabled_color", type, Color(TEXT_DIM, 0.7))
		t.set_color("font_outline_color", type, Color.BLACK)
		t.set_constant("outline_size", type, 4)
	for type in ["CheckBox", "CheckButton"]:
		t.set_color("font_color", type, TEXT)
		t.set_color("font_hover_color", type, Color.WHITE)
		t.set_color("font_pressed_color", type, TEXT)
		t.set_stylebox("focus", type, _plate("btn_focus", 20, 6, 4))

	# Panneaux
	for type in ["Panel", "PanelContainer"]:
		t.set_stylebox("panel", type, _plate("panel", 30, 22, 18))
	_variation(t, "PlatePanel", "PanelContainer")
	t.set_stylebox("panel", "PlatePanel", _plate("plate_small", 12, 10, 6))
	for type in ["PopupMenu", "PopupPanel", "TooltipPanel"]:
		t.set_stylebox("panel", type, _plate("plate_small", 12, 10, 6))
	t.set_color("font_color", "TooltipLabel", TEXT)
	t.set_color("font_color", "PopupMenu", TEXT)
	t.set_color("font_hover_color", "PopupMenu", Color.WHITE)
	var hover_row := StyleBoxFlat.new()
	hover_row.bg_color = Color(ACCENT, 0.28)
	t.set_stylebox("hover", "PopupMenu", hover_row)

	# Onglets (options)
	t.set_stylebox("panel", "TabContainer", _plate("panel", 30, 22, 18))
	t.set_stylebox("tab_selected", "TabContainer", _plate("btn_hover", 20, 14, 6))
	t.set_stylebox("tab_unselected", "TabContainer", _plate("btn_normal", 20, 14, 6))
	t.set_stylebox("tab_hovered", "TabContainer", _plate("btn_hover", 20, 14, 6))
	t.set_stylebox("tab_focus", "TabContainer", _plate("btn_focus", 20, 14, 6))
	t.set_font("font", "TabContainer", display)
	t.set_font_size("font_size", "TabContainer", 24)
	t.set_color("font_selected_color", "TabContainer", Color.WHITE)
	t.set_color("font_unselected_color", "TabContainer", TEXT_DIM)
	t.set_color("font_hovered_color", "TabContainer", TEXT)

	# Champs de saisie
	t.set_stylebox("normal", "LineEdit", _plate("field", 10, 12, 6))
	t.set_stylebox("focus", "LineEdit", _plate("btn_focus", 20, 12, 6))
	t.set_stylebox("read_only", "LineEdit", _plate("field", 10, 12, 6))
	t.set_color("font_color", "LineEdit", TEXT)
	t.set_color("font_placeholder_color", "LineEdit", Color(TEXT_DIM, 0.75))
	t.set_color("caret_color", "LineEdit", ACCENT)
	t.set_color("selection_color", "LineEdit", Color(ACCENT, 0.35))

	# Barres et curseurs
	t.set_stylebox("background", "ProgressBar", _plate("bar_bg", 8, 0, 0))
	var fill := _plate("bar_fill", 8, 0, 0)
	fill.modulate_color = ACCENT
	t.set_stylebox("fill", "ProgressBar", fill)
	t.set_color("font_color", "ProgressBar", TEXT)
	t.set_color("font_outline_color", "ProgressBar", Color.BLACK)
	t.set_constant("outline_size", "ProgressBar", 4)
	var track := _plate("bar_bg", 8, 0, 4)
	t.set_stylebox("slider", "HSlider", track)
	var area := _plate("bar_fill", 8, 0, 4)
	area.modulate_color = ACCENT
	t.set_stylebox("grabber_area", "HSlider", area)
	t.set_stylebox("grabber_area_highlight", "HSlider", area)

	# Barres de défilement fines
	for type in ["VScrollBar", "HScrollBar"]:
		var sb := StyleBoxFlat.new()
		sb.bg_color = Color(0.05, 0.06, 0.07, 0.5)
		sb.set_content_margin_all(3)
		var grab := StyleBoxFlat.new()
		grab.bg_color = Color(0.42, 0.33, 0.25)
		grab.set_corner_radius_all(3)
		var grab_hi := grab.duplicate() as StyleBoxFlat
		grab_hi.bg_color = ACCENT
		t.set_stylebox("scroll", type, sb)
		t.set_stylebox("grabber", type, grab)
		t.set_stylebox("grabber_highlight", type, grab_hi)
		t.set_stylebox("grabber_pressed", type, grab_hi)
	_theme = t
	return t


## Remplissage de barre en plaque (vie, XP, jauges) teinté par `color` ; changer `modulate_color` pour recolorer.
static func bar_fill(color: Color) -> StyleBoxTexture:
	var sb := _plate("bar_fill", 8, 0, 0)
	sb.modulate_color = color
	return sb


## Fond de barre en plaque sombre enfoncée.
static func bar_background() -> StyleBoxTexture:
	return _plate("bar_bg", 8, 0, 0)


## Style d'une carte d'objet (plaque), `hover` = plus claire.
static func card_style(hover := false) -> StyleBoxTexture:
	return _plate("card_hover" if hover else "card", 30, 18, 18)


## Cadre de carte teinté par la rareté (art bible : cadre + couleur, jamais la couleur seule).
static func card_frame(color: Color) -> NinePatchRect:
	var frame := NinePatchRect.new()
	frame.texture = load(DIR + "card_frame.png")
	frame.patch_margin_left = 30
	frame.patch_margin_right = 30
	frame.patch_margin_top = 30
	frame.patch_margin_bottom = 30
	frame.modulate = color
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	frame.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	return frame


## Police d'affichage (titres, chiffres du HUD).
static func display_font() -> Font:
	return build().get_font("font", "TitleLabel")


static func _variation(t: Theme, name: StringName, base: StringName) -> void:
	t.set_type_variation(name, base)


## Plaque 9-patch étirée : `margin` = bords fixes de la texture (coins coupés et rivets), `pad_x`/`pad_y` = marge du contenu.
static func _plate(name: String, margin: int, pad_x: int, pad_y: int, shift := 0) -> StyleBoxTexture:
	var sb := StyleBoxTexture.new()
	sb.texture = load(DIR + name + ".png")
	sb.set_texture_margin_all(margin)
	sb.content_margin_left = pad_x
	sb.content_margin_right = pad_x
	sb.content_margin_top = pad_y + shift
	sb.content_margin_bottom = pad_y - shift
	return sb

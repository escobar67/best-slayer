extends Node
## Thème d'interface « Cour des Astres Morts » (référence : `design/art/PNG/`), appliqué à tout le jeu au démarrage
## (autoload `UiTheme`). Panneaux de verre sombre aux bords fissurés de cyan (`assets/ui/astral/*.png`, préparés par
## `tools/ui/import_astral_ui.py`). Typographie « occulte futuriste » (2026-11-15), trois familles OFL au plus
## (`assets/ui/fonts/`, licences et crédits dans `CREDITS.md`) :
##   Pirata One : titres, grands titres, noms de boss, annonces (`title_font()`, `TitleLabel`, `HeaderLabel`) ;
##   Oxanium    : boutons, onglets, libellés courts, compteurs (`tech_font()`, `TechLabel`) et chiffres stables
##                (`number_font()`, `NumberLabel` : dégâts, ressources, chronomètre ; chiffres tabulaires d'origine) ;
##   Inter      : descriptions, aides, statistiques détaillées (police par défaut, chiffres tabulaires activés).
##
## Variations de type disponibles pour les écrans :
##   label.theme_type_variation = &"TitleLabel"    # grand titre (bannières)
##   label.theme_type_variation = &"HeaderLabel"   # titre de section
##   label.theme_type_variation = &"TechLabel"     # libellé court technique (Oxanium)
##   label.theme_type_variation = &"NumberLabel"   # compteur, chronomètre, ressource (Oxanium gras)
##   panel.theme_type_variation = &"PlatePanel"    # petite plaque (HUD, infobulles)

const DIR := "res://assets/ui/astral/"
const UiFonts := preload("res://src/core/ui_fonts.gd")
## Texture des cartes d'objet : préchargée au lancement pour ne pas bloquer le jeu à la première montée de niveau.
const CARD_TEXTURE := preload("res://assets/ui/astral/card.png")
const TEXT := Color("#DCE4EA")
const TEXT_DIM := Color("#8D99A6")
const ACCENT := Color("#5FE3F2")
const GOLD := Color("#FFC93C")
const INK := Color(0.03, 0.05, 0.07)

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
	var title := title_font()
	var tech := tech_font()
	var number := number_font()
	t.default_font = body_font()
	t.default_font_size = 18

	# Textes (contours fins : un contour épais bouche les lettres de Pirata One et d'Oxanium)
	t.set_color("font_color", "Label", TEXT)
	t.set_color("font_outline_color", "Label", Color.BLACK)
	t.set_color("font_shadow_color", "Label", Color(0, 0, 0, 0.6))
	t.set_constant("shadow_offset_y", "Label", 2)
	_variation(t, "TitleLabel", "Label")
	t.set_font("font", "TitleLabel", title)
	t.set_font_size("font_size", "TitleLabel", 84)
	t.set_color("font_color", "TitleLabel", TEXT)
	t.set_constant("outline_size", "TitleLabel", 4)
	t.set_constant("shadow_offset_y", "TitleLabel", 3)
	_variation(t, "HeaderLabel", "Label")
	t.set_font("font", "HeaderLabel", title)
	t.set_font_size("font_size", "HeaderLabel", 40)
	t.set_constant("outline_size", "HeaderLabel", 3)
	_variation(t, "TechLabel", "Label")
	t.set_font("font", "TechLabel", tech)
	t.set_constant("outline_size", "TechLabel", 3)
	_variation(t, "NumberLabel", "Label")
	t.set_font("font", "NumberLabel", number)
	t.set_constant("outline_size", "NumberLabel", 4)

	# Boutons (éclats de verre sombre ; fissures cyan au survol)
	for type in ["Button", "OptionButton", "MenuButton"]:
		t.set_stylebox("normal", type, _plate("btn_normal", 46, 20, 30, 10))
		t.set_stylebox("hover", type, _plate("btn_hover", 46, 20, 30, 10))
		t.set_stylebox("pressed", type, _plate("btn_pressed", 46, 20, 30, 10, 1))
		t.set_stylebox("hover_pressed", type, _plate("btn_pressed", 46, 20, 30, 10, 1))
		var off := _plate("btn_normal", 46, 20, 30, 10)
		off.modulate_color = Color(1, 1, 1, 0.45)
		t.set_stylebox("disabled", type, off)
		t.set_stylebox("focus", type, _plate("btn_hover", 46, 20, 30, 10))
		t.set_font("font", type, tech)
		t.set_font_size("font_size", type, 21)
		t.set_color("font_color", type, TEXT)
		t.set_color("font_hover_color", type, Color.WHITE)
		t.set_color("font_pressed_color", type, ACCENT)
		t.set_color("font_hover_pressed_color", type, ACCENT)
		t.set_color("font_focus_color", type, Color.WHITE)
		t.set_color("font_disabled_color", type, Color(TEXT_DIM, 0.6))
		t.set_color("font_outline_color", type, Color.BLACK)
		t.set_constant("outline_size", type, 2)
	for type in ["CheckBox", "CheckButton"]:
		t.set_font("font", type, tech)
		t.set_color("font_color", type, TEXT)
		t.set_color("font_hover_color", type, Color.WHITE)
		t.set_color("font_pressed_color", type, TEXT)
		t.set_stylebox("focus", type, _line_box(Color(0, 0, 0, 0), ACCENT, 6))

	# Panneaux
	for type in ["Panel", "PanelContainer"]:
		t.set_stylebox("panel", type, _plate("panel", 44, 44, 40, 34))
	_variation(t, "PlatePanel", "PanelContainer")
	t.set_stylebox("panel", "PlatePanel", _plate("btn_normal", 46, 20, 26, 8))
	for type in ["PopupMenu", "PopupPanel", "TooltipPanel"]:
		t.set_stylebox("panel", type, _line_box(Color(INK, 0.96), Color(ACCENT, 0.5), 8))
	t.set_color("font_color", "TooltipLabel", TEXT)
	t.set_color("font_color", "PopupMenu", TEXT)
	t.set_color("font_hover_color", "PopupMenu", Color.WHITE)
	var hover_row := StyleBoxFlat.new()
	hover_row.bg_color = Color(ACCENT, 0.22)
	t.set_stylebox("hover", "PopupMenu", hover_row)

	# Onglets (options)
	t.set_stylebox("panel", "TabContainer", _line_box(Color(INK, 0.55), Color(ACCENT, 0.25), 14))
	t.set_stylebox("tab_selected", "TabContainer", _plate("btn_hover", 46, 20, 40, 8))
	t.set_stylebox("tab_unselected", "TabContainer", _plate("btn_normal", 46, 20, 40, 8))
	t.set_stylebox("tab_hovered", "TabContainer", _plate("btn_hover", 46, 20, 40, 8))
	t.set_stylebox("tab_focus", "TabContainer", StyleBoxEmpty.new())
	t.set_font("font", "TabContainer", tech)
	t.set_font_size("font_size", "TabContainer", 19)
	t.set_color("font_selected_color", "TabContainer", Color.WHITE)
	t.set_color("font_unselected_color", "TabContainer", TEXT.lerp(TEXT_DIM, 0.5))
	t.set_color("font_hovered_color", "TabContainer", TEXT)

	# Champs de saisie
	t.set_stylebox("normal", "LineEdit", _line_box(Color(INK, 0.85), Color(TEXT_DIM, 0.45), 10))
	t.set_stylebox("focus", "LineEdit", _line_box(Color(INK, 0.85), ACCENT, 10))
	t.set_stylebox("read_only", "LineEdit", _line_box(Color(INK, 0.6), Color(TEXT_DIM, 0.3), 10))
	t.set_color("font_color", "LineEdit", TEXT)
	t.set_color("font_placeholder_color", "LineEdit", Color(TEXT_DIM, 0.75))
	t.set_color("caret_color", "LineEdit", ACCENT)
	t.set_color("selection_color", "LineEdit", Color(ACCENT, 0.35))

	# Barres et curseurs
	t.set_stylebox("background", "ProgressBar", bar_background())
	t.set_stylebox("fill", "ProgressBar", bar_fill(ACCENT))
	t.set_font("font", "ProgressBar", number)
	t.set_color("font_color", "ProgressBar", TEXT)
	t.set_color("font_outline_color", "ProgressBar", Color.BLACK)
	t.set_constant("outline_size", "ProgressBar", 4)
	var track := bar_background()
	track.content_margin_top = 4
	track.content_margin_bottom = 4
	t.set_stylebox("slider", "HSlider", track)
	var area := bar_fill(ACCENT)
	t.set_stylebox("grabber_area", "HSlider", area)
	t.set_stylebox("grabber_area_highlight", "HSlider", area)

	# Barres de défilement fines
	for type in ["VScrollBar", "HScrollBar"]:
		var sb := StyleBoxFlat.new()
		sb.bg_color = Color(INK, 0.5)
		sb.set_content_margin_all(3)
		var grab := StyleBoxFlat.new()
		grab.bg_color = Color(TEXT_DIM, 0.6)
		grab.set_corner_radius_all(3)
		var grab_hi := grab.duplicate() as StyleBoxFlat
		grab_hi.bg_color = ACCENT
		t.set_stylebox("scroll", type, sb)
		t.set_stylebox("grabber", type, grab)
		t.set_stylebox("grabber_highlight", type, grab_hi)
		t.set_stylebox("grabber_pressed", type, grab_hi)
	_theme = t
	return t


## Remplissage de barre aux extrémités en pointe (vie, XP, jauges) ; changer `bg_color` pour recolorer.
static func bar_fill(color: Color) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = color
	sb.corner_detail = 1
	sb.set_corner_radius_all(64)
	sb.border_color = Color(1, 1, 1, 0.28)
	sb.border_width_top = 1
	sb.anti_aliasing_size = 0.6
	return sb


## Bouton étroit (plusieurs côte à côte dans une colonne) : mêmes éclats que les autres boutons, marges du texte
## réduites à `pad_x` pour que « Cauchemar » tienne dans un tiers de colonne.
static func compact_button(b: Button, pad_x := 10) -> void:
	b.add_theme_stylebox_override("normal", _plate("btn_normal", 46, 20, pad_x, 6))
	b.add_theme_stylebox_override("hover", _plate("btn_hover", 46, 20, pad_x, 6))
	b.add_theme_stylebox_override("pressed", _plate("btn_pressed", 46, 20, pad_x, 6, 1))
	b.add_theme_stylebox_override("hover_pressed", _plate("btn_pressed", 46, 20, pad_x, 6, 1))
	b.add_theme_stylebox_override("focus", _plate("btn_hover", 46, 20, pad_x, 6))
	var off := _plate("btn_normal", 46, 20, pad_x, 6)
	off.modulate_color = Color(1, 1, 1, 0.5)
	b.add_theme_stylebox_override("disabled", off)


## Fond de barre sombre, mêmes extrémités en pointe.
static func bar_background() -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(INK, 0.82)
	sb.corner_detail = 1
	sb.set_corner_radius_all(64)
	sb.border_color = Color(TEXT_DIM, 0.35)
	sb.set_border_width_all(1)
	sb.anti_aliasing_size = 0.6
	return sb


## Style d'une carte d'objet : éclat de verre entier (non découpé) teinté par la couleur de rareté ; `hover` = plus vif.
static func card_style(rarity := Color.WHITE, hover := false) -> StyleBoxTexture:
	var sb := StyleBoxTexture.new()
	sb.texture = CARD_TEXTURE
	var tint := Color.WHITE.lerp(rarity, 0.6)
	sb.modulate_color = Color(tint.r * 1.6, tint.g * 1.6, tint.b * 1.6) if hover else tint
	return sb


## Police des titres (Pirata One) : grands titres, noms de boss, annonces. Ex. `l.add_theme_font_override("font",
## UiTheme.title_font())`. À garder au-dessus de 22 px : en dessous, les lettres brisées se lisent mal.
static func title_font() -> Font:
	return UiFonts.title()


## Police technique (Oxanium demi-gras) : boutons, onglets, libellés courts.
## Ex. `button.add_theme_font_override("font", UiTheme.tech_font())`.
static func tech_font() -> Font:
	return UiFonts.tech()


## Police des chiffres (Oxanium gras, chiffres tous de même largeur) : dégâts, ressources, chronomètre, compteurs.
## Ex. `label.add_theme_font_override("font", UiTheme.number_font())` : le nombre ne « danse » pas quand il change.
static func number_font() -> Font:
	return UiFonts.number()


## Police de lecture (Inter, chiffres tabulaires) : descriptions, aides, statistiques détaillées. Police par défaut.
static func body_font() -> Font:
	return UiFonts.body()


## Texture d'interface par nom (logo `title`, icônes `res_or`, `res_ferrite`, `res_os`, `icon_upgrade`, fonds `bg_*`).
static func texture(name: String) -> Texture2D:
	var ext := ".jpg" if name.begins_with("bg_") else ".png"
	return load(DIR + name + ext)


## Fond d'écran plein cadre (`bg_accueil`, `bg_forge`, `bg_victoire`…), recadré pour couvrir l'écran.
static func backdrop(name: String, alpha := 1.0) -> TextureRect:
	var r := TextureRect.new()
	r.texture = texture(name)
	r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	r.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	r.modulate.a = alpha
	r.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	return r


static func _variation(t: Theme, name: StringName, base: StringName) -> void:
	t.set_type_variation(name, base)


## Boîte plate à liseré fin (champs, infobulles, onglets).
static func _line_box(bg: Color, border: Color, pad: int) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.set_border_width_all(1)
	sb.corner_detail = 1
	sb.set_corner_radius_all(6)
	sb.set_content_margin_all(pad)
	return sb


## Éclat 9-patch étiré : `mx`/`my` = bords fixes de la texture (pointes et fissures), `pad_x`/`pad_y` = marge du contenu.
static func _plate(name: String, mx: int, my: int, pad_x: int, pad_y: int, shift := 0) -> StyleBoxTexture:
	var sb := StyleBoxTexture.new()
	sb.texture = load(DIR + name + ".png")
	sb.texture_margin_left = mx
	sb.texture_margin_right = mx
	sb.texture_margin_top = my
	sb.texture_margin_bottom = my
	sb.content_margin_left = pad_x
	sb.content_margin_right = pad_x
	sb.content_margin_top = pad_y + shift
	sb.content_margin_bottom = pad_y - shift
	return sb

extends Node
## Thème d'interface appliqué à tout le jeu au démarrage (autoload `UiTheme`). Deux styles, choisis dans
## Options > Jeu > « Style d'interface » (`Settings.gameplay["ui_style"]`) :
##   "celeste" (défaut depuis le 2026-11-23, choix de Juan David, guide `design/ux/style-interface.md`) : menus en
##     lignes fines, boutons-pilules et constellations, HUD de combat en éclats d'obsidienne fêlés de cyan ; cadres
##     vectoriels `celeste_box.gd` ;
##   "classique" : l'ancien thème décrit ci-dessous, gardé pour comparer.
## Thème classique « Cour des Astres Morts » (référence : `design/art/PNG/`). Panneaux de verre sombre aux bords fissurés de cyan (`assets/ui/astral/*.png`, préparés par
## `tools/ui/import_astral_ui.py`).
## Typographie (décision de Juan David du 2026-12-02, la même dans les deux styles ; fichiers, licences et crédits dans
## `assets/ui/fonts/CREDITS.md`) :
##   Cinzel : titres, grands titres, noms de boss, annonces (`title_font()`, `TitleLabel`, `HeaderLabel`) et libellés
##            courts (`tech_font()`, `TechLabel`, onglets) ;
##   Inter  : boutons (`UiFonts.celeste_button()`), chiffres stables (`number_font()`, `NumberLabel` : ressources,
##            chronomètre, compteurs ; chiffres tabulaires), descriptions, aides, statistiques (police par défaut).
##
## Variations de type disponibles pour les écrans :
##   label.theme_type_variation = &"TitleLabel"    # grand titre (bannières)
##   label.theme_type_variation = &"HeaderLabel"   # titre de section
##   label.theme_type_variation = &"TechLabel"     # libellé court (Cinzel demi-gras)
##   label.theme_type_variation = &"NumberLabel"   # compteur, chronomètre, ressource (Inter, chiffres de même largeur)
##   panel.theme_type_variation = &"PlatePanel"    # petite plaque (HUD, infobulles)

const DIR := "res://assets/ui/astral/"
const UiFonts := preload("res://src/core/ui_fonts.gd")
## Texture des cartes d'objet : préchargée au lancement pour ne pas bloquer le jeu à la première montée de niveau.
const CARD_TEXTURE := preload("res://assets/ui/astral/card.png")
const TEXT := Color("#DCE4EA")
const TEXT_DIM := Color("#8D99A6")
## Accent froid de l'interface : acier bleuté pâle, désaturé (refonte du 2026-12-14 ; le cyan vif #5FE3F2 d'avant
## concurrençait la Faille, l'énergie du Fantassin et les télégraphes : DA globale § 2, le plus saturé de l'écran est
## toujours du gameplay).
const ACCENT := Color8(158, 198, 206)
const GOLD := Color("#FFC93C")
const INK := Color(0.03, 0.05, 0.07)
const CelesteBox := preload("res://src/ui/celeste_box.gd")
const CelestePlate := preload("res://src/ui/celeste_plate.gd")
## Style Céleste : liseré ivoire des menus, texte ivoire, cyan des éléments actifs (même cyan que ACCENT)
const LINE := Color(0.88, 0.84, 0.76)
## Opacité du fond des plaques du HUD : 0,88 au moins pour lire un texte sur le décor le plus clair (style-interface § 5).
const HUD_PLATE_ALPHA := 0.88
## Planchers de taille de texte sur la base 1920×1080 (audit 2026-12-04, point 20) : texte courant / secondaire
## (légendes, touches, étiquettes) ; secondaire relevé à 18 par l'audit AAA du 2026-12-09. Les écrans posent `maxi(px, TEXT_MIN)` ou ces constantes plutôt qu'un chiffre plus petit.
const TEXT_MIN := 18
const TEXT_SECONDARY_MIN := 18   # audit AAA 2026-12-09 constat 23 : 16 → 18
## Chiffres de vie du HUD (audit AAA 2026-12-09 constat 23 : 16 px illisibles à 2 m d'un écran 24 pouces).
const HUD_HEALTH_TEXT := 22
## Accueil (refonte AAA du 2026-12-10) : fond et filets de l'entrée active, acier pâle désaturé (< 25 %), et tailles
## des entrées (base 1920×1080) : principales en Cinzel, secondaires en Inter.
const MENU_ACTIVE := Color8(169, 198, 204)
const MENU_LINE := Color8(207, 227, 230)
const MENU_ITEM_SIZE := 27
const MENU_SMALL_SIZE := 18
const IVORY := Color8(236, 230, 218)   # #ECE6DA (écrit en composantes : la vérification des textes en dur lit les hexas en capitales comme du texte)
## Cuivre pâle des boutons principaux et des titres (DA globale du 2026-12-14, § 8 : le chaud du vieux monde).
const COPPER := Color8(200, 145, 90)
const STYLES := ["celeste", "classique"]
## Filets des plaques du HUD de partie (DA globale du 2026-12-14, choix D) : le froid de l'arène en cours
## (`arena_maps.json > ui_line`), posé par le HUD à son ouverture et rendu au cyan à sa fermeture. `hud_plate` le
## prend à la place du cyan par défaut ; l'or (récompense), la couleur d'un héros ou d'un allié restent tels quels.
static var hud_line := ACCENT

## Style en cours ("celeste" ou "classique"), lu dans les réglages au démarrage
static var style := "celeste"
static var _theme: Theme
## Copie du thème par défaut du moteur avant toute fusion : un changement de style repart de cette base, sans
## garder les réglages de l'autre style qui n'existent que d'un côté.
static var _engine_default: Theme
const MAIN_MENU := "res://src/ui/main_menu.tscn"
## Style choisi dans les options hors de l'accueil, appliqué au prochain écran (voir `_on_gameplay_changed`).
var _pending_style := ""


func _ready() -> void:
	style = _style_from_settings()
	_apply()
	var settings := get_node_or_null("/root/Settings")
	if settings and settings.has_signal("gameplay_changed"):
		settings.connect("gameplay_changed", _on_gameplay_changed)


func _apply() -> void:
	# Fusionné dans le thème par défaut (et non posé sur la fenêtre) pour atteindre aussi les contrôles placés sous
	# un CanvasLayer (HUD, menus de pause) : la propagation de thème s'arrête aux nœuds qui ne sont pas des Control.
	_merge_into_default(build())


## Remet le thème par défaut à son état d'origine puis y fusionne `t`.
static func _merge_into_default(t: Theme) -> void:
	var target := ThemeDB.get_default_theme()
	if _engine_default == null:
		_engine_default = Theme.new()
		_engine_default.merge_with(target)
	else:
		target.clear()
		target.merge_with(_engine_default)
	target.merge_with(t)
	ThemeDB.fallback_font = t.default_font
	ThemeDB.fallback_font_size = t.default_font_size


## Changement de style dans les options. Sur l'accueil, l'écran est rechargé dans le nouveau style ; ailleurs
## (partie, hub, tutoriel) il s'applique au prochain écran, pour ne jamais mélanger deux styles sur le même écran.
func _on_gameplay_changed() -> void:
	var scene := get_tree().current_scene
	match style_change_action(_style_from_settings(), style, scene.scene_file_path if scene else ""):
		"reload":
			_pending_style = ""
			set_style(_style_from_settings())
			get_tree().reload_current_scene.call_deferred()
		"defer":
			_pending_style = _style_from_settings()
			if not get_tree().node_added.is_connected(_on_node_added):
				get_tree().node_added.connect(_on_node_added)
		_:
			_pending_style = ""


## Que faire quand le réglage passe à `wanted` alors que `current` est appliqué, sur l'écran `scene_path` :
## "none", "reload" (accueil) ou "defer" (au prochain écran).
static func style_change_action(wanted: String, current: String, scene_path: String) -> String:
	if wanted == current:
		return "none"
	return "reload" if scene_path == MAIN_MENU else "defer"


## Nouvel écran posé à la racine : le style en attente s'applique avant que ses nœuds soient prêts.
func _on_node_added(node: Node) -> void:
	if _pending_style.is_empty() or node.get_parent() != get_tree().root or node.scene_file_path.is_empty():
		return
	set_style(_pending_style)
	_pending_style = ""
	get_tree().node_added.disconnect(_on_node_added)


## Change de style (sans relire les réglages) ; utilisé aussi par les outils de capture et les tests.
static func set_style(name: String) -> void:
	style = name if name in STYLES else "celeste"
	_theme = null
	_merge_into_default(build())


static func is_celeste() -> bool:
	return style == "celeste"


func _style_from_settings() -> String:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return "celeste"
	var value := str((settings.get("gameplay") as Dictionary).get("ui_style", "celeste"))
	return value if value in STYLES else "celeste"


## Thème partagé (construit une seule fois par style).
static func build() -> Theme:
	if _theme != null:
		return _theme
	_theme = _build_celeste() if is_celeste() else _build_classic()
	return _theme


static func _build_classic() -> Theme:
	var t := Theme.new()
	var title := title_font()
	var tech := tech_font()
	var number := number_font()
	t.default_font = body_font()
	t.default_font_size = 18

	# Textes (contours fins : un contour épais bouche les empattements fins de Cinzel)
	t.set_color("font_color", "Label", TEXT)
	t.set_color("font_outline_color", "Label", Color.BLACK)
	t.set_color("font_shadow_color", "Label", Color(0, 0, 0, 0.6))
	t.set_constant("shadow_offset_y", "Label", 2)
	_variation(t, "TitleLabel", "Label")
	t.set_font("font", "TitleLabel", title)
	t.set_font_size("font_size", "TitleLabel", heading_size(84))
	t.set_color("font_color", "TitleLabel", TEXT)
	t.set_constant("outline_size", "TitleLabel", 4)
	t.set_constant("shadow_offset_y", "TitleLabel", 3)
	_variation(t, "HeaderLabel", "Label")
	t.set_font("font", "HeaderLabel", title)
	t.set_font_size("font_size", "HeaderLabel", heading_size(40))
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
		t.set_font("font", type, UiFonts.celeste_button())   # Inter : Cinzel déborde des boutons longs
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
		t.set_font("font", type, body_font())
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
	return t


## Thème Céleste (2026-11-23) : pilules à liseré fin, panneaux sombres translucides à ornement de constellation,
## éclats d'obsidienne pour les plaques du HUD ; Cinzel pour les titres, Inter pour les boutons, textes et chiffres.
static func _build_celeste() -> Theme:
	var t := Theme.new()
	t.default_font = body_font()
	t.default_font_size = 18
	var title := title_font()
	var tech := tech_font()
	var number := number_font()

	# Textes : ivoire, halo sombre doux plutôt qu'un contour (lisible sur les fonds peints sans empâter)
	t.set_color("font_color", "Label", IVORY)
	t.set_color("font_outline_color", "Label", Color(0, 0, 0, 0.7))
	t.set_color("font_shadow_color", "Label", Color(0, 0, 0, 0.55))
	t.set_constant("shadow_offset_x", "Label", 0)
	t.set_constant("shadow_offset_y", "Label", 1)
	t.set_constant("shadow_outline_size", "Label", 5)
	_variation(t, "TitleLabel", "Label")
	t.set_font("font", "TitleLabel", title)
	t.set_font_size("font_size", "TitleLabel", 60)
	t.set_color("font_color", "TitleLabel", IVORY)
	t.set_constant("outline_size", "TitleLabel", 0)
	t.set_constant("shadow_outline_size", "TitleLabel", 10)
	_variation(t, "HeaderLabel", "Label")
	t.set_font("font", "HeaderLabel", title)
	t.set_font_size("font_size", "HeaderLabel", 30)
	t.set_constant("outline_size", "HeaderLabel", 0)
	_variation(t, "TechLabel", "Label")
	t.set_font("font", "TechLabel", tech)
	t.set_constant("outline_size", "TechLabel", 2)
	_variation(t, "NumberLabel", "Label")
	t.set_font("font", "NumberLabel", number)
	t.set_constant("outline_size", "NumberLabel", 3)

	# Boutons-pilules (planche ui_composants_celeste_v1) : normal ivoire, survol cyan lumineux, appuyé rempli
	for type in ["Button", "OptionButton", "MenuButton"]:
		t.set_stylebox("normal", type, celeste_button("normal"))
		t.set_stylebox("hover", type, celeste_button("hover"))
		t.set_stylebox("pressed", type, celeste_button("pressed"))
		t.set_stylebox("hover_pressed", type, celeste_button("pressed"))
		t.set_stylebox("disabled", type, celeste_button("disabled"))
		t.set_stylebox("focus", type, celeste_button("focus"))
		t.set_font("font", type, UiFonts.celeste_button())
		t.set_font_size("font_size", type, 19)
		t.set_color("font_color", type, IVORY)
		t.set_color("font_hover_color", type, Color.WHITE)
		t.set_color("font_pressed_color", type, Color.WHITE)
		t.set_color("font_hover_pressed_color", type, Color.WHITE)
		t.set_color("font_focus_color", type, Color.WHITE)
		t.set_color("font_disabled_color", type, Color(TEXT_DIM, 0.55))
		t.set_color("font_outline_color", type, Color(0, 0, 0, 0.6))
		t.set_constant("outline_size", type, 0)
	# Entrées du menu principal (refonte AAA du 2026-12-10) : texte seul au repos, aligné à gauche ; un seul état actif
	# (le survol déplace le focus, `main_menu.gd`), bandeau acier pâle désaturé ancré à gauche avec losange ; appuyé
	# plus plein. Teinte gardée sous 25 % de saturation : rien qui rappelle la foudre ni l'énergie du Fantassin.
	for v: String in ["MenuItem", "MenuItemSmall"]:
		_variation(t, v, "Button")
		var small := v == "MenuItemSmall"
		for state in ["normal", "hover", "pressed", "hover_pressed", "disabled", "focus"]:
			t.set_stylebox(state, v, menu_strip(state, 8 if small else 16, small))
		t.set_font("font", v, body_font() if small else title)
		t.set_font_size("font_size", v, MENU_SMALL_SIZE if small else MENU_ITEM_SIZE)
		t.set_color("font_color", v, Color(IVORY, 0.74 if small else 0.82))
		for c in ["font_focus_color", "font_pressed_color", "font_hover_pressed_color"]:
			t.set_color(c, v, Color.WHITE)
		# Survol sans focus (la manette a bougé depuis) : couleur du repos, jamais deux entrées en surbrillance
		t.set_color("font_hover_color", v, Color(IVORY, 0.74 if small else 0.82))
		t.set_color("font_disabled_color", v, Color(IVORY, 0.3))
		t.set_color("font_shadow_color", v, Color(0, 0, 0, 0.75))
		t.set_constant("shadow_offset_x", v, 0)
		t.set_constant("shadow_offset_y", v, 2)
		t.set_constant("shadow_outline_size", v, 4)
		t.set_constant("outline_size", v, 0)
	for type in ["CheckBox", "CheckButton"]:
		t.set_font("font", type, body_font())
		t.set_color("font_color", type, IVORY)
		t.set_color("font_hover_color", type, Color.WHITE)
		t.set_color("font_pressed_color", type, IVORY)
		t.set_stylebox("focus", type, celeste_button("focus", 6))

	# Panneaux, plaques du HUD, infobulles
	for type in ["Panel", "PanelContainer"]:
		t.set_stylebox("panel", type, celeste_panel())
	_variation(t, "PlatePanel", "PanelContainer")
	t.set_stylebox("panel", "PlatePanel", faille_plate(7))
	for type in ["PopupMenu", "PopupPanel", "TooltipPanel"]:
		t.set_stylebox("panel", type, celeste_panel(false, 8.0, 10))
	t.set_color("font_color", "TooltipLabel", IVORY)
	t.set_color("font_color", "PopupMenu", IVORY)
	t.set_color("font_hover_color", "PopupMenu", Color.WHITE)
	var hover_row := StyleBoxFlat.new()
	hover_row.bg_color = Color(ACCENT, 0.18)
	hover_row.set_corner_radius_all(4)
	t.set_stylebox("hover", "PopupMenu", hover_row)

	# Onglets : texte seul, trait ivoire sous l'onglet choisi (refonte du 2026-12-14)
	t.set_stylebox("panel", "TabContainer", celeste_panel(false, 4.0, 16))
	t.set_stylebox("tab_selected", "TabContainer", tab_style(true))
	t.set_stylebox("tab_unselected", "TabContainer", tab_style(false))
	t.set_stylebox("tab_hovered", "TabContainer", tab_style(false, true))
	t.set_stylebox("tab_focus", "TabContainer", StyleBoxEmpty.new())
	t.set_font("font", "TabContainer", tech)
	t.set_font_size("font_size", "TabContainer", 17)
	t.set_color("font_selected_color", "TabContainer", Color.WHITE)
	t.set_color("font_unselected_color", "TabContainer", IVORY.lerp(TEXT_DIM, 0.5))
	t.set_color("font_hovered_color", "TabContainer", IVORY)

	# Champs de saisie
	t.set_stylebox("normal", "LineEdit", _line_box(Color(INK, 0.8), Color(LINE, 0.35), 10, 8))
	t.set_stylebox("focus", "LineEdit", _line_box(Color(INK, 0.8), ACCENT, 10, 8))
	t.set_stylebox("read_only", "LineEdit", _line_box(Color(INK, 0.55), Color(LINE, 0.2), 10, 8))
	t.set_color("font_color", "LineEdit", IVORY)
	t.set_color("font_placeholder_color", "LineEdit", Color(TEXT_DIM, 0.75))
	t.set_color("caret_color", "LineEdit", ACCENT)
	t.set_color("selection_color", "LineEdit", Color(ACCENT, 0.35))

	# Barres, curseurs, défilement
	t.set_stylebox("background", "ProgressBar", bar_background())
	t.set_stylebox("fill", "ProgressBar", bar_fill(ACCENT))
	t.set_font("font", "ProgressBar", number)
	t.set_color("font_color", "ProgressBar", IVORY)
	t.set_color("font_outline_color", "ProgressBar", Color.BLACK)
	t.set_constant("outline_size", "ProgressBar", 3)
	var track := bar_background()
	track.content_margin_top = 3
	track.content_margin_bottom = 3
	t.set_stylebox("slider", "HSlider", track)
	var area := bar_fill(ACCENT)
	t.set_stylebox("grabber_area", "HSlider", area)
	t.set_stylebox("grabber_area_highlight", "HSlider", area)
	for type in ["VScrollBar", "HScrollBar"]:
		var sb := StyleBoxFlat.new()
		sb.bg_color = Color(INK, 0.35)
		sb.set_content_margin_all(3)
		var grab := StyleBoxFlat.new()
		grab.bg_color = Color(LINE, 0.45)
		grab.set_corner_radius_all(3)
		var grab_hi := grab.duplicate() as StyleBoxFlat
		grab_hi.bg_color = ACCENT
		t.set_stylebox("scroll", type, sb)
		t.set_stylebox("grabber", type, grab)
		t.set_stylebox("grabber_highlight", type, grab_hi)
		t.set_stylebox("grabber_pressed", type, grab_hi)
	return t


## Bouton principal (« Choisir », « Lancer ») : rectangle sobre à fond cuivre sombre, filet cuivre pâle, barre
## cuivre au bas (refonte du 2026-12-14 : plus d'étoile, de pilule ni de halo). `state` : "normal", "hover", "pressed",
## "disabled", "focus".
static func celeste_primary(state: String) -> StyleBox:
	var b := _sober_box(44, 12)
	b.fill_top = Color(0.20, 0.13, 0.08, 0.92)
	b.fill_bottom = Color(0.11, 0.07, 0.045, 0.94)
	b.border = Color(COPPER, 0.55)
	b.bar_side = 3
	b.bar_color = Color(COPPER, 0.9)
	match state:
		"hover", "focus":
			b.fill_top = Color(0.28, 0.18, 0.10, 0.95)
			b.border = Color(COPPER.lightened(0.3), 0.95)
			b.bar_color = COPPER.lightened(0.3)
		"pressed":
			b.fill_top = Color(0.34, 0.22, 0.12, 0.97)
			b.fill_bottom = Color(0.2, 0.13, 0.07, 0.97)
			b.border = COPPER.lightened(0.3)
		"disabled":
			b.fill_top = Color(0.08, 0.07, 0.065, 0.6)
			b.fill_bottom = Color(0.05, 0.045, 0.04, 0.6)
			b.border = Color(LINE, 0.1)
			b.bar_side = 0
	return b


## Bouton par état : "normal", "hover", "pressed", "disabled", "focus" (cadre seul, posé par-dessus), "quiet"
## (onglet inactif). Rectangle aux coins à peine adoucis, verre sombre mat, filet fin ; actif = filet plus clair et
## barre ivoire à gauche, jamais de halo (refonte du 2026-12-14, « plus de kitsch »). `ornament` est ignoré (gardé pour
## les appels existants). Ex. `button.add_theme_stylebox_override("normal", UiTheme.celeste_button("normal", 16))`.
static func celeste_button(state: String, pad_x := 30, _ornament := true) -> StyleBox:
	var b := _sober_box(pad_x, 9)
	match state:
		"hover":
			b.fill_top = Color(0.11, 0.115, 0.13, 0.9)
			b.fill_bottom = Color(0.065, 0.07, 0.08, 0.9)
			b.border = Color(LINE, 0.5)
			b.bar_side = 1
		"pressed":
			b.fill_top = Color(0.16, 0.165, 0.18, 0.95)
			b.fill_bottom = Color(0.1, 0.105, 0.115, 0.95)
			b.border = Color(LINE, 0.7)
			b.bar_side = 1
			b.bar_width = 3.0
		"disabled":
			b.fill_top = Color(0.04, 0.045, 0.055, 0.45)
			b.fill_bottom = Color(0.03, 0.033, 0.04, 0.45)
			b.border = Color(LINE, 0.08)
			b.inner_light = 0.0
		"focus":
			b.fill_top = Color(0, 0, 0, 0)
			b.fill_bottom = Color(0, 0, 0, 0)
			b.border = Color(LINE, 0.75)
			b.inner_light = 0.0
			b.bar_side = 1
		"quiet":
			b.fill_top = Color(0, 0, 0, 0.2)
			b.fill_bottom = Color(0, 0, 0, 0.2)
			b.border = Color(LINE, 0.1)
			b.inner_light = 0.0
	return b


## Carte de héros (liste de sélection) : même cadre sobre que les boutons ; choisi = barre ivoire à gauche, fond plus
## clair, filet plus net.
static func hero_card(state: String) -> StyleBox:
	var b := _sober_box(20, 8)
	b.content_margin_right = 12
	match state:
		"hover":
			b.border = Color(LINE, 0.45)
			b.fill_top = Color(0.09, 0.095, 0.11, 0.9)
		"pressed":
			b.border = Color(LINE, 0.7)
			b.fill_top = Color(0.13, 0.135, 0.15, 0.94)
			b.fill_bottom = Color(0.07, 0.075, 0.085, 0.94)
			b.bar_side = 1
			b.bar_width = 3.0
		"focus":
			b.fill_top = Color(0, 0, 0, 0)
			b.fill_bottom = Color(0, 0, 0, 0)
			b.border = Color(LINE, 0.8)
			b.inner_light = 0.0
			b.bar_side = 1
	return b


## Panneau : verre sombre mat, filet fin, reflet discret sous le bord haut (refonte du 2026-12-14 : plus d'arc ni
## d'étoile ; `ornament` est ignoré). `corner` est plafonné à 4 px : cadres droits.
static func celeste_panel(_ornament := true, corner := 14.0, pad := 24) -> StyleBox:
	var b := CelesteBox.new()
	b.kind = CelesteBox.Kind.PANEL
	b.radius = minf(corner, 4.0)
	b.chamfer = 0.0
	b.ornament = false
	b.fill_top = Color(0.045, 0.05, 0.06, 0.92)
	b.fill_bottom = Color(0.022, 0.025, 0.032, 0.94)
	b.border = Color(LINE, 0.16)
	b.border_width = 1.0
	b.inner_light = 0.05
	b.set_content_margin_all(pad)
	return b


## Onglet : pas de cadre ; choisi = trait ivoire de 2 px dessous, survolé = trait discret.
## Ex. `tab.add_theme_stylebox_override("normal", UiTheme.tab_style(false))`.
static func tab_style(selected: bool, hovered := false, pad_x := 22) -> StyleBox:
	var b := CelesteBox.new()
	b.kind = CelesteBox.Kind.PANEL
	b.radius = 0.0
	b.fill_top = Color(0, 0, 0, 0)
	b.fill_bottom = Color(0, 0, 0, 0)
	b.border = Color(0, 0, 0, 0)
	b.bar_side = 3
	b.bar_width = 2.0
	b.bar_color = Color(IVORY, 0.95) if selected else Color(LINE, 0.3 if hovered else 0.0)
	b.content_margin_left = pad_x
	b.content_margin_right = pad_x
	b.content_margin_top = 8
	b.content_margin_bottom = 10
	return b


## Cadre commun des boutons et cartes sobres : rectangle à coins de 3 px, verre sombre, filet ivoire à 22 %, reflet
## du bord haut ; la barre d'accent (gauche, ivoire) n'est posée que par les états actifs.
static func _sober_box(pad_x: int, pad_y: int) -> CelesteBox:
	var b := CelesteBox.new()
	b.kind = CelesteBox.Kind.PANEL
	b.radius = 3.0
	b.chamfer = 0.0
	b.ornament = false
	b.fill_top = Color(0.065, 0.07, 0.08, 0.82)
	b.fill_bottom = Color(0.035, 0.038, 0.045, 0.84)
	b.border = Color(LINE, 0.22)
	b.border_width = 1.0
	b.inner_light = 0.05
	b.bar_side = 0
	b.bar_width = 2.0
	b.bar_color = Color(IVORY, 0.92)
	b.content_margin_left = pad_x
	b.content_margin_right = pad_x
	b.content_margin_top = pad_y
	b.content_margin_bottom = pad_y
	return b


## Cadre unique du HUD de combat (audit visuel du 2026-12-03, axe 6 : « un seul style de cadre ») : compteurs de coin,
## offres en attente, alliés, mutateurs, annonces, sauvegarde et aide des touches. Style nouveau : plaque `CelestePlate`
## (même fond à 88 %, même filet ivoire, même étoile d'angle) ; `side` 0 = carte à coins coupés, -1 = plaque de coin
## gauche, 1 = plaque de coin droit (fond qui s'estompe vers le centre de l'écran) ; `accent` teinte l'étoile et le
## liseré (cyan par défaut, or pour une récompense, couleur du joueur en coop). Style classique : la petite plaque PNG.
## Exemple : panel.add_theme_stylebox_override("panel", UiTheme.hud_plate(0, UiTheme.GOLD))
static func hud_plate(side := 0, accent := ACCENT, pad_x := 18, pad_y := 8) -> StyleBox:
	if not is_celeste():
		return _plate("btn_normal", 46, 20, pad_x, pad_y)
	var variant := CelestePlate.Variant.CARD
	if side < 0:
		variant = CelestePlate.Variant.LEFT
	elif side > 0:
		variant = CelestePlate.Variant.RIGHT
	var p := CelestePlate.make(variant, pad_x, pad_y)
	p.set("accent", hud_line if accent == ACCENT else accent)
	p.set("fill_alpha", HUD_PLATE_ALPHA)
	return p


## Éclat d'obsidienne fêlé de cyan (plaques du HUD de combat, planche ui_hud_faille_organique_v1). `seed` change la
## forme des bords et des fêlures : un par plaque pour qu'elles ne se ressemblent pas.
## Bandeau d'une entrée de l'accueil (style nouveau, refonte AAA du 2026-12-10) : rien au repos ni au survol (le survol
## déplace le focus) ; au focus, bande acier pâle ancrée à gauche qui s'estompe vers la droite, filets haut et bas,
## losange ivoire à gauche (`small` : filet vertical à gauche à la place) ; appuyé : bande plus pleine.
static func menu_strip(state: String, pad_y := 16, small := false) -> StyleBox:
	var b := CelesteBox.new()
	b.kind = CelesteBox.Kind.STRIP
	b.strip_left = true
	b.content_margin_left = 16 if small else 42
	b.content_margin_right = 24
	b.content_margin_top = pad_y * 0.55
	b.content_margin_bottom = pad_y * 0.55
	b.fill_top = Color(0, 0, 0, 0)
	b.border = Color(0, 0, 0, 0)
	match state:
		"focus":
			b.fill_top = Color(MENU_ACTIVE, 0.1 if small else 0.16)
			b.border = Color(MENU_LINE, 0.7)
			b.left_bar = 2.0
		"pressed", "hover_pressed":
			b.fill_top = Color(MENU_ACTIVE, 0.2 if small else 0.3)
			b.border = Color(MENU_LINE, 1.0)
			b.left_bar = 3.0
	b.ornament = false
	b.ornament_color = Color(IVORY, 0.95)
	return b


## Taille d'un grand titre posé par un écran : Cinzel est plus large que Pirata One, pour laquelle les tailles des
## écrans ont été écrites ; ses titres sont donc ramenés à ~75 % pour tenir sur la même largeur, dans les deux styles
## (même typographie depuis le 2026-12-02). Ex. `l.add_theme_font_size_override("font_size", UiTheme.heading_size(64))`.
static func heading_size(px: int) -> int:
	return int(round(px * 0.75))


static func faille_plate(_seed := 1, pad_x := 18, pad_y := 8) -> StyleBox:
	# Refonte du 2026-12-14 : plus d'éclat ébréché ni de filet cyan ; petite plaque droite en verre sombre.
	var b := celeste_panel(false, 3.0, 0) as CelesteBox
	b.fill_top = Color(0.04, 0.045, 0.055, HUD_PLATE_ALPHA)
	b.fill_bottom = Color(0.022, 0.025, 0.032, HUD_PLATE_ALPHA)
	b.content_margin_left = pad_x
	b.content_margin_right = pad_x
	b.content_margin_top = pad_y
	b.content_margin_bottom = pad_y
	return b


## Remplissage de barre aux extrémités en pointe (vie, XP, jauges) ; changer `bg_color` pour recolorer.
static func bar_fill(color: Color) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = color
	if is_celeste():
		# Céleste : barre nette aux angles à peine adoucis, liseré clair en haut, léger halo de sa couleur
		sb.set_corner_radius_all(2)
		sb.border_color = Color(1, 1, 1, 0.35)
		sb.border_width_top = 1
		sb.shadow_color = Color(color, 0.35)
		sb.shadow_size = 3
		sb.anti_aliasing_size = 0.6
		return sb
	sb.corner_detail = 1
	sb.set_corner_radius_all(64)
	sb.border_color = Color(1, 1, 1, 0.28)
	sb.border_width_top = 1
	sb.anti_aliasing_size = 0.6
	return sb


## Bouton étroit (plusieurs côte à côte dans une colonne) : mêmes éclats que les autres boutons, marges du texte
## réduites à `pad_x` pour que « Cauchemar » tienne dans un tiers de colonne.
static func compact_button(b: Button, pad_x := 10) -> void:
	if is_celeste():
		for state in ["normal", "hover", "pressed", "disabled", "focus"]:
			b.add_theme_stylebox_override(state, celeste_button(state, maxi(pad_x, 12), false))
		b.add_theme_stylebox_override("hover_pressed", celeste_button("pressed", maxi(pad_x, 12), false))
		return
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
	if is_celeste():
		sb.bg_color = Color(0.015, 0.02, 0.03, 0.85)
		sb.border_color = Color(0.86, 0.9, 0.95, 0.2)
		sb.set_border_width_all(1)
		sb.set_corner_radius_all(2)
		sb.anti_aliasing_size = 0.6
		return sb
	sb.bg_color = Color(INK, 0.82)
	sb.corner_detail = 1
	sb.set_corner_radius_all(64)
	sb.border_color = Color(TEXT_DIM, 0.35)
	sb.set_border_width_all(1)
	sb.anti_aliasing_size = 0.6
	return sb


## Style d'une carte d'objet : éclat de verre entier (non découpé) teinté par la couleur de rareté ; `hover` = plus vif.
static func card_style(rarity := Color.WHITE, hover := false) -> StyleBox:
	if is_celeste():
		# Refonte du 2026-12-14 : carte droite en verre sombre, barre de la couleur de rareté en haut, filet à sa
		# couleur ; survol = filet plus net et fond un peu plus clair, sans halo. La rareté se lit aussi par le
		# libellé (levelup_card.gd).
		var b := CelesteBox.new()
		b.kind = CelesteBox.Kind.PANEL
		b.radius = 3.0
		b.ornament = false
		b.fill_top = Color(0.055, 0.06, 0.07, 0.94).lerp(Color(rarity, 0.94), 0.05)
		b.fill_bottom = Color(0.025, 0.028, 0.035, 0.96)
		if hover:
			b.fill_top = b.fill_top.lightened(0.06)
		b.border = Color(Color.WHITE.lerp(rarity, 0.7), 0.8 if hover else 0.3)
		b.border_width = 1.5 if hover else 1.0
		b.inner_light = 0.05
		b.bar_side = 2
		b.bar_width = 3.0
		b.bar_color = Color(rarity, 0.95)
		b.set_content_margin_all(18)
		return b
	var sb := StyleBoxTexture.new()
	sb.texture = CARD_TEXTURE
	var tint := Color.WHITE.lerp(rarity, 0.6)
	sb.modulate_color = Color(tint.r * 1.6, tint.g * 1.6, tint.b * 1.6) if hover else tint
	return sb


## Police des titres (Cinzel) : grands titres, noms de boss, annonces. Ex. `l.add_theme_font_override("font",
## UiTheme.title_font())`. Textes courts seulement : ses minuscules sont des petites capitales, larges.
static func title_font() -> Font:
	return UiFonts.title()


## Police des libellés courts (Cinzel demi-gras) : onglets, touches, intitulés ; pas pour un bouton long.
## Ex. `button.add_theme_font_override("font", UiTheme.tech_font())`.
static func tech_font() -> Font:
	return UiFonts.tech()


## Police des chiffres (Inter, chiffres tous de même largeur) : dégâts, ressources, chronomètre, compteurs.
## Ex. `label.add_theme_font_override("font", UiTheme.number_font())` : le nombre ne « danse » pas quand il change.
static func number_font() -> Font:
	return UiFonts.celeste_number() if is_celeste() else UiFonts.number()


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
static func _line_box(bg: Color, border: Color, pad: int, corner := 6) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.set_border_width_all(1)
	sb.corner_detail = 1 if corner <= 6 else 6
	sb.set_corner_radius_all(corner)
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

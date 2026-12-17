extends Control
## Écran de fin de partie (GDD HUD de combat R7, CA-08), refait le 2026-12-10 d'après la maquette validée par Juan
## David (`/mnt/project-files/ecran-victoire/maquette-victoire-v1.png`, retour : « pas récompensant, pas satisfaisant ») :
## - en-tête : accroche (boss final terrassé, ou cause de la défaite en rouge), grand titre or qui « tombe » avec un
##   flash, filet, ligne de contexte (héros, carte, vague, niveau) ;
## - colonne gauche : Bilan en tuiles (dégâts en grand, temps, éliminations, boss vaincus ; les chiffres défilent) puis
##   Maîtrise (gain de PM, objectifs un par un, barre de rang qui montre le gain) ;
## - colonne droite : objets décisifs en cartes avec leur emblème, puis d'où viennent les dégâts ;
## - boutons « Rejouer » (Entrée / A, focus par défaut) et « Retour au hub » (Échap / B).
## Le texte vient de `combat_hud_model.end_summary()` et `end_screen_model.gd`. Il n'agit sur le jeu que par ses deux
## signaux (le HUD relance la scène ou retourne au hub). L'entrée animée se règle dans `hud.json > end_screen_anim` ;
## un appui pendant l'entrée la termine d'un coup (il ne déclenche aucun bouton).
## Exemple : `var s := HudEndScreen.new(); hud.add_child(s); s.show_summary(Model.end_summary(false, "time", 754.0, 120, 9, 7))`
##
## Verrou : les boutons ne répondent qu'après `lock` secondes, puis seulement quand le joueur a cessé d'appuyer pendant
## `lock_quiet` secondes, et au plus tard après `lock_max` secondes (`hud.json` > `end_screen_lock*`). Saut et
## « valider » partagent la même touche (Espace, bouton A) : sans ce verrou, un appui lancé en plein combat relançait la
## partie avant qu'on ait vu le bilan. `start_delay` : secondes d'attente avant l'apparition (temps fort de la victoire).

signal replay_requested
signal hub_requested

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const EndModel := preload("res://src/ui/end_screen_model.gd")
const Parts := preload("res://src/ui/end_screen_parts.gd")
const MetaEndPanel := preload("res://src/ui/meta_end_panel.gd")
const EndRecapPanel := preload("res://src/ui/end_recap_panel.gd")
## Rouge de la cause d'une défaite (art bible : rouge = danger corps à corps / défaite), or d'une victoire.
const DEFEAT_COLOR := Color("#e0331f")
## Taille de référence de la mise en page (mise à l'échelle de la fenêtre, proportions gardées).
const BASE := Vector2(1920, 1080)

var title_label: Label
## Accroche au-dessus du titre (« BOSS FINAL TERRASSÉ · LE CONTREMAÎTRE »), cachée sans boss.
var kicker_label: Label
var cause_label: Label
var subtitle_label: Label
## Bilan en texte (une ligne par statistique) : lecture d'écran et tests ; jamais affiché, les tuiles le montrent.
var lines_label: Label
## Bloc « Maîtrise » (PM, objectifs, rang, déblocages — GDD Méta-progression) ; caché sans bilan.
var meta_panel: VBoxContainer
## Récapitulatif (objets décisifs, dégâts par source), colonne de droite ; caché sans dégât mesuré.
var recap_panel: VBoxContainer
var replay_button: Button
var hub_button: Button

## Verrou, en secondes : durée minimale, calme exigé après le dernier appui, durée maximale (posés par le HUD).
var lock := 0.8
var lock_quiet := 0.35
var lock_max := 2.5
## Attente avant l'apparition (secondes réelles) : la mort du boss se joue d'abord (`hud.json > victory_beat_s`).
var start_delay := 0.0
## Illustration de fin posée par le HUD derrière l'écran : son fondu suit l'horloge de l'entrée (`backdrop_s`).
var backdrop: CanvasItem
## Minutage de l'entrée (`hud.json > end_screen_anim`) ; vide = valeurs par défaut des modèles.
var anim: Dictionary = {}
## Mise en page : « full » (titre centré, deux colonnes, illustration derrière) ou « hero » (moment héros 3D de la
## victoire, 2026-12-11 : titre et bilan à gauche, objets décisifs en bas à droite, le héros au centre ; les dégâts par
## source passent derrière « Détails »). À poser avant l'ajout à l'arbre.
var layout := "full"
## Mode photosensible : pas de flash d'or.
var photosensitive := false
## Vrai dès que les boutons répondent.
var unlocked := false
## Vrai dès qu'une demande est partie : une seule par écran, les appuis suivants sont ignorés.
var answered := false

var _shown_ms := -1
var _last_press_ms := -1
var _skip := 0.0
var _won := false
var _settled := false
var _stage: Control
var _flash: ColorRect
var _glow: TextureRect
var _head: VBoxContainer
var _rule: Control
var _left: VBoxContainer
var _right: VBoxContainer
var _tiles_box: VBoxContainer
var _tiles: Array = []   # [{label: Label, value: float, kind: String}]
var _me_label: Label
var _buttons: HBoxContainer
var _unlock: PanelContainer
var _unlock_label: Label
var _details_button: Button
var _left_x := 84.0
var _right_x := BASE.x - 84.0 - 600.0
## Bas de la colonne de droite en mise en page « hero » (elle grandit vers le haut quand les détails s'ouvrent).
var _right_bottom := 0.0


func _ready() -> void:
	name = "EndScreen"
	process_mode = Node.PROCESS_MODE_ALWAYS
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_STOP
	_add_shade()
	_stage = Control.new()
	_stage.name = "Stage"
	_stage.size = BASE
	_stage.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_stage)
	_glow = TextureRect.new()
	_glow.texture = _radial(Color(UiThemeScript.GOLD, 0.30))
	_glow.position = Vector2(BASE.x / 2.0 - 520.0, -140.0)
	_glow.size = Vector2(1040, 700)
	_glow.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_glow.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(_glow)
	_build_head()
	_left = _column(Vector2(84, 330))
	Parts.section(_left, tr("end.section_summary"))
	_tiles_box = VBoxContainer.new()
	# Écarts serrés (2026-12-14) : Source Sans 3 a des lignes plus hautes que Barlow ; la colonne ne monte plus sur le titre
	_tiles_box.add_theme_constant_override("separation", 6)
	_tiles_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_left.add_child(_tiles_box)
	_me_label = Parts.label(_left, 19, UiThemeScript.TEXT_DIM)
	_me_label.visible = false
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(0, 6)
	_left.add_child(gap)
	meta_panel = MetaEndPanel.new()
	_left.add_child(meta_panel)
	_right = _column(Vector2(BASE.x - 84 - 600, 330))
	recap_panel = EndRecapPanel.new()
	_right.add_child(recap_panel)
	_build_buttons()
	_build_unlock()
	if layout == "hero":
		_apply_hero_layout()
	_flash = ColorRect.new()
	_flash.color = Color(1.0, 0.86, 0.45, 0.0)
	_flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var add := CanvasItemMaterial.new()
	add.blend_mode = CanvasItemMaterial.BLEND_MODE_ADD
	_flash.material = add
	add_child(_flash)
	_flash.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	lines_label = Label.new()
	lines_label.visible = false
	add_child(lines_label)
	resized.connect(_fit)
	_fit()
	visible = false


## Ombres de lecture : côtés assombris (les colonnes), haut et bas, centre laissé à l'illustration.
func _add_shade() -> void:
	if layout == "hero":
		_add_hero_shade()
		return
	for vertical: bool in [false, true]:
		var g := Gradient.new()
		var ink := UiThemeScript.INK
		if vertical:
			g.offsets = PackedFloat32Array([0.0, 0.26, 0.78, 1.0])
			g.colors = PackedColorArray([Color(ink, 0.85), Color(ink, 0.0), Color(ink, 0.0), Color(ink, 0.95)])
		else:
			g.offsets = PackedFloat32Array([0.0, 0.26, 0.40, 0.60, 0.74, 1.0])
			g.colors = PackedColorArray([Color(ink, 0.92), Color(ink, 0.75), Color(ink, 0.0), Color(ink, 0.0),
				Color(ink, 0.75), Color(ink, 0.92)])
		var tex := GradientTexture2D.new()
		tex.gradient = g
		tex.width = 4 if vertical else 256
		tex.height = 256 if vertical else 4
		tex.fill_to = Vector2(0, 1) if vertical else Vector2(1, 0)
		var r := TextureRect.new()
		r.texture = tex
		r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		r.stretch_mode = TextureRect.STRETCH_SCALE
		r.mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_child(r)
		r.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)


## Mise en page « hero » : la gauche s'assombrit pour le texte, le bas pour les boutons, le héros reste à nu.
func _add_hero_shade() -> void:
	var ink := UiThemeScript.INK
	for spec: Array in [[false, [0.0, 0.22, 0.42, 0.60, 0.80, 1.0], [0.9, 0.78, 0.35, 0.0, 0.25, 0.7]],
			[true, [0.0, 0.18, 0.70, 1.0], [0.55, 0.0, 0.0, 0.85]]]:
		var g := Gradient.new()
		g.offsets = PackedFloat32Array(spec[1])
		var colors := PackedColorArray()
		for a: float in spec[2]:
			colors.append(Color(ink, a))
		g.colors = colors
		var tex := GradientTexture2D.new()
		tex.gradient = g
		tex.width = 4 if spec[0] else 256
		tex.height = 256 if spec[0] else 4
		tex.fill_to = Vector2(0, 1) if spec[0] else Vector2(1, 0)
		var r := TextureRect.new()
		r.texture = tex
		r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		r.stretch_mode = TextureRect.STRETCH_SCALE
		r.mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_child(r)
		r.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)


## Mise en page « hero » : en-tête aligné à gauche, colonne gauche sous le titre, objets décisifs en bas à droite
## (sans les dégâts par source, ouverts par « Détails »), boutons en bas à gauche.
func _apply_hero_layout() -> void:
	_left_x = 96.0
	_head.position = Vector2(_left_x, 40)
	_head.size = Vector2(900, 280)
	for l: Label in [kicker_label, title_label, cause_label, subtitle_label]:
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	title_label.add_theme_font_size_override("font_size", 132)
	_rule.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	_glow.position = Vector2(-380, -260)
	_glow.size = Vector2(1300, 780)
	_left.position = Vector2(_left_x, 318)
	_right_x = BASE.x - 96.0 - 560.0
	_right.size = Vector2(560, 0)
	_right.custom_minimum_size = Vector2(560, 0)
	_right_bottom = BASE.y - 132.0
	recap_panel.set("show_sources", false)
	meta_panel.set("compact", true)
	recap_panel.set("reason_width", 330)
	_buttons.alignment = BoxContainer.ALIGNMENT_BEGIN
	_buttons.position = Vector2(_left_x, BASE.y - 28 - 62)
	_buttons.size = Vector2(BASE.x - 2.0 * _left_x, 62)
	_details_button = _button(tr("end.details"), tr("end.pad_details"), tr("end.key_details"), false)
	_details_button.custom_minimum_size = Vector2(330, 62)
	_details_button.pressed.connect(toggle_details)
	hub_button.focus_neighbor_right = hub_button.get_path_to(_details_button)
	_details_button.focus_neighbor_left = _details_button.get_path_to(hub_button)
	_unlock.position = Vector2(BASE.x - 96.0 - 552.0, BASE.y - 40 - 62)


## Ouvre ou ferme les dégâts par source (mise en page « hero »).
func toggle_details() -> void:
	if layout != "hero":
		return
	recap_panel.set("show_sources", not bool(recap_panel.get("show_sources")))
	_right.reset_size()
	_settled = false


static func _radial(color: Color) -> GradientTexture2D:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 1.0])
	g.colors = PackedColorArray([color, Color(color, 0.0)])
	var tex := GradientTexture2D.new()
	tex.gradient = g
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.45)
	tex.fill_to = Vector2(0.5, 0.0)
	tex.width = 256
	tex.height = 256
	return tex


func _build_head() -> void:
	_head = VBoxContainer.new()
	_head.alignment = BoxContainer.ALIGNMENT_BEGIN
	_head.add_theme_constant_override("separation", 0)
	_head.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_head.position = Vector2(0, 34)
	_head.size = Vector2(BASE.x, 280)
	_stage.add_child(_head)
	kicker_label = Parts.label(_head, 20, Parts.BRASS, Parts.spaced_font(9))
	kicker_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title_label = Label.new()
	title_label.theme_type_variation = &"TitleLabel"
	title_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title_label.add_theme_font_size_override("font_size", 150)
	title_label.add_theme_color_override("font_color", UiThemeScript.TEXT)
	title_label.add_theme_color_override("font_outline_color", Color(0.18, 0.10, 0.02))
	title_label.add_theme_constant_override("outline_size", 4)
	title_label.add_theme_constant_override("shadow_offset_y", 0)
	title_label.add_theme_constant_override("shadow_outline_size", 26)
	title_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_head.add_child(title_label)
	_rule = Parts.TitleRule.new()
	_rule.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	_head.add_child(_rule)
	cause_label = Parts.label(_head, 30, DEFEAT_COLOR, UiThemeScript.title_font())
	cause_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(0, 8)
	_head.add_child(gap)
	subtitle_label = Parts.label(_head, 21, Color8(174, 184, 194))
	subtitle_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER


func _column(at: Vector2) -> VBoxContainer:
	var col := VBoxContainer.new()
	col.position = at
	col.size = Vector2(600, 0)
	col.custom_minimum_size = Vector2(600, 0)
	col.add_theme_constant_override("separation", 14)
	col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.add_child(col)
	return col


func _build_buttons() -> void:
	_buttons = HBoxContainer.new()
	_buttons.alignment = BoxContainer.ALIGNMENT_CENTER
	_buttons.add_theme_constant_override("separation", 28)
	_buttons.position = Vector2(0, BASE.y - 28 - 62)
	_buttons.size = Vector2(BASE.x, 62)
	_stage.add_child(_buttons)
	replay_button = _button(tr("end.replay"), tr("end.pad_replay"), tr("end.key_replay"), true)
	replay_button.pressed.connect(_request_replay)
	hub_button = _button(tr("end.hub"), tr("end.pad_hub"), tr("end.key_hub"), false)
	hub_button.pressed.connect(_request_hub)
	replay_button.focus_neighbor_right = replay_button.get_path_to(hub_button)
	hub_button.focus_neighbor_left = hub_button.get_path_to(replay_button)


## Bandeau « Débloqué : … » au centre, au-dessus des boutons (une ligne, coupée proprement si elle est trop longue).
func _build_unlock() -> void:
	_unlock = PanelContainer.new()
	_unlock.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var sb := Parts.tile_box(UiThemeScript.GOLD, 26)
	sb.set_border_width_all(1)
	sb.border_color = Color(UiThemeScript.GOLD, 0.6)
	sb.bg_color = Color(0.03, 0.05, 0.07, 0.82)
	_unlock.add_theme_stylebox_override("panel", sb)
	_unlock_label = Parts.label(_unlock, 20, UiThemeScript.GOLD, UiThemeScript.title_font())
	_unlock_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_unlock_label.clip_text = true
	_unlock_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_unlock_label.custom_minimum_size = Vector2(500, 0)
	_unlock.position = Vector2(BASE.x / 2.0 - 276.0, BASE.y - 40 - 62 - 76)
	_unlock.size = Vector2(552, 52)
	_unlock.visible = false
	_stage.add_child(_unlock)


## Bouton-pilule : touche de manette à gauche, texte au centre, touche du clavier à droite.
func _button(text: String, pad: String, key: String, primary: bool) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(380, 62)
	b.add_theme_font_size_override("font_size", 23)
	b.disabled = true   # verrou : activé par `_refresh` une fois l'écran apparu et le joueur calme
	for state: String in ["normal", "hover", "pressed", "disabled", "focus"]:
		b.add_theme_stylebox_override(state, _pill(state, primary))
	b.add_theme_color_override("font_disabled_color", Color(UiThemeScript.TEXT, 0.75))
	_buttons.add_child(b)
	var left := Parts.keycap(pad, true)
	b.add_child(left)
	left.set_anchors_and_offsets_preset(Control.PRESET_CENTER_LEFT)
	left.position = Vector2(16, 14)
	var right := Parts.keycap(key, false)
	b.add_child(right)
	right.set_anchors_preset(Control.PRESET_CENTER_RIGHT)
	right.position = Vector2(b.custom_minimum_size.x - 16 - 84, 16)
	right.custom_minimum_size = Vector2(84, 30)
	return b


static func _pill(state: String, primary: bool) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.set_corner_radius_all(31)
	sb.set_border_width_all(2)
	sb.content_margin_left = 64
	sb.content_margin_right = 110
	var gold := UiThemeScript.GOLD
	var lit := state in ["hover", "focus", "pressed"] or (primary and state == "normal")
	sb.bg_color = Color(gold, 0.16) if lit else Color(0.03, 0.05, 0.07, 0.78)
	sb.border_color = gold if lit else Color(UiThemeScript.TEXT, 0.35)
	if state == "focus":
		# Focus clavier / manette : liseré clair propre à ces boutons, distinct du survol, lisible sans la couleur
		sb.draw_center = false
		sb.border_color = UiThemeScript.TEXT
		sb.set_expand_margin_all(4.0)
		sb.set_corner_radius_all(35)
	if lit and state != "focus":
		sb.shadow_color = Color(gold, 0.3)
		sb.shadow_size = 14
	return sb


## Mise à l'échelle de la scène de référence 1920×1080 dans la fenêtre (centrée, proportions gardées).
func _fit() -> void:
	if _stage == null:
		return
	var k := minf(size.x / BASE.x, size.y / BASE.y) if size.x > 0.0 and size.y > 0.0 else 1.0
	_stage.scale = Vector2(k, k)
	_stage.position = (size - BASE * k) / 2.0


## Affiche le bilan `summary` = {title, cause, lines} et donne le focus à « Rejouer ». Champs facultatifs posés par le
## HUD : `won`, `kicker`, `subtitle`, `tiles` (`EndScreenModel.tiles`), `me_line`.
func show_summary(summary: Dictionary) -> void:
	title_label.text = str(summary.get("title", ""))
	var cause := str(summary.get("cause", ""))
	cause_label.text = cause
	cause_label.visible = cause != ""
	_won = bool(summary.get("won", cause == ""))
	var color := UiThemeScript.GOLD if _won else DEFEAT_COLOR
	title_label.add_theme_color_override("font_color", UiThemeScript.GOLD if cause == "" else UiThemeScript.TEXT)
	title_label.add_theme_color_override("font_shadow_color", Color(color, 0.5 if _won else 0.35))
	_rule.set("color", color)
	_glow.modulate = Color.WHITE if _won else Color(1.0, 0.35, 0.3, 0.7)
	kicker_label.text = str(summary.get("kicker", ""))
	kicker_label.visible = kicker_label.text != ""
	subtitle_label.text = str(summary.get("subtitle", ""))
	subtitle_label.visible = subtitle_label.text != ""
	lines_label.text = "\n".join(summary.get("lines", []))
	_build_tiles(summary.get("tiles", []))
	_me_label.text = str(summary.get("me_line", ""))
	_me_label.visible = _me_label.text != ""
	visible = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_shown_ms = Time.get_ticks_msec()
	_restart()
	_refresh()


func _build_tiles(tiles: Array) -> void:
	for c in _tiles_box.get_children():
		_tiles_box.remove_child(c)
		c.queue_free()
	_tiles.clear()
	var big: Dictionary = {}
	var small: Array = []
	var time: Dictionary = {}
	for t: Dictionary in tiles:
		if bool(t.get("big", false)) and big.is_empty():
			big = t
		elif str(t.get("kind", "")) == "clock" and time.is_empty():
			time = t
		else:
			small.append(t)
	if not big.is_empty():
		var panel := _tile_panel(UiThemeScript.GOLD)
		_tiles_box.add_child(panel)
		var row := HBoxContainer.new()
		row.mouse_filter = Control.MOUSE_FILTER_IGNORE
		panel.add_child(row)
		_tile_content(row, big, 58, Parts.GOLD_LIGHT, true)
		if not time.is_empty():
			var right := _tile_content(row, time, 44, Color.WHITE, false)
			right.size_flags_horizontal = Control.SIZE_SHRINK_END
			for c: Node in right.get_children():
				(c as Label).horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
			time = {}
	if not time.is_empty():
		small.push_front(time)
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 12)
	grid.add_theme_constant_override("v_separation", 12)
	grid.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_tiles_box.add_child(grid)
	for t: Dictionary in small:
		var panel := _tile_panel(Color(UiThemeScript.GOLD, 0.75))
		panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		grid.add_child(panel)
		_tile_content(panel, t, 44, Color.WHITE, false)


func _tile_panel(accent: Color) -> PanelContainer:
	var p := PanelContainer.new()
	p.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var sb := Parts.tile_box(accent)
	if layout == "hero":
		sb.draw_center = false   # moment héros : chiffres posés sur l'ombre, sans plaque (seul le filet d'accent reste)
	p.add_theme_stylebox_override("panel", sb)
	return p


## Contenu d'une tuile : libellé en petites capitales au-dessus (grande tuile) ou au-dessous (petites), valeur en grand.
func _tile_content(parent: Control, t: Dictionary, px: int, color: Color, label_first: bool) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 0)
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(box)
	var caption := Label.new()
	caption.text = str(t.get("label", "")).to_upper()
	caption.add_theme_font_size_override("font_size", 18)
	caption.add_theme_font_override("font", Parts.spaced_font(2, UiThemeScript.body_font()))
	caption.add_theme_color_override("font_color", UiThemeScript.TEXT_DIM)
	caption.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var value := Label.new()
	value.add_theme_font_size_override("font_size", px)
	value.add_theme_font_override("font", UiThemeScript.number_font())
	value.add_theme_color_override("font_color", color)
	value.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.8))
	value.add_theme_constant_override("outline_size", 3)
	value.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if label_first:
		box.add_child(caption)
		box.add_child(value)
	else:
		box.add_child(value)
		box.add_child(caption)
	_tiles.append({"label": value, "value": float(t.get("value", 0)), "kind": str(t.get("kind", "number"))})
	return box


## Affiche le bilan de méta-progression de la partie (`ProfileService.last_meta_report`) sous le bilan de combat.
func show_meta(report: Dictionary) -> void:
	meta_panel.call("show_report", report)
	# Le déblocage passe au centre, au-dessus des boutons : dans la colonne il débordait sur « Rejouer »
	var banner: Label = meta_panel.get("banner_label")
	_unlock_label.text = banner.text
	_unlock.visible = meta_panel.visible and banner.text != ""
	banner.visible = false
	_restart()


## Affiche le récapitulatif de la partie (`EndRecapModel.build`) à droite du bilan ; `accent` = couleur du héros,
## `rarities` = `loot_items.json > rarities`, `layout` = `hud.json > end_recap` (largeurs `bar_width`, `name_width`,
## `percent_width`, `reason_width`).
func show_recap(recap: Dictionary, accent: Color, rarities: Dictionary, layout: Dictionary = {}) -> void:
	for key: String in ["bar_width", "name_width", "percent_width", "reason_width"]:
		if layout.has(key):
			recap_panel.set(key, int(layout[key]))
	if anim.has("source_keep"):
		recap_panel.set("source_keep", int(anim["source_keep"]))
	recap_panel.call("show_recap", recap, accent, rarities)
	_restart()


## Relance l'entrée et pose tout de suite son état courant : sans cela, l'image qui suit l'ajout de l'écran montrait
## le contenu complet (alpha 1 par défaut) par-dessus le combat, avant le premier `_process`.
func _restart() -> void:
	_settled = false
	if _shown_ms >= 0:
		_animate(anim_time())


## Secondes écoulées depuis l'apparition (après `start_delay`), en temps réel (insensible à la pause et au ralenti) ;
## négatif pendant l'attente.
func age() -> float:
	return -INF if _shown_ms < 0 else float(Time.get_ticks_msec() - _shown_ms) / 1000.0 - start_delay


## Secondes depuis le dernier appui reçu pendant le verrou (INF si aucun).
func since_press() -> float:
	return INF if _last_press_ms < 0 else float(Time.get_ticks_msec() - _last_press_ms) / 1000.0


## Temps de l'entrée animée : l'âge, avancé d'un coup si le joueur a passé l'entrée.
func anim_time() -> float:
	return age() + _skip


## Durée totale de l'entrée (secondes).
func intro_length() -> float:
	var t := float(anim.get("buttons_at", 0.6)) + float(anim.get("buttons_s", 0.4))
	t = maxf(t, float(anim.get("count_at", 0.75)) + float(anim.get("count_s", 1.1)))
	t = maxf(t, float(anim.get("bars_at", 1.3)) + float(anim.get("bars_s", 0.8)))
	t = maxf(t, float(anim.get("items_at", 0.9)) + float(anim.get("items_gap", 0.14)) * 3.0 + float(anim.get("items_s", 0.4)))
	return maxf(t, float(meta_panel.call("end_time", anim)))


func _process(_delta: float) -> void:
	if _shown_ms < 0:
		return
	if not _settled:
		_animate(anim_time())
	if not unlocked:
		_refresh()


## Pose chaque élément de l'entrée au temps `t` (secondes depuis l'apparition).
func _animate(t: float) -> void:
	modulate.a = 0.0 if t < 0.0 else 1.0
	if is_instance_valid(backdrop):
		backdrop.modulate.a = EndModel.step(t, 0.0, float(anim.get("backdrop_s", 0.8))) if t >= 0.0 else 0.0
	if t < 0.0:
		return
	var title_s := float(anim.get("title_s", 0.45))
	title_label.pivot_offset = title_label.size / 2.0
	var k := EndModel.slam_scale(t, 0.0, title_s, float(anim.get("title_from", 1.6)))
	title_label.scale = Vector2(k, k)
	title_label.modulate.a = EndModel.step(t, 0.0, title_s * 0.5)
	var f := 0.0 if photosensitive or not _won else EndModel.flash(t, float(anim.get("flash_at", 0.12)),
		float(anim.get("flash_s", 0.7)))
	_flash.color.a = f * float(anim.get("flash_alpha", 0.45))
	var head := EndModel.step(t, float(anim.get("head_at", 0.35)), float(anim.get("head_s", 0.4)))
	for c: CanvasItem in [kicker_label, _rule, cause_label, subtitle_label]:
		c.modulate.a = head
	_glow.self_modulate.a = EndModel.step(t, 0.0, 0.6)
	var slide := float(anim.get("slide_px", 60.0))
	var col_s := float(anim.get("col_s", 0.45))
	var lk := EndModel.step(t, float(anim.get("left_at", 0.6)), col_s)
	_left.modulate.a = lk
	_left.position.x = _left_x - slide * (1.0 - lk)
	var rk := EndModel.step(t, float(anim.get("right_at", 0.75)), col_s)
	_right.modulate.a = rk
	_right.position.x = _right_x + slide * (1.0 - rk)
	if layout == "hero":
		_right.reset_size()
		_right.position.y = _right_bottom - _right.size.y
		# La colonne de gauche ne descend jamais sur les boutons : elle remonte si son contenu grandit (police, langue).
		_left.reset_size()
		_left.position.y = minf(318.0, _buttons.position.y - 24.0 - _left.size.y)
	var count_at := float(anim.get("count_at", 0.75))
	var count_s := float(anim.get("count_s", 1.1))
	for tile: Dictionary in _tiles:
		(tile["label"] as Label).text = EndModel.tile_text(str(tile["kind"]),
			EndModel.count(float(tile["value"]), t, count_at, count_s))
	meta_panel.call("animate", t, anim)
	recap_panel.call("animate", t, anim)
	_unlock.modulate.a = EndModel.step(t, float(meta_panel.call("end_time", anim)) - 0.3, 0.4)
	_buttons.modulate.a = EndModel.step(t, float(anim.get("buttons_at", 0.6)), float(anim.get("buttons_s", 0.4)))
	if t >= intro_length():
		_settled = true


## Déverrouillage : boutons actifs, focus sur « Rejouer ».
func _refresh() -> void:
	if age() < 0.0:
		return
	if not Model.end_buttons_unlocked(age(), since_press(), lock, lock_quiet, lock_max):
		return
	unlocked = true
	replay_button.disabled = false
	hub_button.disabled = false
	if _details_button != null:
		_details_button.disabled = false
	replay_button.grab_focus()


## Pendant le verrou, chaque appui (touche, bouton de manette, clic) le prolonge, sans être absorbé ; pendant l'entrée
## animée, il la termine d'un coup (on voit tout de suite le bilan complet).
func _input(event: InputEvent) -> void:
	if _shown_ms < 0 or not event.is_pressed() or event.is_echo():
		return
	if not (event is InputEventKey or event is InputEventJoypadButton or event is InputEventMouseButton \
			or event is InputEventAction):
		return
	if not _settled and age() >= 0.0:
		_skip = maxf(_skip, intro_length() - age())
	if not unlocked:
		_last_press_ms = Time.get_ticks_msec()


## Échap = Hub, une fois le verrou levé. Entrée est laissée au bouton qui a le focus.
func _unhandled_input(event: InputEvent) -> void:
	if visible and unlocked and not answered and event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		_request_hub()
	elif visible and unlocked and layout == "hero" and event.is_pressed() and not event.is_echo() and (
			(event is InputEventKey and (event as InputEventKey).keycode == KEY_TAB)
			or (event is InputEventJoypadButton and (event as InputEventJoypadButton).button_index == JOY_BUTTON_Y)):
		get_viewport().set_input_as_handled()
		toggle_details()


func _request_replay() -> void:
	if not unlocked or answered:
		return
	answered = true
	replay_requested.emit()


func _request_hub() -> void:
	if not unlocked or answered:
		return
	answered = true
	hub_requested.emit()

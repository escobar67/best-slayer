extends VBoxContainer
## Écran de crédits (accueil > Crédits) : polices, sons, musique, modèles et animations sous licence, puis le moteur.
## Les mentions exigées par une licence (CC BY, OFL, MIT, FreeType) s'affichent mot pour mot. « Licences du moteur »
## Licences complètes » déplie le texte entier des licences livrées avec le jeu (polices OFL, `license_files` de
## `credits.json`) puis de Godot et de ses composants tiers (lu dans le moteur), construit à la demande.
## Défilement : molette, flèches, croix ou stick gauche ; Échap / B ferme. Affichage seulement.

signal closed

const Model := preload("res://src/ui/credits_model.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const CelesteHeader := preload("res://src/ui/celeste_header.gd")
const Orn := preload("res://src/ui/celeste_ornament.gd")
## Vitesse de défilement à la manette ou aux flèches (pixels par seconde, axe à fond).
const SCROLL_SPEED := 1500.0
## Couleurs des lignes secondaires (rôle, licence, textes de licence) : assez claires sur le panneau translucide.
const SOFT := Color(0.84, 0.86, 0.91)
const DIM := Color(0.74, 0.77, 0.84)

var _scroll: ScrollContainer
var _list: VBoxContainer
var _engine_box: VBoxContainer
var _engine_button: Button
var _back: Button
var _data: Dictionary


func _ready() -> void:
	name = "CreditsScreen"
	process_mode = Node.PROCESS_MODE_ALWAYS
	add_to_group(&"ui_modal")
	custom_minimum_size = Vector2(1040, 820)
	add_theme_constant_override("separation", 12)
	_data = Model.load_data()
	for err: String in Model.validate(_data):
		push_warning("credits:" + err)
	if UiTheme.is_celeste():
		var header: Control = CelesteHeader.new()
		header.set("title_text", tr("credits.title"))
		header.set("subtitle_text", tr("credits.subtitle"))
		add_child(header)
	else:
		var title := Label.new()
		title.text = tr("credits.title").to_upper()
		title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		title.theme_type_variation = &"HeaderLabel"
		title.add_theme_font_size_override("font_size", 60)
		add_child(title)
	var panel := PanelContainer.new()
	panel.size_flags_vertical = Control.SIZE_EXPAND_FILL
	if UiTheme.is_celeste():
		panel.add_theme_stylebox_override("panel", UiTheme.celeste_panel(true, 14.0, 28))
	add_child(panel)
	_scroll = ScrollContainer.new()
	_scroll.name = "Scroll"
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_scroll.follow_focus = false
	panel.add_child(_scroll)
	_list = VBoxContainer.new()
	_list.name = "List"
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 6)
	_scroll.add_child(_list)
	for s: Variant in Model.sections(_data):
		_add_section(s as Dictionary)
	_engine_box = VBoxContainer.new()
	_engine_box.name = "EngineLicenses"
	_engine_box.visible = false
	_engine_box.add_theme_constant_override("separation", 6)
	_list.add_child(_engine_box)
	var hint := Label.new()
	hint.text = tr("credits.scroll_hint")
	hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	hint.add_theme_font_size_override("font_size", 18)
	hint.add_theme_color_override("font_color", DIM)
	add_child(hint)
	# Boutons sur une seule ligne : haut / bas restent libres pour faire défiler
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 16)
	add_child(row)
	_engine_button = _button(tr("credits.engine_show"), _toggle_engine)
	_engine_button.name = "EngineLicensesButton"
	row.add_child(_engine_button)
	_back = _button(tr("menu.back"), func() -> void: closed.emit())
	_back.name = "BackButton"
	row.add_child(_back)
	for b: Button in [_engine_button, _back]:
		b.focus_neighbor_top = b.get_path()
		b.focus_neighbor_bottom = b.get_path()


## Met le focus sur « Retour » et remonte en haut de la liste (ouverture depuis l'accueil).
func focus_first() -> void:
	_scroll.scroll_vertical = 0
	_back.grab_focus()


## Vrai quand le texte complet des licences du moteur est déplié.
func engine_licenses_shown() -> bool:
	return _engine_box.visible


func _process(delta: float) -> void:
	if not is_visible_in_tree():
		return
	var axis := Input.get_axis(&"ui_up", &"ui_down")
	if absf(axis) > 0.15:
		_scroll.scroll_vertical += int(axis * SCROLL_SPEED * delta)


func _unhandled_input(event: InputEvent) -> void:
	if not is_visible_in_tree():
		return
	if event.is_action_pressed(&"ui_cancel"):
		closed.emit()
		get_viewport().set_input_as_handled()


func _add_section(section: Dictionary) -> void:
	var heading := Label.new()
	heading.text = tr(str(section.get("title", "")))
	heading.theme_type_variation = &"TechLabel"
	heading.add_theme_font_size_override("font_size", 26)
	heading.add_theme_color_override("font_color", Orn.CYAN)
	if _list.get_child_count() > 0:
		heading.custom_minimum_size = Vector2(0, 54)
		heading.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	_list.add_child(heading)
	_list.add_child(_rule())
	for e: Variant in section.get("entries", []):
		if e is Dictionary:
			_add_entry(e as Dictionary)


func _add_entry(entry: Dictionary) -> void:
	var lines := Model.entry_lines(entry, tr("credits.license"))
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 1)
	box.add_child(_text(str(lines["title"]), 21, Orn.IVORY))
	if not str(lines["authors"]).is_empty():
		box.add_child(_text(str(lines["authors"]), 17, SOFT))
	if not str(lines["role"]).is_empty():
		box.add_child(_text(tr(str(lines["role"])), 18, SOFT))
	if not str(lines["license"]).is_empty():
		box.add_child(_text(str(lines["license"]), 17, DIM))
	if not str(lines["notice"]).is_empty():
		var notice := _text(str(lines["notice"]), 18, Color(0.9, 0.91, 0.94))
		notice.name = "Notice"
		box.add_child(notice)
	var margin := MarginContainer.new()
	margin.add_theme_constant_override("margin_left", 14)
	margin.add_theme_constant_override("margin_top", 8)
	margin.add_child(box)
	_list.add_child(margin)


func _toggle_engine() -> void:
	if _engine_box.get_child_count() == 0:
		_build_engine_licenses()
	_engine_box.visible = not _engine_box.visible
	_engine_button.text = tr("credits.engine_hide" if _engine_box.visible else "credits.engine_show")
	if _engine_box.visible:
		# amener le début du texte en haut de la zone visible, une fois la mise en page faite
		await get_tree().process_frame
		_scroll.scroll_vertical = int(_engine_box.position.y)


## Texte complet des licences du moteur (Godot, composants tiers, puis chaque licence en toutes lettres).
func _build_engine_licenses() -> void:
	var heading := Label.new()
	heading.text = tr("credits.engine_title")
	heading.theme_type_variation = &"TechLabel"
	heading.add_theme_font_size_override("font_size", 26)
	heading.add_theme_color_override("font_color", Orn.CYAN)
	heading.custom_minimum_size = Vector2(0, 54)
	heading.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	_engine_box.add_child(heading)
	_engine_box.add_child(_rule())
	for f: Dictionary in Model.license_files(_data):
		_engine_box.add_child(_text(str(f["title"]), 20, Orn.IVORY))
		_engine_box.add_child(_text(str(f["text"]), 16, DIM))
	_engine_box.add_child(_text(Engine.get_license_text().strip_edges(), 16, DIM))
	for c: Dictionary in Model.engine_components(Engine.get_copyright_info()):
		_engine_box.add_child(_text(str(c["name"]) + "  (" + str(c["licenses"]) + ")", 18, Orn.IVORY))
		_engine_box.add_child(_text(str(c["copyright"]), 16, DIM))
	for lic: Dictionary in Model.engine_license_texts(Engine.get_license_info()):
		_engine_box.add_child(_text(str(lic["id"]), 20, Orn.IVORY))
		_engine_box.add_child(_text(str(lic["text"]), 16, DIM))


func _text(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


func _rule() -> ColorRect:
	var r := ColorRect.new()
	r.color = Color(Orn.IVORY, 0.25)
	r.custom_minimum_size = Vector2(0, 1)
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return r


func _button(text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(440, 52)
	b.add_theme_font_size_override("font_size", 22)
	b.pressed.connect(action)
	return b

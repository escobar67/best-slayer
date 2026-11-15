extends "res://src/levels/hub/hub.gd"
## Tutoriel (GDD Tutoriel & accessibilité ; tâche de nuit du 2026-11-15) : l'atelier du hub (même monde, même héros,
## aucun dégât subi, ultime rechargé) transformé en terrain d'entraînement.
##   - plusieurs mannequins pour frapper et tester les combos (`training_dummy.gd`) ;
##   - panneau de touches (suit le remappage) et checklist commune à tous les héros (`tutorial_model.gd`) ;
##   - Vestiaire : changer de héros recharge la scène, donc repart d'une checklist vide ;
##   - Enclume : explication simple de la forge ;
##   - « Échap : menu » en haut à gauche ; Échap ouvre le menu de pause en mode tutoriel (Reprendre, Retour à
##     l'accueil avec confirmation, Options ; pas d'abandon).
## Données : `assets/data/tutorial.json`. Captures : `tools/qa/capture_accueil_tutoriel.gd`.

const TutorialModel := preload("res://src/levels/tutorial/tutorial_model.gd")
const PauseMenu := preload("res://src/ui/pause_menu.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const TUTORIAL_SCENE := "res://src/levels/tutorial/tutorial.tscn"

var model: TutorialModel
var pause_menu: CanvasLayer
var dummies: Array[Node3D] = []
var _config: Dictionary
var _checklist_title: Label
var _checklist_lines: Label
var _keys_box: GridContainer
var _done_banner: Label
var _last_pos := Vector3.INF


func _ready() -> void:
	_config = GameData.get_domain("tutorial")
	model = TutorialModel.new(_config)
	super._ready()
	player.jumped.connect(func() -> void: _record("jumped"))
	player.dashed.connect(func(_dir: Vector3) -> void: _record("dashed"))
	player.skill_used.connect(func() -> void: _record("skill_used"))
	player.ultimate_used.connect(func() -> void: _record("ultimate_used"))
	Settings.bindings_changed.connect(_refresh_keys)


func _build_stations() -> void:
	_station("wardrobe", tr("tuto.station.wardrobe"), Vector3(-11.0, 0, 3.0), Color(0.4, 0.8, 1.0))
	_station("forge", tr("tuto.station.forge"), Vector3(11.0, 0, 3.0), UiTheme.GOLD)
	for at: Variant in _config.get("dummies", []):
		var xz := at as Array
		var dummy := Dummy.new()
		dummy.position = Vector3(float(xz[0]), 0.0, float(xz[1]))
		dummy.struck.connect(_on_dummy_struck)
		add_child(dummy)
		dummies.append(dummy)
	_dummy = dummies[0] if not dummies.is_empty() else null


func _build_ui() -> void:
	_ui = CanvasLayer.new()
	_ui.process_mode = Node.PROCESS_MODE_ALWAYS
	_ui.layer = 15
	add_child(_ui)
	# Haut gauche : indication permanente, puis la checklist
	var left := VBoxContainer.new()
	left.name = "TutorialLeft"
	left.position = Vector2(20, 14)
	left.add_theme_constant_override("separation", 10)
	left.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui.add_child(left)
	var menu_hint := _plate_label(tr("tuto.menu_hint"), 22, UiTheme.GOLD)
	menu_hint.name = "MenuHint"
	menu_hint.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN   # plaque à la taille du texte, pas de la checklist
	left.add_child(menu_hint)
	var card := PanelContainer.new()
	card.theme_type_variation = &"PlatePanel"
	card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	left.add_child(card)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 4)
	card.add_child(box)
	_checklist_title = Label.new()
	_checklist_title.add_theme_font_override("font", UiTheme.title_font())
	_checklist_title.add_theme_font_size_override("font_size", 30)
	box.add_child(_checklist_title)
	_checklist_lines = Label.new()
	_checklist_lines.name = "Checklist"
	_checklist_lines.add_theme_font_size_override("font_size", 19)
	_checklist_lines.add_theme_constant_override("line_spacing", 4)
	box.add_child(_checklist_lines)
	var where := Label.new()
	where.text = tr("tuto.where")
	where.add_theme_font_size_override("font_size", 16)
	where.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	box.add_child(where)
	# Droite : panneau de touches
	var keys_card := PanelContainer.new()
	keys_card.name = "KeysPanel"
	keys_card.theme_type_variation = &"PlatePanel"
	keys_card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui.add_child(keys_card)
	keys_card.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	keys_card.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	keys_card.offset_left = -20.0
	keys_card.offset_right = -20.0
	keys_card.offset_top = 14.0
	var keys_box := VBoxContainer.new()
	keys_box.add_theme_constant_override("separation", 6)
	keys_card.add_child(keys_box)
	var keys_title := Label.new()
	keys_title.text = tr("tuto.keys_title")
	keys_title.add_theme_font_override("font", UiTheme.title_font())
	keys_title.add_theme_font_size_override("font_size", 30)
	keys_box.add_child(keys_title)
	_keys_box = GridContainer.new()
	_keys_box.columns = 2
	_keys_box.add_theme_constant_override("h_separation", 18)
	_keys_box.add_theme_constant_override("v_separation", 4)
	keys_box.add_child(_keys_box)
	# Bas : bandeau des combos (comme au hub) et bandeau de fin de checklist
	_combo_cue = Label.new()
	_combo_cue.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_combo_cue.add_theme_font_override("font", UiTheme.tech_font())
	_combo_cue.add_theme_font_size_override("font_size", 22)
	_combo_cue.add_theme_color_override("font_color", Color(0.35, 1.0, 0.9))
	_combo_cue.add_theme_color_override("font_outline_color", Color.BLACK)
	_combo_cue.add_theme_constant_override("outline_size", 4)
	_combo_cue.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui.add_child(_combo_cue)
	_combo_cue.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	_combo_cue.offset_top = -105.0
	_combo_cue.offset_bottom = -65.0
	_combo_cue.hide()
	player.connect("combo_cue", _show_combo_cue)
	_done_banner = Label.new()
	_done_banner.name = "DoneBanner"
	_done_banner.theme_type_variation = &"TitleLabel"
	_done_banner.add_theme_font_size_override("font_size", 64)
	_done_banner.add_theme_color_override("font_color", UiTheme.GOLD)
	_done_banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_done_banner.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui.add_child(_done_banner)
	_done_banner.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP)
	_done_banner.offset_left = -500.0
	_done_banner.offset_right = 500.0
	_done_banner.offset_top = 150.0
	_done_banner.offset_bottom = 240.0
	_done_banner.hide()
	# Panneaux des stations, ajoutés en dernier : ils passent devant la checklist et le panneau de touches
	_panels["wardrobe"] = _make_locker_panel()
	_panels["forge"] = _make_forge_panel()
	for p: Control in _panels.values():
		p.visible = false
	# Menu Échap (mode tutoriel)
	pause_menu = PauseMenu.new()
	pause_menu.name = "PauseMenu"
	pause_menu.set("tutorial_mode", true)
	add_child(pause_menu)
	_refresh_keys()
	_refresh_checklist()


## Panneau de l'enclume : ce que fait la forge, quand et comment s'en servir.
func _make_forge_panel() -> Control:
	var lines: Array = []
	for key: Variant in _config.get("forge", []):
		var text := tr(str(key))
		if text.contains("%s"):
			text = text % Settings.binding_label("interact", "kb")
		lines.append(text)
	return _make_text_panel(tr("tuto.forge_title"), lines)


func _plate_label(text: String, size: int, color: Color) -> PanelContainer:
	var plate := PanelContainer.new()
	plate.theme_type_variation = &"PlatePanel"
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var l := Label.new()
	l.text = text
	l.theme_type_variation = &"TechLabel"
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	plate.add_child(l)
	return plate


func _refresh_keys() -> void:
	# Le texte de l'Enclume cite la touche d'interaction : reconstruit pour suivre le remappage
	if _panels.has("forge") and _open_panel != "forge":
		(_panels["forge"] as Control).queue_free()
		_panels["forge"] = _make_forge_panel()
		(_panels["forge"] as Control).visible = false
	for c in _keys_box.get_children():
		c.queue_free()
	var rows := TutorialModel.key_rows(_config, func(k: String) -> String: return tr(k),
			func(action: String) -> String: return Settings.binding_label(action, "kb"))
	for row in rows:
		var label := Label.new()
		label.text = row[0]
		label.add_theme_font_size_override("font_size", 18)
		_keys_box.add_child(label)
		var keys := Label.new()
		keys.text = row[1]
		keys.theme_type_variation = &"TechLabel"
		keys.add_theme_font_size_override("font_size", 18)
		keys.add_theme_color_override("font_color", UiTheme.ACCENT)
		_keys_box.add_child(keys)


func _refresh_checklist() -> void:
	var hero := str(_hero_data().get("name", player.get("hero_id")))
	_checklist_title.text = tr("tuto.checklist_title") % [hero, model.done_count(), model.total()]
	_checklist_lines.text = "\n".join(model.lines(func(k: String) -> String: return tr(k)))


func _record(event: String, amount := 1.0) -> void:
	if not model.record(event, amount):
		return
	_refresh_checklist()
	if model.is_complete():
		_done_banner.text = tr("tuto.done")
		_done_banner.show()
		var t := create_tween()
		t.tween_interval(3.0)
		t.tween_callback(_done_banner.hide)


## Coup reçu par un mannequin : « frapper » et « finir un combo » ne se valident que sur un mannequin
## (le finisher, dernier coup de l'enchaînement, porte l'étiquette « finisher » pour tous les héros).
func _on_dummy_struck(packet: RefCounted) -> void:
	if packet.source != player:
		return
	_record("dummy_hit")
	if packet.tag in ["finisher", "moulinet"]:   # finisher normal ou « pause » (Moulinet)
		_record("combo_finisher")


func _physics_process(_delta: float) -> void:
	# Déplacement : distance parcourue au sol (sans les téléportations de rechargement)
	var here := player.global_position
	if _last_pos != Vector3.INF and not get_tree().paused:
		var step := Vector2(here.x - _last_pos.x, here.z - _last_pos.z).length()
		if step < 2.0:
			_record("move", step)
	_last_pos = here


## Échap ferme un panneau ouvert (Vestiaire, Enclume) ; sinon il revient au menu Échap (`pause_menu.gd`), jamais
## directement à l'écran titre.
func _on_cancel() -> bool:
	if _open_panel == "":
		return false
	_close_panel()
	return true

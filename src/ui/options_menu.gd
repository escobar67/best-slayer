extends VBoxContainer
## Écran d'options partagé (menu principal, pause, hub) : Commandes (remapping complet clavier-souris + manette),
## Vidéo, Audio, Jeu. Lit et écrit via l'autoload Settings. Navigable à la manette (focus natif).

signal closed

const Model := preload("res://src/core/settings_model.gd")
const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")
const GameData := preload("res://src/core/game_data.gd")
const Loc := preload("res://src/core/loc.gd")
const WINDOW_MODES := ["options.fenetre", "options.plein_ecran", "options.plein_ecran_fenetre"]
const MSAA := ["options.desactive", "2x", "4x", "8x"]
const SHADOWS := ["options.desactivees", "options.moyennes", "options.elevees"]
const FX_QUALITY := ["options.fx_quality.low", "options.fx_quality.medium", "options.fx_quality.high"]
const RENDER_LOOK := ["options.render_look.classic", "options.render_look.painted"]
## Style d'interface (2026-11-23) : valeurs de `Settings.gameplay["ui_style"]` et leurs libellés, dans le même ordre
const UI_STYLES := ["celeste", "classique"]
const UI_STYLE_LABELS := ["options.ui_style.celeste", "options.ui_style.classic"]
## Plans cinématiques des séquences de héros (2026-11-25) : valeurs de `Settings.gameplay["cinematic_camera"]`.
const CINEMATIC := ["full", "reduced", "off"]
const CINEMATIC_LABELS := ["options.cinematic_camera.full", "options.cinematic_camera.reduced", "options.cinematic_camera.off"]
const FPS_CAPS := [0, 30, 60, 120, 144, 240]
## Mode daltonien des codes danger (audit point 37) : valeurs de `Settings.gameplay["colorblind_mode"]` (ordre de
## `DangerPalette.MODES`) et leurs libellés
const DangerPalette := preload("res://src/core/danger_palette.gd")
const COLORBLIND_LABELS := ["options.colorblind.none", "options.colorblind.protanopia",
	"options.colorblind.deuteranopia", "options.colorblind.tritanopia"]
## Format de la valeur affichée à côté d'un curseur (audit point 37) : pourcentage d'une base, ou degrés
const VALUE_PERCENT := "percent"
const VALUE_DEGREES := "degrees"

var _tabs: TabContainer
var _binding_buttons: Dictionary = {}   # "action:slot" -> Button
var _capturing_action := ""
var _capturing_slot := ""
var _hint: Label


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	add_to_group(&"ui_modal")   # options visibles : la bande d'offre (coop) ne prend aucune touche, remappage compris
	custom_minimum_size = Vector2(760, 520)
	add_theme_constant_override("separation", 10)
	_build_ui()
	Settings.bindings_changed.connect(_refresh_labels)
	_refresh_labels()
	# GDD Profil R4 : settings.cfg écrit une fois à la fermeture du menu, pas à chaque mouvement de curseur
	visibility_changed.connect(_sync_edit_session)
	_sync_edit_session()
	Settings.language_changed.connect(_on_language_changed, CONNECT_DEFERRED)


## Construit les onglets et le bouton retour (appelé au démarrage et quand la langue change).
func _build_ui() -> void:
	var title := Label.new()
	title.text = tr("options.title")
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title.theme_type_variation = &"HeaderLabel"
	title.add_theme_font_size_override("font_size", 60)
	title.add_theme_color_override("font_outline_color", Color.BLACK)
	title.add_theme_constant_override("outline_size", 3)
	add_child(title)
	_tabs = TabContainer.new()
	_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	add_child(_tabs)
	_build_controls()
	_build_video()
	_build_audio()
	_build_gameplay()
	_hint = Label.new()
	_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	add_child(_hint)
	var back := Button.new()
	back.text = tr("menu.back")
	back.custom_minimum_size = Vector2(420, 52)
	back.add_theme_font_size_override("font_size", 28)
	back.pressed.connect(func() -> void: _cancel_capture(); closed.emit())
	add_child(back)


## Nouvelle langue : les menus et le hub se rechargent (leurs textes sont posés à la construction) ; ailleurs
## (menu pause en partie) seul cet écran est reconstruit, le reste suit à la prochaine ouverture.
func _on_language_changed() -> void:
	var scene := get_tree().current_scene
	var path := scene.scene_file_path if scene != null else ""
	if path.ends_with("main_menu.tscn") or path.ends_with("hub.tscn"):
		_editing = false
		Settings.end_edit()   # la langue est écrite tout de suite : la scène rechargée repart sans session d'édition
		get_tree().reload_current_scene()
		return
	for c in get_children():
		remove_child(c)
		c.queue_free()
	_binding_buttons.clear()
	_build_ui()
	_refresh_labels()


var _editing := false


func _sync_edit_session() -> void:
	var shown := is_inside_tree() and is_visible_in_tree()
	if shown and not _editing:
		_editing = true
		Settings.begin_edit()
	elif not shown and _editing:
		_editing = false
		Settings.end_edit()


func _exit_tree() -> void:
	if _editing:
		_editing = false
		Settings.end_edit()


## Donne le focus au premier contrôle (navigation manette).
func focus_first() -> void:
	_tabs.get_tab_bar().grab_focus()


func is_capturing() -> bool:
	return _capturing_action != ""


func _input(event: InputEvent) -> void:
	if not is_capturing() or not is_visible_in_tree():
		return
	if event is InputEventKey and (event as InputEventKey).pressed and (event as InputEventKey).physical_keycode == KEY_ESCAPE:
		_cancel_capture()
		get_viewport().set_input_as_handled()
		return
	if not Model.is_capturable(event):
		return
	var d := Model.event_to_dict(event)
	if d.is_empty() or Model.slot_of(d) != _capturing_slot:
		return  # un bouton de manette ne remplit pas l'emplacement clavier, et inversement
	var action := _capturing_action
	_cancel_capture(false)
	get_viewport().set_input_as_handled()
	request_rebind(action, d)


## Remappe `action_id` sur la touche `d` (GDD Menus & hub R9, CA-07). Sans conflit : appliqué tout de suite.
## En conflit : l'échange est PROPOSÉ ; accepté, les deux touches s'échangent ; refusé, rien ne change.
## Renvoie la boîte de confirmation ouverte (ou null sans conflit).
func request_rebind(action_id: String, d: Dictionary) -> Control:
	var conflict := Model.find_conflict(Settings.bindings, action_id, d)
	if conflict == "":
		Settings.rebind(action_id, d)
		_hint.text = ""
		return null
	var label_of := func(id: String) -> String: return tr(str(Model.action_info(id).get("label", id)))
	var dialog: Control = ConfirmDialog.ask(_dialog_host(),
			tr("options.est_deja_utilise_par") % [
			Model.label_of(d), label_of.call(conflict), label_of.call(action_id), label_of.call(conflict)],
			tr("options.echanger"), tr("confirm.cancel"))
	dialog.connect("confirmed", func() -> void:
		Settings.rebind(action_id, d)
		_hint.text = tr("options.echange_avec") % label_of.call(conflict))
	dialog.connect("cancelled", func() -> void: _hint.text = tr("options.remappage_annule"))
	return dialog


func _dialog_host() -> Node:
	var n: Node = get_parent()
	while n != null and not (n is CanvasLayer):
		n = n.get_parent()
	return n if n != null else get_tree().root


func _cancel_capture(clear_hint := true) -> void:
	_capturing_action = ""
	_capturing_slot = ""
	if clear_hint:
		_hint.text = ""
	_refresh_labels()


func _page(name: String) -> VBoxContainer:
	var scroll := ScrollContainer.new()
	scroll.name = name
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_tabs.add_child(scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 8)
	scroll.add_child(box)
	return box


# --- Commandes -------------------------------------------------------------------

func _build_controls() -> void:
	var page := _page(tr("options.commandes"))
	var group := ""
	for a in Model.ACTIONS:
		if a["group"] != group:
			group = a["group"]
			var h := Label.new()
			h.text = tr(group).to_upper()
			h.add_theme_color_override("font_color", Color(1.0, 0.75, 0.3))
			page.add_child(h)
		var row := HBoxContainer.new()
		var l := Label.new()
		l.text = tr(str(a["label"]))
		l.custom_minimum_size = Vector2(300, 0)
		row.add_child(l)
		for slot in [Model.SLOT_KB, Model.SLOT_PAD]:
			if not a.has(slot):
				var spacer := Control.new()
				spacer.custom_minimum_size = Vector2(190, 0)
				row.add_child(spacer)
				continue
			var b := Button.new()
			b.custom_minimum_size = Vector2(180, 36)
			b.pressed.connect(_start_capture.bind(a["id"], slot))
			row.add_child(b)
			_binding_buttons["%s:%s" % [a["id"], slot]] = b
		page.add_child(row)
	var reset := Button.new()
	reset.text = tr("options.retablir_les_commandes_par")
	reset.pressed.connect(func() -> void: Settings.reset_bindings())
	page.add_child(reset)


func _start_capture(action_id: String, slot: String) -> void:
	_capturing_action = action_id
	_capturing_slot = slot
	_hint.text = tr("options.appuyez_sur_la_nouvelle")
	_refresh_labels()


func _refresh_labels() -> void:
	for key: String in _binding_buttons:
		var parts := key.split(":")
		var b: Button = _binding_buttons[key]
		if is_capturing() and parts[0] == _capturing_action and parts[1] == _capturing_slot:
			b.text = "…"
		else:
			b.text = Settings.binding_label(parts[0], parts[1])


# --- Vidéo -----------------------------------------------------------------------

func _build_video() -> void:
	var page := _page(tr("options.video"))
	_option(page, tr("options.mode_d_affichage"), WINDOW_MODES.map(func(k: String) -> String: return tr(k)), int(Settings.video["window_mode"]), func(i: int) -> void: Settings.set_video("window_mode", i))
	_check(page, tr("options.synchronisation_verticale"), bool(Settings.video["vsync"]), func(on: bool) -> void: Settings.set_video("vsync", on))
	var caps: Array = []
	for c in FPS_CAPS:
		caps.append(tr("options.illimite") if c == 0 else tr("options.fps") % c)
	_option(page, tr("options.limite_d_images_s"), caps, maxi(0, FPS_CAPS.find(int(Settings.video["fps_cap"]))), func(i: int) -> void: Settings.set_video("fps_cap", FPS_CAPS[i]))
	_option(page, tr("options.anticrenelage_msaa"), MSAA.map(func(k: String) -> String: return tr(k)), int(Settings.video["msaa_3d"]), func(i: int) -> void: Settings.set_video("msaa_3d", i))
	_check(page, tr("options.taa"), bool(Settings.video["taa"]), func(on: bool) -> void: Settings.set_video("taa", on))
	_slider(page, tr("options.echelle_de_rendu_d"), 0.5, 1.0, 0.05, float(Settings.video["scale_3d"]), func(v: float) -> void: Settings.set_video("scale_3d", v))
	# Audit 47 : 3D à la taille de l'écran (pas de plafond 1080p, curseur d'échelle ignoré), plus net mais plus coûteux
	_check(page, tr("options.resolution_native"), bool(Settings.video["native_resolution"]), func(on: bool) -> void: Settings.set_video("native_resolution", on))
	_slider(page, tr("options.champ_de_vision"), 60.0, 110.0, 1.0, float(Settings.video["fov"]), func(v: float) -> void: Settings.set_video("fov", v),
			VALUE_DEGREES)
	_option(page, tr("options.ombres"), SHADOWS.map(func(k: String) -> String: return tr(k)), int(Settings.video["shadows"]), func(i: int) -> void: Settings.set_video("shadows", i))
	_check(page, tr("options.occlusion_ambiante_ssao"), bool(Settings.video["ssao"]), func(on: bool) -> void: Settings.set_video("ssao", on))
	_check(page, tr("options.halo_lumineux_glow"), bool(Settings.video["glow"]), func(on: bool) -> void: Settings.set_video("glow", on))
	_option(page, tr("options.fx_quality"), FX_QUALITY.map(func(k: String) -> String: return tr(k)), int(Settings.video["fx_quality"]),
		func(i: int) -> void: Settings.set_video("fx_quality", i))
	_option(page, tr("options.render_look"), RENDER_LOOK.map(func(k: String) -> String: return tr(k)), int(Settings.video["render_look"]),
		func(i: int) -> void: Settings.set_video("render_look", i))


func _build_audio() -> void:
	var page := _page(tr("options.audio"))
	for pair in [[tr("options.volume_general"), "master"], [tr("options.musique"), "music"], [tr("options.effets"), "sfx"], [tr("options.interface"), "ui"]]:
		var key: String = pair[1]
		_slider(page, pair[0], 0.0, 1.0, 0.05, float(Settings.audio[key]), func(v: float) -> void: Settings.set_audio(key, v))


func _build_gameplay() -> void:
	var page := _page(tr("options.jeu"))
	# Sensibilités affichées en % de la valeur par défaut (100 % = réglage d'origine)
	_slider(page, tr("options.sensibilite_souris"), 0.0005, 0.008, 0.0001, float(Settings.gameplay["mouse_sensitivity"]), func(v: float) -> void: Settings.set_gameplay("mouse_sensitivity", v),
			VALUE_PERCENT, float(Model.GAMEPLAY_DEFAULTS["mouse_sensitivity"]))
	_slider(page, tr("options.sensibilite_manette"), 0.5, 6.0, 0.1, float(Settings.gameplay["gamepad_sensitivity"]), func(v: float) -> void: Settings.set_gameplay("gamepad_sensitivity", v),
			VALUE_PERCENT, float(Model.GAMEPLAY_DEFAULTS["gamepad_sensitivity"]))
	_check(page, tr("options.inverser_l_axe_vertical"), bool(Settings.gameplay["invert_y"]), func(on: bool) -> void: Settings.set_gameplay("invert_y", on))
	_slider(page, tr("options.secousse_de_l_ecran"), 0.0, 1.0, 0.05, float(Settings.gameplay["screen_shake"]), func(v: float) -> void: Settings.set_gameplay("screen_shake", v))
	_slider(page, tr("options.vibrations"), 0.0, 1.0, 0.05, float(Settings.gameplay.get("vibration", 1.0)), func(v: float) -> void: Settings.set_gameplay("vibration", v))
	_option(page, tr("options.cinematic_camera"), CINEMATIC_LABELS.map(func(k: String) -> String: return tr(k)),
		maxi(0, CINEMATIC.find(str(Settings.gameplay.get("cinematic_camera", "full")))),
		func(i: int) -> void: Settings.set_gameplay("cinematic_camera", CINEMATIC[i]))
	_check(page, tr("options.aim_cursor"), bool(Settings.gameplay.get("aim_cursor", true)), func(on: bool) -> void: Settings.set_gameplay("aim_cursor", on))
	_check(page, tr("options.aim_assist"), bool(Settings.gameplay.get("aim_assist", true)), func(on: bool) -> void: Settings.set_gameplay("aim_assist", on))
	_check(page, tr("options.offer_reserve"), bool(Settings.gameplay.get("offer_reserve", true)), func(on: bool) -> void: Settings.set_gameplay("offer_reserve", on))
	_check(page, tr("options.damage_cap"), bool(Settings.gameplay.get("damage_cap", false)), func(on: bool) -> void: Settings.set_gameplay("damage_cap", on))
	_check(page, tr("options.arret_sur_image_a"), bool(Settings.gameplay["hitstop"]), func(on: bool) -> void: Settings.set_gameplay("hitstop", on))
	_check(page, tr("options.attenuer_les_flashs"), bool(Settings.gameplay["photosensitive"]), func(on: bool) -> void: Settings.set_gameplay("photosensitive", on))
	_option(page, tr("options.colorblind_mode"), COLORBLIND_LABELS.map(func(k: String) -> String: return tr(k)),
		maxi(0, DangerPalette.MODES.find(str(Settings.gameplay.get("colorblind_mode", DangerPalette.MODE_NONE)))),
		func(i: int) -> void: Settings.set_gameplay("colorblind_mode", DangerPalette.MODES[i]))
	_slider(page, tr("options.taille_des_chiffres_de"), 0.5, 2.0, 0.1, float(Settings.gameplay["number_size"]), func(v: float) -> void: Settings.set_gameplay("number_size", v))
	var lang_ids: Array = [Loc.AUTO] + Loc.LANGUAGES
	var lang_labels: Array = [tr("options.language.auto")] + Loc.LANGUAGES.map(func(l: String) -> String: return Loc.NATIVE_NAMES[l])
	_option(page, tr("options.language"), lang_labels, maxi(0, lang_ids.find(str(Settings.gameplay.get("language", Loc.AUTO)))),
		func(i: int) -> void: Settings.set_gameplay("language", lang_ids[i]))
	var hud_cfg: Dictionary = GameData.get_domain("hud")
	_option(page, tr("options.ui_style"), UI_STYLE_LABELS.map(func(k: String) -> String: return tr(k)),
		maxi(0, UI_STYLES.find(str(Settings.gameplay.get("ui_style", "celeste")))),
		func(i: int) -> void: Settings.set_gameplay("ui_style", UI_STYLES[i]))
	_slider(page, tr("options.ui_scale"), float(hud_cfg.get("ui_scale_min", 0.9)), float(hud_cfg.get("ui_scale_max", 1.6)), 0.05,
			float(Settings.gameplay["ui_scale"]), func(v: float) -> void: Settings.set_gameplay("ui_scale", v))
	_slider(page, tr("options.hud_scale"), float(hud_cfg.get("hud_scale_min", 0.75)), float(hud_cfg.get("hud_scale_max", 1.25)), 0.05,
			float(Settings.gameplay["hud_scale"]), func(v: float) -> void: Settings.set_gameplay("hud_scale", v))
	_slider(page, tr("options.hud_opacity"), float(hud_cfg.get("hud_opacity_min", 0.5)), float(hud_cfg.get("hud_opacity_max", 1.0)), 0.05,
			float(Settings.gameplay["hud_opacity"]), func(v: float) -> void: Settings.set_gameplay("hud_opacity", v))


# --- Widgets ---------------------------------------------------------------------

func _row(parent: Control, text: String) -> HBoxContainer:
	var row := HBoxContainer.new()
	var l := Label.new()
	l.text = text
	l.custom_minimum_size = Vector2(300, 0)
	row.add_child(l)
	parent.add_child(row)
	return row


## Texte de la valeur d'un curseur (audit point 37) : `VALUE_PERCENT` = valeur / base en % arrondi (« 75 % »),
## `VALUE_DEGREES` = degrés entiers (« 80° »). Formats dans fr.po. Exemple : `slider_text(0.75)` → « 75 % ».
static func slider_text(value: float, kind: String = VALUE_PERCENT, base: float = 1.0) -> String:
	if kind == VALUE_DEGREES:
		return TranslationServer.translate("options.value_degrees") % roundi(value)
	return TranslationServer.translate("options.value_percent") % roundi(value / maxf(base, 0.000001) * 100.0)


## Curseur + valeur affichée à sa droite, mise à jour en direct. La valeur est le nœud « Value » de la ligne
## (méta `value_label` du curseur).
func _slider(parent: Control, text: String, lo: float, hi: float, step: float, value: float, on_change: Callable,
		kind: String = VALUE_PERCENT, base: float = 1.0) -> HSlider:
	var row := _row(parent, text)
	var s := HSlider.new()
	s.min_value = lo
	s.max_value = hi
	s.step = step
	s.value = value
	s.custom_minimum_size = Vector2(300, 32)
	s.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(s)
	var shown := Label.new()
	shown.name = "Value"
	shown.custom_minimum_size = Vector2(90, 0)
	shown.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	shown.text = slider_text(s.value, kind, base)
	row.add_child(shown)
	s.set_meta(&"value_label", shown)
	s.value_changed.connect(func(v: float) -> void: shown.text = slider_text(v, kind, base))
	s.value_changed.connect(on_change)
	return s


func _check(parent: Control, text: String, on: bool, on_change: Callable) -> void:
	var row := _row(parent, text)
	var c := CheckButton.new()
	c.button_pressed = on
	c.toggled.connect(on_change)
	row.add_child(c)


func _option(parent: Control, text: String, items: Array, selected: int, on_change: Callable) -> void:
	var row := _row(parent, text)
	var o := OptionButton.new()
	o.custom_minimum_size = Vector2(220, 34)
	for it in items:
		o.add_item(str(it))
	o.selected = selected
	o.item_selected.connect(on_change)
	row.add_child(o)

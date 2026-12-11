extends "res://src/levels/hub/hub.gd"
## Tutoriel (GDD Tutoriel & accessibilité ; tâche de nuit du 2026-11-15) : l'atelier du hub (même monde, même héros,
## aucun dégât subi, ultime rechargé) transformé en terrain d'entraînement.
##   - plusieurs mannequins pour frapper et tester les combos (`training_dummy.gd`) ;
##   - checklist commune à tous les héros (`tutorial_model.gd`), montrée une consigne à la fois avec sa touche,
##     sur une petite plaque en haut à gauche ; bandeau de touches sur une ligne en bas (suit le remappage) ;
##   - Vestiaire : changer de héros recharge la scène, donc repart d'une checklist vide ;
##   - Enclume : explication simple de la forge ;
##   - étapes du 2026-12-02 (feuille de route M1) : esquiver un télégraphe (zone rouge annoncée sous le héros quand
##     c'est la consigne en cours), choisir une carte à l'autel des cartes, ouvrir la Faille (portail violet) ;
##   - « Échap : menu » sous la plaque ; Échap ouvre le menu de pause en mode tutoriel (Reprendre, Retour à
##     l'accueil avec confirmation, Options ; pas d'abandon).
## Données : `assets/data/tutorial.json`. Captures : `tools/qa/capture_accueil_tutoriel.gd`.

const TutorialModel := preload("res://src/levels/tutorial/tutorial_model.gd")
const PauseMenu := preload("res://src/ui/pause_menu.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const LevelupCard := preload("res://src/ui/levelup_card.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const RiftDirector := preload("res://src/gameplay/events/rift_director.gd")
const TUTORIAL_SCENE := "res://src/levels/tutorial/tutorial.tscn"
## Marge du bandeau de touches sous l'écran, et durée d'affichage d'une action qui vient d'être réussie.
const KEYS_MARGIN := 14.0
const DONE_FLASH := 1.2

var model: TutorialModel
var pause_menu: CanvasLayer
var dummies: Array[Node3D] = []
var _config: Dictionary
var _checklist_title: Label
var _checklist_lines: Label
var _goal_key: Label
var _where: Label
var _pips: Pips
var _keys_box: HBoxContainer
var _flash: Tween
var _done_banner: Label
var _last_pos := Vector3.INF
## Exercice du télégraphe : état, centre de la zone en cours.
var drill: TutorialModel.Drill
var _drill_center := Vector3.ZERO


func _ready() -> void:
	_config = GameData.get_domain("tutorial")
	model = TutorialModel.new(_config)
	drill = TutorialModel.Drill.new(_config.get("telegraph", {}))
	super._ready()
	player.jumped.connect(func() -> void: _record("jumped"))
	player.dashed.connect(func(_dir: Vector3) -> void: _record("dashed"))
	player.skill_used.connect(func() -> void: _record("skill_used"))
	player.ultimate_used.connect(func() -> void: _record("ultimate_used"))
	Settings.bindings_changed.connect(_refresh_keys)
	_add_aim_cursor()


## Viseur fixe au centre de l'écran, comme en partie (retour de Juan David du 2026-12-05 : « en mode tutoriel, on ne
## le voit pas ») : le hub n'a pas de HUD de combat, on pose donc le même `hud_aim_cursor.gd` sur sa propre couche.
func _add_aim_cursor() -> void:
	var layer := CanvasLayer.new()
	layer.name = "AimLayer"
	layer.layer = 5   # sous la plaque et les panneaux du tutoriel (couche 15)
	add_child(layer)
	layer.add_child(preload("res://src/ui/hud_aim_cursor.gd").new())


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
	var cards_at: Array = (_config.get("cards", {}) as Dictionary).get("position", [6.0, 3.0])
	var cards_pos := Vector3(float(cards_at[0]), 0, float(cards_at[1]))
	_station("cards", tr("tuto.station.cards"), cards_pos, UiTheme.GOLD)
	var altar := _card_altar()
	altar.position = cards_pos
	add_child(altar)
	var rift_at: Array = (_config.get("rift", {}) as Dictionary).get("position", [-6.0, 3.0])
	var rift_pos := Vector3(float(rift_at[0]), 0, float(rift_at[1]))
	_station("rift", tr("tuto.station.rift"), rift_pos, rift_color())
	var veil := RiftDirector.portal_visual(rift_color())
	veil.name = "RiftVeil"
	veil.position = rift_pos
	veil.scale = Vector3.ONE * 0.6   # portail plus petit que celui de l'arène : l'atelier est étroit
	add_child(veil)


## Autel des cartes : socle de pierre sombre et trois cartes de verre en éventail qui flottent au-dessus, aux couleurs
## des raretés montrées (`tutorial.json > cards > rarities`, couleurs de `loot_items.json`), lumière dorée qui tombe sur la pierre (récompense).
func _card_altar() -> Node3D:
	var root := Node3D.new()
	root.name = "CardAltar"
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.32, 0.3, 0.33)
	stone.roughness = 0.9
	var base := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 0.55
	cyl.bottom_radius = 0.7
	cyl.height = 1.0
	base.mesh = cyl
	base.material_override = stone
	base.position.y = 0.5
	root.add_child(base)
	# Plus d'anneau d'or posé sur le socle (2026-12-10, Juan David : aucun cercle plat) : une vraie lumière dorée
	# tombe des cartes sur la pierre (or = récompense)
	var glow := OmniLight3D.new()
	glow.name = "LumiereCartes"
	glow.light_color = UiTheme.GOLD
	glow.light_energy = 1.6
	glow.omni_range = 3.2
	glow.position.y = 1.6
	root.add_child(glow)
	var fan := Node3D.new()
	fan.name = "Cartes"
	fan.position.y = 1.75
	root.add_child(fan)
	var rarities: Array = (_config.get("cards", {}) as Dictionary).get("rarities", [])
	for i in rarities.size():
		var c := Color(str(ItemDB.rarity_info(str(rarities[i])).get("color", "#ffffff")))
		var card := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(0.42, 0.62, 0.03)
		card.mesh = box
		var glass := StandardMaterial3D.new()
		glass.albedo_color = Color(c.darkened(0.55), 0.85)
		glass.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		glass.emission_enabled = true
		glass.emission = c
		glass.emission_energy_multiplier = 0.9
		card.material_override = glass
		var k := float(i) - (rarities.size() - 1) * 0.5
		card.position = Vector3(k * 0.36, absf(k) * -0.08, absf(k) * 0.05)
		card.rotation.z = -k * 0.28
		card.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		fan.add_child(card)
	var light := OmniLight3D.new()
	light.light_color = UiTheme.GOLD
	light.light_energy = 1.2
	light.omni_range = 3.5
	light.position.y = 1.8
	root.add_child(light)
	var bob := fan.create_tween().set_loops()
	bob.tween_property(fan, "position:y", 1.85, 1.4).set_trans(Tween.TRANS_SINE)
	bob.tween_property(fan, "position:y", 1.75, 1.4).set_trans(Tween.TRANS_SINE)
	return root


## Violet de la Faille (`arena_waves.json > rift > color`, art bible : violet réservé à la Faille).
func rift_color() -> Color:
	return Color(str((GameData.get_domain("arena_waves").get("rift", {}) as Dictionary).get("color", "#a45cff")))


func _build_ui() -> void:
	_ui = CanvasLayer.new()
	_ui.process_mode = Node.PROCESS_MODE_ALWAYS
	_ui.layer = 15
	add_child(_ui)
	# Haut gauche : une petite plaque, la consigne en cours avec sa touche (pas la liste entière : l'écran
	# reste dégagé pour regarder le héros et les mannequins). Dessous, le rappel permanent du menu.
	var left := VBoxContainer.new()
	left.name = "TutorialLeft"
	left.position = Vector2(20, 14)
	left.add_theme_constant_override("separation", 9)
	left.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui.add_child(left)
	var card := PanelContainer.new()
	card.name = "GoalCard"
	card.theme_type_variation = &"PlatePanel"
	card.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	left.add_child(card)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 2)
	card.add_child(box)
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 12)
	box.add_child(head)
	_checklist_title = Label.new()
	_checklist_title.theme_type_variation = &"TechLabel"
	_checklist_title.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	_checklist_title.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	_checklist_title.uppercase = true
	head.add_child(_checklist_title)
	_pips = Pips.new()
	_pips.name = "Pips"
	_pips.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	head.add_child(_pips)
	var goal_row := HBoxContainer.new()
	goal_row.add_theme_constant_override("separation", 14)
	box.add_child(goal_row)
	_checklist_lines = Label.new()
	_checklist_lines.name = "Checklist"
	_checklist_lines.add_theme_font_size_override("font_size", 19)
	goal_row.add_child(_checklist_lines)
	_goal_key = Label.new()
	_goal_key.name = "GoalKey"
	_goal_key.theme_type_variation = &"TechLabel"
	_goal_key.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	_goal_key.add_theme_color_override("font_color", UiTheme.ACCENT)
	_goal_key.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	goal_row.add_child(_goal_key)
	_where = Label.new()
	_where.name = "Where"
	_where.text = tr("tuto.where")
	_where.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	_where.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	_where.hide()   # montré une fois l'entraînement réussi : « et maintenant ? »
	box.add_child(_where)
	var menu_hint := MarginContainer.new()
	menu_hint.name = "MenuHint"
	menu_hint.add_theme_constant_override("margin_left", 8)
	menu_hint.mouse_filter = Control.MOUSE_FILTER_IGNORE
	left.add_child(menu_hint)
	menu_hint.add_child(_small_label(tr("tuto.menu_hint"), Color(UiTheme.TEXT, 0.85)))
	# Bas : les touches sur une seule ligne discrète
	var keys_row := CenterContainer.new()   # centre le bandeau quelle que soit sa largeur (remappage, langue)
	keys_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ui.add_child(keys_row)
	keys_row.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	keys_row.grow_vertical = Control.GROW_DIRECTION_BEGIN
	keys_row.offset_bottom = -KEYS_MARGIN
	keys_row.offset_top = -KEYS_MARGIN
	var keys_card := PanelContainer.new()
	keys_card.name = "KeysPanel"
	keys_card.add_theme_stylebox_override("panel", _strip_style())
	keys_card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	keys_row.add_child(keys_card)
	_keys_box = HBoxContainer.new()
	_keys_box.add_theme_constant_override("separation", 22)
	keys_card.add_child(_keys_box)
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
	_done_banner.add_theme_font_size_override("font_size", 44)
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
	_panels["cards"] = _make_cards_panel()
	_panels["rift"] = _make_text_panel(tr("tuto.rift_title"), _lines_of("rift"))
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


## Textes traduits d'une station des données (`tutorial.json > <id> > lines`).
func _lines_of(id: String) -> Array:
	var out: Array = []
	for key: Variant in (_config.get(id, {}) as Dictionary).get("lines", []):
		out.append(tr(str(key)))
	return out


## Autel des cartes : ce qu'est une carte d'amélioration, puis trois vraies cartes d'exemple (une par rareté) à
## choisir. Le choix valide l'étape ; il ne donne rien au tutoriel (en partie, l'objet rejoint le héros).
func _make_cards_panel() -> Control:
	var s := _shell(tr("tuto.cards_title"))
	var box: VBoxContainer = s[1]
	for text: Variant in _lines_of("cards"):
		var l := Label.new()
		l.text = str(text)
		l.add_theme_font_size_override("font_size", 20)
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		box.add_child(l)
	var row := HBoxContainer.new()
	row.name = "Cards"
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 18)
	box.add_child(row)
	var items := ItemDB.items_for_hero(ItemDB.data(), str(player.get("hero_id")))
	var rarities: Array = (_config.get("cards", {}) as Dictionary).get("rarities", [])
	var picks := TutorialModel.sample_cards(items, rarities)
	for i in picks.size():
		row.add_child(LevelupCard.build(picks[i], i, player, _on_card_picked))
	_button(box, tr("tuto.close"), _close_panel)
	return s[0]


func _on_card_picked(_index: int) -> void:
	_close_panel()
	_record("card_picked")


func _on_station_used(id: String) -> void:
	super(id)
	if id == "rift":
		_record("rift_opened")


func _small_label(text: String, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.theme_type_variation = &"TechLabel"
	l.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	l.add_theme_color_override("font_color", color)
	return l


## Fond du bandeau de touches : sombre et translucide, sans cadre, pour rester lisible sur un sol clair.
func _strip_style() -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(UiTheme.INK, 0.6)
	sb.set_corner_radius_all(6)
	sb.content_margin_left = 16
	sb.content_margin_right = 16
	sb.content_margin_top = 4
	sb.content_margin_bottom = 4
	return sb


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
		var pair := HBoxContainer.new()
		pair.add_theme_constant_override("separation", 7)
		_keys_box.add_child(pair)
		var keys := _small_label(row[1], UiTheme.ACCENT)
		keys.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
		pair.add_child(keys)
		var label := Label.new()
		label.text = row[0]
		label.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
		label.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
		pair.add_child(label)
	if _checklist_lines != null:
		_refresh_checklist()   # la touche de la consigne suit aussi le remappage


## Plaque de consigne : progression, puis l'action en cours et sa touche. `just_done` : action qui vient d'être
## réussie, montrée cochée en or pendant `DONE_FLASH` avant de passer à la suivante.
func _refresh_checklist(just_done := "") -> void:
	var hero := str(_hero_data().get("name", player.get("hero_id")))
	_checklist_title.text = tr("tuto.checklist_title") % [hero, model.done_count(), model.total()]
	_pips.total = model.total()
	_pips.done = model.done_count()
	_pips.update_minimum_size()
	_pips.queue_redraw()
	if _flash != null:
		_flash.kill()
		_flash = null
	var translate := func(k: String) -> String: return tr(k)
	var shown := model.goal(just_done)
	if not shown.is_empty():
		_checklist_lines.text = model.line(shown, translate)
		_checklist_lines.add_theme_color_override("font_color", UiTheme.GOLD)
		_goal_key.hide()
		_flash = create_tween()
		_flash.tween_interval(DONE_FLASH)
		_flash.tween_callback(_refresh_checklist)
		return
	_checklist_lines.remove_theme_color_override("font_color")
	var goal := model.current()
	_where.visible = goal.is_empty()
	_goal_key.visible = not goal.is_empty()
	if goal.is_empty():
		_checklist_lines.text = "✓  " + tr("tuto.done")
		_checklist_lines.add_theme_color_override("font_color", UiTheme.GOLD)
		return
	_checklist_lines.text = model.line(goal, translate)
	_goal_key.text = TutorialModel.goal_keys(goal, func(action: String) -> String:
		return Settings.binding_label(action, "kb"))


func _record(event: String, amount := 1.0) -> void:
	if not model.record(event, amount):
		return
	_refresh_checklist(model.last_done)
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
	_step_drill(_delta)


## Exercice du télégraphe, actif seulement quand esquiver est la consigne en cours et qu'aucun panneau n'est ouvert.
func _step_drill(delta: float) -> void:
	var active := str(model.current().get("id", "")) == "telegraph" and _open_panel == "" and not get_tree().paused
	var radius := float((_config.get("telegraph", {}) as Dictionary).get("radius", 2.5))
	match drill.step(delta, active):
		"announce":
			_drill_center = Vector3(player.global_position.x, 0.05, player.global_position.z)
			TelegraphDecal.spawn_disc(self, _drill_center, radius, _melee_color(), drill.windup)
			Audio.play("telegraph_faucheur", _drill_center)
		"strike":
			Fx.ground_hit(self, _drill_center, radius, _melee_color(), 0.35)
			Audio.play("imp_faucheur_masse", _drill_center)
			if TutorialModel.telegraph_dodged(_drill_center, player.global_position, radius):
				_record("telegraph_dodged")
			else:
				_show_combo_cue("tutorial_telegraph_missed")


## Rouge du corps à corps (`feedback.json > telegraph > colors > faucheur`).
func _melee_color() -> Color:
	var colors: Dictionary = (GameData.get_domain("feedback").get("telegraph", {}) as Dictionary).get("colors", {})
	return Color(str(colors.get("faucheur", "#E0331F")))


## Échap ferme un panneau ouvert (Vestiaire, Enclume) ; sinon il revient au menu Échap (`pause_menu.gd`), jamais
## directement à l'écran titre.
func _on_cancel() -> bool:
	if _open_panel == "":
		return false
	_close_panel()
	return true


## Progression de la checklist : un losange par action, plein et doré une fois réussie.
class Pips extends Control:
	const STEP := 13.0
	const HALF := 4.0
	var total := 0
	var done := 0

	func _init() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _get_minimum_size() -> Vector2:
		return Vector2(maxf(total, 1) * STEP, HALF * 2.0 + 2.0)

	func _draw() -> void:
		var y := size.y * 0.5
		for i in total:
			var c := Vector2(STEP * (i + 0.5), y)
			var pts := PackedVector2Array([c + Vector2(0, -HALF), c + Vector2(HALF, 0), c + Vector2(0, HALF),
					c + Vector2(-HALF, 0)])
			if i < done:
				draw_colored_polygon(pts, UiTheme.GOLD)
			else:
				pts.append(pts[0])
				draw_polyline(pts, Color(UiTheme.TEXT_DIM, 0.9), 1.2, true)

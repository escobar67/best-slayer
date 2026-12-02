extends CanvasLayer
## Écran de chargement du lancement de partie (GDD Menus & hub R11). Posé à la racine de l'arbre : il survit au
## changement de scène, recouvre le gel de la construction de l'arène, puis s'efface quand la partie est prête.
## Affiche les héros de la partie (cartes à la couleur du héros, « toi » repéré), le mode, la difficulté et la carte,
## une barre de progression réelle (chargement en arrière-plan de la scène) et une astuce de jeu avec sa phrase.
##
## Deux usages :
##  - solo : `LoadingScreen.launch(tree, scene_path, info)` charge la scène en arrière-plan et la pose ;
##  - en ligne : `NetSession` appelle `begin(tree, info)`, puis `progress(raw)` et `swapped()` ; `hold` garde l'écran
##    tant que la partie n'a pas démarré chez tous les joueurs (« en attente des autres joueurs »).
## Affichage seulement : aucune lecture ni écriture de la simulation. Sans écran (`--headless`, tests, serveur dédié),
## `begin` ne crée rien et `launch` change de scène directement, comme avant.
## `info` : {mode, difficulty, map (facultatif), players: [{slot, hero_id}] (vide = solo), my_slot}.

const Model := preload("res://src/ui/loading_model.gd")
const Portraits := preload("res://src/ui/hero_portraits.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const GameData := preload("res://src/core/game_data.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const LoadPolicy := preload("res://src/core/load_policy.gd")
const Rng := preload("res://src/core/rng.gd")

const NODE_NAME := "LoadingScreen"
const LAYER := 200

## Écran en cours (un seul à la fois).
static var current: Node
## Appelé à chaque image après la pose de la scène : vrai = rester (partie en ligne pas encore démarrée).
var hold: Callable = Callable()

var _cfg: Dictionary = Model.defaults()
var _info: Dictionary = {}
var _stage := Model.STAGE_LOAD
var _raw := 0.0
var _shown := 0.0
var _elapsed := 0.0
var _settled := 0
var _swapped := false
var _closing := false
var _path := ""
var _requested := false
var _frames := 0
var _tip := 0
var _tip_time := 0.0
var _root: Control
var _fill: Panel
var _stage_label: Label
var _tip_label: Label
var _quip_label: Label


## Crée l'écran avec `info` et le pose à la racine. Renvoie null sans écran (headless).
static func begin(tree: SceneTree, info: Dictionary) -> Node:
	if tree == null or not enabled():
		return null
	if current != null and is_instance_valid(current):
		current.queue_free()
	var screen: CanvasLayer = (load("res://src/ui/loading_screen.gd") as GDScript).new()
	screen.name = NODE_NAME
	screen.set("_info", info)
	tree.root.add_child(screen)
	current = screen
	return screen


## Réglages de la partie solo qui se lance (mode, difficulté, carte, héros de `MatchSettings`).
static func solo_info() -> Dictionary:
	return {"mode": str(MatchSettings.mode), "difficulty": str(MatchSettings.difficulty), "map": str(MatchSettings.map),
			"players": [], "my_slot": 0}


## Vrai si ce poste affiche l'écran (pas en `--headless`).
static func enabled() -> bool:
	return DisplayServer.get_name() != "headless"


## Solo : charge `path` derrière l'écran de chargement, puis change de scène. Sans écran : changement direct.
static func launch(tree: SceneTree, path: String, info: Dictionary = {}) -> void:
	var screen := begin(tree, info)
	if screen == null:
		tree.change_scene_to_file(path)
		return
	screen.set("_path", path)


## Partie en ligne : progression du chargement en arrière-plan (0 à 1).
static func progress(raw: float) -> void:
	if current != null and is_instance_valid(current):
		current.set("_raw", raw)


## Partie en ligne : la scène de l'arène est posée.
static func swapped() -> void:
	if current != null and is_instance_valid(current):
		current.call("_on_swapped")


## Partie en ligne : garde l'écran tant que `keep` renvoie vrai.
static func keep_while(keep: Callable) -> void:
	if current != null and is_instance_valid(current):
		current.set("hold", keep)


func _ready() -> void:
	layer = LAYER
	process_mode = Node.PROCESS_MODE_ALWAYS
	_cfg = Model.config(GameData.get_domain("hud"))
	_tip = Model.next_tip(0, int(_cfg["tip_count"]), 1 + int(Time.get_ticks_usec() % maxi(1, int(_cfg["tip_count"]))))
	_build()
	_show_tip()
	_root.modulate.a = 0.0
	create_tween().tween_property(_root, "modulate:a", 1.0, float(_cfg["fade_in_s"]))


func _exit_tree() -> void:
	if current == self:
		current = null


func _process(delta: float) -> void:
	_elapsed += delta
	_frames += 1
	_tip_time += delta
	if _tip_time >= float(_cfg["tip_seconds"]):
		_tip_time = 0.0
		_tip = Model.next_tip(_tip, int(_cfg["tip_count"]))
		_show_tip()
	if _path != "" and not _swapped and _frames >= 2:
		_drive_load()   # deux images d'abord : l'écran est dessiné avant que le chargement ne commence
	if _swapped:
		_settled += 1
		var waiting := hold.is_valid() and bool(hold.call())
		_set_stage(Model.STAGE_WAIT if waiting else Model.STAGE_BUILD)
		var give_up := _elapsed >= float(_cfg["max_show_s"])
		if not _closing and (give_up or (not waiting and Model.can_close(_elapsed, float(_cfg["min_show_s"]),
				_settled, int(_cfg["settle_frames"])))):
			_close()
	var target := Model.shown_progress(_stage, _raw, float(_cfg["load_share"]))
	_shown = maxf(_shown, move_toward(_shown, target, delta * 0.9))
	if _fill != null:
		_fill.anchor_right = clampf(_shown, 0.0, 1.0)


## Chargement de la scène en arrière-plan (solo) : demande, suivi, puis pose.
func _drive_load() -> void:
	if not _requested:
		_requested = true
		if not LoadPolicy.threaded_allowed() or ResourceLoader.load_threaded_request(_path) != OK:
			_swap(null)
			return
	var arr: Array = []
	var status := ResourceLoader.load_threaded_get_status(_path, arr)
	if not arr.is_empty():
		_raw = float(arr[0])
	if status == ResourceLoader.THREAD_LOAD_IN_PROGRESS:
		return
	_swap(ResourceLoader.load_threaded_get(_path) as PackedScene if status == ResourceLoader.THREAD_LOAD_LOADED else null)


func _swap(scene: PackedScene) -> void:
	var tree := get_tree()
	_raw = 1.0
	_set_stage(Model.STAGE_BUILD)
	if scene != null:
		tree.change_scene_to_packed(scene)
	else:
		tree.change_scene_to_file(_path)
	_on_swapped()


func _on_swapped() -> void:
	_swapped = true
	_raw = 1.0
	_set_stage(Model.STAGE_BUILD)


func _close() -> void:
	_closing = true
	_set_stage(Model.STAGE_READY)
	var tween := create_tween()
	tween.tween_property(_root, "modulate:a", 0.0, float(_cfg["fade_out_s"]))
	tween.tween_callback(queue_free)


func _set_stage(stage: String) -> void:
	if stage == _stage and _stage_label != null and _stage_label.text != "":
		return
	_stage = stage
	if _stage_label != null:
		_stage_label.text = tr(Model.stage_key(stage))


func _show_tip() -> void:
	if _tip_label == null:
		return
	var keys := Model.tip_keys(_tip)
	_tip_label.text = tr(keys["tip"])
	_quip_label.text = tr(keys["quip"])


# --- Construction (affichage seulement) --------------------------------------------------------------------

func _build() -> void:
	var waves: Dictionary = GameData.get_domain("arena_waves")
	_root = Control.new()
	_root.name = "Root"
	_root.mouse_filter = Control.MOUSE_FILTER_STOP   # les clics ne traversent pas vers l'arène en train de se poser
	add_child(_root)
	_root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var base := ColorRect.new()
	base.color = Color(0.03, 0.04, 0.06)
	_root.add_child(base)
	base.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_root.add_child(UiTheme.backdrop("bg_selection_heros", 0.55))
	var shade := ColorRect.new()
	shade.color = Color(0.0, 0.0, 0.0, 0.42)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var margin := MarginContainer.new()
	for side: String in ["left", "right"]:
		margin.add_theme_constant_override("margin_" + side, 96)
	margin.add_theme_constant_override("margin_top", 64)
	margin.add_theme_constant_override("margin_bottom", 56)
	_root.add_child(margin)
	margin.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 18)
	margin.add_child(column)
	column.add_child(_header(waves))
	var middle := CenterContainer.new()
	middle.size_flags_vertical = Control.SIZE_EXPAND_FILL
	column.add_child(middle)
	middle.add_child(_cards(waves))
	column.add_child(_footer())


## Titre, puis « Mode · Difficulté · Carte ».
func _header(waves: Dictionary) -> Control:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 4)
	var title := Label.new()
	title.text = tr("loading.title")
	title.theme_type_variation = &"HeaderLabel"
	title.add_theme_font_size_override("font_size", UiTheme.heading_size(46))
	box.add_child(title)
	var parts: Array[String] = []
	var mode := str(_info.get("mode", ""))
	if LaunchModel.MODES.has(mode):
		parts.append(str(LaunchModel.MODES[mode]))
	var difficulty := str(_info.get("difficulty", ""))
	if difficulty != "":
		parts.append(str(DifficultyRules.level(waves, difficulty).get("label", difficulty)))
	var map_id := str(_info.get("map", ""))
	if map_id != "":
		var maps: Dictionary = GameData.get_domain("arena_maps")
		var m := MapCatalog.entry(maps, map_id)
		# Carte et moment de la journée (« Cour des Astres · jour ») : la même cour existe de jour et de nuit
		parts.append(tr("map.button") % [tr(str(m.get("label_key", map_id))), tr(str(m.get("time_key", "")))]
			if m.has("time_key") else tr(str(m.get("label_key", map_id))))
	var line := Label.new()
	line.text = "  ·  ".join(parts)
	line.theme_type_variation = &"TechLabel"
	line.add_theme_font_size_override("font_size", 18)
	line.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	box.add_child(line)
	return box


## Une carte par joueur : portrait, nom, rôle, couleur du joueur ; « toi » marqué par le texte (pas la couleur seule).
func _cards(waves: Dictionary) -> Control:
	var row := HBoxContainer.new()
	row.name = "Cards"
	row.add_theme_constant_override("separation", 22)
	var cards := Model.cards(_info.get("players", []), str(MatchSettings.hero), int(_info.get("my_slot", 0)), waves)
	var count := cards.size()
	var width := 300.0 if count <= 2 else 250.0
	for c: Dictionary in cards:
		row.add_child(_card(c, width, count > 1))
	return row


func _card(c: Dictionary, width: float, show_slot: bool) -> Control:
	var panel := PanelContainer.new()
	panel.name = "Card%d" % int(c["slot"])
	panel.custom_minimum_size = Vector2(width, 0)
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.03, 0.04, 0.06, 0.82)
	style.border_width_top = 4
	style.border_color = c["color"]
	style.set_corner_radius_all(4)
	style.content_margin_left = 14
	style.content_margin_right = 14
	style.content_margin_top = 14
	style.content_margin_bottom = 14
	panel.add_theme_stylebox_override("panel", style)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 6)
	panel.add_child(box)
	var portrait := TextureRect.new()
	portrait.texture = Portraits.portrait(str(c["hero_id"]))
	portrait.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	portrait.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	portrait.custom_minimum_size = Vector2(0, width * 1.25)
	box.add_child(portrait)
	var name_label := Label.new()
	name_label.text = str(c["name"])
	name_label.theme_type_variation = &"HeaderLabel"
	name_label.add_theme_font_size_override("font_size", UiTheme.heading_size(34))
	name_label.add_theme_color_override("font_color", c["color"])
	name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	name_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART   # cartes de même largeur : un nom long passe à la ligne
	name_label.custom_minimum_size.x = width - 28.0
	box.add_child(name_label)
	var role := Label.new()
	role.text = str(c["role"])
	role.theme_type_variation = &"TechLabel"
	role.add_theme_font_size_override("font_size", 15)
	role.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	role.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(role)
	if show_slot:
		var tag := Label.new()
		tag.text = (tr("loading.slot_tag") % [int(c["slot"]), tr("loading.you")]) if bool(c["me"]) else "J%d" % int(c["slot"])
		tag.theme_type_variation = &"TechLabel"
		tag.add_theme_font_size_override("font_size", 15)
		tag.add_theme_color_override("font_color", c["slot_color"])
		tag.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		box.add_child(tag)
	return panel


## Barre, étape, astuce et phrase.
func _footer() -> Control:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	var track := Panel.new()
	track.name = "Track"
	track.custom_minimum_size = Vector2(0, 8)
	track.add_theme_stylebox_override("panel", UiTheme.bar_background())
	box.add_child(track)
	_fill = Panel.new()
	_fill.name = "Fill"
	_fill.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_fill.anchor_bottom = 1.0
	_fill.add_theme_stylebox_override("panel", UiTheme.bar_fill(UiTheme.ACCENT))
	track.add_child(_fill)
	_stage_label = Label.new()
	_stage_label.name = "Stage"
	_stage_label.theme_type_variation = &"TechLabel"
	_stage_label.add_theme_font_size_override("font_size", 16)
	_stage_label.add_theme_color_override("font_color", UiTheme.ACCENT)
	_stage_label.text = tr(Model.stage_key(_stage))
	box.add_child(_stage_label)
	var tip_head := Label.new()
	tip_head.text = tr("loading.tip_label")
	tip_head.theme_type_variation = &"TechLabel"
	tip_head.add_theme_font_size_override("font_size", 13)
	tip_head.add_theme_color_override("font_color", UiTheme.GOLD)
	box.add_child(tip_head)
	_tip_label = Label.new()
	_tip_label.name = "Tip"
	_tip_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_tip_label.add_theme_font_size_override("font_size", 20)
	box.add_child(_tip_label)
	_quip_label = Label.new()
	_quip_label.name = "Quip"
	_quip_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_quip_label.add_theme_font_size_override("font_size", 16)
	_quip_label.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	box.add_child(_quip_label)
	return box

extends Node3D
## Hub 3D (GDD Menus & hub) : atelier fermé d'environ 30 × 20 m, même héros et mêmes contrôles qu'en partie, aucun dégât subi.
## Stations : Porte de l'Arène (mode, graine, lancer), Garde-robe (fiche du héros), Tableau des records, mannequin.
## Géométrie construite en code (blocs provisoires — habillage = direction artistique).

const PlayerScene := preload("res://src/gameplay/player/player.tscn")
const Station := preload("res://src/levels/hub/hub_station.gd")
const Dummy := preload("res://src/levels/hub/training_dummy.gd")
const LaunchModel := preload("res://src/core/launch_model.gd")
const OptionsMenu := preload("res://src/ui/options_menu.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const ARENA := "res://src/levels/arena/arena.tscn"

const SIZE := Vector2(30.0, 20.0)

var player: CharacterBody3D
var _ui: CanvasLayer
var _panels: Dictionary = {}
var _seed_edit: LineEdit
var _seed_error: Label
var _open_panel := ""
var _options_menu: VBoxContainer


func _ready() -> void:
	Rng.begin_match(20261108)   # le Rng de présentation du hub (mannequin : critiques) ; sans effet sur une vraie partie
	get_tree().paused = false
	_build_world()
	_spawn_player()
	_build_stations()
	_build_ui()
	Music.set_target("arena", [0.8, 0.0, 0.0])


func _build_world() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.1, 0.07, 0.06)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.9, 0.55, 0.3)
	env.ambient_light_energy = 0.6
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55, 30, 0)
	sun.light_color = Color(1.0, 0.75, 0.5)
	add_child(sun)
	var floor_mat := ShaderMaterial.new()
	floor_mat.shader = preload("res://assets/shaders/fonderie_floor.gdshader")
	floor_mat.set_shader_parameter("stone_a", Color(0.20, 0.15, 0.11))   # parquet / dalles chaudes de l'atelier
	floor_mat.set_shader_parameter("stone_b", Color(0.24, 0.18, 0.13))
	floor_mat.set_shader_parameter("grout", Color(0.09, 0.07, 0.06))
	floor_mat.set_shader_parameter("tile_size", 1.4)
	_box(Vector3(SIZE.x, 1.0, SIZE.y), Vector3(0, -0.5, 0), Color(0.28, 0.24, 0.22), true, floor_mat)
	var h := 4.0
	var wall_mat := ShaderMaterial.new()
	wall_mat.shader = preload("res://assets/shaders/fonderie_wall.gdshader")
	wall_mat.set_shader_parameter("brick_a", Color(0.30, 0.20, 0.16))
	wall_mat.set_shader_parameter("brick_b", Color(0.36, 0.24, 0.18))
	for side in [-1, 1]:
		_box(Vector3(SIZE.x + 1.0, h, 1.0), Vector3(0, h * 0.5, side * (SIZE.y * 0.5 + 0.5)), Color(0.22, 0.18, 0.17), true, wall_mat)
		_box(Vector3(1.0, h, SIZE.y), Vector3(side * (SIZE.x * 0.5 + 0.5), h * 0.5, 0), Color(0.22, 0.18, 0.17), true, wall_mat)
	for p in [Vector3(-10, 3, -6), Vector3(10, 3, -6), Vector3(-10, 3, 6), Vector3(10, 3, 6), Vector3(0, 3, 0)]:
		var l := OmniLight3D.new()
		l.position = p
		l.light_color = Color(1.0, 0.65, 0.35)
		l.omni_range = 11.0
		l.light_energy = 1.3
		add_child(l)


func _box(size: Vector3, pos: Vector3, color: Color, collide: bool, override: Material = null) -> void:
	var body := StaticBody3D.new()
	body.position = pos
	var mesh := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	mesh.mesh = bm
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mesh.material_override = override if override != null else mat
	body.add_child(mesh)
	if collide:
		var cs := CollisionShape3D.new()
		var shape := BoxShape3D.new()
		shape.size = size
		cs.shape = shape
		body.add_child(cs)
	add_child(body)


func _spawn_player() -> void:
	player = PlayerScene.instantiate()
	player.set("hub_mode", true)
	player.position = Vector3(0, 0.5, 6.0)
	add_child(player)


func _build_stations() -> void:
	_station("arena_door", "PORTE DE L'ARÈNE", Vector3(0, 0, -8.0), Color(1.0, 0.4, 0.2))
	_station("wardrobe", "GARDE-ROBE", Vector3(-11.0, 0, 3.0), Color(0.4, 0.8, 1.0))
	_station("records", "TABLEAU DES RECORDS", Vector3(11.0, 0, 3.0), Color(1.0, 0.85, 0.3))
	_station("options", "ÉTABLI (OPTIONS)", Vector3(11.0, 0, -6.0), Color(0.6, 1.0, 0.6))
	var dummy := Dummy.new()
	dummy.position = Vector3(-9.0, 0.0, -5.0)
	add_child(dummy)


func _station(id: String, title: String, pos: Vector3, color: Color) -> void:
	var s := Station.new()
	s.station_id = id
	s.title = title
	s.color = color
	s.position = pos
	s.used.connect(_on_station_used)
	add_child(s)


# --- Interface ---------------------------------------------------------------------

func _build_ui() -> void:
	_ui = CanvasLayer.new()
	_ui.process_mode = Node.PROCESS_MODE_ALWAYS
	_ui.layer = 15
	add_child(_ui)
	_panels["arena_door"] = _make_door_panel()
	_panels["wardrobe"] = _make_text_panel("GARDE-ROBE", LaunchModel.hero_lines(_hero_data()))
	_panels["records"] = _make_text_panel("TABLEAU DES RECORDS", LaunchModel.records_lines((ProfileService.profile as Dictionary).get("stats", {})))
	_panels["options"] = _make_options_panel()
	for p: Control in _panels.values():
		p.visible = false
	var hint := Label.new()
	hint.text = "Hub  —  explore, entraîne-toi sur le mannequin, puis franchis la Porte de l'Arène.   [%s] interagir   [Échap] menu" % Settings.binding_label("interact", "kb")
	hint.position = Vector2(20, 12)
	hint.add_theme_color_override("font_outline_color", Color.BLACK)
	hint.add_theme_constant_override("outline_size", 6)
	_ui.add_child(hint)


func _hero_data() -> Dictionary:
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/fantassin.json"))
	return parsed if parsed is Dictionary else {}


func _shell(title: String) -> Array:
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_ui.add_child(root)
	var shade := ColorRect.new()
	shade.color = Color(0.03, 0.02, 0.05, 0.75)
	root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(620, 0)
	box.add_theme_constant_override("separation", 12)
	center.add_child(box)
	var t := Label.new()
	t.text = title
	t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	t.add_theme_font_size_override("font_size", 40)
	t.add_theme_color_override("font_outline_color", Color.BLACK)
	t.add_theme_constant_override("outline_size", 8)
	box.add_child(t)
	return [root, box]


func _button(parent: Control, text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(560, 52)
	b.add_theme_font_size_override("font_size", 22)
	b.pressed.connect(action)
	parent.add_child(b)
	return b


func _make_text_panel(title: String, lines: Array) -> Control:
	var s := _shell(title)
	var box: VBoxContainer = s[1]
	for ln in lines:
		var l := Label.new()
		l.text = str(ln)
		l.add_theme_font_size_override("font_size", 20)
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		box.add_child(l)
	_button(box, "Fermer", _close_panel)
	return s[0]


func _make_door_panel() -> Control:
	var s := _shell("PORTE DE L'ARÈNE")
	var box: VBoxContainer = s[1]
	if ProfileService.has_suspend():
		var info: Dictionary = ProfileService.suspend_info()
		var e := float(info.get("elapsed", 0.0))
		_button(box, "Reprendre la partie  —  vague %d, %s" % [int(info.get("wave", 0)), LaunchModel.format_time(e)], _resume)
	for mode: String in LaunchModel.MODES:
		_button(box, LaunchModel.MODES[mode], _launch.bind(mode))
	var row := HBoxContainer.new()
	var l := Label.new()
	l.text = "Graine :"
	row.add_child(l)
	_seed_edit = LineEdit.new()
	_seed_edit.placeholder_text = "vide = au hasard  (code BS-… ou n'importe quel mot)"
	_seed_edit.custom_minimum_size = Vector2(440, 40)
	row.add_child(_seed_edit)
	box.add_child(row)
	_seed_error = Label.new()
	_seed_error.add_theme_color_override("font_color", Color(1, 0.4, 0.35))
	box.add_child(_seed_error)
	_button(box, "Retour au hub", _close_panel)
	return s[0]


func _make_options_panel() -> Control:
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_ui.add_child(root)
	var shade := ColorRect.new()
	shade.color = Color(0.03, 0.02, 0.05, 0.85)
	root.add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	root.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_options_menu = OptionsMenu.new()
	_options_menu.closed.connect(_close_panel)
	center.add_child(_options_menu)
	return root


func _on_station_used(id: String) -> void:
	if not _panels.has(id):
		return
	_open_panel = id
	(_panels[id] as Control).visible = true
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _close_panel() -> void:
	if _open_panel != "":
		(_panels[_open_panel] as Control).visible = false
	_open_panel = ""
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _input(event: InputEvent) -> void:
	if _open_panel != "" and event.is_action_pressed("ui_cancel"):
		if _open_panel == "options" and _options_menu.is_capturing():
			return
		_close_panel()
		get_viewport().set_input_as_handled()
	elif _open_panel == "" and event.is_action_pressed("ui_cancel"):
		get_tree().change_scene_to_file("res://src/ui/main_menu.tscn")
		get_viewport().set_input_as_handled()


func _launch(mode: String) -> void:
	var parsed := LaunchModel.parse_seed(_seed_edit.text)
	if not bool(parsed["ok"]):
		_seed_error.text = str(parsed["error"])
		return
	if ProfileService.has_suspend():
		ProfileService.take_suspend(-1, "")   # R12 : une nouvelle partie abandonne la partie suspendue
	MatchSettings.mode = mode
	MatchSettings.seed = int(parsed["seed"])
	get_tree().paused = false
	get_tree().change_scene_to_file(ARENA)


func _resume() -> void:
	var data: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	if data.is_empty():
		_seed_error.text = "Partie suspendue illisible ou d'une autre version : comptée comme abandon."
		return
	MatchSettings.mode = str(data.get("mode", "complete"))
	MatchSettings.seed = int(data.get("seed", 0))
	MatchSettings.resume = data
	get_tree().paused = false
	get_tree().change_scene_to_file(ARENA)

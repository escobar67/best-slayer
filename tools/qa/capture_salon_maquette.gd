extends SceneTree
## Rendus de base des maquettes du salon PvP (fil « Refaire l'écran de salon PvP en AAA », 2026-12-18) :
## 1. « veillee.png » : diorama de nuit, les deux Fanaux face à face (le mien froid à gauche, l'adverse cuivre au fond à
##    droite), mes deux héros au premier plan, les adversaires en contre-jour près de leur Fanal ;
## 2. « cut-<héros>.png » : chaque héros seul, fond transparent (plateau `hero_stage.gd`), pour les compositions 2D.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1920x1080 -s res://tools/qa/capture_salon_maquette.gd -- [dossier]

const Roster := preload("res://src/gameplay/player/hero_roster.gd")

var _out := ""
var _frames := 0
var _world: Node3D
var _stage: SubViewportContainer
var _cut_i := 0
var _cut_wait := 0
var _done_world := false
var _arena_mode := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/salon-pvp-maquettes/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var gd := load("res://src/core/game_data.gd") as Script
	if int(gd.call("get_state")) == 0:
		gd.call("load_all")


func _hero(id: String, pos: Vector3, yaw_deg: float) -> Node3D:
	var host: Node = _world
	var stage: Node = load("res://src/ui/hero_stage.gd").new()
	# On ne garde du plateau que le modèle posé : plus simple, on rejoue sa logique en appelant show_hero dans un plateau
	# caché, puis on déplace le modèle dans le monde.
	root.add_child(stage)
	stage.call("show_hero", id)
	var model: Node3D = stage.get("_model")
	model.get_parent().remove_child(model)
	host.add_child(model)
	model.global_position = pos
	model.rotation.y = deg_to_rad(yaw_deg)
	stage.queue_free()
	return model


func _build_world(gd: Script) -> void:
	_world = Node3D.new()
	root.add_child(_world)
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color("#07090d")
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	e.ambient_light_color = Color("#3a4658")
	e.ambient_light_energy = 0.25
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	e.glow_enabled = true
	e.glow_intensity = 0.9
	e.glow_bloom = 0.08
	e.fog_enabled = true
	e.fog_light_color = Color("#141a24")
	e.fog_density = 0.006
	e.volumetric_fog_enabled = true
	e.volumetric_fog_density = 0.012
	e.volumetric_fog_albedo = Color("#9aa6b8")
	env.environment = e
	_world.add_child(env)
	var moon := DirectionalLight3D.new()
	moon.light_color = Color("#BCD0E6")
	moon.light_energy = 0.55
	moon.shadow_enabled = true
	moon.rotation_degrees = Vector3(-38, 120, 0)
	_world.add_child(moon)
	var floor_mi := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(120, 120)
	floor_mi.mesh = pm
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color("#15171b")
	fm.roughness = 0.42
	floor_mi.material_override = fm
	_world.add_child(floor_mi)
	var layout: Dictionary = gd.call("get_domain", "arena_debordement").get("layout", {})
	var deb: Dictionary = (gd.call("get_domain", "pvp").get("modes", {}) as Dictionary).get("debordement", {})
	var colors := {"bleu": Color("#BCD0E6"), "rouge": Color("#E8A25A")}
	var spots := {"bleu": Vector3(-9, 0, -7), "rouge": Vector3(15, 0, -30)}
	for team: String in ["bleu", "rouge"]:
		var f := StaticBody3D.new()
		f.set_script(load("res://src/gameplay/pvp/fanal.gd"))
		_world.add_child(f)
		f.call("setup", team, layout, deb)
		f.position = spots[team]
		f.call("set_ring_color", colors[team])
		var glow := OmniLight3D.new()
		glow.light_color = colors[team]
		glow.light_energy = 14.0 if team == "rouge" else 5.0
		glow.omni_range = 34.0
		glow.shadow_enabled = true
		glow.position = spots[team] + Vector3(0, 7.5, 2.5)
		_world.add_child(glow)
	# Mes héros au premier plan, éclairés par mon Fanal ; les adversaires près du leur, en contre-jour cuivre.
	_hero("severe", Vector3(-1.6, 0, 1.6), -25)
	_hero("fantassin", Vector3(-3.6, 0, 0.2), 180 - 5)
	_hero("breche", Vector3(11.5, 0, -23), 215)
	_hero("demain_9", Vector3(14.5, 0, -22), 200)
	var key := SpotLight3D.new()
	key.light_color = Color("#D6E2F0")
	key.light_energy = 6.0
	key.spot_range = 14.0
	key.spot_angle = 32.0
	key.shadow_enabled = true
	key.position = Vector3(1.5, 5, 7)
	_world.add_child(key)
	key.look_at(Vector3(-2.6, 1, 1.0))
	var cam := Camera3D.new()
	_world.add_child(cam)
	cam.position = Vector3(-0.5, 1.5, 7.2)
	cam.fov = 52.0
	cam.look_at(Vector3(2.0, 2.4, -10))
	cam.make_current()


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == 2:
		if OS.get_cmdline_user_args().has("arene"):
			_arena_mode = true
			_world = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
			root.add_child(_world)
		else:
			_build_world(load("res://src/core/game_data.gd") as Script)
	if _arena_mode and _frames < 140:
		for n in root.find_children("*", "CanvasLayer", true, false):
			(n as CanvasLayer).visible = false
		for e: Node in root.get_tree().get_nodes_in_group("enemy"):
			e.queue_free()
		if _frames == 100:
			_stage_arena()
		return false
	if _frames < 3:
		return false
	if not _done_world:
		if _frames == (160 if _arena_mode else 90):
			root.get_viewport().get_texture().get_image().save_png(ProjectSettings.globalize_path(_out.path_join("veillee.png")))
			print("capture veillee.png")
			_done_world = true
			_world.queue_free()
			if _arena_mode:
				return true
		return false
	if _stage == null:
		_stage = load("res://src/ui/hero_stage.gd").new()
		root.add_child(_stage)
		_stage.size = Vector2(900, 1400)
		_stage.position = Vector2.ZERO
		_cut_wait = 0
		_stage.call("show_hero", Roster.IDS[_cut_i])
		return false
	_cut_wait += 1
	if _cut_wait == 40:
		var vp := _stage.get_child(0) as SubViewport
		var id: String = Roster.IDS[_cut_i]
		vp.get_texture().get_image().save_png(ProjectSettings.globalize_path(_out.path_join("cut-%s.png" % id)))
		print("capture cut-", id)
		_cut_i += 1
		_cut_wait = 0
		if _cut_i >= Roster.IDS.size():
			return true
		_stage.call("show_hero", Roster.IDS[_cut_i])
	return _frames > 4000


## Mode « arene » : la vraie arène du Débordement ; caméra derrière mes héros, au pied de mon Fanal, longue focale vers
## le Fanal adverse (il paraît proche et menaçant).
func _stage_arena() -> void:
	var director := _world.get_node_or_null("DebordementDirector")
	if director != null:
		director.set_process(false)
	for h: Node in root.get_tree().get_nodes_in_group("player"):
		if h is Node3D:
			(h as Node3D).visible = false
			h.set_process(false)
			h.set_physics_process(false)
	var mine: Node3D = director.call("fanal", "bleu")
	var theirs: Node3D = director.call("fanal", "rouge")
	var a := mine.global_position
	var b := theirs.global_position
	var fwd := (b - a).normalized()
	var side := fwd.cross(Vector3.UP).normalized()
	var base := a + fwd * 9.0
	var s1 := _hero("severe", base + side * -0.6 + fwd * 1.0, 0)
	var s2 := _hero("fantassin", base + side * -2.6, 0)
	s1.look_at(s1.global_position + fwd, Vector3.UP, false)
	s2.look_at(s2.global_position + fwd, Vector3.UP, true)
	s1.rotate_y(deg_to_rad(-28))
	s2.rotate_y(deg_to_rad(18))
	var e1 := _hero("breche", b - fwd * 8.0 + side * -1.5, 0)
	var e2 := _hero("demain_9", b - fwd * 8.5 + side * 1.8, 0)
	e1.look_at(e1.global_position - fwd, Vector3.UP, false)
	e2.look_at(e2.global_position - fwd, Vector3.UP, false)
	director.call("apply_team_colors")
	var cam := Camera3D.new()
	_world.add_child(cam)
	cam.global_position = base - fwd * 7.5 + side * 0.4 + Vector3(0, 4.0, 0)
	cam.fov = float(OS.get_cmdline_user_args()[2]) if OS.get_cmdline_user_args().size() > 2 else 30.0
	cam.look_at(b + Vector3(0, 2.5, 0))
	cam.make_current()

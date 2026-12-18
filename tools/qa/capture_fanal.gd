extends SceneTree
## Captures du Fanal du Débordement (tour-lanterne, `fanal_look.gd`) dans l'arène PvP, sans attendre le boss :
## vue de jeu (hauteur d'œil de la caméra à l'épaule, à 12 m), de biais (16 m), de près, d'ensemble (en hauteur), pour plusieurs
## états posés d'un coup : pression 0 / 0,5 / 1 et PV 100 % / 40 % / 0. Mode daltonien forcé à « none », non enregistré.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1600x900 -s res://tools/qa/capture_fanal.gd \
##     -- [dossier] [états, ex. « p0-hp100,p100-hp0 »] [vues, ex. « jeu,pres,jeu_moi » (_moi : tour du joueur)] [studio]
## « studio » : le Fanal seul sur un sol nu, lune froide et lueur chaude (réglage rapide du modèle, sans l'arène).
## Fichiers : <dossier>/fanal-<vue>-p<pression %>-hp<PV %>.png (défaut : production/qa/evidence/pvp-fanal/)

const STATES := [[0.0, 1.0], [0.5, 1.0], [1.0, 1.0], [0.5, 0.4], [1.0, 0.4], [1.0, 0.0]]
## Vue → [recul depuis le Fanal (m, vers le centre), décalage latéral (m), hauteur de l'œil (m), hauteur visée (m), champ]
const VIEWS := {"jeu": [15.0, 8.0, 2.5, 4.5, 75.0], "loin": [30.0, -4.0, 2.5, 4.5, 75.0], "ensemble": [17.0, 7.0, 8.5, 5.0, 60.0], "pres": [10.0, -4.0, 3.4, 5.0, 65.0],
	"haut": [9.0, 5.0, 9.0, 1.5, 60.0]}

var _arena: Node
var _frames := 0
var _out := ""
var _cam: Camera3D
var _states: Array = []
var _views: Array = []
var _state := 0
var _view := 0
var _wait := 0
var _studio_f: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/pvp-fanal/"
	for s: Array in STATES:
		var tag := "p%d-hp%d" % [roundi(float(s[0]) * 100.0), roundi(float(s[1]) * 100.0)]
		if args.size() < 2 or args[1] == "" or tag in args[1].split(","):
			_states.append([s[0], s[1], tag])
	_views = Array(args[2].split(",")) if args.size() > 2 else ["jeu", "loin", "pres"]
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"   # non enregistré
	if args.size() > 3 and args[3] == "studio":
		_studio()
		return
	_arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	root.add_child(_arena)


## Scène nue : sol sombre, lune froide (clé), lueur chaude (contre-jour), le Fanal bleu à sa place.
func _studio() -> void:
	var gd := load("res://src/core/game_data.gd") as Script
	if int(gd.call("get_state")) == 0:
		gd.call("load_all")
	_arena = Node3D.new()
	root.add_child(_arena)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color("#0c1016")
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color("#5a6a84")
	env.environment.ambient_light_energy = 0.35
	env.environment.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.environment.glow_enabled = true
	_arena.add_child(env)
	var moon := DirectionalLight3D.new()
	moon.light_color = Color("#D8E4F0")
	moon.light_energy = 0.9
	moon.shadow_enabled = true
	moon.rotation_degrees = Vector3(-48, 140, 0)
	_arena.add_child(moon)
	var warm := OmniLight3D.new()
	warm.light_color = Color("#E8A25A")
	warm.light_energy = 3.0
	warm.omni_range = 16.0
	warm.position = Vector3(31, 3.5, -6)
	_arena.add_child(warm)
	var floor_mi := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(80, 80)
	floor_mi.mesh = pm
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color("#1c1f25")
	fm.roughness = 0.6
	floor_mi.material_override = fm
	_arena.add_child(floor_mi)
	var f := StaticBody3D.new()
	f.set_script(load("res://src/gameplay/pvp/fanal.gd"))
	_arena.add_child(f)
	f.call("setup", "bleu", gd.call("get_domain", "arena_debordement").get("layout", {}),
		(gd.call("get_domain", "pvp").get("modes", {}) as Dictionary).get("debordement", {}))
	f.position = Vector3(24, 0, 0)
	_studio_f = f


func _fanal() -> Node3D:
	if _studio_f != null:
		return _studio_f
	var director := _arena.get_node_or_null("DebordementDirector")
	if director == null:
		return null
	director.set_process(false)   # la capture pose la pression elle-même
	return director.call("fanal", "bleu") as Node3D


func _pose(f: Node3D, pressure: float, hp: float) -> void:
	f.set("health", float(f.get("max_health")) * hp)
	f.set("is_dead", hp <= 0.0)
	f.set_process(false)
	var look: Node3D = f.get("look")
	look.set("collapsed", false)
	look.set("_collapse_t", 0.0)
	look.call("set_pressure", pressure)
	look.call("set_health_ratio", hp, true)
	for i in 40:
		look.call("tick", 0.1)
	if hp <= 0.0:   # la flamme est d'abord descendue : elle s'éteint de là
		look.call("collapse", true)
		look.call("tick", 0.1)


func _place(f: Node3D, v: Array, fov_scale := 1.0) -> void:
	if _cam == null:
		_cam = Camera3D.new()
		_cam.name = "ShotCam"
		_arena.add_child(_cam)
	var to_centre := Vector3(-signf(f.global_position.x), 0, 0)
	_cam.global_position = f.global_position + to_centre * float(v[0]) + Vector3(0, float(v[2]), float(v[1]))
	_cam.look_at(f.global_position + Vector3(0, float(v[3]), 0))
	_cam.fov = float(v[4]) * fov_scale
	_cam.make_current()


func _process(_d: float) -> bool:
	_frames += 1
	for n in _arena.get_children() + root.find_children("*", "CanvasLayer", true, false):
		if n is CanvasLayer:
			(n as CanvasLayer).visible = false
	var f := _fanal()
	if f == null or _frames < (20 if _studio_f != null else 90):
		return _frames > 3000
	# Pas de trou d'occlusion du héros (trame de Bayer) : le héros rangé hors du cadre le projetait sur le haut des
	# remparts, que les juges voyaient « pixelisé » (2026-12-18)
	for occ: Node in root.find_children("*", "Node", true, false):
		var occ_s := occ.get_script() as Script
		if occ_s != null and occ_s.resource_path == "res://src/vfx/hero_occlusion.gd":
			occ.set_process(false)
			occ.call("release")
	# Aucun monstre : la capture juge la machine, et un héros tué désaturerait l'image (fin de partie)
	for e: Node in root.get_tree().get_nodes_in_group("enemy"):
		e.queue_free()
	# Héros (bots) rangés près de leur départ, loin du cadre : ils se postaient devant la machine (2026-12-17)
	if _studio_f == null:
		var k := 0
		for h: Node in root.get_tree().get_nodes_in_group("player"):
			if h is CharacterBody3D:
				(h as CharacterBody3D).global_position = Vector3(-20.0, 0.1, -6.0 + 4.0 * float(k))
				(h as CharacterBody3D).velocity = Vector3.ZERO
				k += 1
	if _wait > 0:
		_wait -= 1
		if _wait == 0:
			var name := "fanal-%s-%s.png" % [_views[_view], _states[_state][2]]
			root.get_viewport().get_texture().get_image().save_png(ProjectSettings.globalize_path(_out.path_join(name)))
			print("capture ", name)
			_view += 1
			if _view >= _views.size():
				_view = 0
				_state += 1
		return _state >= _states.size()
	_pose(f, float(_states[_state][0]), float(_states[_state][1]))
	# vue « <vue>_moi » : la tour filmée est celle du joueur (bannières alliées) ; sinon, la tour adverse
	var vname := str(_views[_view])
	_team_view(f, vname.ends_with("_moi"))
	_place(f, VIEWS[vname.trim_suffix("_moi")])
	_wait = 14
	return false


## Bannières vues depuis l'équipe de la tour filmée (`mine`) ou depuis l'équipe d'en face.
func _team_view(f: Node3D, mine: bool) -> void:
	var layout := _arena.find_child("DebordementLayout", true, false)
	if layout == null or not layout.has_method("set_team_view"):
		return
	var team := str(f.get("pvp_team"))
	var other := "rouge" if team == "bleu" else "bleu"
	layout.call("set_team_view", team if mine else other, Color("#BCD0E6"), Color("#E8A25A"))

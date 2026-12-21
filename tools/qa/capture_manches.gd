extends SceneTree
## Captures des Manches de la Faille (GDD multijoueur-pvp.md D7), depuis la caméra de jeu, en français, sans mode
## daltonien (réglages forcés en mémoire, rien n'est enregistré). Une scène par lancement :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1600x900 -s res://tools/qa/capture_manches.gd \
##     -- <scène> [dossier]
## Scènes : boutique (offres ouvertes), intro (« Manche 1 » + compte à rebours), combat (duel 2v2, repères d'équipe),
## braise (la Braise brûle et se prend), faille (héros dehors : voile violet, rideau qui se referme), gardien (le
## Gardien sort de la Faille), manche (manche gagnée), fin (écran de fin des manches).
## Fichiers : <dossier>/manches-<scène>.png (défaut : production/qa/evidence/manches/)

const Director := preload("res://src/gameplay/pvp/manches_director.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")

var _arena: Node
var _frames := 0
var _out := ""
var _scene := "combat"
var _mark := -1
var _done_setup := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_scene = args[0] if args.size() > 0 else "combat"
	_out = args[1] if args.size() > 1 else "res://production/qa/evidence/manches/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	TranslationServer.set_locale("fr")
	var settings := root.get_node_or_null("Settings")
	if settings != null and settings.get("gameplay") is Dictionary:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var game_data := load("res://src/core/game_data.gd") as GDScript
	game_data.call("reload_if_loaded")
	_arena = (load("res://src/levels/pvp/manches_arena.tscn") as PackedScene).instantiate()
	root.add_child(_arena)


func _shot() -> void:
	var img := root.get_viewport().get_texture().get_image()
	var file := "manches-%s.png" % _scene
	img.save_png(ProjectSettings.globalize_path(_out.path_join(file)))
	print("capture ", file)


func _heroes(director: Node, team: String) -> Array:
	return director.call("team_heroes", team)


## Pose un héros (et l'oriente vers `look`) ; PV pleins.
func _pin(h: Node3D, at: Vector3, look := Vector3.INF) -> void:
	h.global_position = at
	h.set("velocity", Vector3.ZERO)
	if h.get("max_health") != null and not bool(h.get("_dead")):
		h.set("health", h.get("max_health"))
	if look != Vector3.INF:
		var body := h.get_node_or_null("Body") as Node3D
		var yaw := atan2(-(look.x - at.x), -(look.z - at.z))
		if body != null:
			body.global_rotation.y = yaw


func _cam_yaw(yaw: float) -> void:
	var me := _arena.get_node_or_null("Player") as Node3D
	var pivot := me.get_node_or_null("CameraPivot") as Node3D if me != null else null
	if pivot != null:
		pivot.global_rotation.y = yaw


func _process(_d: float) -> bool:
	_frames += 1
	if _frames % 30 == 0:
		print("image ", _frames)
	var director := _arena.get_node_or_null("ManchesDirector")
	if director == null or _frames < 20:
		return _frames > 4000
	if not _done_setup:
		_done_setup = true
		var c: Dictionary = (director.get("cfg") as Dictionary).duplicate(true)   # réglages du jeu en lecture seule
		c["shop_s"] = 60.0 if _scene == "boutique" else 0.5
		c["shop_min_s"] = 60.0 if _scene == "boutique" else 0.5
		c["intro_s"] = 3.0 if _scene == "intro" else 0.5
		(c["gardien"] as Dictionary)["at_s"] = 1.0 if _scene == "gardien" else 999.0
		director.set("cfg", c)
	var phase := int(director.get("phase"))
	var me := _arena.get_node_or_null("Player") as Node3D
	if _scene != "boutique":
		var lu := _arena.get_node_or_null("LevelUpUI") as CanvasLayer
		if lu != null:
			lu.visible = false
	var ready := false
	match _scene:
		"boutique":
			ready = phase == Director.Phase.SHOP and float(director.get("phase_time")) > 1.2
		"intro":
			ready = phase == Director.Phase.INTRO and float(director.get("phase_time")) > 0.9
		"combat", "braise", "faille", "gardien":
			if phase == Director.Phase.FIGHT:
				if _mark < 0:
					_mark = _frames
				_stage(director, me)
				ready = _frames - _mark > (90 if _scene == "gardien" else 45)
				if _scene == "braise":   # la Braise se prend en 5 s : on la saisit à moitié remplie, avant la fin de la manche
					ready = float((director.get("braise") as Dictionary).get("value", 0.0)) >= 0.35
		"manche":
			if phase == Director.Phase.FIGHT and _mark < 0:
				_mark = _frames
				for h: Node3D in _heroes(director, "bleu"):
					Combat.hit(h, float(h.get("max_health")) * 10.0, Vector3.ZERO, 0.0, {"team": "enemy", "type": "faille", "soft": true})
			ready = phase == Director.Phase.OUTRO and float(director.get("phase_time")) > 1.1   # après le coup décisif
		"fin":
			if phase == Director.Phase.FIGHT and _mark < 0:
				_mark = _frames
				director.set("score", {"rouge": 3, "bleu": 2})
				director.set("played", 5)
				for h: Node3D in _heroes(director, "bleu"):
					Combat.hit(h, float(h.get("max_health")) * 10.0, Vector3.ZERO, 0.0, {"team": "enemy", "type": "faille", "soft": true})
			ready = bool(director.get("finished")) and _frames - _mark > 260
	if ready:
		_shot()
		return true
	return _frames > 4000


## Mise en place d'une scène de combat : heure de la manche et places des héros, tenues à chaque image.
func _stage(director: Node, me: Node3D) -> void:
	var reds: Array = _heroes(director, "rouge")
	var blues: Array = _heroes(director, "bleu")
	var ally: Node3D = reds[1] if reds.size() > 1 and reds[0] == me else reds[0]
	match _scene:
		"combat":
			director.set("round_time", 12.0)
			_pin(me, Vector3(-6.0, 0.1, 1.0), Vector3(3.0, 0.0, 0.0))
			_pin(ally, Vector3(-4.0, 0.1, -3.5), Vector3(3.0, 0.0, -2.0))
			_pin(blues[0], Vector3(2.5, 0.1, 1.5), Vector3(-6.0, 0.0, 1.0))
			_pin(blues[1], Vector3(4.0, 0.1, -2.5), Vector3(-4.0, 0.0, -3.5))
			_cam_yaw(-PI / 2.0)
		"braise":
			director.set("round_time", maxf(float(director.get("round_time")), 24.0))
			_pin(me, Vector3(-1.5, 0.1, 6.5), Vector3(0.0, 0.0, 0.0))
			_pin(ally, Vector3(0.6, 0.1, 0.8))
			_pin(blues[0], Vector3(10.0, 0.1, -3.0), Vector3(0.0, 0.0, 0.0))
			_pin(blues[1], Vector3(11.0, 0.1, 2.0), Vector3(0.0, 0.0, 0.0))
			_cam_yaw(0.0)
		"faille":
			director.set("round_time", maxf(float(director.get("round_time")), 36.0))
			_pin(me, Vector3(-12.5, 0.1, 0.0), Vector3(0.0, 0.0, 0.0))
			_pin(ally, Vector3(-4.0, 0.1, 2.0))
			_pin(blues[0], Vector3(5.0, 0.1, -2.0), Vector3(-4.0, 0.0, 2.0))
			_pin(blues[1], Vector3(6.0, 0.1, 2.5), Vector3(-4.0, 0.0, 2.0))
			_cam_yaw(-PI / 2.0)
		"gardien":
			director.set("round_time", maxf(float(director.get("round_time")), 2.0))
			_pin(me, Vector3(2.5, 0.1, -6.0), Vector3(0.0, 0.0, -14.0))   # caméra hors du brasero central
			_pin(ally, Vector3(-1.0, 0.1, -7.0))
			_pin(blues[0], Vector3(9.0, 0.1, 4.0))
			_pin(blues[1], Vector3(10.0, 0.1, 6.0))
			_cam_yaw(0.0)
			var g: Variant = director.get("gardien")
			if g is Node3D and is_instance_valid(g):
				(g as Node3D).set_physics_process(false)   # le Gardien reste à sa sortie, de face

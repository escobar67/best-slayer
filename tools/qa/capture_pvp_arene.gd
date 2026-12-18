extends SceneTree
## Captures de l'arène du Débordement (lot 4), depuis la CAMÉRA DE JEU du joueur (moitié rouge), sans HUD ni monstres :
## départ, son Fanal et ses étendards, herse fermée puis ouverte, fosse, dos au mur et dans un angle (la caméra ne
## doit jamais entrer dans un mur), Chair lourde, Brouillard ; plus une vue d'ensemble en hauteur (caméra libre).
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1600x900 -s res://tools/qa/capture_pvp_arene.gd \
##     -- [dossier] [vues, ex. « depart,mur »]
## Fichiers : <dossier>/arene-<vue>.png (défaut : production/qa/evidence/pvp-arene/). Mode daltonien forcé à « none »,
## non enregistré.

## Vue → [position du héros (x, z), point regardé (x, y, z), tangage (°), action avant la vue] ; cour de 80 m
## (muret à 40 m, Fanal à 32 m) depuis le 2026-12-18.
const VIEWS := [
	["depart", Vector2(-25.0, 0.0), Vector3(0.0, 1.0, 0.0), -10.0, ""],
	["fanal", Vector2(-19.5, 5.0), Vector3(-32.0, 2.5, 0.0), -4.0, ""],
	["fosse", Vector2(-15.5, -6.0), Vector3(0.0, 0.5, 0.0), -12.0, ""],
	["breche", Vector2(-6.5, 20.0), Vector3(0.0, 1.2, 25.0), -8.0, ""],
	["breche-ouverte", Vector2(-6.5, 20.0), Vector3(0.0, 1.2, 25.0), -8.0, "open"],
	["mur", Vector2(-39.4, 9.0), Vector3(0.0, 1.0, 9.0), -10.0, "close"],
	["angle", Vector2(-39.3, -39.3), Vector3(0.0, 1.0, 0.0), -25.0, ""],
	["mur-central", Vector2(-0.9, 33.0), Vector3(-27.0, 1.0, 33.0), -10.0, ""],
	["voies", Vector2(-21.0, 24.0), Vector3(-16.0, 0.0, 36.0), -16.0, ""],
	["fond-haut", Vector2(-25.0, 0.0), Vector3(40.0, 9.0, 0.0), 0.0, "zoom"],
	["fond-tele", Vector2(-25.0, 0.0), Vector3(40.0, 9.0, 0.0), 0.0, "tele"],
	["ensemble", Vector2(-25.0, 0.0), Vector3(4.0, 0.0, 0.0), 0.0, "free"],
	["chair-lourde", Vector2(-19.5, 2.0), Vector3(0.0, 1.0, 2.0), -14.0, "curse_heavy"],
	["chair-lourde-profil", Vector2(-19.5, 2.0), Vector3(0.0, 1.0, 2.0), -14.0, "profile"],
	["brouillard", Vector2(-19.5, 2.0), Vector3(0.0, 1.0, 2.0), -10.0, "curse_fog"],
]
## Images laissées à la caméra (bras à ressort, épaule) et aux fondus avant la capture.
const SETTLE := 26
const SETTLE_CURSE := 70

var _arena: Node
var _frames := 0
var _out := ""
var _views: Array = []
var _i := -1
var _wait := 0
var _cam: Camera3D
## Malédiction tenue pendant la mise au point (le rendu logiciel est lent : sur l'horloge du match, la Chair lourde
## de 12 s expirait avant la vue de profil).
var _curse := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/pvp-arene/"
	for v: Array in VIEWS:
		if args.size() < 2 or args[1] == "" or str(v[0]) in args[1].split(","):
			_views.append(v)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"   # non enregistré
	_arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	_arena.set("pvp_clock_offset_s", 100.0)   # envois ouverts à 1:30
	root.add_child(_arena)


func _game_cam(p: Node3D) -> Camera3D:
	var c := p.get_node_or_null("CameraPivot/SpringArm3D/Camera3D") as Camera3D
	if c != null:
		c.make_current()
	return c


func _pose(p: Node3D, v: Array) -> void:
	var at: Vector2 = v[1]
	var look: Vector3 = v[2]
	p.global_position = Vector3(at.x, 0.1, at.y)
	p.set("velocity", Vector3.ZERO)
	var d := look - (p.global_position + Vector3.UP * 1.6)
	var pivot := p.get_node("CameraPivot") as Node3D
	pivot.global_rotation.y = atan2(-d.x, -d.z)
	(p.get_node("CameraPivot/SpringArm3D") as Node3D).rotation.x = deg_to_rad(float(v[3]))


func _act(action: String, p: Node3D, director: Node) -> void:
	var layout := _arena.get_node_or_null("DebordementLayout")
	match action:
		"open":
			layout.call("set_breaches", true)
		"close":
			layout.call("set_breaches", false)
		"free":
			if _cam == null:
				_cam = Camera3D.new()
				_arena.add_child(_cam)
			_cam.global_position = Vector3(-48.0, 41.0, 0.0)
			_cam.look_at(Vector3(4.0, 0.0, 0.0))
			_cam.fov = 70.0
			_cam.make_current()
		"zoom":   # haut du mur du fond, de près (modénature, créneaux)
			if _cam == null:
				_cam = Camera3D.new()
				_arena.add_child(_cam)
			_cam.global_position = Vector3(18.0, 3.0, 4.0)
			_cam.look_at(Vector3(40.0, 10.0, 0.0))
			_cam.fov = 50.0
			_cam.make_current()
		"tele":   # même point de vue que « depart », au téléobjectif
			if _cam == null:
				_cam = Camera3D.new()
				_arena.add_child(_cam)
			_cam.global_position = Vector3(-28.5, 2.6, 0.0)
			_cam.look_at(Vector3(40.0, 10.5, 0.0))
			_cam.fov = 14.0
			_cam.make_current()
		"profile":
			if _cam == null:
				_cam = Camera3D.new()
				_arena.add_child(_cam)
			_cam.global_position = p.global_position + Vector3(-1.2, 1.5, 3.6)
			_cam.look_at(p.global_position + Vector3(0.0, 0.8, 0.0))
			_cam.fov = 45.0
			_cam.make_current()
		"curse_heavy", "curse_fog":
			_curse = action
			director.set("_last_send", {"rouge": -INF, "bleu": -INF})
			((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 999.0
			print("envoi ", action, " ", director.call("request_send", "bleu", action))


func _process(_d: float) -> bool:
	_frames += 1
	for n in _arena.get_children() + root.find_children("*", "CanvasLayer", true, false):
		if n is CanvasLayer:
			(n as CanvasLayer).visible = false
	var director := _arena.get_node_or_null("DebordementDirector")
	var p := _arena.get_node_or_null("Player") as Node3D
	if director == null or p == null or _frames < 90:
		return _frames > 3000
	director.set("auto_send_teams", [] as Array[String])
	for e: Node in root.get_tree().get_nodes_in_group("enemy"):
		e.queue_free()
	if _wait > 0:
		_wait -= 1
		var v: Array = _views[_i]
		if _curse != "":
			var held: Dictionary = ((director.get("curses") as Dictionary).get("rouge", {}) as Dictionary).get(_curse, {})
			if not held.is_empty():
				held["until"] = float(director.call("clock")) + 30.0
		if not str(v[4]) in ["free", "profile", "zoom", "tele"]:
			_pose(p, v)   # tenu en place : un bot ou une poussée ne le déplace pas pendant la mise au point
			var c := _game_cam(p)
			if _wait == 0 and c != null:
				print("camera ", v[0], " ", c.global_position)
		if _wait == 0:
			var name := "arene-%s.png" % v[0]
			root.get_viewport().get_texture().get_image().save_png(ProjectSettings.globalize_path(_out.path_join(name)))
			print("capture ", name)
		return false
	_i += 1
	if _i >= _views.size():
		return true
	_pose(p, _views[_i])
	_act(str(_views[_i][4]), p, director)
	_wait = SETTLE_CURSE if str(_views[_i][4]).begins_with("curse") or str(_views[_i][4]) == "open" else SETTLE
	return false

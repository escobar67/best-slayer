extends SceneTree
## Captures des malédictions et du cadeau empoisonné du Débordement (2026-12-15), vues de la caméra de jeu du joueur
## (moitié rouge) : cadeau posé devant lui, gros plan du coffre, Chair lourde sur son héros (de dos et de profil),
## Brouillard (Nuit néon) tombé sur sa moitié, explosion d'un cadeau ignoré.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1600x900 --fixed-fps 30 \
##     -s res://tools/qa/capture_debordement_maledictions.gd -- [dossier]
## Fichiers : <dossier>/maledictions-1-cadeau-jeu.png, -2-cadeau-pres.png, -3-chair-lourde-jeu.png,
## -4-chair-lourde-profil.png, -5-brouillard-jeu.png, -6-cadeau-explose.png
## (défaut : production/qa/evidence/pvp-maledictions/)

var _arena: Node
var _frames := 0
var _out := ""
var _cam: Camera3D
var _t0 := -1


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/pvp-maledictions/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var sc: PackedScene = load("res://src/levels/pvp/debordement_arena.tscn")
	_arena = sc.instantiate()
	_arena.set("pvp_clock_offset_s", 100.0)
	root.add_child(_arena)


func _shot(name: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png(ProjectSettings.globalize_path(_out.path_join(name)))
	print("capture ", name)


func _place(from: Vector3, to: Vector3, fov := 50.0) -> void:
	if _cam == null:
		_cam = Camera3D.new()
		_cam.name = "ShotCam"
		_arena.add_child(_cam)
	_cam.global_position = from
	_cam.look_at(to)
	_cam.fov = fov
	_cam.make_current()


func _game_cam() -> void:
	var p := _arena.get_node_or_null("Player")
	var c := p.get_node_or_null("CameraPivot/SpringArm3D/Camera3D") as Camera3D if p != null else null
	if c == null and p != null:
		for n: Node in p.find_children("*", "Camera3D", true, false):
			c = n as Camera3D
	if c != null:
		c.make_current()


func _send(director: Node, kind: String) -> void:
	director.set("_last_send", {"rouge": -INF, "bleu": -INF})
	var r: Dictionary = director.call("request_send", "bleu", kind)
	print("envoi ", kind, " ", r)


func _process(_d: float) -> bool:
	_frames += 1
	var ui := _arena.get_node_or_null("LevelUpUI")
	if ui is CanvasLayer:
		(ui as CanvasLayer).visible = false
	var director := _arena.get_node_or_null("DebordementDirector")
	var p := _arena.get_node_or_null("Player") as Node3D
	if director == null or p == null:
		return _frames > 3000
	if _t0 < 0:
		if _frames < 90:
			return false
		_t0 = _frames
		director.set("auto_send_teams", [] as Array[String])
		((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 999.0
		# ennemis figés hors du champ : on juge la lecture des envois, pas la mêlée
		for e: Node in root.get_tree().get_nodes_in_group("enemy"):
			e.queue_free()
		p.global_position = Vector3(-19.5, p.global_position.y, 2.0)
		_send(director, "gift")
		return false
	match _frames - _t0:
		45:
			_game_cam()
			_shot("maledictions-1-cadeau-jeu.png")
			if (director.call("gifts") as Array).is_empty():
				print("cadeau déjà ouvert par un bot : nouvel envoi")
				_send(director, "gift")
			var g: Node3D = (director.call("gifts") as Array)[0]
			_place(g.global_position + Vector3(-2.6, 1.7, 1.9), g.global_position + Vector3(0.0, 0.45, 0.0), 45.0)
		60:
			_shot("maledictions-2-cadeau-pres.png")
			_send(director, "curse_heavy")
			_game_cam()
		100:
			_shot("maledictions-3-chair-lourde-jeu.png")
			_place(p.global_position + Vector3(0.6, 1.6, 3.4), p.global_position + Vector3(0.0, 0.7, 0.0), 45.0)
		115:
			_shot("maledictions-4-chair-lourde-profil.png")
			_send(director, "curse_fog")
			_game_cam()
		175:
			_shot("maledictions-5-brouillard-jeu.png")
			# le cadeau ignoré explose (fin de mèche avancée)
			if (director.get("_gifts") as Array).is_empty():
				_send(director, "gift")
			((director.get("_gifts") as Array)[0] as Dictionary)["until"] = float(director.call("clock")) - 0.01
		181:
			_shot("maledictions-6-cadeau-explose.png")
			return true
	return false

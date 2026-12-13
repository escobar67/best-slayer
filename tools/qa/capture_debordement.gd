extends SceneTree
## Captures de l'arène du Débordement (PvP, 2026-12-13) : vue de la caméra de jeu du joueur (moitié rouge), vue d'ensemble
## en hauteur (mur, fosse, Brèches, Foreuses) et Foreuse adverse de près. Horloge décalée à 2:25 : Brèches annoncées.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1600x900 -s res://tools/qa/capture_debordement.gd -- [dossier]
## Fichiers : <dossier>/debordement-jeu.png, -ensemble.png, -foreuse.png (défaut : production/qa/evidence/pvp-debordement/)

var _arena: Node
var _frames := 0
var _out := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/pvp-debordement/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var sc: PackedScene = load("res://src/levels/pvp/debordement_arena.tscn")
	_arena = sc.instantiate()
	_arena.set("pvp_clock_offset_s", 145.0)
	root.add_child(_arena)


func _shot(name: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png(ProjectSettings.globalize_path(_out.path_join(name)))
	print("capture ", name)


func _process(_d: float) -> bool:
	_frames += 1
	match _frames:
		420:
			_shot("debordement-jeu.png")
			var cam := Camera3D.new()
			cam.name = "ShotCam"
			_arena.add_child(cam)
			cam.global_position = Vector3(-34.0, 30.0, 0.0)
			cam.look_at(Vector3(4.0, 0.0, 0.0))
			cam.fov = 70.0
			cam.make_current()
		450:
			_shot("debordement-ensemble.png")
			var cam := _arena.get_node("ShotCam") as Camera3D
			cam.global_position = Vector3(10.0, 5.0, 9.0)
			cam.look_at(Vector3(24.0, 2.0, 0.0))
		480:
			_shot("debordement-foreuse.png")
			return true
	return false

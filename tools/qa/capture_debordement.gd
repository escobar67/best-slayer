extends SceneTree
## Captures de l'arène du Débordement (PvP) : vue de la caméra de jeu du joueur (moitié rouge), vue d'ensemble en hauteur
## (mur, fosse, herses des Brèches, Foreuses), Foreuse adverse de près, herse d'une Brèche, combat du boss commun.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1600x900 -s res://tools/qa/capture_debordement.gd \
##     -- [dossier] [décalage_s]
## Décalage par défaut 686 s : la Brèche de 11:30 s'ouvre et le boss commun sort dans la fosse.
## Fichiers : <dossier>/debordement-jeu.png, -ensemble.png, -foreuse.png, -breche.png, -boss.png
## (défaut : production/qa/evidence/pvp-debordement/)

var _arena: Node
var _frames := 0
var _out := ""
var _cam: Camera3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/pvp-debordement/"
	var offset := float(args[1]) if args.size() > 1 else 686.0
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	var sc: PackedScene = load("res://src/levels/pvp/debordement_arena.tscn")
	_arena = sc.instantiate()
	_arena.set("pvp_clock_offset_s", offset)
	root.add_child(_arena)


func _shot(name: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	img.save_png(ProjectSettings.globalize_path(_out.path_join(name)))
	print("capture ", name)


func _place(from: Vector3, to: Vector3, fov := 60.0) -> void:
	if _cam == null:
		_cam = Camera3D.new()
		_cam.name = "ShotCam"
		_arena.add_child(_cam)
	_cam.global_position = from
	_cam.look_at(to)
	_cam.fov = fov
	_cam.make_current()


func _process(_d: float) -> bool:
	_frames += 1
	# Le joueur reste près de la fosse : le boss l'attend pour finir son entrée
	var p := _arena.get_node_or_null("Player") as Node3D
	if p != null and _frames > 200 and _frames < 560:
		p.global_position = Vector3(-6.5, 0.1, 2.0)
	match _frames:
		560:
			_shot("debordement-jeu.png")
			_place(Vector3(-36.0, 31.0, 0.0), Vector3(4.0, 0.0, 0.0), 70.0)
		590:
			_shot("debordement-ensemble.png")
			_place(Vector3(13.0, 4.5, 8.0), Vector3(24.0, 2.5, 0.0))
		620:
			_shot("debordement-foreuse.png")
			_place(Vector3(-6.0, 2.2, 13.0), Vector3(0.0, 1.4, 19.0))
		650:
			_shot("debordement-breche.png")
			_place(Vector3(-17.0, 7.5, 9.0), Vector3(0.0, 1.5, 0.0), 55.0)
		680:
			_shot("debordement-boss.png")
			return true
	return false

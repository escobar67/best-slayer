extends SceneTree
## Cape du Fantassin Tripo et bras gauche (2026-12-07) : pose de test sans clip, bras gauche levé vers l'avant et coude
## plié, pour voir si le pan de cape suit le bras (« aile », pli au coude). Vues : gauche, avant trois quarts, coude.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 960x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_cape_bras.gd -- <dossier absolu> <étiquette>
const MODEL := "res://assets/models/characters/chr_fantassin_tripo.tscn"
## [lever du bras vers l'avant (°), pli du coude (°)]
const POSES := {"repos": [0.0, 0.0], "avant": [70.0, 0.0], "coude": [45.0, 90.0], "arriere": [-45.0, 30.0]}
const VIEWS := {"gauche": [Vector3(2.4, 1.2, 0.4), Vector3(0, 1.0, 0), 36.0],
	"avant": [Vector3(1.6, 1.3, 2.0), Vector3(0, 1.0, 0), 36.0]}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out: String = args[0] if args.size() > 0 else "/tmp"
	var tag: String = args[1] if args.size() > 1 else "x"
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.16, 0.17, 0.2)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.6, 0.62, 0.66)
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, 60, 0)
	sun.light_energy = 1.3
	world.add_child(sun)
	var b := (load(MODEL) as PackedScene).instantiate() as Node3D
	world.add_child(b)
	var pb := b.find_child("AnimationPlayer", true, false) as AnimationPlayer
	pb.stop()
	pb.active = false
	var sk := b.find_child("Skeleton3D", true, false) as Skeleton3D
	sk.reset_bone_poses()
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.make_current()
	var arm := sk.find_bone("mixamorig_LeftArm")
	var fore := sk.find_bone("mixamorig_LeftForeArm")
	for pose: String in POSES:
		sk.reset_bone_poses()
		var p: Array = POSES[pose]
		_rotate_world(sk, arm, Vector3.RIGHT, -deg_to_rad(float(p[0])))
		_rotate_world(sk, fore, Vector3.RIGHT, -deg_to_rad(float(p[1])))
		for view: String in VIEWS:
			var v: Array = VIEWS[view]
			cam.fov = v[2]
			cam.look_at_from_position(v[0], v[1])
			for i in 4:
				await process_frame
			root.get_viewport().get_texture().get_image().save_jpg(out.path_join("%s-%s-%s.jpg" % [tag, pose, view]), 0.9)
	quit()


## Tourne l'os `bone` autour d'un axe du monde (le modèle regarde +Z : RIGHT lève le bras vers l'avant).
func _rotate_world(sk: Skeleton3D, bone: int, axis: Vector3, angle: float) -> void:
	var parent := sk.get_bone_parent(bone)
	var parent_global := sk.get_bone_global_pose(parent) if parent >= 0 else Transform3D()
	var local_axis := (parent_global.basis * sk.get_bone_pose(bone).basis).inverse() * (sk.global_basis.inverse() * axis)
	sk.set_bone_pose_rotation(bone, sk.get_bone_pose_rotation(bone) * Quaternion(local_axis.normalized(), angle))
	sk.force_update_all_bone_transforms()

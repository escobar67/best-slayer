extends SceneTree
## Cape du Fantassin Tripo au coude gauche (2026-12-07, retour de Juan David « la cape est collée au bras, elle se
## déforme au niveau du coude ») : vues du côté gauche, de trois quarts arrière et rapprochée du coude, sur la garde,
## la course, les 3 coups et le dash.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 960x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_cape_coude.gd -- <dossier absolu> <étiquette>
const MODEL := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const LIBS := {"quaternius": "res://assets/animations/fantassin_tripo_quaternius.res",
	"posture": "res://assets/animations/fantassin_tripo_posture.res",
	"ual": "res://assets/animations/fantassin_tripo_ual.res"}
const SHOTS := [["ual/Sword_Idle", 0.3], ["run", 0.25], ["run", 0.75], ["attack_1", 0.45], ["attack_2", 0.55], ["attack_3", 0.62], ["dash", 0.5]]
## Le modèle regarde vers +Z (rotation 0) : son côté gauche est en +X.
const VIEWS := {"gauche": [Vector3(2.6, 1.2, 0.3), Vector3(0, 0.95, 0), 40.0],
	"dos": [Vector3(1.6, 1.4, -2.4), Vector3(0, 0.95, 0), 40.0],
	"coude": [Vector3(0.9, 0.15, -0.6), Vector3.ZERO, 34.0],   # gros plan : décalage depuis le coude gauche
	"main": [Vector3(0.6, 0.2, 0.4), Vector3.ZERO, 30.0]}   # gros plan : décalage depuis la main gauche

var _out := "/tmp"
var _tag := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "/tmp"
	_tag = args[1] if args.size() > 1 else "apres"
	_run.call_deferred()


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.16, 0.17, 0.2)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.57, 0.62)
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-40, 30, 0)
	sun.light_energy = 1.3
	world.add_child(sun)
	var floor_mesh := MeshInstance3D.new()
	floor_mesh.mesh = PlaneMesh.new()
	(floor_mesh.mesh as PlaneMesh).size = Vector2(10, 10)
	world.add_child(floor_mesh)
	var b := (load(MODEL) as PackedScene).instantiate() as Node3D
	world.add_child(b)
	var sk := b.find_child("Skeleton3D", true, false) as Skeleton3D
	await process_frame
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.make_current()
	var pb := b.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for lib: String in LIBS:
		if not pb.has_animation_library(lib):
			pb.add_animation_library(lib, load(LIBS[lib]) as AnimationLibrary)
	for shot: Array in SHOTS:
		pb.play(shot[0])
		pb.seek(pb.get_animation(shot[0]).length * float(shot[1]), true)
		pb.pause()
		for view: String in VIEWS:
			var v: Array = VIEWS[view]
			cam.fov = v[2]
			if view == "coude" or view == "main":   # suit le coude ou la main gauche
				var at := _bone(sk, "mixamorig_LeftForeArm" if view == "coude" else "mixamorig_LeftHand")
				cam.look_at_from_position(at + v[0], at)
			else:
				cam.look_at_from_position(v[0], v[1])
			for i in 4:
				await process_frame
			var img := root.get_viewport().get_texture().get_image()
			img.save_jpg(_out.path_join("%s-%s-%d-%s.jpg" % [_tag, str(shot[0]).replace("/", "_"), int(float(shot[1]) * 100), view]), 0.9)
	quit()


func _bone(sk: Skeleton3D, bone: String) -> Vector3:
	return (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(bone))).origin

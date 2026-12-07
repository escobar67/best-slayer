extends SceneTree
## Épée Tripo du Fantassin (2026-12-07) : la main tient-elle la fusée, la lame traverse-t-elle le corps ou le sol ?
## Plans en pied et gros plans de la main, sur la garde (`ual/Sword_Idle`), la course, les 3 coups, le dash et le lancer
## de compétence ; mesure la hauteur mini de la lame (sol en y = 0) sur chaque clip. `ancienne` = épée de l'ancien
## modèle (avant/après).
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 960x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_epee_tripo.gd -- <dossier absolu> [ancienne]
const MODEL := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const OLD_SWORD := "res://assets/models/characters/chr_fantassin_tripo_epee.res"
const LIBS := {"quaternius": "res://assets/animations/fantassin_tripo_quaternius.res",
	"posture": "res://assets/animations/fantassin_tripo_posture.res",
	"ual": "res://assets/animations/fantassin_tripo_ual.res"}
const SHOTS := [["ual/Sword_Idle", 0.3], ["run", 0.3], ["attack_1", 0.45], ["attack_2", 0.55], ["attack_3", 0.62],
	["dash", 0.5], ["throw", 0.4]]
const VIEWS := {"pied": [Vector3(2.2, 1.3, 2.6), Vector3(0, 0.9, 0), 40.0],
	"main": [Vector3(0.55, 0.25, 0.75), Vector3.ZERO, 30.0]}   # gros plan : décalage depuis la poignée

var _out := "/tmp"
var _tag := "nouvelle"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "/tmp"
	_tag = args[1] if args.size() > 1 else "nouvelle"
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
	var sword := b.find_child("Epee", true, false) as MeshInstance3D
	if _tag == "ancienne":
		sword.mesh = load(OLD_SWORD)
	await process_frame
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.make_current()
	var pb := b.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for lib: String in LIBS:
		if not pb.has_animation_library(lib):
			pb.add_animation_library(lib, load(LIBS[lib]) as AnimationLibrary)
	for clip: String in ["ual/Sword_Idle", "run", "attack_1", "attack_2", "attack_3", "dash", "throw"]:
		print("%s : lame au plus bas %.3f m" % [clip, await _lowest(pb, clip, sword)])
	for shot: Array in SHOTS:
		pb.play(shot[0])
		pb.seek(pb.get_animation(shot[0]).length * float(shot[1]), true)
		pb.pause()
		for view: String in VIEWS:
			var v: Array = VIEWS[view]
			cam.fov = v[2]
			if view == "main":   # suit la poignée (origine du maillage de l'épée)
				var grip := sword.global_position
				cam.look_at_from_position(grip + v[0], grip)
			else:
				cam.look_at_from_position(v[0], v[1])
			for i in 4:
				await process_frame
			var img := root.get_viewport().get_texture().get_image()
			img.save_jpg(_out.path_join("%s-%s-%s.jpg" % [_tag, str(shot[0]).replace("/", "_"), view]), 0.9)
	quit()


## Hauteur minimale (m) des sommets de la lame sur tout le clip, 30 images.
func _lowest(pb: AnimationPlayer, clip: String, sword: MeshInstance3D) -> float:
	var verts := sword.mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX] as PackedVector3Array
	var low := INF
	pb.play(clip)
	var length := pb.get_animation(clip).length
	for k in 30:
		pb.seek(length * k / 29.0, true)
		await process_frame
		var xf := sword.global_transform
		for i in range(0, verts.size(), 7):
			low = minf(low, (xf * verts[i]).y)
	return low

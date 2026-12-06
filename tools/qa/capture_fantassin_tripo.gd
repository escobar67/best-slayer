extends SceneTree
## ESSAI nouveau modèle du Fantassin (2026-12-06) : à gauche le modèle actuel, à droite le modèle Tripo
## (`chr_fantassin_tripo.tscn`) qui joue ses clips cuits sur son propre squelette. Clips de base, ultime et posture,
## chacun à 3 instants, vue de trois quarts face.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_fantassin_tripo.gd -- <dossier absolu>
const TripoSwap := preload("res://src/gameplay/player/tripo_swap.gd")
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const OLD := "res://assets/models/characters/chr_fantassin_anim.glb"
const CLIPS := ["idle", "run", "attack_1", "attack_2", "attack_3", "dash", "throw", "jump", "hit", "death",
	"quaternius/ultimate", "posture/idle", "posture/idle_lancer", "posture/idle_moulinet"]
const PHASES := [0.2, 0.5, 0.8, 0.95]

var _out := "/tmp"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "/tmp"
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
	var a := _spawn(world, Vector3(-0.75, 0, 0))
	var holder := Node3D.new()
	holder.position = Vector3(0.75, 0, 0)
	world.add_child(holder)
	var b := (load(TripoSwap.SCENE_PATH) as PackedScene).instantiate() as Node3D
	holder.add_child(b)
	await process_frame
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.fov = 40
	cam.look_at_from_position(Vector3(1.4, 1.6, 4.6), Vector3(0, 0.95, 0))
	cam.make_current()
	var pa := a.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var pb := b.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for p in [pa, pb]:
		HeroAnimator.install_posture(p)
		p.add_animation_library("quaternius", load(HeroAnimator.TRIPO_MOTION_PATH if HeroAnimator.is_tripo(p)
			else "res://assets/animations/fantassin_quaternius.res") as AnimationLibrary)
	var shots: Array[Image] = []
	for clip in CLIPS:
		for ph in PHASES:
			for p in [pa, pb]:
				p.play(clip)
				p.seek(p.get_animation(clip).length * ph, true)
				p.pause()
			for i in 4:
				await process_frame
			var img := root.get_viewport().get_texture().get_image()
			img.save_jpg(_out.path_join("%s-%d.jpg" % [clip.replace("/", "_"), int(ph * 100)]), 0.9)
	quit()


func _spawn(world: Node3D, pos: Vector3) -> Node3D:
	var m := (load(OLD) as PackedScene).instantiate() as Node3D
	m.position = pos
	world.add_child(m)
	return m

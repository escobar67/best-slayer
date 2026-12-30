extends SceneTree
## Cape du Fantassin Tripo et bras gauche en mouvement (2026-12-24) : planche des clips réels du jeu, simulation de
## cape comprise. Colonnes = moments, lignes = vues (gauche, dos trois quarts, avant trois quarts, caméra de jeu).
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --fixed-fps 60 --path . --rendering-driver opengl3 \
##   --resolution 420x520 --audio-driver Dummy -s res://tools/qa/capture_cape_tripo.gd -- <planche.jpg> [vues,…]
const MODEL := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const LIBS := {"quaternius": HeroAnimator.TRIPO_MOTION_PATH, "posture": HeroAnimator.TRIPO_POSTURE_PATH,
	"ual": HeroAnimator.TRIPO_UAL_PATH, "kit": HeroAnimator.TRIPO_KIT_PATH}
## Clips réellement joués en jeu (`hero_animator.gd > KIT_CLIPS`), pas les coups Mixamo d'origine.
## [clip, vitesse m/s, durée avant la première photo (s), nombre de photos, écart entre photos (s)]
const MOMENTS := [["ual/Sword_Idle", 0.0, 1.0, 1, 0.0], ["run", 7.0, 1.0, 3, 0.19], ["kit/dash", 14.0, 0.2, 1, 0.0],
	["kit/combo_1", 0.0, 0.15, 2, 0.2], ["kit/combo_2", 0.0, 0.15, 2, 0.2], ["kit/combo_3", 0.0, 0.35, 1, 0.0]]
## Position de la caméra et point visé, dans le repère du héros (regarde +Z, sa gauche est +X), champ
const VIEWS := {"gauche": [Vector3(3.0, 1.2, 0.2), Vector3(0, 0.95, 0), 40.0],
	"dos": [Vector3(1.7, 1.4, -2.5), Vector3(0, 0.95, 0), 40.0],
	"avant": [Vector3(1.8, 1.3, 2.4), Vector3(0, 0.95, 0), 40.0],
	"jeu": [Vector3(0.5, 2.1, -3.8), Vector3(0.2, 1.2, 0), 40.0]}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out: String = args[0] if args.size() > 0 else "/tmp/cape.jpg"
	var views: PackedStringArray = args[1].split(",") if args.size() > 1 else PackedStringArray(VIEWS.keys())
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.34, 0.35, 0.38)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.9, 0.92, 1.0)
	env.environment.ambient_light_energy = 1.3
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, 60, 0)
	sun.light_energy = 1.8
	world.add_child(sun)
	var model := (load(MODEL) as PackedScene).instantiate() as Node3D
	world.add_child(model)
	var ap := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for lib: String in LIBS:
		if not ap.has_animation_library(lib):
			ap.add_animation_library(lib, load(LIBS[lib]) as AnimationLibrary)
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/fantassin.json"))
	var cape: Node = (load("res://src/gameplay/player/cape_vivante.gd") as GDScript).call("install", model, data.cape)
	print("cape simulée : ", cape != null)
	if cape != null:
		cape.set("_phase", 0.0)
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.make_current()
	var shots: Array[Image] = []
	var size := Vector2i(root.get_viewport().get_visible_rect().size)
	var columns := 0
	for m: Array in MOMENTS:
		if not ap.has_animation(m[0]):
			print("clip absent : ", m[0], " / ", ap.get_animation_list())
			continue
		ap.get_animation(m[0]).loop_mode = Animation.LOOP_LINEAR if float(m[1]) == 7.0 or m[0] == "ual/Sword_Idle" else Animation.LOOP_NONE
		ap.play(m[0], 0.1)
		for shot in int(m[3]):
			var steps := roundi(float(m[2] if shot == 0 else m[4]) * 60.0)
			for k in steps:
				model.global_position.z += float(m[1]) / 60.0
				await process_frame
			ap.pause()
			for view in views:
				var v: Array = VIEWS[view]
				cam.fov = v[2]
				cam.look_at_from_position(model.global_position + v[0], model.global_position + v[1])
				await RenderingServer.frame_post_draw
				await RenderingServer.frame_post_draw
				shots.append(root.get_viewport().get_texture().get_image())
			ap.play()
			columns += 1
	size = shots[0].get_size()
	var sheet := Image.create(size.x * columns, size.y * views.size(), false, shots[0].get_format())
	for i in shots.size():
		sheet.blit_rect(shots[i], Rect2i(Vector2i.ZERO, size), Vector2i(i / views.size() * size.x, i % views.size() * size.y))
	sheet.save_jpg(out, 0.92)
	quit()

extends SceneTree
## Poses de mort des boss vues de côté, sol à y = 0 (retour de Juan David, 2026-12-10 : « une vraie animation de mort »,
## le corps doit se poser lourdement au sol, sans flotter ni s'y enfoncer). Une image par boss : 6 instants du clip.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_mort_poses.gd -- [boss…]

const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/morts-boss-2026-12-10/"
const BOSSES := ["contremaitre", "mere_crachat", "grand_recycleur", "astrarique"]
const STEPS := [0.2, 0.4, 0.55, 0.7, 0.85, 1.0]


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var ids: Array = args if not args.is_empty() else BOSSES
	var vp := SubViewport.new()
	vp.size = Vector2i(480, 400)
	vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	vp.own_world_3d = true
	root.add_child(vp)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.5, 0.55, 0.6)
	env.environment.ambient_light_color = Color(0.7, 0.7, 0.7)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	vp.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 30, 0)
	vp.add_child(sun)
	var floor := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(40, 40)
	floor.mesh = pm
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(0.25, 0.25, 0.27)
	floor.material_override = fm
	vp.add_child(floor)
	var cam := Camera3D.new()
	vp.add_child(cam)
	for id: String in ids:
		var cfg: Dictionary = (GameData.get_domain("bosses")[id] as Dictionary)["model"]
		var model: Node3D = (load(str(cfg["scene"])) as PackedScene).instantiate()
		model.scale = Vector3.ONE * float(cfg.get("scale", 1.0))
		model.position.y = float(cfg.get("offset_y", 0.0))
		vp.add_child(model)
		var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		var length := player.get_animation("death").length
		var aabb := Vector3(4, 4, 4) * float(cfg.get("scale", 1.0))
		var sheet := Image.create(480 * 3, 400 * 2, false, Image.FORMAT_RGB8)
		for i in STEPS.size():
			player.play("death", 0.0)
			player.seek(length * float(STEPS[i]), true)
			player.pause()
			# Vue de côté, caméra à hauteur de sol (on voit si le corps flotte ou passe sous le sol)
			cam.position = Vector3(aabb.x * 1.15, aabb.y * 0.22, 0.0)
			cam.look_at(Vector3(0, aabb.y * 0.2, 0))
			for f in 4:
				await process_frame
			var img := vp.get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(0, 0, 480, 400), Vector2i((i % 3) * 480, (i / 3) * 400))
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
		sheet.save_jpg(ProjectSettings.globalize_path(OUT + "poses-" + id + ".jpg"), 0.88)
		print("SHEET ", id, " ", length)
		model.queue_free()
		await process_frame
	quit()

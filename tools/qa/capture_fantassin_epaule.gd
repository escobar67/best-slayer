extends SceneTree
## Épaule gauche du Fantassin au repos (T) et en pose de repos (idle), de face et de trois quarts — contrôle de
## l'épaulière (retour de Juan David du 2026-11-15). Rendu brut du GLB, sans habillage de jeu.
## xvfb-run -a -s "-screen 0 1600x800x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1600x800 -s res://tools/qa/capture_fantassin_epaule.gd -- <fichier.png>

const GLB := "res://assets/models/characters/chr_fantassin_anim.glb"
const TILE := Vector2i(400, 800)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var out := OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/epaule.png"
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.18, 0.19, 0.22)
	env.environment.ambient_light_color = Color(0.6, 0.6, 0.65)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, 20, 0)
	world.add_child(sun)
	var model := (load(GLB) as PackedScene).instantiate() as Node3D
	world.add_child(model)
	var skel := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var anim := model.find_children("*", "AnimationPlayer", true, false)[0] as AnimationPlayer
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.make_current()
	cam.fov = 35.0
	var sheet := Image.create(TILE.x * 4, TILE.y, false, Image.FORMAT_RGB8)
	var col := 0
	for mode in ["rest", "idle"]:
		if mode == "rest":
			anim.stop()
			skel.reset_bone_poses()
		else:
			anim.play("idle")
			anim.seek(0.5, true)
		for view in [[Vector3(0.25, 1.45, 1.6), Vector3(0.25, 1.35, 0.0)], [Vector3(1.4, 1.6, 1.0), Vector3(0.25, 1.35, 0.0)]]:
			cam.global_position = view[0]
			cam.look_at(view[1])
			for i in 4:
				await process_frame
			await RenderingServer.frame_post_draw
			var img := root.get_viewport().get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img.get_region(Rect2i((img.get_width() - TILE.x) / 2, 0, TILE.x, TILE.y)), Rect2i(Vector2i.ZERO, TILE), Vector2i(col * TILE.x, 0))
			col += 1
	print("SHOT ", out, " err=", sheet.save_png(out))
	quit()

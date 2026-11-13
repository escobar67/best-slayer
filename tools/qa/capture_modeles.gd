extends SceneTree
## Planche de contrôle des modèles 3D des héros (face, dos, trois quarts face et dos) sur fond neutre, pour les
## comparer aux planches de référence de design/art/concepts/. Pose de repos (T) du squelette, matériaux du GLB.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy -s res://tools/qa/capture_modeles.gd -- <suffixe> [héros…]
## Fichiers : production/qa/evidence/modeles-<héros>-<suffixe>.png (4 vues de 800 × 1000)

const OUT := "res://production/qa/evidence/"
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const FANTASSIN := "res://assets/models/characters/chr_fantassin_anim.glb"
const VIEWS := [0.0, 180.0, 40.0, 215.0]
const TILE := Vector2i(800, 1000)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var tag := "avant"
	if not args.is_empty():
		tag = args.pop_front()
	var heroes: Array = args if not args.is_empty() else Roster.IDS
	var viewport := SubViewport.new()
	viewport.size = TILE
	viewport.own_world_3d = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	viewport.msaa_3d = Viewport.MSAA_4X
	root.add_child(viewport)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.33, 0.33, 0.35)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(1, 1, 1)
	env.environment.ambient_light_energy = 0.6
	viewport.add_child(env)
	var key := DirectionalLight3D.new()
	key.light_energy = 1.0
	viewport.add_child(key)
	var cam := Camera3D.new()
	cam.projection = Camera3D.PROJECTION_ORTHOGONAL
	cam.size = 2.3
	cam.keep_aspect = Camera3D.KEEP_HEIGHT
	viewport.add_child(cam)
	cam.current = true
	for hero: String in heroes:
		var scene: PackedScene = Roster.MODELS.get(hero, load(FANTASSIN))
		var model := scene.instantiate() as Node3D
		viewport.add_child(model)
		for player: AnimationPlayer in model.find_children("*", "AnimationPlayer", true, false):
			player.stop()
			player.active = false
		await process_frame
		for skeleton: Skeleton3D in model.find_children("*", "Skeleton3D", true, false):
			skeleton.reset_bone_poses()
		var sheet := Image.create(TILE.x * VIEWS.size(), TILE.y, false, Image.FORMAT_RGB8)
		for i in VIEWS.size():
			# le modèle regarde vers -Z (héros de la liste, tournés de 180° dans leur scène) ou +Z (Fantassin)
			var yaw := deg_to_rad(VIEWS[i]) + (PI if hero != "fantassin" else 0.0)
			cam.position = Vector3(sin(yaw), 0.0, cos(yaw)) * 8.0 + Vector3(0, 1.02, 0)
			cam.look_at(Vector3(0, 1.02, 0))
			key.rotation = Vector3(deg_to_rad(-35.0), yaw + deg_to_rad(25.0), 0)
			for f in 4:
				await process_frame
			var img := viewport.get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i(i * TILE.x, 0))
		print("SHOT ", hero, " ", sheet.save_png(ProjectSettings.globalize_path(OUT + "modeles-%s-%s.png" % [hero, tag])))
		model.queue_free()
		await process_frame
	quit()

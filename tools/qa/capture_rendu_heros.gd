extends SceneTree
## Rendu des héros tel qu'en jeu (habillage PaintedLook, contour, animation de repos) : plan rapproché trois quarts face et
## plan entier, sur fond sombre, pour repérer les zones noires du contour et les défauts de visage.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy -s res://tools/qa/capture_rendu_heros.gd -- <suffixe> [héros…]
## Fichiers : production/qa/evidence/rendu-<héros>-<suffixe>.png (2 vues de 700 × 900)

const OUT := "res://production/qa/evidence/"
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const FANTASSIN := "res://assets/models/characters/chr_fantassin_anim.glb"
const TILE := Vector2i(700, 900)
## Mêmes valeurs par défaut que player.gd (Fantassin, puis héros de la liste)
const LOOK_FANTASSIN := {"outline": 0.012, "rim": 0.6, "rim_tint": 0.25}
const LOOK_ROSTER := {"outline": 0.009, "rim": 0.38}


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
	env.environment.background_color = Color(0.09, 0.09, 0.12)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.75, 0.78, 0.9)
	env.environment.ambient_light_energy = 0.45
	viewport.add_child(env)
	var key := DirectionalLight3D.new()
	key.light_energy = 1.1
	key.rotation_degrees = Vector3(-40.0, 35.0, 0.0)
	viewport.add_child(key)
	var cam := Camera3D.new()
	cam.fov = 40.0
	viewport.add_child(cam)
	cam.current = true
	for hero: String in heroes:
		var scene: PackedScene = Roster.MODELS.get(hero, load(FANTASSIN))
		var model := scene.instantiate() as Node3D
		viewport.add_child(model)
		# le modèle regarde vers -Z (héros de la liste) ou +Z (Fantassin) : on le tourne vers la caméra (+Z)
		model.rotation.y = PI if hero != "fantassin" else 0.0
		var defaults: Dictionary = LOOK_FANTASSIN if hero == "fantassin" else LOOK_ROSTER
		PaintedLook.stylize(model, PaintedLook.look_options(defaults, _hero_look(hero)))
		_play_idle(model)
		for i in 20:
			await process_frame
		var bounds := _bounds(model)
		var top := bounds.end.y
		var height := bounds.size.y
		var head := _head(model)
		if head != Vector3.INF:
			# boîte trompeuse (armes, voile) : on cadre sur la tête du squelette
			top = head.y + height * 0.08
			height = maxf(head.y - bounds.position.y, 0.5)
		var sheet := Image.create(TILE.x * 2, TILE.y, false, Image.FORMAT_RGB8)
		var shots := [
			# plan rapproché, trois quarts face, hauteur du visage
			[Vector3(height * 0.32, top - height * 0.1, height * 0.55), Vector3(0.0, top - height * 0.14, 0.0)],
			# plan entier, trois quarts face
			[Vector3(height * 0.9, top - height * 0.35, height * 1.55), Vector3(0.0, top - height * 0.5, 0.0)],
		]
		for i in shots.size():
			cam.position = shots[i][0]
			cam.look_at(shots[i][1])
			await RenderingServer.frame_post_draw
			await RenderingServer.frame_post_draw
			var img := viewport.get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * i, 0))
		var path := OUT + "rendu-%s-%s.png" % [hero, tag]
		sheet.save_png(ProjectSettings.globalize_path(path))
		print("capture : ", path)
		model.queue_free()
		await process_frame
	quit()


func _hero_look(hero: String) -> Dictionary:
	var file := FileAccess.open("res://assets/data/heroes/%s.json" % hero, FileAccess.READ)
	if file == null:
		return {}
	var data: Variant = JSON.parse_string(file.get_as_text())
	return (data as Dictionary).get("look", {}) if data is Dictionary else {}


func _play_idle(model: Node) -> void:
	for player: AnimationPlayer in model.find_children("*", "AnimationPlayer", true, false):
		var names := player.get_animation_list()
		for name in names:
			if "idle" in String(name).to_lower():
				player.play(name)
				return
		if not names.is_empty():
			player.play(names[0])
			return


func _head(model: Node3D) -> Vector3:
	for skeleton: Skeleton3D in model.find_children("*", "Skeleton3D", true, false):
		for i in skeleton.get_bone_count():
			if skeleton.get_bone_name(i).to_lower() in ["head", "mixamorig:head"]:
				return (skeleton.global_transform * skeleton.get_bone_global_pose(i)).origin
	return Vector3.INF


func _bounds(model: Node3D) -> AABB:
	var box := AABB()
	var first := true
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var b := mi.global_transform * mi.get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box

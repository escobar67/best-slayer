extends SceneTree
## Gros plans des visages des quatre héros (2026-11-14) : de face et de trois quarts, cadrés sur l'os de la tête,
## habillage du jeu (PaintedLook.stylize), clip de repos. Sert à vérifier que les traits peints (nez, yeux, bouche) tombent
## sur le relief du modèle.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   -s res://tools/qa/capture_visages.gd -- <étiquette> [héros…]
## Fichier : production/qa/evidence/visages-<étiquette>-2026-11-14.png (une ligne par héros : face, trois quarts, profil)

const OUT := "res://production/qa/evidence/"
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const FANTASSIN := "res://assets/models/characters/chr_fantassin_anim.glb"
const TILE := Vector2i(520, 600)
const LOOK_FANTASSIN := {"outline": 0.012, "rim": 0.6, "rim_tint": 0.25}
const LOOK_ROSTER := {"outline": 0.009, "rim": 0.38}
const VIEWS := [0.0, 35.0, 80.0]   # angle de la caméra autour de la tête (degrés, 0 = de face)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var tag := "apres"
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
	env.environment.ambient_light_energy = 0.5
	viewport.add_child(env)
	var key := DirectionalLight3D.new()
	key.light_energy = 1.1
	key.rotation_degrees = Vector3(-35.0, 25.0, 0.0)
	viewport.add_child(key)
	var cam := Camera3D.new()
	cam.fov = 24.0
	viewport.add_child(cam)
	cam.current = true
	var sheet := Image.create(TILE.x * VIEWS.size(), TILE.y * heroes.size(), false, Image.FORMAT_RGB8)
	for row in heroes.size():
		var hero: String = heroes[row]
		var scene: PackedScene = Roster.MODELS.get(hero, load(FANTASSIN))
		var model := scene.instantiate() as Node3D
		viewport.add_child(model)
		model.rotation.y = PI if hero != "fantassin" else 0.0   # le visage regarde la caméra (+Z)
		var defaults: Dictionary = LOOK_FANTASSIN if hero == "fantassin" else LOOK_ROSTER
		PaintedLook.stylize(model, PaintedLook.look_options(defaults, _hero_look(hero)))
		var anim := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		if anim:
			for clip in ["Idle", "idle", "Idle_Shield_Loop", "Idle_Loop", "Idle_FoldArms_Loop"]:
				if anim.has_animation(clip):
					anim.play(clip)
					anim.seek(0.4, true)
					anim.pause()
					break
		for i in 12:
			await process_frame
		# toutes les animations figées (le lecteur RosterMotion des héros du roster joue en autoplay)
		for ap: AnimationPlayer in model.find_children("*", "AnimationPlayer", true, false):
			ap.pause()
		await process_frame
		var head := _head(model)
		for col in VIEWS.size():
			var a := deg_to_rad(float(VIEWS[col]))
			var target := head + Vector3(0.0, 0.0, 0.03)
			cam.position = target + Vector3(sin(a), 0.02, cos(a)) * 0.95
			cam.look_at(target)
			await RenderingServer.frame_post_draw
			await RenderingServer.frame_post_draw
			var img := viewport.get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i(col * TILE.x, row * TILE.y))
		model.queue_free()
		await process_frame
	var path := OUT + "visages-%s-2026-11-14.png" % tag
	print("SHEET ", path, " err=", sheet.save_png(ProjectSettings.globalize_path(path)))
	quit()


func _hero_look(hero: String) -> Dictionary:
	return Roster.data(hero).get("look", {})


## Centre de la tête : os de la tête du squelette (entre la base du crâne et son sommet).
func _head(model: Node3D) -> Vector3:
	for sk: Skeleton3D in model.find_children("*", "Skeleton3D", true, false):
		for i in sk.get_bone_count():
			var n := sk.get_bone_name(i).to_lower()
			if n.ends_with("head") and not n.contains("top"):
				var p := sk.global_transform * sk.get_bone_global_pose(i).origin
				return p + Vector3(0.0, 0.09, 0.0)
	return Vector3(0.0, 1.6, 0.0)

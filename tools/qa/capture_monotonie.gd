extends SceneTree
## Fil « Casser la monotonie » (2026-12-08) : avant / après de la variété de la foule et du penché du héros
## (`feedback.json > crowd_variety`), vus d'une caméra proche de celle du jeu. Planche 3 colonnes × 2 lignes :
## ligne du haut = ancien comportement (crowd_variety désactivé), ligne du bas = nouveau.
##   1. Six Faucheurs qui se mettent en marche au même instant (0,55 s après) : au pas avant, chacun son pas après.
##   2. Six Faucheurs tués d'un même coup venu du bas de l'image (0,45 s après) : même chute avant, chutes variées après.
##   3. Le Fantassin qui court puis vire à gauche : droit avant, penché dans le virage après.
## Poses et mouvements seulement (pas de jugement de lumière) : l'OpenGL suffit et va bien plus vite (≈ 3 min).
##   xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##     -s res://tools/qa/capture_monotonie.gd -- [dossier]
## Fichier : <dossier>/monotonie-avant-apres.png (copie JPG retenue : monotonie-avant-apres.jpg) (défaut : production/qa/evidence/monotonie-2026-12-08/)

const GameData := preload("res://src/core/game_data.gd")
const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const Rng := preload("res://src/core/rng.gd")
const ENEMY := "res://src/gameplay/enemies/enemy.tscn"
const HERO := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const LEAN := "res://src/gameplay/player/hero_lean.gd"
const TILE := Vector2i(800, 500)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out := args[0] if args.size() > 0 else "res://production/qa/evidence/monotonie-2026-12-08/"
	Rng.begin_match(7)
	# Données gelées en lecture seule : l'« avant » charge une copie des données où crowd_variety est désactivé
	var old_dir := "user://capture_monotonie_data/"
	_copy_dir("res://assets/data/", old_dir)
	var fb := FileAccess.get_file_as_string(old_dir + "feedback.json")
	var f := FileAccess.open(old_dir + "feedback.json", FileAccess.WRITE)
	f.store_string(fb.replace('"enabled": true,\n\t\t"loops"', '"enabled": false,\n\t\t"loops"'))
	f.close()
	var sheet := Image.create(TILE.x * 3, TILE.y * 2, false, Image.FORMAT_RGB8)
	for row in 2:
		if row == 0:
			GameData.load_all(old_dir)
		else:
			GameData.load_all()
		print("variété ", not CrowdVariety.config(GameData.get_domain("feedback")).is_empty())
		var tiles := []
		tiles.append(await _march())
		print("tuile marche ", row)
		tiles.append(await _deaths())
		print("tuile morts ", row)
		tiles.append(await _hero())
		print("tuile héros ", row)
		for col in 3:
			sheet.blit_rect(tiles[col], Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * col, TILE.y * row))
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(out))
	var path := ProjectSettings.globalize_path(out + "monotonie-avant-apres.png")
	print("SHOT ", path, " ", sheet.save_png(path))
	quit()


func _stage() -> SubViewport:
	var vp := SubViewport.new()
	vp.size = TILE
	vp.own_world_3d = true
	vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	vp.msaa_3d = Viewport.MSAA_2X
	root.add_child(vp)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.11, 0.13, 0.16)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.62, 0.75)
	env.environment.ambient_light_energy = 0.6
	env.environment.tonemap_mode = Environment.TONE_MAPPER_AGX
	vp.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.light_color = Color(1.0, 0.88, 0.75)
	sun.rotation_degrees = Vector3(-40.0, 150.0, 0.0)
	sun.shadow_enabled = true
	vp.add_child(sun)
	var ground := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(120, 120)
	ground.mesh = plane
	var gm := StandardMaterial3D.new()
	gm.albedo_color = Color(0.17, 0.18, 0.2)
	gm.roughness = 0.95
	ground.material_override = gm
	vp.add_child(ground)
	return vp


func _camera(vp: SubViewport, at: Vector3, look: Vector3) -> Camera3D:
	var cam := Camera3D.new()
	cam.fov = 50.0
	vp.add_child(cam)
	cam.position = at
	cam.look_at(look)
	cam.current = true
	return cam


func _crowd(vp: SubViewport) -> Array[Node3D]:
	var list: Array[Node3D] = []
	for i in 6:
		var e := (load(ENEMY) as PackedScene).instantiate() as Node3D
		vp.add_child(e)
		e.set_physics_process(false)
		e.global_position = Vector3(-2.75 + 1.1 * i, 0.0, -0.6 * float(i % 2))
		e.rotation.y = PI   # face à la caméra (+Z)
		list.append(e)
	return list


func _grab(vp: SubViewport) -> Image:
	for i in 3:
		await RenderingServer.frame_post_draw
	var img := vp.get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	vp.queue_free()
	return img


func _march() -> Image:
	var vp := _stage()
	_camera(vp, Vector3(0.0, 3.0, 5.6), Vector3(0.0, 1.0, -0.3))
	var crowd := _crowd(vp)
	for i in 30:   # apparition terminée, au repos
		await process_frame
	for e in crowd:
		e.set("ai_phase", 1)   # MOVE
		e.set("velocity", Vector3(0, 0, float(e.get("move_speed"))))
	await create_timer(0.55).timeout
	return await _grab(vp)


func _deaths() -> Image:
	var vp := _stage()
	_camera(vp, Vector3(0.0, 3.0, 5.6), Vector3(0.0, 0.6, -0.3))
	var crowd := _crowd(vp)
	for i in 30:
		await process_frame
	for k in crowd.size():
		var e := crowd[k]
		e.set("last_hit_origin", Vector3(0.0, 0.0, 6.0))   # le coup vient du héros, côté caméra
		e.set("last_hit_heavy", k % 3 == 0)
		e.call("_die", true)
	await create_timer(0.3).timeout
	return await _grab(vp)


func _hero() -> Image:
	var vp := _stage()
	var hero := Node3D.new()
	hero.name = "Hero"
	vp.add_child(hero)
	var body := Node3D.new()
	body.name = "Body"
	hero.add_child(body)
	var model := (load(HERO) as PackedScene).instantiate() as Node3D
	model.name = "Model"
	body.add_child(model)
	var ap := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if ap != null:
		for clip in ["run", "Run", "mixamo/run"]:
			if ap.has_animation(clip):
				ap.get_animation(clip).loop_mode = Animation.LOOP_LINEAR
				ap.play(clip)
				break
	var lean := (load(LEAN) as GDScript).new() as Node
	hero.add_child(lean)
	lean.call("setup", hero)
	# vu de dos comme en jeu : départ arrêté, élan vers le fond, puis virage serré à gauche
	var speed := 0.0
	var yaw := 0.0   # regarde −Z
	var pos := Vector3(0.6, 0.0, 1.5)
	var cam := _camera(vp, Vector3(0.0, 2.8, 5.8), Vector3(-0.4, 1.0, -0.5))
	for i in 44:
		speed = minf(speed + 0.6, 7.0)
		if i > 20:
			yaw += 0.07   # virage à gauche
		var fwd := Vector3(-sin(yaw), 0.0, -cos(yaw))
		pos += fwd * speed / 60.0
		hero.global_position = pos
		body.rotation.y = yaw
		cam.position = pos + Vector3(0.0, 2.0, 3.6)   # caméra de jeu : derrière, au-dessus, sans tourner
		cam.look_at(pos + Vector3(0.0, 1.0, 0.0))
		await physics_frame
	return await _grab(vp)


func _copy_dir(from: String, to: String) -> void:
	DirAccess.make_dir_recursive_absolute(to)
	var d := DirAccess.open(from)
	for name in d.get_files():
		if name.ends_with(".json"):
			DirAccess.copy_absolute(from + name, to + name)
	for sub in d.get_directories():
		_copy_dir(from + sub + "/", to + sub + "/")

extends SceneTree
## Audit AAA constat 10 (2026-12-11) : avant / après de la variété propre à chaque ennemi
## (`feedback.json > crowd_variety > looks, flinch, strike, death_styles`), vue proche de la caméra de jeu.
## Planche 3 colonnes × 2 lignes : ligne du haut = ancien comportement (ces 4 réglages coupés), bas = nouveau.
##   1. Une horde mêlée (Faucheurs, Tireurs, Tanks, Pétards) qui avance : matières, carrures et tailles.
##   2. Six Faucheurs frappés de directions différentes (coups lourds sur 2), 0,12 s après le coup.
##   3. Six Faucheurs tués du même coup (2 coups lourds), 0,4 s après : chute, face au sol, projeté, agonie.
## Poses et matières (pas de jugement de lumière) : OpenGL.
##   xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##     -s res://tools/qa/capture_ennemis_variete.gd -- [dossier]

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
const TILE := Vector2i(800, 500)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out := args[0] if args.size() > 0 else "res://production/qa/evidence/ennemis-variete-2026-12-11/"
	Rng.begin_match(7)
	var old_dir := "user://capture_variete_data/"
	_copy_dir("res://assets/data/", old_dir)
	var fb := FileAccess.get_file_as_string(old_dir + "feedback.json")
	for key in ['"size_jitter"', '"kick"', '"twist_deg"', '\n\t\t\t"heavy"']:
		fb = fb.replace('"enabled": true, ' + key.strip_edges(true, false) if not key.begins_with("\n") else '"enabled": true,' + key,
			('"enabled": false, ' + key) if not key.begins_with("\n") else '"enabled": false,' + key)
	var f := FileAccess.open(old_dir + "feedback.json", FileAccess.WRITE)
	f.store_string(fb)
	f.close()
	var sheet := Image.create(TILE.x * 3, TILE.y * 2, false, Image.FORMAT_RGB8)
	for row in 2:
		GameData.load_all(old_dir if row == 0 else "res://assets/data/")
		var cv: Dictionary = GameData.get_domain("feedback")["crowd_variety"]
		print("ligne ", row, " looks ", cv["looks"]["enabled"], " flinch ", cv["flinch"]["enabled"],
			" morts ", cv["death_styles"]["enabled"])
		var tiles := [await _horde(), await _hits(), await _deaths()]
		for col in 3:
			sheet.blit_rect(tiles[col], Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * col, TILE.y * row))
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(out))
	var path := ProjectSettings.globalize_path(out + "variete-avant-apres.png")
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
	env.environment.background_color = Color(0.11, 0.12, 0.13)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.6, 0.6, 0.65)
	env.environment.ambient_light_energy = 0.7
	env.environment.tonemap_mode = Environment.TONE_MAPPER_AGX
	vp.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.light_color = Color(1.0, 0.9, 0.8)
	sun.rotation_degrees = Vector3(-45.0, 160.0, 0.0)
	sun.shadow_enabled = true
	vp.add_child(sun)
	var ground := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(120, 120)
	ground.mesh = plane
	var gm := StandardMaterial3D.new()
	gm.albedo_color = Color(0.16, 0.16, 0.17)
	gm.roughness = 0.95
	ground.material_override = gm
	vp.add_child(ground)
	return vp


func _camera(vp: SubViewport, at: Vector3, look: Vector3) -> void:
	var cam := Camera3D.new()
	cam.fov = 55.0
	vp.add_child(cam)
	cam.position = at
	cam.look_at(look)
	cam.current = true


func _spawn(vp: SubViewport, type: String, at: Vector3) -> Node3D:
	var e := (load(SCENES[type]) as PackedScene).instantiate() as Node3D
	vp.add_child(e)
	e.set_physics_process(false)
	e.global_position = at
	e.rotation.y = PI   # face à la caméra (+Z)
	return e


func _grab(vp: SubViewport) -> Image:
	for i in 3:
		await RenderingServer.frame_post_draw
	var img := vp.get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	vp.queue_free()
	return img


func _horde() -> Image:
	var vp := _stage()
	_camera(vp, Vector3(0.0, 5.2, 8.0), Vector3(0.0, 0.6, -1.0))
	var crowd: Array[Node3D] = []
	var types := ["faucheur", "faucheur", "faucheur", "tank", "tank", "tireur", "tireur", "petard", "petard", "faucheur",
		"tank", "faucheur"]
	for i in types.size():
		var x := -4.2 + 1.55 * float(i % 6)
		var z := -2.2 * float(i / 6) + 0.4 * float(i % 2)
		crowd.append(_spawn(vp, types[i], Vector3(x, 0.0, z)))
	for i in 30:
		await process_frame
	for e in crowd:
		e.set("ai_phase", 1)
		e.set("velocity", Vector3(0, 0, float(e.get("move_speed"))))
	await create_timer(0.5).timeout
	return await _grab(vp)


func _hits() -> Image:
	var vp := _stage()
	_camera(vp, Vector3(0.0, 3.4, 6.0), Vector3(0.0, 1.0, -0.3))
	var dirs := [Vector3(0, 0, 6), Vector3(-6, 0, 0), Vector3(6, 0, 0), Vector3(0, 0, 6), Vector3(-6, 0, 2),
		Vector3(6, 0, 2)]
	var crowd: Array[Node3D] = []
	for i in 6:
		crowd.append(_spawn(vp, "faucheur", Vector3(-3.0 + 1.2 * i, 0.0, -0.5 * float(i % 2))))
	for i in 30:
		await process_frame
	for k in crowd.size():
		var e := crowd[k]
		e.set("ai_phase", 1)
		e.set("last_hit_origin", e.global_position + dirs[k])
		e.set("last_hit_heavy", k == 3 or k == 5)
		e.set("health", float(e.get("health")) - 1.0)
	await create_timer(0.12).timeout
	return await _grab(vp)


func _deaths() -> Image:
	var vp := _stage()
	_camera(vp, Vector3(0.0, 3.4, 6.0), Vector3(0.0, 0.6, -0.3))
	var crowd: Array[Node3D] = []
	for i in 6:
		crowd.append(_spawn(vp, "faucheur", Vector3(-3.0 + 1.2 * i, 0.0, -0.5 * float(i % 2))))
	for i in 30:
		await process_frame
	for k in crowd.size():
		var e := crowd[k]
		e.set("last_hit_origin", Vector3(0.0, 0.0, 6.0))
		e.set("last_hit_heavy", k % 3 == 0)
		e.call("_die", true)
	await create_timer(0.4).timeout
	return await _grab(vp)


func _copy_dir(from: String, to: String) -> void:
	DirAccess.make_dir_recursive_absolute(to)
	var d := DirAccess.open(from)
	for name in d.get_files():
		if name.ends_with(".json"):
			DirAccess.copy_absolute(from + name, to + name)
	for sub in d.get_directories():
		_copy_dir(from + sub + "/", to + sub + "/")

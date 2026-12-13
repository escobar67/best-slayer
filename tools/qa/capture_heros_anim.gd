extends SceneTree
## Contrôle des animations des héros (Chantier 1, 2026-11-14).
## 1) Planche image par image des clips clés de chaque héros (7 images par clip, vue trois quarts face, sol visible).
## 2) Captures depuis la caméra de jeu dans l'arène (derrière le héros, plongée, champ 80°) : repos, course, attaque,
##    en plan rapproché et en pied.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##     --resolution 1920x1080 -s res://tools/qa/capture_heros_anim.gd -- <avant|apres> [planche|jeu] [héros…]
## Fichiers : production/qa/evidence/heros-<héros>-{planche,jeu-pied,jeu-rapproche}-<suffixe>-2026-11-14.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-14"
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const FANTASSIN := "res://assets/models/characters/chr_fantassin_anim.glb"
const FANTASSIN_EXTRA := "res://assets/animations/fantassin_quaternius.res"
const ARENA := "res://src/levels/arena/arena.tscn"
const TILE := Vector2i(300, 400)
const ROWS := 5  # clips par page de planche
const FRAMES := 7
const SHOT := Vector2i(640, 720)

var _player: CharacterBody3D


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var tag: String = args.pop_front() if not args.is_empty() else "avant"
	var parts := ["planche", "jeu"]
	if not args.is_empty() and args[0] in ["planche", "jeu", "visage"]:
		parts = [args.pop_front()]
	args.erase("uv")
	args.erase("profil")   # planche vue de profil (jambes de Sévère, 2026-11-14)
	var heroes: Array = args if not args.is_empty() else Roster.IDS
	if "visage" in parts:
		for hero: String in heroes:
			await _face(hero, tag)
	if "planche" in parts:
		for hero: String in heroes:
			await _sheet(hero, tag)
	if "jeu" in parts:
		for hero: String in heroes:
			await _game_shots(hero, tag)
	quit()


# --- Gros plan du visage (coutures de texture) ------------------------------------------------------------------

## Tête vue de face, trois quarts gauche, trois quarts droit et profil gauche ; rangée du haut éclairée, rangée du
## bas sans éclairage (une ligne visible seulement en haut vient des normales, visible en bas : de la texture).
func _face(hero: String, tag: String) -> void:
	var tile := Vector2i(500, 500)
	var viewport := SubViewport.new()
	viewport.size = tile
	viewport.own_world_3d = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	viewport.msaa_3d = Viewport.MSAA_4X
	root.add_child(viewport)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.13, 0.13, 0.16)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.75, 0.78, 0.9)
	env.environment.ambient_light_energy = 0.5
	viewport.add_child(env)
	var key := DirectionalLight3D.new()
	key.light_energy = 1.1
	key.rotation_degrees = Vector3(-35.0, 25.0, 0.0)
	viewport.add_child(key)
	var cam := Camera3D.new()
	cam.fov = 30.0
	viewport.add_child(cam)
	cam.current = true
	var pair := _model(hero)
	var model: Node3D = pair[0]
	viewport.add_child(model)
	model.rotation.y = PI if hero != "fantassin" else 0.0
	var mats := PaintedLook.stylize(model, PaintedLook.look_options({"outline": 0.0, "rim": 0.38}, {}))
	(pair[1] as AnimationPlayer).stop()
	for i in 4:
		await process_frame
	var head := Vector3(0, 1.75, 0)
	for skeleton: Skeleton3D in model.find_children("*", "Skeleton3D", true, false):
		for b in skeleton.get_bone_count():
			if skeleton.get_bone_name(b).to_lower().ends_with("head"):
				head = (skeleton.global_transform * skeleton.get_bone_global_pose(b)).origin
	head.y += 0.07
	var rows := 3 if OS.get_cmdline_user_args().has("uv") else 2
	var sheet := Image.create(tile.x * 4, tile.y * rows, false, Image.FORMAT_RGB8)
	for row in rows:
		for mat in mats:
			mat.shading_mode = BaseMaterial3D.SHADING_MODE_PER_PIXEL if row == 0 else BaseMaterial3D.SHADING_MODE_UNSHADED
		if row == 2:
			# diagnostic : couleur = coordonnées UV (rouge = U, vert = V) pour retrouver un défaut dans la texture
			var uv_mat := ShaderMaterial.new()
			uv_mat.shader = Shader.new()
			uv_mat.shader.code = "shader_type spatial; render_mode unshaded, cull_disabled; void fragment() { ALBEDO = vec3(UV, 0.0); }"
			for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
				mi.material_override = uv_mat
		for col in 4:
			var angle: float = [0.0, 40.0, -40.0, 85.0][col]
			var dir := Vector3(sin(deg_to_rad(angle)), 0.05, cos(deg_to_rad(angle))).normalized()
			cam.position = head + dir * 0.75
			cam.look_at(head)
			await RenderingServer.frame_post_draw
			await RenderingServer.frame_post_draw
			var img := viewport.get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, tile), Vector2i(tile.x * col, tile.y * row))
	var path := OUT + "heros-%s-visage-%s-%s.png" % [hero, tag, DATE]
	sheet.save_png(ProjectSettings.globalize_path(path))
	print("visage : ", path)
	viewport.queue_free()
	await process_frame


# --- Planches image par image ---------------------------------------------------------------------------------

func _clips(hero: String, player: AnimationPlayer) -> Array:
	if hero == "fantassin":
		return ["idle", "run", "attack_1", "attack_2", "attack_3", "dash", "jump", "throw", "quaternius/ultimate", "hit"]
	var p: Dictionary = RosterAnimator.PROFILES[hero]
	var out := [p.idle, p.run]
	out.append_array(p.combo)
	for key in ["dash", "jump", "air", "plunge", "skill", "charge", "ultimate", "land"]:
		if p.has(key) and not out.has(p[key]):
			out.append(p[key])
	if hero == "demain_9":
		out.append_array(["kick_skate", "kick_drop", "kick_mma"])
	if hero == "breche":
		out.append("Walk_Carry_Loop")
	out.append("Hit_Chest")
	return out.filter(func(c: String) -> bool: return player.has_animation(c))


func _model(hero: String) -> Array:
	var model: Node3D
	var player: AnimationPlayer
	if hero == "fantassin":
		model = (load(FANTASSIN) as PackedScene).instantiate() as Node3D
		player = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		player.add_animation_library("quaternius", load(FANTASSIN_EXTRA))
	else:
		model = (Roster.MODELS[hero] as PackedScene).instantiate() as Node3D
		player = model.get_node_or_null("Rig/RosterMotion") as AnimationPlayer
		if player == null:
			player = model.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer
	return [model, player]


func _sheet(hero: String, tag: String) -> void:
	var viewport := SubViewport.new()
	viewport.size = TILE
	viewport.own_world_3d = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	viewport.msaa_3d = Viewport.MSAA_4X
	root.add_child(viewport)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.13, 0.13, 0.16)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.75, 0.78, 0.9)
	env.environment.ambient_light_energy = 0.5
	viewport.add_child(env)
	var key := DirectionalLight3D.new()
	key.light_energy = 1.1
	key.shadow_enabled = true
	key.rotation_degrees = Vector3(-50.0, 30.0, 0.0)
	viewport.add_child(key)
	var floor := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(3.0, 3.0)
	floor.mesh = plane
	var floor_mat := StandardMaterial3D.new()
	floor_mat.albedo_color = Color(0.3, 0.3, 0.33)
	floor.material_override = floor_mat
	viewport.add_child(floor)
	var cam := Camera3D.new()
	cam.fov = 38.0
	viewport.add_child(cam)
	cam.current = true
	var label := Label.new()
	label.position = Vector2(4, 2)
	label.add_theme_font_size_override("font_size", 13)
	viewport.add_child(label)
	var pair := _model(hero)
	var model: Node3D = pair[0]
	var player: AnimationPlayer = pair[1]
	viewport.add_child(model)
	model.rotation.y = PI if hero != "fantassin" else 0.0
	PaintedLook.stylize(model, PaintedLook.look_options({"outline": 0.0, "rim": 0.38}, {}))
	# armes et objets flottants placés par l'animateur en jeu : masqués pour juger le corps
	for weapon in ["Outils", "Remparts"]:
		if model.has_node(weapon):
			(model.get_node(weapon) as Node3D).visible = false
	var clips := _clips(hero, player)
	var pages := ceili(float(clips.size()) / ROWS)
	var sheet: Image
	cam.position = Vector3(1.5, 1.45, 3.4)
	if OS.get_cmdline_user_args().has("profil"):
		cam.position = Vector3(3.7, 1.0, 0.2)
	cam.look_at(Vector3(0.0, 0.92, 0.0))
	for row in clips.size():
		var clip: String = clips[row]
		if row % ROWS == 0:
			sheet = Image.create(TILE.x * FRAMES, TILE.y * mini(ROWS, clips.size() - row), false, Image.FORMAT_RGB8)
		var length := player.get_animation(clip).length
		player.play(clip)
		player.speed_scale = 0.0
		for col in FRAMES:
			var t := length * float(col) / float(FRAMES - 1)
			if player.get_animation(clip).loop_mode != Animation.LOOP_NONE:
				t = length * float(col) / float(FRAMES)
			player.seek(t, true)
			label.text = "%s  %.2f/%.2fs" % [clip, t, length]
			await RenderingServer.frame_post_draw
			await RenderingServer.frame_post_draw
			var img := viewport.get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * col, TILE.y * (row % ROWS)))
		if row % ROWS == ROWS - 1 or row == clips.size() - 1:
			var page := row / ROWS + 1
			var path := OUT + "heros-%s-planche%d-%s-%s.png" % [hero, page, tag, DATE]
			sheet.save_png(ProjectSettings.globalize_path(path))
			print("planche : ", path, " (", page, "/", pages, ")")
	viewport.queue_free()
	await process_frame


# --- Caméra de jeu dans l'arène --------------------------------------------------------------------------------

func _ticks(count: int, buttons := 0, move := Vector2.ZERO) -> void:
	for i in count:
		_player.submit_frame(InputFrame.make(0, move, _player.pivot.rotation.y, buttons if i == 0 else 0))
		await physics_frame


func _clear_enemies() -> void:
	for group in ["enemy", "enemy_projectile"]:
		for node in get_nodes_in_group(group):
			node.queue_free()


func _grab() -> Image:
	_clear_enemies()
	await process_frame
	await RenderingServer.frame_post_draw
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	# recadrage centré autour du héros (portrait) pour une planche lisible
	var size := img.get_size()
	var w := int(size.y * float(SHOT.x) / float(SHOT.y))
	var crop := img.get_region(Rect2i((size.x - w) / 2, 0, w, size.y))
	crop.resize(SHOT.x, SHOT.y, Image.INTERPOLATE_LANCZOS)
	return crop


func _game_shots(hero: String, tag: String) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	root.get_node("MatchSettings").set("seed", 1234)
	change_scene_to_file(ARENA)
	for i in 120:
		await process_frame
		# vagues coupées dès le chargement, ennemis retirés à chaque image pendant l'attente
		if current_scene and current_scene.has_node("WaveManager"):
			current_scene.get_node("WaveManager").process_mode = Node.PROCESS_MODE_DISABLED
		_clear_enemies()
	_player = get_first_node_in_group("player") as CharacterBody3D
	if _player == null:
		push_error("pas de héros dans l'arène")
		return
	# Vagues coupées et ennemis retirés : le héros doit rester visible (repos, course, attaque).
	var waves := current_scene.get_node_or_null("WaveManager")
	if waves:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
	_clear_enemies()
	_player.camera.fov = 80.0
	_player.set("_base_fov", 80.0)
	_player.spring_arm.rotation.x = deg_to_rad(-25.0)
	var views := {"jeu-pied": 5.0, "jeu-rapproche": 2.4}
	for view: String in views:
		_player.spring_arm.spring_length = views[view]
		var sheet := Image.create(SHOT.x * 3, SHOT.y, false, Image.FORMAT_RGB8)
		await _ticks(40)
		sheet.blit_rect(await _grab(), Rect2i(Vector2i.ZERO, SHOT), Vector2i(0, 0))
		await _ticks(36, 0, Vector2(0.0, -1.0))
		sheet.blit_rect(await _grab(), Rect2i(Vector2i.ZERO, SHOT), Vector2i(SHOT.x, 0))
		await _ticks(30)
		await _ticks(7, InputFrame.ATTACK)
		sheet.blit_rect(await _grab(), Rect2i(Vector2i.ZERO, SHOT), Vector2i(SHOT.x * 2, 0))
		await _ticks(40)
		var path := OUT + "heros-%s-%s-%s-%s.png" % [hero, view, tag, DATE]
		sheet.save_png(ProjectSettings.globalize_path(path))
		print("jeu : ", path)

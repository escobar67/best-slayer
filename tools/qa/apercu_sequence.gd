extends SceneTree
## Aperçu rapide d'une séquence d'arrivée / mort / relève (refonte squelettique 2026-11-25) : le modèle seul, sans
## arène, 8 images de chaque phase (vue de côté, de dos ou de trois quarts). Quelques secondes : sert à régler les
## poses de `heroes/<id>.json > entrance` avant les captures en jeu (`capture_entrance.gd`). Les poses fabriquées du
## Fantassin (`proc/…`) n'existent qu'en jeu : ici elles retombent au repos.
## xvfb-run -a <godot> --path . --rendering-driver opengl3 --audio-driver Dummy -s res://tools/qa/apercu_sequence.gd \
##   -- <héros> <sortie.png> <phase>[@side|back|q] ...
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const Rules := preload("res://src/gameplay/player/entrance_rules.gd")
const HeroSequence := preload("res://src/gameplay/player/hero_sequence.gd")
const TILE := Vector2i(260, 300)
const FRAMES := 8
func _initialize() -> void:
	_run.call_deferred()
func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var hero: String = args.pop_front()
	var out: String = args.pop_front()
	var vp := SubViewport.new(); vp.size = TILE; vp.own_world_3d = true
	vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	root.add_child(vp)
	var env := WorldEnvironment.new(); env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.13, 0.13, 0.16)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.75, 0.78, 0.9); env.environment.ambient_light_energy = 0.6
	vp.add_child(env)
	var key := DirectionalLight3D.new(); key.rotation_degrees = Vector3(-50, 30, 0); vp.add_child(key)
	var floor := MeshInstance3D.new(); var plane := PlaneMesh.new(); plane.size = Vector2(6, 6); floor.mesh = plane; vp.add_child(floor)
	var cam := Camera3D.new(); cam.fov = 50.0; vp.add_child(cam); cam.current = true
	var label := Label.new(); label.add_theme_font_size_override("font_size", 11); vp.add_child(label)
	var body := Node3D.new(); vp.add_child(body)
	var model: Node3D; var player: AnimationPlayer
	if hero == "fantassin":
		var ps: Node3D = (load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate()
		model = ps.get_node("Body/Model"); model.get_parent().remove_child(model); model.owner = null
		player = model.find_child("AnimationPlayer", true, false)
		ps.free()
	else:
		model = (Roster.MODELS[hero] as PackedScene).instantiate()
		player = model.get_node_or_null("Rig/RosterMotion")
		if player == null: player = model.get_node("Rig").find_child("AnimationPlayer", true, false)
	body.add_child(model)
	if hero == "fantassin":
		model.transform = Transform3D(Basis(Vector3.UP, PI), Vector3.ZERO)
	var f := FileAccess.open("res://assets/data/heroes/%s.json" % hero, FileAccess.READ)
	var data: Dictionary = JSON.parse_string(f.get_as_text())
	var cfg: Dictionary = data["entrance"]
	var sk := body.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var seq := HeroSequence.new(sk, player, body, cfg.get("poses", {}))
	var sheet := Image.create(TILE.x * FRAMES, TILE.y * args.size(), false, Image.FORMAT_RGB8)
	for row in args.size():
		var spec := str(args[row]).split("@")
		var phase := spec[0]
		var view := spec[1] if spec.size() > 1 else "side"
		var block := Rules.resolve(cfg, phase)
		var length: float = seq.install(phase, block)
		match view:
			"side": cam.position = Vector3(3.8, 1.3, 0.0)
			"back": cam.position = Vector3(0.0, 2.4, 4.2)
			"q": cam.position = Vector3(2.8, 1.8, 3.0)
		player.play("seq/" + phase); player.speed_scale = 0.0
		for col in FRAMES:
			var t := length * float(col) / float(FRAMES - 1)
			player.seek(t, true)
			var up := Rules.track(block.get("offset", []), t, "up", 0.0)
			var back := Rules.track(block.get("offset", []), t, "back", 0.0)
			body.position = Vector3(0, clampf(up, -2, 2.5), clampf(back, -3, 3))
			cam.look_at(Vector3(0, 0.6, 0))
			label.text = "%s %.2f/%.2f" % [phase, t, length]
			await RenderingServer.frame_post_draw
			await RenderingServer.frame_post_draw
			var img := vp.get_texture().get_image(); img.convert(Image.FORMAT_RGB8)
			sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * col, TILE.y * row))
	sheet.save_png(out); print("OK ", out); quit()

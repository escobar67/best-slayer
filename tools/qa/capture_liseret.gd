extends SceneTree
## Liseré de préparation d'attaque (rendu AAA du 2026-12-06) : 3 Faucheurs et 1 Tank en préparation (éclat 4), vus à
## la distance de la caméra de jeu, rendus au repos, puis en ancien rendu (finesse 3, éclat du corps 0,04), puis avec les données
## (`feedback.json > rim > telegraph_sharpness`, `telegraph_body_mix`). Planche : repos, ancien rendu, nouveau rendu.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy -s res://tools/qa/capture_liseret.gd -- [dossier]
## Fichier : <dossier>/liseret-preparation-avant-apres.png (copie JPG retenue : liseret-preparation-repos-avant-apres.jpg) (défaut : production/qa/evidence/rendu-aaa-2026-12-06/)

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
## Scènes chargées au lancement (pas de preload : leurs scripts lisent les autoloads, absents à la compilation)
const ENEMY := "res://src/gameplay/enemies/enemy.tscn"
const TANK := "res://src/gameplay/enemies/tank.tscn"
const TILE := Vector2i(960, 720)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out := args[0] if args.size() > 0 else "res://production/qa/evidence/rendu-aaa-2026-12-06/"
	GameData.load_all()
	Rng.begin_match(7)
	var vp := SubViewport.new()
	vp.size = TILE
	vp.own_world_3d = true
	vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	vp.msaa_3d = Viewport.MSAA_4X
	root.add_child(vp)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.11, 0.13, 0.16)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.62, 0.75)
	env.environment.ambient_light_energy = 0.5
	env.environment.tonemap_mode = Environment.TONE_MAPPER_AGX
	vp.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.light_color = Color(1.0, 0.85, 0.7)
	sun.rotation_degrees = Vector3(-35.0, 140.0, 0.0)
	sun.shadow_enabled = true
	vp.add_child(sun)
	var ground := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(30, 30)
	ground.mesh = plane
	var gm := StandardMaterial3D.new()
	gm.albedo_color = Color(0.15, 0.16, 0.18)
	gm.roughness = 0.95
	ground.material_override = gm
	vp.add_child(ground)
	var enemies: Array[Node3D] = []
	var spots := [Vector3(-2.2, 0, 0.4), Vector3(-0.6, 0, -0.6), Vector3(1.0, 0, 0.5), Vector3(3.0, 0, -0.8)]
	for i in spots.size():
		var e := (load(TANK if i == 3 else ENEMY) as PackedScene).instantiate() as Node3D
		vp.add_child(e)
		e.set_physics_process(false)
		e.set_process(false)
		e.global_position = spots[i]
		e.rotation.y = PI + (i - 1.5) * 0.35   # face à la caméra (+Z)
		enemies.append(e)
	var cam := Camera3D.new()
	cam.fov = 50.0
	vp.add_child(cam)
	cam.position = Vector3(0.0, 6.5, 9.5)
	cam.look_at(Vector3(0.3, 1.0, 0.0))
	cam.current = true
	for i in 10:
		await process_frame
	var sheet := Image.create(TILE.x * 3, TILE.y, false, Image.FORMAT_RGB8)
	var cfg: Dictionary = GameData.get_domain("feedback").get("rim", {})
	var sharp := [3.0, 3.0, float(cfg.get("telegraph_sharpness", 3.0))]
	var glow := [0.0, 4.0, 4.0]
	# Ancien rendu (panneau du milieu) : éclat du corps d'avant le 2026-12-06 (0,04 de l'éclat), posé à la main
	for k in 3:
		for e in enemies:
			var rim: RefCounted = e.get("_rim")
			if rim != null:
				rim.call("configure", {"telegraph_sharpness": sharp[k]})
			e.call("set_glow", glow[k])
			if k == 1:
				for m: BaseMaterial3D in e.get("_model_mats"):
					m.emission_energy_multiplier = glow[k] * 0.04
		for i in 3:
			await RenderingServer.frame_post_draw
		var img := vp.get_texture().get_image()
		img.convert(Image.FORMAT_RGB8)
		sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * k, 0))
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(out))
	var path := ProjectSettings.globalize_path(out + "liseret-preparation-avant-apres.png")
	print("SHOT ", path, " ", sheet.save_png(path), " finesse ", sharp)
	quit()

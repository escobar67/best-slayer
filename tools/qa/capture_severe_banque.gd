extends SceneTree
## Planche avant / après du prototype « banque d'animations pro » de Sévère (2026-12-03).
## Chaque rangée : à gauche le clip écrit à la main (GLB), à droite son remplaçant reciblé depuis Quaternius UAL
## (`assets/animations/severe_banque.res`), 5 images chacun, vue trois quarts face.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##     -s res://tools/qa/capture_severe_banque.gd
## Fichier : production/qa/evidence/severe-banque-avant-apres-2026-12-03.png

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const BANK := "res://assets/animations/severe_banque.res"
const OUT := "res://production/qa/evidence/severe-banque-avant-apres-2026-12-03.png"
const TILE := Vector2i(220, 300)
const FRAMES := 5
## [clip d'origine, clip de la banque] : mêmes paires que `severe.json > animation_bank > clips`.
const PAIRS := [["Idle", "banque/Spell_Simple_Idle_Loop"], ["Cast_Left", "banque/Punch_Jab"],
	["Cast_Right", "banque/Punch_Cross"], ["Cast_Split", "banque/Spell_Simple_Shoot"],
	["Charge", "banque/Spell_Simple_Enter"], ["Seal", "banque/Interact"], ["Hit_Chest", "banque/Hit_Chest"],
	["Death01", "banque/Death01"]]


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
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
	key.rotation_degrees = Vector3(-35.0, 25.0, 0.0)
	viewport.add_child(key)
	var floor := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(6, 6)
	floor.mesh = plane
	viewport.add_child(floor)
	var cam := Camera3D.new()
	cam.fov = 32.0
	viewport.add_child(cam)
	cam.current = true
	cam.position = Vector3(-1.9, 1.5, -3.4)   # le Rig est tourné de PI : Sévère regarde -Z
	cam.look_at(Vector3(0, 1.05, 0))
	var model := (Roster.MODELS["severe"] as PackedScene).instantiate() as Node3D
	viewport.add_child(model)
	PaintedLook.stylize(model, PaintedLook.look_options({"outline": 0.0, "rim": 0.38}, {}))
	var player := model.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer
	player.add_animation_library("banque", load(BANK) as AnimationLibrary)
	var sheet := Image.create(TILE.x * FRAMES * 2 + 20, TILE.y * PAIRS.size(), false, Image.FORMAT_RGB8)
	sheet.fill(Color(0.9, 0.9, 0.9))
	for row in PAIRS.size():
		for side in 2:
			var clip: String = PAIRS[row][side]
			if not player.has_animation(clip):
				print("absent : ", clip)
				continue
			var length := player.get_animation(clip).length
			player.play(clip)
			for f in FRAMES:
				player.seek(length * float(f) / float(FRAMES - 1) * 0.999, true)
				await RenderingServer.frame_post_draw
				await RenderingServer.frame_post_draw
				var img := viewport.get_texture().get_image()
				img.convert(Image.FORMAT_RGB8)
				var x := side * (TILE.x * FRAMES + 20) + f * TILE.x
				sheet.blit_rect(img, Rect2i(Vector2i.ZERO, TILE), Vector2i(x, row * TILE.y))
	sheet.save_png(ProjectSettings.globalize_path(OUT))
	print("planche : ", OUT)
	quit()

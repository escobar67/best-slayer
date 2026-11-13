extends SceneTree
## Les héros en jeu (rendu peint, éclairage de l'arène, pose d'attente) : caméra de jeu puis gros plans face,
## trois quarts dos, profil et dos. Sert à juger les modèles là où le joueur les voit.
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_modeles_jeu.gd -- <suffixe> [héros…]
## Fichiers : production/qa/evidence/modeles-jeu-<héros>-<suffixe>.png (caméra de jeu + 4 gros plans)

const OUT := "res://production/qa/evidence/"
const ARENA := "res://src/levels/arena/arena.tscn"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
## Angle autour du héros (0 = devant lui), distance, hauteur visée.
const CLOSE := [[20.0, 3.4], [150.0, 3.4], [90.0, 3.4], [180.0, 3.4]]


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var tag := "avant"
	if not args.is_empty():
		tag = args.pop_front()
	var heroes: Array = args if not args.is_empty() else Roster.IDS
	for hero: String in heroes:
		root.get_node("MatchSettings").set("hero", hero)
		change_scene_to_file(ARENA)
		for i in 50:
			await process_frame
		var player := get_first_node_in_group("player") as CharacterBody3D
		current_scene.get_node("WaveManager").process_mode = Node.PROCESS_MODE_DISABLED
		for i in 40:
			player.submit_frame(InputFrame.make(0, Vector2.ZERO, player.pivot.rotation.y, 0))
			await physics_frame
		var tiles: Array[Image] = [await _grab()]
		var close := Camera3D.new()
		close.fov = 34.0
		root.add_child(close)
		close.current = true
		var facing: Vector3 = -player.body.global_basis.z
		for view: Array in CLOSE:
			var dir := facing.rotated(Vector3.UP, deg_to_rad(view[0]))
			close.global_position = player.global_position + dir * float(view[1]) + Vector3.UP * 1.25
			close.look_at(player.global_position + Vector3.UP * 1.0)
			tiles.append(await _grab())
		close.queue_free()
		var size := tiles[0].get_size()
		var crop := Vector2i(int(size.y * 0.62), size.y)
		var sheet := Image.create(size.x + crop.x * CLOSE.size(), size.y, false, Image.FORMAT_RGB8)
		sheet.blit_rect(tiles[0], Rect2i(Vector2i.ZERO, size), Vector2i.ZERO)
		for i in CLOSE.size():
			sheet.blit_rect(tiles[i + 1], Rect2i(Vector2i((size.x - crop.x) / 2, 0), crop), Vector2i(size.x + i * crop.x, 0))
		print("SHOT ", hero, " ", sheet.save_png(ProjectSettings.globalize_path(OUT + "modeles-jeu-%s-%s.png" % [hero, tag])))
	quit()


func _grab() -> Image:
	for i in 3:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	return img

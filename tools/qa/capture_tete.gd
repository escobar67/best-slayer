extends SceneTree
## Gros plans de la tête d'un héros en jeu (rendu peint, éclairage de l'arène, pose d'attente) : face, trois-quarts
## gauche, dos, trois-quarts droit, puis la caméra de jeu. Sert à juger un visage ou une coiffure là où le joueur les voit.
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_tete.gd -- <suffixe> [héros…]
## Fichiers : production/qa/evidence/tete-<héros>-<suffixe>.png (4 gros plans + caméra de jeu)

const OUT := "res://production/qa/evidence/"
const ARENA := "res://src/levels/arena/arena.tscn"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
## Angle autour du héros (0 = devant lui, 90 = sa gauche), distance de la caméra (m).
const CLOSE := [[0.0, 1.1], [55.0, 1.1], [180.0, 1.1], [-45.0, 1.1]]
const TILE := 600


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var tag := "essai"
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
		for layer in current_scene.find_children("*", "CanvasLayer", true, false):
			(layer as CanvasLayer).visible = false
		for i in 40:
			player.submit_frame(InputFrame.make(0, Vector2.ZERO, player.pivot.rotation.y, 0))
			await physics_frame
		var game := await _grab()
		var head := _head_position(player)
		var close := Camera3D.new()
		close.fov = 22.0
		root.add_child(close)
		close.current = true
		var facing: Vector3 = -player.body.global_basis.z
		var tiles: Array[Image] = []
		for view: Array in CLOSE:
			var dir := facing.rotated(Vector3.UP, deg_to_rad(view[0]))
			close.global_position = head + dir * float(view[1]) + Vector3.UP * 0.12
			close.look_at(head)
			tiles.append(await _grab())
		close.queue_free()
		var size := tiles[0].get_size()
		var side := mini(size.x, size.y)
		var sheet := Image.create(TILE * (CLOSE.size() + 1), TILE, false, Image.FORMAT_RGB8)
		for i in tiles.size():
			var sq := tiles[i].get_region(Rect2i((size.x - side) / 2, (size.y - side) / 2, side, side))
			sq.resize(TILE, TILE, Image.INTERPOLATE_LANCZOS)
			sheet.blit_rect(sq, Rect2i(0, 0, TILE, TILE), Vector2i(i * TILE, 0))
		var g := game.get_region(Rect2i((size.x - side) / 2, (size.y - side) / 2, side, side))
		g.resize(TILE, TILE, Image.INTERPOLATE_LANCZOS)
		sheet.blit_rect(g, Rect2i(0, 0, TILE, TILE), Vector2i(CLOSE.size() * TILE, 0))
		print("SHOT ", hero, " ", sheet.save_png(ProjectSettings.globalize_path(OUT + "tete-%s-%s.png" % [hero, tag])))
	quit()


## Position de l'os de la tête (milieu du crâne), ou à défaut 1,62 m au-dessus des pieds.
func _head_position(player: Node3D) -> Vector3:
	for skeleton: Skeleton3D in player.find_children("*", "Skeleton3D", true, false):
		for b in skeleton.get_bone_count():
			var bone := skeleton.get_bone_name(b)
			if bone.ends_with("Head") or bone == "Head":
				return skeleton.global_transform * skeleton.get_bone_global_pose(b).origin + Vector3.UP * 0.07
	return player.global_position + Vector3.UP * 1.62


func _grab() -> Image:
	for i in 3:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	return img

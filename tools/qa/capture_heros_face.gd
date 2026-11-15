extends SceneTree
## Héros vus de face dans le hub, comme quand le joueur tourne la caméra vers lui (retours de Juan David du
## 2026-11-15 : bras de Sévère, épaule du Fantassin, bras croisés et pieds dans le sol de Demain-9).
## Quatre vues par héros, au repos : face en pied, face rapprochée (bras), trois quarts rapproché, profil au ras du sol
## (pieds). Les vues rapprochées visent la poitrine (os « Spine2 ») : Sévère lévite.
## xvfb-run -a -s "-screen 0 1800x900x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1800x900 -s res://tools/qa/capture_heros_face.gd -- <suffixe> [héros…]
## Fichier : production/qa/evidence/heros-face-<suffixe>.png (une ligne de 4 vues par héros)

const OUT := "res://production/qa/evidence/"
const TILE := Vector2i(450, 900)
const HEROES := ["fantassin", "breche", "severe", "demain_9"]


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var tag := args[0] if args.size() > 0 else "test"
	var heroes: Array = Array(args.slice(1)) if args.size() > 1 else HEROES
	var sheet := Image.create(TILE.x * 4, TILE.y * heroes.size(), false, Image.FORMAT_RGB8)
	for row in heroes.size():
		root.get_node("MatchSettings").set("hero", heroes[row])
		change_scene_to_file("res://src/levels/hub/hub.tscn")
		for i in 50:
			await process_frame
		var player: Node3D = current_scene.get("player")
		var body := player.get("body") as Node3D
		var front := body.global_basis.z.normalized()   # le héros regarde vers -Z de son corps
		front = -front
		var side := front.cross(Vector3.UP).normalized()
		var cam := Camera3D.new()
		current_scene.add_child(cam)
		cam.make_current()
		var feet := player.global_position
		var chest := _chest(body, feet)
		var views := [
			[feet + front * 4.2 + Vector3.UP * 1.3, feet + Vector3.UP * 1.0, 40.0],
			[chest + front * 1.9 + side * 0.4 + Vector3.UP * 0.15, chest - Vector3.UP * 0.1, 40.0],
			[chest + front * 1.5 + side * 1.1 + Vector3.UP * 0.3, chest - Vector3.UP * 0.05, 40.0],
			[feet + side * 2.6 + Vector3.UP * 0.25, feet + Vector3.UP * 0.35, 35.0],
		]
		for col in 4:
			var v: Array = views[col]
			cam.fov = float(v[2])
			cam.global_position = v[0]
			cam.look_at(v[1])
			for i in 6:
				await process_frame
			await RenderingServer.frame_post_draw
			var img := root.get_viewport().get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			var crop := img.get_region(Rect2i((img.get_width() - TILE.x) / 2, (img.get_height() - TILE.y) / 2, TILE.x, TILE.y))
			sheet.blit_rect(crop, Rect2i(Vector2i.ZERO, TILE), Vector2i(col * TILE.x, row * TILE.y))
		print("HERO ", heroes[row], " pieds y=", snappedf(feet.y, 0.001))
		cam.queue_free()
	var path := OUT + "heros-face-%s.png" % tag
	print("SHOT ", path, " err=", sheet.save_png(ProjectSettings.globalize_path(path)))
	quit()


## Poitrine du héros (os dont le nom finit par « Spine2 »), sinon 1,35 m au-dessus des pieds.
static func _chest(body: Node3D, feet: Vector3) -> Vector3:
	for node in body.find_children("*", "Skeleton3D", true, false):
		var skel := node as Skeleton3D
		for b in skel.get_bone_count():
			if skel.get_bone_name(b).ends_with("Spine2"):
				return (skel.global_transform * skel.get_bone_global_pose(b)).origin
	return feet + Vector3.UP * 1.35

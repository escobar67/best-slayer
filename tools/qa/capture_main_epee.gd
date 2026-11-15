extends SceneTree
## Main droite du Fantassin et poignée de son épée, au repos dans le hub (deux vues rapprochées). Contrôle du
## 2026-11-15 (« la main pend sous la garde »).
## xvfb-run -a -s "-screen 0 1200x600x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1200x600 -s res://tools/qa/capture_main_epee.gd -- <fichier.png>

func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var out := OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/main.png"
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	for i in 50:
		await process_frame
	var player: Node3D = current_scene.get("player")
	var body := player.get("body") as Node3D
	var skel := body.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var bone := -1
	for b in skel.get_bone_count():
		if skel.get_bone_name(b).ends_with("RightHand"):
			bone = b
	var hand := (skel.global_transform * skel.get_bone_global_pose(bone)).origin
	var front := -body.global_basis.z.normalized()
	front = -front
	var side := front.cross(Vector3.UP).normalized()
	var cam := Camera3D.new()
	current_scene.add_child(cam)
	cam.make_current()
	cam.fov = 30.0
	var sheet := Image.create(1200, 600, false, Image.FORMAT_RGB8)
	var views := [hand + front * 1.1 + Vector3.UP * 0.15, hand - side * 1.1 + front * 0.3 + Vector3.UP * 0.1]
	for i in 2:
		cam.global_position = views[i]
		cam.look_at(hand + Vector3.DOWN * 0.05)
		for k in 6:
			await process_frame
		await RenderingServer.frame_post_draw
		var img := root.get_viewport().get_texture().get_image()
		img.convert(Image.FORMAT_RGB8)
		sheet.blit_rect(img.get_region(Rect2i(300, 0, 600, 600)), Rect2i(0, 0, 600, 600), Vector2i(i * 600, 0))
	print("SHOT ", out, " err=", sheet.save_png(out), " main=", hand)
	quit()

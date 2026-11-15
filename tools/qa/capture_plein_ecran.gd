extends SceneTree
## Vérifie le démarrage en plein écran et le rendu 3D plafonné à 1080p (2026-11-15, jeu remis aux testeurs).
## xvfb-run -a -s "-screen 0 WxHx24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   -s res://tools/qa/capture_plein_ecran.gd -- <suffixe>
## Sans --resolution : la fenêtre doit prendre tout l'écran d'elle-même. Fichiers : production/qa/evidence/
## plein-ecran-{menu,hub}-<suffixe>.png ; le journal donne mode, taille de fenêtre et échelle 3D appliquée.

const OUT := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var tag := OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "test"
	change_scene_to_file("res://src/ui/main_menu.tscn")   # un script -s ne charge pas la scène principale
	for i in 60:
		await process_frame
	await _shot("menu", tag)
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	for i in 40:
		await process_frame
	await _shot("hub", tag)
	quit()


func _shot(view: String, tag: String) -> void:
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "plein-ecran-%s-%s.png" % [view, tag]
	print("PLEIN_ECRAN ", view, " mode=", DisplayServer.window_get_mode(), " fenetre=", DisplayServer.window_get_size(),
		" ecran=", DisplayServer.screen_get_size(), " image=", img.get_size(),
		" echelle3d=", root.scaling_3d_scale, " fsr=", root.scaling_3d_mode, " err=", img.save_png(ProjectSettings.globalize_path(path)))

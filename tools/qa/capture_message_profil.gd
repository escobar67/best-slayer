extends SceneTree
## Audit AAA 2026-12-09 constat 20 : capture du message de profil (« lecture seule ») par-dessus l'arène, pour vérifier
## qu'il reste dans le coin bas droit et laisse la partie dégagée.
## VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_message_profil.gd
## Fichier : production/qa/evidence/message-lecture-seule-2026-12-09/arene-message-coin.png

const OUT := "res://production/qa/evidence/message-lecture-seule-2026-12-09/arene-message-coin.png"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	for i in 20:
		await process_frame
	var indicator: Node = root.get_node("SaveIndicator")
	indicator.get("model").on_notice("Le jeu est déjà ouvert : ce profil est en lecture seule.")
	for i in 3:
		await process_frame
	await RenderingServer.frame_post_draw
	var img := root.get_texture().get_image()
	print("SHOT ", OUT, " err=", img.save_png(ProjectSettings.globalize_path(OUT)))
	quit()

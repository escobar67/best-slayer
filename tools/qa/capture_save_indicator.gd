extends SceneTree
## Capture de l'indicateur de sauvegarde (story profil-et-sauvegarde-004) : icône en bas à droite après une
## écriture réussie + message d'avis en haut (profil restauré depuis un secours), sur le hub.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 -s res://tools/qa/capture_save_indicator.gd

const OUT := "res://production/qa/evidence/"
const DIR := "user://capture_save_indicator"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", DIR)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(DIR))
	ps.call("load_profile")
	change_scene_to_file("res://src/levels/hub/hub.tscn")
	await _wait(40)
	ps.call("save", "capture")
	ps.emit_signal("load_notice", "Ta sauvegarde était abîmée : la copie de secours la plus récente a été restaurée.")
	await _wait(3)
	print("ICON ", root.get_node("SaveIndicator").get("model").call("icon_alpha"))
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", img.save_png(ProjectSettings.globalize_path(OUT + "save-icon-2026-11-12.png")))
	ps.call("release_lock")
	for f in DirAccess.get_files_at(DIR):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(DIR + "/" + f))
	quit()

extends SceneTree
## Capture du contour à la couleur du joueur (GDD Multijoueur PVE L5, CA-14 ; 2026-11-22) dans la scène « coop
## locale », depuis la caméra du héros local : J1 (Fantassin, blanc cassé) et trois bots devant lui, J2 Brèche (vert
## menthe), J3 Sévère (gris-bleu), J4 Demain-9 (corail clair), au milieu des premiers ennemis.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_coop_contours.gd [-- --out=<fichier.png>]
## Fichier par défaut : production/qa/evidence/coop-contours-2026-11-22.png

const OUT := "res://production/qa/evidence/coop-contours-2026-11-22.png"
const SCENE := "res://src/levels/arena/coop_local_test.tscn"
const SEED := 20261122


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var out := OUT
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			out = a.substr(6)
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", SEED)
	settings.set("mutators", "off")
	change_scene_to_file(SCENE)
	for i in 5:
		await process_frame
	var local := current_scene.get_node("Player") as Node3D
	local.set("hub_mode", true)   # invulnérable pour la capture
	var arm := local.get("spring_arm") as Node3D
	arm.rotation.x = deg_to_rad(-24.0)
	for i in 120:
		await physics_frame
	var server := current_scene.get_node("MatchServer")
	var cam := root.get_viewport().get_camera_3d()
	var fwd := -cam.global_transform.basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := fwd.cross(Vector3.UP).normalized()
	var spots := [fwd * 5.0 - side * 3.2, fwd * 7.5, fwd * 5.0 + side * 3.2]
	for k in 3:
		var bot := server.call("hero_in_slot", k + 2) as Node3D
		bot.set("hub_mode", true)
		bot.global_position = local.global_position + (spots[k] as Vector3)
	for i in 20:
		await physics_frame
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(out) if out.begins_with("res://") else out)
	var modes := []
	for s in [1, 2, 3, 4]:
		var mats: Array = (server.call("hero_in_slot", s) as Node).get("_model_mats")
		modes.append(int((mats[0] as BaseMaterial3D).stencil_mode) if not mats.is_empty() else -1)
	print("SHOT contours ", img.get_size(), " err=", err, " stencil=", modes)
	quit()

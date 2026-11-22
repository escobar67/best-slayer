extends SceneTree
## Capture des portraits des alliés (plan multijoueur E22) dans la scène « coop locale », depuis la caméra du héros
## local : trois bots alliés devant le héros, leur nom au-dessus d'eux à leur couleur de joueur ; J3 est à terre (délai
## sur son portrait), J2 a perdu de la vie.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_coop_allies.gd
## Fichier : production/qa/evidence/coop-allies-hud-2026-11-22.png

const OUT := "res://production/qa/evidence/coop-allies-hud-2026-11-22.png"
const SCENE := "res://src/levels/arena/coop_local_test.tscn"
const SEED := 20261122


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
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
	arm.rotation.x = deg_to_rad(-22.0)
	for i in 120:
		await physics_frame
	var server := current_scene.get_node("MatchServer")
	var cam := root.get_viewport().get_camera_3d()
	var fwd := -cam.global_transform.basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := fwd.cross(Vector3.UP).normalized()
	var spots := [fwd * 6.0 - side * 4.0, fwd * 9.0, fwd * 6.0 + side * 4.0]
	for k in 3:
		var bot := server.call("hero_in_slot", k + 2) as Node3D
		bot.set("hub_mode", true)
		bot.global_position = local.global_position + (spots[k] as Vector3)
	var hurt := server.call("hero_in_slot", 2) as Node
	hurt.set("health", float(hurt.get("max_health")) * 0.45)
	(server.call("hero_in_slot", 3) as Node).set("hub_mode", false)
	(server.call("hero_in_slot", 3) as Node).call("_die")
	for i in 30:
		await physics_frame
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT))
	print("SHOT allies ", img.get_size(), " err=", err, " à terre=", server.call("downed"))
	quit()

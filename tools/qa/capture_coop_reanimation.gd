extends SceneTree
## Capture de la stèle de réanimation (plan multijoueur E04) dans la scène « coop locale », depuis la caméra du héros
## local : trois bots tombent devant le héros (une couleur de joueur chacun), qui se tient dans le cercle de J2 ; la capture est prise à mi-réanimation.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_coop_reanimation.gd -- [secondes dans le cercle]
## Fichier : production/qa/evidence/coop-reanimation-2026-11-21.png

const OUT := "res://production/qa/evidence/coop-reanimation-2026-11-21.png"
const SCENE := "res://src/levels/arena/coop_local_test.tscn"
const SEED := 20261121

var _seconds := 1.6


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_seconds = float(args[0])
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
	arm.rotation.x = deg_to_rad(-30.0)
	for i in 120:
		await physics_frame
	var server := current_scene.get_node("MatchServer")
	var cam := root.get_viewport().get_camera_3d()
	var fwd := -cam.global_transform.basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	# Trois bots tombent en arc devant le héros (couleurs J2, J3, J4 côte à côte) ; le héros se tient dans le cercle J2
	var side := fwd.cross(Vector3.UP).normalized()
	var spots := [fwd * 4.0, fwd * 7.0 - side * 5.5, fwd * 7.0 + side * 5.5]
	var victim := server.call("hero_in_slot", 2) as Node3D
	for k in 3:
		var bot := server.call("hero_in_slot", k + 2) as Node3D
		bot.global_position = local.global_position + (spots[k] as Vector3)
		bot.call("_die")
	var stand := victim.global_position - fwd * 1.4
	for i in int(_seconds * 60.0):
		local.global_position = stand
		await physics_frame
	await process_frame
	await process_frame
	var down: Array = server.call("downed")
	var img := root.get_viewport().get_texture().get_image()
	var err := img.save_png(ProjectSettings.globalize_path(OUT))
	print("SHOT reanimation ", img.get_size(), " err=", err, " à terre=", down, " tick=", server.get("tick"))
	quit()

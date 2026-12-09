extends SceneTree
## Captures de la lumière tenue du Sceau de braise de Sévère (clic droit, 2026-12-08) à La Fonderie, depuis la caméra
## de jeu : le sceau est posé devant le héros ; images à la pose, entre deux pulsations, sur une pulsation (après 3
## tombées) et pendant le refroidissement. Suffixe « sans » : même séquence sans la lumière tenue (avant).
## Linux : VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_sceau_lumiere.gd -- avec

const OUT := "res://production/qa/evidence/zones-boss-2026-12-08/"
const ARENA := "res://src/levels/fonderie/fonderie_arena.tscn"

var _suffix := "avec"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	var file := "sceau-%s-%s.png" % [name, _suffix]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _run() -> void:
	var severe_fx := load("res://src/vfx/severe_fx.gd")
	(root.get_node("Settings").get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "severe")
	change_scene_to_file(ARENA)
	await _wait(20)
	var waves := current_scene.find_child("WaveManager", true, false)
	if waves != null:
		waves.set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	await create_timer(1.0).timeout
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	var center := player.global_position + fwd.normalized() * 6.0
	center.y = player.global_position.y
	var parent := player.get_parent()
	var radius := 3.6
	var zone: MeshInstance3D = severe_fx.seal_zone(parent, center, radius)
	if _suffix == "sans" and zone.get_node_or_null(^"SealLight") != null:
		zone.get_node(^"SealLight").free()
	await create_timer(0.06).timeout
	paused = true
	await _shot("1-pose")
	paused = false
	for i in 3:
		await create_timer(0.35).timeout
		severe_fx.seal_pulse(parent, zone, center, radius)
	await create_timer(0.25).timeout
	paused = true
	await _shot("2-entre-pulsations")
	paused = false
	await create_timer(0.05).timeout
	severe_fx.seal_pulse(parent, zone, center, radius)
	await create_timer(0.05).timeout
	paused = true
	await _shot("3-pulsation")
	paused = false
	quit()

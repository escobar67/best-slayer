extends SceneTree
## Captures « caméra et taille de l'interface » (2026-11-12), à lancer en 1920×1080 :
##   arene      : caméra de jeu dans l'arène, une vague en cours (HUD de combat visible)
##   titre      : écran titre
##   lancement  : écran de lancement (héros, mode, difficulté)
##   offre      : écran d'amélioration (3 cartes)
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 --audio-driver Dummy -s res://tools/qa/capture_camera_ui.gd -- <suffixe>
## Fichiers : production/qa/evidence/camera-ui-<sujet>-<suffixe>-<date>.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-12"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

var _tag := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_tag = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", label, " ", img.get_size(), " ", img.save_png(ProjectSettings.globalize_path(OUT + "camera-ui-%s-%s-%s.png" % [label, _tag, DATE])))


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "severe")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	var player := get_first_node_in_group("player") as CharacterBody3D
	player.set("_hurt_left", 9999.0)
	var wm: Node = current_scene.get_node("WaveManager")
	wm.set("current_wave", 6)
	for i in 14:
		var a := float(i) / 14.0 * TAU
		wm.call("_spawn_enemy", {"type": ["faucheur", "tireur", "tank", "petard"][i % 4], "elite": i == 3},
			player.global_position + Vector3(cos(a), 0, sin(a)) * (5.0 + float(i % 3) * 3.0))
	for i in 50:
		player.submit_frame(InputFrame.make(0, Vector2.ZERO, player.pivot.rotation.y, 0))
		await physics_frame
	await _shot("arene")
	current_scene.get_node("LevelUpUI").call("_on_leveled_up", 2)
	await _wait(20)
	await _shot("offre")
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await _wait(30)
	await _shot("titre")
	current_scene.call("_open_launch")
	await _wait(20)
	await _shot("lancement")
	quit()

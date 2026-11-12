extends SceneTree
## Captures des mutateurs de partie (preuves UI/visuelles, epic mutateurs-de-partie, stories 004 et 005) :
## bandeau de début de partie, fiche Tab avec les lignes « Mutateurs », arène en Nuit Néon avec ennemis.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_mutators.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_mutators.gd

const OUT := "res://production/qa/evidence/"
const ARENA := "res://src/levels/arena/arena.tscn"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)), " ", img.get_size())


func _open(mutators: String) -> void:
	root.get_node("MatchSettings").set("mutators", mutators)
	change_scene_to_file(ARENA)
	await _wait(30)


func _run() -> void:
	# 1. Bandeau de début de partie : deux mutateurs
	await _open("sang_chaud,gravite_lunaire")
	var panel := current_scene.find_child("MutatorBanner", true, false).get_node("Panel") as Control
	for i in 600:
		if panel.visible and panel.modulate.a >= 0.99:
			break
		await process_frame
	await _shot("mutateurs-bandeau-2026-11-12.png")
	# 2. Fiche Tab : lignes « Mutateurs » sous la graine, sources « mutator: » dans le détail des stats
	Input.action_press("sheet")
	await _wait(6)
	await _shot("mutateurs-fiche-tab-2026-11-12.png")
	Input.action_release("sheet")
	# 3. Nuit Néon : arène assombrie, ennemis éclairés à la couleur de leur attaque
	await _open("nuit_neon")
	var wm := current_scene.get_node("WaveManager")
	var player := get_first_node_in_group("player") as Node3D
	var p := player.global_position
	var types := ["faucheur", "tireur", "tank", "petard", "faucheur", "tireur"]
	for i in types.size():
		var offset := Vector3(-7.5 + 3.0 * i, 0.0, -7.0 - 1.5 * (i % 2))
		wm.call("_spawn_enemy", {"type": types[i], "elite": false, "affix": ""}, p + offset)
	await _wait(50)
	await _shot("mutateurs-nuit-neon-2026-11-12.png")
	quit()

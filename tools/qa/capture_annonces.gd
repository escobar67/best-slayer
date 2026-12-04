extends SceneTree
## Captures de la file des annonces (audit complet du 2026-12-04, point 41) : ramassage dans le bandeau avec une annonce
## de vague, puis entrée de boss (carte-titre en bande haute) avec annonces empilées dessous, sans chevauchement.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1600x900 -s res://tools/qa/capture_annonces.gd

const OUT := "res://production/qa/evidence/annonces-file-2026-12-04/"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var err := img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9)
	print("SHOT ", name, " ", err, " ", img.get_size())


## Rendu logiciel lent : les annonces affichées restent le temps de la capture.
func _hold(hud: Node) -> void:
	for e: Dictionary in (hud.get("announce_queue") as RefCounted).get("visible"):
		if float(e["seconds"]) >= 0.0:
			e["left"] = 60.0


func _freeze_card(on: bool) -> void:
	for n in root.find_children("*", "Control", true, false):
		if n.has_method("show_intro"):
			for key in ["_tween", "_bars_tween", "_reveal_tween"]:
				var t := n.get(key) as Tween
				if t != null and t.is_valid():
					t.set_speed_scale(0.0 if on else 1.0)


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	var wm := current_scene.get_node("WaveManager")
	wm.set_physics_process(false)
	var hud := current_scene.get_node("HUD")
	var player := get_first_node_in_group("player") as Node3D
	player.set("_hurt_left", 9999.0)
	for e in get_nodes_in_group("enemy"):
		e.queue_free()
	await _wait(4)
	# 1. Ramassage + vague : deux lignes empilées en haut, rien au centre
	hud.call("announce", "wave", "VAGUE 3", "Dernière vague avant le boss !")
	player.call("add_item", {"id": "p41_capture", "name": "Puissance brute", "description": "+10 % de dégâts.",
		"rarity": "rare"})
	_hold(hud)
	await _wait(30)
	await _shot("1-ramassage-et-vague.jpg")
	(hud.get("announce_queue") as RefCounted).call("clear")
	# 2. Entrée de boss : carte-titre en bande haute, sous la barre ; annonces simultanées dessous
	wm.set("_boss_is_final", false)
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	boss.global_position = player.global_position + Vector3(0.0, 0.0, -11.0)
	var arrival := float((boss.get("boss") as Dictionary).get("intro_time", 2.0))
	await _wait(2)
	hud.call("announce", "event", "Autel du Pacte", "Sacrifie 10 % de vie max pour un objet")
	hud.call("announce", "pickup", "Lame du Néant", "+15 % de vitesse d'attaque")
	hud.call("announce", "wave", "VAGUE 4", "")
	_hold(hud)
	print("intro ", arrival)
	for i in 200:
		await process_frame
		var show: Node = null
		for n in root.find_children("*", "Control", true, false):
			if n.has_method("show_intro"):
				show = n
		if show != null and str(show.get("last_card")) == "intro":
			break
	await _wait(12)
	_freeze_card(true)
	_hold(hud)
	await _wait(2)
	await _shot("2-entree-boss-bande-haute.jpg")
	quit()

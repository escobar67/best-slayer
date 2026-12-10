extends SceneTree
## Garde de l'Astrarique (2026-12-10) : fermée (coque violette, barre « PROTÉGÉE », coups ×0,1), puis ouverte
## (« OUVERTE ! », coque effacée). Boss invoqué par le panneau F1 du mode Entraînement, vu par la caméra de jeu ; le
## héros la frappe par Combat.hit (comme une lame) pour montrer la coque qui s'illumine et la barre qui baisse.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_astrarique_garde.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_astrarique_garde.gd

const Combat := preload("res://src/gameplay/combat/combat.gd")
const OUT := "res://production/qa/evidence/astrarique-garde-2026-12-10/"
const RECOVER := 4


func _initialize() -> void:
	_run.call_deferred()


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var err := img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9)
	print("SHOT ", name, " ", err, " ", img.get_size())


func _run() -> void:
	change_scene_to_file("res://src/ui/main_menu.tscn")
	for i in 20:
		await process_frame
	(root.find_child("PracticeButton", true, false) as Button).pressed.emit()
	var t := 0
	while (current_scene == null or current_scene.get_node_or_null("WaveManager") == null) and t < 3000:
		await process_frame
		t += 1
	for i in 60:
		await process_frame
	var panel := current_scene.get_node("PracticePanel")
	panel.call("toggle")
	await process_frame
	(panel.find_child("Invincible", true, false) as Button).pressed.emit()
	(panel.find_child("Summon_astrarique", true, false) as Button).pressed.emit()
	panel.call("toggle")
	var boss: Node3D = current_scene.get_node("WaveManager").get("boss")
	var player := current_scene.get_node("Player") as Node3D
	# Entrée passée, puis : fermée (repos), fermée frappée, ouverte (récupération forcée), ouverte frappée
	await _frames(330, boss, player)
	for step: String in ["1-fermee", "2-fermee-coup", "3-ouverte", "4-ouverte-coup"]:
		var want_closed := step.contains("fermee")
		var guard := 0
		while bool(boss.call("is_guard_closed")) != want_closed and guard < 600:
			if not want_closed:
				boss.call("_enter", RECOVER)   # récupération forcée : elle s'ouvre
			await _frames(1, boss, player)
			guard += 1
		var dmg := 0
		if step.ends_with("coup"):
			for k in 3:
				dmg += Combat.hit(boss, 40.0, player.global_position, 0.0, {"source": player, "team": "hero"})
		await _frames(4 if step.ends_with("coup") else (3 if step == "3-ouverte" else 20), boss, player)
		print("STATE ", step, " closed=", boss.call("is_guard_closed"), " hp=", boss.get("health"), " dmg=", dmg)
		await _shot(step + ".jpg")
	quit()


## Avance `n` images, le héros tourné vers le boss (caméra de jeu derrière lui).
func _frames(n: int, boss: Node3D, player: Node3D) -> void:
	for i in n:
		if is_instance_valid(boss):
			var to := boss.global_position - player.global_position
			var pivot := player.get("pivot") as Node3D
			if pivot != null:
				pivot.rotation.y = atan2(-to.x, -to.z)
		await process_frame

extends SceneTree
## Bug du 2026-12-04 (« l'ennemi était bloqué dans le mur et glitchait », La Fonderie) : une mêlée de Faucheurs
## plaquée au muret est repoussée fort (80 m/s, toutes les 20 images) ; avec le muret de 4 m, tous restent dans la
## cour, devant le garde-corps. Ligne « MUR » : x le plus grand atteint, et combien d'ennemis sont passés derrière.
##   xvfb-run -a Godot --path . --rendering-driver opengl3 --audio-driver Dummy -s res://tools/qa/capture_fonderie_mur.gd

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("map", "fonderie")
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	for i in 30:
		await process_frame
	var arena := current_scene as Node3D
	var waves := arena.get_node("WaveManager")
	waves.set_physics_process(false)   # pas de vague ni de filet de sécurité : seul le muret retient la mêlée
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	player.global_position = Vector3(10.0, 0.1, 0.0)
	for i in 12:
		waves.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""},
			Vector3(21.0 + (i % 3) * 0.6, 0.0, -3.0 + i * 0.5))
	var enemies: Array[Node3D] = []
	for n: Node in waves.get_children():
		if n.is_in_group("enemy"):
			enemies.append(n as Node3D)
	var worst := 0.0
	for t in 240:
		if t % 20 == 0:
			for e in enemies:
				if is_instance_valid(e):
					e.set("_knockback", Vector3(80.0, 0.0, 0.0))
		await physics_frame
		for e in enemies:
			if is_instance_valid(e):
				worst = maxf(worst, e.global_position.x)
	var behind := enemies.filter(func(e: Node3D) -> bool: return is_instance_valid(e) and e.global_position.x > 24.0)
	print("MUR x_max=%.2f derriere=%d/%d" % [worst, behind.size(), enemies.size()])
	var cam := Camera3D.new()
	arena.add_child(cam)
	cam.global_position = Vector3(13.0, 5.5, 7.0)
	cam.look_at(Vector3(24.0, 1.0, 0.5))
	cam.current = true
	for i in 6:
		await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := OUT + "fonderie-mur-mele-2026-12-04.jpg"
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(file), 0.88))
	quit()

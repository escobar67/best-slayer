extends SceneTree
## Capture du tableau de bord (Tab maintenu), preuve UI de la story hud-005 : 12 objets par rareté, stats, graine.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_dashboard.gd

const OUT := "res://production/qa/evidence/"
const GameData := preload("res://src/core/game_data.gd")


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(30)
	var player := get_first_node_in_group("player") as Node3D
	var seen := {}
	var picked: Array = []
	for it: Dictionary in GameData.get_domain("loot_items")["items"]:
		var rarity := str(it["rarity"])
		if int(seen.get(rarity, 0)) < 3 and picked.size() < 11:
			seen[rarity] = int(seen.get(rarity, 0)) + 1
			picked.append(it.duplicate(true))
	picked.append(picked[0].duplicate(true))
	player.set("picked_items", picked)
	Input.action_press("sheet")
	await _wait(6)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT dashboard ", img.save_png(ProjectSettings.globalize_path(OUT + "hud-dashboard-2026-11-11.png")))
	Input.action_release("sheet")
	quit()

extends SceneTree
## Sonde : quelle musique joue en partie (thème, mode, volumes, bus). Usage :
## xvfb-run -a <godot> --path . --rendering-driver opengl3 --audio-driver Dummy -s res://tools/qa/probe_musique.gd

func _initialize() -> void:
	_run.call_deferred()

func _dump(tag: String) -> void:
	var m := root.get_node("Music")
	var bus := AudioServer.get_bus_index("Musique")
	print("== ", tag, " theme=", m.call("current_theme"), " applied=", m.get("_applied_theme"),
		" layers=", m.get("_applied_layers"), " bus_db=", AudioServer.get_bus_volume_db(bus),
		" mute=", AudioServer.is_bus_mute(bus), " master_db=", AudioServer.get_bus_volume_db(0))
	for c in m.get_children():
		if c is AudioStreamPlayer:
			print("   player ", c.stream.resource_path if c.stream else "null", " playing=", c.playing,
				" vol=", c.volume_db, " bus=", c.bus)

func _run() -> void:
	change_scene_to_file("res://src/ui/main_menu.tscn")
	await create_timer(5.0).timeout
	_dump("menu")
	var LS := load("res://src/ui/loading_screen.gd")
	var MC := load("res://src/core/map_catalog.gd") if ResourceLoader.exists("res://src/core/map_catalog.gd") else null
	var scene_path := "res://src/levels/arena/arena.tscn"
	if MC != null:
		scene_path = MC.scene(load("res://src/core/game_data.gd").get_domain("arena_maps"), root.get_node("MatchSettings").get("map"))
	print("scene=", scene_path)
	LS.launch(self, scene_path, LS.solo_info())
	await create_timer(4.0).timeout
	_dump("chargement 4s")
	await create_timer(12.0).timeout
	_dump("arene 10s")
	var server := current_scene.get_node_or_null("MatchServer")
	print("phase=", server.get("phase") if server else "no server")
	server.call("end_match", 1, "test", "")
	await create_timer(6.0).timeout
	_dump("victoire 6s")
	quit()

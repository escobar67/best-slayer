extends SceneTree
## Diagnostic : part de chaque lumière de La Fonderie sur le héros (près d'un feu de forge, vu de trois quarts).
## Une image par lumière coupée. Lancement comme capture_eclairage_heros.gd ; sortie dans le dossier donné.

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
var _hero := "fantassin"
var _out := "/tmp/"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_hero = args[0] if args.size() > 0 else _hero
	_out = args[1] if args.size() > 1 else _out
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _crop(name: String, player: Node3D) -> void:
	await _frames(6)
	var img := root.get_viewport().get_texture().get_image()
	var cam := root.get_viewport().get_camera_3d()
	var c := cam.unproject_position(player.global_position + Vector3.UP * 0.95)
	var r := Rect2i(clampi(int(c.x) - 130, 0, img.get_width() - 260), clampi(int(c.y) - 150, 0, img.get_height() - 300), 260, 300)
	img.get_region(r).save_png(_out + name + ".png")
	print("SHOT ", name)


func _run() -> void:
	GameData.load_all()
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var ms := root.get_node("MatchSettings")
	ms.set("map", "fonderie")
	ms.set("hero", _hero)
	ms.set("mutators", "off")
	ms.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	await _frames(10)
	var waves := current_scene.get_node_or_null("WaveManager")
	if waves != null:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
	await _frames(390)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	var forges := current_scene.find_child("Forges", true, false)
	var fire: OmniLight3D = null
	for n in forges.find_children("*", "OmniLight3D", true, false):
		if fire == null or (n as Node3D).global_position.length() < fire.global_position.length():
			fire = n
	var to_c := -fire.global_position
	to_c.y = 0
	player.global_position = Vector3(fire.global_position.x, 0.1, fire.global_position.z) + to_c.normalized() * 3.0
	var cam := root.get_viewport().get_camera_3d()
	(player.get("body") as Node3D).rotation.y = cam.global_rotation.y + deg_to_rad(120.0)
	await _frames(40)
	print("FIRE ", fire.name, " e=", fire.light_energy, " r=", fire.omni_range, " pos=", fire.global_position, " hero=", player.global_position)
	await _crop("0-tout", player)
	var lights: Array = []
	for n in current_scene.find_children("*", "Light3D", true, false):
		var l := n as Light3D
		if l.visible and l.global_position.distance_to(player.global_position) < 14.0 or l is DirectionalLight3D:
			if l.visible:
				lights.append(l)
	for l: Light3D in lights:
		print("LIGHT ", l.get_path(), " ", l.get_class(), " e=", l.light_energy, " mask=", l.light_cull_mask, " d=", l.global_position.distance_to(player.global_position))
	var i := 1
	for l: Light3D in lights:
		l.visible = false
		await _crop("%d-sans-%s" % [i, l.name], player)
		l.visible = true
		i += 1
	var env := (current_scene.find_child("WorldEnvironment", true, false) as WorldEnvironment).environment
	var amb := env.ambient_light_energy
	env.ambient_light_energy = 0.0
	await _crop("%d-sans-ambiance" % i, player)
	env.ambient_light_energy = amb
	print("ENV ambient ", amb, " ssil ", env.ssil_enabled, " ssao ", env.ssao_enabled, " sdfgi ", env.sdfgi_enabled)
	for l: Light3D in lights:
		l.visible = false
	await _crop("seul-ambiance", player)
	quit()

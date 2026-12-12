extends SceneTree
## Diagnostic de l'apparition C2 (porte de forge) : le Contremaître traverse-t-il la porte fermée pendant ses coups,
## et à quelle distance de la caméra la porte frappe-t-elle (volume des sons) ? Sans écran (headless suffit).
## Mesure, dans le repère de la porte, l'avancée maximale (z, + = côté arène) des os du modèle avant l'arrachement,
## sa largeur (x) pendant la sortie, et la distance caméra → porte au premier coup.
##   <godot> --headless --path . -s res://tools/qa/diag_porte_boss.gd -- <carte>
## Sortie : lignes « DIAG … » (observations, pas de verdict).

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")

var _map := "fonderie"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	_run.call_deferred()


func _run() -> void:
	var ms := root.get_node("MatchSettings")
	ms.set("map", _map)
	ms.set("hero", "fantassin")
	ms.set("mutators", "off")
	ms.set("practice", true)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	var t := 0
	while (current_scene == null or current_scene.get_node_or_null("WaveManager") == null) and t < 3000:
		await process_frame
		t += 1
	for i in 30:
		await process_frame
	var waves := current_scene.get_node("WaveManager")
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	waves.call("practice_spawn_boss", "contremaitre")
	var boss: Node3D = waves.get("boss")
	var data: Dictionary = boss.get("boss")
	var a: Dictionary = data["arrival"]
	var hits: Array = a["hits"]
	var burst_t := float((hits[hits.size() - 1] as Array)[0])
	var walk: Array = a["walk"]
	var door: Node3D = null
	for d: Node in get_nodes_in_group(&"boss_door"):
		door = d as Node3D
	if door == null:
		print("DIAG pas de porte")
		quit()
		return
	var inv := Transform3D(door.global_basis.orthonormalized(), door.global_position).affine_inverse()   # mètres
	var dt := 1.0 / float(Engine.physics_ticks_per_second)
	var elapsed := 0.0
	var max_z := -INF
	var max_z_bone := ""
	var max_half_w := 0.0
	var top := 0.0
	var cam_d := -1.0
	while elapsed < float(walk[1]):
		await physics_frame
		elapsed += dt
		var skel := _skeleton(boss)
		if skel == null:
			continue
		if cam_d < 0.0 and elapsed >= float((hits[0] as Array)[0]):
			var cam := root.get_viewport().get_camera_3d()
			cam_d = cam.global_position.distance_to(door.call("focus_point"))
		for b in skel.get_bone_count():
			var p := inv * (skel.global_transform * skel.get_bone_global_pose(b).origin)
			if elapsed < burst_t and p.z > max_z:
				max_z = p.z
				max_z_bone = skel.get_bone_name(b)
			if elapsed >= float(walk[0]) and absf(p.z) < 1.0:
				max_half_w = maxf(max_half_w, absf(p.x))
			top = maxf(top, p.y)
	print("DIAG carte=%s porte_echelle=%s inside_m=%.2f" % [_map, str(door.scale), float(door.get("inside_m"))])
	print("DIAG avancee_max_os_avant_arrachement z=%.2f m (os %s ; >0 = devant la porte)" % [max_z, max_z_bone])
	print("DIAG demi_largeur_os_au_seuil=%.2f m ; sommet_os=%.2f m" % [max_half_w, top])
	print("DIAG distance_camera_porte_au_1er_coup=%.1f m" % cam_d)
	quit()


func _skeleton(boss: Node) -> Skeleton3D:
	for s: Node in boss.find_children("*", "Skeleton3D", true, false):
		return s as Skeleton3D
	return null

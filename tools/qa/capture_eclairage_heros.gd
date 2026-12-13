extends SceneTree
## Éclairage et ombres propres des héros (fil « Éclairer et ombrer les héros comme dans l'arène », 2026-12-10) :
## le héros au repos à La Fonderie, vu depuis la caméra de jeu, à deux places : au centre (soleil bas, pas de feu
## proche) et à 3 m d'un feu de forge (la lumière orange de l'arène doit le modeler). Pour chaque place, l'image entière
## et un gros plan du héros (×3, recadré autour de lui) pour juger le relief, les ombres sur lui-même et la lumière de
## son arme ou de ses gemmes. Lancer sur le code d'avant puis d'après pour une planche avant / après.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy \
##     -s res://tools/qa/capture_eclairage_heros.gd -- <héros> <suffixe>
## Sortie : production/qa/evidence/eclairage-heros-2026-12-10/<héros>-<place>-<plan>-<suffixe>.jpg

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://production/qa/evidence/eclairage-heros-2026-12-10/"
## Taille du gros plan (pixels de l'image source, agrandi ×3).
const CROP := Vector2i(260, 300)
var _hero := "fantassin"
var _suffix := "avant"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	if args.size() > 1:
		_suffix = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


## Deux vues par place : « dos » (le héros tourné comme la caméra, vue de jeu habituelle) et « trois-quarts » (tourné
## de 120° : on voit son flanc et sa face éclairés ou à l'ombre).
func _shots(place: String, player: Node3D) -> void:
	var body := player.get("body") as Node3D
	var cam := root.get_viewport().get_camera_3d()
	var yaw := cam.global_rotation.y if cam != null else 0.0
	for view: Array in [["dos", 0.0], ["trois-quarts", deg_to_rad(120.0)]]:
		if body != null:
			body.rotation.y = yaw + float(view[1])
		await _frames(12)
		_shot("%s-%s" % [place, view[0]], player)


func _shot(place: String, player: Node3D) -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var img := root.get_viewport().get_texture().get_image()
	var base := "%s%s-%s-" % [OUT, _hero, place]
	print("SHOT ", base, " ", img.save_jpg(ProjectSettings.globalize_path(base + "jeu-%s.jpg" % _suffix), 0.92))
	var cam := root.get_viewport().get_camera_3d()
	if cam == null:
		return
	var centre := cam.unproject_position(player.global_position + Vector3.UP * 0.95)
	var vp := img.get_size()
	var x := clampi(int(centre.x) - CROP.x / 2, 0, vp.x - CROP.x)
	var y := clampi(int(centre.y) - CROP.y / 2, 0, vp.y - CROP.y)
	var crop := img.get_region(Rect2i(x, y, CROP.x, CROP.y))
	crop.resize(CROP.x * 3, CROP.y * 3, Image.INTERPOLATE_LANCZOS)
	print("SHOT ", base, " ", crop.save_jpg(ProjectSettings.globalize_path(base + "gros-plan-%s.jpg" % _suffix), 0.92))


func _run() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		# Couleurs de base de l'art bible (le settings.cfg de la VM peut garder un mode daltonien) ; rien n'est enregistré
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var ms := root.get_node("MatchSettings")
	ms.set("map", "fonderie")
	ms.set("hero", _hero)
	ms.set("mutators", "off")
	ms.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	await _frames(10)
	# Pas de vague : le héros seul, jamais tué pendant la pose (Demain-9 mourait avant ses vues le 2026-12-10)
	var waves := current_scene.get_node_or_null("WaveManager")
	if waves != null:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
	# Laisse passer l'entrée du héros (éclats rouges)
	await _frames(390)
	for e in get_nodes_in_group("enemy"):
		e.queue_free()
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	# Centre de l'arène : soleil bas et ciel couvert seulement
	player.global_position = Vector3(2.0, 0.1, -8.0)
	await _frames(40)
	await _shots("centre", player)
	# À 3 m d'un feu de forge (le plus proche du centre, côté caméra libre)
	var fire := _nearest_fire(player.global_position)
	if fire != null:
		var to_centre := -fire.global_position
		to_centre.y = 0.0
		player.global_position = Vector3(fire.global_position.x, 0.1, fire.global_position.z) \
			+ to_centre.normalized() * 3.0
		await _frames(40)
		await _shots("forge", player)
	quit()


## Lumière de feu de forge la plus proche de `from` (OmniLight3D sous le nœud « Forges »), ou null.
func _nearest_fire(from: Vector3) -> OmniLight3D:
	var forges := current_scene.find_child("Forges", true, false)
	if forges == null:
		return null
	var best: OmniLight3D = null
	for n in forges.find_children("*", "OmniLight3D", true, false):
		var l := n as OmniLight3D
		if best == null or l.global_position.distance_to(from) < best.global_position.distance_to(from):
			best = l
	return best

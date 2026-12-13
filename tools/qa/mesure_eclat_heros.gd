extends SceneTree
## Éclat du héros face à son arène (retour de Juan David, 2026-12-11 : « les personnages apparaissent lumineux, on dirait
## qu'ils produisent de la lumière »). Caméra de jeu, La Fonderie, héros au centre et près d'un feu, de trois quarts.
## Les pixels du héros sont trouvés en le cachant (différence d'images) ; on mesure leur luminance moyenne :
##   arene   : lumières de l'arène seules (lumière principale, liseré d'accent et lueurs du héros coupés)
##   actuel  : réglages des données
##   essai   : énergies données en arguments (lumière principale, multiplicateur du liseré d'accent)
## Rapport « actuel / arene » : 1 = le héros n'est pas plus clair que ce que l'arène lui donne.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 --fixed-fps 30 --audio-driver Dummy \
##     -s res://tools/qa/mesure_eclat_heros.gd -- <héros> [énergie principale] [facteur accent] [dossier d'images]

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
var _hero := "fantassin"
var _key := -1.0
var _accent := -1.0
var _dir := ""


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	_hero = a[0] if a.size() > 0 else _hero
	_key = float(a[1]) if a.size() > 1 else -1.0
	_accent = float(a[2]) if a.size() > 2 else -1.0
	_dir = a[3] if a.size() > 3 else ""
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _grab() -> Image:
	await _frames(8)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	return img


## Luminance moyenne (0-255) des pixels de `img` marqués dans `mask`.
static func mean_luma(img: Image, mask: PackedByteArray) -> float:
	var data := img.get_data()
	var sum := 0.0
	var n := 0
	for i in mask.size():
		if mask[i] == 0:
			continue
		sum += 0.2126 * data[i * 3] + 0.7152 * data[i * 3 + 1] + 0.0722 * data[i * 3 + 2]
		n += 1
	return sum / maxf(n, 1)


func _set_hero_lights(player: Node3D, key: float, accent: float, glow: bool) -> void:
	var k := player.get_node_or_null("HeroKeyLight")
	if k != null:
		var l := k.get("light") as SpotLight3D
		l.light_energy = key
		k.set_meta("energie", key)
	var a := player.get_node_or_null("HeroAccent")
	if a != null:
		(a.get("light") as OmniLight3D).light_energy = accent
	for n in player.find_children("LueurPiece", "OmniLight3D", true, false):
		(n as OmniLight3D).visible = glow


func _measure(place: String, player: Node3D, key0: float, acc0: float) -> void:
	var model := player.get_node("Body/Model") as Node3D
	var shown := await _grab()
	model.visible = false
	var hidden := await _grab()
	model.visible = true
	var a := shown.get_data()
	var b := hidden.get_data()
	var mask := PackedByteArray()
	mask.resize(a.size() / 3)
	var count := 0
	for i in mask.size():
		var d := absi(a[i * 3] - b[i * 3]) + absi(a[i * 3 + 1] - b[i * 3 + 1]) + absi(a[i * 3 + 2] - b[i * 3 + 2])
		mask[i] = 1 if d > 24 else 0
		count += mask[i]
	var bg := mean_luma(hidden, mask)
	var configs := [["arene", 0.0, 0.0, false], ["actuel", key0, acc0, true]]
	if _key >= 0.0:
		configs.append(["essai", _key, acc0 * _accent, true])
	for c: Array in configs:
		_set_hero_lights(player, float(c[1]), float(c[2]), bool(c[3]))
		var img := await _grab()
		print("MESURE %s %s %s luma=%.1f fond=%.1f pixels=%d" % [_hero, place, c[0], mean_luma(img, mask), bg, count])
		if not _dir.is_empty():
			var cam := root.get_viewport().get_camera_3d()
			var p := cam.unproject_position(player.global_position + Vector3.UP * 0.95)
			var r := Rect2i(clampi(int(p.x) - 130, 0, img.get_width() - 260), clampi(int(p.y) - 150, 0, img.get_height() - 300), 260, 300)
			img.get_region(r).save_png("%s%s-%s-%s.png" % [_dir, _hero, place, c[0]])
	_set_hero_lights(player, key0, acc0, true)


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
	for e in get_nodes_in_group("enemy"):
		e.queue_free()
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	var k := player.get_node_or_null("HeroKeyLight")
	var key0 := (k.get("light") as SpotLight3D).light_energy if k != null else 0.0
	var acc := player.get_node_or_null("HeroAccent")
	var acc0 := (acc.get("light") as OmniLight3D).light_energy if acc != null else 0.0
	var cam := root.get_viewport().get_camera_3d()
	var body := player.get("body") as Node3D
	player.global_position = Vector3(2.0, 0.1, -8.0)
	body.rotation.y = cam.global_rotation.y + deg_to_rad(120.0)
	await _frames(30)
	await _measure("centre", player, key0, acc0)
	var forges := current_scene.find_child("Forges", true, false)
	var fire: OmniLight3D = null
	for n in forges.find_children("*", "OmniLight3D", true, false):
		if fire == null or (n as Node3D).global_position.distance_to(player.global_position) < fire.global_position.distance_to(player.global_position):
			fire = n
	if fire != null:
		var to_c := -fire.global_position
		to_c.y = 0.0
		player.global_position = Vector3(fire.global_position.x, 0.1, fire.global_position.z) + to_c.normalized() * 3.0
		body.rotation.y = cam.global_rotation.y + deg_to_rad(120.0)
		await _frames(30)
		await _measure("forge", player, key0, acc0)
	quit()

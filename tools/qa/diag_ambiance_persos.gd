extends SceneTree
## Ambiance sur les personnages (variantes d'éclairage, retour de Juan David du 2026-12-12 : pas d'ombre sur eux,
## pas d'influence de l'ambiance) — dérivé de diag_eclat_ennemis.gd. Éclat des ennemis et des boss face à leur arène (retour de Juan David, 2026-12-11 : « ennemis et boss très
## lumineux, l'environnement n'affecte pas leur lumière »). Caméra de jeu, La Fonderie ; un ennemi et un boss posés
## devant le héros, figés. Les pixels de chaque sujet sont trouvés en le cachant (différence d'images), puis on mesure
## leur luminance moyenne et son écart-type (relief) en coupant une source à la fois.
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 --fixed-fps 30 --audio-driver Dummy \
##     -s res://tools/qa/diag_ambiance_persos.gd -- <ennemi> <boss> [dossier d'images]

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const ENEMIES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
const BOSSES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"astrarique": "res://src/gameplay/bosses/astrarique.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
}
var _enemy := "faucheur"
var _boss := "contremaitre"
var _dir := ""
var _sky_energy := 1.0
var _hidden_bg: Image
var _bgs := {}


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	_enemy = a[0] if a.size() > 0 else _enemy
	_boss = a[1] if a.size() > 1 else _boss
	_dir = a[2] if a.size() > 2 else ""
	_sky_energy = float(a[3]) if a.size() > 3 else 1.0
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _grab() -> Image:
	await _frames(6)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	return img


## Luminance moyenne et écart-type (0-255) des pixels de `img` marqués dans `mask`.
static func luma_stats(img: Image, mask: PackedByteArray) -> Vector2:
	var data := img.get_data()
	var sum := 0.0
	var sq := 0.0
	var n := 0
	for i in mask.size():
		if mask[i] == 0:
			continue
		var l := 0.2126 * data[i * 3] + 0.7152 * data[i * 3 + 1] + 0.0722 * data[i * 3 + 2]
		sum += l
		sq += l * l
		n += 1
	var m := sum / maxf(n, 1)
	return Vector2(m, sqrt(maxf(sq / maxf(n, 1) - m * m, 0.0)))


## Part (%) des pixels marqués plus clairs que `seuil` (reflets brûlés, « le sujet brille »).
static func bright_share(img: Image, mask: PackedByteArray, seuil: float) -> float:
	var data := img.get_data()
	var n := 0
	var hi := 0
	for i in mask.size():
		if mask[i] == 0:
			continue
		n += 1
		if 0.2126 * data[i * 3] + 0.7152 * data[i * 3 + 1] + 0.0722 * data[i * 3 + 2] > seuil:
			hi += 1
	return 100.0 * hi / maxf(n, 1)


func _mask(subject: Node3D) -> PackedByteArray:
	var shown := await _grab()
	subject.visible = false
	var hidden := await _grab()
	_hidden_bg = hidden
	subject.visible = true
	var a := shown.get_data()
	var b := hidden.get_data()
	var mask := PackedByteArray()
	mask.resize(a.size() / 3)
	for i in mask.size():
		var d := absi(a[i * 3] - b[i * 3]) + absi(a[i * 3 + 1] - b[i * 3 + 1]) + absi(a[i * 3 + 2] - b[i * 3 + 2])
		mask[i] = 1 if d > 24 else 0
	return mask


func _materials(subject: Node) -> Array[BaseMaterial3D]:
	var out: Array[BaseMaterial3D] = []
	for mi in subject.find_children("*", "MeshInstance3D", true, false):
		var m3 := mi as MeshInstance3D
		if m3.mesh == null:
			continue
		var ov := m3.material_override as BaseMaterial3D
		if ov != null and not out.has(ov):
			out.append(ov)
		for s in m3.mesh.get_surface_count():
			var m := m3.get_active_material(s) as BaseMaterial3D
			if m != null and not out.has(m):
				out.append(m)
	return out


func _report(label: String, subjects: Dictionary, masks: Dictionary) -> void:
	var img := await _grab()
	for id: String in subjects:
		var s := luma_stats(img, masks[id])
		var bg := luma_stats(_bgs[id], masks[id])
		print("MESURE %s %s luma=%.1f relief=%.1f fond=%.1f clairs=%.1f%% fond_clairs=%.1f%%" % [id, label, s.x, s.y, bg.x,
				bright_share(img, masks[id], 160.0), bright_share(_bgs[id], masks[id], 160.0)])
	if not _dir.is_empty():
		img.save_png("%s%s.png" % [_dir, label])


func _run() -> void:
	GameData.load_all()
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var ms := root.get_node("MatchSettings")
	ms.set("map", "fonderie")
	ms.set("hero", "fantassin")
	ms.set("mutators", "off")
	ms.set("mode", "tranche")
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), "fonderie"))
	await _frames(10)
	var arena := current_scene
	var waves := arena.get_node_or_null("WaveManager")
	if waves != null:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
	await _frames(390)
	for e in get_nodes_in_group("enemy"):
		e.queue_free()
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	player.global_position = Vector3(2.0, 0.1, -8.0)
	await _frames(30)
	var cam := root.get_viewport().get_camera_3d()
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := fwd.cross(Vector3.UP)
	var enemy := (load(ENEMIES[_enemy]) as PackedScene).instantiate() as Node3D
	arena.add_child(enemy)
	enemy.global_position = player.global_position + fwd * 4.0 - side * 3.0
	var boss := (load(BOSSES[_boss]) as PackedScene).instantiate() as Node3D
	arena.add_child(boss)
	boss.global_position = player.global_position + fwd * 13.0 + side * 3.0
	await create_timer(6.0).timeout
	for n: Node3D in [enemy, boss]:
		n.process_mode = Node.PROCESS_MODE_DISABLED
		var to := player.global_position - n.global_position
		var body := n.get_node_or_null("Body") as Node3D
		if body != null:
			body.rotation.y = atan2(-to.x, -to.z) + 0.45
	await _frames(10)
	var subjects := {_enemy: enemy, _boss: boss, "heros": player.get_node("Body/Model")}
	var masks := {}
	for id: String in subjects:
		masks[id] = await _mask(subjects[id])
		_bgs[id] = _hidden_bg
	var env := (arena.find_child("WorldEnvironment", true, false) as WorldEnvironment).environment
	var all_mats: Array[BaseMaterial3D] = _materials(enemy) + _materials(boss) + _materials(player.get_node("Body/Model"))
	var hero_light := arena.find_child("LumiereHeros", true, false) as OmniLight3D
	var fill := arena.find_child("Appoint", true, false) as DirectionalLight3D
	var rimd := arena.find_child("ContreJour", true, false) as DirectionalLight3D
	print("ENV amb_src=%d amb=%s e=%.2f sky_contrib=%.2f ssao=%s ssil=%s sdfgi=%s" % [env.ambient_light_source,
		env.ambient_light_color.to_html(false), env.ambient_light_energy, env.ambient_light_sky_contribution,
		env.ssao_enabled, env.ssil_enabled, env.sdfgi_enabled])
	await _report("A-actuel", subjects, masks)
	var locales: Array[Light3D] = []
	for l in arena.find_children("*", "Light3D", true, false):
		if l is DirectionalLight3D or player.is_ancestor_of(l) or l == hero_light or not (l as Light3D).visible:
			continue
		if (l as Light3D).light_energy >= 1.5:
			locales.append(l)
	print("LOCALES ", locales.size())
	for l in locales:
		l.shadow_enabled = true
		l.shadow_blur = 1.5
		l.shadow_bias = 0.05
		l.shadow_normal_bias = 1.0
	await _frames(10)
	await _report("G1-ombres-locales", subjects, masks)
	var cams := [hero_light.light_energy, fill.light_energy, rimd.light_energy]
	hero_light.light_energy = 0.0
	fill.light_energy = 0.0
	rimd.light_energy = 0.0
	await _report("G2-sans-lumieres-camera", subjects, masks)
	env.sdfgi_enabled = true
	env.sdfgi_energy = 1.0
	await create_timer(4.0).timeout
	await _report("G3-sdfgi", subjects, masks)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.ambient_light_sky_contribution = 1.0
	env.ambient_light_energy = _sky_energy
	await _frames(20)
	await _report("G4-ciel", subjects, masks)
	print("FIN")
	quit()

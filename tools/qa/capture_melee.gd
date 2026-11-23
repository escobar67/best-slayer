extends SceneTree
## Captures « voir son héros dans la mêlée » (chantier lisibilité du 2026-11-23) depuis la caméra de jeu : le héros est
## encerclé par 9 ennemis avec leur IA (dont 3 entre la caméra et lui), il enchaîne des coups puis avance en frappant.
## Mesures imprimées à chaque capture (ligne « MELEE ») : chiffres de dégâts qui se chevauchent à l'écran, chiffres et
## barres de vie posés sur le héros, plus petite distance entre deux ennemis, longueur du bras de caméra, et une ligne
## « PERF » (appels de dessin, temps CPU de l'image).
## Linux (Forward+ logiciel, Vulkan lavapipe) :
##   xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_melee.gd -- <suffixe> <héros> [lisibilite 0|1]
## `lisibilite 0` coupe les aides de ce chantier (feedback.json > hero_readability.enabled) pour l'image « avant ».

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-23"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, angle autour du héros (degrés, 0 = devant, 180 = côté caméra), distance (m)]
const RING := [["faucheur", 0.0, 4.5], ["faucheur", 40.0, 4.0], ["faucheur", -40.0, 4.0], ["tank", 80.0, 5.0],
	["petard", -85.0, 4.5], ["faucheur", 150.0, 3.2], ["faucheur", -150.0, 3.2], ["petard", 180.0, 2.6],
	["tireur", 20.0, 9.0]]

var _suffix := "apres"
var _hero := "fantassin"
var _aids := -1
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2:
		_aids = int(args[2])
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _press(buttons: int, move := Vector2.ZERO) -> void:
	_player.call("submit_frame", InputFrame.make(0, move, float(_player.get("pivot").rotation.y), buttons))


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["render_look"] = 1
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	var feedback := root.get_node("Feedback")
	if _aids >= 0:
		# Les données chargées sont en lecture seule : copie modifiée, rendue à l'autoload pour cette capture seulement
		var cfg := (feedback.get("cfg") as Dictionary).duplicate(true)
		(cfg["hero_readability"] as Dictionary)["enabled"] = _aids == 1
		feedback.set("cfg", cfg)
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var look := arena.get_node_or_null("ArenaLook")
	if look != null and look.has_method("apply_look"):
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)   # invulnérable : la capture ne finit pas sur une mort
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	for entry: Array in RING:
		var dir := fwd.rotated(Vector3.UP, deg_to_rad(float(entry[1])))
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 40.0)
		arena.add_child(e)
		e.global_position = _player.global_position + dir * float(entry[2])
	await _frames(60)   # 2 s : l'IA resserre le cercle
	await _shot("1-encercle")
	for k in 3:
		_press(InputFrame.ATTACK)
		await _frames(5)
	await _shot("2-coups")
	_press(InputFrame.SKILL)
	await _frames(8)
	for k in 3:
		_press(InputFrame.ATTACK)
		await _frames(4)
	await _shot("3-coups-suite")
	for k in 8:
		_press(InputFrame.ATTACK if k % 2 == 0 else 0, Vector2(0.4, -1.0))
		await _frames(2)
	await _shot("4-mouvement")
	# Coût d'une image en mêlée (temps réel moyen sur 45 images, héros qui frappe) : comparer « lisibilite 0 » et « 1 »
	# sur la même machine ; en rendu logiciel, seule la différence relative a un sens.
	var t0 := Time.get_ticks_usec()
	for k in 45:
		if k % 6 == 0:
			_press(InputFrame.ATTACK)
		await process_frame
	print("FRAME_MS melee=%.1f (moyenne de 45 images, aides=%d)" % [float(Time.get_ticks_usec() - t0) / 45000.0, _aids])
	quit()


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "melee-%s-%s-%s-%s.jpg" % [_hero, name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))
	_measure(name)
	print("PERF %s draw=%d objets=%d prims=%d cpu_ms=%.2f" % [name,
		Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME),
		Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0])


## Rectangle à l'écran d'un Label3D (approximation : largeur 0,6 × taille de police par caractère).
static func _label_rect(cam: Camera3D, l: Label3D) -> Rect2:
	var c := cam.unproject_position(l.global_position)
	var d := maxf(cam.global_position.distance_to(l.global_position), 0.1)
	var px_per_m := float(cam.get_viewport().get_visible_rect().size.y) / (2.0 * tan(deg_to_rad(cam.fov) * 0.5) * d)
	var h := float(l.font_size) * l.pixel_size * l.scale.y * px_per_m
	var w := h * 0.6 * float(l.text.length())
	return Rect2(c - Vector2(w, h) * 0.5, Vector2(w, h))


## Rectangle à l'écran du héros (pieds → haut de la tête, largeur ≈ 0,9 m).
static func _hero_rect(cam: Camera3D, hero: Node3D) -> Rect2:
	var feet := cam.unproject_position(hero.global_position)
	var head := cam.unproject_position(hero.global_position + Vector3.UP * 1.9)
	var d := maxf(cam.global_position.distance_to(hero.global_position + Vector3.UP), 0.1)
	var px_per_m := float(cam.get_viewport().get_visible_rect().size.y) / (2.0 * tan(deg_to_rad(cam.fov) * 0.5) * d)
	var w := 0.9 * px_per_m
	return Rect2(Vector2(feet.x - w * 0.5, head.y), Vector2(w, feet.y - head.y))


func _measure(name: String) -> void:
	var cam := root.get_viewport().get_camera_3d()
	var hero_r := _hero_rect(cam, _player)
	var rects: Array[Rect2] = []
	for n in current_scene.find_children("*", "Label3D", true, false):
		var l := n as Label3D
		if l.visible and l.modulate.a > 0.2 and l.text.length() > 0 and l.text.length() <= 5 and l.text.strip_edges().is_valid_int() \
				or (l.visible and l.modulate.a > 0.2 and l.text.ends_with("!") and l.text.trim_suffix("!").is_valid_int()):
			rects.append(_label_rect(cam, l))
	var overlaps := 0
	for i in rects.size():
		for j in range(i + 1, rects.size()):
			if rects[i].intersects(rects[j]):
				overlaps += 1
	var on_hero := 0
	for r in rects:
		if r.intersects(hero_r):
			on_hero += 1
	var bars_on_hero := 0
	var bars_visible := 0
	var positions := PackedVector3Array()
	for e in get_nodes_in_group("enemy"):
		var en := e as Node3D
		positions.append(en.global_position)
		var bar := en.get_node_or_null("HealthBar3D") as GeometryInstance3D
		if bar == null or not bar.visible:
			continue
		bars_visible += 1
		var fade := 1.0
		if bar.has_meta(&"fade"):
			fade = float(bar.get_meta(&"fade"))
		var c := cam.unproject_position(bar.global_position)
		var d := maxf(cam.global_position.distance_to(bar.global_position), 0.1)
		var px_per_m := float(cam.get_viewport().get_visible_rect().size.y) / (2.0 * tan(deg_to_rad(cam.fov) * 0.5) * d)
		var size := Vector2(1.2, 0.16) * bar.scale.x * px_per_m
		if Rect2(c - size * 0.5, size).intersects(hero_r) and fade > 0.5:
			bars_on_hero += 1
	var min_pair := INF
	for i in positions.size():
		for j in range(i + 1, positions.size()):
			min_pair = minf(min_pair, Vector2(positions[i].x - positions[j].x, positions[i].z - positions[j].z).length())
	var arm := _player.get("spring_arm") as SpringArm3D
	print("MELEE %s chiffres=%d chevauchements=%d chiffres_sur_heros=%d barres=%d barres_opaques_sur_heros=%d ennemis_min_m=%.2f bras_m=%.2f tangage_deg=%.1f" % [
		name, rects.size(), overlaps, on_hero, bars_visible, bars_on_hero, min_pair, arm.spring_length,
		rad_to_deg(arm.rotation.x)])

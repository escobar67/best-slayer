extends SceneTree
## Héros visible dans la mêlée (audit AAA 2026-12-09, constat 3) : rejoue le combat de l'audit
## (`production/audits/2026-12-09-aaa/scripts/cap_combat.gd.txt` : 9 ennemis en IA active, combo, finisher,
## compétence, dash, mêlée) depuis la caméra de jeu, garde les 9 images et mesure à chaque image où en est le héros.
## Mesure (observation, pas de verdict) : 21 points sur la capsule du héros (3 colonnes × 7 hauteurs, 1,9 m × 0,9 m)
## projetés à l'écran ; « cadre » = part des points dans l'image ; « dégagé » = part des points dans l'image qu'aucun
## ennemi ne cache (segment caméra → point contre la boîte des maillages de chaque ennemi, approximation large) ;
## « fondu » = part des points cachés seulement par des ennemis effacés à 30 % ou plus (`HeroOcclusion`).
## Le seuil de l'audit : au moins 70 % du héros dans l'écran sans rien devant (dégagé + fondu).
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   --audio-driver Dummy -s res://tools/qa/capture_melee_heros.gd -- <suffixe> [héros]
## Sortie : production/qa/evidence/heros-visible-melee-2026-12-09/combat-<héros>-<suffixe>-<n>.jpg et
## mesure-<héros>-<suffixe>.md

const OUT := "res://production/qa/evidence/heros-visible-melee-2026-12-09/"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## Le groupe de l'audit : [type, devant (m), côté (m)]
const GROUP := [["faucheur", 4.0, -1.5], ["faucheur", 4.5, 1.2], ["faucheur", 6.0, 0.0], ["faucheur", 7.0, -2.5],
	["tireur", 9.0, -4.0], ["tireur", 10.0, 4.0], ["tank", 7.5, 3.0], ["petard", 5.5, -3.0], ["petard", 6.5, 3.5]]
const HERO_SIZE := Vector2(0.9, 1.9)
const FADED := 0.3

var _suffix := "apres"
var _hero := "fantassin"
var _player: Node3D
var _rows: PackedStringArray = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _wait_s(seconds: float) -> void:
	var timer := create_timer(seconds)
	while timer.time_left > 0.0:
		_dismiss_levelup()
		await process_frame


func _dismiss_levelup() -> void:
	var ui := current_scene.get_node_or_null("LevelUpUI") if current_scene != null else null
	if ui != null and bool(ui.get("_open")):
		ui.set("_opened_ms", -100000)
		ui.call("_pick", 0)
	if paused:
		paused = false


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var file := "combat-%s-%s-%s.jpg" % [_hero, _suffix, name]
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85)
	var m := _measure()
	var row := "| %s | %.0f %% | %.0f %% | %.0f %% | %.0f %% |" % [name, m.x * 100.0, m.y * 100.0, m.z * 100.0,
		(m.y + m.z) * 100.0]
	_rows.append(row)
	print("MELEE ", file, " ", row)


## Part des points du héros (cadre, dégagé, caché seulement par des ennemis en fondu).
func _measure() -> Vector3:
	var cam := root.get_viewport().get_camera_3d()
	if cam == null or _player == null:
		return Vector3.ZERO
	var screen := root.get_viewport().get_visible_rect()
	var right := cam.global_basis.x
	right.y = 0.0
	right = right.normalized()
	var occl: Variant = null
	var hr := _player.get_node_or_null("HeroReadability")
	if hr != null:
		occl = hr.get("occlusion")
	var boxes: Array = []
	for e in get_nodes_in_group("enemy"):
		var en := e as Node3D
		if en == null or not en.is_visible_in_tree() or en.get("is_dead") == true:
			continue
		var box := _enemy_box(en)
		if box.has_volume():
			var fade := float(occl.call("enemy_transparency", en)) if occl != null else 0.0
			boxes.append([box, fade, _depth(cam, en.global_position + Vector3.UP)])
			if OS.has_environment("BS_MELEE_DEBUG"):
				print("  ", en.name, " box ", box, " fade ", fade)
	var total := 0
	var framed := 0
	var clear := 0
	var faded := 0
	for ix in 3:
		for iy in 7:
			var p := _player.global_position + right * (float(ix) - 1.0) * HERO_SIZE.x * 0.5 \
				+ Vector3.UP * (0.1 + float(iy) / 6.0 * (HERO_SIZE.y - 0.2))
			total += 1
			if cam.is_position_behind(p) or not screen.has_point(cam.unproject_position(p)):
				continue
			framed += 1
			var hidden_opaque := false
			var hidden_faded := false
			var pd := _depth(cam, p)
			for pair: Array in boxes:
				if _hides(pair[0] as AABB, float(pair[2]), cam.global_position, p, pd):
					if float(pair[1]) >= FADED:
						hidden_faded = true
					else:
						hidden_opaque = true
						break
			if hidden_opaque:
				continue
			if hidden_faded:
				faded += 1
			else:
				clear += 1
	if total == 0:
		return Vector3.ZERO
	return Vector3(float(framed), float(clear), float(faded)) / float(total)


## Profondeur d'un point vue de la caméra (m).
func _depth(cam: Camera3D, at: Vector3) -> float:
	return -(cam.global_transform.affine_inverse() * at).z


## Vrai si un ennemi cache `p` : son corps est pris comme un cylindre vertical (rayon = 35 % du plus petit côté au sol
## de la boîte de ses maillages, que lames et bras élargissent) ; le segment caméra → point le traverse à plus de 0,3 m
## du point (un héros au contact d'un voisin n'est pas caché par lui), et le centre de l'ennemi n'est pas derrière le
## point.
func _hides(box: AABB, center_depth: float, from: Vector3, p: Vector3, point_depth: float) -> bool:
	if center_depth > point_depth + 0.3:
		return false
	var c := box.get_center()
	var r := minf(box.size.x, box.size.z) * 0.35
	var length := from.distance_to(p)
	var steps := 60
	for i in steps:
		var q := from.lerp(p, float(i) / float(steps))
		if q.distance_to(p) < 0.3:
			break
		if q.y >= box.position.y and q.y <= box.end.y and Vector2(q.x - c.x, q.z - c.z).length() < r:
			return true
	return length < 0.0


## Boîte monde des maillages du corps d'un ennemi (sans barre de vie ni marque au sol).
func _enemy_box(en: Node3D) -> AABB:
	var body := en.get_node_or_null(^"Body") as Node3D
	var box := AABB()
	var first := true
	for n in (body if body != null else en).find_children("*", "MeshInstance3D", true, false):
		var mi := n as MeshInstance3D
		if not mi.is_visible_in_tree() or mi.name.begins_with("HealthBar"):
			continue
		var b: AABB = mi.global_transform * mi.get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box if not first else AABB()


func _spawn(arena: Node, type: String, pos: Vector3) -> Node3D:
	var e := (load(SCENES[type]) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 3.0)
	arena.add_child(e)
	e.global_position = pos
	return e


func _press(buttons: int, move := Vector2.ZERO) -> void:
	_player.call("submit_frame", InputFrame.make(0, move, float(_player.get("pivot").rotation.y), buttons))


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	root.get_node("MatchSettings").set("seed", 20261209)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	_player = get_first_node_in_group("player") as Node3D
	# Écran de chargement : attendu (sinon il couvre la première image)
	var loading := root.get_node_or_null("LoadingScreen")
	for i in 600:
		if loading == null or not (loading as CanvasItem).visible:
			break
		await process_frame
	await _shot("0-arrivee")
	var waves: Node = arena.get_node("WaveManager")
	waves.set_physics_process(false)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		_spawn(arena, str(entry[0]), _player.global_position + fwd * float(entry[1]) + right * float(entry[2]))
	_player.set("hub_mode", true)   # invulnérable : on mesure la lisibilité, pas la survie
	await _wait_s(1.0)
	await _shot("1-approche")
	await _wait_s(0.6)
	await _shot("2-telegraphes")
	for k in 3:
		_press(InputFrame.ATTACK)
		await _wait_s(0.12)
	await _shot("3-combo")
	await _wait_s(0.2)
	await _shot("4-finisher")
	_press(InputFrame.SKILL)
	await _wait_s(0.2)
	await _shot("5-competence")
	_press(InputFrame.DASH, Vector2(1, 0))
	await _wait_s(0.12)
	await _shot("6-dash")
	for k in 6:
		_press(InputFrame.ATTACK)
		await _wait_s(0.15)
	await _shot("7-melee")
	await _wait_s(1.5)
	await _shot("8-apres")
	var lines: PackedStringArray = ["# Héros visible dans la mêlée — %s, %s" % [_hero, _suffix], "",
		"- Date : %s ; rendu %s ; `tools/qa/capture_melee_heros.gd` (combat de l'audit AAA du 2026-12-09)" % [
			Time.get_date_string_from_system(), RenderingServer.get_current_rendering_method()],
		"- Seuil de l'audit (constat 3) : au moins 70 % du héros dans l'écran sans rien devant (colonne « lisible »)", "",
		"| Image | Cadre | Dégagé | Derrière un ennemi en fondu | Lisible |", "|---|---|---|---|---|"]
	lines.append_array(_rows)
	var f := FileAccess.open(ProjectSettings.globalize_path(OUT + "mesure-%s-%s.md" % [_hero, _suffix]), FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	quit()

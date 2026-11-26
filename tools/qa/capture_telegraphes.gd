extends SceneTree
## Captures « télégraphes lisibles » (2026-11-26) depuis la caméra de jeu : le héros (invulnérable, immobile) est
## entouré de 8 ennemis des 4 types avec leur IA ; on prend une image pendant l'approche, puis l'image où le plus
## d'ennemis préparent une attaque en même temps (jusqu'à 6 s d'attente).
## Mesures imprimées (lignes « TELE ») : pour chaque ennemi, type, phase, avancement de la préparation et rectangle à
## l'écran (pixels) ; `tools/qa/mesure_telegraphes.py` en tire le contraste du télégraphe (luminance et teinte).
## Linux (Forward+ logiciel, Vulkan lavapipe) :
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 30 --audio-driver Dummy -s res://tools/qa/capture_telegraphes.gd -- <suffixe> [héros]

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-26"
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, angle autour du héros (degrés, 0 = devant la caméra), distance (m)]
const RING := [["faucheur", 0.0, 6.0], ["faucheur", 35.0, 5.5], ["faucheur", -35.0, 5.5], ["tank", 65.0, 5.0],
	["petard", -65.0, 5.5], ["tireur", 15.0, 10.0], ["tireur", -20.0, 11.0], ["petard", 100.0, 4.5]]
const PHASE_NAMES := ["SPAWN", "MOVE", "WINDUP", "ACTIVE", "RECOVER", "STUNNED", "DEAD"]
const WINDUP := 2

var _suffix := "avant"
var _hero := "fantassin"
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["render_look"] = 1
	(settings.get("video") as Dictionary)["fx_quality"] = 2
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
	await _frames(15)
	await _shot("1-approche")
	# Image où le plus d'ennemis sont en préparation (à avancement comparable), sur 6 s au plus
	var best := -1
	for k in 180:
		await process_frame
		var n := _windups()
		if n > best and n >= 3:
			best = n
			await _shot("2-preparations")
			if n >= 5:
				break
	print("TELE_MAX preparations_simultanees=%d" % best)
	# Une image par type à mi-préparation (le Tank et le Tireur attaquent plus tard que les autres), 10 s au plus
	var seen := {}
	for k in 300:
		await process_frame
		for e in get_nodes_in_group("enemy"):
			var id := str(e.get("enemy_id"))
			if seen.has(id) or int(e.get("ai_phase")) != WINDUP:
				continue
			var v: Variant = e.get("_windup") if e.get("_windup") != null else (e.get("windup_time") if e.get("windup_time") != null else e.get("_fuse"))
			if v != null and float(e.get("phase_time")) >= 0.5 * float(v):
				seen[id] = true
				await _shot("3-" + id)
		if seen.size() >= 4:
			break
	quit()


func _windups() -> int:
	var n := 0
	for e in get_nodes_in_group("enemy"):
		if int(e.get("ai_phase")) == WINDUP:
			n += 1
	return n


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "telegraphes-%s-%s-%s.jpg" % [name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))
	var cam := root.get_viewport().get_camera_3d()
	var h := float(cam.get_viewport().get_visible_rect().size.y)
	for e in get_nodes_in_group("enemy"):
		var en := e as Node3D
		var feet := cam.unproject_position(en.global_position)
		var head := cam.unproject_position(en.global_position + Vector3.UP * 1.8 * float(en.get("_visual_scale")))
		var d := maxf(cam.global_position.distance_to(en.global_position + Vector3.UP), 0.1)
		var px_per_m := h / (2.0 * tan(deg_to_rad(cam.fov) * 0.5) * d)
		var w := 1.1 * px_per_m * float(en.get("_visual_scale"))
		var phase := int(en.get("ai_phase"))
		var prog := 0.0
		for prop: String in ["_windup", "windup_time", "_fuse"]:
			var v: Variant = en.get(prop)
			if v != null and phase == WINDUP:
				prog = clampf(float(en.get("phase_time")) / maxf(float(v), 0.01), 0.0, 1.0)
				break
		print("TELE %s %s %s phase=%s t=%.2f dist_m=%.1f rect=%d,%d,%d,%d" % [file, en.get("enemy_id"), en.get_instance_id(),
			PHASE_NAMES[clampi(phase, 0, 6)], prog, _player.global_position.distance_to(en.global_position),
			int(feet.x - w * 0.5), int(head.y), int(w), int(feet.y - head.y)])

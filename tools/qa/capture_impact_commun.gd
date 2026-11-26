extends SceneTree
## Captures de l'impact commun sur coup touché (2026-11-26) depuis la caméra de jeu : 4 ennemis (un de chaque type)
## devant le héros, IA figée ; le héros frappe et on prend l'image du coup (flash, recul, particule).
## `commun 0` retire feedback.json > hit_common pour l'image « avant » (même scène, même coup).
## Ligne « RECUL » : décalage du corps visuel de chaque ennemi à l'image prise, en mètres et en pixels.
## Linux (Forward+ logiciel, Vulkan lavapipe) :
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/capture_impact_commun.gd -- <suffixe> <héros> <commun 0|1>

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-26"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
const ROW := [["faucheur", -22.0, 2.0], ["tank", -5.0, 2.4], ["petard", 12.0, 2.0], ["tireur", 30.0, 2.3]]

var _suffix := "apres"
var _hero := "severe"
var _common := 1
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2:
		_common = int(args[2])
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["render_look"] = 1
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	if _common == 0:
		var feedback := root.get_node("Feedback")
		var cfg := (feedback.get("cfg") as Dictionary).duplicate(true)
		cfg.erase("hit_common")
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
	_player.set("hub_mode", true)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var enemies: Array[Node3D] = []
	for entry: Array in ROW:
		var dir := fwd.rotated(Vector3.UP, deg_to_rad(float(entry[1])))
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 60.0)
		arena.add_child(e)
		e.global_position = _player.global_position + dir * float(entry[2])
		enemies.append(e)
	await _frames(40)   # fin de l'apparition
	for e in enemies:
		e.set_physics_process(false)   # IA figée : seuls les effets du coup bougent
	var hp := {}
	for e in enemies:
		hp[e] = float(e.get("health"))
	for k in 40:
		if k % 10 == 0:
			_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), InputFrame.ATTACK))
		await process_frame
		var touched := false
		for e in enemies:
			if float(e.get("health")) < float(hp[e]):
				touched = true
		if touched:
			await _frames(2)
			await _shot("coup", cam, enemies)
			await _frames(5)
			await _shot("coup-suite", cam, enemies)
			break
	quit()


func _shot(name: String, cam: Camera3D, enemies: Array[Node3D]) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "impact-commun-%s-%s-%s-%s.jpg" % [_hero, name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))
	for e in enemies:
		var body := e.get("body") as Node3D
		var off := body.position if not body.top_level else Vector3.ZERO
		var a := cam.unproject_position(e.global_position + Vector3.UP)
		var b := cam.unproject_position(e.global_position + Vector3.UP + e.global_basis * off)
		print("RECUL %s %s m=%.3f px=%.1f touche=%s" % [file, e.get("enemy_id"), off.length(), a.distance_to(b),
			str(float(e.get("health")) < float(e.get("max_health")))])

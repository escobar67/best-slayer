extends SceneTree
## Captures du HUD du tutoriel (plaque de consigne, bandeau de touches) aux moments clés de la checklist.
## Linux : xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_hud_tutoriel.gd -- <étiquette> [héros] [net]
## « net » : 3D à pleine résolution (plus lent), pour juger un détail du héros comme son contour.
## Fichiers : production/qa/evidence/hud-tutoriel-<moment>-<étiquette>.png

const OUT := "res://production/qa/evidence/"
const TUTORIAL := "res://src/levels/tutorial/tutorial.tscn"

var _tag := "apres"
var _hero := "demain_9"
var _sharp := false
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_tag = args[0]
	if args.size() > 1:
		_hero = args[1]
	_sharp = args.size() > 2 and args[2] == "net"
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	var name := "hud-tutoriel-%s-%s.png" % [label, _tag]
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)))


func _run() -> void:
	if _started:
		return
	_started = true
	root.scaling_3d_scale = 1.0 if _sharp else 0.5   # llvmpipe : 3D à mi-résolution, interface à la taille de l'écran
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_hud_tutoriel")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_hud_tutoriel"))
	ps.call("load_profile")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file(TUTORIAL)
	await _wait(40)
	await _shot("1-debut")
	var tuto := current_scene
	var p: Node = tuto.get("player")
	tuto.call("_record", "move", 5.0)
	await _shot("2-action-reussie")
	p.emit_signal("jumped")
	p.emit_signal("dashed", Vector3.FORWARD)
	await create_timer(1.6).timeout
	await _shot("3-en-cours")
	var packet: RefCounted = load("res://src/gameplay/combat/damage_packet.gd").new()
	packet.source = p
	(tuto.get("dummies") as Array)[0].emit_signal("struck", packet)
	packet.tag = "finisher"
	(tuto.get("dummies") as Array)[0].emit_signal("struck", packet)
	p.emit_signal("skill_used")
	p.emit_signal("ultimate_used")
	await create_timer(4.0).timeout
	await _shot("4-termine")
	quit()

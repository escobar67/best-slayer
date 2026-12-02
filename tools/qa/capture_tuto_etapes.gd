extends SceneTree
## Captures des étapes du tutoriel ajoutées le 2026-12-02 (feuille de route M1) : zone rouge à esquiver, autel des
## cartes, Faille (portail et panneau), depuis la caméra de jeu.
## Linux (Forward+ comme sur le PC ; Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_tuto_etapes.gd \
##   -- <étiquette> [héros]
## Fichiers : production/qa/evidence/tuto-etapes-<étiquette>/<moment>.png

const TUTORIAL := "res://src/levels/tutorial/tutorial.tscn"

var _tag := "2026-12-02"
var _hero := "fantassin"
var _dir := ""
var _started := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_tag = args[0]
	if args.size() > 1:
		_hero = args[1]
	_dir = "res://production/qa/evidence/tuto-etapes-%s/" % _tag
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	await _wait(4)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", label, " ", img.save_png(ProjectSettings.globalize_path(_dir + label + ".png")))


## Pose le héros en `pos`, tourné vers `look` (la caméra suit son dos).
func _place(p: Node3D, pos: Vector3, look: Vector3) -> void:
	p.global_position = pos
	var dir := (look - pos)
	dir.y = 0.0
	(p.get("pivot") as Node3D).rotation.y = atan2(-dir.x, -dir.z)
	await _wait(30)


func _run() -> void:
	if _started:
		return
	_started = true
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", "user://capture_tuto_etapes")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://capture_tuto_etapes"))
	ps.call("load_profile")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file(TUTORIAL)
	await _wait(40)
	var tuto := current_scene
	var p: Node3D = tuto.get("player")
	# Vue d'ensemble : autel des cartes et Faille depuis l'entrée
	await _place(p, Vector3(0, 0.5, 7.0), Vector3(0, 0, 0))
	await _shot("1-atelier")
	# Étape télégraphe : toutes les actions d'avant réussies, la zone rouge s'annonce sous le héros
	var m: RefCounted = tuto.get("model")
	for g: Dictionary in m.goals:
		if str(g["id"]) == "telegraph":
			break
		tuto.call("_record", str(g["event"]), float(g.get("amount", 1.0)))
	await create_timer(1.4).timeout
	var drill: RefCounted = tuto.get("drill")
	while int(drill.get("phase")) != 1:
		await process_frame
	await create_timer(0.5).timeout
	await _shot("2-zone-rouge")
	# Faille : le portail violet de près, puis son panneau
	await _place(p, Vector3(-4.5, 0.5, 8.0), Vector3(-6.0, 0, 3.0))
	await _shot("3-faille")
	tuto.call("_on_station_used", "rift")
	await _shot("4-faille-panneau")
	tuto.call("_close_panel")
	# Autel des cartes : l'autel de près, puis le panneau avec trois vraies cartes
	await _place(p, Vector3(4.5, 0.5, 8.0), Vector3(6.0, 0, 3.0))
	await _shot("5-autel")
	tuto.call("_on_station_used", "cards")
	await _shot("6-cartes")
	quit()

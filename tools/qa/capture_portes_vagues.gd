extends SceneTree
## Portes des vagues (R9b, 2026-12-02) depuis la caméra de jeu : annonce pendant la préparation (caméra de départ, puis
## tournée vers la porte), sortie des ennemis pendant la vague 1, puis pause qui annonce deux portes (vague 4).
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --fixed-fps 30 -s res://tools/qa/capture_portes_vagues.gd -- <cour|radome> [héros] [dossier]
## Sortie : production/qa/evidence/<dossier, défaut portes-vagues-2026-12-02>/<carte>-<n°>-<moment>.jpg
## (2026-12-03, portes bâties : une 6e image face à un portail éteint.)
## Chaque image avance le jeu de 1/30 s (--fixed-fps 30) : les attentes sont en images, pas en secondes réelles.

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
var OUT := "res://production/qa/evidence/portes-vagues-2026-12-02/"

var _map := "cour"
var _hero := "fantassin"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2:
		OUT = "res://production/qa/evidence/%s/" % args[2]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(n: int, moment: String) -> void:
	await _frames(2)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%02d-%s.jpg" % [_map, n, moment]
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85))


## Tourne la caméra du héros vers `target` (même convention que le jeu : avant = -Z tourné de pivot.rotation.y).
func _face(player: Node3D, target: Vector3) -> void:
	var pivot := player.get_node_or_null("CameraPivot") as Node3D
	if pivot == null:
		return
	var d := target - player.global_position
	pivot.rotation.y = atan2(-d.x, -d.z)


func _gates() -> Array:
	return get_nodes_in_group(&"wave_gate")


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("map", _map)
	settings.set("hero", _hero)
	settings.set("mutators", "off")
	settings.set("mode", "complete")
	settings.set("seed", 20261202)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(75)   # 2,5 s : arrivée du héros, préparation en cours
	var player := get_first_node_in_group("player") as Node3D
	var wm := current_scene.get_node("WaveManager")
	print("PORTES annoncées : ", _gates().map(func(g: Node3D) -> Vector3: return g.global_position))
	await _shot(1, "annonce-camera-depart")
	if not _gates().is_empty():
		_face(player, (_gates()[0] as Node3D).global_position)
	await _frames(20)
	await _shot(2, "annonce-face-porte")
	await _frames(100)   # début de la vague 1 (préparation de 5 s), premiers groupes
	player.set("_hurt_ticks", 0)
	await _shot(3, "vague1-sortie")
	await _frames(45)
	await _shot(4, "vague1-suite")
	# pause avant la vague 4 : deux portes
	wm.set("current_wave", 3)
	wm.call("_end_wave")
	await _frames(20)
	print("PORTES vague 4 : ", _gates().map(func(g: Node3D) -> Vector3: return g.global_position))
	if not _gates().is_empty():
		_face(player, (_gates()[0] as Node3D).global_position)
	await _frames(15)
	await _shot(5, "pause-deux-portes")
	# portail éteint (porte bâtie hors de la vague) : le décor seul
	var lit: Array = _gates().map(func(g: Node3D) -> Vector3: return g.global_position)
	for p: Node3D in get_nodes_in_group(&"wave_gate_portal"):
		if not lit.any(func(v: Vector3) -> bool: return v.distance_to(p.global_position) < 1.0):
			_face(player, p.global_position)
			break
	await _frames(15)
	await _shot(6, "portail-eteint")
	quit()

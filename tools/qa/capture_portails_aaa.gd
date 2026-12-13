extends SceneTree
## Portails AAA (audit AAA 2026-12-09, constat 16, 2026-12-10) depuis la caméra de jeu : séquence complète d'une
## déchirure de vague (ouverture → apparition d'un ennemi → fermeture), puis du portail de la Faille (ouverture → ouvert
## → résorption). Le flux de vagues est suspendu pour garder la main sur le minutage ; la porte est une vraie
## `WaveGateMarker` au premier point de porte, l'ennemi un vrai Faucheur sorti par `WaveManager._spawn_enemy`.
## Même script avant/après (sans `fx_portal.gd`, le portail de la Faille est simplement libéré).
## Linux (rendu à juger : Vulkan logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . \
##   --rendering-driver vulkan --resolution 1280x720 --audio-driver Dummy --fixed-fps 30 \
##   -s res://tools/qa/capture_portails_aaa.gd -- <avant|apres|tuto> [carte]
## Sortie : production/qa/evidence/vfx-aaa-portails-2026-12-10/<étiquette>-<n°>-<moment>.jpg
## Chaque image avance le jeu de 1/30 s : les attentes sont en images.

const MapCatalog := preload("res://src/core/map_catalog.gd")
const GameData := preload("res://src/core/game_data.gd")
const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const OUT := "res://production/qa/evidence/vfx-aaa-portails-2026-12-10/"

var _tag := "apres"
var _map := "cour"
var _n := 1


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_tag = args[0]
	if args.size() > 1:
		_map = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(moment: String) -> void:
	await _frames(1)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%02d-%s.jpg" % [_tag, _n, moment]
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))


func _face(player: Node3D, target: Vector3) -> void:
	var pivot := player.get_node_or_null("CameraPivot") as Node3D
	if pivot == null:
		return
	var d := target - player.global_position
	pivot.rotation.y = atan2(-d.x, -d.z)


func _run() -> void:
	if _tag == "tuto":
		await _tutorial()
		return
	var settings := root.get_node("MatchSettings")
	settings.set("map", _map)
	settings.set("hero", "fantassin")
	settings.set("mutators", "off")
	settings.set("mode", "complete")
	settings.set("seed", 20261210)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(75)
	var player := get_first_node_in_group("player") as Node3D
	var wm := current_scene.get_node("WaveManager")
	wm.call("_close_gates")
	wm.set_physics_process(false)   # flux de vagues suspendu : la séquence est minutée ici
	await _frames(20)
	var cfg: Dictionary = wm.get("cfg")
	var pts := WaveGates.points(cfg)
	var gate: Vector3 = pts[0]
	var inward := (Vector3.ZERO - gate)
	inward.y = 0.0
	inward = inward.normalized()
	player.global_position = gate + inward * 10.0 + Vector3(1.2, 0.0, 0.0)
	_face(player, gate)
	await _frames(10)
	# --- déchirure de vague : ouverture
	var marker: Node3D = load("res://src/vfx/wave_gate_marker.gd").new()
	wm.add_child(marker)
	marker.call("setup", gate, Vector3.ZERO, Color(str(WaveGates.settings(cfg).get("color", "#c81e2e"))),
		wm.call("_gate_look"))
	marker.call("announce", false)
	await _frames(4)
	await _shot("porte-fissure")
	await _frames(7)
	await _shot("porte-dechirure")
	await _frames(12)
	await _shot("porte-ouverte")
	await _frames(20)
	await _shot("porte-annonce")
	# --- apparition
	marker.call("open")
	wm.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""}, gate + inward * 1.6)
	await _frames(4)
	await _shot("apparition-flash")
	await _frames(5)
	await _shot("apparition-gerbe")
	await _frames(18)
	await _shot("apparition-apres")
	for e: Node in get_nodes_in_group(&"enemy"):
		e.queue_free()
	await _frames(10)
	# --- fermeture
	marker.call("close")
	await _frames(5)
	await _shot("fermeture-1")
	await _frames(6)
	await _shot("fermeture-2")
	await _frames(8)
	await _shot("fermeture-fin")
	# --- portail de la Faille
	var rd: GDScript = load("res://src/gameplay/events/rift_director.gd")
	var holder := Node3D.new()
	holder.name = "RiftPortal"
	var at := player.global_position - inward * 0.0 + (gate - player.global_position).normalized() * 6.5
	at.y = 0.0
	current_scene.add_child(holder)
	holder.global_position = at
	holder.add_child(rd.call("portal_visual", Color("#a45cff")))
	_face(player, at)
	await _frames(6)
	await _shot("faille-ouverture")
	await _frames(12)
	await _shot("faille-dechirure")
	await _frames(30)
	await _shot("faille-ouverte")
	await _frames(25)
	await _shot("faille-ouverte-2")
	if ResourceLoader.exists("res://src/vfx/aaa/fx_portal.gd"):
		load("res://src/vfx/aaa/fx_portal.gd").call("release", holder)
	holder.queue_free()
	await _frames(8)
	await _shot("faille-resorption")
	await _frames(14)
	await _shot("faille-fin")
	quit()


## Tutoriel : le portail de la Faille de l'atelier (plus petit, échelle 0,6), vu depuis la caméra du héros.
func _tutorial() -> void:
	change_scene_to_file("res://src/levels/tutorial/tutorial.tscn")
	await _frames(60)
	var player := get_first_node_in_group("player") as Node3D
	var veil := current_scene.find_child("RiftVeil", true, false) as Node3D
	if player == null or veil == null:
		print("tutoriel : héros ou portail introuvable")
		quit(1)
		return
	player.global_position = veil.global_position + Vector3(4.5, 0.0, 3.0)
	_face(player, veil.global_position)
	await _frames(45)
	await _shot("faille-atelier")
	quit()
